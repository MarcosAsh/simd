#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/check/conf2
mkdir -p "$dir"
export TMPDIR="$PWD/$dir"
p=${A64_PREFIX:?missing cross-tool prefix}
q=${QEMU:?missing qemu-aarch64 path}
cp qemu/harness.c "$dir/harness.c"
echo 'PAIR(1, neon_extra, neon_extra)' > "$dir/pairs.def"
"${p}as" qemu/conf2.s -o "$dir/kernel.o"
"${p}ld" -Ttext=0x400000 -e neon_extra "$dir/kernel.o" -o "$dir/kernel.elf"
"${p}gcc" -O2 -std=c17 -Wall -Wextra -no-pie "$dir/harness.c" "$dir/kernel.o" -o "$dir/harness"
build/inputs 416 16 1000 24302 > "$dir/input.hex"
awk 'BEGIN { k=split("0000 0001 7ffe 7fff 8000 8001 fffe ffff",p)
  for (a=1; a<=k; a++) for (b=1; b<=k; b++) {
    for (j=0; j<208; j++) {
      v=(j>=16 && j<24)?p[b]:p[a]
      printf "%s%s",v,(j==207?"\n":" ")
    }
  }
}' >> "$dir/input.hex"
./asmverify "$dir/kernel.elf" --run neon_extra --region 416 --ptr 16 --stride 16 --max 65535 < "$dir/input.hex" > "$dir/interpreter.hex"
"$q" "$dir/harness" neon_extra 16 16 416 < "$dir/input.hex" > "$dir/qemu.hex"
cmp "$dir/interpreter.hex" "$dir/qemu.hex"
echo "PASS $(wc -l < "$dir/qemu.hex") cases of the IDCT opcodes matched QEMU"
