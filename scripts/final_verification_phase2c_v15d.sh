#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v15d offline final verification. Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v15d/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v15d_final_verify
TMP="$TMPDIR/final_verification_phase2c_v15d.txt"
AOSP=/home/kokomi/kernel_work/android17-6.18
DRV="$AOSP/vendor/qcom/opensource/display-drivers"
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$BIN/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
KERNEL_IMAGE=/home/kokomi/kernel_work/dist_android17_618/Image
BOOT618_AVB="$ROOT/out_phase1_boot/boot_618_avb.img"
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
V14_AVB_SHA=2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279
V14_PURE_SHA=b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab
V15D_AVB_SHA=af771aaa430bb4a48b03c353914974b3570213cd88e217de3dbb55d39cc658f9
V15D_PURE_SHA=ebbfac8fe6291038f5833fc3d8163d8f7d2f2102fcb2a0b056fe5d07ba1f1a02
V14_MSM_SHA=048f7c02a3e78d6d1c21600484b27dfe2adc40941d2d5d239c26c494bfc365d1
V14_MSM_SIZE=4172624
V14_MSM_BUILD_ID=3aba45628ec576c81e75a730fddb0e8452d33897
V15D_MSM_SHA=82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6
V15D_MSM_SIZE=4182288
V15D_MSM_BUILD_ID=bf440171ec30f5f4d829daf0a68d7a7fcfad82b3
PATCH_SHA=8cf8c29f77b7c86c0c84032cdbbe4581514e208aca30cb8777b4a224ec3524e3
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
GKI_IMAGE_SHA=563ce1109fbd7814dcba0361637168a13a3fa56450feae5eaaf01df5805916d2
BOOT618_AVB_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
V14_SRC_DRV_SHA=f0bb14545c598ce51d7f47c6bdd2432c36b6cd4683eee3b6f657798e45d1fd0e
V14_SRC_SMMU_SHA=1438a7ae4ebf636a6a3c605b06dbffb7657214cbd8ce0453b412bef006c1aa19
MEM_BUF_SHA=99c35878d385be3f665f3b984e9f9d20b917b1968385e994750466fd5505035b
test "$TMPDIR" = "/tmp/phase2c_v15d_final_verify"
rm -rf "$TMPDIR" "$FV"
mkdir -p "$TMPDIR" "$FV"

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2
    exit 1
  fi
}

