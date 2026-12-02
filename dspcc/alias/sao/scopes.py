"""Test where LLVM 21 requires access metadata in the pre-LV loop."""
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
baseline = (here / "vvc-baseline.ll").read_text()
loads = {
    "dst": "store i8 %61, ptr %62",
    "src": "%39 = load",
    "a": "%42 = load",
    "b": "%45 = load",
    "map": "%51 = load",
    "table": "%54 = load",
}
cases = [
    ("table", "dst"),
    ("dst", "table"),
    ("table", "dst src"),
    ("table", "dst a b"),
    ("table", "dst src a b"),
    ("table", "dst src a b map"),
    ("dst", "table src a b"),
    ("dst", "table src a b map"),
    ("dst src a b", "table"),
    ("table src a b", "dst"),
]
if "--sets" not in sys.argv:
    print("alias.scope\tnoalias\tanalysis and vectorizer remarks")
for scoped, excluded in cases:
    body = baseline.splitlines()
    for names, kind in ((scoped, "alias.scope"), (excluded, "noalias")):
        for name in names.split():
            i, = [i for i, line in enumerate(body) if loads[name] in line]
            body[i] += ", !" + kind + " !16"
    body += ["!16 = !{!17}", "!17 = distinct !{!17, !18}", "!18 = distinct !{!18}"]
    if "--sets" in sys.argv:
        result = subprocess.run(
            ["opt-21", "-passes=require<globals-aa>,function(print-alias-sets)", "-disable-output", "-"],
            input="\n".join(body), capture_output=True, text=True, check=True)
        print(f"alias.scope({scoped})  noalias({excluded})")
        for line in result.stderr.splitlines():
            if "%53," in line or "%62," in line:
                print(line.split("] ", 1)[1])
        continue
    result = subprocess.run(
        ["opt-21", "-passes=require<globals-aa>,function(print<access-info>,loop-vectorize)",
         "-pass-remarks=loop-vectorize", "-pass-remarks-missed=loop-vectorize", "-disable-output", "-"],
        input="\n".join(body), capture_output=True, text=True, check=True)
    summary = " ".join(ln.strip() for ln in result.stderr.splitlines()
                       if "Memory dependences are safe" in ln or "cannot identify" in ln or "remark:" in ln)
    print(f"{scoped}\t{excluded}\t{summary}")
