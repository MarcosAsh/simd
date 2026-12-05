#!/bin/sh
set -eu
b=$(cd "${1:?usage: build.sh FFMPEG_AARCH64_BUILD_DIR}" && pwd)
cd "$(dirname "$0")/.."
exec make cases FFMPEG_BUILD="$b"
