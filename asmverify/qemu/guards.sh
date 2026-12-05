#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/check/guards
mkdir -p "$dir"
elf=$dir/fixtures.elf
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
check() {
    ./asmverify "$elf" --ref identity --asm "$1" --region 2 --ptr 0 --stride 2
}
fail 'symbolic branch at PC 0x[0-9a-f]+' check symbolic_branch
fail 'symbolic address at PC 0x[0-9a-f]+' check symbolic_address
fail 'out-of-bounds read at 0x100000002 at PC' check cross_end
fail 'out-of-bounds write at 0x[0-9a-f]+ at PC' check readonly_store
fail 'uninitialised stack read at 0x[0-9a-f]+ at PC' check stack_read
fail 'misaligned SP base at PC' check scalar_sp
fail 'misaligned SP base at PC' check neon_sp
fail 'unsupported opcode UDIVXr.* at PC 0x' check unknown_op
fail 'unspecified entry registers at byte 0' check unknown_output
check stack_roundtrip > "$dir/stack.log"
grep '^EQUIVALENT ' "$dir/stack.log"
printf 'c104\n' | ./asmverify "$elf" --run stack_roundtrip --region 2 --ptr 0 --stride 2 --max 65535 > "$dir/sample.hex"
grep -qx 'c104' "$dir/sample.hex"

set -- ./asmverify "$elf" --ref identity --asm change_two --region 4 --ptr 0 --stride 4
rc=0
"$@" --all > "$dir/all.log" 2>&1 || rc=$?
test "$rc" -eq 1
test "$(grep -c '^MISMATCH at queried byte ' "$dir/all.log")" -eq 2
grep '^DIFFERENT (2 queries,' "$dir/all.log"

cat > "$dir/bad-model" <<'SOLVER'
#!/bin/sh
while IFS= read -r command; do
    case "$command" in
        '(check-sat)') echo sat;;
        '(get-value '*) echo '((wrong #x0000))';;
        '(exit)') exit 0;;
    esac
done
SOLVER
cat > "$dir/stall" <<'SOLVER'
#!/bin/sh
exec sleep 30
SOLVER
chmod +x "$dir/bad-model" "$dir/stall"
fail 'unexpected variable in model' "$@" --solver "$dir/bad-model"
fail 'solver timeout' "$@" --solver "$dir/stall" --timeout 1

set -- --region 2 --sample-bits 8 --max 3 --ptr 0 --stride 2 \
    --block 8 --block-bits 32 --block-min -17
fail 'out-of-bounds read at 0x200000008 at PC' ./asmverify "$elf" --ref identity --asm block_end "$@"
./asmverify "$elf" --ref identity --asm clip_regions "$@" --block-max -14 > "$dir/ranges.log"
grep '^EQUIVALENT ' "$dir/ranges.log"
rc=0
./asmverify "$elf" --ref identity --asm clip_regions "$@" --block-max -13 \
    --witness "$dir/ranges.hex" > "$dir/ranges.log" || rc=$?
test "$rc" -eq 1
grep '^first difference at block byte 0: ref=4294967283 asm=4294901760$' "$dir/ranges.log"
grep -Ex '0[0-3] 0[0-3] fffffff3 ffffff(ef|f[0-3])' "$dir/ranges.hex"
./asmverify "$elf" --run identity "$@" --block-max -13 < "$dir/ranges.hex" > "$dir/ranges.run.hex"
cmp "$dir/ranges.hex" "$dir/ranges.run.hex"
echo "PASS independent pixel and coefficient bounds, block overrun, signed witness"
echo "PASS interpreter errors, stack roundtrip, --all, malformed model, solver timeout"
