# Stock SIMD code generation

`./run.sh` writes assembly to `out/<config>/<kernel>.s`. The x86-64-v3 builds use Clang 21.1.8 and GCC 15.2.0. The baseline AArch64 builds use the same Clang and Nix GCC 16.2.0. The Nix daemon socket was unavailable here, so the script used the cached cross-GCC wrapper.

In `results.tsv`, `insns` counts static instructions in the main vector loop, including memory operations, pointer updates and the branch. `step` counts C loop iterations per backedge. Divide `insns` by `step` to compare unroll factors. Counts exclude setup, tails and final reductions. Zero denotes a scalar loop or a call to `memcpy`. For the branchy x86 Clang threshold loop, each basic block counts once.

`ideal` means the main loop implements the listed idiom or an equivalent sequence. `ok` marks extra vector instructions. `missed` covers scalar loops, scalarized lanes and vector loops that expand the core operation into substantially more work. Grades describe code generation. The ideal columns list the core operations, with routine loads, lane reordering and upper-half forms such as `umull2` implicit.

## Input and result conventions

- Pairwise multiply-add reads `2*w` elements from each input and writes `w` sums. Interleave and deinterleave process `w` byte pairs. Transpose processes `w` contiguous row-major 4×4 tiles. The three-tap filter reads `w+2` input bytes for positive `w`.
- `vpmaddubsw` takes unsigned bytes times signed bytes. Both byte-pair kernels saturate to s16. The s16 pair sum and the horizontal s16 reduction wrap modulo 2³². SAD accumulates in u64. The s16 absolute value returns u16 so it can represent 32768.
- Rounded multiply-high narrows to s16. Two inputs of -32768 produce -32768. AArch64 `sqrdmulh` produces 32767 for that pair, so the reference sequence uses widening multiply and rounding narrow.
- All blends use per-pixel alpha. `alpha_blend_shift255_u8` changes the exact blend's divisor to 256. `alpha_blend_shift_u8` also changes the weight sum to 256 and the bias to 128. The four-plane average adds 2 and rounds once.
- A plain u8 to s16 to clipped u8 round trip is a copy. Three configurations call `memcpy`. Freestanding Clang emits a paired vector copy. `bias_clip_u8` adds a signed byte bias in s16 to exercise both limits. `pack_s16_u8` takes unrestricted s16 input.

## Clang rewrites

The installed LLVM 21 `Intrinsics.td` defines `llvm.uadd.sat`, `llvm.usub.sat`, `llvm.sadd.sat` and `llvm.smul.fix.sat`. The fixed-point multiply has no rounding-bias operand. Generic `llvm.abdu`, `llvm.abds` and `llvm.avgceilu` have no entries in this release. Target names below use the spellings in `IntrinsicsX86.h` and `IntrinsicsAArch64.h` under `/usr/lib/llvm-21/include/llvm/IR/`.

