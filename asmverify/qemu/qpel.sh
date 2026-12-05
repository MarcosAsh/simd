#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mode=$1
dir=build/check/qpel
elf=build/cases/h264qpel.elf
harness=build/qpel-harness
qemu=${QEMU:?missing qemu-aarch64}
mkdir -p "$dir"

# dst rows then w + 5 source rows with a 2-byte left margin, as in qpel-harness
layout() {
    pitch=${stride#-}
    size=$((w * pitch))
    ptr=0 src=$((2 * pitch + 2))
    if [ "$stride" -lt 0 ]; then ptr=$(((w - 1) * pitch)) src=$(((w + 2) * pitch + 2)); fi
    set -- --stride "$stride" --ptr "$ptr" --region "$size" --sample-bits 8 --max 255 \
        --src "$(((w + 5) * pitch))" --src-ptr "$src"
    args="$*"
}

lanes() {
    p=${A64_PREFIX:?missing cross-tool prefix}
    cp qemu/harness.c "$dir/harness.c"
    echo 'PAIR(1, qpel_lanes, qpel_lanes)' > "$dir/pairs.def"
    "${p}as" qemu/qpel-lanes.s -o "$dir/lanes.o"
    "${p}ld" -Ttext=0x400000 -e qpel_lanes "$dir/lanes.o" -o "$dir/lanes.elf"
    "${p}gcc" -O2 -std=c17 -Wall -Wextra -no-pie "$dir/harness.c" "$dir/lanes.o" -o "$dir/lanes-harness"
    build/inputs 304 16 2000 9157 > "$dir/lanes.hex"
    awk 'BEGIN { k=split("0000 0001 0010 0011 00ff 0100 7fef 7ff0 7fff 8000 8010 ff00 ffef fff0 ffff",p)
      for (a=1; a<=k; a++) for (b=1; b<=k; b++) for (j=0; j<152; j++)
        printf "%s%s",(j%3==1)?p[b]:p[a],(j==151?"\n":" ")
    }' >> "$dir/lanes.hex"
    ./asmverify "$dir/lanes.elf" --run qpel_lanes --region 304 --ptr 16 --stride 16 --max 65535 \
        < "$dir/lanes.hex" > "$dir/lanes.run.hex"
    "$qemu" "$dir/lanes-harness" qpel_lanes 16 16 304 < "$dir/lanes.hex" > "$dir/lanes.qemu.hex"
    cmp "$dir/lanes.run.hex" "$dir/lanes.qemu.hex"
    echo "$(wc -l < "$dir/lanes.hex") qpel lane cases matched QEMU"
}

differential() {
    layout
    name=$dir/asmverify2-$ref-$stride
    build/inputs "$((2 * (2 * w + 5) * pitch))" 8 300 "$((7919 * w + pitch + ptr))" |
        awk '{for (i=1; i<=NF; i++) {
            v=substr($i,3)
            if (NR>3 && NR%3==0) v=(substr(v,1,1) ~ /[89a-f]/ ? "ff" : "00")
            printf "%s%s",v,(i==NF?"\n":" ")
        }}' > "$name.in.hex"
    for sym in "$ref" "$neon"; do
        "$qemu" "$harness" "$sym" "$stride" < "$name.in.hex" > "$name.$sym.qemu.hex"
        ./asmverify "$elf" --run "$sym" $args < "$name.in.hex" > "$name.$sym.run.hex"
        cmp "$name.$sym.qemu.hex" "$name.$sym.run.hex"
    done
    cmp -s "$name.$ref.qemu.hex" "$name.$neon.qemu.hex" || echo "NOTE $ref and $neon differ under qemu"
    echo "PASS $ref $neon stride=$stride (300 random, 100 of them 0/255, 3 fixed)"
    rm -f "$name".*
}

verify() {
    layout
    name=$dir/$ref-$stride-$domain
    rm -f "$name.input.hex"
    rc=0
    ./asmverify "$elf" --ref "$ref" --asm "$neon" $args --timeout 300 \
        --witness "$name.input.hex" > "$name.log" 2>&1 || rc=$?
    echo "$ref vs $neon stride=$stride $domain"
    cat "$name.log"
    case $rc in
    0) grep -q '^EQUIVALENT (' "$name.log" && test "$domain" != control; return;;
    1) grep -q '^DIFFERENT (' "$name.log";;
    *) return 1;;
    esac
    for sym in "$ref" "$neon"; do
        "$qemu" "$harness" "$sym" "$stride" < "$name.input.hex" > "$name.$sym.hex"
        ./asmverify "$elf" --run "$sym" $args < "$name.input.hex" > "$name.run.hex"
        cmp "$name.$sym.hex" "$name.run.hex"
    done
    rm -f "$name.run.hex"
    awk -v size="$size" 'NR==1 {for (i=1;i<=NF;i++) a[i]=$i; next}
        {for (i=1;i<=NF;i++) if (a[i]!=$i) {
            printf "qemu first difference: dst[%d] ref=%s asm=%s\n",
                   i-1, a[i], $i
            exit 0
        }; exit 1}' "$name.$ref.hex" "$name.$neon.hex"
    test "$domain" = control
}

case $mode in
lanes) lanes; exit;;
diff)
    awk -F '[(), ]+' '{print $2,$3,$4}' qemu/qpel.def | while read -r w ref neon; do
        for stride in $((w + 8)) $((2 * w + 8)) -$((w + 8)); do
            differential
        done
    done
    exit;;
check) ;;
*) exit 2;;
esac

domain=$2
ref=$3
stride=${4:-}
pair=$(awk -v ref="$ref" -F '[(), ]+' '$3==ref {print $2,$4}' qemu/qpel.def)
set -- $pair
test "$#" -eq 2
w=$1
neon=$2
case $domain in
full) ;;
control) elf=build/control/qpel.elf; harness=build/control/qpel-harness;;
*) exit 2;;
esac
if [ -n "$stride" ] || [ "$domain" = control ]; then
    stride=${stride:-$((w + 8))}
    verify
    exit
fi
for stride in $((w + 8)) -$((w + 8)); do verify; done
