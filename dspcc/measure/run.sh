#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mkdir -p raw/tmp
export LC_ALL=C TMPDIR="$PWD/raw/tmp"
commit=6efe500d2e9e24a81bffda8825511f6bc9760cb1
cpu=6
seed=12345

build() (
    name=$1
    mkdir -p "build-$name"
    cd "build-$name"
    flags=()
    if [[ $name == B ]]; then flags+=(--extra-cflags=-march=native); fi
    ../ffmpeg/configure --cc=clang --disable-doc --disable-programs "${flags[@]}" >"../raw/configure-$name.log" 2>&1
    make checkasm -j20 >"../raw/make-$name.log" 2>&1
)

prepare() {
    date -u +%s >raw/start.epoch
    lscpu --extended >raw/topology.txt
    if [[ ! -d ffmpeg ]]; then
        git clone --shared --no-checkout ~/dev/ffmpeg ffmpeg
        git -C ffmpeg checkout --detach "$commit"
    fi
    [[ $(git -C ffmpeg rev-parse HEAD) == "$commit" ]]
    git -C ffmpeg diff --quiet "$commit" --
    build A & pid_a=$!
    build B & pid_b=$!
    rc=0
    for name in A B; do
        if [[ $name == A ]]; then pid=$pid_a; else pid=$pid_b; fi
        status=0
        wait "$pid" || status=$?
        echo "$status" >"raw/build-$name.status"
        if ((status)); then rc=$status; fi
    done
    return "$rc"
}

metadata() {
    {
        git -C ffmpeg rev-parse HEAD
        clang --version
        nasm -v
        uname -sr
        printf 'P-core logical CPUs: '; cat /sys/devices/cpu_core/cpus
        printf 'CPU %s siblings: ' "$cpu"; cat "/sys/devices/system/cpu/cpu$cpu/topology/thread_siblings_list"
        for name in A B; do
            printf '\nBuild %s\n' "$name"
            rg '^(FFMPEG_CONFIGURATION|CC|CFLAGS)=' "build-$name/ffbuild/config.mak"
            rg '^%define HAVE_X86_SSE2AVX ' "build-$name/config.asm"
            sha256sum "build-$name/tests/checkasm/checkasm"
        done
    } >raw/environment.txt
}

inventory() {
    for name in A B; do
        exe="build-$name/tests/checkasm/checkasm"
        taskset -c "$cpu" "$exe" --help >"raw/$name.help" 2>&1
        taskset -c "$cpu" "$exe" --list-tests >"raw/$name.tests"
        taskset -c "$cpu" "$exe" "$seed" --list-functions >"raw/$name.functions" 2>"raw/$name.inventory.log"
    done
}

benchmark() {
    rm -f raw/bench-end.epoch
    : >raw/timing.log
    date -u +%s >raw/bench-start.epoch
    metadata
    inventory
    for id in B1 A1 A2 B2 B3 A3; do
        name=${id:0:1}
        exe="build-$name/tests/checkasm/checkasm"
        date -u "+%FT%TZ start $id" >>raw/timing.log
        awk '$1 == "cpu6" || $1 == "cpu7"' /proc/stat >"raw/$id.cpu-start"
        if taskset -c "$cpu" "$exe" --bench --json "$seed" >"raw/$id.partial" 2>"raw/$id.log"; then
            mv -- "raw/$id.partial" "raw/$id.json"
        else
            echo "checkasm failed in $id, see raw/$id.log" >&2
            return 1
        fi
        date -u "+%FT%TZ finish $id" >>raw/timing.log
        awk '$1 == "cpu6" || $1 == "cpu7"' /proc/stat >"raw/$id.cpu-end"
    done
    date -u +%s >raw/bench-end.epoch
}

aggregate() {
    if [[ -f raw/bench-start.epoch && ! -f raw/bench-end.epoch ]]; then
        echo "Benchmark series incomplete; see raw/timing.log" >&2
        return 1
    fi
    taskset -c "$cpu" python3 provenance.py
    python3 aggregate.py | tee raw/summary.txt
}

diagnostics() {
    taskset -c 12 python3 diagnostics/alias.py
    taskset -c 12 python3 diagnostics/sao.py
}

case "${1:-all}" in
    build) prepare ;;
    bench) benchmark ;;
    metadata) metadata ;;
    aggregate) aggregate ;;
    diagnostics) diagnostics ;;
    all)
        prepare
        benchmark
        aggregate
        diagnostics
        ;;
    *) echo "usage: $0 [all|build|bench|metadata|aggregate|diagnostics]" >&2; exit 2 ;;
esac
