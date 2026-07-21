#!/usr/bin/env bash
set -euo pipefail

root_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
install_dir="${root_dir}/build-petalinux/install"
qemu=/home/arthur/Tools/petalinux_2022_1/components/yocto/buildtools/sysroots/x86_64-petalinux-linux/usr/bin/qemu-aarch64
sysroot=/data/petalinux/sdk/2022.1-zynqmp/sysroots/cortexa72-cortexa53-xilinx-linux
runtime_log=/tmp/jnvdes100a-vdes-runtime.log

cd "${install_dir}/bin"
rm -f "${runtime_log}"
env LD_LIBRARY_PATH=../lib "${qemu}" -L "${sysroot}" ./macchina >"${runtime_log}" 2>&1 &
server_pid=$!
cleanup()
{
    kill -TERM "${server_pid}" 2>/dev/null || true
    wait "${server_pid}" 2>/dev/null || true
}
trap cleanup EXIT

for _ in $(seq 1 100); do
    if grep -q 'VDES layer bundle started: gateway' "${runtime_log}" 2>/dev/null; then
        break
    fi
    if ! kill -0 "${server_pid}" 2>/dev/null; then
        cat "${runtime_log}"
        echo "macchina exited before VDES bundles became ready" >&2
        exit 1
    fi
    sleep 0.1
done
grep -q 'VDES layer bundle started: gateway' "${runtime_log}"
grep -q 'OSP runtime contains 9 loaded bundle(s)' "${runtime_log}"
test "$(grep -c 'VDES layer bundle started:' "${runtime_log}")" -eq 7
cleanup
trap - EXIT

env LD_LIBRARY_PATH=../lib "${qemu}" -L "${sysroot}" ./JNVDES100A_VDES_PROTOCOL_TESTS
env LD_LIBRARY_PATH=../lib "${qemu}" -L "${sysroot}" ./JNVDES100A_VDES_PIPELINE_TESTS
env LD_LIBRARY_PATH=../lib "${qemu}" -L "${sysroot}" ./JNVDES100A_VDES_DDS_SMOKE
echo "VDES_BUNDLE_RUNTIME_PASS active_bundles=7"
