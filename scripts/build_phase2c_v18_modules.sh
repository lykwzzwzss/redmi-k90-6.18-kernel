#!/usr/bin/env bash
# Phase 2C-v18 offline module builds: power key + battery candidate.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v18"
EVID="$OUT_DIR/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
LOG="$OUT/phase2c_v18_module_build.log"
RC_FILE="$OUT/phase2c_v18_module_build.rc"
CMD_FILE="$EVID/build/build_command_v18_modules.txt"

cmd=(tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //soc-repo:sun_perf/drivers/power/reset/qcom-pon \
  //soc-repo:sun_perf/drivers/power/reset/reboot-mode \
  //soc-repo:sun_perf/drivers/power/supply/qti_battery_charger)

{
  echo 'Phase 2C-v18 qcom-pon/reboot-mode/qti_battery_charger module build record'
  echo
  echo "Started: $(date -Is)"
  echo "Working directory: $AOSP"
  echo 'Command (exact required low-memory flags):'
  printf '%q ' "${cmd[@]}"; echo
  echo
} > "$CMD_FILE"

cd "$AOSP"
: > "$LOG"
set +e
"${cmd[@]}" 2>&1 | tee -a "$LOG"
rc=${PIPESTATUS[0]}
set -e
echo "BUILD_RC=$rc" | tee -a "$LOG"
echo "$rc" > "$RC_FILE"
echo "Finished: $(date -Is)" | tee -a "$LOG"
exit "$rc"
