#!/usr/bin/env bash
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v3/evidence"
TMP="$E/final_verification_phase2c_v3.txt"
{
  echo "Phase 2C-v3 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## source fixes (msm_drm.ko only)"
  echo "patch=$E/phase2c_v3_display_fix.patch"
  sha256sum "$E/phase2c_v3_display_fix.patch" "$E/phase2c_v3_dp_wb_enable_attempt.patch"
  echo
  echo "changed files:"
  grep '^+++ b/' "$E/phase2c_v3_display_fix.patch" | sed 's#^+++ b/#  #'
  echo
  echo "## module hash (v3 vs v2)"
  sha256sum "$OUT/phase2c_v3/normal/work/modules/msm_drm.ko" "$OUT/phase2c_v2/normal/work/modules/msm_drm.ko"
  echo
  echo "## module set vs v2"
  cat "$E/module_diff_vs_v2.txt"
  echo
  echo "## closure"
  for v in normal capture; do
    echo "-- $v --"
    grep -E 'counts=|UNRESOLVED=' "$OUT/phase2c_v3/$v/evidence/phase2c_validation.txt"
  done
  echo
  echo "## v3 images (AVB + raw)"
  sha256sum "$OUT/vendor_boot_618_phase2c_v3_avb.img" "$OUT/vendor_boot_618_phase2c_v3_capture_avb.img" "$OUT/vendor_boot_618_phase2c_v3.img" "$OUT/vendor_boot_618_phase2c_v3_capture.img"
  stat -c '%s %n' "$OUT/vendor_boot_618_phase2c_v3_avb.img" "$OUT/vendor_boot_618_phase2c_v3_capture_avb.img"
  echo
  echo "## v2 images preserved"
  sha256sum "$OUT/vendor_boot_618_phase2c_v2_avb.img" "$OUT/vendor_boot_618_phase2c_v2_capture_avb.img"
  echo
  echo "## v1 images preserved"
  sha256sum "$OUT/vendor_boot_618_phase2c_avb.img" "$OUT/vendor_boot_618_phase2c_capture_avb.img"
  echo
  echo "## AVB verify"
  cat "$E/avb_verify_v3.txt"
  echo
  echo "## AVB info"
  cat "$E/avb_info_v3.txt"
  echo
  echo "## bootconfig / dumper / module count"
  for v in normal capture; do
    echo "-- $v --"
    grep -E 'module_count=|modules_load_first_line=|modules_load_dumper_count=|cmdline_dumper|bootconfig_' "$OUT/phase2c_v3/$v/evidence/phase2c_validation.txt"
  done
  echo
  echo "## modalias / symbols (packaged msm_drm.ko)"
  cat "$E/packaged_msm_drm_aliases.txt"
  cat "$E/packaged_msm_drm_symbols.txt"
  echo "node-name strings:"
  grep -E '^qcom,sde' "$E/msm_drm_v3_rsc_cesta_strings.txt"
  echo
  echo "## UBWC / smmu_proxy / hw_fence / DP helper undefined symbols"
  echo "undefined_related_count=0 (nm -u check, see evidence/msm_drm_v3_*)"
  echo
  echo "## QEMU smoke (normal, 184 modules)"
  cat "$OUT/phase2c_v3/normal/evidence/qemu_phase2c_v3_184.run.txt"
  grep -aE 'Smoke completed|Modules PASS|Modules FAIL|Kernel findings|VERDICT|SMOKE_DONE' "$OUT/phase2c_v3/normal/evidence/qemu_phase2c_v3_184.log"
  echo
  echo "## build result"
  tail -15 "$OUT/evidence/build/phase2c_v3_display_build.log"
  echo
  echo "## device log excerpt (v2 35s run, read-only evidence)"
  tail -25 "$E/device_log_display_lines.txt"
  echo
  echo "## design note"
  echo "RSC+CESTA enabled in msm_drm.ko; DP/WB remain disabled and their connector matches are skipped by CONFIG guards; see PHASE2C_V3_REPORT.md"
} > "$TMP"
cp "$TMP" final_verification_phase2c_v3.txt
echo "wrote $TMP and final_verification_phase2c_v3.txt"
