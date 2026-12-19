#!/usr/bin/env bash
# 打包 K90-Opt KernelSU 模块，并校验包内权限、清单与 SHA256。
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
MOD_DIR="${ROOT_DIR}/ksu_module"
DIST_DIR="${ROOT_DIR}/dist"
BIN_SRC="${ROOT_DIR}/target/aarch64-unknown-linux-musl/release/k90-optd"
VERSION="$(grep -E '^version=' "${MOD_DIR}/module.prop" | head -1 | cut -d= -f2)"
OUT_ZIP="${DIST_DIR}/k90-opt-ksu-${VERSION}.zip"

if [ ! -f "${BIN_SRC}" ]; then
    echo "ERROR: aarch64 binary not found: ${BIN_SRC}" >&2
    echo "Build it first: CARGO_BUILD_JOBS=2 cargo build --release --target aarch64-unknown-linux-musl" >&2
    exit 1
fi
for obj in scx_sm8750.bpf.o binder_monitor.bpf.o; do
    if [ ! -f "${ROOT_DIR}/ebpf/${obj}" ]; then
        echo "ERROR: missing eBPF object: ebpf/${obj} (run make -C ebpf)" >&2
        exit 1
    fi
done

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/k90-ksu.XXXXXX")"
trap 'rm -rf "${STAGE}"' EXIT

mkdir -p "${STAGE}/bin" "${STAGE}/config" "${STAGE}/webroot" "${STAGE}/ebpf" "${STAGE}/scripts/calibration"
cp "${MOD_DIR}/module.prop" "${STAGE}/module.prop"
cp "${MOD_DIR}/service.sh" "${STAGE}/service.sh"
cp "${MOD_DIR}/webroot/index.html" "${STAGE}/webroot/index.html"
cp "${MOD_DIR}/config/daemon.conf" "${STAGE}/config/daemon.conf"
cp "${ROOT_DIR}/config/sm8750_k90.toml" "${STAGE}/config/sm8750_k90.toml"
cp "${ROOT_DIR}/config/games.list" "${STAGE}/config/games.list"
cp "${BIN_SRC}" "${STAGE}/bin/k90-optd"
cp "${ROOT_DIR}/ebpf/scx_sm8750.bpf.o" "${STAGE}/ebpf/scx_sm8750.bpf.o"
cp "${ROOT_DIR}/ebpf/binder_monitor.bpf.o" "${STAGE}/ebpf/binder_monitor.bpf.o"
cp "${ROOT_DIR}/scripts/calibration/"*.sh "${STAGE}/scripts/calibration/"

# 归一化权限
find "${STAGE}" -type d -exec chmod 0755 {} +
find "${STAGE}" -type f -exec chmod 0644 {} +
chmod 0755 "${STAGE}/bin/k90-optd" "${STAGE}/service.sh"
chmod 0755 "${STAGE}/scripts/calibration/"*.sh

# 包内清单（路径 权限 大小 SHA256）
(
    cd "${STAGE}"
    find . -type f ! -name manifest.txt -printf '%P\n' | sort | while IFS= read -r rel; do
        mode="$(stat -c '%a' "${rel}")"
        size="$(stat -c '%s' "${rel}")"
        sum="$(sha256sum "${rel}" | cut -d' ' -f1)"
        printf '%s %s %s %s\n' "${rel}" "${mode}" "${size}" "${sum}"
    done > manifest.txt
    chmod 0644 manifest.txt
    find . -type f ! -name manifest.txt ! -name manifest.sha256 -printf '%P\n' | sort | while IFS= read -r rel; do
        sha256sum "${rel}"
    done > manifest.sha256
    chmod 0644 manifest.sha256
)

mkdir -p "${DIST_DIR}"
rm -f "${OUT_ZIP}"
(cd "${STAGE}" && zip -9 -r -X -q "${OUT_ZIP}" .)

# 校验：条目与权限
LIST="$(mktemp)"
unzip -Z -l "${OUT_ZIP}" > "${LIST}"
REQUIRED="module.prop service.sh config/daemon.conf config/sm8750_k90.toml config/games.list bin/k90-optd webroot/index.html ebpf/scx_sm8750.bpf.o ebpf/binder_monitor.bpf.o scripts/calibration/01_cpu_freq_sweep.sh scripts/calibration/02_thermal_step_pid.sh scripts/calibration/03_fps_power_ab.sh scripts/calibration/04_cgroup_freezer_mglru.sh scripts/calibration/05_gpu_energy_curve.sh scripts/calibration/run_all_calib.sh manifest.txt manifest.sha256"
for rel in ${REQUIRED}; do
    if ! grep -qE "[[:space:]]${rel}$" "${LIST}"; then
        echo "ERROR: missing in zip: ${rel}" >&2
        cat "${LIST}" >&2
        rm -f "${LIST}"
        exit 1
    fi
done
if ! grep -qE '^-rwxr-xr-x .*[[:space:]]bin/k90-optd$' "${LIST}"; then
    echo "ERROR: bin/k90-optd is not 0755 inside zip" >&2
    cat "${LIST}" >&2
    rm -f "${LIST}"
    exit 1
fi
if ! grep -qE '^-rwxr-xr-x .*[[:space:]]service.sh$' "${LIST}"; then
    echo "ERROR: service.sh is not 0755 inside zip" >&2
    cat "${LIST}" >&2
    rm -f "${LIST}"
    exit 1
fi
for cal in 01_cpu_freq_sweep.sh 02_thermal_step_pid.sh 03_fps_power_ab.sh 04_cgroup_freezer_mglru.sh 05_gpu_energy_curve.sh run_all_calib.sh; do
    if ! grep -qE "^-rwxr-xr-x .*[[:space:]]scripts/calibration/${cal}$" "${LIST}"; then
        echo "ERROR: scripts/calibration/${cal} is not 0755 inside zip" >&2
        cat "${LIST}" >&2
        rm -f "${LIST}"
        exit 1
    fi
done

# 校验：解包后与 manifest.sha256 中 SHA256 一致
VERIFY_DIR="$(mktemp -d)"
unzip -q "${OUT_ZIP}" -d "${VERIFY_DIR}"
if ! (cd "${VERIFY_DIR}" && sha256sum -c --quiet manifest.sha256); then
    echo "ERROR: manifest checksum verification failed" >&2
    rm -rf "${VERIFY_DIR}" "${LIST}"
    exit 1
fi
rm -rf "${VERIFY_DIR}"

echo "Packaged: ${OUT_ZIP}"
echo "Size: $(stat -c '%s' "${OUT_ZIP}") bytes"
echo "SHA256: $(sha256sum "${OUT_ZIP}" | cut -d' ' -f1)"
echo "--- zip contents ---"
cat "${LIST}"
rm -f "${LIST}"
