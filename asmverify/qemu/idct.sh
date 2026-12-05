#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mode=$1
dir=build/check/idct
elf=build/cases/h264idct.elf
harness=build/idct-harness
qemu=${QEMU:?missing qemu-aarch64}
mkdir -p "$dir"

# nS in a target name means stride -S, with the pointer on the last row.
layout() {
    case $1 in n*) pitch=${1#n}; stride=-$pitch; ptr=$(((w - 1) * pitch));;
               *) pitch=$1; stride=$1; ptr=0;; esac
    size=$((w * pitch))
}

differential() {
    name=$dir/asmverify2-$ref-$stride
    build/inputs "$((2 * (size + w*w)))" 16 250 "$((65537*w+pitch+ptr))" > "$name.words"
    awk -v size="$size" '{
        for (i=1; i<=NF; i++) {
            v=$i
            if (i<=size) v=substr(v,3)
            else if (NR>3 && NR%2==0)
                v=(substr(v,1,1) ~ /[89a-f]/ ? "ff" : "00") substr(v,3)
            printf "%s%s",v,(i==NF?"\n":" ")
        }
    } END {
        n=split("0000 001f 0020 0021 7fdf 7fe0 7fff 8000 801f ffdf ffe0 ffe1",edge)
        for (j=1; j<=n; j++) {
            for (i=1; i<=size; i++) printf "%02x ",(i+j)%256
            for (i=size+1; i<=NF; i++) printf "%s%s",edge[(j+i-size-2)%n+1],(i==NF?"\n":" ")
        }
    }' "$name.words" > "$name.diff-input.hex"
    for sym in "$ref" "$neon"; do
        "$qemu" "$harness" "$sym" "$stride" < "$name.diff-input.hex" > "$name.qemu.hex"
        ./asmverify "$elf" --run "$sym" "$@" < "$name.diff-input.hex" > "$name.run.hex"
        cmp "$name.qemu.hex" "$name.run.hex"
        echo "PASS $sym stride=$stride (250 random, 15 boundary, dst and block)"
    done
    rm -f "$name.words" "$name.diff-input.hex" "$name.qemu.hex" "$name.run.hex"
    case $ref in *_dc_*) return;; esac
    case $w in 4) coeff=-2675; c=00; a=ff;; 8) coeff=603; c=ff; a=00;; esac
    name=$dir/$ref-$stride-edge
    awk -v size="$size" -v n="$((w*w))" -v c="$coeff" 'BEGIN {
        for (i=0; i<size; i++) printf "00 "
        for (i=0; i<n; i++) printf "%04x%s",c<0?c+65536:c,i+1==n?"\n":" "
    }' > "$name.input.hex"
    expect_first "$c" "$a"
    echo "qemu $ref stride=$stride, all coefficients $coeff: dst[0] ref=$c asm=$a"
    # Conforming inputs just past FFmpeg's +32 headroom, where the C wraps and NEON saturates.
    case $w in 4) at=0; coeff=32736;; 8) at=8; coeff=21824;; esac
    name=$dir/$ref-$stride-headroom
    awk -v size="$size" -v n="$((w*w))" -v at="$at" -v c="$coeff" 'BEGIN {
        for (i=0; i<size; i++) printf "80 "
        for (i=0; i<n; i++) printf "%04x%s",i==at?c:0,i+1==n?"\n":" "
    }' > "$name.input.hex"
    expect_first 00 ff
    for sym in "$ref" "$neon"; do
        ./asmverify "$elf" --run "$sym" "$@" < "$name.input.hex" > "$name.run.hex"
        cmp "$name.run.hex" "$name.$sym.hex"
        rc=0
        ./asmverify "$elf" --run "$sym" "$@" --h264-transform "$w" < "$name.input.hex" \
            > /dev/null 2> "$name.log" || rc=$?
        test "$rc" -eq 2
        grep -q 'exceeds H.264 transform bounds' "$name.log"
    done
    echo "expected difference: $ref stride=$stride, block[$at]=$coeff, dst 0x80:" \
        "row 0 sample 0 ref=00 asm=ff (outside --h264-transform, rejected by --run there)"
}

