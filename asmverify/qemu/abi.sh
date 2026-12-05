#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/check/abi
elf=$dir/abi.elf
mkdir -p "$dir"
fail() {
    want=$1
    shift
    rc=0
    "$@" > "$dir/result.log" 2>&1 || rc=$?
    if [ "$rc" -ne 2 ] || ! grep -Eq "$want" "$dir/result.log"; then
        cat "$dir/result.log" >&2
        echo "expected exit 2 matching $want, got $rc" >&2
        exit 1
    fi
    cat "$dir/result.log"
}
pair() {
    ./asmverify "$elf" --ref ref --asm "$1" --region 64 --ptr 32 --stride "$2"
}

for s in 16 -16; do
    pair saves "$s" > "$dir/saves.log"
    grep -x "EQUIVALENT (0 queries, [0-9.]* s, stride $s, ptr 32)" "$dir/saves.log"
    fail 'bad: callee-saved registers not restored: SP X19 D8$' pair bad "$s"
    fail 'clobber_fp: callee-saved registers not restored: X29$' pair clobber_fp "$s"
    fail 'clobber_d15: callee-saved registers not restored: D15$' pair clobber_d15 "$s"
    fail 'same address' pair ref_alias "$s"
done
printf '0000 0000\n' > "$dir/two.hex"
fail 'bad: callee-saved' ./asmverify "$elf" --run bad --region 4 --ptr 0 --stride 2 < "$dir/two.hex"
echo "PASS SP, x19-x29 and d8-d15 checked at return, upper halves of v8-v15 free"

# Adding the stride as w1, uxtw only goes wrong when the stride is negative.
pair bad_stride 16
rc=0
pair bad_stride -16 > "$dir/stride.log" 2>&1 || rc=$?
cat "$dir/stride.log"
test "$rc" -ne 0
grep -Eq '^DIFFERENT |out-of-bounds' "$dir/stride.log"
echo "PASS bad_stride rejected at stride -16"

idct=build/cases/h264idct.elf
set -- --region 32 --ptr 0 --stride 8 --sample-bits 8 --max 255 --block 32 --block-bits 16
fail 'empty input domain \(unsat\)' ./asmverify "$idct" --ref ff_h264_idct_add_8_c \
    --asm ff_h264_idct_dc_add_8_c "$@" --block-min 20000 --block-max 32767 --h264-transform 4
echo "PASS contradictory bounds rejected"

zero=$(awk 'BEGIN {for (i = 0; i < 48; i++) printf "%s ", i < 32 ? "00" : "0000"}')
echo "$zero" | ./asmverify "$idct" --run ff_h264_idct_dc_add_8_c "$@" --block-min -5 --block-max 5 > /dev/null
echo "$zero" | sed 's/^00/ff/' > "$dir/dst.hex"
fail 'sample ff outside the proof domain at byte 0' ./asmverify "$idct" \
    --run ff_h264_idct_dc_add_8_c "$@" --max 254 < "$dir/dst.hex"
echo "$zero" | sed 's/ 0000 / 0006 /' > "$dir/block.hex"
fail 'sample 0006 outside the proof domain at block byte 0' ./asmverify "$idct" \
    --run ff_h264_idct_dc_add_8_c "$@" --block-min -5 --block-max 5 < "$dir/block.hex"
echo "$zero" | sed 's/ 0000 / fffa /' > "$dir/block.hex"
fail 'sample fffa outside the proof domain at block byte 0' ./asmverify "$idct" \
    --run ff_h264_idct_dc_add_8_c "$@" --block-min -5 --block-max 5 < "$dir/block.hex"
echo "PASS --run rejects samples outside --max and the block range"

# Answers unsat with default options and sat with any others.
cat > "$dir/split" <<'SOLVER'
#!/bin/sh
answer=unsat
if [ "$#" -gt 0 ]; then answer=sat; fi
while IFS= read -r command; do
    case "$command" in
        '(check-sat)') echo "$answer";;
        '(get-value '*) echo '()';;
        '(exit)') exit 0;;
    esac
done
SOLVER
chmod +x "$dir/split"
set -- "$idct" --ref ff_h264_idct_dc_add_8_c --asm ff_h264_idct_dc_add_neon "$@"
./asmverify "$@" --solver "$dir/split" > "$dir/split.log"
grep '^EQUIVALENT ' "$dir/split.log"
fail 'solver disagreement' ./asmverify "$@" --solver "$dir/split" --confirm
./asmverify "$@" --confirm | grep '^EQUIVALENT '
for fake in crash empty unknown unsat_extra unsat_rc1; do
    [ -x "qemu/fake/$fake" ] || { echo "missing fake solver qemu/fake/$fake" >&2; exit 1; }
    fail 'solver|TIMEOUT' ./asmverify "$@" --solver "qemu/fake/$fake"
done
echo "PASS --confirm catches a disagreeing solver; broken solvers are errors"
