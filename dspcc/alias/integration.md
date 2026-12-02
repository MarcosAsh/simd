# Row versioning in the FFmpeg build

All 16 cause 1 rows ran faster in the full FFmpeg build. SAO improved by 3.83× to 4.54×, VP8 H6 and V6 by 2.53× and 2.72×, and VP9 TM16 and TM32 by 7.00× and 12.14×. Full checkasm and FATE produced the same results as plain clang.

## Pass

`dsp-version` runs after the instruction folds at vectorizer start. It recognizes an entered, counted row loop with contiguous byte stores. The rows can contain a single pixel loop with a bounded i16 lookup or a straight-line sequence of 8 to 64 column stores. The matcher uses the loop and address expressions in the IR. [Pass](../plugin/RowVersion.cpp)

Run the pass on scalar IR with

```sh
opt-21 -load-pass-plugin=plugin/libdsp.so -passes=dsp-version -verify-each -S input.ll -o -
```

The guard checks the arithmetic for half-open byte ranges and compares the destination with each source hull over the entire block. A negative stride, overflow, overlap, height below four, or width below eight takes the original loop. Unknown memory effects or unbounded conflicting accesses prevent cloning. Only the clone gets a destination alias scope. The guard reads no pixels or table entries.

VP9's corner byte is already loaded before the guard. The check covers the top and left bytes that the loop still reads. For SAO, the largest entry in a definitive constant class-map initializer bounds the offset table. A valid call can expose fewer bytes than that conservative range.

The pass versions at most one top-level loop per function. It skips cold and size-optimized functions and loops whose preheader runs less than about once per 64 function entries. The current matcher requires a 64-bit integral default address space with byte and halfword allocation sizes of one and two. Existing scoped alias metadata and live-outs outside LCSSA also prevent cloning.

## Build and correctness

FFmpeg `6efe500d2e9`, Ubuntu clang 21.1.8, `-O3 -march=native`, Core Ultra 7 155H. Both new builds used Build B's configuration with `--enable-ffmpeg --enable-ffprobe` added to its `--disable-programs` setting. The plain FATE control used `--cc=clang`. The candidate used `--cc=dspcc/dspcc`. Checkasm timing and the three seeded correctness controls used the original `measure/build-B`.

`make check` passed all 22 tests. Clang emitted a guarded clone for each of the four C test kernels. Their output matched `-O0` in 565 whole-buffer comparisons. The IR tests cover both one-byte overlap and adjacency, checked arithmetic, negative strides, an unknown call, an unknown table, existing noalias, exit PHIs and an escaping token. [Tests](../plugin/test/version)

An escaping coroutine token initially produced invalid IR because LLVM's default LCSSA check ignores tokens. The pass now excludes calls outside its supported vectorizable intrinsics and checks token live-outs. FFmpeg was rebuilt from scratch with the fix.

The final HEVC and VVC objects each passed 3,600 comparisons against the corresponding Build B function. The VP8 H6 and V6 objects passed 2,940 apiece, and VP9 TM16 and TM32 passed 200 apiece. All 13,480 comparisons checked the whole buffer. Both SAO functions also ran with a protected page after their single readable offset entry, at heights two and five. The five-row case is eligible for the fast path. [Object tests and logs](../ffbuild-dspcc/acceptance/logs)

LLVM verification and a vectorizer replay on five saved FFmpeg IR inputs found vector loads and stores for SAO and both TM sizes. The VP8 fast paths vectorized the tap loads and products. Their crop-table stores stayed scalar. Code size increased from 510 to 2,508 bytes for each SAO function, 917 to 1,516 for H6, 1,109 to 1,646 for V6, 580 to 2,193 for TM16 and 1,124 to 1,601 for TM32. [IR counts](../ffbuild-dspcc/acceptance/logs/row-version-snapshots.tsv) · [Symbol sizes](../ffbuild-dspcc/acceptance/logs/row-version-symbols.tsv)

