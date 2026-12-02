# Second restrict sweep

```sh
CONFIGURE_FLAGS='--disable-everything --disable-doc --disable-programs --disable-autodetect --enable-decoder=apv,cavs,snow,vp6 --enable-encoder=comfortnoise'
TESTS='apv_dsp cavsdsp h264chroma h264qpel lpc snowdsp sw_rgb vp3dsp vp6dsp'
```

The comfortnoise encoder enables LPC. Swscale builds by default. V360 has no checkasm suite.

At `6efe500d2e`, 54 of 210 selected slots contributed 73 definitions. Seven extras and 18 macro siblings bring the patch to 98 definitions in 15 files. Of the other slots, 73 repeated sweep 1 (high-depth H.264 chroma mc4/mc8, VP9, SAO edge, VC-1 mspel, GMC and RV40 weights) and 83 were skipped.

H.264 chroma covers 8-bit put mc2/mc4/mc8 and high-depth put mc2. H.264 qpel put16 phases 12/21/23/32 at 10 bits also change at 8/9/12/14 bits. CAVS put wrappers call the original filters. Other motion changes cover Dirac integer put, RV40 luma put and legacy MPEG-4 put l4.

The patch also covers APV transquant, CineForm vertical filtering, LPC Welch, Snow reconstruction, VP3 l2, VP6 diagonal filtering, V360 remapping and swscale fast bilinear and packed output. V360 remap3/4 at 16 bits are siblings. The map uses full-name regexes and leaves unavailable timing rows blank.

## Skipped candidates

- Motion-compensation avg functions read destination pixels. MPEG-4 wrappers pass `halfH` as both dst and src1 to rounded and no-round put l2 at widths 8 and 16.
- H.263/H.264 deblocking, H.264 weighting and IDCT add, VP3 IDCT DC add, Dirac OBMC and horizontal wavelet composition read their output. MPEG video quantization/unquantization and ProRes/Xvid IDCT update coefficients in place. MPEG audio IMDCT reuses the overlap buffer.
- Gblur and lossless gradient/left/median prediction have recurrences. Gradfun and noise reuse writable input frames. W3FDIF accumulates into its work line. Both FSPP stores already have restrict.
- FLAC independent decorrelation and six colorspace conversions take plane-pointer tables. Qualifying those parameters leaves the sample planes unrestricted.

## Checks

GCC 15.2.0 and Clang 21.1.8 each passed 15,470 x86-64 checkasm tests. The changed files compiled without warnings. Minimal GCC passed 5,730 tests. The minimal and asm-disabled builds each emitted 126 C timing rows for 41 definitions. Plain asm-disabled checkasm exited zero with `no tests to perform`.

All 57 untimed definitions matched stock C on disjoint buffers with GCC. Clang also matched the 40 untimed motion-compensation definitions. Caller audits are pending, so none of this is known to be valid yet.

## Results

Rows at least 1.15x faster on the Pi 5 (`pi5-sweep2.tsv`) or the M4 (`m4-sweep2.tsv`), three runs each:

| Function | Pi 5, gcc 14.2 | Pi 5, clang 19 | M4, Apple clang 17 |
|---|---|---|---|
| Snow `inner_add_yblock_16` | 3.45 | 4.13 | 5.43 |
| Snow `inner_add_yblock_8` | 1.11 | 3.37 | 3.09 |
| VP6 `filter_diag4` | 1.59 | 1.26 | 1.41 |
| H.264 chroma `put_mc8`, 8 bit | 1.44 | 1.74 | 2.18 |
| VP3 `put_no_rnd_pixels_l2` | 1.05 | 1.73 | 1.44 |

The 4-wide H.264 qpel gains on the M4 (1.4x to 1.5x) do not appear on the Pi. swscale packed output is mixed with gcc on the Pi: `yuv2bgr24_X` 1.92x, `yuv2argb_X` and `yuv2abgr_X` 0.53x.