| Kernel | Target | Main loop and proposed rewrite |
|---|---|---|
| `absdiff_u8` | AArch64 | Clang gets `uabd`, then widens the result six times and packs with `tbl`. Store the byte vector from `llvm.aarch64.neon.uabd` directly. |
| `add_sat_u8` | x86 | `vpaddd` and `vpminud` feed two levels of packing. Fold the widened sum clamped to 255 into byte `llvm.uadd.sat`. |
| `add_sat_u8` | AArch64 | `uaddl`, `ushll`, `umin` and `tbl` implement the clamp. Byte `llvm.uadd.sat` selects `uqadd`. |
| `sub_sat_u8` | x86 | `vpsubd` and `vpmaxsd` feed two levels of packing. Fold the widened difference clamped at zero into byte `llvm.usub.sat`. |
| `sub_sat_u8` | AArch64 | `usubl`, `sshll`, `smax` and `tbl` implement the clamp. Byte `llvm.usub.sat` selects `uqsub`. |
| `alpha_blend_u8` | x86 | Clang widens to dwords, then uses `vpmuludq` and shuffles for division. The weighted sum `t` fits u16. Add 128, take unsigned multiply-high by 257 with `llvm.x86.avx2.pmulhu.w`, then pack. |
| `alpha_blend_u8` | AArch64 | Clang expands the byte planes into words and multiplies out to 64 bits for division. Form the u16 sum `t` with `umull/umlal` and use `raddhn(t,urshr(t,8))` for exact rounding. |
| `alpha_blend_shift255_u8` | x86 | Clang uses dword lanes and shuffles out the result bytes. Keep the products, sum and bias in i16, shift right logically by 8 and pack. The largest biased sum is 65152. |
| `alpha_blend_shift255_u8` | AArch64 | Clang widens alpha, XORs two halfword vectors and narrows them for `umlal`. Form the complement in i8 with XOR 255, feed both byte weights to widening multiply-add and keep `addhn` for the bias. |
| `alpha_blend_shift_u8` | x86 | Clang uses dword lanes, two `vpmaddwd` products per group and shuffles to narrow. In i16 lanes form `b + llvm.x86.avx2.pmul.hr.sw(a-b, alpha<<7)`, then pack. |
| `alpha_blend_shift_u8` | AArch64 | Clang expands the complementary weight for `mul`, then uses `umlal` and `raddhn`. Compute `a*alpha - b*alpha` modulo 2¹⁶ with `umull/umlsl`, round-narrow by 8 and add `b` in byte lanes. |
| `avg4_round_u8` | x86 | Clang widens four inputs, sums, adds 2, shifts and packs. For the unrounded word sum `s`, `llvm.x86.avx2.pmul.hr.sw(s,8192)` folds the bias and shift. The byte-only alternative below also preserves ties. |
| `bias_clip_u8` | x86 | Clang adds in dwords and packs twice. Split the invariant bias into positive and negative magnitudes in int, then apply byte `llvm.uadd.sat` and `llvm.usub.sat`. |
| `bias_clip_u8` | AArch64 | Clang widens to words, applies `smax/smin` and packs with `tbl`. Use `llvm.aarch64.neon.usqadd(src,bias)` with a splatted signed byte bias. |
| `deinterleave_u8` | x86 | For 32 pairs Clang emits four `vpshufb`, two `vpblendd` and two `vpermq`. Use one `llvm.x86.avx2.pshuf.b` per input vector, then low/high qword unpacks and two lane permutations. |
| `filter3_u8` | x86 | Clang aligns the window, widens the taps and adds in words. For rounded byte average `P = llvm.x86.avx2.pavg.b`, use `P(b,~P(~a,~c))` with byte complements. |
| `filter3_u8` | AArch64 | Clang doubles the center with `ushll`, adds both neighbors with `uaddw` and uses `rshrn`. Apply `llvm.aarch64.neon.uhadd(a,c)` and round with `llvm.aarch64.neon.urhadd(result,b)`. |
| `madd_pairs_u8_s8` | AArch64 | Clang uses `smull/smlal` into s32 then `sqxtn`. Each product fits s16. Multiply in halfwords and join the products with `llvm.sadd.sat`. |
| `madd_pairs_u8_u8` | x86 | Clang separates even and odd bytes and uses `vpmaddwd` with zero partners. Zero-extend adjacent bytes to i16 in order, use `llvm.x86.avx2.pmadd.wd`, then `llvm.x86.avx2.packssdw` and restore lane order. |
| `madd_pairs_u8_u8` | AArch64 | Clang widens the pair sums to u32 for `umin` and repacks with `uzp1`. Use u16 products, `llvm.uadd.sat` and `llvm.umin(sum,32767)`. Any sum that saturates at 65535 also clips to 32767. |
| `mulhi_round_s16` | x86 | Clang multiplies in dwords, adds 16384, shifts and repacks. Match the final truncation and emit `llvm.x86.avx2.pmul.hr.sw`, including for the double-minimum input. |
| `reverse_u16` | AArch64 | Clang uses `rev64` and `ext #8` per vector. Use `llvm.aarch64.neon.tbl1` with a constant byte mask that reverses halfwords and preserves byte order within each. |
| `reverse_u8` | AArch64 | Clang uses `rev64` and `ext #8` per vector. One `llvm.aarch64.neon.tbl1` with byte indices 15 down to 0 reverses the vector. |
| `round_shift_clip_s16_u8` | x86 | Clang widens to dwords, shifts, compares, blends and packs twice. `llvm.x86.avx2.pmul.hr.sw(x,512)` gives the exact rounded shift. Follow it with `llvm.x86.avx2.packuswb`. |
| `round_shift_clip_s16_u8` | AArch64 | Clang uses `saddw` and `sshr`, compares against the clip limits and gathers bytes with `tbl`. Match the rounded shift and signed-to-unsigned clip to `llvm.aarch64.neon.sqrshrun(x,6)`. |
| `sad_u8` | x86 | Clang computes min, max and difference four bytes at a time, then zero-extends each byte to i64. Group 32 pairs with `llvm.x86.avx2.psad.bw` and accumulate its four i64 partial sums. |
| `sad_u8` | AArch64 | Clang gets `uabd` but expands individual differences with `ushll/uaddw`. Pairwise-widen three times with `llvm.aarch64.neon.uaddlp` and accumulate in i64. The last pairwise add fuses to `uadalp`. |
| `sum_s16` | x86 | Clang sign-extends eight halfwords per `vpmovsxwd` and adds dwords. `llvm.x86.avx2.pmadd.wd(src,ones)` sums adjacent pairs from 16 samples before the dword accumulation. |
| `sum_s16` | AArch64 | Clang adds the low and high halves separately with `saddw/saddw2`. Add `llvm.aarch64.neon.saddlp(src)` to the i32 accumulator to select `sadalp`. |
| `threshold_u8` | x86 | Clang extracts the vector mask, branches on individual bits and inserts selected bytes with `vpinsrb`. With both planes readable for the whole vector, use two vector loads and `select(icmp ugt(in,thr),a,b)`. |
| `threshold_u8` | AArch64 | Clang selects a pointer with scalar `csel` and then loads one byte. The same read-range proof permits two vector loads, `icmp ugt` and `select`, which lower to `cmhi/bsl`. |
| `transpose4x4_s16` | AArch64 | Clang emits 16 scalar `ldrh` and 16 `strh` per tile. Load four columns with `llvm.aarch64.neon.ld4` on four-lane i16 vectors and store them with `llvm.aarch64.neon.st1x4`. |

