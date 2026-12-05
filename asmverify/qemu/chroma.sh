#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mode=${1:?usage: chroma.sh lanes|diff|check REF H [STRIDE]|symbolic REF H [STRIDE]|control|outside|summary}
shift
dir=build/check/chroma
elf=build/cases/h264chroma.elf
harness=build/chroma-harness
qemu=${QEMU:?missing qemu-aarch64}
timeout=${QUERY_TIMEOUT:-300}
stride=16
mkdir -p "$dir"

neon_of() {
    awk -v ref="$1" -F '[(), ]+' '$3==ref {print $4}' qemu/chroma.def
}

# dst is h rows; src has the extra row C reads and the 16-byte rows mc8 loads.
# With a negative stride both pointers start on the last row.
layout() {
    pitch=${stride#-}
    dptr=0
    sptr=0
    if [ "$stride" -lt 0 ]; then dptr=$(((h - 1) * pitch)); sptr=$((h * pitch)); fi
    dsize=$((h * pitch))
    ssize=$(((h + 1) * pitch))
    flags="--region $dsize --ptr $dptr --stride $stride --sample-bits 8 --max 255"
    flags="$flags --src $ssize --src-ptr $sptr --arg W3=$h"
}

bytes() {
    build/inputs "$((dsize + ssize))" 16 "$1" "$2" |
        awk '{for (i=1; i<=NF; i++) printf "%s %s%s", substr($i,1,2), substr($i,3,2), i==NF ? "\n" : " "}'
}

replay() {
    x=$xs
    y=$ys
    for a in $(sed -n 's/^arguments //p' "$name.log"); do
        case $a in W4=*) x=${a#W4=};; W5=*) y=${a#W5=};; esac
    done
    for sym in "$ref" "$neon"; do
        "$qemu" "$harness" "$sym" "$stride" "$h" "$x" "$y" "$dsize" "$ssize" "$dptr" "$sptr" \
            < "$name.input.hex" > "$name.$sym.hex" || return 1
        ./asmverify "$elf" --run "$sym" $flags --arg "W4=$x" --arg "W5=$y" \
            < "$name.input.hex" > "$name.run.hex" || return 1
        cmp "$name.$sym.hex" "$name.run.hex" || return 1
    done
    native=$(awk 'function dec(x) {
            return 16 * (index("0123456789abcdef", substr(x,1,1)) - 1) + index("0123456789abcdef", substr(x,2,1)) - 1
        }
        NR==1 {for (i=1; i<=NF; i++) a[i]=$i}
        NR==2 {for (i=1; i<=NF; i++) if ($i!=a[i]) {
            printf "byte %d ref=%d asm=%d\n", i-1, dec(a[i]), dec($i)
            exit
        }}' "$name.$ref.hex" "$name.$neon.hex")
    interp=$(sed -n 's/^first difference at byte \([0-9]*\) (.*): \(ref=[0-9]* asm=[0-9]*\)$/byte \1 \2/p' "$name.log")
    echo "qemu x=$x y=$y first difference: $native"
    test -n "$native" && test "$native" = "$interp"
}

expected() {
    test "$expect" = ANY || test "$expect" = "$1"
}

# Verifies REF against its NEON at h with x and y concrete or LOW:HIGH.
verify() {
    neon=$(neon_of "$ref")
    test -n "$neon"
    layout
    name=$dir/$tag-$ref-s$stride-h$h-x$xs-y$ys
    rm -f "$name.input.hex"
    rc=0
    ./asmverify "$elf" --ref "$ref" --asm "$neon" $flags --arg "W4=$xs" --arg "W5=$ys" \
        --timeout "$timeout" --witness "$name.input.hex" > "$name.log" 2>&1 || rc=$?
    result=$(sed -n 's/^\([A-Z]*\) (\([0-9]*\) quer[a-z]*, \([0-9.]*\) s, stride .*)$/\1 \2 \3/p' "$name.log")
    echo "$ref $h $xs $ys ${result:-ERROR ? ?} $stride"
    case $rc in
    0) grep -q '^EQUIVALENT (' "$name.log" && expected EQUIVALENT && return;;
    1) grep -q '^DIFFERENT (' "$name.log" && replay && expected DIFFERENT && return;;
    2) grep -q '^TIMEOUT (' "$name.log" && ! expected DIFFERENT && return;;
    esac
    cat "$name.log" >&2
    echo "expected $expect" >&2
    return 1
}

case $mode in
lanes)
    d=$dir/lanes
    mkdir -p "$d"
    p=${A64_PREFIX:?missing cross-tool prefix}
    cp qemu/harness.c "$d/harness.c"
    echo 'PAIR(1, chroma_extra, chroma_extra)' > "$d/pairs.def"
    "${p}as" qemu/chroma-lanes.s -o "$d/kernel.o"
    "${p}ld" -Ttext=0x400000 -e chroma_extra "$d/kernel.o" -o "$d/kernel.elf"
    "${p}gcc" -O2 -std=c17 -Wall -Wextra -no-pie "$d/harness.c" "$d/kernel.o" -o "$d/harness"
    build/inputs 160 16 1000 52711 > "$d/input.hex"
    awk 'BEGIN { k=split("0000 0001 00ff 0080 7f00 ff00 8001 ffff",p)
      for (a=1; a<=k; a++) for (b=1; b<=k; b++)
        for (j=0; j<80; j++) printf "%s%s", j==25 ? p[b] : p[a], j==79 ? "\n" : " "
    }' >> "$d/input.hex"
    ./asmverify "$d/kernel.elf" --run chroma_extra --region 160 --ptr 16 --stride 16 --max 65535 \
        < "$d/input.hex" > "$d/interpreter.hex"
    "$qemu" "$d/harness" chroma_extra 16 16 160 < "$d/input.hex" > "$d/qemu.hex"
    cmp "$d/interpreter.hex" "$d/qemu.hex"
    awk '{ for (i=37; i<=40; i++) if ($i!="0000") exit 1 }
         END {printf "%d cases matched QEMU, including D-register upper zeros\n", NR}' "$d/qemu.hex"
    ;;
