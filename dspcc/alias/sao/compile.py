"""Rebuild one SAO object, keeping all writes local to this directory."""
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys

HERE = Path(__file__).resolve().parent
MEASURE = HERE.parents[1] / "measure"
BUILD = MEASURE / "build-B"
TEMPLATE = Path("libavcodec/h26x/h2656_sao_template.c")
FUNC = "sao_edge_filter_8"

codec, variant = sys.argv[1:]
target = f"libavcodec/{codec}/dsp.o"
source = f"src/libavcodec/{codec}/dsp.c"
dry_run = subprocess.check_output(
    ["make", "-sn", "-o", ".version", "V=1", "-W", source, target], cwd=BUILD, text=True
)
cmd = next(shlex.split(line) for line in dry_run.splitlines() if line.startswith("clang "))
base = HERE / f"{codec}-{variant}"
cmd[cmd.index("-o") + 1] = base.with_suffix(".o")
cmd[cmd.index("-MF") + 1] = base.with_suffix(".d")
if variant in {"restrict", "select"}:
    template = (MEASURE / "ffmpeg" / TEMPLATE).read_text()
    pos = template.index("static void FUNC(sao_edge_filter)(")
    end = template.index("\n}", pos) + 2
    orig = template[pos:end]
    edited = orig.replace("*sao_offset_val,", "*restrict sao_offset_val,", 1)
    assert edited != orig
    if variant == "select":
        entries = (1, 2, 0, 3, 4)
        loads = ["    if (height <= 0 || width <= 0) return;"]
        loads += [f"    int o{i} = sao_offset_val[{v}];" for i, v in enumerate(entries)]
        edited = edited.replace("    for (y", "\n".join(loads) + "\n    for (y", 1)
        edited = edited.replace("edge_idx[2 + diff0 + diff1]", "2 + diff0 + diff1")
        terms = " + ".join(f"((offset_val == {i}) * o{i})" for i in range(5))
        edited = edited.replace("sao_offset_val[offset_val]", "(" + terms + ")")
    replacement = base.with_suffix(".c")
    replacement.write_text(template[:pos] + "#if BIT_DEPTH == 8\n" + edited
                           + "\n#else\n" + orig + "\n#endif" + template[end:])
    overlay = base.with_suffix(".vfs")
    overlay.write_text(json.dumps({"version": 0, "roots": [
        {"type": "file", "name": str(root / TEMPLATE), "external-contents": str(replacement)}
        for root in (BUILD / "src", MEASURE / "ffmpeg")
    ]}))
    cmd += ["-ivfsoverlay", overlay]
elif variant == "threshold":
    cmd += ["-mllvm", "-runtime-memory-check-threshold=128",
            "-mllvm", "-vectorize-memory-check-threshold=128"]
elif variant != "baseline":
    raise ValueError(variant)

record = base.with_suffix(".all.yaml")
cmd += ["-Rpass-missed=loop-vectorize", "-Rpass-analysis=loop-vectorize", "-Rpass=loop-vectorize",
        "-fsave-optimization-record", "-foptimization-record-passes=loop-vectorize",
        f"-foptimization-record-file={record}"]
if codec == "vvc" and variant in {"baseline", "restrict"}:
    dumps = base.with_suffix(".dump")
    dumps.mkdir(exist_ok=True)
    for opt in ("-print-before=loop-vectorize", f"-filter-print-funcs={FUNC}", "-print-module-scope",
                f"-ir-dump-directory={dumps}"):
        cmd += ["-mllvm", opt]
cmd = list(map(str, cmd))
base.with_suffix(".cmd").write_text(shlex.join(cmd) + "\n")
env = dict(os.environ, TMPDIR=str(HERE))
with base.with_suffix(".stderr").open("w") as stderr:
    subprocess.run(cmd, cwd=BUILD, env=env, stderr=stderr, check=True)
blocks = [b for b in record.read_text().split("--- ") if re.search(rf"^Function:\s+{FUNC}$", b, re.M)]
assert blocks
base.with_suffix(".yaml").write_text("".join("--- " + b for b in blocks))
record.unlink()
base.with_suffix(".d").unlink()
base.with_suffix(".stderr").unlink()
if codec == "vvc" and variant in {"baseline", "restrict"}:
    raw, = dumps.iterdir()
    stripped = base.with_suffix(".bc")
    subprocess.run(["llvm-extract-21", f"--func={FUNC}", "--recursive", "--glob=" + FUNC + ".edge_idx",
                    "--glob=" + FUNC + ".pos", raw, "-o", stripped], env=env, check=True)
    ir = base.with_suffix(".ll")
    subprocess.run(["opt-21", "-passes=strip", stripped, "-S", "-o", ir],
                   env=env, check=True)
    # llvm-extract promotes the two internal constant arrays to hidden globals.
    ir.write_text(ir.read_text().replace("= hidden unnamed_addr constant", "= internal unnamed_addr constant"))
    for suffix, printer in (("access", "print<access-info>"), ("partial", "print<access-info><allow-partial>")):
        with base.with_suffix("." + suffix).open("w") as log:
            subprocess.run(["opt-21", f"-passes=require<globals-aa>,function({printer})", ir, "-disable-output"],
                           env=env, stderr=log, check=True)
    raw.unlink()
    dumps.rmdir()
    stripped.unlink()
