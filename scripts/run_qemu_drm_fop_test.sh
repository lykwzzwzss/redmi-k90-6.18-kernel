#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# QEMU-only regression for the 6.18 DRM file_operations FOP_UNSIGNED_OFFSET
# check.  Loads the normal vendor module set, then a synthetic DRM test
# module (one good fops / one bad fops device).  Never touches a real device.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
KERNEL_IMAGE=/home/kokomi/kernel_work/dist_android17_618/Image
INIT_SRC="$ROOT/test_env/qemu_618/init_drm_fop_test.c"
PARSE_SCRIPT="$ROOT/test_env/qemu_618/parse_boot_log.py"
TEST_KO="$ROOT/out_phase2_boot/phase2c_v13/evidence/qemu_drm_fop/drm_fop_test.ko"
KO_DIR=""
LOAD_ORDER=""
OUT_DIR=""
EXPECTED=187
TIMEOUT_SEC=180

while [ $# -gt 0 ]; do
    case "$1" in
        --ko-dir) KO_DIR="$2"; shift 2 ;;
        --load-order) LOAD_ORDER="$2"; shift 2 ;;
        --out-dir) OUT_DIR="$2"; shift 2 ;;
        --test-ko) TEST_KO="$2"; shift 2 ;;
        --expected-modules) EXPECTED="$2"; shift 2 ;;
        --timeout) TIMEOUT_SEC="$2"; shift 2 ;;
        -h|--help) echo "Usage: $0 --ko-dir <dir> --load-order <file> --out-dir <dir> [--expected-modules 187]"; exit 0 ;;
        *) echo "Unknown arg: $1" >&2; exit 2 ;;
    esac
done

test -n "$KO_DIR" && test -n "$LOAD_ORDER" && test -n "$OUT_DIR"
for f in "$INIT_SRC" "$PARSE_SCRIPT" "$TEST_KO" "$KERNEL_IMAGE"; do
    test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done
test "$(find "$KO_DIR" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq "$EXPECTED"
test "$(grep -cvE '^[[:space:]]*(#|$)' "$LOAD_ORDER")" -eq "$EXPECTED"
case "$OUT_DIR" in
    "$ROOT"/out_phase2_boot/phase2c_v13/evidence/qemu_drm_fop*) ;;
    *) echo "refusing OUT_DIR outside out_phase2_boot/phase2c_v13/evidence/qemu_drm_fop*: $OUT_DIR" >&2; exit 2 ;;
esac

mkdir -p "$OUT_DIR"
ROOTFS="$OUT_DIR/initramfs_root"
case "$ROOTFS" in
    "$ROOT"/out_phase2_boot/phase2c_v13/evidence/qemu_drm_fop*/initramfs_root) ;;
    *) echo "refusing ROOTFS path: $ROOTFS" >&2; exit 2 ;;
esac
rm -rf "$ROOTFS"
mkdir -p "$ROOTFS"/{proc,sys,dev,modules}
echo '[qemu-drm] compiling static DRM test init'
aarch64-linux-gnu-gcc -static -O2 -Wall -Werror "$INIT_SRC" -o "$OUT_DIR/init_drm_fop_test_aarch64"
cp "$OUT_DIR/init_drm_fop_test_aarch64" "$ROOTFS/init"
chmod 755 "$ROOTFS/init"
find "$KO_DIR" -maxdepth 1 -type f -name '*.ko' -exec cp {} "$ROOTFS/modules/" \;
cp "$LOAD_ORDER" "$ROOTFS/modules/load.order"
cp "$TEST_KO" "$ROOTFS/modules/drm_fop_test.ko"
chmod 644 "$ROOTFS/modules/"*.ko "$ROOTFS/modules/load.order"
echo '[qemu-drm] packing initramfs'
( cd "$ROOTFS" && find . -print0 | cpio --null -o -H newc --owner 0:0 --quiet | gzip -9 > "$OUT_DIR/initramfs_drm_fop.cpio.gz" )

LOG="$OUT_DIR/qemu_drm_fop_test.log"
echo "[qemu-drm] launching 6.18 Image, $EXPECTED normal modules + drm_fop_test.ko, timeout=${TIMEOUT_SEC}s"
set +e
timeout "$TIMEOUT_SEC" qemu-system-aarch64 \
    -machine virt -cpu cortex-a76 -smp 2 -m 512 -nographic -no-reboot \
    -kernel "$KERNEL_IMAGE" -initrd "$OUT_DIR/initramfs_drm_fop.cpio.gz" \
    -append 'console=ttyAMA0 earlycon=pl011,0x09000000 panic=-1 loglevel=7 rdinit=/init' \
    > "$LOG" 2>&1
QEMU_RC=$?
set -e
echo "[qemu-drm] qemu rc=$QEMU_RC log=$LOG"

SUMMARY="$OUT_DIR/qemu_drm_fop_summary.txt"
{
    echo "QEMU_DRM_FOP_TEST qemu_rc=$QEMU_RC expected_normal_modules=$EXPECTED"
    python3 "$PARSE_SCRIPT" "$LOG" || true
    echo "[checks]"
    printf 'normal_module_pass=%s normal_module_fail=%s\n' \
        "$(grep -c '^\[SMOKE_MOD\] PASS ' "$LOG" || true)" \
        "$(grep -c '^\[SMOKE_MOD\] FAIL ' "$LOG" || true)"
    grep -F '[DRM_FOP_TEST_MOD] PASS' "$LOG" || true
    grep -F '[DRM_FOP_TEST] scan_by_name' "$LOG" || true
    grep -F '[DRM_FOP_TEST] card' "$LOG" || true
    grep -F '[DRM_FOP_TEST] summary' "$LOG" || true
    grep -F '[DRM_FOP_TEST] PASS' "$LOG" || true
    grep -F '[DRM_FOP_TEST] FAIL' "$LOG" || true
    echo "expected_warn_count=$(grep -c 'drivers/gpu/drm/drm_file.c:329' "$LOG" || true)"
    grep -F 'drm_open_helper' "$LOG" | tail -2 || true
} > "$SUMMARY"
cat "$SUMMARY"

grep -F '[DRM_FOP_TEST] PASS' "$LOG" > /dev/null
grep -F 'expected_warn_count=' "$SUMMARY" | grep -Ev 'expected_warn_count=0$' > /dev/null
grep -E "^Modules PASS[[:space:]]*: $EXPECTED$" <(python3 "$PARSE_SCRIPT" "$LOG") > /dev/null
grep -E '^Modules FAIL[[:space:]]*: 0$' <(python3 "$PARSE_SCRIPT" "$LOG") > /dev/null
grep -E '^Kernel findings[[:space:]]*: 0$' <(python3 "$PARSE_SCRIPT" "$LOG") > /dev/null
echo 'QEMU_DRM_FOP_TEST=PASS'
