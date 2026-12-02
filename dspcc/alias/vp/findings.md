# VP8 and VP9

Both VP8 eight-column loops have already unrolled when LoopVectorize runs. The VP9 template spells out every column. LLVM sees one loop over rows in each function. The packed arithmetic after destination `restrict` comes from SLP on the columns.

| B symbol | C loop | LoopVectorize analysis | SLP after destination `restrict` |
|---|---|---|---|
| `put_vp8_epel8_h6_c` | `vp8dsp.c:564`, row loop after 8-way unroll | Unidentified PHI and unbounded memory access | List cost −41 |
| `put_vp8_epel8_v6_c` | `vp8dsp.c:569`, row loop after 8-way unroll | Unidentified PHI and unbounded memory access | List cost −75 |
| `tm_16x16_c` | `vp9dsp_template.c:273`, 16 row iterations | Unidentified PHI | Store tree cost −90 |
| `tm_32x32_c` | `vp9dsp_template.c:305`, 32 row iterations | Unidentified PHI | Store tree cost −186 |

The first pointer PHI advances the destination by a stride argument. LLVM reports "value that could not be identified as reduction is used outside the loop" when it cannot classify this PHI. VP8 has a second pointer PHI for the source. Enabling `-lv-strided-pointer-ivs` in a replay removes the PHI diagnostic in all four functions. The row loops still fail. [LLVM legality check](https://github.com/llvm/llvm-project/blob/llvmorg-21.1.8/llvm/lib/Transforms/Vectorize/LoopVectorizationLegality.cpp#L770-L818) · [Replay](isolation.tsv)

In VP8, LAA reports "cannot identify array bounds" and lists zero checks. The eight loads through `ff_crop_tab + 1024` have indices computed from pixels. Replacing those indices with a constant in diagnostic IR changes the failure to backward dependences between stores. The table itself is immutable. For within-row SLP, proving the eight destination bytes disjoint from the pixels read suffices.

For both VP9 sizes, LAA builds two candidate checks against the left and top buffers under `stride == 1`. With that stride, adjacent rows overwrite each other's columns. Keeping up to 4,096 dependence records exposes the backward store pair at columns 14 and 15 or 30 and 31. The default limit of 100 suppresses that detail. Checkasm passes stride 16 or 32. [TM16 LAA](baseline/tm_16x16_c.laa) · [TM32 LAA](baseline/tm_32x32_c.laa)

In stock B, SLP reports that the list cannot vectorize at the available factors. Interleaved stores can change the following pixel loads if the buffers overlap. Raising either memory-check threshold to 1,024, or both together, reproduces the original four functions byte for byte. [VP8 records](restrict/vp8dsp.target.yaml) · [VP9 records](restrict/vp9dsp_8bpp.target.yaml) · [Symbol hashes](symbol-bytes.tsv)

At the vectorizer-start hook, adding one alias scope to output stores and the matching `!noalias` to reads packed all four row bodies. VP8 used eight i32 lanes. VP9 used 16 or 32 i16 lanes. Adding EarlyCSE and LICM changed the VP8 horizontal SLP cost from −58 to −37. The probe assumes that a guard succeeded and emits IR only. [Hook results](hook/results.tsv)

The guarded sources dispatch once to an out-of-line destination-restricted clone or the original body. For VP8 H, the source hull starts at `src-2` and ends at the last row's `src+10` inclusive. For V, the hull spans rows −2 through `h+2`, each eight bytes wide. VP9 checks `left[0..N-1]` and `top[-1..N-1]`. The fast branch accepts nonnegative strides up to 65,535 and, in VP8, heights from 1 through 65,535. These caps keep sizes within 64 bits. Endpoint overflow and overlap select the original. The dispatchers contain 28 to 32 instructions and six conditional branches. Overlap, negative stride, zero stride and disjoint calls produced identical buffers in 6,280 comparisons against the original build. [Guard](guard.py) · [Inputs](guard_test.py) · [Results](guard-test.tsv)

To repeat from `alias/`, run the following commands in order. The private build reads B's generated configuration. `make -n V=1` supplies the per-object commands, including `-DHAVE_AV_CONFIG_H`. Modified inputs are preprocessed copies under `vp/`.

```sh
python3 vp/build.py baseline restrict guarded threshold runtime vectorize high
python3 vp/analyze.py baseline restrict
python3 vp/evidence.py
python3 vp/guard_test.py
python3 vp/hook/probe.py
```
