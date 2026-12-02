# AArch64 DSP loop-vectorization gaps

1,729 of 1,748 slots map to C (98.9%), covering 872 distinct object/symbol pairs. 1,677 slots have a diagnosis (95.9% of the input). Apple clang 17 compiled FFmpeg `6efe500d2e` at `-O3` with asm disabled. 1,224 slots have an x86 ratio_B (C time / best asm time).

| Primary bucket | Slots | C functions | Timed slots | Median ratio_B | Max ratio_B |
|---|---:|---:|---:|---:|---:|
| vectorized | 1035 | 334 | 758 | 1.95 | 23.39 |
| aliasing | 175 | 161 | 94 | 6.96 | 88.15 |
| trip count | 1 | 1 | 1 | 0.92 | 0.92 |
| value escapes loop | 52 | 52 | 44 | 1.20 | 12.69 |
| control flow | 1 | 1 | 0 |  |  |
| call or unsupported instruction | 70 | 8 | 4 | 13.80 | 30.01 |
| cost model | 47 | 30 | 40 | 1.92 | 13.61 |
| no loop | 220 | 179 | 208 | 3.69 | 24.12 |
| mixed/other | 76 | 69 | 59 | 2.13 | 9.64 |
| library outside corpus | 43 | 28 | 8 | 2.15 | 70.59 |
| object absent from remarks | 9 | 9 | 8 | 2.73 | 6.92 |
| unmapped | 19 | 0 | 0 |  |  |

33 slots have several C targets. The 5 with different primary buckets count once under mixed/other. The function column counts each object/symbol once under its own bucket.

Vectorized means every reported inner loop passed. An interleave-only decision with a cost miss counts under cost model. A memory-dependence remark takes precedence over a live-out in the same missed loop. Other conflicting failures count as mixed. Source nesting identifies inner loops where locations permit. The remarks contain no hotness data or SLP decisions. No loop means the covered target and its traced helpers have no loop-vectorizer entry.

In the TSV, `|` separates C targets in matching order across columns. `remark_names` and `direct_bucket` refer to the dispatch target alone. `helper_remark_names` gives one comma-separated set per helper, in order, separated by semicolons. `function_bucket` includes helper evidence and source checks. `timed_c_function` identifies the target for the winning checkasm row.

## Highest x86 ratios

Up to ten timed slots per bucket, ranked before rounding. The line identifies the deciding loop, macro expansion or C definition. Parentheses give the dispatch variant.

<details><summary>vectorized</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `FilterParams.blend (8)` | `blend_subtract_8bit` | `libavfilter/blend_modes.c:147` | 23.39 |
| `VP9DSPContext.intra_pred[3][3] (10)` | `diag_downleft_32x32_c` | `libavcodec/vp9dsp_template.c:807` | 12.94 |
| `VP9DSPContext.intra_pred[3][3] (12)` | `diag_downleft_32x32_c` | `libavcodec/vp9dsp_template.c:807` | 12.44 |
| `VP9DSPContext.intra_pred[3][7] (12)` | `vert_left_32x32_c` | `libavcodec/vp9dsp_template.c:807` | 10.98 |
| `VP9DSPContext.intra_pred[3][7] (10)` | `vert_left_32x32_c` | `libavcodec/vp9dsp_template.c:807` | 10.69 |
| `SBCDSPContext.sbc_calc_scalefactors` | `sbc_calc_scalefactors` | `libavcodec/sbcdsp.c:278` | 9.87 |
| `SwsInternal.readAlpPlanar` | `planar_rgbf32be_to_a` | `libswscale/input.c:1295` | 9.50 |
| `FilterParams.blend (16)` | `blend_and_16bit` | `libavfilter/blend_modes.c:151` | 9.21 |
| `VVCDSPContext.inter.put_uni[1][2][1][0] (8)` | `put_uni_chroma_v_8` | `libavcodec/h26x/h2656_inter_template.c:425` | 8.99 |
| `VVCDSPContext.inter.put_uni[1][3][1][0] (8)` | `put_uni_chroma_v_8` | `libavcodec/h26x/h2656_inter_template.c:425` | 8.94 |

</details>

