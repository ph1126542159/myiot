#!/usr/bin/env bash
set -euo pipefail

root_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cmake_bin="${root_dir}/.tools/cmake/bin/cmake"

if [[ ! -x "${cmake_bin}" ]]; then
    echo "Missing project CMake. Run ./scripts/bootstrap-cmake.sh first." >&2
    exit 2
fi

"${cmake_bin}" -S "${root_dir}" -B "${root_dir}/build-host" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DMYIOT_ENABLE_OPENTELEMETRY=OFF \
    -DMYIOT_ENABLE_JS_MODULES=OFF \
    -DMYIOT_ENABLE_DATA_MODULES=OFF
"${cmake_bin}" --build "${root_dir}/build-host" --parallel
"${cmake_bin}" --install "${root_dir}/build-host"
