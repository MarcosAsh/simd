# simd

Experiments on FFmpeg's DSP code: how fast the C fallbacks can get on
machines with no hand-written assembly for a function, and how well checkasm
tests the assembly that exists.

| Directory | Contents |
|---|---|
| `dspcc/` | Clang 21 with an LLVM pass plugin. It versions row loops behind a runtime overlap check and folds a few integer DSP idioms. Use it as `CC=dspcc`. |
| `ffgaps/` | A scanner that lists every FFmpeg DSP slot and which architectures override it, with the x86 slots missing on AArch64, RISC-V and LoongArch. |
| `restrict/` | `restrict` on FFmpeg C fallbacks: a 299-function measurement patch, timings from a Raspberry Pi 5 and an Apple M4, and the reduced patch that holds up. |
| `bugs/` | checkasm input patterns that catch known assembly overflows, and one overflow that is still in FFmpeg. |
| `simdport/` | A tool that drafts AArch64 NEON ports of x86 filter code with an external code generator (codex by default) and accepts only what passes checkasm. |

All FFmpeg results are against commit 6efe500d2e unless a file says otherwise.

## restrict

`sweep.patch` adds `restrict` to 299 C definitions and exists only to be
timed. `sweep-map.tsv` maps each touched function to its checkasm test and
says whether AArch64 assembly exists. `sweep-ratio.py` turns a timing log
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

Left out of `keep.patch`:

- VC-1 mspel is 1.5x to 4.2x faster on the M4, but `restrict` is not valid
  there. A slice header can switch a P picture to B while the backward
  reference is still the current picture, and source and destination are
  then the same block.
- The threshold filter is 1.4x faster on the M4 and 0.87x with clang on the
  Pi.
- HEVC and VVC SAO edge, VP8 epel, blend, bwdif, GMC and the other VP9
  predictors do not change or are mixed.

## bugs

See `bugs/README.md`.
