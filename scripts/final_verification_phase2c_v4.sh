#!/usr/bin/env bash
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v4/evidence"
TMP="$E/final_verification_phase2c_v4.txt"
{
  echo "Phase 2C-v4 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## source fix (msm_drm.ko, sde_cesta.c only)"
  echo "patch=$E/phase2c_v4_sde_cesta_probe_defer.patch"
  sha256sum "$E/phase2c_v4_sde_cesta_probe_defer.patch"
  echo "working source sha256:"
  sha256sum /home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c
  echo
  echo "## module hash (v4 vs v3)"
  sha256sum "$OUT/phase2c_v4/normal/work/modules/msm_drm.ko" "$OUT/phase2c_v3/normal/work/modules/msm_drm.ko"
  echo
  echo "## module set vs v3"
  cat "$E/module_diff_vs_v3.txt"
  echo
  echo "## closure"
  for v in normal capture; do
    echo "-- $v --"
    grep -E 'counts=|UNRESOLVED=' "$OUT/phase2c_v4/$v/evidence/phase2c_validation.txt"
  done
  echo
  echo "## v4 images (AVB + raw)"
  sha256sum "$OUT/vendor_boot_618_phase2c_v4_avb.img" "$OUT/vendor_boot_618_phase2c_v4_capture_avb.img" "$OUT/vendor_boot_618_phase2c_v4.img" "$OUT/vendor_boot_618_phase2c_v4_capture.img"
  stat -c '%s %n' "$OUT/vendor_boot_618_phase2c_v4_avb.img" "$OUT/vendor_boot_618_phase2c_v4_capture_avb.img"
  echo
  echo "## v3 images preserved"
  sha256sum "$OUT/vendor_boot_618_phase2c_v3_avb.img" "$OUT/vendor_boot_618_phase2c_v3_capture_avb.img"
  echo
  echo "## v2 images preserved"
  sha256sum "$OUT/vendor_boot_618_phase2c_v2_avb.img" "$OUT/vendor_boot_618_phase2c_v2_capture_avb.img"
  echo
  echo "## AVB verify"
  cat "$E/avb_verify_v4.txt"
  echo
  echo "## AVB info"
  cat "$E/avb_info_v4.txt"
  echo
  echo "## bootconfig / dumper / module count"
  for v in normal capture; do
    echo "-- $v --"
    grep -E 'module_count=|modules_load_first_line=|modules_load_dumper_count=|cmdline_dumper|bootconfig_' "$OUT/phase2c_v4/$v/evidence/phase2c_validation.txt"
  done
  echo
  echo "## QEMU smoke (normal, 184 modules)"
  cat "$OUT/phase2c_v4/normal/evidence/qemu_phase2c_v4_184.run.txt"
  echo
  echo "## build result"
  tail -15 "$OUT/evidence/build/phase2c_v4_display_build.log"
  echo
  echo "## CESTA probe ret audit"
  cat "$E/cesta_probe_ret_audit.txt"
} > "$TMP"
cp "$TMP" final_verification_phase2c_v4.txt
echo "wrote $TMP and final_verification_phase2c_v4.txt"
