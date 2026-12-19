#!/usr/bin/env bash
# Phase 2C-v18 offline QEMU 6.18 module-load smoke (no device access).
# Boots the newly built 6.18 KernelSU Image with the staged v18 module set.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
QDIR="$ROOT/test_env/qemu_618"
QEMU=qemu-system-aarch64
IMAGE=""
RAMDISK=""
LOAD=""
LABEL=""
EXPECTED=""
LOG=""
RUN=""
INITRD=""
TIMEOUT=120

while [ $# -gt 0 ]; do
  case "$1" in
    --image) IMAGE="$2"; shift 2 ;;
    --ramdisk) RAMDISK="$2"; shift 2 ;;
    --load) LOAD="$2"; shift 2 ;;
    --label) LABEL="$2"; shift 2 ;;
    --expected-kos) EXPECTED="$2"; shift 2 ;;
    --log) LOG="$2"; shift 2 ;;
    --run) RUN="$2"; shift 2 ;;
    --initrd) INITRD="$2"; shift 2 ;;
    --timeout) TIMEOUT="$2"; shift 2 ;;
    *) echo "Unknown arg: $1" >&2; exit 2 ;;
  esac
done

test -n "$IMAGE" && test -f "$IMAGE"
test -n "$RAMDISK" && test -d "$RAMDISK/lib/modules"
test -n "$LOAD" && test -f "$LOAD"
test -n "$LABEL" && test -n "$EXPECTED"
test -n "$LOG" && test -n "$RUN" && test -n "$INITRD"
command -v "$QEMU" >/dev/null

mkdir -p "$(dirname "$LOG")" "$(dirname "$RUN")" "$(dirname "$INITRD")"
cp "$LOAD" "$(dirname "$LOG")/qemu_${LABEL}_${EXPECTED}.modules.load"
cp "$LOAD" "$(dirname "$LOG")/qemu_${LABEL}_${EXPECTED}.load"

{
  echo "[v18] label=$LABEL expected_kos=$EXPECTED"
  echo "[v18] image=$IMAGE"
  echo "[v18] image_sha256=$(sha256sum "$IMAGE" | awk '{print $1}')"
  echo "[v18] ramdisk=$RAMDISK"
  echo "[v18] load=$LOAD"
  "$QDIR/build_initramfs.sh" "$RAMDISK/lib/modules" "$LOAD" "$INITRD"
  echo "[v18] initrd=$INITRD initrd_sha256=$(sha256sum "$INITRD" | awk '{print $1}')"
  echo "[v18] Launching QEMU, timeout=${TIMEOUT}s"
} > "$RUN" 2>&1

set +e
timeout "$TIMEOUT" "$QEMU" -machine virt -cpu cortex-a76 -smp 2 -m 512 \
  -nographic -no-reboot -kernel "$IMAGE" -initrd "$INITRD" \
  -append "console=ttyAMA0 earlycon=pl011,0x09000000 panic=-1 loglevel=7 rdinit=/init" \
  > "$LOG" 2>&1
QEMU_RC=$?
set -e
echo "[v18] qemu_rc=$QEMU_RC" >> "$RUN"

set +e
python3 "$QDIR/parse_boot_log.py" "$LOG" > "$RUN.parser" 2>&1
PARSE_RC=$?
set -e
cat "$RUN.parser" >> "$RUN"
cat "$RUN.parser"
rm -f "$RUN.parser"

grep -Fq 'Smoke completed : True' "$RUN"
grep -Eq "^Modules PASS[[:space:]]*: $EXPECTED$" "$RUN"
grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$RUN"
grep -Eq '^Kernel findings[[:space:]]*: 0$' "$RUN"
grep -Fq 'VERDICT: PASS' "$RUN"
grep -Fq '[SMOKE_DONE] pass='"$EXPECTED"' fail=0' "$LOG"
test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$LOG" || true)" -eq 0
test "$(grep -c -F '[SMOKE_MOD] PASS ' "$LOG" || true)" -eq "$EXPECTED"
grep -Fq 'KernelSU: welcome to KernelSU version 32680' "$LOG"

{
  echo "label=$LABEL"
  echo "expected_kos=$EXPECTED"
  echo "qemu_rc=$QEMU_RC"
  echo "parse_rc=$PARSE_RC"
  echo "image_sha256=$(sha256sum "$IMAGE" | awk '{print $1}')"
  echo "initrd_sha256=$(sha256sum "$INITRD" | awk '{print $1}')"
  echo "log_sha256=$(sha256sum "$LOG" | awk '{print $1}')"
  echo 'ksu_builtin_boot_log=PASS'
  if grep -q '^qcom_pon ' "$LOG"; then echo 'proc_modules_qcom_pon=present'; else echo 'proc_modules_qcom_pon=MISSING'; exit 1; fi
  if grep -q '^reboot_mode ' "$LOG"; then echo 'proc_modules_reboot_mode=present'; else echo 'proc_modules_reboot_mode=MISSING'; exit 1; fi
  if [ "$LABEL" = "battery_candidate" ]; then
    if grep -q '^qti_battery_charger ' "$LOG"; then echo 'proc_modules_qti_battery_charger=present'; else echo 'proc_modules_qti_battery_charger=MISSING'; exit 1; fi
  fi
  echo 'QEMU_V18_SMOKE=PASS'
} > "$LOG.validation.txt"

cat "$RUN"
cat "$LOG.validation.txt"
echo "QEMU_PHASE2C_V18_${LABEL}_${EXPECTED}=PASS"
