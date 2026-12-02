#!/bin/sh
set -eu

cc=aarch64-unknown-linux-gnu-gcc
if ! command -v "$cc" >/dev/null || ! command -v qemu-aarch64 >/dev/null; then
    exec nix --extra-experimental-features 'nix-command flakes' shell \
        nixpkgs#pkgsCross.aarch64-multiplatform.stdenv.cc nixpkgs#qemu-user \
        -c sh "$0"
fi

src=$(dirname "$0")
root=$(CDPATH= cd "$src/../../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -f "$tmp/kernels.o" "$tmp/runtime"; rmdir "$tmp"' EXIT

"$root/dspcc" --target=aarch64-linux-gnu -ffreestanding -O3 -x c \
    -c "$src/Inputs/kernels.h" -o "$tmp/kernels.o"
"$cc" -O0 "$src/runtime.c" "$tmp/kernels.o" -o "$tmp/runtime"
qemu-aarch64 "$tmp/runtime"
