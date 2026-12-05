# asmverify

Bounded equivalence of AArch64 NEON functions against their scalar C
reference. Both sides are machine code from the same FFmpeg build. asmverify
executes each one symbolically on a fixed block size and stride, then asks
Bitwuzla whether any input in the stated domain makes the output bytes differ.
The answer is `EQUIVALENT`, `DIFFERENT` with a witness input, or `TIMEOUT`.

## Build

Needs `llvm-config-21` (clang 21 and the LLVM development files) and
`bitwuzla` on `PATH`.

    make

Variables:

| Variable | Default | Used for |
|---|---|---|
| `LLVM_CONFIG` | `llvm-config-21` | building asmverify |
| `ASMVERIFY_SOLVER` | `bitwuzla` | solver binary, environment variable or `--solver` |
| `A64_PREFIX` | `aarch64-linux-gnu-` | AArch64 cross toolchain prefix |
| `QEMU` | `qemu-aarch64` | `qemu-user`, for the differential runs |
| `FFMPEG_BUILD` | none | configured AArch64 FFmpeg build tree with `libavcodec/mathtables.o` built |
| `FFMPEG_SRC` | `$(FFMPEG_BUILD)/src` | FFmpeg source tree of that build |
| `FIX_DIFF` | `../bugs/h264pred-aarch64/widen.diff` | patch applied to `h264pred_neon.S` for the fixed case |

`make` and the normalizer, guard and lane checks work without FFmpeg. Every other `check` target links its own
case files and qemu harnesses under `build/` from FFmpeg objects, so it needs
`FFMPEG_BUILD`. `cases/build.sh BUILD_DIR` copies the linked case files to
`cases/*.elf` for running single cases. They are compiled FFmpeg code and are
not kept in the repository.
The results below were produced with Bitwuzla 0.9.1.

## Run one case

After `cases/build.sh BUILD_DIR`:

    ./asmverify cases/h264idct.elf \
        --ref ff_h264_idct_add_8_c --asm ff_h264_idct_add_neon \
        --region 32 --ptr 0 --stride 8 --sample-bits 8 --max 255 \
        --block 32 --block-bits 16 --h264-transform 4

`--region` is the size of the destination buffer, `--ptr` the offset of the
block in it and `--stride` the row stride (negative is allowed). `--max` bounds
the pixel samples. `--block` and `--block-min`/`--block-max` describe a second
input buffer, such as IDCT coefficients, and `--arg W4=0:7` makes a register
argument symbolic within a range. `--run SYM` executes one function on the
input read from stdin, for comparing with qemu. `--confirm` re-asks with a
second solver configuration. `--witness FILE` writes the counterexample.
The command lines for every published case are in `qemu/*.sh`.

`make check` runs everything below plus the soundness checks: instruction
lanes against qemu, differential runs of the interpreter against qemu on the
witnesses and on random inputs, planted bugs in the C reference, in one NEON
function and in asmverify that must be caught, and broken solvers that must be reported as
errors. Run it with `-j`; it is solver-heavy.

## What a verdict means

`EQUIVALENT` holds for the sizes, strides and input domain of that run, not
for the function in general. The size, stride, pixel range, and any bound on
the second buffer or on register arguments are part of the claim. Negative
and positive strides are separate runs. Functions are checked at the block
sizes listed below.

The instruction model is checked against qemu on generated lane tests and on
the witnesses. The qemu results for the same harnesses were also reproduced
on a Cortex-A76. A solver can also be wrong. `--confirm` asks a second configuration, and the
broken-solver checks make sure a solver error is reported as one. `TIMEOUT` is no answer.

`normalize.cpp` rewrites the expression graph before it goes to the solver.
Those rewrites are trusted. They are fuzz-tested against direct evaluation
(`tests/normalize.cpp`) and a planted off-by-one in one rewrite is caught.
`--raw` sends the outputs to the solver without them. The interpreter still
uses them to decide branches and addresses.

## Results

Counts are from one `make check`: 103 `EQUIVALENT`, 12 `DIFFERENT` and 3
`TIMEOUT` verdict lines in the log. The 12 `DIFFERENT` are the 3 upstream plane
results, the 4 full-range IDCT results and 5 that are meant to differ: one
solver fixture, three planted bugs in the C reference and one in the NEON. The 3 `TIMEOUT` are
the two 8x8 IDCT box runs and one solver fixture.

| Family | Result |
|---|---|
| h264pred, 10 bit, 16x16 and 8x8 | dc, top dc, horizontal, vertical and 8x8 horizontal are `EQUIVALENT` at strides 32, 48 and -48. Upstream `ff_pred16x16_plane_neon_10` is `DIFFERENT` at all three: `7 * (b + c)` is computed in 16 bits. With the fix in `bugs/h264pred-aarch64/widen.diff` it is `EQUIVALENT` at all three. |
| H.264 IDCT, 8 bit | `idct_add` (4x4) and `idct8_add` (8x8) are `EQUIVALENT` under `--h264-transform` at strides 8, 16 and -16. Over the full 16-bit coefficient range both are `DIFFERENT`, as expected. `idct_dc_add` and `idct8_dc_add` are `EQUIVALENT` over the full range. A per-coefficient box (4x4: 2674, 8x8: 602) is `EQUIVALENT` for 4x4 and `TIMEOUT` at 20 s for 8x8. |
| H.264 chroma MC, 8 bit | `put` and `avg` at widths 2, 4 and 8 (12 functions, C and NEON): 1920 runs, all `EQUIVALENT`. All x and y in 0 to 7 (x=y=0, one of them zero, both nonzero), h of 2, 4, 8 and 16 at stride 16, and h 4 at stride -16. |
| H.264 qpel, 8 bit | 32 function pairs (8x8 and 16x16, put and avg, selected quarter-sample positions): 64 runs, one per pair and stride sign, all `EQUIVALENT`. |

The transform domain (`--h264-transform`) is narrower than every stream a
conforming decoder has to accept, so the IDCT results hold only inside it.
The 8x8 box bound is the one the solver does not finish at the 20 s limit, so
the 8x8 IDCT has no result over a plain per-coefficient bound.

## Layout

| Path | Contents |
|---|---|
| `main.cpp`, `machine.cpp`, `neon.cpp`, `scalar.cpp` | ELF loader, symbolic machine, NEON and scalar instruction models |
| `expr.cpp`, `normalize.cpp`, `solver.cpp` | expression graph, rewrites, Bitwuzla driver |
| `h264.cpp` | H.264 transform bounds |
| `qemu/` | check scripts, case lists (`*.def`), harnesses, make fragments, fake solvers |
| `tests/` | normalizer fuzz test, transform bound test |
| `cases/` | `build.sh`, which puts the linked AArch64 case files here |
