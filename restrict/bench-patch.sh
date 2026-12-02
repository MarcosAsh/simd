#!/bin/bash
# usage: bench-patch.sh NAME PATCH "CONFIGURE_FLAGS" "TESTS"
# Times every C row of TESTS with and without PATCH: as a Kubernetes Job on
# an arm64 node (gcc and clang) and over ssh on a Mac (clang).
# KUBECTL, BENCH_NODE and BENCH_MAC select the cluster, node and Mac host.
# The Mac needs FFmpeg at $commit in ~/dev/simd-bench/sweep/base.
# Logs: pi5-NAME.log, m4-NAME.log
set -e
name=$1 patch=$2 flags=$3 tests=$4
here=$(cd "$(dirname "$0")" && pwd)
commit=6efe500d2e9e24a81bffda8825511f6bc9760cb1
k="${KUBECTL:-kubectl} -n jobs"
node=${BENCH_NODE:-raspberrypi}
mac=${BENCH_MAC:?set BENCH_MAC to the ssh host}

$k delete job simd-bench-$name --ignore-not-found >/dev/null
$k delete configmap simd-bench-$name-patch --ignore-not-found >/dev/null
rm -f "$here/m4-$name.tsv" "$here/m4-$name.log"
$k create configmap simd-bench-$name-patch --from-file=p.patch="$patch"
cat > "$here/simd-bench-$name.yaml" <<EOF
apiVersion: batch/v1
kind: Job
metadata:
  name: simd-bench-$name
  namespace: jobs
spec:
  backoffLimit: 0
  ttlSecondsAfterFinished: 604800
  template:
    spec:
      restartPolicy: Never
      nodeSelector:
        kubernetes.io/hostname: $node
      tolerations:
        - {key: dedicated, operator: Equal, value: pi, effect: NoSchedule}
      containers:
        - name: bench
          image: debian:trixie-slim
          securityContext:
            capabilities:
              add: ["PERFMON"]
          resources:
            requests: {cpu: "1", memory: 512Mi}
            limits: {memory: 1200Mi}
          volumeMounts:
            - {name: patch, mountPath: /patch}
          command: ["/bin/sh", "-ec"]
          args:
            - |
              apt-get update -qq
              apt-get install -y -qq --no-install-recommends gcc clang libc6-dev make git ca-certificates >/dev/null 2>&1
              gcc --version | head -1; clang --version | head -1
              mkdir /base && cd /base && git init -q
              git fetch -q --depth 1 https://github.com/FFmpeg/FFmpeg $commit
              git checkout -q FETCH_HEAD
              cp -r /base /patched && cd /patched && git apply /patch/p.patch
              for cc in gcc clang; do for v in base patched; do
                mkdir -p /b/\$cc-\$v && cd /b/\$cc-\$v
                /\$v/configure --cc=\$cc $flags >/dev/null
                make -j3 checkasm >/dev/null 2>&1; echo built \$cc-\$v \$?
              done; done
              cd /b
              for r in 1 2 3; do for d in gcc-base gcc-patched clang-base clang-patched; do for t in $tests; do
                \$d/tests/checkasm/checkasm --test=\$t --bench 12345 > /tmp/o 2>&1 || echo "FAILED \$d \$t"
                grep -E '_c:' /tmp/o | sed "s/^/RES \$d \$r /"
              done; done; done
      volumes:
        - name: patch
          configMap: {name: simd-bench-$name-patch}
EOF
$k apply -f "$here/simd-bench-$name.yaml"

scp -q "$patch" "$mac":dev/simd-bench/$name.patch
ssh "$mac" 'bash -s' > "$here/m4-$name.log" 2>&1 <<EOF
set -e
cd ~/dev/simd-bench/sweep
rm -rf patched-$name b-base-$name b-patched-$name
cp -r base patched-$name; (cd patched-$name && git apply ../../$name.patch)
for v in base patched; do mkdir -p b-\$v-$name && cd b-\$v-$name
  src=../base; [ \$v = patched ] && src=../patched-$name
  \$src/configure $flags >/dev/null
  make -j8 checkasm >/dev/null 2>&1; echo built \$v \$?; cd ..
done
for r in 1 2 3; do for d in base patched; do for t in $tests; do
  b-\$d-$name/tests/checkasm/checkasm --test=\$t --bench 12345 > o.txt 2>&1 || echo "FAILED \$d \$t"
  grep -E '_c:' o.txt | sed "s/^/RES clang-\$d \$r /"
done; done; done
rm -rf patched-$name b-base-$name b-patched-$name
EOF
python3 "$here/sweep-ratio.py" "$here/m4-$name.log" > "$here/m4-$name.tsv"
echo "M4 done: $(wc -l < "$here/m4-$name.tsv") rows. Pi Job simd-bench-$name is running; fetch with:"
echo "  $k logs job/simd-bench-$name > $here/pi5-$name.log"
