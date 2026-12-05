#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=${CHECK_DIR:-build/check}
qemu=${QEMU:-qemu-aarch64}
timeout=${QUERY_TIMEOUT:-300}
mkdir -p "$dir"
pair() {
    pitch=${stride#-}
    size=$(((width + 3) * pitch))
    off=$((2 * pitch))
    # With a negative stride the pointer is on the last row.
    if [ "$stride" -lt 0 ]; then off=$((width * pitch)); fi
    name=$dir/$ref-$stride
    if [ "$mode" = control ]; then name=$dir/altered-ref; fi
    rm -f "$name.input.hex"
    echo "./asmverify $elf --ref $ref --asm $asm --region $size --ptr $off --stride $stride --sample-bits 16 --max 1023 --timeout $timeout --witness $name.input.hex"
    rc=0
    ./asmverify "$elf" --ref "$ref" --asm "$asm" --region "$size" --ptr "$off" \
        --stride "$stride" --sample-bits 16 --max 1023 --timeout "$timeout" \
        --witness "$name.input.hex" > "$name.log" 2>&1 || rc=$?
    cat "$name.log"
    if [ "$rc" -ne "$expected" ]; then
        echo "$ref stride $stride: expected status $expected, got $rc" >&2
        return 1
    fi
    if [ "$rc" -eq 0 ]; then grep -q '^EQUIVALENT ' "$name.log"; return; fi
    grep -q '^DIFFERENT ' "$name.log" || return 1
    for who in ref asm; do
        sym=$ref
        if [ "$who" = asm ]; then sym=$asm; fi
        echo "$qemu $harness $sym $stride $off $size < $name.input.hex > $name.$who.hex"
        "$qemu" "$harness" "$sym" "$stride" "$off" "$size" \
            < "$name.input.hex" > "$name.$who.hex" || return 1
        ./asmverify "$elf" --run "$sym" --region "$size" --ptr "$off" \
            --stride "$stride" < "$name.input.hex" > "$name.run.hex" || return 1
        cmp "$name.$who.hex" "$name.run.hex" || return 1
    done
    native=$(awk '
        function dec(x,   v,k) {
            v=0
            for(k=1;k<=length(x);k++) v=16*v+index("0123456789abcdef",substr(x,k,1))-1
            return v
        }
        NR==1 {for(i=1;i<=NF;i++) a[i]=$i}
        NR==2 {for(i=1;i<=NF;i++) if($i!=a[i]) {
            print "byte",2*(i-1),"ref="dec(a[i]),"asm="dec($i)
            exit
        }}' "$name.ref.hex" "$name.asm.hex")
    echo "qemu first difference: $native"
    interp=$(sed -n 's/^first difference at byte \([0-9]*\) (.*): \(ref=[0-9]* asm=[0-9]*\)$/byte \1 \2/p' "$name.log")
    if [ -z "$native" ] || [ "$native" != "$interp" ]; then
        echo "counterexample disagrees with qemu" >&2
        return 1
    fi
}
mode=${1:-normal}
if [ "$mode" = control ]; then
    elf=build/control/altered.elf
    harness=build/control/harness
    width=16
    stride=48
    ref=pred16x16_top_dc_10_c
    asm=ff_pred16x16_top_dc_neon_10
    expected=1
    pair
else
    elf=build/cases/h264pred.elf
    harness=build/harness
    case $mode in
    normal) awk -F '[(), ]+' '{print $2, $3, $4}' qemu/pairs.def > "$dir/pairs";;
    fixed) elf=build/cases/h264pred-fixed.elf
           harness=build/fixed-harness
           dir=$dir/fixed
           mkdir -p "$dir"
           awk -F '[(), ]+' '$3=="pred16x16_plane_10_c" {print $2, $3, $4}' qemu/pairs.def > "$dir/pairs";;
    *) echo "unknown check: $mode" >&2; exit 2;;
    esac
    test -s "$dir/pairs"
    failed=0
    while read -r width ref asm; do
        expected=0
        if [ "$mode" = normal ] && [ "$ref" = pred16x16_plane_10_c ]; then expected=1; fi
        for stride in 32 48 -48; do pair || failed=1; done
    done < "$dir/pairs"
    exit "$failed"
fi
