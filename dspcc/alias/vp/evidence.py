#!/usr/bin/env python3
"""Check symbol bytes, LAA bounds and the variable-stride induction diagnosis."""
import csv
import hashlib
import re
import subprocess
from pathlib import Path

from build import B, HERE, UNITS

def opt(ir, pipeline, *extra):
    return subprocess.run(['opt-21', '-passes='+pipeline, *extra, '-disable-output', '-'],
                          check=True, text=True, capture_output=True, input=ir).stderr

passes = ['-pass-remarks=loop-vectorize', '-pass-remarks-missed=loop-vectorize',
          '-pass-remarks-analysis=loop-vectorize']
with (HERE/'isolation.tsv').open('w') as out:
    tsv = csv.writer(out, delimiter='\t', lineterminator='\n')
    tsv.writerow(['variant','symbol','probe','diagnostic'])
    for mode in ('baseline','restrict'):
        for names in UNITS.values():
            for name in names:
                ir = (HERE/mode/(name+'.pre-lv.ll')).read_text()
                for label, flags in [('default',[]),('strided-ivs',['-lv-strided-pointer-ivs'])]:
                    diag = opt(ir,'loop-vectorize',*passes,*flags)
                    msgs = [s.removeprefix('remark: <unknown>:0:0: ') for s in diag.splitlines()]
                    tsv.writerow([mode,name,label,' | '.join(msgs)])
                if name.startswith('tm_'):
                    diag = opt(ir, 'print<access-info>', '-max-dependences=4096')
                    hit = re.search(r'Backward:\n\s+(store [^\n]+ ->)\s*\n\s+(store [^\n]+)', diag)
                    assert hit
                    tsv.writerow([mode, name, 'retain up to 4096 dependences',
                                  'Backward: ' + ' '.join(hit.groups())])
                if name.startswith('put_vp8'):
                    changed, n = re.subn(r'(i8, ptr @ff_crop_tab, i64 1024\), i64 )%\d+',
                                         r'\g<1>0', ir)
                    assert n == 8
                    diag = opt(changed,'print<access-info>')
                    diagnoses = [s.strip() for s in diag.splitlines() if re.search(r'Report:|Check \d+:', s)]
                    tsv.writerow([mode,name,'constant-index diagnostic only',' | '.join(diagnoses)])

def symbol_bytes(obj, name):
    asm = subprocess.check_output(['objdump','-d','-w','--disassemble='+name,obj],text=True)
    rows = re.findall(r'^\s*[\da-f]+:\s*((?:[\da-f]{2} )+)',asm,flags=re.M)
    assert rows, (obj,name)
    return b''.join(bytes.fromhex(row) for row in rows)
with (HERE/'symbol-bytes.tsv').open('w') as out:
    tsv=csv.writer(out,delimiter='\t',lineterminator='\n')
    tsv.writerow(['variant','symbol','size','sha256'])
    for mode in ('build-B','baseline','threshold','runtime','vectorize','high','restrict','guarded'):
        root = B/'libavcodec' if mode == 'build-B' else HERE/mode
        for unit, names in UNITS.items():
            for name in names:
                code=symbol_bytes(root/(unit+'.o'),name)
                tsv.writerow([mode,name,len(code),hashlib.sha256(code).hexdigest()])
