#!/bin/sh
set -eu
objdump=$1
nm=$2
src=$3
dst=$4
sym=$("$nm" "$src" | awk '$3=="pred16x16_top_dc_10_c" {print "0x"$1}')
textoff=$("$objdump" -h "$src" | awk '$2==".text" {print "0x"$6}')
base=$("$objdump" -h "$src" | awk '$2==".text" {print "0x"$4}')
test -n "$sym" && test -n "$textoff" && test -n "$base" || exit 1
offset=$((textoff + sym - base + 36))
encoding=$(dd if="$src" bs=1 skip="$offset" count=4 2>/dev/null | od -A n -t x1)
test "$(echo "$encoding" | awk '{$1=$1;print}')" = "42 20 00 11"
cp "$src" "$dst"
printf '\102\034\000\021' | dd of="$dst" bs=1 seek="$offset" conv=notrunc 2>/dev/null
