#!/usr/bin/env bash
# Phase 2C-v18 offline KernelSU built-in kernel build (no device access).
# Target: //common:kernel_aarch64_dist with the mandatory low-memory flags.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v18"
EVID="$OUT_DIR/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
BUILD_LOG="$OUT/phase2c_v18_build.log"
RC_FILE="$OUT/phase2c_v18_build.rc"
CMD_FILE="$EVID/build/build_command_v18_kernel.txt"

test "$ROOT" = "/home/kokomi/projects/k90kernel"
mkdir -p "$OUT_DIR" "$EVID" "$EVID/build"
: > "$BUILD_LOG"
rm -f "$RC_FILE"

cmd=(tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //common:kernel_aarch64_dist)

{
  echo 'Phase 2C-v18 KernelSU built-in kernel build record'
  echo
  echo "Started: $(date -Is)"
  echo "Host: $(uname -a)"
  echo "Working directory: $AOSP"
  echo 'Command (exact required low-memory flags):'
  printf '%q ' "${cmd[@]}"; echo
  echo
} > "$CMD_FILE"

cd "$AOSP"
set +e
"${cmd[@]}" 2>&1 | tee -a "$BUILD_LOG"
rc=${PIPESTATUS[0]}
set -e

{
  echo 'Build completed successfully'
} >/dev/null
echo "BUILD_RC=$rc" | tee -a "$BUILD_LOG"
echo "$rc" > "$RC_FILE"
echo "Finished: $(date -Is)" | tee -a "$BUILD_LOG"

if [ "$rc" -eq 0 ]; then
  BIN="$AOSP/bazel-bin"
  CFG="$BIN/common/kernel_aarch64_config/out_dir/.config"
  : > "$EVID/build/build_artifacts_v18.txt"
  {
    echo "build_rc=$rc"
    echo "target=//common:kernel_aarch64_dist"
    echo "config=$CFG"
    echo "config_sha256=$(sha256sum "$CFG" | awk '{print $1}')"
    echo "image_sha256=$(sha256sum "$BIN/common/kernel_aarch64/Image" | awk '{print $1}')"
    echo "image_size=$(stat -c %s "$BIN/common/kernel_aarch64/Image")"
    echo "vmlinux_sha256=$(sha256sum "$BIN/common/kernel_aarch64/vmlinux" | awk '{print $1}')"
    echo "system_map_sha256=$(sha256sum "$BIN/common/kernel_aarch64/System.map" | awk '{print $1}')"
  } > "$EVID/build/build_artifacts_v18.txt"
  cat "$EVID/build/build_artifacts_v18.txt"
else
  echo 'BUILD_FAILED'
fi
exit "$rc"