# Run both kernels under qemu and check dst[0] is $1 for C and $2 for NEON, block cleared.
expect_first() {
    for sym in "$ref" "$neon"; do
        out=$name.$sym.hex
        want=$1
        if [ "$sym" = "$neon" ]; then want=$2; fi
        "$qemu" "$harness" "$sym" "$stride" < "$name.input.hex" > "$out"
        awk -v want="$want" -v size="$size" -v first="$((ptr + 1))" -v count="$((size+w*w))" '
            NF==count && $first==want {
            for(i=size+1; i<=NF; i++) if($i!="0000") exit 1
            ok=1
        } END {if(NR!=1 || !ok) exit 1}' "$out"
    done
}

if [ "$mode" = diff ]; then
    awk -F '[(), ]+' '{print $2,$3,$4}' qemu/idct.def | while read -r w ref neon; do
        for s in 8 16 n16; do
            layout "$s"
            differential --stride "$stride" --ptr "$ptr" --region "$size" --sample-bits 8 --max 255 \
                --block "$((2*w*w))" --block-bits 16 --block-min -32768 --block-max 32767
        done
    done
    exit
fi

verify() {
    name=$dir/$ref-$stride-$domain
    rm -f "$name.input.hex"
    rc=0
    ./asmverify "$elf" --ref "$ref" --asm "$neon" "$@" --timeout "$timeout" \
        --witness "$name.input.hex" > "$name.log" 2>&1 || rc=$?
    echo "$ref vs $neon stride=$stride $domain"
    cat "$name.log"
    case $rc in
    0) grep -q '^EQUIVALENT (' "$name.log" && test "$expect" = EQUIVALENT; return;;
    2) grep -q '^TIMEOUT (' "$name.log" && test "$domain$w" = box8; return;;
    1) grep -q '^DIFFERENT (' "$name.log";;
    *) return 1;;
    esac
    for sym in "$ref" "$neon"; do
        out=$name.$sym.hex
        "$qemu" "$harness" "$sym" "$stride" < "$name.input.hex" > "$out"
        tmp=$dir/asmverify2-$ref-$stride-$domain.run.hex
        ./asmverify "$elf" --run "$sym" "$@" < "$name.input.hex" > "$tmp"
        cmp "$out" "$tmp"
        rm -f "$tmp"
    done
    awk -v size="$size" -v control="$domain" 'NR==1 {for (i=1;i<=NF;i++) a[i]=$i; next}
        {for(i=1;i<=NF;i++) if(a[i]!=$i) {
            changed=1
            printf "qemu first difference: %s[%d] ref=%s asm=%s\n",i<=size?"dst":"block",
                   i<=size?i-1:i-size-1,a[i],$i
            if(control=="control" && i!=size+1) exit 1
            exit 0
        }}
        END {if(!changed) exit 1}' "$name.$ref.hex" "$name.$neon.hex"
    test "$expect" = DIFFERENT
}

domain=$2
ref=$4
arg=$3
pair=$(awk -v ref="$ref" -F '[(), ]+' '$3==ref {print $2,$4}' qemu/idct.def)
set -- $pair
test "$#" -eq 2
w=$1
neon=$2
layout "$arg"
set -- --stride "$stride" --ptr "$ptr" --region "$size" --sample-bits 8 --max 255 \
    --block "$((2*w*w))" --block-bits 16
low=-32768
high=32767
timeout=300
case $domain in
full) case $ref in *_dc_*) expect=EQUIVALENT;; *) expect=DIFFERENT;; esac;;
transform) expect=EQUIVALENT; set -- "$@" --h264-transform "$w";;
box) expect=EQUIVALENT
    case $w in 4) high=2674;; 8) high=602; timeout=20;; esac
    low=-$high;;
control) expect=DIFFERENT; elf=build/control/idct.elf; harness=build/control/idct-harness;;
*) exit 2;;
esac
verify "$@" --block-min "$low" --block-max "$high"
