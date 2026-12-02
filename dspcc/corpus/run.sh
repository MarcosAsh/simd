#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"

cross=aarch64-unknown-linux-gnu-gcc
if [[ -n ${AARCH64_GCC:-} ]]; then
    cross=$AARCH64_GCC
elif path=$(nix --extra-experimental-features 'nix-command flakes' shell \
        'nixpkgs#pkgsCross.aarch64-multiplatform.stdenv.cc' -c sh -c 'command -v "$1"' sh "$cross"); then
    cross=$path
else
    shopt -s nullglob
    cached=(/nix/store/*-aarch64-unknown-linux-gnu-gcc-wrapper-*/bin/"$cross")
    if (( ${#cached[@]} != 1 )); then
        echo "Set AARCH64_GCC to the Nix cross GCC wrapper." >&2
        exit 1
    fi
    cross=${cached[0]}
    echo "Using cached Nix compiler $cross" >&2
fi

mkdir -p out/{clang-x86,gcc-x86,clang-a64,gcc-a64}
for src in kernels/*.c; do
    name=${src##*/}
    asm=${name%.c}.s
    /usr/bin/clang -O3 -march=x86-64-v3 -S "$src" -o "out/clang-x86/$asm"
    gcc -O3 -march=x86-64-v3 -S "$src" -o "out/gcc-x86/$asm"
    /usr/bin/clang --target=aarch64-linux-gnu -ffreestanding -O3 -S "$src" -o "out/clang-a64/$asm"
    "$cross" -O3 -S "$src" -o "out/gcc-a64/$asm"
done