<details><summary>aliasing</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `VP9DSPContext.intra_pred[3][9] (8)` | `tm_32x32_c` | `libavcodec/vp9dsp_template.c:305` | 88.15 |
| `VP9DSPContext.intra_pred[2][9] (8)` | `tm_16x16_c` | `libavcodec/vp9dsp_template.c:273` | 35.91 |
| `SnowDWTContext.inner_add_yblock` | `ff_snow_inner_add_yblock_c` | `libavcodec/snow.c:134` | 25.01 |
| `VVCDSPContext.sao.edge_filter[7] (10)` | `sao_edge_filter_10` | `libavcodec/h26x/h2656_sao_template.c:70` | 22.90 |
| `VVCDSPContext.sao.edge_filter[7] (12)` | `sao_edge_filter_12` | `libavcodec/h26x/h2656_sao_template.c:70` | 22.60 |
| `VVCDSPContext.sao.edge_filter[8] (12)` | `sao_edge_filter_12` | `libavcodec/h26x/h2656_sao_template.c:70` | 21.26 |
| `VP9DSPContext.intra_pred[1][9] (8)` | `tm_8x8_c` | `libavcodec/vp9dsp_template.c:249` | 20.82 |
| `VVCDSPContext.sao.edge_filter[6] (10)` | `sao_edge_filter_10` | `libavcodec/h26x/h2656_sao_template.c:70` | 20.41 |
| `VVCDSPContext.sao.edge_filter[3] (12)` | `sao_edge_filter_12` | `libavcodec/h26x/h2656_sao_template.c:70` | 19.75 |
| `VVCDSPContext.sao.edge_filter[2] (12)` | `sao_edge_filter_12` | `libavcodec/h26x/h2656_sao_template.c:70` | 19.75 |

</details>

<details><summary>trip count</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `AudioDSPContext.vector_clip_int32` | `vector_clip_int32_c` | `libavcodec/audiodsp.c:52` | 0.92 |

</details>

<details><summary>value escapes loop</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `LLVidEncDSPContext.sub_left_predict` | `sub_left_predict_c` | `libavcodec/lossless_videoencdsp.c:92` | 12.69 |
| `H264DSPContext.biweight_pixels_tab[0] (10)` | `biweight_h264_pixels16_10_c` | `libavcodec/h264dsp_template.c:95` | 6.41 |
| `LLVidDSPContext.add_left_pred_int16` | `add_left_pred_int16_c` | `libavcodec/lossless_videodsp.c:87` | 5.87 |
| `LLVidDSPContext.add_left_pred` | `add_left_pred_c` | `libavcodec/lossless_videodsp.c:68` | 5.54 |
| `DiracDSPContext.add_dirac_obmc[2]` | `add_obmc32_c` | `libavcodec/diracdsp.c:139` | 4.42 |
| `DiracDSPContext.add_dirac_obmc[1]` | `add_obmc16_c` | `libavcodec/diracdsp.c:138` | 3.71 |
| `H264QpelContext.put_h264_qpel_pixels_tab[2][11] (8)` | `put_h264_qpel4_mc32_8_c` | `libavcodec/h264qpel_template.c:477` | 2.91 |
| `H264QpelContext.put_h264_qpel_pixels_tab[2][9] (8)` | `put_h264_qpel4_mc12_8_c` | `libavcodec/h264qpel_template.c:477` | 2.67 |
| `H264QpelContext.put_h264_qpel_pixels_tab[2][9] (10)` | `put_h264_qpel4_mc12_10_c` | `libavcodec/h264qpel_template.c:477` | 2.58 |
| `HuffYUVDSPContext.add_hfyu_left_pred_bgr32` | `add_hfyu_left_pred_bgr32_c` | `libavcodec/huffyuvdsp.c:66` | 2.40 |

</details>

<details><summary>call or unsupported instruction</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `VP9DSPContext.intra_pred[3][3] (8)` | `diag_downleft_32x32_c` | `libavcodec/vp9dsp_template.c:855` | 30.01 |
| `VP9DSPContext.intra_pred[3][7] (8)` | `vert_left_32x32_c` | `libavcodec/vp9dsp_template.c:1059` | 22.45 |
| `HEVCDSPContext.put_hevc_epel_uni[2][0][0] (10)` | `put_hevc_pel_uni_pixels_10` | `libavcodec/h26x/h2656_inter_template.c:54` | 5.14 |
| `HEVCDSPContext.put_hevc_epel_uni[2][0][0] (12)` | `put_hevc_pel_uni_pixels_12` | `libavcodec/h26x/h2656_inter_template.c:54` | 2.61 |

</details>

