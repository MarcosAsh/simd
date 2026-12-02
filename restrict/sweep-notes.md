# FFmpeg restrict measurement sweep

The sweep adds `restrict` to 299 C definitions in 13 files at `6efe500d2e`, counting template expansions.

- A covers CAVS H/V/HV put/avg (8/16), MPEG-4 qpel H/V lowpass (put/put_no_rnd/avg), the four RV40 weights, every VC-1 mspel put/avg phase (8/16), all 19 VP8 EPel filters, VP9 TM (destination, left and top) and HEVC/VVC SAO edge (including its offset table).
- B qualifies only `_dst` in 13 more VP9 predictor modes at all four sizes. Vertical already had it. Ten modes reuse their 10-bit code at 12-bit.
- C adds 13 definitions for MPEG-4 GMC, high-bit-depth H.264 chroma put/avg (widths 4/8), integer blend subtract/AND, threshold, high-bit-depth BWDIF and swscale integer planar alpha. Of these, subtract had the largest x86 assembly speedup over stock C (23.39×). The 8-bit chroma and BWDIF slots have NEON. The higher-ranked swscale output and float-alpha loops convert between sample types.

HEVC and VVC call the untouched SAO band filter with `src, src`. CAVS `mc11` passes one read-only buffer as both sources. No touched call showed `dst == src` at a glance. Caller audits are deferred.

## Timing

Run in separate build directories with `src` pointing to each checkout. Keep compiler, flags and seed fixed.

```sh
"$src/configure" --disable-everything --disable-doc --disable-programs --disable-autodetect \
    --enable-decoder=cavs,hevc,mpeg4,vc1,vp8,vp9,vvc --enable-filter=blend,bwdif,threshold
make -j8 checkasm
for suite in cavsdsp h264chroma hevc_sao mpeg4videodsp qpeldsp sw_gbrp vc1dsp \
             vf_blend vf_bwdif vf_threshold vp8dsp vp9dsp vvc_sao; do
    tests/checkasm/checkasm --test="$suite" --bench 12345
done
```

CAVS enables H.264 chroma and qpel. Swscale builds by default. The map uses full-name regular expressions. Match the C row name before the colon. CAVS and MPEG-4 qpel rows time whole motion-compensation wrappers.

## Checks

GCC 15.2.0 and Clang 21.1.8 each passed 15,470 default-seed checkasm tests. All 13 files compiled without warnings. The minimal and full GCC `--disable-asm` builds each emitted all 497 mapped C rows. The default no-asm run exited zero. Its summary excludes C references.

RV40 weighting and HEVC 9-bit SAO edge have no checkasm timing rows. On disjoint buffers, both compilers matched the original C in 1,024 RV40 cases and 4,096 SAO cases each. `sw_gbrp` omits the 14-bit GBRAP wrappers around the tested helper.

Builds and logs are under `c-restrict-bench/sweep-build/{gcc,clang,noasm,minimal}`. The requested sibling build directory did not exist and its parent was read-only.
