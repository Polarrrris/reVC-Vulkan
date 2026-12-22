#!/usr/bin/env bash
# Builds reVC and ps2import from this checkout. Doesn't touch any game folder.
set -euo pipefail

if (( $# > 2 )) || [[ ${1:-} == -* ]]; then
    echo "Usage: $0 [BUILD_DIRECTORY] [ON|OFF]" >&2
    echo "  ON (default): 30 Hz gameplay with independent rendering, OFF: original timing" >&2
    exit 2
fi
source_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
build=${1:-$source_dir/build}
mode=${2-ON}
jobs=${JOBS:-4}
case "$mode" in ON|OFF) ;; *) echo 'Expected ON or OFF.' >&2; exit 2 ;; esac
if [[ ! $jobs =~ ^[1-9][0-9]*$ ]]; then
    echo 'JOBS must be a positive integer.' >&2
    exit 2
fi
for tool in git cmake ninja; do
    command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 1; }
done

if [[ ! -f $source_dir/vendor/librw/CMakeLists.txt ]]; then
    git -C "$source_dir" submodule update --init --depth=1 -- vendor/librw
fi

cmake -S "$source_dir" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_C_FLAGS='-fno-strict-aliasing -fwrapv' \
    -DCMAKE_CXX_FLAGS='-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks' \
    -DLIBRW_PLATFORM=GL3 -DLIBRW_GL3_GFXLIB=SDL2 -DLIBRW_GL3_VULKAN=ON \
    -DLIBRW_TOOLS=OFF -DLIBRW_INSTALL=OFF -DREVC_INSTALL=OFF \
    -DREVC_FIXED30="$mode"

targets=(reVC ps2import)
if [[ $mode == ON ]]; then targets+=(revc_fixed30_test); fi
cmake --build "$build" --parallel "$jobs" --target "${targets[@]}"
if [[ $mode == ON ]]; then "$build/revc_fixed30_test"; fi
printf 'Built (REVC_FIXED30=%s):\n  %s/src/reVC\n  %s/ps2import\n' "$mode" "$build" "$build"
