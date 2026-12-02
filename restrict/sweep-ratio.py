#!/usr/bin/env python3
# usage: sweep-ratio.py LOG [compiler]   prints base/patched per C row, median of runs
import re, sys, statistics as st, collections
d = collections.defaultdict(list)
for l in open(sys.argv[1], errors="replace"):
    m = re.match(r"RES (\S+)-(base|patched) \d+\s+(\S+)_c:\s*([\d.]+)", l)
    if m:
        d[(m[1], m[3], m[2])].append(float(m[4]))
rows = []
for (cc, fn, v), xs in d.items():
    if v == "base" and (cc, fn, "patched") in d:
        b, p = st.median(xs), st.median(d[(cc, fn, "patched")])
        if p > 0 and b > 0:
            rows.append((cc, fn, b, p, b / p))
want = sys.argv[2] if len(sys.argv) > 2 else None
for cc, fn, b, p, r in sorted(rows, key=lambda x: -x[4]):
    if not want or cc == want:
        print(f"{cc}\t{fn}\t{b:.1f}\t{p:.1f}\t{r:.2f}")
