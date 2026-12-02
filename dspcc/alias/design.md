# Version the row loop before vectorization

Add a function pass at `registerVectorizerStartEPCallback`, after dspcc's instruction folds. Versioning changes the CFG. The existing `RegisterFold` callback processes one instruction and its driver preserves CFG analyses. [Pass driver](../plugin/DSPIdioms.cpp) · [Standalone implementation](proto/BoundedLookup.cpp)

## Match and guard

Match a single-entry row loop with contiguous column stores. Accept an inner pixel loop or an unrolled row. Use LoopInfo and ScalarEvolution to recover the entered trip counts, strides and access widths. For an indirect index loaded from a definitive constant array, inspect the initializer. Require bounds for all conflicting accesses and reject unknown memory effects.

On entry, form half-open byte ranges using checked integer arithmetic. At nonnegative stride `s`, a stream writing `w` bytes in each of `h` rows covers at most `[p, p+(h-1)*s+w)`. Use defined guard operands in an integral address space. Compare addresses without loading pixels or table entries.

| 8-bit candidate | Check the destination against |
|---|---|
| HEVC and VVC `sao_edge_filter_8` | The source hull spanning center and both neighbors, and `[offsets,offsets+10)` in bytes. The class map contains `1,2,0,3,4`. |
| VP9 `tm_16x16_c`, `tm_32x32_c` | `[top-1,top+N)` and `[left,left+N)` for width `N`. Including the preloaded corner is conservative. |
| VP8 `put_vp8_epel8_h6_c`, `put_vp8_epel8_v6_c` | H6 reads `[src-2,src+(h-1)*s+11)`. V6 reads `[src-2*s,src+(h+2)*s+8)` for source stride `s`. The crop and coefficient tables are immutable. |

Two ranges pass if either ends at or below the other's start. Overlap, arithmetic overflow or negative stride selects the original row loop. Padding can cause a conservative fallback. Negative strides could later use the smaller and larger of the first and last row starts.

## Fast clone

Declare a fresh destination alias scope in the fast preheader. Tag the stores with `!alias.scope` and each proven-disjoint read with the matching `!noalias`. Reads can overlap one another. Rows keep their original store order. Repair exit PHIs and LCSSA, remap existing metadata, and invalidate CFG and memory analyses. The prototype accepts nests without live-outs or pre-existing alias scopes.

For SAO, tagging only the table-load/store pair leaves the alias set connected through the pixel loads. Covering all four variable reads separates the store, and LLVM vectorizes the guarded pixel loop at VF16. For VP, SLP packs the straight-line columns at this hook without another LICM pass. [SAO alias sets](sao/aliassets.txt) · [VP hook probe](vp/hook/results.tsv)

## Cost and expected benefit

Both SAO objects emit two multiplies, four endpoint-order comparisons and ten conditional exits to the fallback, once per block. Vector code, tails and the fallback grow the function from 510 to 2,201 bytes. The VP source dispatchers use 28 to 32 instructions and six conditional branches per call. Gate production cloning on TTI's estimated block saving versus guard cost and code growth. Small blocks and frequent overlap need separate profitability measurements.

The plugin gave **4.0 to 4.9×** on VVC widths 16 through 128 in steps of 16 and HEVC widths 16, 32, 48 and 64. It removed 77 to 81% of the excess ticks over assembly. Guarded source copies measured **2.6×** on both VP8 filters, **6.5×** on VP9 TM16 and **11.0×** on TM32. The four VP timings estimate a future plugin extension. Fast-path frequency in a decoder is unmeasured. [Per-function results](report.md)

SAO still loads full-precision i16 offsets by index. Preloading all five entries needs a separate proof that all ten bytes can be read. A valid caller can provide a shorter table when the pixels use fewer entries. For VP8, using saturating `vpmaddubsw` tap pairs requires proving bounds on the intermediate sums. [Partial-table test](sao/differential.py)