For the byte-only four-plane average, let `P` be `vpavgb`, `x=P(a,b)` and `y=P(c,d)`. The exact result is `P(x,y) - (((a^b) | (c^d)) & (x^y) & 1)`. The low bit corrects double rounding. For the threshold kernel, `restrict` establishes aliasing constraints. The conditional expression reads only the selected byte. A pass needs a separate bounds proof to load both planes unconditionally.

## Ranked plugin targets

Priority weighs the Clang assembly against the pattern and bounds proof each rewrite needs.

1. Saturating u8 add and subtract. Two generic intrinsic matches cover all four misses.
2. Rounded shift and clip. NEON rounds, clips and narrows in one instruction per half. AVX2 needs rounded multiply and byte pack with lane reordering.
3. Rounded s16 multiply-high. One AVX2 instruction handles even the double-minimum input.
4. Byte SAD. AVX2 has a direct group reduction. NEON pairwise widening preserves the full u64 sum.
5. 4×4 s16 transpose. AArch64 can replace 32 scalar accesses with a structure load and a store.
6. Signed bias with u8 saturation. The invariant bias permits byte arithmetic on both targets.
7. Byte absolute difference. AArch64 already computes the final byte vector before widening it.
8. Three-tap filter. Averaging the outer pair first keeps both targets in byte lanes with exact rounding.
9. Unsigned byte-pair multiply-add. AVX2 can use its signed word dot product after zero extension.
10. Exact alpha blend. The weights bound the sum at 65025, so both targets can divide exactly in u16.
11. Shift alpha blends. Keep the 255-weight version in halfwords. For weights summing to 256, AVX2 can multiply the scaled difference with rounding.
12. Threshold select where callers establish both source ranges. For unknown bounds, uniform predicate blocks can still load just the selected plane.
