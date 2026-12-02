#!/usr/bin/env bash
set -eu

if ! command -v aarch64-unknown-linux-gnu-gcc >/dev/null ||
   ! command -v qemu-aarch64 >/dev/null; then
  if cross_path=$(nix --extra-experimental-features 'nix-command flakes' shell \
    'nixpkgs#pkgsCross.aarch64-multiplatform.stdenv.cc' 'nixpkgs#qemu-user' \
    -c sh -c 'echo "$PATH"'); then
    PATH=$cross_path
  else
    shopt -s nullglob
    gcc=(/nix/store/*-aarch64-unknown-linux-gnu-gcc-wrapper-*/bin/aarch64-unknown-linux-gnu-gcc)
    qemu=(/nix/store/*-qemu-user-*/bin/qemu-aarch64)
    if (( ${#gcc[@]} != 1 || ${#qemu[@]} != 1 )); then
      echo "Put the cross GCC and qemu-aarch64 on PATH." >&2
      exit 1
    fi
    echo "Using cached Nix cross GCC and QEMU." >&2
    PATH="${gcc[0]%/*}:${qemu[0]%/*}:$PATH"
  fi
fi

test_dir=$(dirname -- "$(realpath "$0")")
root=$(realpath "$test_dir/../../..")
if [[ -z ${DSPCC_PLUGIN:-} && -f $root/build/blend/libdsp.so ]]; then
  export DSPCC_PLUGIN=$root/build/blend/libdsp.so
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags=(--target=aarch64-linux-gnu -ffreestanding -x c -c "$test_dir/kernels.h")
"$root/dspcc" "${flags[@]}" -O3 -o "$tmp/kernels.o"
"${DSPCC_CLANG:-clang}" "${flags[@]}" -O0 -DREFERENCE -o "$tmp/reference.o"
aarch64-unknown-linux-gnu-gcc -O2 "$test_dir/runtime.c" "$tmp/kernels.o" \
  "$tmp/reference.o" -o "$tmp/blend"
qemu-aarch64 "$tmp/blend"
