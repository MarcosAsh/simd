#!/usr/bin/env python3
"""Replay LLVM loop-access analysis at the entrance to LoopVectorize."""
import argparse
import os
from pathlib import Path
import re
import shlex
import subprocess

from build import HERE, WORK, UNITS

def laa(mode, unit):
    out = HERE / mode
    cmd = shlex.split((out / (unit + '.cmd')).read_text())
    flags = cmd[:cmd.index('-Rpass=loop-vectorize')]
    source = cmd[cmd.index('-c')+1]
    names = UNITS[unit]
    # LLVM prints one complete module per function. Extract it before the next dump.
    keys = ['-print-before=loop-vectorize', '-print-module-scope', '-filter-print-funcs=' + ','.join(names)]
    args = [*flags, *(entry for key in keys for entry in ('-mllvm', key)), '-S', '-emit-llvm', source, '-o', os.devnull]
    raw = subprocess.check_output(args, cwd=WORK, stderr=subprocess.STDOUT, text=True)
    parts = re.split(r'^;?\s*\*\*\* IR Dump Before LoopVectorizePass on (\S+) \*\*\*\s*\n', raw, flags=re.M)
    if len(parts) != 5:
        raise RuntimeError(f'unexpected IR dump: {raw[:300]}')
    for name, module in zip(parts[1::2], parts[2::2]):
        # Warnings from the preprocessed source precede the dumps; the last
        # line may carry the warning count.
        module = re.sub(r'^\d+ warnings? generated\.$', '', module, flags=re.M)
        bitcode = subprocess.check_output(['llvm-extract-21', '--func', name, '-o', '-'], input=module.encode())
        report = subprocess.check_output(['opt-21', '-passes=print<access-info>', '-disable-output'],
                                         input=bitcode, stderr=subprocess.STDOUT)
        (out / (name + '.laa')).write_bytes(report)
        clean = subprocess.check_output(['opt-21', '-strip-debug', '-S', '-o','-'], input=bitcode)
        (out / (name + '.pre-lv.ll')).write_bytes(clean)

if __name__ == '__main__':
    os.environ['TMPDIR'] = str(WORK)
    parser = argparse.ArgumentParser()
    parser.add_argument('modes', nargs='+')
    args = parser.parse_args()
    for mode in args.modes:
        for unit in UNITS:
            laa(mode, unit)
