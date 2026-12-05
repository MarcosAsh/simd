#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/check/wrong-model
mkdir -p "$dir"
rc=0
ASMVERIFY=build/control/asmverify DIFF_DIR="$dir" \
    qemu/difftest.sh 0 ff_pred16x16_top_dc_neon_10 > "$dir/result.log" 2>&1 || rc=$?
cat "$dir/result.log"
test "$rc" -eq 1
grep -q '^difftest FAIL ' "$dir/result.log"
echo "PASS wrong NEON rounding caught by difftest"
ASMVERIFY=./asmverify DIFF_DIR=build/check/restored-model \
    qemu/difftest.sh 0 ff_pred16x16_top_dc_neon_10
qemu/equivalence.sh control
