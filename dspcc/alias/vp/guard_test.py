#!/usr/bin/env python3
"""Call the same local symbols that checkasm times, including overlapping buffers."""
import ctypes as ct
import itertools
import os
import random
import subprocess
import tempfile
from pathlib import Path

from build import B, HERE, UNITS, WORK

def load(tmp, mode):
    objects = []
    for unit, names in UNITS.items():
        obj = tmp / (unit + '-' + mode + '.o')
        origin = (B / 'libavcodec') if mode == 'original' else (HERE / mode)
        subprocess.run(['objcopy', *['--globalize-symbol=' + name for name in names],
                        origin / (unit + '.o'), obj], check=True)
        objects.append(obj)
    lib = tmp / (mode + '.so')
    subprocess.run(['clang', '-shared', '-Wl,-Bsymbolic', '-o', lib, *objects, B / 'libavcodec/libavcodec.a',
                    B / 'libavutil/libavutil.a', '-pthread', '-lm'], check=True)
    return ct.CDLL(str(lib))

def check(baseline, guard, name, cases):
    rng = random.Random(12345)
    raw = rng.randbytes(65536)
    count = 0
    for offsets, ints in cases:
        copies = [(ct.c_ubyte * len(raw)).from_buffer_copy(raw) for _ in range(2)]
        for lib, buf in zip((baseline, guard), copies):
            base = ct.addressof(buf)
            if name.startswith('tm_'):
                args = [ct.c_void_p(base + offsets[0]), ct.c_ssize_t(ints[0]),
                        ct.c_void_p(base + offsets[1]), ct.c_void_p(base + offsets[2])]
            else:
                d, s = [ct.c_void_p(base + k) for k in offsets]
                ds, ss, h, mx, my = ints
                args = [d, ct.c_ssize_t(ds), s, ct.c_ssize_t(ss), ct.c_int(h), ct.c_int(mx), ct.c_int(my)]
            getattr(lib, name)(*args)
        assert bytes(copies[0]) == bytes(copies[1]), (name, offsets, ints)
        count += 1
    print(f'{name}\t{count}\tpass')

def main():
    os.environ['TMPDIR'] = str(WORK)
    with tempfile.TemporaryDirectory(dir=WORK) as tmp:
        baseline, guard = (load(Path(tmp), mode) for mode in ('original', 'guarded'))
        addr = 8192
        for name in UNITS['vp9dsp_8bpp']:
            w = int(name.split('_')[1].split('x')[0])
            dirs = (-48, -1, 0, 1, w-1, w, w+1, 48)
            left = (addr-2, addr, addr+3, addr+127, 16384)
            top = (addr-2, addr, addr+1, addr+w+2, 16448)
            cases = (((addr, l, t), (s,)) for s, l, t in itertools.product(dirs, left, top))
            check(baseline, guard, name, cases)
        for name in UNITS['vp8dsp']:
            dirs = (-32, -1, 0, 1, 7, 8, 32)
            bases = (addr - 2, addr, addr + 1, addr + 17, 16384)
            cases = (((addr, s), (ds, ss, h, m, m)) for ds, ss, h, s, m in
                     itertools.product(dirs, dirs, (0,1,4,16), bases, (2,4,6)))
            check(baseline, guard, name, cases)
if __name__ == '__main__':
    main()
