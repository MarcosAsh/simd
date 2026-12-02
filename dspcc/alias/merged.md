# FFmpeg verification of bcdb065

## Correctness

FFmpeg `6efe500d2e9` was built from scratch with the merged plugin, Ubuntu Clang 21.1.8 and `-O3 -march=native`. The configure options matched the earlier dspcc build. The plain control used the same configuration with `--cc=clang`. Both builds enabled ffmpeg and ffprobe. The plain executable and libraries came from the saved acceptance build. All test results below are from fresh runs with external samples unset.

| Test | Plain clang | Merged dspcc |
|---|---:|---:|
| Full checkasm, seed 12345 | 15,482/15,482 | 15,482/15,482 |
| Full checkasm, seed 67890 | 15,482/15,482 | 15,482/15,482 |
| Full checkasm, seed 424242 | 15,482/15,482 | 15,482/15,482 |
| FATE | 2,955/2,959 | 2,955/2,959 |
| FATE filter | 480/480 | 480/480 |
| FATE checkasm | 98/98 | 98/98 |
| FATE recipes using lavfi | 83/83 | 83/83 |

The three pairs of checkasm logs matched byte for byte. Every FATE target returned the same status. Four MOV tests exited 254 and `make fate` exited 2 in both builds. VDPAU, VAAPI and DRM were unavailable and the hardware-device test skipped all three.

| Missing sample | Targets |
|---|---|
| `/cover_art/Owner-iTunes_9.0.3.15.m4a` | `fate-mov-cover-reenc-keeps-audio-format-tags`, `fate-mov-reenc-delete-format-metadata` |
| `/qt-surge-suite/surge-2-16-B-twos.mov` | `fate-mov-reenc-delete-stream-metadata`, `fate-mov-reenc-delete-stream-metadata-global-tag` |

The four failures had identical stdout and reference differences. Their raw logs differed in the configure compiler name, process addresses and diff timestamps. [Build and test logs](../ffbuild-dspcc/acceptance/merged/logs) · [Every FATE target](../ffbuild-dspcc/acceptance/merged/logs/fate-by-target.tsv) · [Complete raw failure diffs](../ffbuild-dspcc/acceptance/merged/logs/fate-failures-raw.diff)

## Fold changes

Replaying the merged plugin on 94 checkasm translation units reproduced all 197 fold registrations. They share 74 C functions. Each of the 477 SatArith matches in those functions was a clipped bias. The six C functions for the 16 requested row benchmarks form a separate group. [Merged fold sites](../ffbuild-dspcc/acceptance/merged-trace/sites.tsv)

On x86, Filter3 and Avg4 now run after vectorization and require a fixed byte vector that TTI considers legal. This lets a scalar tail keep its original multiply-add-shift expression. In VP9 diagonal-downright 4×4, the early fold added 16 byte complements and 16 zero extensions without emitting a packed average. The fix restores all 61 original instructions. In HEVC reference filtering, it removes 45 executed scalar complements at each tested size and keeps four packed averages on the 32×32 input. The AVX2 streaming test kernels still use 13 instructions per 32 outputs for Filter3 and 18 for Avg4. [Filter paths](../ffbuild-dspcc/acceptance/merged-trace/filter/paths.tsv) · [Early-fold option](../README.md)

For straight-line clipped bias, the pass now requires enough uses of the bias to fill the target's minimum vector register. This is 16 uses for an 8-bit pixel on this CPU. A different residual at every pixel used to incur the clamp and positive/negative split at every pixel. A common DC offset can share that work. The fix drops 268 of 477 matched bias sites and retains the DC folds in H.264, RV34, VC1, VP3 and VP8. Loop-invariant biases still use the loop path. The fixed pass matches 33 clipped-bias registrations and three HEVC reference-filter registrations. [Fixed matches](../ffbuild-dspcc/acceptance/fixed-trace/checked-folds.tsv)

Of 47 initial regressions under the paired timing rule, 44 showed extra work in the executed fold or worse code for its surrounding computation. Two HEVC angular modes skipped the folded block but incurred extra spill traffic. The last was VP9 DCT32 sub2. That input skips the DC fold and executes the same 33,347 instructions apart from one NOP encoding. The hottest loop changed alignment. Its contribution to the measured difference is unresolved. [Instruction paths](../ffbuild-dspcc/acceptance/merged-trace/path-probe/paths.tsv) · [HEVC spills and reloads](../ffbuild-dspcc/acceptance/merged-trace/angular/spills.tsv)

## Measurements

Each stock run pinned checkasm to P-core thread 10 on the Core Ultra 7 155H. A 250 ms preflight sampled `/proc/stat` on CPU 10 and its sibling, CPU 11. Five pairs per test/function pattern alternated the order of plain and candidate. All pairs used seed 12345 and `--duration=5000` µs, five times the stock default. Each value is checkasm's overhead-adjusted C estimate in RDTSC ticks per call. Runs with a clamped estimate or a raw interval overlapping the no-op interval do not give a resolved ratio.

The runner discarded both sides of a pair if either run exceeded 5% sibling occupancy, or if a sampled window of at least 18 scheduler ticks exceeded 15%. It also checked calibration and preemption. The package ran hot. In the initial stock sweep the median temperature was 100 °C, with samples from 73 to 104 °C. All 240 accepted processes had at most 4.76% sibling occupancy, with a median of zero. The runner rejected 17 attempts for sibling activity and three for calibration. [Raw samples, run order and CPU counters](../ffbuild-dspcc/acceptance/merged-bench)

Checkasm registers two generic VC1 four-pixel loop filters for correctness only. Their best-case and worst-case registrations have stock timings. For the two generic rows, a private copy of the test driver also calls `bench_new` on the final eight seeded random blocks and quantizers. Each measurement repeats on the already filtered block. Plain, merged and fixed used the same supplemental driver object. [Driver diff](../ffbuild-dspcc/acceptance/checkasm-vc1/driver.diff)

The speedup is the median of the paired plain/dspcc ratios. The spread gives their minimum and maximum. A regression requires a median below 0.97× and a maximum below 1.00×. The full table also gives the separate build medians, their quotient and the individual repeats. The quotient flags HEVC 16×16 vertical mode 34 at 0.9695×, where the paired median is 0.9789×. Its active path skips the fold and reloads the stack 17 times versus twice in plain clang. VP9 vertical-right 32×32 crosses only under the paired rule (0.9544× paired, 0.9720× by quotient). The two definitions flag 48 distinct registrations between them in the initial build.

## After the fix

The fixed build was screened the same way and eight registrations crossed the threshold. Each was rerun with nine pairs at `--duration=10000`. Six of them came back between 0.98× and 1.02× with a maximum above 1.00×: VP9 horizontal-down 16×16, horizontal-up 16×16 and 8×8, vertical-right 4×4, and the 16×16 sub12 and 32×32 sub2 inverse DCTs.

The two VP3 vertical loop filter registrations stayed slow, at 0.90× and 0.94×. Both call `vp3_v_loop_filter_8_c`, which no longer matches any fold. Its disassembly is the same in the plain and fixed objects. The function starts at 0x3b8bf0 in the plain checkasm and at 0x3bc800 in the fixed one, so the difference comes from where the linker put it. [Confirmation runs](../ffbuild-dspcc/acceptance/merged-bench/after-confirm/summary.tsv)

The review after these measurements changed the straight-line bias rule to count clipped pixel sums instead of every use of the bias, and to accept a constant bias. The 94 checkasm translation units compile to the same assembly with the measured plugin and the reviewed one.
