#!/bin/sh
set -eu

if ! command -v aarch64-unknown-linux-gnu-gcc >/dev/null ||
   ! command -v qemu-aarch64 >/dev/null; then
  exec nix --extra-experimental-features 'nix-command flakes' shell \
    nixpkgs#pkgsCross.aarch64-multiplatform.stdenv.cc nixpkgs#qemu-user \
    -c sh "$0"
fi

src=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$src/../../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${DSPCC_CLANG:-clang}" --target=aarch64-linux-gnu -ffreestanding -O0 -fwrapv \
  -Dsad_int=ref_int -Dsad_u8=ref_u64 -Dabsdiff_u8=ref_diff \
  -x c "$src/kernels.h" -c -o "$tmp/ref.o"
for arch in armv8-a armv8.2-a+dotprod; do
  "$root/dspcc" --target=aarch64-linux-gnu -ffreestanding -O3 -fwrapv \
    -march="$arch" -x c "$src/kernels.h" -c -o "$tmp/sad.o"
  aarch64-unknown-linux-gnu-gcc "$src/runtime.c" "$tmp/sad.o" "$tmp/ref.o" \
    -o "$tmp/runtime"
  qemu-aarch64 "$tmp/runtime"
done
