"""Build the unchanged HEVC and VVC translation units with build B's flags."""
import argparse
import os
import re
from pathlib import Path
import shlex
import subprocess

HERE = Path(__file__).resolve().parent
BUILD = HERE.parents[1] / "measure/build-B"
OUT = HERE / "out"
OUT.mkdir(exist_ok=True)
os.environ["TMPDIR"] = str(OUT)

parser = argparse.ArgumentParser()
parser.add_argument("codec", choices=["hevc", "vvc"])
args = parser.parse_args()
name = args.codec
source = f"src/libavcodec/{name}/dsp.c"
obj = f"libavcodec/{name}/dsp.o"
trace = subprocess.check_output(["make", "-sn", "-o", ".version", "V=1", "-W", source, obj],
                                cwd=BUILD, text=True)
cmd = shlex.split(next(s for s in trace.splitlines() if s.startswith("clang ")))
cmd[cmd.index("-MF") + 1] = str(OUT / f"{name}.d")
cmd[cmd.index("-o") + 1] = str(OUT / f"{name}.o")
record = OUT / f"{name}.yaml"
cmd += ["-fpass-plugin=" + str(OUT / "libBoundedLookup.so"), "-Rpass=loop-vectorize",
        "-Rpass-missed=loop-vectorize", "-Rpass-analysis=loop-vectorize",
        "-fsave-optimization-record", "-foptimization-record-passes=loop-vectorize",
        "-foptimization-record-file=" + str(record)]
with (OUT / f"{name}.log").open("w") as log:
    subprocess.run(cmd, cwd=BUILD, check=True, stderr=log)

blocks = ["--- " + b for b in record.read_text().split("--- ")
          if re.search(r"^Function:\s+sao_edge_filter_8$", b, re.M)]
record.write_text("".join(blocks))
if not any("Name:            Vectorized" in b for b in blocks):
    raise RuntimeError(f"{name} has no vectorized sao_edge_filter_8 in {record}")
