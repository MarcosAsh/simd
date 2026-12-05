#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
name=build/check/two-level-48
ref=pred16x16_plane_10_c
asm=ff_pred16x16_plane_neon_10
awk 'BEGIN {
    for (x = 8; x < 16; x++) {
        sample[48 - 24 + x] = 1023
        sample[48 + 24*x - 1] = 1023
    }
    for (i = 0; i < 456; i++)
        printf "%04x%s", sample[i], i == 455 ? "\n" : " "
}' > "$name.input.hex"
"$QEMU" build/harness "$ref" 48 96 912 < "$name.input.hex" > "$name.ref.hex"
"$QEMU" build/harness "$asm" 48 96 912 < "$name.input.hex" > "$name.asm.hex"
"$QEMU" build/fixed-harness "$asm" 48 96 912 < "$name.input.hex" > "$name.fixed.hex"
awk 'NF!=456 || (NR==1 && $49!="0000") || (NR==2 && $49!="03ff") {exit 1}
     END {if (NR!=2) exit 1}' "$name.ref.hex" "$name.asm.hex"
cmp "$name.ref.hex" "$name.fixed.hex"
echo "PASS two-level plane input at stride 48 (C 0, upstream 1023, fixed 0)"
