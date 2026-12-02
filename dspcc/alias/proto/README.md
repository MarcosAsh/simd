# Guarded SAO prototype

Run from this directory with LLVM 21 and the sibling FFmpeg build B.

```sh
make verify
python3 build.py hevc
python3 build.py vvc
```

`make verify` runs the pass and LLVM's loop vectorizer on the saved VVC scalar IR with the verifier after each pass. The compiler runs use the original FFmpeg translation units. The two `out/*.yaml` files retain the remarks for `sao_edge_filter_8`. The objects in `out/` can replace the matching HEVC and VVC objects at link time. [Benchmark driver](../bench/run.py)

The function pass runs at vectorizer start and matches the two 8-bit SAO implementations by name and loop shape. It clones the row nest and checks the byte range written by all rows against two ranges. One covers the three source streams, including their neighbors. The other covers the ten bytes that the offset lookup might read. The guard compares integer addresses without loading any offset. A negative destination stride, overlap or overflow selects the original loop. The source ranges may overlap each other or the offset table.

Giving only the table load and destination store complementary scopes left LLVM 21 at `cannot identify array bounds`. [Scoped alias experiments](../sao/scopes.tsv)

On the guarded path, one alias scope identifies the byte store. The three pixel loads and the indexed offset load carry the corresponding `!noalias` tag. LLVM vectorizes 16 pixels at a time with no further alias checks. Short rows or a scalar tail can still run scalar code on this path. [Access analysis](out/vvc.access) · [VVC compiler remarks](out/vvc.yaml)

On this build, each codec's function grew from 510 to 2,201 bytes. The proof covers integral, 64-bit addresses in address space zero, a single byte store indexed by the column counter and positive or zero row steps. The matcher accepts a constant map of at most 16 bytes and derives the size of the signed-word table from its largest entry. The table loads still use their original indices. [Differential and guard-page tests](../sao/differential.py)
