"""Compare original and plugin objects on aliased arguments checkasm does not use."""
import ctypes as ct
import mmap
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
BUILD = HERE.parents[1] / "measure/build-B"


def load_object(path, work):
    obj = work / (path.stem + "-global.o")
    lib = work / (path.stem + ".so")
    env = dict(os.environ, TMPDIR=str(work))
    subprocess.run(["llvm-objcopy-21", "--globalize-symbol=sao_edge_filter_8", path, obj],
                   check=True, env=env)
    subprocess.run(["clang", "-shared", "-Wl,-z,defs,-Bsymbolic", "-o", lib, obj,
                    "libavcodec/libavcodec.a", "libavutil/libavutil.a", "-pthread", "-lm", "-latomic",
                    "-llzma", "-lz", "-lbz2", "-lva-drm", "-lva-x11", "-lva", "-lvdpau",
                    "-lX11", "-ldrm"], cwd=BUILD, check=True, env=env)
    fn = ct.CDLL(str(lib)).sao_edge_filter_8
    fn.argtypes = (ct.c_void_p, ct.c_void_p, ct.c_ssize_t, ct.c_void_p, ct.c_int, ct.c_int, ct.c_int)
    fn.restype = None
    return fn


def overlap_cases(src_stride):
    src = 1536
    dst = 5504
    cases = [(dst, 80, 16), (dst, 0, 16), (dst, -80, 16), (dst, 8, 16)]
    offsets = (-src_stride - 1, -5, -1, 0, 1, 6, src_stride - 1, 2 * src_stride)
    cases.extend((src + k, 80, 16) for k in offsets)
    cases.extend((dst, 80, dst + k) for k in (-10, -8, -2, 0, 2, 8, 16, 42, 80, 166))
    cases.extend([(dst, 80, src), (dst, -80, dst - 80), (src, 0, src)])
    return src, cases


def test(base, plugin, src_stride):
    rng = random.Random(471108)
    src, cases = overlap_cases(src_stride)
    n = 0
    for eo in range(4):
        for w in (0, 1, 3, 4, 8, 15, 16, 17, 31, 32, 63, 64):
            for h in (0, 1, 5):
                initial = rng.randbytes(8192)
                for dst, stride, table in cases:
                    ref = ct.create_string_buffer(initial)
                    sample = ct.create_string_buffer(initial)
                    for fn, buf in [(base, ref), (plugin, sample)]:
                        p = ct.addressof(buf)
                        fn(p + dst, p + src, stride, p + table, eo, w, h)
                    if ref.raw != sample.raw:
                        raise RuntimeError(f"difference for {dst=}, {stride=}, {table=}, {eo=}, {w=}, {h=}")
                    n += 1
    print(f"{n} whole-buffer comparisons passed (4 directions, 12 widths, 3 heights, {len(cases)} layouts)")

    page = mmap.PAGESIZE
    pages = mmap.mmap(-1, 2 * page)
    raw = (ct.c_char * (2 * page)).from_buffer(pages)
    p = ct.addressof(raw)
    pages[page - 2:page] = (14).to_bytes(2, sys.byteorder)
    protect = ct.CDLL(None, use_errno=True).mprotect
    protect.argtypes = [ct.c_void_p, ct.c_size_t, ct.c_int]
    if protect(p + page, page, 0):
        raise OSError(ct.get_errno())
    for fn in (base, plugin):
        source = ct.create_string_buffer(bytes([47]) * 8192)
        dest = ct.create_string_buffer(128)
        fn(ct.addressof(dest), ct.addressof(source) + src, 64, p + page - 2, 2, 64, 2)
        assert dest.raw == bytes([61]) * 128
    print("Guard-page comparison passed (only offset[0] readable, 2 rows of 64 equal pixels)")
    del raw
    pages.close()


if __name__ == "__main__":
    candidate = Path(sys.argv[1]).resolve()
    codec = candidate.stem.split("-")[0]
    src_stride = {"hevc": 192, "vvc": 320}[codec]
    with tempfile.TemporaryDirectory(dir=HERE) as work:
        work = Path(work)
        baseline = load_object(HERE / f"{codec}-baseline.o", work)
        sample = load_object(candidate, work)
        test(baseline, sample, src_stride)
