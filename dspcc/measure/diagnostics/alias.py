"""Count static instructions in build B and compile-only alias/clipping probes."""

import csv
import os
import re
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "raw/diagnostics"
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT))
from provenance import BUILD, make_command

UNITS = {
    "vp9dsp_8bpp": [f"tm_{size}x{size}_c" for size in (8, 16, 32)],
    "vp8dsp": ["put_vp8_epel8_h6_c", "put_vp8_epel8_v6_c"],
}
OPS = "setns cmovb cmovge imul vpaddw vpaddd vpmaddwd vpmulld vpmaddubsw vpackuswb".split()


def variant(source, names, restrict, clip):
    for name in names:
        start = source.index("static void " + name + "(")
        # The VP8 macros expand to single-line function definitions.
        tm = name.startswith("tm_")
        end = source.index("\n}", start) + 2 if tm else source.index("\n", start)
        body = source[start:end]
        if restrict:
            body, n = re.subn(r"uint8_t \*(_?dst)\b", r"uint8_t *restrict \1", body, count=1)
            assert n == 1
        if clip:
            pattern = r"av_clip_uint8_c\((top\[\s*\d+\] \+ l_m_tl)\)" if tm else r"cm\[(\(.*? >> 7)\]"
            clamp = r"__builtin_elementwise_min(__builtin_elementwise_max(\1, 0), 255)"
            body, n = re.subn(pattern, clamp, body)
            assert n == (int(name.split("_")[1].split("x")[0]) if tm else 1)
            if not tm:
                body = re.sub(r"const uint8_t \*cm = ff_crop_tab \+ \d+; ", "", body)
        source = source[:start] + body + source[end:]
    return source


def counts(obj, name):
    output = subprocess.check_output(
        ["objdump", "-d", "-Mintel", "--no-show-raw-insn", "--disassemble=" + name, obj], text=True
    )
    ops = Counter(re.findall(r"^\s*[0-9a-f]+:\s+(?:\{\w+\} )?(\w+)", output, re.MULTILINE))
    assert ops, name
    return [sum(ops.values()), *(ops[op] for op in OPS)]


def main():
    scratch = ROOT / "raw/tmp"
    scratch.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)
    os.environ["TMPDIR"] = str(scratch)
    rows = []
    with tempfile.TemporaryDirectory(dir=scratch) as tmp:
        probe = Path(tmp) / "probe.i"
        obj = probe.with_suffix(".o")
        for unit, names in UNITS.items():
            src = f"src/libavcodec/{unit}.c"
            target = f"libavcodec/{unit}.o"
            cmd = make_command(target, src)
            flags = cmd[:cmd.index("-MMD")]
            source = subprocess.check_output([*flags, "-E", src], cwd=BUILD, text=True)
            for label in ("B", "restrict", "clip", "both"):
                probe.write_text(variant(source, names, label in ("restrict", "both"), label in ("clip", "both")))
                subprocess.run([*flags, "-c", probe, "-o", obj], cwd=BUILD, check=True)
                for name in names:
                    values = counts(obj, name)
                    if label == "B":
                        assert values == counts(BUILD / target, name), name
                    rows.append([name, label, *values])
    with (OUT / "alias.tsv").open("w") as out:
        tsv = csv.writer(out, delimiter="\t", lineterminator="\n")
        tsv.writerow(["symbol", "variant", "instructions", *OPS])
        tsv.writerows(rows)


if __name__ == "__main__":
    main()