unpack_vendor() {
  local image="$1" dest="$2"
  rm -rf "$dest"
  mkdir -p "$dest"
  "$UNPACK" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  (cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio") > "$dest/cpio.log" 2>&1
}

{
  echo 'Phase 2C-v15d diagnostic image final verification'
  echo 'offline only: no device connection, no adb, no fastboot, no flashing'
  echo
  echo '## 0. build, source delta, patch and diagnostic-only preconditions'
  grep -F 'Build completed successfully' "$OUT/phase2c_v15d_build.log" > /dev/null
  grep -F 'Analyzed target //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers' "$OUT/phase2c_v15d_build.log" > /dev/null
  grep -F 'action cache hit' "$OUT/phase2c_v15d_build.log" > /dev/null
  cat "$E/build_command_v15d.txt"
  sha_expect "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" "$V15D_MSM_SHA"
  test "$(stat -c %s "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko")" -eq "$V15D_MSM_SIZE"
  readelf -n "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" | grep -F "Build ID: $V15D_MSM_BUILD_ID" > /dev/null
  sha_expect phase2c_v15d_delta_from_v14.patch "$PATCH_SHA"
  sha_expect "$DRV/msm/msm_drv.c" "$V14_SRC_DRV_SHA"
  sha_expect "$DRV/msm/msm_smmu.c" "$V14_SRC_SMMU_SHA"
  grep -F 'FOP_UNSIGNED_OFFSET' "$DRV/msm/msm_drv.c" > /dev/null
  grep -F 'has_smmu' "$DRV/msm/msm_smmu.c" > /dev/null
  grep -F 'CONFIG_QCOM_MEM_BUF_DEV' "$DRV/targets/sun.bzl" > /dev/null
  grep -n -F 'FOP_UNSIGNED_OFFSET' "$DRV/msm/msm_drv.c" > "$FV/fops_source_v15d.txt"
  grep -n -F 'has_smmu' "$DRV/msm/msm_smmu.c" "$DRV/msm/msm_drv.c" >> "$FV/fops_source_v15d.txt"
  grep -n -F 'CONFIG_QCOM_MEM_BUF_DEV' "$DRV/targets/sun.bzl" >> "$FV/fops_source_v15d.txt"
  cat "$FV/fops_source_v15d.txt"
  if grep -E '^\+' phase2c_v15d_delta_from_v14.patch | grep -Ev '^\+[[:space:]]*#' | grep -E '(timeout|panic)'; then
    echo 'diagnostic delta unexpectedly adds a timeout/panic policy line' >&2; exit 1
  fi
  TMPPATCH="$TMPDIR/patch_delta"
  mkdir -p "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm" "$TMPPATCH/vendor/qcom/opensource/display-drivers/targets" "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/sde"
  for f in targets/sun.bzl display_modules.bzl msm/sde_cesta.c msm/sde_power_handle.c msm/sde/sde_kms.c msm/sde_dbg.c; do
    cp "$E/pre_v15d/$f" "$TMPPATCH/vendor/qcom/opensource/display-drivers/$f"
  done
  (cd "$TMPPATCH" && patch -p1 --no-backup-if-mismatch < "$ROOT/phase2c_v15d_delta_from_v14.patch") > "$FV/patch_apply_v15d.txt" 2>&1
  for f in targets/sun.bzl display_modules.bzl msm/sde_cesta.c msm/sde_power_handle.c msm/sde/sde_kms.c msm/sde_dbg.c; do
    cmp "$TMPPATCH/vendor/qcom/opensource/display-drivers/$f" "$DRV/$f"
  done
  cat "$FV/patch_apply_v15d.txt"
  echo 'delta_patch_hunks='$(grep -c '^@@' phase2c_v15d_delta_from_v14.patch)
  echo 'PATCH_APPLY_TO_V14=PASS'
  echo 'v13_FOP_UNSIGNED_OFFSET=preserved_in_source; v15d_fops_flag=0x20 (checked below)'
  echo 'v14_has_smmu=preserved_in_source (msm_smmu.c/msm_drv.c hashes equal v14)'
  echo 'v14_CONFIG_QCOM_MEM_BUF_DEV=preserved_in_target'
  echo 'DIAGNOSTIC_ONLY=yes; no timeout/panic policy lines added'
  echo
  echo '## 1. A: VA-minidump build configuration'
  KCONF="$BIN/soc-repo/sun_perf_config/out_dir/.config"
  grep -n -E '^CONFIG_QCOM_(VA_MINIDUMP|MINIDUMP|MEM_BUF_DEV|CRM_V2)=' "$KCONF" > "$FV/kernel_config_v15d.txt"
  cat "$FV/kernel_config_v15d.txt"
  grep -q '^CONFIG_QCOM_VA_MINIDUMP=m$' "$KCONF"
  grep -q '^CONFIG_QCOM_MINIDUMP=m$' "$KCONF"
  grep -q '^CONFIG_QCOM_MEM_BUF_DEV=m$' "$KCONF"
  grep -F '"CONFIG_QCOM_VA_MINIDUMP"' "$DRV/targets/sun.bzl" > /dev/null
  grep -F '"CONFIG_QCOM_VA_MINIDUMP" : [' "$DRV/display_modules.bzl" > /dev/null
  grep -F '//soc-repo:sun_perf/drivers/soc/qcom/qcom_va_minidump' "$DRV/display_modules.bzl" > /dev/null
  MOD="$TMPDIR/v15d_final/ramdisk/lib/modules/msm_drm.ko"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15d_avb.img" "$TMPDIR/v15d_final"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$TMPDIR/v14_ref"
  unpack_vendor "$STOCK" "$TMPDIR/stock"
  test -f "$MOD"
  sha_expect "$MOD" "$V15D_MSM_SHA"
  readelf -p .modinfo "$MOD" | grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' > /dev/null
  nm "$MOD" | grep -E ' T sde_mini_dump_add_va_region$| t sde_md_notify_handler$| t sde_register_md_panic_notifer$' > /dev/null
  nm -u "$MOD" | grep -F ' U qcom_va_md_add_region' > /dev/null
  nm -u "$MOD" | grep -F ' U qcom_va_md_register' > /dev/null
  "$AOSP/prebuilts/clang/host/linux-x86/clang-r596125/bin/llvm-objdump" -dr --disassemble-symbols=sde_mini_dump_add_va_region "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" > "$FV/sde_mini_dump_disasm_v15d.txt"
  grep -F 'R_AARCH64_CALL26' "$FV/sde_mini_dump_disasm_v15d.txt" | grep -F 'qcom_va_md_add_region' > /dev/null
  echo 'VA_MINIDUMP_CONFIG=EFFECTIVE: CONFIG_QCOM_VA_MINIDUMP=m in kernel .config; target option and config_deps present; msm_drm.ko depends on qcom_va_minidump'
  echo 'VA_MINIDUMP_SYMBOLS=PRESENT: qcom_va_md_register/qcom_va_md_add_region undefined; sde_mini_dump_add_va_region calls qcom_va_md_add_region; sde_md_notify_handler/sde_register_md_panic_notifer present'
  echo 'VA_KVA_CAPTURE=NOT_CLAIMED: no device rawdump was taken; expected regions documented in kva_expected_regions_v15d.txt'
  echo
  echo '## 2. B: read-only diagnostic instrumentation compiled in'
  for s in 'SDE_DIAG power_disable_failure' 'SDE_DIAG power_dev' 'SDE_DIAG power_clk' 'SDE_DIAG kms_irq' 'diag mode2:' 'diag SCC[' 'diag sw_client' 'SDE_DIAG va_md_register' 'SDE_DIAG va_md_notify_handler'; do
    strings -a "$MOD" | grep -F "$s" > /dev/null || { echo "missing diagnostic string: $s" >&2; exit 1; }
  done
  nm "$MOD" | grep -E ' t _sde_cesta_log_dev_power$| t _sde_power_diag_disable_failure$| t _sde_kms_diag_irq_state$' > /dev/null
  echo 'DIAGNOSTIC_STRINGS_AND_SYMBOLS=PRESENT: mode2 per-trial/SCC/client/sw-client/AOSS/pwr_event, power return/runtime-PM/genpd/clk, MDP IRQ state/count, VA notifier registration'
  echo 'DIAGNOSTIC_CONTROL_FLOW=UNCHANGED: Cesta return still ignored; no timeout/sleep/panic-policy edit; only pr_err/pr_info and read-only helpers added'
  echo
  echo '## 3. deliverable image, size, hash and AVB verification'
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d_avb.img" "$V15D_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d/vendor_boot_618_phase2c_v15d.img" "$V15D_PURE_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v15d_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v15d/vendor_boot_618_phase2c_v15d.img")" -eq 11399168
  cmp -n 11399168 "$OUT/vendor_boot_618_phase2c_v15d_avb.img" "$OUT/phase2c_v15d/vendor_boot_618_phase2c_v15d.img"
  echo 'V15D_AVB_PREFIX_EQUALS_PURE=PASS'
  rm -rf "$TMPDIR/avb_verify"; mkdir -p "$TMPDIR/avb_verify"
  cp "$OUT/vendor_boot_618_phase2c_v15d_avb.img" "$TMPDIR/avb_verify/vendor_boot.img"
  "$AVBTOOL" info_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_info_final_v15d.txt" 2>&1
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_verify_final_v15d.txt" 2>&1
  grep -q '^Algorithm:[[:space:]]*NONE$' "$FV/avb_info_final_v15d.txt"
  grep -q '^Image size:[[:space:]]*100663296 bytes$' "$FV/avb_info_final_v15d.txt"
  grep -q '^Original image size:[[:space:]]*11399168 bytes$' "$FV/avb_info_final_v15d.txt"
  grep -q 'Partition Name:[[:space:]]*vendor_boot$' "$FV/avb_info_final_v15d.txt"
  grep -q "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$FV/avb_info_final_v15d.txt"
  grep -F 'Successfully verified footer and NONE vbmeta struct' "$FV/avb_verify_final_v15d.txt" > /dev/null
  grep -F 'vendor_boot: Successfully verified sha256 hash' "$FV/avb_verify_final_v15d.txt" > /dev/null
  cat "$FV/avb_info_final_v15d.txt"; cat "$FV/avb_verify_final_v15d.txt"
  echo 'V15D_AVB_VERIFY=PASS'
  echo
  echo '## 4. v14 and all earlier images, vendor_dlkm and immutable inputs'
  test "$(wc -l < "$E/prior_images.sha256")" -eq 35
  test "$(grep -c 'vendor_boot_618_phase2c_v15d_avb.img' "$E/prior_images.sha256" || true)" -eq 0
  test "$(grep -c 'vendor_boot_618_phase2c_v14_avb.img' "$E/prior_images.sha256")" -eq 1
  test "$(grep -c 'phase2c_v14/vendor_boot_618_phase2c_v14.img' "$E/prior_images.sha256")" -eq 1
  (cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256") > "$FV/prior_images_check_v15d.txt"
  cat "$FV/prior_images_check_v15d.txt"
  test "$(grep -c ': OK$' "$FV/prior_images_check_v15d.txt" || true)" -eq 35
  test "$(grep -c 'FAILED' "$FV/prior_images_check_v15d.txt" || true)" -eq 0
  sha_expect "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$V14_AVB_SHA"
  sha_expect "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img" "$V14_PURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$V13_AVB_SHA"
  sha_expect "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img" "$V13_PURE_SHA"
  sha_expect "$OUT/vendor_dlkm_618_v7.img" "$DLKM_SHA"
  sha_expect "$KERNEL_IMAGE" "$GKI_IMAGE_SHA"
  sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
  echo 'PRIOR_IMAGES_PRESERVED=PASS (35 entries)'
  echo
  echo '## 5. DTB / fstab / bootconfig equality and AVB contents'
  cmp "$TMPDIR/stock/dtb" "$TMPDIR/v15d_final/dtb"
  echo 'DTB == stock (cmp PASS)'
  cmp "$TMPDIR/v14_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v15d_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v14_ref/bootconfig" "$TMPDIR/v15d_final/bootconfig"
  test "$(wc -l < "$TMPDIR/v15d_final/bootconfig")" -eq 7
  test "$(tail -n1 "$TMPDIR/v15d_final/bootconfig")" = 'androidboot.selinux=permissive'
  echo 'fstab == v14; bootconfig == v14 (cmp PASS)'
  echo 'DTB_FSTAB_BOOTCONFIG=PASS'
  echo
  echo '## 6. image ramdisk and module delta v14 -> v15d'
  python3 - "$TMPDIR/v14_ref/ramdisk" "$TMPDIR/v15d_final/ramdisk" "$V14_MSM_SHA" "$V15D_MSM_SHA" "$FV/module_delta_v14_to_v15d.txt" <<'PY'
import hashlib, os, sys
base, new, old_sha, new_sha, report = sys.argv[1:6]
def hashes(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
def lines(path):
    return [x.rstrip(chr(10)) for x in open(path, 'rb').read().decode().splitlines()]
a, b = hashes(base), hashes(new)
changed = sorted(k for k in b if a.get(k) != b[k])
added = sorted(set(b) - set(a)); removed = sorted(set(a) - set(b))
assert not added and not removed, (added, removed)
assert len(a) == 194 and len(b) == 194, (len(a), len(b))
assert changed == ['lib/modules/modules.dep', 'lib/modules/modules.load', 'lib/modules/modules.load.recovery', 'lib/modules/msm_drm.ko'], changed
assert a['lib/modules/msm_drm.ko'] == old_sha and b['lib/modules/msm_drm.ko'] == new_sha
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
assert not [x for x in os.listdir(m) if x.startswith('k90')]
for bad in ('k90_kmsg_ro.ko', 'k90_boot_dumper.ko', 'drm_fop_test.ko'):
    assert bad not in mods, bad
for mf in ('modules.alias', 'modules.softdep'):
    assert open(os.path.join(m, mf), 'rb').read() == open(os.path.join(base, 'lib/modules', mf), 'rb').read(), mf
load = lines(os.path.join(m, 'modules.load'))
recovery = lines(os.path.join(m, 'modules.load.recovery'))
assert len(load) == 187 and len(set(load)) == 187 and set(load) == set(mods)
assert load.index('minidump.ko') < load.index('qcom_va_minidump.ko') < load.index('msm_drm.ko')
assert recovery == load
old_dep = lines(os.path.join(base, 'lib/modules/modules.dep'))
new_dep = lines(os.path.join(m, 'modules.dep'))
assert len(old_dep) == 187 and len(new_dep) == 187
dep_changed = [(i + 1, x, y) for i, (x, y) in enumerate(zip(old_dep, new_dep)) if x != y]
assert len(dep_changed) == 1, dep_changed
lineno, old_line, new_line = dep_changed[0]
assert old_line == '/lib/modules/msm_drm.ko: /lib/modules/clk-qcom.ko /lib/modules/crm-v2.ko /lib/modules/mem_buf_dev.ko /lib/modules/pinctrl-msm.ko /lib/modules/pm8941-pwrkey.ko /lib/modules/qcom-scm.ko /lib/modules/qcom_iommu_util.ko', old_line
assert new_line == '/lib/modules/msm_drm.ko: /lib/modules/clk-qcom.ko /lib/modules/crm-v2.ko /lib/modules/mem_buf_dev.ko /lib/modules/pinctrl-msm.ko /lib/modules/pm8941-pwrkey.ko /lib/modules/qcom-scm.ko /lib/modules/qcom_iommu_util.ko /lib/modules/qcom_va_minidump.ko', new_line
assert a['lib/modules/msm_kgsl.ko'] == b['lib/modules/msm_kgsl.ko']
assert all(a['lib/modules/' + x] == b['lib/modules/' + x] for x in mods if x != 'msm_drm.ko')
with open(report, 'w') as f:
    print('ramdisk_files=194', file=f)
    print('changed_files=4', file=f)
    print('changed=lib/modules/msm_drm.ko', file=f)
    print('changed=lib/modules/modules.dep', file=f)
    print('changed=lib/modules/modules.load', file=f)
    print('changed=lib/modules/modules.load.recovery', file=f)
    print('old_msm_drm_sha256=' + old_sha, file=f)
    print('new_msm_drm_sha256=' + new_sha, file=f)
    print('module_count=187', file=f)
    print('modules_load_lines=187', file=f)
    print('modules_dep_lines=187', file=f)
    print('modules_dep_diff_lines=1', file=f)
    print('modules_dep_diff_line=' + str(lineno), file=f)
    print('modules_dep_new_line=' + new_line, file=f)
    print('modules_load_qcom_va_before_msm_drm=PASS', file=f)
    print('modules_load_minidump_before_qcom_va=PASS', file=f)
    print('modules_load_recovery_equals_load=PASS', file=f)
    print('other_186_modules_unchanged=PASS', file=f)
    print('msm_kgsl_unchanged=PASS', file=f)
    print('MODULE_DELTA_V14_TO_V15D=PASS', file=f)
print(open(report).read(), end='')
PY
  test "$(sha256sum "$TMPDIR/v15d_final/ramdisk/lib/modules/msm_kgsl.ko" | awk '{print $1}')" = "$(sha256sum "$TMPDIR/v14_ref/ramdisk/lib/modules/msm_kgsl.ko" | awk '{print $1}')"
  echo
  echo '## 7. msm_drm metadata, fops, mem_buf and diagnostic symbol checks'
  sha_expect "$MOD" "$V15D_MSM_SHA"
  readelf -p .modinfo "$MOD" | grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' > /dev/null
  nm -u "$MOD" | grep -F ' U mem_buf_dma_buf_copy_vmperm' > /dev/null
  nm "$MOD" | grep -E ' T sde_mini_dump_add_va_region$| t sde_md_notify_handler$| t sde_register_md_panic_notifer$' > /dev/null
  python3 - "$MOD" "$TMPDIR/v14_ref/ramdisk/lib/modules/msm_drm.ko" "$FV/fops_check_v15d.txt" <<'PY'
import struct, subprocess, sys
new, old, report = sys.argv[1:4]
def fop_flags(path):
    data = open(path, 'rb').read()
    nm = subprocess.check_output(['nm', '-an', path], text=True, errors='replace')
    addr = None
    for line in nm.splitlines():
        p = line.split()
        if len(p) >= 3 and p[2] == 'fops':
            addr = int(p[0], 16)
    assert addr is not None, 'fops symbol not found'
    shoff = struct.unpack_from('<Q', data, 0x28)[0]; shent = struct.unpack_from('<H', data, 0x3a)[0]
    shnum = struct.unpack_from('<H', data, 0x3c)[0]; shstr = struct.unpack_from('<H', data, 0x3e)[0]
    secs = []
    for i in range(shnum):
        off = shoff + i * shent
        name, typ, flags, saddr, soff, size = struct.unpack_from('<IIQQQQ', data, off)
        secs.append((name, saddr, soff, size))
    names = data[secs[shstr][2]:secs[shstr][2] + secs[shstr][3]]
    def sn(n):
        return names[n:names.find(b'\0', n)].decode()
    for name, saddr, soff, size in secs:
        if sn(name) == '.rodata' and saddr <= addr < saddr + size:
            return addr, data[soff + (addr - saddr) + 8]
    raise AssertionError('.rodata fops not found')
na, nb = fop_flags(new); oa, ob = fop_flags(old)
with open(report, 'w') as f:
    f.write('new_fops_offset=0x%x new_fop_flags=0x%02x new_bit5=%d\n' % (na, nb, (nb >> 5) & 1))
    f.write('old_fops_offset=0x%x old_fop_flags=0x%02x old_bit5=%d\n' % (oa, ob, (ob >> 5) & 1))
    f.write('MSM_DRM_FOP_UNSIGNED_OFFSET=%s\n' % ('PASS' if nb == 0x20 and ob == 0x20 else 'FAIL'))
print(open(report).read(), end='')
assert nb == 0x20 and ob == 0x20
PY
  echo 'v14/v13_source_and_binary_preservation=PASS'
  echo
  echo '## 8. module closure: standalone 187 and merged 190'
  E_STAND="$E/standalone_closure_v15d/evidence/summary.json"
  E_MERGED="$E/merged_closure_v15d/evidence/summary.json"
  cat "$E/standalone_closure_v15d.log"
  cat "$E/merged_closure_v15d.log"
  rm -rf "$TMPDIR/vendor_dlkm"; mkdir -p "$TMPDIR/vendor_dlkm"
  "$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$FV/vendor_dlkm_extract_v15d.log" 2>&1
  python3 - "$E_STAND" "$E_MERGED" "$TMPDIR/v15d_final/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$V15D_MSM_SHA" "$E" "$FV" <<'PY'
import hashlib, json, os, sys
st, mg, payload_dir, dlkm_dir, expected_msm, E, FV = sys.argv[1:8]
TAB = chr(9)
def hs(d):
    return {f: hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
def closed(path):
    rows = open(path).read().splitlines()[1:]
    return {r.split(TAB)[0]: r.split(TAB)[4] for r in rows}
payload = hs(payload_dir)
dl = hs(dlkm_dir)
assert len(payload) == 187 and len(dl) == 3, (len(payload), len(dl))
for kind, path, total, expected in (('standalone', st, 187, payload), ('merged', mg, 190, {**payload, **dl})):
    j = json.load(open(path))
    assert j['module_counts']['total'] == total, (kind, j['module_counts'])
    assert len(j['load_order']) == total
    assert j['unresolved_count'] == 0 and not j['unresolved']
    assert j['crc_mismatch_count'] == 0 and not j['crc_mismatches']
    assert not j['bad_vermagic']
    assert j['undef_without_version_count'] == 0
    assert j['duplicate_exports_count'] == 0
    c = closed(os.path.join(os.path.dirname(path), 'final_modules.tsv'))
    assert len(c) == total, (kind, len(c))
    assert c == expected, (kind, sorted(set(c) ^ set(expected)))
    assert c['msm_drm.ko'] == expected_msm, (kind, c['msm_drm.ko'])
    assert 'qcom_va_minidump.ko' in c
    assert j['load_order'].index('minidump.ko') < j['load_order'].index('qcom_va_minidump.ko') < j['load_order'].index('msm_drm.ko')
    print(kind, 'total', total, 'final_set_equals_payload=PASS', 'msm_drm=' + c['msm_drm.ko'])
# compare against v14 closure final sets
v14 = closed('out_phase2_boot/phase2c_v14/evidence/standalone_closure_v14/evidence/final_modules.tsv')
v15 = closed(os.path.join(os.path.dirname(st), 'final_modules.tsv'))
assert len(v14) == len(v15) == 187
assert set(v14) == set(v15)
changed = sorted(k for k in v14 if v14[k] != v15[k])
assert changed == ['msm_drm.ko'], changed
with open(os.path.join(FV, 'closure_delta_v14_to_v15d.txt'), 'w') as f:
    print('v14_total=187 v15d_total=187 added=0 removed=0', file=f)
    print('changed_module=msm_drm.ko', file=f)
    print('v14_msm_drm_sha256=' + v14['msm_drm.ko'], file=f)
    print('v15d_msm_drm_sha256=' + v15['msm_drm.ko'], file=f)
    print('all_other_186_modules_identical=PASS', file=f)
    print('CLOSURE_DELTA=PASS', file=f)
print('closure_187_190=PASS')
PY
  cat "$FV/closure_delta_v14_to_v15d.txt"
  echo
  echo '## 9. QEMU 6.18 smoke: final 187-module image payload and modules.load'
  test -f "$E/qemu_phase2c_v15d_187.run.txt"
  test -f "$E/qemu_phase2c_v15d_187.log"
  cat "$E/qemu_phase2c_v15d_187.run.txt"
  grep -F 'Smoke completed : True' "$E/qemu_phase2c_v15d_187.run.txt" > /dev/null
  grep -Eq '^Modules PASS[[:space:]]*: 187$' "$E/qemu_phase2c_v15d_187.run.txt"
  grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$E/qemu_phase2c_v15d_187.run.txt"
  grep -Eq '^Kernel findings[[:space:]]*: 0$' "$E/qemu_phase2c_v15d_187.run.txt"
  grep -F 'VERDICT: PASS' "$E/qemu_phase2c_v15d_187.run.txt" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v15d_187.log" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/qcom_va_minidump.ko' "$E/qemu_phase2c_v15d_187.log" > /dev/null
  grep -F '[SMOKE_DONE] pass=187 fail=0' "$E/qemu_phase2c_v15d_187.log" > /dev/null
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_phase2c_v15d_187.log" || true)" -eq 187
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_phase2c_v15d_187.log" || true)" -eq 0
  cmp "$E/qemu_phase2c_v15d_187.modules.load" "$TMPDIR/v15d_final/ramdisk/lib/modules/modules.load"
  echo 'QEMU_MODULES_LOAD_EQUALS_IMAGE_MODULES_LOAD=PASS'
  echo 'QEMU_187_SMOKE=PASS (image modules.load; 187 PASS / 0 FAIL / 0 Kernel findings)'
  echo 'QEMU_SCOPE=offline synthetic kernel smoke only; not a device display/VA test'
  echo
  echo '## 10. diagnostics declaration, no KVA claim, and final artifacts'
  echo 'DIAGNOSTIC_BUILD=yes; this is an evidence-capture image, not a root-cause fix'
  echo 'NO_DEVICE_ACCESS=yes; no adb/fastboot/flashing; no device rawdump obtained'
  echo 'KVA_CAPTURE=not_claimed; expected registration/regions are in kva_expected_regions_v15d.txt'
  echo 'VA_DISPLAY_ENABLE_CAVEAT=qcom_va display group enable is controlled by /sys/kernel/va-minidump/display/enable and defaults off; stock userspace must enable it before capture'
  echo 'CONTROL_FLOW_TIMEOUT_PANIC_POLICY=not_modified; diagnostic print paths only; Cesta return still ignored'
  echo 'PRESERVED=v13 FOP_UNSIGNED_OFFSET; v14 has_smmu + CONFIG_QCOM_MEM_BUF_DEV; msm_kgsl.ko; vendor_dlkm_618_v7.img; all historical images'
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v15d_avb.img" \
    "$OUT/phase2c_v15d/vendor_boot_618_phase2c_v15d.img" \
    phase2c_v15d_delta_from_v14.patch \
    "$E/msm_drm.ko" \
    "$E/config_evidence_v15d.txt" \
    "$E/kva_expected_regions_v15d.txt" \
    "$E/va_minidump_symbols_v15d.txt" \
    "$E/diag_strings_v15d.txt" \
    "$E/build_command_v15d.txt" > "$FV/final_artifact_hashes_v15d.txt"
  cat "$FV/final_artifact_hashes_v15d.txt"
  echo
  echo 'FINAL_VERIFICATION_V15D=PASS'
} > "$TMP" 2>&1
cat "$TMP"
cp "$TMP" "$ROOT/final_verification_phase2c_v15d.txt"
cp "$TMP" "$E/final_verification_phase2c_v15d.txt"
echo "FINAL_VERIFICATION_SHA256=$(sha256sum "$ROOT/final_verification_phase2c_v15d.txt" | awk '{print $1}')"
