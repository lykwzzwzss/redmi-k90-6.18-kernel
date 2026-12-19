#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v5 offline verification. Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v5/evidence"
DLKM="$OUT/phase2c_v5/vendor_dlkm"
AOSP=/home/kokomi/kernel_work/android17-6.18
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
EROF="$ROOT/rom/tools/erofs-tools-bin"
TMP="$E/final_verification_phase2c_v5.txt"
mkdir -p "$E"

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2
    exit 1
  fi
}

{
  echo "Phase 2C-v5 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## 1. deliverable images"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v5_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" \
    "$OUT/vendor_dlkm_618_min.img"
  stat -c '%s %n' \
    "$OUT/vendor_boot_618_phase2c_v5_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" \
    "$OUT/vendor_dlkm_618_min.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_avb.img" 056045e94465ea129f7558384b86b58ad397f618c0c29d04b84a0d099653cc0f
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" 49483f98201e1e12e95da47e520fd546cb0f56e8ea03c07c0d1062d11868ae04
  sha_expect "$OUT/vendor_dlkm_618_min.img" 36cdfe2b56f92eb352cb9e456857776f9b700eb213b2704f655e094d4a457529
  echo "SHA256_ASSERTIONS=PASS"
  echo
  echo "## 2. v4 images preserved (must match v4 report)"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v4_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v4_capture_avb.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v4_avb.img" 40537acaae667ceefcac4a4f34cdeb062e5a631edc2a3efd4802644b0348ac65
  sha_expect "$OUT/vendor_boot_618_phase2c_v4_capture_avb.img" 1af1802fa0b7ac174b09d2818490a0b22354c6c4a5659c1bbe9df5711476ac77
  echo "V4_PRESERVED=PASS"
  echo
  echo "## 3. AVB verify_image (v5 vendor_boot)"
  # avbtool expects the sibling file named vendor_boot.img when verifying the
  # embedded vendor_boot footer, so verify an identical copy under that name.
  rm -rf /tmp/phase2c_v5_avb_verify
  for pair in \
    "normal:$OUT/vendor_boot_618_phase2c_v5_avb.img" \
    "capture:$OUT/vendor_boot_618_phase2c_v5_capture_avb.img"; do
    name=${pair%%:*}
    image=${pair#*:}
    mkdir -p "/tmp/phase2c_v5_avb_verify/$name"
    cp "$image" "/tmp/phase2c_v5_avb_verify/$name/vendor_boot.img"
    cmp "$image" "/tmp/phase2c_v5_avb_verify/$name/vendor_boot.img"
    echo "-- $name --"
    "$AVBTOOL" verify_image --image "/tmp/phase2c_v5_avb_verify/$name/vendor_boot.img"
  done
  echo
  echo "## 4. minimal 6.18 vendor_dlkm (pure EROFS, 2 blocks)"
  echo "-- fsck.erofs --"
  "$EROF/fsck.erofs" "$OUT/vendor_dlkm_618_min.img"
  echo "-- file --"
  file "$OUT/vendor_dlkm_618_min.img"
  echo "-- superblock --"
  cat "$DLKM/evidence/superblock.txt"
  echo "-- independent extract and compare --"
  rm -rf /tmp/phase2c_v5_dlkm_verify
  mkdir -p /tmp/phase2c_v5_dlkm_verify
  "$EROF/fsck.erofs" --extract=/tmp/phase2c_v5_dlkm_verify --overwrite "$OUT/vendor_dlkm_618_min.img"
  test "$(find /tmp/phase2c_v5_dlkm_verify -type f | wc -l)" -eq 5
  test "$(find /tmp/phase2c_v5_dlkm_verify -name '*.ko' | wc -l)" -eq 1
  diff -r "$DLKM/work/root" /tmp/phase2c_v5_dlkm_verify
  echo "EXTRACT_ONLY_ONE_KO_AND_HASH_IDENTICAL=PASS"
  echo "-- metadata --"
  test "$(wc -l < /tmp/phase2c_v5_dlkm_verify/lib/modules/modules.load)" -eq 1
  test "$(cat /tmp/phase2c_v5_dlkm_verify/lib/modules/modules.load)" = "k90_dlkm_ready.ko"
  echo "modules.load: $(cat /tmp/phase2c_v5_dlkm_verify/lib/modules/modules.load)"
  test "$(wc -l < /tmp/phase2c_v5_dlkm_verify/lib/modules/modules.dep)" -eq 1
  grep -F 'k90_dlkm_ready.ko:' /tmp/phase2c_v5_dlkm_verify/lib/modules/modules.dep > /dev/null
  test ! -s /tmp/phase2c_v5_dlkm_verify/lib/modules/modules.alias
  test ! -s /tmp/phase2c_v5_dlkm_verify/lib/modules/modules.softdep
  echo "MODULE_METADATA_K90_ONLY=PASS"
  cat "$DLKM/evidence/xattr_perms_check.txt"
  echo "-- file_contexts labels --"
  grep -E '^/lib/modules/(k90_dlkm_ready\.ko|modules\.(load|dep|alias|softdep)) u:object_r:vendor_file:s0$' "$DLKM/evidence/vendor_dlkm_file_contexts"
  echo "-- vermagic --"
  readelf -p .modinfo /tmp/phase2c_v5_dlkm_verify/lib/modules/k90_dlkm_ready.ko > "$DLKM/evidence/v5_vermagic.txt"
  grep -E 'name=|depends=|vermagic=' "$DLKM/evidence/v5_vermagic.txt"
  grep -F 'vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64' "$DLKM/evidence/v5_vermagic.txt" > /dev/null
  echo "-- SELinux xattr name probe --"
  echo "The host tmpfs cannot store security.* xattrs; fsck.erofs --xattrs therefore"
  echo "reports a setxattr error, but the error itself names security.selinux and the"
  echo "module NID, proving the label is present in the image."
  MOD_NID=$("$EROF/dump.erofs" --path=/lib/modules/k90_dlkm_ready.ko "$OUT/vendor_dlkm_618_min.img" | awk '/^NID:/{print $2; exit}')
  test -n "$MOD_NID"
  rm -rf /tmp/phase2c_v5_dlkm_xattr_probe
  mkdir -p /tmp/phase2c_v5_dlkm_xattr_probe
  set +e
  "$EROF/fsck.erofs" --xattrs --path=/lib/modules/k90_dlkm_ready.ko --extract=/tmp/phase2c_v5_dlkm_xattr_probe --overwrite "$OUT/vendor_dlkm_618_min.img" > "$DLKM/evidence/selinux_xattr_probe.txt" 2>&1
  XATTR_RC=$?
  set -e
  cat "$DLKM/evidence/selinux_xattr_probe.txt"
  grep -F "failed to set xattr \`security.selinux\` @ nid $MOD_NID" "$DLKM/evidence/selinux_xattr_probe.txt" > /dev/null
  echo "SELINUX_XATTR_NAME_PRESENT=PASS (expected host setxattr rc=$XATTR_RC; module nid=$MOD_NID)"
  echo
  echo "## 5. vendor_boot closure, module counts, capture dumper"
  python3 - <<'PY'
import json
for v,total in [('normal',184),('capture',185)]:
    j=json.load(open(f'out_phase2_boot/phase2c_v5/{v}/evidence/summary.json'))
    assert j['module_counts']['total']==total, (v,j['module_counts'])
    assert len(j['load_order'])==total, (v,len(j['load_order']))
    assert j['unresolved_count']==0 and not j['unresolved']
    assert j['crc_mismatch_count']==0 and not j['crc_mismatches']
    assert not j['bad_vermagic']
    assert j['undef_without_version_count']==0
    assert j['duplicate_exports_count']==0
    print(v, 'total', total, 'load_order', len(j['load_order']),
          'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0')
PY
  for v in normal capture; do
    echo "-- $v validation --"
    grep -E '^(module_count|expected_module_count|modules_load_lines|modules_load_first_line|modules_load_dumper_count|dumper_present|modules_load_recovery_cmp|fstab_vendor_dlkm_avb_count|msm_drm_crm_get_device_undef|msm_drm_modinfo_depends|crm_v2_probe_log_strings|cmdline_dumper|bootconfig_lines|bootconfig_last_line|PHASE2C_PACKAGE)' \
      "$OUT/phase2c_v5/$v/evidence/phase2c_validation.txt"
  done
  test "$(wc -l < "$OUT/phase2c_v5/normal/work/modules/modules.load")" -eq 184
  test "$(wc -l < "$OUT/phase2c_v5/capture/work/modules/modules.load")" -eq 185
  grep -F 'modules_load_first_line=k90_boot_dumper.ko' "$OUT/phase2c_v5/capture/evidence/phase2c_validation.txt" > /dev/null
  grep -F 'dumper_present=yes' "$OUT/phase2c_v5/capture/evidence/phase2c_validation.txt" > /dev/null
  grep -F 'cmdline_dumper_delay=k90_boot_dumper.delay_sec=95' "$OUT/phase2c_v5/capture/evidence/phase2c_validation.txt" > /dev/null
  echo
  echo "## 6. fstab vendor_dlkm-only patch"
  for v in normal capture; do
    echo "-- $v diff --"
    diff -u "$OUT/phase2c_v5/$v/work/stock_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" \
      "$OUT/phase2c_v5/$v/work/verify_ramdisk/first_stage_ramdisk/fstab.qcom" || true
    python3 - "$OUT/phase2c_v5/$v/work/stock_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" \
      "$OUT/phase2c_v5/$v/work/verify_ramdisk/first_stage_ramdisk/fstab.qcom" <<'PY'
import sys
a=open(sys.argv[1],'rb').readlines(); b=open(sys.argv[2],'rb').readlines()
assert len(a)==len(b)
changed=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y]
assert len(changed)==2, changed
for i in changed:
    old,new=a[i],b[i]
    assert old.startswith(b'vendor_dlkm') and b'/vendor_dlkm' in old and b',avb=vbmeta' in old
    assert new == old.replace(b',avb=vbmeta', b'', 1)
    assert new.rstrip().endswith(b'wait,slotselect,logical,first_stage_mount')
print('normal/capture: exactly 2 changed lines:', [i+1 for i in changed], 'all other bytes identical')
PY
  done
  echo "FSTAB_PATCH_EXACT=PASS"
  echo
  echo "## 7. module delta vs v4 and CRM fix"
  cat "$E/module_diff_vs_v4_normal.txt" "$E/module_diff_vs_v4_capture.txt"
  sha256sum \
    "$OUT/phase2c_v5/normal/work/modules/crm-v2.ko" \
    "$OUT/phase2c_v5/normal/work/modules/msm_drm.ko"
  cat "$E/module_hashes_v5.txt"
  cat "$E/crm_root_cause_evidence.txt"
  echo "-- v4 vs v5 msm_drm symbol/dependency --"
  echo -n 'v4 UND crm_get_device='; readelf -sW "$OUT/phase2c_v4/normal/work/modules/msm_drm.ko" | grep -c 'UND crm_get_device' || true
  echo -n 'v5 UND crm_get_device='; readelf -sW "$OUT/phase2c_v5/normal/work/modules/msm_drm.ko" | grep -c 'UND crm_get_device' || true
  test "$(readelf -sW "$OUT/phase2c_v4/normal/work/modules/msm_drm.ko" | grep -c 'UND crm_get_device' || true)" -eq 0
  test "$(readelf -sW "$OUT/phase2c_v5/normal/work/modules/msm_drm.ko" | grep -c 'UND crm_get_device' || true)" -eq 1
  readelf -p .modinfo "$OUT/phase2c_v5/normal/work/modules/msm_drm.ko" > "$E/v5_msm_drm_modinfo.txt"
  grep -F 'depends=qcom-scm,pinctrl-msm,clk-qcom,crm-v2,qcom_iommu_util,pm8941-pwrkey' "$E/v5_msm_drm_modinfo.txt" > /dev/null
  echo "CRM_FIX_SYMBOL_AND_DEP=PASS"
  echo
  echo "## 8. QEMU smoke (normal, 184 modules)"
  cat "$OUT/phase2c_v5/normal/evidence/qemu_phase2c_v5_184.run.txt"
  grep -F 'Smoke completed : True' "$OUT/phase2c_v5/normal/evidence/qemu_phase2c_v5_184.run.txt" > /dev/null
  grep -E 'Modules PASS[[:space:]]*: 184' "$OUT/phase2c_v5/normal/evidence/qemu_phase2c_v5_184.run.txt" > /dev/null
  grep -E 'Modules FAIL[[:space:]]*: 0' "$OUT/phase2c_v5/normal/evidence/qemu_phase2c_v5_184.run.txt" > /dev/null
  grep -E 'Kernel findings[[:space:]]*: 0' "$OUT/phase2c_v5/normal/evidence/qemu_phase2c_v5_184.run.txt" > /dev/null
  grep -F 'VERDICT: PASS' "$OUT/phase2c_v5/normal/evidence/qemu_phase2c_v5_184.run.txt" > /dev/null
  echo
  echo "## 9. source patches and build logs"
  cat "$E/patch_hashes.txt"
  sha256sum \
    /home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/display-drivers/targets/sun.bzl \
    /home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/display-drivers/display_modules.bzl \
    /home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/soc/qcom/crm-v2.c \
    /home/kokomi/kernel_work/android17-6.18/k90/stubs/k90_dlkm_ready.c \
    /home/kokomi/kernel_work/android17-6.18/k90/stubs/BUILD.bazel
  grep -E 'BUILD_RC=0|Elapsed time|Build completed|total actions' "$OUT/evidence/build/phase2c_v5_crm_display_build.log" | tail -6
  grep -E 'BUILD_RC=0|Elapsed time|Build completed|total actions' "$OUT/evidence/build/phase2c_v5_dlkm_ready_build.log" | tail -6
  grep -E 'PHASE2C_V5_VENDOR_DLKM=PASS|PHASE2C_PACKAGE_(normal|capture)=PASS' \
    "$OUT/phase2c_v5_vendor_dlkm_package.log" \
    "$OUT/phase2c_v5_package_normal.log" \
    "$OUT/phase2c_v5_package_capture.log"
  echo
  echo "PHASE2C_FINAL_VERIFICATION=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v5.txt
echo "wrote $TMP and final_verification_phase2c_v5.txt"
