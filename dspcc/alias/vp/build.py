#!/usr/bin/env python3
"""Rebuild the two VP translation units from B's generated configuration."""
import argparse
import concurrent.futures
import os
import re
import shlex
import shutil
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
B = HERE.parents[1] / 'measure/build-B'
WORK = HERE / 'work'
UNITS = {'vp8dsp': ['put_vp8_epel8_h6_c', 'put_vp8_epel8_v6_c'],
         'vp9dsp_8bpp': ['tm_16x16_c', 'tm_32x32_c']}
TRIPLE = ['-Rpass=loop-vectorize', '-Rpass-analysis=loop-vectorize', '-Rpass-missed=loop-vectorize']
LIMITS = {'threshold': (128, 128), 'runtime': (1024, 128),
          'vectorize': (8, 1024), 'high': (1024, 1024)}

def prepare():
    WORK.mkdir(exist_ok=True)
    for rel in ('ffbuild/config.mak', 'ffbuild/config.sh', 'Makefile', 'config.h', 'config_components.h',
                'config.asm', 'libavutil/avconfig.h', 'libavutil/ffversion.h'):
        dst = WORK / rel
        dst.parent.mkdir(exist_ok=True)
        shutil.copyfile(B / rel, dst)
    if not (WORK / 'src').exists():
        (WORK / 'src').symlink_to((B / 'src').resolve(), target_is_directory=True)
    os.environ['TMPDIR'] = str(WORK)
    output = subprocess.check_output(['make', '-s', '-n', 'V=1', *(f'libavcodec/{u}.o' for u in UNITS)], cwd=WORK, text=True)
    return {Path(arg[-1]).stem:arg for line in output.splitlines() if (arg := shlex.split(line))[:1] == ['clang']}

def patch(source, names, mode):
    for name in names:
        start = source.index('static void ' + name + '(')
        end = source.index('\n}', start) + 2 if name.startswith('tm_') else source.index('\n', start)
        body = source[start:end]
        restrict, n = re.subn(r'uint8_t \*(_?dst)\b', r'uint8_t *restrict \1', body, count=1)
        assert n == 1
        if mode == 'guarded':
            from guard import guarded
            restrict = guarded(name, body, restrict)
        source = source[:start] + restrict + source[end:]
    return source

def compile_one(cmd, unit, mode):
    out = HERE / mode
    out.mkdir(exist_ok=True)
    flags = cmd[:cmd.index('-MMD')]
    src = cmd[-1]
    if mode in LIMITS:
        runtime, vectorize = LIMITS[mode]
        flags.extend(['-mllvm', f'-runtime-memory-check-threshold={runtime}',
                      '-mllvm', f'-vectorize-memory-check-threshold={vectorize}'])
    if mode in ('guarded','restrict'):
        copied = out / (unit + '.i')
        raw = subprocess.check_output([*flags, '-E', src], cwd=WORK, text=True)
        copied.write_text(patch(raw, UNITS[unit], mode))
        src = str(copied)
    record = out / (unit + '.yaml')
    args = [*flags, *TRIPLE, '-fsave-optimization-record', '-foptimization-record-passes=loop-vectorize|slp-vectorizer|loop-unroll',
            f'-foptimization-record-file={record}', '-c', src, '-o', str(out / (unit + '.o'))]
    (out / (unit + '.cmd')).write_text(shlex.join(args) + '\n')
    stderr = subprocess.run(args, cwd=WORK, stderr=subprocess.PIPE, text=True)
    if stderr.returncode:
        raise RuntimeError(stderr.stderr)
    lines = [line for line in stderr.stderr.splitlines() if ': remark:' in line]
    (out / (unit + '.remarks')).write_text('\n'.join(lines) + '\n')
    sections = re.split(r'^\.\.\.\n', record.read_text(), flags=re.M)
    namefilter = re.compile(r'^Function:\s+(' + '|'.join(UNITS[unit]) + r')(\s|$|[._])', re.M)
    records = [r for r in sections if namefilter.search(r)]
    (out / (unit + '.target.yaml')).write_text('...\n'.join(records) + '...\n')
    record.unlink()

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('mode', nargs='+', choices=['baseline','restrict','guarded',*LIMITS])
    ns = parser.parse_args()
    commands = prepare()
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        futures = [pool.submit(compile_one, commands[u], u, m) for m in ns.mode for u in UNITS]
        for job in futures:
            job.result()