| Test | dspcc | Plain clang |
|---|---:|---:|
| Full checkasm, seed 12345 | 15,482/15,482 | 15,482/15,482 |
| Full checkasm, seed 67890 | 15,482/15,482 | 15,482/15,482 |
| Full checkasm, seed 424242 | 15,482/15,482 | 15,482/15,482 |
| FATE with samples unset | 2,955/2,959 | 2,955/2,959 |
| FATE filter targets | 480/480 | 480/480 |
| FATE checkasm targets | 98/98 | 98/98 |
| FATE recipes explicitly using lavfi | 83/83 | 83/83 |

Both `make -j20 checkasm` and `make -j20 all ffmpeg ffprobe` succeeded in the fresh dspcc build. All 2,959 names from `make fate-list` have a result in each build. Four MOV tests tried to open external files and exited 254 in both builds. For each test, stdout, reference-diff contents and the error message agreed. `make fate` returned 2. The hardware-device test returned success after skipping unavailable VDPAU, VAAPI and DRM devices. [Per-target comparison](../ffbuild-dspcc/acceptance/logs/fate-comparison.txt) · [Failure details](../ffbuild-dspcc/acceptance/logs/fate-failure-details.txt)

| Missing file | Affected targets |
|---|---|
| `/cover_art/Owner-iTunes_9.0.3.15.m4a` | `fate-mov-cover-reenc-keeps-audio-format-tags`, `fate-mov-reenc-delete-format-metadata` |
| `/qt-surge-suite/surge-2-16-B-twos.mov` | `fate-mov-reenc-delete-stream-metadata`, `fate-mov-reenc-delete-stream-metadata-global-tag` |

A concurrent `make fate-list` raced the first plain-Clang link. After `strip` rejected `ffmpeg_g`, a serial relink produced the control used for FATE. The first dspcc FATE run stopped when the coroutine fix was ready. The final run repeated every target. The two dspcc builds produced identical `ffmpeg`, `ffprobe` and checkasm executables. [Plain relink](../ffbuild-dspcc/acceptance/logs/plain-build-retry.log) · [Final binaries](../ffbuild-dspcc/acceptance/logs/final-binaries.sha256)

## Timings

Each entry is the median of three overhead-adjusted checkasm C estimates in RDTSC ticks per call. Speedup divides the Build B median by the dspcc median. All six full-suite benchmark processes used seed 12345, the default 1,000 µs target, and `taskset -c 6`. CPU 6 is a P-core thread with CPU 7 as its SMT sibling. The run order was B, dspcc, dspcc, B, B, dspcc. [Topology and benchmark inputs](../ffbuild-dspcc/acceptance/bench/environment.txt) · [Per-run CPU counters](../ffbuild-dspcc/acceptance/bench/run-order.jsonl)

| Cause 1 function | Build B ticks | dspcc ticks | Speedup |
|---|---:|---:|---:|
| `hevc_sao_edge_16_8` | 9,070.2 | 2,366.8 | 3.83× |
| `hevc_sao_edge_32_8` | 37,270.6 | 8,561.8 | 4.35× |
| `hevc_sao_edge_48_8` | 83,114.2 | 18,492.6 | 4.49× |
| `hevc_sao_edge_64_8` | 148,063.0 | 32,643.3 | 4.54× |
| `vp8_put_epel8_h6` | 1,948.3 | 769.2 | 2.53× |
| `vp8_put_epel8_v6` | 2,090.6 | 770.0 | 2.72× |
| `vp9_tm_16x16_8bpp` | 1,789.6 | 255.5 | 7.00× |
| `vp9_tm_32x32_8bpp` | 7,288.6 | 600.2 | 12.14× |
| `vvc_sao_edge_16_8` | 9,521.6 | 2,365.2 | 4.03× |
| `vvc_sao_edge_32_8` | 37,246.4 | 8,752.2 | 4.26× |
| `vvc_sao_edge_48_8` | 88,189.0 | 20,152.7 | 4.38× |
| `vvc_sao_edge_64_8` | 151,629.0 | 36,521.0 | 4.15× |
| `vvc_sao_edge_80_8` | 237,847.0 | 58,090.6 | 4.09× |
| `vvc_sao_edge_96_8` | 344,753.0 | 79,520.6 | 4.34× |
| `vvc_sao_edge_112_8` | 466,061.0 | 112,227.0 | 4.15× |
| `vvc_sao_edge_128_8` | 607,937.0 | 149,303.0 | 4.07× |

