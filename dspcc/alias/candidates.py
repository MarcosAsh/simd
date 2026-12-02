#!/usr/bin/env python3
"""Find row-versioning candidates in the saved FFmpeg build.

Pointers are listed destination first. A blank vectorization field means the
loop-vectorizer remarks could not identify the outcome for the fast clone.
"""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import csv
from functools import partial
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "measure/ffmpeg"
BUILD = ROOT / "measure/build-B"
COMMANDS = ROOT / "ffbuild-dspcc/acceptance/fixed-trace/commands.json"
PLUGIN = ROOT / "plugin/libdsp.so"


def candidates(unit, records):
    versions = []
    missed = Counter()
    passed = set()
    for doc in records.split("...\n"):
        fields = dict(re.findall(r"^(Pass|Name|Function): +(.+)$", doc, re.M))
        if not fields:
            continue
        function = fields["Function"]
        if fields["Pass"] == "loop-vectorize" and doc.startswith("--- !Passed"):
            passed.add(function)
            continue
        kind = fields["Pass"], fields["Name"]
        if kind not in {("dsp-version", "Versioned"), ("loop-vectorize", "MissedDetails")}:
            continue
        loc = re.search(r"^DebugLoc: +\{ File: (.+?),\s+Line: (\d+),\s+Column: (\d+) \}", doc, re.M)
        site = (function, *loc.groups()) if loc and loc[2] != "0" else (function, "", "", "")
        if kind[0] == "loop-vectorize":
            missed[site] += 1
        else:
            dst, *sources = re.findall(r"^  - (?:Destination|Source): +(.+)$", doc, re.M)
            pointers = ", ".join(p.strip("'") for p in [dst, *sources])
            versions.append((site, pointers))

    for site, pointers in versions:
        function, file, line, _ = site
        file = file.strip("'").removeprefix(f"{SOURCE}/").removeprefix("ffmpeg/")
        # Both copies share a location. A single LV success cannot identify the clone.
        result = "no" if line and missed[site] >= 2 and function not in passed else ""
        yield unit, function, f"{file}:{line}" if line else "", pointers, result


def compile_unit(recipe, clang, check_asm):
    unit = recipe[-1].removeprefix("src/")
    replace = {"-Isrc/": f"-I{SOURCE}", "-g": "-gline-tables-only"}
    flags = [replace.get(arg, arg) for arg in recipe[1:-1]]
    with tempfile.TemporaryDirectory(prefix="dspcc-remarks-") as tmp:
        asm = Path(tmp) / "dspcc-remarks-unit.s"
        record = Path(tmp) / "dspcc-remarks-unit.yaml"
        cmd = [clang, *flags, SOURCE / unit, "-fno-discard-value-names",
               f"-fpass-plugin={PLUGIN}", "-S", "-o", asm]
        if check_asm:
            subprocess.run(cmd, cwd=BUILD, check=True)
            baseline = asm.read_bytes()
        subprocess.run([*cmd, "-fsave-optimization-record",
                        "-foptimization-record-passes=^(dsp-version|loop-vectorize)$",
                        f"-foptimization-record-file={record}"], cwd=BUILD, check=True)
        if check_asm and asm.read_bytes() != baseline:
            raise RuntimeError(f"assembly differs with remarks enabled for {unit}")
        return list(candidates(unit, record.read_text()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-j", type=int, default=4, help="number of concurrent compilers")
    parser.add_argument("--check-asm", action="store_true", help="compare assembly with remarks disabled")
    args = parser.parse_args()
    bindir = subprocess.check_output(["llvm-config-21", "--bindir"], text=True).strip()
    commands = json.loads(COMMANDS.read_text())
    compile_one = partial(compile_unit, clang=Path(bindir) / "clang", check_asm=args.check_asm)
    with ThreadPoolExecutor(args.j) as pool:
        rows = sorted(row for group in pool.map(compile_one, commands.values()) for row in group)
    with Path(__file__).with_name("candidates.tsv").open("w", newline="") as output:
        table = csv.writer(output, delimiter="\t", lineterminator="\n")
        table.writerow(("translation_unit", "function", "location", "pointers", "clone_loop_vectorized"))
        table.writerows(rows)
    print(f"{len(rows)} loops, {len({r[:2] for r in rows})} functions, {len(commands)} translation units")
    if args.check_asm:
        print(f"Identical assembly for all {len(commands)} translation units")


if __name__ == "__main__":
    main()
