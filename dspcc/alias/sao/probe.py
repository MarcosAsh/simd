"""Replay LoopVectorize on the saved pre-vectorizer function."""
import os
import subprocess
from pathlib import Path

here = Path(__file__).resolve().parent
baseline = (here / "vvc-baseline.ll").read_text()
restricted = (here / "vvc-restrict.ll").read_text()
idx_load = "%51 = load i8, ptr %50, align 1, !tbaa !8"
assert idx_load in baseline
bounded = baseline.replace(idx_load, idx_load + ", !range !16") + "\n!16 = !{i8 0, i8 5}\n"
names = ("-runtime-memory-check-threshold", "-vectorize-memory-check-threshold")
cases = [
    ("default", baseline, []),
    ("8,512", baseline, [names[1] + "=512"]),
    ("512,128", baseline, [names[0] + "=512"]),
    ("512,512", baseline, [s + "=512" for s in names]),
    ("indices-range-0-4", bounded, []),
    ("table-noalias", restricted, []),
]
for case, source, opts in cases:
    cmd = ["opt-21", "-passes=require<globals-aa>,function(loop-vectorize)", "-disable-output",
           "-pass-remarks-analysis=loop-vectorize", "-pass-remarks=loop-vectorize",
           "-pass-remarks-missed=loop-vectorize", *opts, "-"]
    result = subprocess.run(cmd, input=source, capture_output=True, text=True, check=True,
                            env=dict(os.environ, TMPDIR=str(here)))
    print(case)
    print(result.stderr.strip())
