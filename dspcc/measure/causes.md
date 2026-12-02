# Clang versus x86 SIMD on the Core Ultra 7 155H

Prioritize alias proofs or runtime overlap checks. Missing alias information blocks vectorization in 16 of the top 20 comparable cases. Twelve are sizes of the same 8-bit sample adaptive offset (SAO) edge filter. Its five-entry lookup is the first idiom to target once the memory accesses can be vectorized.

## Top 20

`B/asm` divides the median native C time by the fastest native assembly median. The range is the minimum and maximum within-run ratio for that assembly entry. Each size counts as one row.

| Function | B/asm | Range | ISA | Cause | Build B instruction evidence |
|---|---:|---:|---|---:|---|
| `vp9_tm_32x32_8bpp` | 88.1 | 70.7–89.1 | avx2 | 1 | Clang interleaves top-byte reads, scalar `cmovb` clips and stores. AVX2 loads the top row once, adds words and packs bytes. [C][tm-c] · [asm][tm-asm] |
| `vvc_sao_edge_96_8` | 85.2 | 60.7–115.9 | avx2 | 1 | Clang loads each classified pixel's offset from memory. AVX2 holds all five offsets in a register and issues three YMM `vpshufb` lookups per row. [C][sao-c] · [asm][sao-asm] |
| `vp9_inv_dct_dct_32x32_sub1_add_8` | 82.2 | 33.9–86.9 | sse2 | 4 | Both take the DC shortcut. At stride 32 Clang adds and clips down columns with `cmovb`. Assembly adds contiguous words with `vpaddw` and packs them with `vpackuswb`. [C][dc-c] · [asm][dc-asm] |
| `vvc_sao_edge_32_8` | 73.7 | 69.6–92.9 | avx2 | 1 | Clang emits dependent byte and word table reads. One YMM `vpshufb` selects offsets for the entire row. Qualifying the offset pointer alone enables a 16-lane loop. |
| `vvc_sao_edge_128_8` | 68.6 | 60.5–106.1 | avx2 | 1 | Clang uses scalar `cmp` and indexed loads. Four 32-byte groups use `vpminub`, compare masks and register lookups. |
| `vvc_sao_edge_64_8` | 59.1 | 59.1–75.0 | avx2 | 1 | Clang reloads offsets per pixel. Assembly selects from a preloaded table with `vpshufb` in each of two 32-byte groups. |
| `vvc_sao_edge_112_8` | 56.9 | 52.4–95.0 | avx2 | 1 | Clang's scalar lookup and clamp run across the row. Assembly uses three YMM groups and a final XMM lookup and pack. |
| `vvc_sao_edge_48_8` | 53.4 | 49.9–63.9 | avx2 | 1 | Scalar class and offset loads in C become a YMM and an XMM `vpshufb` using the same five offsets. |
| `vvc_sao_edge_80_8` | 52.7 | 49.3–67.1 | avx2 | 1 | Clang uses a sign-extending offset load per pixel. Assembly shuffles the offsets across two YMM groups and one XMM group. |
| `hevc_sao_edge_32_8` | 52.2 | 51.5–112.9 | ssse3 | 1 | Clang emits scalar `seta`/`sbb` and two indexed table reads. Assembly selects offsets in two 16-byte groups. [HEVC widths][hevc-widths] |
| `hevc_sao_edge_16_8` | 49.9 | 49.3–110.3 | ssse3 | 1 | Clang walks the same scalar loop. One XMM `vpshufb` selects all offsets and `vpackuswb` clips the row. |
| `hevc_sao_edge_48_8` | 48.8 | 41.6–87.4 | ssse3 | 1 | Clang loads each offset after its class index. Assembly preloads the table and does three 16-byte lookups per row. |
| `hevc_sao_edge_64_8` | 47.7 | 21.9–108.7 | avx2 | 1 | Clang's scalar indexed loads and `cmovb` clip become two YMM lookup-and-pack groups per row. |
| `vp9_tm_16x16_8bpp` | 35.9 | 22.2–42.6 | ssse3 | 1 | Clang emits 16 scalar `setns`/`cmovb` pairs in the row body. Assembly reuses the top row and clips adjacent outputs with `vpackuswb`. |
| `vvc_sao_edge_16_8` | 35.0 | 33.9–45.6 | avx2 | 1 | Clang uses scalar offset loads. The AVX2-labelled entry uses one XMM `vpshufb` for this width. [VVC widths][vvc-widths] |
| `vp9_diag_downleft_32x32_8bpp` | 30.0 | 17.7–30.0 | ssse3 | 3 | Clang filters to the stack, then calls `memcpy` and `memset` per row. Assembly slides the filtered bytes with `vpalignr` and replicates the edge with `vpshufb`. [C][dl-c] · [asm][dl-asm] |
| `vp9_inv_dct_dct_16x16_sub1_add_8` | 28.5 | 17.2–33.5 | sse2 | 4 | Clang applies the rounded DC term one strided byte at a time. Assembly unpacks contiguous rows, adds the same term and saturates them back to bytes. |
| `vp8_put_epel8_v6` | 28.1 | 18.6–29.8 | ssse3 | 1 | Clang emits 48 scalar `imul` per output row. Assembly interleaves tap rows and uses three `vpmaddubsw` for eight pixels. Destination `restrict` alone vectorizes the products. [C][vp8-c] · [asm][vp8-asm] |
| `vp8_put_epel8_h6` | 28.0 | 16.8–28.0 | ssse3 | 1 | Clang emits scalar multiplies and crop-table reads. Assembly shuffles horizontal pairs, uses `vpmaddubsw` and packs the rounded result. |
| `hevc_dequant_32x32_8` | 27.6 | 21.2–27.9 | ssse3 | 2 | Clang's vector loop needs width ≥64. At width 32 it emits `movsx/add/sarx` for each coefficient. Two XMM `vpmulhrsw` round 16 signed words per iteration of the flat assembly loop. [C][deq-c] · [asm][deq-asm] |

