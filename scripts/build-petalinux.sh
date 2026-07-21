#!/usr/bin/env bash
set -eo pipefail

root_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cmake_bin="${root_dir}/.tools/cmake/bin/cmake"
shared_sdk_env=/data/petalinux/bin/petalinux-sdk-env.sh

if [[ -z "${CC:-}" || -z "${CXX:-}" || -z "${SDKTARGETSYSROOT:-}" ]]; then
    if [[ ! -r "${shared_sdk_env}" ]]; then
        echo "Missing shared PetaLinux SDK environment: ${shared_sdk_env}" >&2
        exit 4
    fi
    source "${shared_sdk_env}"
fi

set -u

: "${CC:?Shared PetaLinux SDK did not define CC}"
: "${CXX:?Shared PetaLinux SDK did not define CXX}"
: "${SDKTARGETSYSROOT:?Shared PetaLinux SDK did not define SDKTARGETSYSROOT}"

if [[ ! -d "${SDKTARGETSYSROOT}" ]]; then
    echo "Invalid SDK sysroot: ${SDKTARGETSYSROOT}" >&2
    exit 3
fi
if [[ ! -x "${cmake_bin}" ]]; then
    echo "Missing project CMake. Run ./scripts/bootstrap-cmake.sh first." >&2
    exit 2
fi

"${cmake_bin}" -S "${root_dir}" -B "${root_dir}/build-petalinux" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_SYSTEM_NAME=Linux \
    -DCMAKE_C_COMPILER="${CC%% *}" \
    -DCMAKE_CXX_COMPILER="${CXX%% *}" \
    -DCMAKE_SYSROOT="${SDKTARGETSYSROOT}" \
    -DMYIOT_QEMU_ARM=/home/arthur/Tools/petalinux_2022_1/components/yocto/buildtools/sysroots/x86_64-petalinux-linux/usr/bin/qemu-aarch64 \
    -DMYIOT_POCO_SOURCE_DIR="${root_dir}/build-host/deps/Poco" \
    -DMYIOT_ENABLE_OPENTELEMETRY=OFF \
    -DMYIOT_ENABLE_JS_MODULES=OFF \
    -DMYIOT_ENABLE_DATA_MODULES=OFF
"${cmake_bin}" --build "${root_dir}/build-petalinux" --parallel
"${cmake_bin}" --install "${root_dir}/build-petalinux"
