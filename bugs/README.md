# checkasm inputs that reach overflows

checkasm fills pixel buffers with uniform random values. Integer overflows
in assembly usually need neighbouring samples at opposite extremes, which
uniform noise almost never produces. These experiments rerun known, fixed
overflow bugs with different input patterns and count failing seeds out of
1,000. Only the test's input generation changes.

- extreme: each sample is 0 or the maximum, chosen per sample
- runs: runs of 0 or the maximum, flipping with probability 1/4 per 4 bytes
- runs, per sample: the same, flipping per sample
- extreme parameters: runs per sample, plus filter parameters at the ends of
  their legal range

A pattern counts only if it also passes all 1,000 seeds once the fix is
applied.

| Bug | Fix | stock | extreme | runs | runs, per sample | extreme parameters |
|---|---|---|---|---|---|---|
| AArch64 H.264 `pred16x16_plane`, 10 bit | 3115c0c0e6 | 0 | 1 | 116 | | |
| x86 HEVC deblock luma, 12 bit | d6083f503d | 3 | 8 | 0 | 46 | 41 |
| x86 VVC ALF luma, 12 bit | 09d3370c28 | 3 | 290 | 259 | 310 | 1000 |

The 4-byte runs miss the HEVC bug because at 12 bits the two samples on
either side of the edge share one aligned word and always get the same value.

The AArch64 run was on an Apple M4, the x86 runs on a Core Ultra 7 155H.
`x86/` has the test changes as diffs against the commit before each fix.

## An overflow still in ff_pred16x16_plane_neon_10

After 3115c0c0e6 the runs pattern still fails one seed in 1,000 (seed 752).
`libavcodec/aarch64/h264pred_neon.S` computes `7 * (b + c)` in 16 bits, and
b + c can reach 5,754, so the product wraps above 4,681. The C code uses
`int`.

`h264pred-aarch64/plane10.c` reproduces it without checkasm. With the top
row and left column at 0 for the first nine samples and 1023 for the rest,
105 of 256 output pixels differ from C. Build it against FFmpeg's object
file on an AArch64 machine:

    cc -O1 -o plane10 plane10.c build/libavcodec/aarch64/h264pred_neon.o

`widen.diff` computes the term in 32 bits. With it the reproducer passes and
the runs pattern passes all 1,000 seeds. `h264pred.c.runs` and
`h264pred.c.extreme` are the modified checkasm test, `h264pred.c.orig` the
original at 3115c0c0e6~1, and `run-seeds.sh` the seed loop.

`h264pred-aarch64/stream.h264` (2,179 bytes) reaches the overflow through
the decoder. It is a High 10 stream with one 32x32 IDR frame. Three I_PCM
macroblocks set the neighbours and the fourth uses Intra16x16 plane
prediction with no residual. On AArch64 these two commands print different
hashes, and the same hash once `widen.diff` is applied:

    ffmpeg -cpuflags 0 -i stream.h264 -f framemd5 -
    ffmpeg -i stream.h264 -f framemd5 -

The C hash is 523b760427b7a03e5ca5ee23e2483d09 and the NEON one is
2c59a5cb9725f20e994f71bfbe019775. x86 prints the C hash both ways. The
AArch64 runs were under qemu-aarch64. `mkstream.c` writes the stream.
`verify.c` computes the frame from the plane formula, and its output has
the C hash.