Six AES rows precede the cutoff in `gap.tsv`. C uses indexed T-table loads and XORs, while x86 uses hardware round instructions. They stay in the TSV and count as algorithm substitutions for the shortlist. Both VP9 DC-only sizes qualify because C and assembly take the same `eob == 1` shortcut. Checkasm reuses the coefficient buffer each call clears. [C AES](ffmpeg/libavutil/aes.c#L108) · [AES assembly](ffmpeg/libavutil/x86/aes.asm#L53) · [VP9 benchmark](ffmpeg/tests/checkasm/vp9dsp.c#L341)

## Counts and pass priorities

| Main cause | Rows |
|---|---:|
| 1. Missing facts about memory | 16 |
| 2. Missed arithmetic or lookup idiom | 1 |
| 3. Lane shuffles or horizontal operations | 1 |
| 4. Data layout or traversal | 2 |
| 5. Bit-exactness or floating-point order | 0 |

Two missed idioms are secondary to aliasing. Their counts overlap cause 1.

1. **Five-entry offset lookup in a SIMD register, 12 rows, secondary.** Eight VVC sizes and four HEVC sizes share one C loop. Precompose `edge_idx` with the offset table. A byte shuffle also needs the codec's signed-byte offset bound and safe table loads. In a separate 32×32 VVC benchmark, the stock C median was 27,912 ticks. Adding `restrict` only to the offset table gave 8,929. Keeping that qualifier and expressing the lookup as five full-precision masked selections gave 2,917. The three variants passed checkasm. Clang reported vector widths 16 and 32 for the two edits. Only this size was timed with the edits. [Probe results](raw/diagnostics/sao.tsv) · [Probe source](diagnostics/sao.py)
2. **Unsigned-byte × signed-byte tap pairs, 2 rows, secondary.** Both VP8 six-tap filters vectorize after adding destination `restrict`. Clang then uses `vpmaddwd` and `vpmulld`. Pairing the known taps for `vpmaddubsw` also requires proving intermediate saturation preserves the filter result. In these two filters and both VP9 true-motion sizes, simplifying the clamp alone leaves the hot arithmetic scalar. These were compile-only probes. [Opcode counts](raw/diagnostics/alias.tsv)
3. **Signed Q15 rounded multiply-high for a biased right shift, 1 row, primary.** For the measured HEVC size, `(x + 2) >> 2` on signed 16-bit coefficients equals `vpmulhrsw(x, 8192)`. It avoids widening and narrowing. Flattening the contiguous 32×32 loop also removes clang's short-row threshold. [Assembly][deq-asm]

## Measurement and coverage

Across 4,582 equally weighted input shapes, the median B/asm ratio was 2.64. Assembly won 4,128 rows, including 2,915 above 2× and 260 above 10×. [Full ranking](gap.tsv)

FFmpeg `6efe500d2e9`, Ubuntu clang 21.1.8, NASM 3.01. Both builds used `-O3`. B added `-march=native`. All six runs used `taskset -c 6`, seed 12345 and checkasm's default 1,000 µs target. CPU 6 is a P-core thread, paired with CPU 7. Times are overhead-adjusted RDTSC ticks per call. Each entry is the median of three `adjustedCycles.mode` estimates. The denominator is the lowest B median across timed handwritten implementations, including C wrappers that call assembly. ISA names are checkasm dispatch labels. B enables VEX encoding in some SSE-labelled routines. [Build settings](raw/environment.txt) · [Topology](raw/topology.txt) · [Implementation map](raw/provenance.tsv)

Repeat noise limits the exact ordering. Across rows, the median three-run range divided by the median was 34.7% for A C, 95.5% for B C and 54.6% for the winning assembly. CPU 7 was busy for 29.0% of B3 and 27.5% of A3, versus 0.6% to 1.9% on the other runs. The six runs include both busy intervals. [Run order](raw/timing.log) · [Spread and exclusions by test](raw/summary.txt)

All six runs passed 15,482 implementation checks each. Of 13,426 registered function names, 6,678 had no timing and 2,142 timed only C. Nine more used handwritten scalar median assembly inside the C reference. Fifteen comparisons had an unresolved C or fastest assembly estimate in at least one repeat. The cutoff rejects a nonpositive or clamped estimate, or a raw lower 95% bound at or below the empty-call upper bound. This catches apparent sub-cycle winners such as the 8-pixel planar alpha conversion. Generic C can still contain architecture-specific copy helpers. [Per-function exclusions](raw/exclusions.tsv)

Of 95 test groups, `vf_colorspace` has correctness checks only. `sw_xyz2rgb`, `sw_yuv2yuv` and `vf_sobel` timed only C. The `huffyuvencdsp` references use the scalar assembly median. The other 90 groups contributed ranked pairs.

Run `./run.sh` to repeat the builds, benchmarks and probes. `./run.sh aggregate` reproduces the TSV from the saved runs used for this classification. Inspect the HEVC case with `objdump -dr -Mintel --disassemble=dequant_8 build-B/libavcodec/hevc/dsp.o` and `objdump -dr -Mintel build-B/libavcodec/x86/hevc/dequant.o`. [Commands](run.sh)

[tm-c]: ffmpeg/libavcodec/vp9dsp_template.c#L264
[tm-asm]: ffmpeg/libavcodec/x86/vp9intrapred.asm#L1855
[sao-c]: ffmpeg/libavcodec/h26x/h2656_sao_template.c#L50
[sao-asm]: ffmpeg/libavcodec/x86/h26x/h2656_sao.asm#L198
[hevc-widths]: ffmpeg/libavcodec/x86/hevc/sao.asm#L58
[vvc-widths]: ffmpeg/libavcodec/x86/vvc/sao.asm#L61
[dc-c]: ffmpeg/libavcodec/vp9dsp_template.c#L1165
[dc-asm]: ffmpeg/libavcodec/x86/vp9itxfm.asm#L1295
[dl-c]: ffmpeg/libavcodec/vp9dsp_template.c#L833
[dl-asm]: ffmpeg/libavcodec/x86/vp9intrapred.asm#L832
[vp8-c]: ffmpeg/libavcodec/vp8dsp.c#L483
[vp8-asm]: ffmpeg/libavcodec/x86/vp8dsp.asm#L389
[deq-c]: ffmpeg/libavcodec/hevc/dsp_template.c#L127
[deq-asm]: ffmpeg/libavcodec/x86/hevc/dequant.asm#L51
