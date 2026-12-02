# Why LLVM 21 misses the FFmpeg rows

The runtime-check budget explains none of the 16 rows. For 12 SAO sizes, Loop Access Analysis (LAA) can bound the destination and three source streams. It cannot form a range for the offset-table load. In the four VP rows, the useful vectorization runs across straight-line operations within one row. LLVM's loop vectorizer (LV) sees the loop over rows. Its runtime checks do not give the later SLP vectorizer an alias proof for the scalar row body.

## Per-function results

All speedups are relative to the fresh build B control. The guard column times the standalone plugin for SAO and the guarded C copy for VP. The percentage is the fraction of excess ticks over assembly removed, `(B - guarded)/(B - asm)`. The last column times the SAO table qualifier plus five full-precision register selections.

| Checkasm function | B loop and missed analysis | B / asm ticks | Limits × | Restrict × | Guard × (gap closed) | Select × |
|---|---|---:|---:|---:|---:|---:|
| `vp9_tm_32x32_8bpp` | y 305, unidentified PHI | 6,192 / 124 | 1.02 | 11.30 | 11.05 (93%) |  |
| `vvc_sao_edge_96_8` | x 70, cannot identify array bounds | 342,563 / 5,020 | 1.03 | 4.59 | 4.79 (80%) | 8.20 |
| `vvc_sao_edge_32_8` | x 70, cannot identify array bounds | 37,135 / 597 | 0.98 | 4.55 | 4.58 (79%) | 8.19 |
| `vvc_sao_edge_128_8` | x 70, cannot identify array bounds | 581,785 / 8,298 | 1.02 | 4.32 | 4.32 (78%) | 7.43 |
| `vvc_sao_edge_64_8` | x 70, cannot identify array bounds | 152,274 / 2,245 | 1.07 | 4.40 | 4.70 (80%) | 8.29 |
| `vvc_sao_edge_112_8` | x 70, cannot identify array bounds | 462,989 / 6,755 | 1.04 | 4.40 | 4.42 (78%) | 8.08 |
| `vvc_sao_edge_48_8` | x 70, cannot identify array bounds | 87,662 / 1,505 | 1.06 | 4.57 | 4.91 (81%) | 8.29 |
| `vvc_sao_edge_80_8` | x 70, cannot identify array bounds | 238,498 / 4,015 | 1.06 | 4.59 | 4.80 (80%) | 8.25 |
| `hevc_sao_edge_32_8` | x 70, cannot identify array bounds | 35,821 / 856 | 1.01 | 4.43 | 4.33 (79%) | 7.84 |
| `hevc_sao_edge_16_8` | x 70, cannot identify array bounds | 8,750 / 238 | 1.00 | 4.21 | 3.97 (77%) | 7.06 |
| `hevc_sao_edge_48_8` | x 70, cannot identify array bounds | 81,511 / 1,819 | 1.02 | 4.51 | 4.34 (79%) | 8.07 |
| `hevc_sao_edge_64_8` | x 70, cannot identify array bounds | 145,217 / 2,276 | 1.01 | 4.58 | 4.17 (77%) | 8.17 |
| `vp9_tm_16x16_8bpp` | y 273, unidentified PHI | 1,521 / 76 | 1.01 | 6.85 | 6.47 (89%) |  |
| `vvc_sao_edge_16_8` | x 70, cannot identify array bounds | 9,060 / 236 | 0.99 | 3.87 | 4.32 (79%) | 7.57 |
| `vp8_put_epel8_v6` | y 569, unidentified PHI and bounds | 1,845 / 149 | 1.01 | 2.59 | 2.64 (68%) |  |
| `vp8_put_epel8_h6` | y 564, unidentified PHI and bounds | 1,845 / 152 | 1.02 | 2.44 | 2.62 (67%) |  |

The shared SAO line is in `h26x/h2656_sao_template.c`. The VP8 locations are macro expansions in `vp8dsp.c`. VP9 locations are in `vp9dsp_template.c`. The full optimization records retain Clang's pass names and source columns. [SAO rows](sao/rows.tsv) · [VP8 remarks](vp/baseline/vp8dsp.target.yaml) · [VP9 remarks](vp/baseline/vp9dsp_8bpp.target.yaml)

## What LLVM can prove

