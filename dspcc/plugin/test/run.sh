#!/bin/sh
# usage: run.sh [TEST|DIR...]   runs the RUN: lines of each test
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
plugin=${DSPCC_PLUGIN:-$root/plugin/libdsp.so}
export DSPCC_PLUGIN="$plugin"
bin=${LLVM_BIN:-$(dirname "$(command -v opt)")}
case "$here$plugin" in
*[!A-Za-z0-9_./+-]*) echo "run.sh: unsupported character in $here or $plugin" >&2; exit 2 ;;
esac
tmp=$(mktemp -d "$here/Output.XXXXXX") || exit 2
trap 'rm -rf "$tmp"' EXIT

have() {
    case $1 in
    host-avx2) grep -qw avx2 /proc/cpuinfo 2>/dev/null ;;
    lld) [ -x "$bin/ld.lld" ] ;;
    *) false ;;
    esac
}

[ $# -gt 0 ] || set -- "$here"
for a; do
    a=$(cd "$(dirname "$a")" && pwd)/$(basename "$a")
    find "$a" -name 'Output*' -prune -o -type f \
        \( -name '*.ll' -o -name '*.c' -o -name '*.test' \) -print || exit 2
done | sort > "$tmp/list" || exit 2
[ -s "$tmp/list" ] || { echo "run.sh: no tests" >&2; exit 2; }

if have lld; then lld='s/%if lld %{\(.*\)%}/\1/'; else lld='s/%if lld %{.*%}/:/'; fi
pass=0 fail=0 skip=0 i=0
while read -r t; do
    name=${t#"$here"/}
    for f in $(sed -n 's/^.*REQUIRES:[[:space:]]*//p' "$t"); do
        have "$f" || { echo "UNSUPPORTED: $name"; skip=$((skip + 1)); continue 2; }
    done
    i=$((i + 1))
    sed -n 's/^.*RUN:[[:space:]]*//p' "$t" | sed -e 's/%%/\x01/g' -e "$lld" \
        -e 's/%dspcc/\x02/g' -e 's/%plugin/\x03/g' -e 's/%s/\x04/g' \
        -e 's/%S/\x05/g' -e 's/%t/\x06/g' \
        -e "s|\x02|$root/dspcc|g" -e "s|\x03|$plugin|g" -e "s|\x04|$t|g" \
        -e "s|\x05|$(dirname "$t")|g" -e "s|\x06|$tmp/$i.tmp|g" \
        -e 's/\x01/%/g' > "$tmp/$i.sh"
    if [ ! -s "$tmp/$i.sh" ]; then
        echo "FAIL: $name (no RUN line)"; fail=$((fail + 1))
    elif (cd "$(dirname "$t")" && bash -e -o pipefail "$tmp/$i.sh") > "$tmp/$i.log" 2>&1 </dev/null; then
        echo "PASS: $name"; pass=$((pass + 1))
    else
        echo "FAIL: $name"; cat "$tmp/$i.sh" "$tmp/$i.log"; fail=$((fail + 1))
    fi
done < "$tmp/list"
echo "passed $pass, failed $fail, unsupported $skip"
[ $fail = 0 ]
