"""Compile two private VVC variants and measure the 8-bit 32x32 edge filter."""

import csv
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "raw/diagnostics"
BUILD = ROOT / "build-B"
SRC = "src/libavcodec/vvc/dsp.c"
OBJ = "libavcodec/vvc/dsp.o"
EXE = "tests/checkasm/checkasm"
TEMPLATE = "libavcodec/h26x/h2656_sao_template.c"
CASE = "vvc_sao_edge_32_8"


def make_command(source, target):
    out = subprocess.check_output(
        ["make", "-sn", "V=1", "-W", source, target], cwd=BUILD, text=True)
    return next(shlex.split(s) for s in out.splitlines() if s.startswith("clang "))


def variant_source(name):
    source = (ROOT / "ffmpeg" / TEMPLATE).read_text()
    start = source.index("static void FUNC(sao_edge_filter)(")
    stop = source.index("\n}", start) + 2
    original = source[start:stop]
    edited = original.replace("*sao_offset_val,", "*restrict sao_offset_val,")
    if name == "select":
        # Precompose edge_idx and five i16 offsets. Equality masks keep the
        # lookup in registers at full precision. Leave comparisons and clip alone.
        entries = [1, 2, 0, 3, 4]
        prelude = ["    if (height <= 0 || width <= 0) return;"]
        prelude += [f"    int o{i} = sao_offset_val[{v}];" for i, v in enumerate(entries)]
        edited = edited.replace("    for (y", "\n".join(prelude) + "\n    for (y", 1)
        edited = edited.replace("edge_idx[2 + diff0 + diff1]", "2 + diff0 + diff1")
        select = " + ".join(f"((offset_val == {i}) * o{i})" for i in range(5))
        edited = edited.replace("sao_offset_val[offset_val]", "(" + select + ")")
    return (source[:start] + "#if BIT_DEPTH == 8\n" + edited + "\n#else\n"
            + original + "\n#endif" + source[stop:])


def build(name, work):
    obj = work / (name + ".o")
    record = work / (name + ".opt.yaml")
    cmd = make_command(SRC, OBJ)
    cmd[cmd.index("-MF") + 1] = str(work / (name + ".d"))
    cmd[cmd.index("-o") + 1] = str(obj)
    if name != "baseline":
        replacement = work / (name + ".c")
        replacement.write_text(variant_source(name))
        overlay = work / (name + ".yaml")
        overlay.write_text(json.dumps({"version": 0, "roots": [
            {"type": "file", "name": str(base / TEMPLATE), "external-contents": str(replacement)}
            for base in (BUILD / "src", ROOT / "ffmpeg")]}))
        cmd += ["-ivfsoverlay", overlay]
    cmd += ["-fsave-optimization-record", "-foptimization-record-passes=loop-vectorize",
            "-foptimization-record-file=" + str(record)]
    subprocess.run(cmd, cwd=BUILD, check=True)
    blocks = record.read_text().split("--- ")
    relevant = ["--- " + b for b in blocks if re.search(r"^Function:\s+sao_edge_filter_8$", b, re.M)]
    if not relevant:
        raise RuntimeError(f"Missing sao_edge_filter_8 vectorizer remarks for {name}")
    (OUT / (name + ".opt.yaml")).write_text("".join(relevant))
    if name == "baseline":
        return BUILD / EXE
    dis = subprocess.check_output(["objdump", "-d", "-Mintel", "--no-show-raw-insn",
                                   "--disassemble=sao_edge_filter_8", obj], text=True)
    if "ymm" not in dis:
        raise RuntimeError(f"{name} did not produce the expected vector loop")
    cmd = make_command("tests/checkasm/checkasm.o", EXE)
    cmd[cmd.index("-o") + 1] = str(work / name)
    cmd.insert(cmd.index("libavcodec/libavcodec.a"), str(obj))
    subprocess.run(cmd, cwd=BUILD, check=True)
    return work / name


def main():
    if not (ROOT / "raw/bench-end.epoch").exists():
        raise SystemExit("Finish the six scored runs before the diagnostic.")
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "raw/tmp") as directory:
        work = Path(directory)
        os.environ["TMPDIR"] = directory
        programs = {n: build(n, work) for n in ("baseline", "restrict", "select")}
        rows = []
        for i, order in enumerate((("baseline", "restrict", "select"), ("restrict", "select", "baseline"),
                                   ("select", "baseline", "restrict")), 1):
            for name in order:
                prefix = OUT / f"sao-{i}-{name}"
                cmd = ["taskset", "-c", "6", programs[name], "--test=vvc_sao", "--function=" + CASE,
                       "--bench", "--json", "--duration=20000", "12345"]
                with prefix.with_suffix(".log").open("w") as log:
                    data = subprocess.check_output(cmd, cwd=BUILD, stderr=log)
                prefix.with_suffix(".json").write_bytes(data)
                report = json.loads(data)
                if report["numFailed"] or set(report["functions"]) != {CASE}:
                    raise ValueError(f"Unexpected checkasm result in {prefix}")
                versions = report["functions"][CASE]["versions"]
                c, asm = (versions[k]["adjustedCycles"]["mode"] for k in ("c", "avx2"))
                rows.append((i, name, c, asm, c / asm))
        with (OUT / "sao.tsv").open("w") as f:
            out = csv.writer(f, delimiter="\t", lineterminator="\n")
            out.writerow(("repeat", "variant", "c_cycles", "asm_cycles", "ratio"))
            out.writerows(rows)


if __name__ == "__main__":
    main()
