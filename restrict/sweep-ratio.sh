#!/bin/sh
# usage: sweep-ratio.sh LOG [compiler]   prints base/patched per C row, median of runs
[ -r "$1" ] || { echo "usage: $0 LOG [compiler]" >&2; exit 2; }
export LC_ALL=C
sed -nE 's/^RES (\S+)-(base|patched) [0-9]+\s+(\S+)_c:\s*([0-9]+(\.[0-9]+)?).*/\1 \3 \2 \4/p' "$1" |
awk '{ print $0, NR }' | sort -k1,1 -k2,2 -k3,3 -k4,4n |
awk -v want="$2" '
function flush() {
    if (n) med[key] = n % 2 ? v[(n + 1) / 2] : (v[n / 2] + v[n / 2 + 1]) / 2
    n = 0
}
{
    k = $1 SUBSEP $2 SUBSEP $3
    if (k != key) { flush(); key = k }
    v[++n] = $4
    if (!(k in first) || $5 < first[k]) first[k] = $5
}
END {
    flush()
    for (k in med) {
        split(k, a, SUBSEP)
        pk = a[1] SUBSEP a[2] SUBSEP "patched"
        if (a[3] != "base" || !(pk in med) || (want != "" && a[1] "" != want ""))
            continue
        b = med[k]; p = med[pk]
        if (b > 0 && p > 0)
            printf "%.17g\t%d\t%s\t%s\t%.1f\t%.1f\t%.2f\n", b / p, first[k], a[1], a[2], b, p, b / p
    }
}' | sort -t "$(printf '\t')" -k1,1gr -k2,2n | cut -f3-