<details><summary>cost model</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `ThresholdContext.threshold (8)` | `threshold8` | `libavfilter/vf_threshold_init.h:40` | 13.61 |
| `SwsInternal.yuv2anyX` | `yuv2gbrp16_full_X_c` | `libswscale/output.c:2488` | 13.44 |
| `SBCDSPContext.sbc_analyze_8` | `sbc_analyze_8_simd` | `libavcodec/sbcdsp.c:75` | 9.60 |
| `BWDIFDSPContext.filter_line (9..12)` | `filter_line_c_16bit` | `libavfilter/bwdifdsp.c:186` | 9.41 |
| `FLACDSPContext.decorrelate[0] (fmt=S16)` | `flac_decorrelate_indep_c_16` | `libavcodec/flacdsp_template.c:58` | 8.07 |
| `ThresholdContext.threshold (16)` | `threshold16` | `libavfilter/vf_threshold_init.h:66` | 6.83 |
| `LPCContext.lpc_compute_autocorr` | `lpc_compute_autocorr_c` | `libavcodec/lpc.c:113` | 5.94 |
| `MpegvideoEncDSPContext.denoise_dct` | `denoise_dct_c` | `libavcodec/mpegvideoencdsp.c:34` | 5.75 |
| `HEVCDSPContext.sao_band_filter[1] (10)` | `sao_band_filter_10` | `libavcodec/h26x/h2656_sao_template.c:41` | 3.01 |
| `HEVCDSPContext.sao_band_filter[0] (12)` | `sao_band_filter_12` | `libavcodec/h26x/h2656_sao_template.c:41` | 2.91 |

</details>

<details><summary>no loop</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `VP9DSPContext.intra_pred[0][7] (10)` | `vert_left_4x4_c` | `libavcodec/vp9dsp_template.c:1011` | 24.12 |
| `VP9DSPContext.intra_pred[0][6] (12)` | `hor_down_4x4_c` | `libavcodec/vp9dsp_template.c:960` | 17.91 |
| `VP9DSPContext.intra_pred[1][7] (10)` | `vert_left_8x8_c` | `libavcodec/vp9dsp_template.c:1057` | 15.50 |
| `VP9DSPContext.intra_pred[1][8] (10)` | `hor_up_8x8_c` | `libavcodec/vp9dsp_template.c:1104` | 15.23 |
| `VP9DSPContext.intra_pred[0][3] (12)` | `diag_downleft_4x4_c` | `libavcodec/vp9dsp_template.c:815` | 15.10 |
| `VP9DSPContext.intra_pred[0][3] (10)` | `diag_downleft_4x4_c` | `libavcodec/vp9dsp_template.c:815` | 14.16 |
| `VP9DSPContext.intra_pred[0][4] (12)` | `diag_downright_4x4_c` | `libavcodec/vp9dsp_template.c:857` | 11.80 |
| `VP9DSPContext.intra_pred[2][7] (8)` | `vert_left_16x16_c` | `libavcodec/vp9dsp_template.c:1058` | 11.49 |
| `VP9DSPContext.intra_pred[1][5] (8)` | `vert_right_8x8_c` | `libavcodec/vp9dsp_template.c:956` | 11.05 |
| `VP9DSPContext.intra_pred[1][7] (12)` | `vert_left_8x8_c` | `libavcodec/vp9dsp_template.c:1057` | 10.83 |

</details>

<details><summary>mixed/other</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `VP6DSPContext.vp6_filter_diag4` | `vp6_filter_diag4_c` | `libavcodec/vp6dsp.c:39` | 9.64 |
| `H264QpelContext.put_h264_qpel_pixels_tab[1][11] (10)` | `put_h264_qpel8_mc32_10_c` | `libavcodec/h264qpel_template.c:477` | 7.03 |
| `H264QpelContext.put_h264_qpel_pixels_tab[1][9] (10)` | `put_h264_qpel8_mc12_10_c` | `libavcodec/h264qpel_template.c:477` | 6.60 |
| `H264QpelContext.avg_h264_qpel_pixels_tab[1][11] (10)` | `avg_h264_qpel8_mc32_10_c` | `libavcodec/h264qpel_template.c:477` | 6.23 |
| `H264QpelContext.avg_h264_qpel_pixels_tab[1][9] (10)` | `avg_h264_qpel8_mc12_10_c` | `libavcodec/h264qpel_template.c:477` | 5.96 |
| `H264QpelContext.put_h264_qpel_pixels_tab[1][14] (10)` | `put_h264_qpel8_mc23_10_c` | `libavcodec/h264qpel_template.c:477` | 5.85 |
| `H264QpelContext.avg_h264_qpel_pixels_tab[0][11] (10)` | `avg_h264_qpel16_mc32_10_c` | `libavcodec/h264qpel_template.c:477` | 5.64 |
| `H264QpelContext.avg_h264_qpel_pixels_tab[0][9] (10)` | `avg_h264_qpel16_mc12_10_c` | `libavcodec/h264qpel_template.c:477` | 5.61 |
| `H264QpelContext.put_h264_qpel_pixels_tab[1][10] (10)` | `put_h264_qpel8_mc22_10_c` | `libavcodec/h264qpel_template.c:477` | 5.08 |
| `H264QpelContext.put_h264_qpel_pixels_tab[1][6] (10)` | `put_h264_qpel8_mc21_10_c` | `libavcodec/h264qpel_template.c:477` | 5.03 |

