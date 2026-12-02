# dspcc

dspcc runs Clang 21 with an LLVM pass plugin for integer DSP loops.

- Saturating add and subtract on unsigned 8- and 16-bit samples, plus clipped bias addition.
- Rounded averages of four bytes and the three-tap (1, 2, 1) byte filter.
- Byte alpha blends with weights that sum to 255 or 256, including rounded division by 255.
- Unsigned byte absolute differences and 32- or 64-bit sums of absolute differences.
- Rounded signed 16-bit products and rounded right shifts clipped to unsigned bytes.

On AArch64, dspcc skips saturating folds in `strictfp` functions to preserve the cumulative saturation flag (QC).

LLVM trunk already folds the unsigned saturating add/subtract patterns in
InstCombine and recognizes rounded products in x86 combinePMULHRS. The plugin
provides those folds for Clang 21.

Build from the checkout and put the wrapper on PATH.

    make
    make check
    export PATH="$PWD:$PATH"

Use `CC=dspcc` when configuring a C project. The wrapper uses
`$(llvm-config-21 --bindir)/clang`. Set `DSPCC_CLANG` to use another Clang 21.

ThinLTO runs the vectorizer at link time. From the checkout, pass the plugin
to lld 21 on the link command.

    dspcc -O3 -flto=thin -c main.c -o main.o
    dspcc -O3 -flto=thin -fuse-ld=lld -Wl,--load-pass-plugin="$PWD/plugin/libdsp.so" main.o -o main

To run either stage on IR, use `-passes=dsp-idioms` for the scalar folds
or `-passes=dsp-late` for the vector folds.

    opt-21 -load-pass-plugin=plugin/libdsp.so -passes=dsp-idioms -S input.ll -o -

On x86, Avg4 and Filter3 run in `dsp-late` on fixed byte vectors that the
target can hold in a register. To try the scalar folds before vectorization,
pass `-dsp-early-x86-averages` to opt. With Clang 21, load the option before
passing it to LLVM.

    dspcc -Xclang -load -Xclang "$PWD/plugin/libdsp.so" -mllvm -dsp-early-x86-averages -O3 -c input.c