**SAO, eight VVC widths and four HEVC widths.** Both translation units instantiate `sao_edge_filter_8`. The pixel loop starts at line 70. The diagnostic points at line 74, column 22, the destination assignment. ScalarEvolution gives backedge counts of `width-1` and `height-1` on the entered loops. The destination advances by one byte per pixel. The offset address is `base + 2*zext(load edge_idx[class])`. Its index changes with the pixels, and its exit value is unknown. LLVM sees the zero-extended byte in [0,255]. Reading the constant initializer gives a much tighter bound of [0,4]. All possible offset reads fit in ten bytes. [Pre-LV IR](sao/vvc-baseline.ll) · [ScalarEvolution](sao/vvc-baseline.scev)

With partial checks enabled, LAA lists three destination checks, against the center pixel and its two neighbors, and marks the set incomplete. The normal analysis abandons versioning. The row loop at line 69 contains the pixel loop and LAA reports that it is not innermost. Giving only the table argument `noalias` completes the same three checks and produces VF16, interleave count one. In the resulting machine code, LLVM has already hoisted the pixel overlap comparisons out of the row loop. Supplying just `!range [0,5)` on the class-map load still fails. [Partial checks](sao/vvc-baseline.partial) · [Table-only restrict](sao/vvc-restrict.partial) · [LLVM 21.1.8 bounds failure](https://github.com/llvm/llvm-project/blob/llvmorg-21.1.8/llvm/lib/Analysis/LoopAccessAnalysis.cpp)

Tagging just the table load and destination store leaves the source streams in the same may-alias set. LAA still rejects the lookup. Proving that the destination misses the source hull as well as the table lets the pass separate all four reads from the store. The fast clone then vectorizes without additional LV memory checks. Read-only streams can overlap one another. [Metadata experiments](sao/scopes.tsv) · [Alias sets](sao/aliassets.txt)

**VP9 true motion, 16×16 and 32×32.** The C already spells out each column. The only loop left at LV carries a destination pointer incremented by runtime `stride`. LLVM reports `NonReductionValueUsedOutsideLoop` when it fails to classify this pointer PHI. Enabling `-lv-strided-pointer-ivs` removes that diagnostic. LAA can build two checks, against top and left, under the predicate `stride == 1`. Even with that predicate, adjacent rows would write overlapping columns. Raising the dependence *recording* limit reveals backward store dependences. Checkasm passes a stride equal to the block width. The profitable order keeps rows sequential and packs adjacent columns. [LAA on TM16](vp/baseline/tm_16x16_c.laa) · [PHI classification in LLVM 21.1.8](https://github.com/llvm/llvm-project/blob/llvmorg-21.1.8/llvm/lib/Transforms/Vectorize/LoopVectorizationLegality.cpp#L770-L818)

**VP8 six-tap filters, horizontal and vertical.** Clang fully unrolls the eight-iteration pixel loop before LV. The remaining row loop has runtime-stride source and destination pointer PHIs. It also emits `CantIdentifyArrayBounds`. Accepting strided pointer IVs removes the PHI diagnostic and leaves the bounds failure. Replacing just the eight data-dependent `ff_crop_tab` indices with constants in analysis-only IR removes the bounds failure and exposes store dependences on the row axis. In the real code the table clips the filter sum. A destination store can also change a later tap read when the pixel buffers overlap. [VP8 optimization record](vp/baseline/vp8dsp.target.yaml) · [IR isolation experiments](vp/isolation.tsv)

In all four VP functions, destination `restrict` allows the SLP vectorizer to schedule adjacent stores together while the row loop stays scalar. Its estimated tree costs are -41 for H6, -75 for V6, -90 for TM16 and -186 for TM32. These numbers are compiler estimates. Applying checked-region scopes at vectorizer start also packs the columns in all four functions, without another LICM pass. This last probe measures code generation only. [VP8 SLP decisions](vp/restrict/vp8dsp.target.yaml) · [VP9 SLP decisions](vp/restrict/vp9dsp_8bpp.target.yaml) · [Hook results](vp/hook/results.tsv)

## Benchmarks and controls

Ubuntu clang 21.1.8, FFmpeg `6efe500d2e9`, build B's `-O3 -march=native` object recipes. All four original translation units were compiled with `-Rpass-missed=loop-vectorize -Rpass-analysis=loop-vectorize -Rpass=loop-vectorize`. The recompiled SAO objects and all four VP hot symbols match B byte for byte. [SAO command](sao/vvc-baseline.cmd) · [SAO object hashes](sao/objects.sha256) · [VP8 command](vp/baseline/vp8dsp.cmd) · [VP symbol hashes](vp/symbol-bytes.tsv)

The limits run used `-mllvm -runtime-memory-check-threshold=128 -mllvm -vectorize-memory-check-threshold=128`. Stock settings are 8 and 128. The threshold executable is byte-identical to its baseline in each family. Timing those identical binaries produced ratios from 0.98 to 1.07. Raising either limit separately or both to 512 still failed in the SAO IR replay. Either or both at 1,024 reproduced the four VP symbols byte for byte. [Installed defaults](bench/environment.txt) · [Executable hashes](bench/programs.sha256) · [SAO replay](sao/knobs.txt)

Each timing is the median of five checkasm `adjustedCycles.mode` estimates in RDTSC ticks per call. Speedups divide medians. Each process used `taskset -c 6`, seed 12345, `--bench --json --duration=10000` on the Core Ultra 7 155H. CPU 6 is a P-core thread paired with CPU 7. The assembly column uses fresh measurements of the ISA ranked fastest in the original TSV. SAO and VP9 time square blocks. Checkasm first registers the VP8 width-8 six-tap functions at height 16. [CPU topology](bench/topology.txt) · [VP8 harness](../measure/ffmpeg/tests/checkasm/vp8dsp.c) · [Original ranking](../measure/gap.tsv)

The benchmark table uses the five-variant SAO rotation (`joint`) and the four-variant VP rotation (`main`). CPU 7 was busy for a median 100% of those runs. Earlier SAO rotations on the same core gave 3.2 to 8.9× for table-only restrict and 3.9 to 4.8× for the plugin. Some invocations stalled before printing benchmark results. One startup was interrupted manually and 10 timed-out process attempts were retried. All recorded runs completed with zero failed checks. Each reported C and assembly raw lower bound exceeded the no-op upper bound.

For VVC32 the joint run gave 37,135 ticks for B, 8,159 with the table qualifier, 8,113 with the guarded plugin, 4,534 with the five-entry selection and 597 for AVX2. The 46-tick difference between restrict and the plugin is within the variation of the identical-binary control. The guarded SAO results still take 8.9 to 16.2× the assembly ticks across widths. Median raw batch rates give 3.9 to 5.2× for the same plugin speedups. That sensitivity check takes the median of batches of at least eight calls within each process and subtracts the no-op mode. Per-round spreads, control medians and gap closure for every knob are in the TSVs. These are isolated checkasm timings. Decoder throughput and real-call fast-path frequency were outside the measurement. [Results](bench/results.tsv) · [Individual samples](bench/samples.tsv)

The plugin kept the C files unchanged and passed LLVM's verifier with the fast loop at VF16. The full HEVC and VVC SAO checkasm groups passed 127 checks on each of five seeds. Against B's C functions, 3,600 whole-buffer comparisons per codec covered overlapping buffers, negative and zero strides and varied dimensions. A guard-page test exposed only the selected i16 entry. The VP guarded source copies matched B in 6,280 differential cases. The standalone plugin implements SAO only. [Plugin](proto/README.md) · [Checkasm](bench/proto-checkasm.log) · [HEVC differential](sao/hevc-differential.txt) · [VVC differential](sao/vvc-differential.txt) · [VP differential](vp/guard-test.tsv)

## Reproduction

Run in `alias/` with the neighboring build B and source tree in place.

```sh
for codec in hevc vvc; do
    for variant in baseline threshold restrict select; do
        python3 sao/compile.py "$codec" "$variant"
    done
done
python3 vp/build.py baseline threshold restrict guarded
make -C proto
python3 proto/build.py hevc
python3 proto/build.py vvc
python3 bench/run.py vp baseline threshold restrict guarded --phase=repeat
python3 bench/run.py sao baseline threshold restrict proto select --phase=repeat
python3 bench/summarize.py
```

The link command puts the replacement translation units before build B's static archives. Each family uses the same link order for its controls. Checkasm runs once per filter pattern and variant, in rotating order. The runner resumes completed samples with the same phase name. Choose a fresh name after changing code or flags. [Link command](bench/link.txt) · [Timed run order and CPU counters](bench/order.jsonl) · [Input hashes](bench/inputs.sha256)

The plugin checkasm executable is in `bench/bin/sao-proto`. The benchmark driver relinks the other executables on demand.