</details>

<details><summary>library outside corpus</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `AVAES.crypt` | `aes_encrypt` | `libavutil/aes.c:139` | 70.59 |
| `AVFloatDSPContext.scalarproduct_double` | `ff_scalarproduct_double_c` | `libavutil/float_dsp.c:124` | 7.09 |
| `VVCDSPContext.inter.dmvr[0][0] (10)` | `dmvr_10` | `libavcodec/vvc/inter_template.c:501` | 6.53 |
| `LLSModel.update_lls` | `update_lls` | `libavutil/lls.c:36` | 2.77 |
| `LLSModel.evaluate_lls` | `evaluate_lls` | `libavutil/lls.c:104` | 1.52 |
| `AVFloatDSPContext.vector_dmul` | `vector_dmul_c` | `libavutil/float_dsp.c:35` | 1.12 |
| `AVFloatDSPContext.vector_dmac_scalar` | `vector_dmac_scalar_c` | `libavutil/float_dsp.c:51` | 0.96 |
| `AVFixedDSPContext.butterflies_fixed` | `butterflies_fixed_c` | `libavutil/fixed_dsp.c:139` | 0.67 |

</details>

<details><summary>object absent from remarks</summary>

| Slot | Timed C function | Source line | ratio_B |
|---|---|---|---:|
| `ExrDSPContext.predictor` | `predictor_scalar` | `libavcodec/exrdsp.c:41` | 6.92 |
| `RV34DSPContext.rv34_idct_add` | `rv34_idct_add_c` | `libavcodec/rv34dsp.c:57` | 4.48 |
| `TTAEncDSPContext.filter_process` | `ttaenc_filter_process_c` | `libavcodec/ttaencdsp.c:23` | 3.09 |
| `TTADSPContext.filter_process` | `tta_filter_process_c` | `libavcodec/ttadsp.c:23` | 2.95 |
| `RV34DSPContext.rv34_idct_dc_add` | `rv34_idct_dc_add_c` | `libavcodec/rv34dsp.c:104` | 2.51 |
| `G722DSPContext.apply_qmf` | `g722_apply_qmf` | `libavcodec/g722dsp.c:29` | 2.31 |
| `RV34DSPContext.rv34_inv_transform_dc` | `rv34_inv_transform_dc_noround_c` | `libavcodec/rv34dsp.c:118` | 1.36 |
| `ExrDSPContext.reorder_pixels` | `reorder_pixels_scalar` | `libavcodec/exrdsp.c:27` | 0.80 |

</details>

## Source changes

In the M4 restrict sweep, 19 of the 32 VP9 TM, H.264 chroma mc4/mc8 and filtered CAVS slots gained 1.52x to 4.67x. The bucket counts below measure candidate coverage.

| Bucket | Slots | Source change to test |
|---|---:|---|
| vectorized | 1035 | No loop-vectorization fix indicated. Check vector width, scalar tails and the asm for remaining gaps. |
| aliasing | 175 | Verify buffer and stride bounds. Use `restrict` if callers guarantee disjoint access, or guard a fast path with an overlap check. |
| trip count | 1 | Rewrite `vector_clip_int32_c` as a counted loop. Its length is a positive multiple of 32. |
| value escapes loop | 52 | Separate the first or last iteration, or hoist the carried value when possible. A prefix recurrence needs a different algorithm. |
| control flow | 1 | Move the FLAC fall-through switch outside the loop by specializing prediction orders. Use branchless selects for simple conditions. |
| call or unsupported instruction | 70 | Specialize fixed row widths so `memcpy` can inline. Inspect the remaining unsupported operations individually. |
| cost model | 47 | Try compile-time-constant sizes or a cheaper inner operation, then measure. |
| no loop | 220 | Check SLP and the generated instructions. Intrinsics or asm are candidates where the remaining straight-line code is slow. |
| mixed/other | 76 | Inspect individual loops, helper calls and mode-specific targets. No single change covers the bucket. |

