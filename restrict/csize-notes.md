# FFmpeg constant block sizes

The patch against `6efe500d2e` adds 39 integer-pixel copy wrappers and four FLAC wrappers.

1. HEVC 10/12-bit qpel and epel share wrappers for widths 4, 6, 8, 12, 16, 24, 32, 48 and 64. Both callers use the same width for the lookup and the call. Slot zero keeps the generic copy because `hevc_pel_weight` maps width 2 and unlisted widths there. At each VVC depth (8, 10, 12), luma and chroma share seven wrappers for powers of two from 2 to 128. Coding-tree splits, motion subblocks and chroma subsampling preserve those widths. Both uni-copy callers pass the width used for `av_log2(width) - 1`. These wrappers cover all 67 diagnosed slots. At `-O3`, AArch64 GCC 16.2 and Clang 21 inlined every row copy, including the 256-byte case. All five original functions called `memcpy` per row.
2. Packed S16 FLAC decorrelation specializes its inner loop for 2, 4, 6 or 8 channels. The decoder passes the same channel count to the DSP init and the callback. Odd counts keep the generic loop. Every HEVC and VVC SAO band class accepts several widths. Both checkasm suites pass 4 and 8 to the first class. The only trip-count entry, `vector_clip_int32_c`, takes a caller-supplied length. The TSV puts the fractional-pel and H.264 block examples in other buckets.
3. A rewrite of VP9 4x4 vertical-left as two arrays of five filtered pixels made Clang 21 emit NEON, and on the Pi 5 it was 1.81x faster with clang 19 and 0.89x with gcc 14.2. It is not in the patch. Narrowing the seven input temporaries to `pixel` alone produced byte-identical objects, and two horizontal-down rewrites stayed scalar and added instructions.

## Timing

```sh
CONFIGURE_FLAGS="--disable-everything --disable-doc --disable-programs --disable-autodetect --enable-decoder=flac,hevc,vvc"
TESTS="hevc_pel vvc_mc flacdsp"
```

The minimal build needs no filters. Match the row name before the colon. VVC times square uni-copy blocks starting at width 4. Width 2 has no stock timing row.

## Checks

Full x86-64 checkasm passed 15,470 tests each with GCC 15.2 and Clang 21.1.8. GCC's 18 stack-usage warnings in the touched VVC template matched the clean build. Clang reported none in the touched files. The GCC `--disable-asm` run exited zero. Its summary excludes C references. Its benchmark run emitted all 61 rows.

Under AArch64 QEMU, patched C matched the original in 15,512 copy cases and 1,768 FLAC cases. Copy cases included VVC width 2, HEVC slot zero, rectangular blocks, padding and negative strides.

## Results

Median base/patched ratio over the family's checkasm rows, three runs each (`pi5-csize.tsv`, `m4-csize.tsv`). The logs also hold the VP9 rows from the dropped rewrite.

| Family | Pi 5, gcc 14.2 | Pi 5, clang 19 | M4, Apple clang 17 |
|---|---|---|---|
| VVC copy, 4x4 to 16x16 | 5.37 | 4.73 | 9.09 |
| VVC copy, 32x32 to 128x128 | 1.28 | 1.47 | 1.37 |
| FLAC decorrelate, 2 to 8 channels | 4.72 | 5.53 | 4.47 |

The HEVC 10 and 12-bit copies reach 6.27x with gcc and 6.06x with clang on the Pi. Untouched HEVC qpel and epel rows have a median of 1.00 on both machines.
