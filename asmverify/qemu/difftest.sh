#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
n=${1:-500}
if [ "$#" -gt 0 ]; then shift; fi
if [ "$#" -eq 0 ]; then
    set -- $(awk -F '[(), ]+' '{print $3, $4}' qemu/pairs.def)
fi
case $n in ''|*[!0-9]*) echo "invalid input count: $n" >&2; exit 2;; esac
tool=${ASMVERIFY:-./asmverify}
elf=${CASE_ELF:-build/cases/h264pred.elf}
harness=${CASE_HARNESS:-build/harness}
qemu=${QEMU:-qemu-aarch64}
dir=${DIFF_DIR:-build/check/diff}
mkdir -p "$dir"
for sym do
    case $sym in *16x16*) w=16;; *8x8*) w=8;; *) echo "unknown block size: $sym" >&2; exit 2;; esac
    for stride in 32 48; do
        off=$((2 * stride))
        size=$(((w + 3) * stride))
        count=$((n / 2))
        if [ "$stride" = 48 ]; then count=$((n - count)); fi
        for bits in 10 16; do
            seed=$((65537 * stride + 17 * w + bits))
            build/inputs "$size" "$bits" "$count" "$seed" > "$dir/input.hex"
            "$qemu" "$harness" "$sym" "$stride" "$off" "$size" \
                < "$dir/input.hex" > "$dir/expected.hex"
            "$tool" "$elf" --run "$sym" --stride "$stride" --max 65535 \
                --ptr "$off" --region "$size" < "$dir/input.hex" > "$dir/actual.hex"
            if ! cmp -s "$dir/expected.hex" "$dir/actual.hex"; then
                echo "difftest FAIL $sym stride=$stride bits=$bits seed=$seed"
                awk 'NR==FNR { native[FNR]=$0; next } $0 != native[FNR] {
                    n=split(native[FNR], a)
                    for(i=1; i<=n; i++) if($i!=a[i]) {
                        printf "input %d, byte %d: qemu=%s interpreter=%s\n", FNR, 2*(i-1), a[i], $i
                        exit
                    }
                }' "$dir/expected.hex" "$dir/actual.hex"
                exit 1
            fi
        done
    done
    echo "PASS $sym ($n random + 6 boundary per width, 10/16 bits, strides 32/48)"
done
