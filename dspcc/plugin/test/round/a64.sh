#!/bin/sh
set -eu

if ! command -v aarch64-unknown-linux-gnu-gcc >/dev/null ||
   ! command -v qemu-aarch64 >/dev/null; then
    if tools=$(nix --extra-experimental-features 'nix-command flakes' shell \
        'nixpkgs#pkgsCross.aarch64-multiplatform.stdenv.cc' 'nixpkgs#qemu-user' \
        -c printenv PATH); then
        PATH=$tools
    else
        for bin in /nix/store/*-aarch64-unknown-linux-gnu-gcc-wrapper-*/bin \
                   /nix/store/*-qemu-user-*/bin; do
            [ ! -d "$bin" ] || PATH=$bin:$PATH
        done
    fi
fi

round=$(dirname "$(realpath "$0")")
if [ -n "${DSPCC_PLUGIN:-}" ]; then
    DSPCC_PLUGIN=$(realpath "$DSPCC_PLUGIN")
elif [ -f "$round/../../../build/round/libdsp.so" ]; then
    DSPCC_PLUGIN=$round/../../../build/round/libdsp.so
fi
export DSPCC_PLUGIN
cd "$round"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
../../../dspcc -O3 -ffreestanding --target=aarch64-linux-gnu \
    -x c -c kernels.inc -o "$tmp/kernels.o"
aarch64-unknown-linux-gnu-gcc -O0 runtime.c "$tmp/kernels.o" -o "$tmp/check"
qemu-aarch64 "$tmp/check"
aarch64-unknown-linux-gnu-gcc -O2 -x c sqrdmulh.inc -o "$tmp/sqrdmulh"
qemu-aarch64 "$tmp/sqrdmulh"