To identify fold matches, I replayed Build B's compile commands for 94 translation units with a diagnostic copy of the plugin. The DWARF compilation unit for each registered address distinguished identically named static functions from different template instantiations. The timings cover the complete registered C function. [Traced matches](../ffbuild-dspcc/acceptance/trace/checked-folds.tsv)

| Fold in registered C function | Registered | Timed | Resolved ratios | Median speedup across resolved functions |
|---|---:|---:|---:|---:|
| Avg4 + Filter3 | 1 | 1 | 1 | 0.88× |
| Filter3 | 43 | 43 | 43 | 0.97× |
| SatArith | 153 | 151 | 151 | 1.02× |

| Selected fold match | Build B ticks | dspcc ticks | Speedup |
|---|---:|---:|---:|
| `idct4_dc_add_8bpp` | 32.2 | 15.8 | 2.04× |
| `vp9_diag_downleft_32x32_8bpp` | 1,317.0 | 1,071.6 | 1.23× |
| `pred4x4_horizontal_up_rv40` | 55.6 | 63.5 | 0.88× |

| Additional arithmetic probe with no direct fold match | Build B ticks | dspcc ticks | Speedup |
|---|---:|---:|---:|
| `scene_sad8` | 77,789.3 | 71,460.2 | 1.09× |
| `addition` | 6,335.3 | 6,082.8 | 1.04× |
| `hevc_dequant_32x32_8` | 5,966.9 | 4,231.1 | 1.41× |

Checkasm timed 195 of the 197 fold-matched registrations. It gave no timing for `vc1dsp.vc1_h_loop_filter4` or `vc1dsp.vc1_v_loop_filter4`. Among the resolved fold rows, `vp9_diag_downright_4x4_8bpp` had the lowest ratio (0.63×) and `vc1dsp.vc1_inv_trans_8x8_dc` the highest (3.79×). Each input shape counts once in the fold medians. The TSV contains all 16 cause 1 rows and all 197 direct fold registrations, including every repeat and any unresolved measurements. The build directory also contains results for all 6,748 timed C functions. [Per-function results](integration.tsv) · [Full-suite results](../ffbuild-dspcc/acceptance/bench/c-speedups.tsv)

The SMT sibling was busy 99.0% of the time in the median run (range 80.5% to 99.8%). One startup set an implausible target of 111.9 billion ticks per millisecond and timed out. Overlapping retries on CPU 6 invalidated three other timing runs. A single locked runner completed the rotation after both earlier processes exited. All six retained runs passed checkasm. Ratios are blank when a repeat is missing, the adjusted estimate is nonpositive or clamped, or the raw timing interval reaches the no-op interval. Across the 16 cause 1 rows, the median three-run range divided by the row median was 7.8% for Build B and 7.1% for dspcc. [Benchmark logs](../ffbuild-dspcc/acceptance/bench) · [Excluded attempts](../ffbuild-dspcc/acceptance/bench-interrupted)

## Files and line counts

| File | Added | Removed |
|---|---:|---:|
| `.gitignore` | 1 | 0 |
| `Makefile` | 3 | 2 |
| `plugin/DSPIdioms.cpp` | 6 | 0 |
| `plugin/RowVersion.cpp` | 483 | 0 |
| `plugin/RowVersion.h` | 16 | 0 |
| `plugin/test/version/ffmpeg.ll` | 23 | 0 |
| `plugin/test/version/lookup.ll` | 118 | 0 |
| `plugin/test/version/kernels.h` | 64 | 0 |
| `plugin/test/version/runtime.c` | 115 | 0 |
| `alias/integration.tsv` | 214 | 0 |
| `alias/integration.md` | 115 | 0 |

The implementation adds zero comments. All 75 comment lines in the new tests are lit or FileCheck directives. The FFmpeg clone is clean. Build products and raw logs are under the ignored `ffbuild-dspcc/` directory.
