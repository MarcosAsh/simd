#!/bin/bash
# usage: run-seeds.sh LABEL, from the directory above an FFmpeg src and build tree
cd build || exit 1
make -j8 checkasm >/dev/null 2>&1 || { echo BUILD FAILED; exit 1; }
out=../runs-$1; rm -rf $out; mkdir -p $out
seq 1 1000 | xargs -P 8 -I{} sh -c './tests/checkasm/checkasm --test=h264pred {} > '$out'/{}.log 2>&1 || echo {} >> '$out'/failed'
n=0; [ -f $out/failed ] && n=$(wc -l < $out/failed | tr -d ' ')
echo "$1: $n failing seeds of 1000"
[ -f $out/failed ] && { sort -n $out/failed | head -20 | tr '\n' ' '; echo; cat $out/*.log | grep -E "^   pred" | sed 's/ (.*//' | sort | uniq -c; }
