# simd

Experiments on FFmpeg's DSP code: how fast the C fallbacks can get on
machines with no hand-written assembly for a function, and how well checkasm
tests the assembly that exists.

| Directory | Contents |
|---|---|
| `dspcc/` | Clang 21 with an LLVM pass plugin. It versions row loops behind a runtime overlap check and folds a few integer DSP idioms. Use it as `CC=dspcc`. |
| `ffgaps/` | Tables of every FFmpeg DSP slot and which architectures override it, with the x86 slots missing on AArch64, RISC-V and LoongArch. |
| `asmverify/` | Bounded equivalence checker for AArch64 NEON functions against their scalar C reference, by symbolic execution and Bitwuzla. Covers H.264 intra prediction, IDCT, chroma MC and qpel. |
| `restrict/` | `restrict` on FFmpeg C fallbacks: a 299-function measurement patch, timings from a Raspberry Pi 5 and an Apple M4, and the reduced patch that holds up. |
| `remarks/` | Why the C fallback of each gap slot does not vectorize on AArch64, bucketed from clang's loop-vectorizer remarks. |
| `bugs/` | checkasm input patterns that catch known assembly overflows, and one overflow that is still in FFmpeg. |
| `simdport/` | A tool that drafts AArch64 NEON ports of x86 filter code with an external code generator (codex by default) and accepts only what passes checkasm. |

All FFmpeg results are against commit 6efe500d2e unless a file says otherwise.

## restrict

`sweep.patch` adds `restrict` to 299 C definitions and exists only to be
timed. `sweep-map.tsv` maps each touched function to its checkasm test and
says whether AArch64 assembly exists. `sweep-ratio.sh` turns a timing log
into base/patched ratios of the median times over three runs. The logs and ratios
are `pi5-sweep.*` (Raspberry Pi 5, gcc 14.2 and clang 19) and `m4-sweep.*`
(Apple M4, Apple clang 17).

`keep.patch` is the part that is faster on both machines and where a read of
every caller found no overlapping buffers. Median speedup per family, with
the range over its checkasm rows:

| Family | Pi 5, gcc | Pi 5, clang | M4, clang |
|---|---|---|---|
| VP9 TM | 1.92 (1.03 to 2.14) | 3.30 (1.28 to 4.71) | 3.74 (1.00 to 4.67) |
| H.264 chroma, 9 and 10 bit | 1.40 (1.24 to 1.47) | 1.61 (1.42 to 1.92) | 2.20 (1.77 to 2.69) |
| MPEG-4 qpel | 1.14 (0.92 to 1.42) | 1.16 (0.97 to 1.68) | 1.15 (1.00 to 2.00) |
| CAVS qpel | 1.01 (0.98 to 1.42) | 1.00 (0.88 to 1.41) | 1.00 (0.95 to 1.58) |

VP9 diag_downleft, vert_left and hor_up are also in `keep.patch`. They gain
only at 32x32 with clang: 3.94x, 2.49x and 2.27x on the Pi. Untouched control
functions read 1.00x on the Pi.

`keep.patch` also has Snow `inner_add_yblock`, VP6
`filter_diag4` and VP3 `put_no_rnd_pixels_l2`. These are single checkasm rows
or one size of a family, so the table gives the ratio of the median times
instead of a family median. VP9 TM 32x32 is there for comparison with the
first run. Timings are `pi5-keep2.*` and `m4-keep2.*`.

| Function | Pi 5, gcc | Pi 5, clang | M4, clang |
|---|---|---|---|
| Snow `inner_add_yblock_16` | 3.44 | 4.13 | 5.41 |
| VP6 `filter_diag4` | 1.55 | 1.26 | 1.40 |
| VP3 `put_no_rnd_pixels_l2` | 1.05 | 1.72 | 1.89 |
| VP9 TM 32x32, 8 bit | 2.00 | 4.69 | 3.93 |

Snow's smaller blocks gain less: with clang the 8x8 block is 3.52 on the Pi
and 3.09 on the M4 (its border row 1.26 and 2.56), and 2x2 and 4x4 are
between 0.93 and 2.38. With gcc every
size except 16x16 is between 0.87 and 1.11. Across the 334 untouched
`vp9_put`, `vp9_avg`, `vp9_loop_filter`, `vp9_inv_*`, VP3 loop filter and
VP3 idct rows the geometric mean of base/patched is 1.000 (Pi, gcc), 1.008
(Pi, clang) and 1.006 (M4).

Whole decode of generic clips, user time of patched over base on the clip that
gained most for each format: MPEG-4 qpel 0.91 on the Pi and 0.87 on the M4,
Snow 0.92 and 0.85, VP6 0.96 and 0.98. CAVS is 0.95 on the M4 and inside the
run-to-run spread on the Pi. The VP3, VP9, HEVC and VVC clips are within noise
on both. With `csize.patch` no clip moves outside noise.

Left out of `keep.patch`:

- VC-1 mspel is 1.5x to 4.2x faster on the M4, but `restrict` is not valid
  there. A slice header can switch a P picture to B while the backward
  reference is still the current picture, and source and destination are
  then the same block.
- The threshold filter is 1.4x faster on the M4 and 0.87x with clang on the
  Pi.
- HEVC and VVC SAO edge, VP8 epel, blend, bwdif, GMC and the other VP9
  predictors do not change or are mixed.

## Constant sizes

`restrict/csize.patch` gives the compiler constant block widths. The HEVC
10 and 12-bit and VVC integer-pixel copies call `memcpy` once per row with a
runtime width; one wrapper per width lets the copy inline. FLAC decorrelation
gets one instance per channel count. Output is bit-identical.

| Family | Pi 5, gcc | Pi 5, clang | M4, clang |
|---|---|---|---|
| VVC copy, 4x4 to 16x16 | 5.37 | 4.73 | 9.09 |
| VVC copy, 32x32 to 128x128 | 1.28 | 1.47 | 1.37 |
| FLAC decorrelate, 2 to 8 channels | 4.72 | 5.53 | 4.47 |

`csize-notes.md` has the details. `sweep2.patch` is a second `restrict` sweep
over 98 more definitions taken from the aliasing bucket in `remarks/`. Its
callers have not been checked yet; `sweep2-notes.md` lists what gained. `bench-patch.sh` times any patch on both
machines.

## Why the C is slow

`remarks/summary.md` buckets 1,847 AArch64 gap slots by what clang's loop
vectorizer says about their C fallback. 1,045 already vectorize and x86
assembly is still 1.98x faster at the median. 260 are blocked by possible
aliasing, with a median ratio of 8.55. 223 have no loop at all. The remarks
misfile some functions (VP9 TM is one), so timing decides.

## bugs

See `bugs/README.md`.

## Licence

Apache 2.0, see `LICENSE`. The patches against FFmpeg (`restrict/*.patch` and the
diffs under `bugs/`) are derived from FFmpeg and stay under its licence, LGPL
2.1 or later.