diff)
    if [ "$#" -eq 0 ]; then set -- $(awk -F '[(), ]+' '{print $3, $4}' qemu/chroma.def); fi
    for sym do
        for sh in 16:2 16:4 16:8 16:16 -16:4; do
            stride=${sh%:*}
            h=${sh#*:}
            layout
            for x in 0 1 2 3 4 5 6 7; do
                for y in 0 1 2 3 4 5 6 7; do
                    name=$dir/diff-$sym-$stride-$h-$x-$y
                    bytes 8 "$((4096 * h + 64 * x + y))" > "$name.in.hex"
                    "$qemu" "$harness" "$sym" "$stride" "$h" "$x" "$y" "$dsize" "$ssize" "$dptr" "$sptr" \
                        < "$name.in.hex" > "$name.qemu.hex"
                    ./asmverify "$elf" --run "$sym" $flags --arg "W4=$x" --arg "W5=$y" \
                        < "$name.in.hex" > "$name.run.hex"
                    cmp "$name.qemu.hex" "$name.run.hex"
                    rm -f "$name.in.hex" "$name.qemu.hex" "$name.run.hex"
                done
            done
        done
        echo "PASS $sym (64 x,y by h 2/4/8/16 at stride 16 and h 4 at -16, 11 buffers each)"
    done
    ;;
check)
    ref=$1
    h=$2
    stride=${3:-16}
    tag=enum
    expect=EQUIVALENT
    out=$dir/enum-$ref-s$stride-h$h.txt
    : > "$out"
    for xs in 0 1 2 3 4 5 6 7; do
        for ys in 0 1 2 3 4 5 6 7; do
            verify >> "$out"
        done
    done
    awk '{n++; v[$5]++; q+=$6; t+=$7} END {printf "%s h=%d stride %d: %d runs, %d EQUIVALENT, %d queries, %.1f s\n",
        $1, $2, $8, n, v["EQUIVALENT"], q, t; exit n != 64 || v["EQUIVALENT"] != 64}' "$out"
    ;;
symbolic)
    ref=$1
    h=$2
    stride=${3:-16}
    tag=sym
    expect=EQUIVALENT
    out=$dir/sym-$ref-s$stride-h$h.txt
    : > "$out"
    for xy in "1:7 1:7" "0 1:7" "1:7 0" "0 0"; do
        set -- $xy
        xs=$1
        ys=$2
        verify >> "$out"
    done
    cat "$out"
    awk '$5 != "EQUIVALENT" {exit 1}' "$out"
    ;;
control)
    elf=build/control/chroma.elf
    harness=build/control/chroma-harness
    tag=control
    ref=put_h264_chroma_mc8_8_c
    h=8
    expect=DIFFERENT; xs=3; ys=5; verify
    expect=EQUIVALENT; xs=0; ys=0; verify
    ref=avg_h264_chroma_mc4_8_c
    h=4
    expect=DIFFERENT; xs=1; ys=0; verify
    ref=put_h264_chroma_mc8_8_c
    h=8
    expect=DIFFERENT; xs=1:7; ys=1:7; verify
    echo "PASS rounding constant 31 caught, also with symbolic x, y; qemu agrees; no effect at x=y=0"
    ;;
outside)
    tag=outside
    expect=ANY
    for ref in $(awk -F '[(), ]+' '{print $3}' qemu/chroma.def); do
        for xy in "8 0" "0 8" "8 8" "7 8" "-1 0" "0 -1" "-1 -1"; do
            set -- $xy
            xs=$1; ys=$2; h=4; verify || true
        done
    done
    ;;
summary)
    cat $dir/enum-*.txt | awk '
        { c = ($3 ? "x>0" : "x=0") "," ($4 ? "y>0" : "y=0")
          k = $1 " " c; n[k]++; e[k] += $5 == "EQUIVALENT"; q[k] += $6; t[k] += $7
          if ($7 > m[k]) m[k] = $7
          N++; E += $5 == "EQUIVALENT"; Q += $6; T += $7 }
        END {
          for (k in n) printf "%-28s %-8s %4d runs %4d EQUIVALENT %7d queries %8.1f s (max %.2f s)\n",
              substr(k, 1, index(k, " ") - 1), substr(k, index(k, " ") + 1), n[k], e[k], q[k], t[k], m[k]
          printf "total %d runs, %d EQUIVALENT, %d queries, %.1f s\n", N, E, Q, T
        }' | sort
    ;;
*) echo "unknown mode: $mode" >&2; exit 2;;
esac
