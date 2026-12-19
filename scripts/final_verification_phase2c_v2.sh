#!/usr/bin/env bash
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v2/evidence"
TMP="$E/final_verification_phase2c_v2.txt"
{
  echo "Phase 2C-v2 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## source fix"
  echo "patch=$E/phase2c_v2_kgsl_ubwc_err_ptr.patch"
  sha256sum "$E/phase2c_v2_kgsl_ubwc_err_ptr.patch"
  echo
  echo "## module hashes (v2 vs v1)"
  sha256sum "$OUT/phase2c_v2/normal/work/modules/msm_kgsl.ko" "$OUT/phase2c/normal/work/modules/msm_kgsl.ko"
  echo
  echo "## module set vs v1"
  cat "$E/module_diff_vs_v1.txt"
  echo
  echo "## closure"
  for v in normal capture; do
    echo "-- $v --"
    grep -E "counts=|UNRESOLVED=" "$OUT/phase2c_v2/$v/evidence/phase2c_validation.txt"
  done
  echo
  echo "## v2 images (AVB + raw)"
  sha256sum "$OUT/vendor_boot_618_phase2c_v2_avb.img" "$OUT/vendor_boot_618_phase2c_v2_capture_avb.img" "$OUT/vendor_boot_618_phase2c_v2.img" "$OUT/vendor_boot_618_phase2c_v2_capture.img"
  stat -c "%s %n" "$OUT/vendor_boot_618_phase2c_v2_avb.img" "$OUT/vendor_boot_618_phase2c_v2_capture_avb.img"
  echo
  echo "## v1 images preserved"
  sha256sum "$OUT/vendor_boot_618_phase2c_avb.img" "$OUT/vendor_boot_618_phase2c_capture_avb.img"
  echo
  echo "## AVB verify"
  grep -E "Successfully verified" "$OUT/phase2c_v2/normal/evidence/avb.verify.txt" "$OUT/phase2c_v2/capture/evidence/avb.verify.txt"
  echo
  echo "## AVB info"
  for v in normal capture; do
    echo "-- $v --"
    grep -E "Image size:|Algorithm:|Hash Algorithm:|Partition Name:|fingerprint" "$OUT/phase2c_v2/$v/evidence/avb.info.txt"
  done
  echo
  echo "## bootconfig / dumper / module count"
  for v in normal capture; do
    echo "-- $v --"
    grep -E "module_count=|modules_load_first_line=|modules_load_dumper_count=|cmdline_dumper|bootconfig_" "$OUT/phase2c_v2/$v/evidence/phase2c_validation.txt"
  done
  echo
  echo "## QEMU smoke (normal, 184 modules)"
  cat "$OUT/phase2c_v2/normal/evidence/qemu_phase2c_v2_184.run.txt"
  grep -aE "Smoke completed|Modules PASS|Modules FAIL|Kernel findings|VERDICT|SMOKE_DONE" "$OUT/phase2c_v2/normal/evidence/qemu_phase2c_v2_184.log"
  echo
  echo "## build result"
  tail -6 "$OUT/evidence/build/phase2c_v2_kgsl_build.log"
  echo
  echo "## device rawdump evidence excerpt"
  cat "$E/rawdump_phase2c_fix_evidence.txt"
} > "$TMP"
cp "$TMP" final_verification_phase2c_v2.txt
echo "wrote $TMP and final_verification_phase2c_v2.txt"