## Source checks

- VP9 `tm_4x4_c`, `tm_8x8_c`, `tm_16x16_c` and `tm_32x32_c` read top pixels between destination stores (`vp9dsp_template.c:229,249,273,305`). Only the three 8x8 functions report `UnsafeDep`. The six 16x16/32x32 functions report an escaping value, and 4x4 at 10/12 bits has no LV remark. The M4 restrict sweep improved those eight cases by 3.59x to 4.67x. They count as aliasing. The 8-bit 4x4 case measured 1.00x and stays in no loop. The sweep measures the effect of restrict across all compiler passes.
- H.264 chroma put/avg mc4/mc8 use four 16-bit-storage functions for both 9 and 10 bits. Each has a strided row loop with `UnsafeDep` and a live-out (`h264chroma_template.c:82,127`). M4 restrict gains ranged from 1.77x to 2.69x. All 16 filtered CAVS gap wrappers reach an 8-pixel helper with `CantIdentifyArrayBounds`. The 16-pixel horizontal filter calls its helper four times (`cavsdsp.c:275,295,333,444,459`). The four horizontal gap slots gained 1.52x to 1.58x. The other 12 measured 0.99x to 1.00x.
- All six MPEG-4 qpel slots select integer-pixel copy or average. The scanner misses 90 fractional slots because its store pattern rejects `[SIZE == 8]` at `x86/qpeldsp_init.c:252`. Checking them separately gives 72 aliasing and 18 mixed. All ten separately emitted H/V lowpass helpers report `CantIdentifyArrayBounds`. The tables use the supplied inventory only.
- `threshold8` and `threshold16` already use a select (`libavfilter/vf_threshold_init.h:40,66`). Both have a cost miss, yet restrict gained 1.39x and 1.48x on M4. VVC `sao_edge_filter_10` reports an array-bounds problem on a table lookup (`h26x/h2656_sao_template.c:70,74`). Its 112-pixel row measured 1.00x with restrict. In `horiz_slice_c`, `UnsafeDep` describes an actual recurrence in the same buffer (`libavfilter/vf_gblur_init.h:55,60`).
- `sub_left_predict_c` carries the preceding input byte across rows (`lossless_videoencdsp.c:92`). The decoder's `add_left_pred_c`, `add_left_pred_int16_c` and `add_median_pred_c` need the previous output (`lossless_videodsp.c:53,68,87`). Moving the final value out of the loop would leave the decoding recurrence intact.
- `vector_clip_int32_c` counts down by eight (`audiodsp.c:52,61`). `flac_lpc_encode_c_16` has a switch in its high-order path and vectorized small-order paths (`flacdsp_lpc_template.c:53,57`). The contiguous inner pixels pass in both `put_hevc_qpel_bi_h_10` and `put_hevc_epel_bi_h_10` (`hevc/dsp_template.c:452,648`).
- The 8-bit `diag_downleft_32x32_c` and `vert_left_32x32_c` have a vectorized preparation loop and a missed loop with row copies and fills (`vp9dsp_template.c:843,847,1042,1049`). The five HEVC/VVC integer-pixel uni functions shared by 67 slots only call memcpy per row (`h26x/h2656_inter_template.c:53`). Source inspection selects call/unsupported from the instruction and live-out remarks, which lack locations. The library copy itself can use SIMD.
- `diag_downleft_4x4_c` and `hor_up_4x4_c` have straight-line stores (`vp9dsp_template.c:824,1069`). An empty entry for `dmvr_10` hides a plane copy in libavutil (`vvc/inter_template.c:501`). Both EXR functions have runtime loops (`exrdsp.c:35,50`), and their entire object is absent. These three diagnoses stay blank.

Unprefixed source paths are under `libavcodec/`. M4 restrict ratios are base C time / patched C time from `../restrict/m4-sweep.tsv`.

## Coverage limits

42 mapped slots are in libavutil or libswresample. Of these, 31 audio slots use the scalar conversion or mixing member when the SIMD member is unset. The 10-bit VVC plane copy brings the total using code outside the corpus to 43. A further nine slots are in six objects with no records at all. The TSV cannot establish which of those objects were built.

The 19 unmapped slots have empty diagnoses. H.264 loop_filter_strength and 11 HQDN3D, overlay and removegrain slots have no matching standalone C callback on the generic path. Five IDCT rows have no reachable x86 callback at the listed depth/member (including NULL idct_add stores). The LUT3D and swscale rows have depth ranges incompatible with the x86 pixel formats.
