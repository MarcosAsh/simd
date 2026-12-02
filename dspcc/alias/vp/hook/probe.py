#!/usr/bin/env python3
"""Test SLP with assumed alias scopes at the vectorizer-start extension point."""
import csv
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from build import HERE as VP, UNITS, WORK

def probe(tmp, mode, unit, names):
    env = dict(os.environ)
    if mode == 'with-cleanup':
        env['DSPCC_PROBE_CLEANUP'] = '1'
    cmd = shlex.split((VP/'baseline'/(unit+'.cmd')).read_text())
    flags = cmd[:cmd.index('-Rpass=loop-vectorize')]
    irfile = tmp/(unit+'.ll')
    record = tmp/'remarks.yaml'
    args = [*flags,'-fpass-plugin='+str(tmp/'Probe.so'),'-S','-emit-llvm',
            '-fsave-optimization-record','-foptimization-record-passes=slp-vectorizer',
            '-foptimization-record-file='+str(record),cmd[cmd.index('-c')+1],'-o',irfile]
    subprocess.run(args,check=True,cwd=WORK,env=env)
    records=re.split(r'^\.\.\.\n',record.read_text(),flags=re.M)
    ir=irfile.read_text()
    for name in names:
        passed = [r for r in records if r.startswith('--- !Passed') and
                  re.search(r'^Function:\s+'+name+r'\s*$',r,flags=re.M)]
        matched = re.search(r'^define [^\n]+ @'+name+r'\(.*?\n\}',ir,re.S|re.M)
        assert matched
        body=matched.group(0)
        sums = re.findall(r'= (?:add|mul) (?:\w+ )*<(\d+) x i(\d+)>',body)
        summary = ','.join(sorted(set('x'.join(row) for row in sums)))
        costs = re.findall(r'^  - Cost:\s+\x27(-?\d+)\x27',''.join(passed),re.M)
        yield [mode,name,len(passed),','.join(costs),summary]

def main():
    os.environ['TMPDIR']=str(WORK)
    with tempfile.TemporaryDirectory(dir=WORK) as d, (HERE/'results.tsv').open('w') as out:
        tmp=Path(d)
        flags=shlex.split(subprocess.check_output(
            ['llvm-config-21','--cxxflags','--ldflags','--libs','--system-libs'],text=True))
        subprocess.run(['clang++-21','-shared','-fPIC',HERE/'Probe.cpp','-o',tmp/'Probe.so',*flags],check=True)
        report=csv.writer(out,delimiter='\t',lineterminator='\n')
        report.writerow(['assumed alias scopes','symbol','successful SLP remarks','SLP costs',
                         'packed integer add/mul shapes (lanes x bits)'])
        for mode in ('hook-only','with-cleanup'):
            for unit,names in UNITS.items():
                report.writerows(probe(tmp,mode,unit,names))
if __name__ == '__main__':
    main()
