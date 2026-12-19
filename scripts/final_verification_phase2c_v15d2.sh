#!/usr/bin/env bash
# Phase 2C-v15d2 offline final verification. No device access.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v15d2/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v15d2_final_verify
TMP="$TMPDIR/final_verification_phase2c_v15d2.txt"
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
V15D_AVB_SHA=af771aaa430bb4a48b03c353914974b3570213cd88e217de3dbb55d39cc658f9
V15D_PURE_SHA=ebbfac8fe6291038f5833fc3d8163d8f7d2f2102fcb2a0b056fe5d07ba1f1a02
V15D_QCOM_SHA=8ff28866182d7ca360b5b16a19966491d7e395a91d06e9e1827d0ec904311985
V15D_MSM_SHA=82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6
V15D_FINAL_SHA=b47bc8c28a2209ae93fe237c24a39b07b7e20cf225c0523d9dab37edfc593401
V15D_REPORT_SHA=49d65d4fd4f83e7665bb3f59194c3d95abc558260b018c01157a5344c26b9f35
V15D_PATCH_SHA=8cf8c29f77b7c86c0c84032cdbbe4581514e208aca30cb8777b4a224ec3524e3
V15D2_AVB_SHA=6bfd793ad75bf58741086b7de5572b4efcdecc979fdb67a1b10a487e1fc6f5e2
V15D2_PURE_SHA=debbc31dbf1584176cbeca92526e8bdd29632c9144470a7cca95a3f4c99a3146
V15D2_QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
V15D2_QCOM_SIZE=40520
V15D2_QCOM_BUILD_ID=a4de36356aa7b1826b8985d0e1c6535ec02f0e36
V15D2_PATCH_SHA=d6f58df655c29a94680b2c6954f51f7a7a58f1580c88f697e5b8a58d4dc1f63c
V14_AVB_SHA=2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279
V14_PURE_SHA=b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab
V14_MSM_SHA=048f7c02a3e78d6d1c21600484b27dfe2adc40941d2d5d239c26c494bfc365d1
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
GKI_IMAGE_SHA=563ce1109fbd7814dcba0361637168a13a3fa56450feae5eaaf01df5805916d2
BOOT618_AVB_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
V14_SRC_DRV_SHA=f0bb14545c598ce51d7f47c6bdd2432c36b6cd4683eee3b6f657798e45d1fd0e
V14_SRC_SMMU_SHA=1438a7ae4ebf636a6a3c605b06dbffb7657214cbd8ce0453b412bef006c1aa19
QCOM_SRC_PRE_SHA=86590f30e7bfee67300a95d0ffec99f263be001003d6dc59149142e6d94db816
QCOM_SRC_NOW_SHA=759c7f1edba61f85394cf682cc181b0c92f80c59323e730e8fe9e6dd73b464b3
test "$TMPDIR" = "/tmp/phase2c_v15d2_final_verify"
rm -rf "$TMPDIR" "$FV"
mkdir -p "$TMPDIR" "$FV"

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2; exit 1
  fi
}

unpack_vendor() {
  local image="$1" dest="$2"
  rm -rf "$dest"; mkdir -p "$dest"
  "$UNPACK" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  (cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio") > "$dest/cpio.log" 2>&1
}

{
  echo 'Phase 2C-v15d2 display-default-enable diagnostic image final verification'
  echo 'offline only: no device connection, no adb, no fastboot, no flashing'
  echo
  echo '## 0. build, source delta, diagnostic-only preconditions'
  grep -F 'Build completed successfully' "$OUT/phase2c_v15d2_build.log" > /dev/null
  grep -F 'Analyzed target //soc-repo:sun_perf/drivers/soc/qcom/qcom_va_minidump' "$OUT/phase2c_v15d2_build.log" > /dev/null
  grep -F 'action cache hit' "$OUT/phase2c_v15d2_build.log" > /dev/null
  cat "$E/build_command_v15d2.txt"
  sha_expect "$AOSP/bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko" "$V15D2_QCOM_SHA"
  test "$(stat -c %s "$AOSP/bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko")" -eq "$V15D2_QCOM_SIZE"
  readelf -n "$AOSP/bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko" | grep -F "Build ID: $V15D2_QCOM_BUILD_ID" > /dev/null
  sha_expect "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" "$V15D_MSM_SHA"
  sha_expect phase2c_v15d2_delta_from_v15d.patch "$V15D2_PATCH_SHA"
  sha_expect "$E/pre_v15d2/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" "$QCOM_SRC_PRE_SHA"
  sha_expect "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" "$QCOM_SRC_NOW_SHA"
  test "$(grep -c '^--- a/' phase2c_v15d2_delta_from_v15d.patch)" -eq 1
  test "$(grep -c '^+++ b/' phase2c_v15d2_delta_from_v15d.patch)" -eq 1
  grep -Fq -- '--- a/soc-repo/drivers/soc/qcom/qcom_va_minidump.c' phase2c_v15d2_delta_from_v15d.patch
  grep -Fq -- '+++ b/soc-repo/drivers/soc/qcom/qcom_va_minidump.c' phase2c_v15d2_delta_from_v15d.patch
  TMPPATCH="$TMPDIR/patch_delta"
  mkdir -p "$TMPPATCH/soc-repo/drivers/soc/qcom"
  cp "$E/pre_v15d2/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" "$TMPPATCH/soc-repo/drivers/soc/qcom/qcom_va_minidump.c"
  (cd "$TMPPATCH" && patch -p1 --no-backup-if-mismatch < "$ROOT/phase2c_v15d2_delta_from_v15d.patch") > "$FV/patch_apply_v15d2.txt" 2>&1
  cmp "$TMPPATCH/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c"
  cat "$FV/patch_apply_v15d2.txt"
  echo 'delta_patch_hunks='$(grep -c '^@@' phase2c_v15d2_delta_from_v15d.patch)
  if grep -E '^\+' phase2c_v15d2_delta_from_v15d.patch | grep -Ev '^\+[[:space:]]*#' | grep -E '(timeout|panic)'; then
    echo 'v15d2 patch unexpectedly adds a timeout/panic line' >&2; exit 1
  fi
  echo 'PATCH_APPLY_TO_V15D=PASS'
  echo 'SOURCE_CHANGE_SCOPE=only soc-repo/drivers/soc/qcom/qcom_va_minidump.c; 1 file, 2 hunks'
  echo 'DIAGNOSTIC_ENABLE_CHANGE=display group only; no timeout/panic policy change'
  echo
  echo '## 1. qcom_va: display-only default enable and print string'
  nl -ba "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" | sed -n '9,13p;219,227p' > "$FV/qcom_va_source_lines_v15d2.txt"
  cat "$FV/qcom_va_source_lines_v15d2.txt"
  grep -Fq 'va_md_s_data->enable = false;' "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c"
  grep -Fq 'if (!strcmp(name, "display")) {' "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c"
  grep -Fq 'va_md_s_data->enable = true;' "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c"
  grep -Fq 'pr_info("display group default enable=1\n");' "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c"
  test "$(grep -c 'enable = true;' "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c")" -eq 1
  test "$(grep -c 'strcmp(name, "display")' "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c")" -eq 1
  test "$(grep -c 'display group default enable=1' "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c")" -eq 1
  KCONF="$BIN/soc-repo/sun_perf_config/out_dir/.config"
  grep -n '^CONFIG_QCOM_VA_MINIDUMP=m$' "$KCONF" > "$FV/kernel_config_v15d2.txt"
  cat "$FV/kernel_config_v15d2.txt"
  echo 'QCOM_VA_DISPLAY_DEFAULT_ENABLE=source: enable=false then if name=="display" -> enable=true after sysfs_create_group'
  echo 'QCOM_VA_ENABLE_PRINT_SOURCE=pr_info("display group default enable=1\n")'
  echo 'QCOM_VA_ENABLE_PRINT_DMESG=va-minidump: qcom_va_md_register: display group default enable=1'
  echo
  echo '## 2. new qcom_va module, undefined symbols and old module'
  MODQCOM="$TMPDIR/v15d2_final/ramdisk/lib/modules/qcom_va_minidump.ko"
  OLDQCOM="$TMPDIR/v15d_ref/ramdisk/lib/modules/qcom_va_minidump.ko"
  MODMSM="$TMPDIR/v15d2_final/ramdisk/lib/modules/msm_drm.ko"
  OLDMSM="$TMPDIR/v15d_ref/ramdisk/lib/modules/msm_drm.ko"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15d2_avb.img" "$TMPDIR/v15d2_final"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15d_avb.img" "$TMPDIR/v15d_ref"
  unpack_vendor "$STOCK" "$TMPDIR/stock"
  test -f "$MODQCOM" && test -f "$OLDQCOM" && test -f "$MODMSM"
  sha_expect "$MODQCOM" "$V15D2_QCOM_SHA"
  sha_expect "$OLDQCOM" "$V15D_QCOM_SHA"
  sha_expect "$MODMSM" "$V15D_MSM_SHA"
  sha_expect "$OLDMSM" "$V15D_MSM_SHA"
  readelf -p .modinfo "$MODQCOM" | grep -F 'depends=minidump' > /dev/null
  readelf -p .modinfo "$OLDQCOM" | grep -F 'depends=minidump' > /dev/null
  strings -a "$MODQCOM" | grep -F 'display group default enable=1' > "$FV/qcom_va_enable_string_v15d2.txt"
  cat "$FV/qcom_va_enable_string_v15d2.txt"
  if strings -a "$OLDQCOM" | grep -Fq 'display group default enable=1'; then
    echo 'old qcom_va contains new enable string unexpectedly' >&2; exit 1
  fi
  nm -u "$OLDQCOM" | awk '{print $NF}' | LC_ALL=C sort > "$TMPDIR/qcom_old_undef.txt"
  nm -u "$MODQCOM" | awk '{print $NF}' | LC_ALL=C sort > "$TMPDIR/qcom_new_undef.txt"
  diff -u "$TMPDIR/qcom_old_undef.txt" "$TMPDIR/qcom_new_undef.txt" > "$FV/qcom_undefined_diff_v15d2.txt" || true
  cat "$FV/qcom_undefined_diff_v15d2.txt"
  test "$(grep -c '^+[^+]' "$FV/qcom_undefined_diff_v15d2.txt" || true)" -eq 1
  test "$(grep -c '^-[^-]' "$FV/qcom_undefined_diff_v15d2.txt" || true)" -eq 0
  grep -Fq '+strcmp' "$FV/qcom_undefined_diff_v15d2.txt"
  nm "$MODQCOM" | grep -E ' T qcom_va_md_register$' > /dev/null
  echo 'QCOM_VA_MODULE_HASH=NEW; depends=minidump unchanged; new undefined=+strcmp; pr_info string present'
  echo
  echo '## 3. deliverable image, size, hash and AVB verification'
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d2_avb.img" "$V15D2_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img" "$V15D2_PURE_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v15d2_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img")" -eq 11399168
  cmp -n 11399168 "$OUT/vendor_boot_618_phase2c_v15d2_avb.img" "$OUT/phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img"
  echo 'V15D2_AVB_PREFIX_EQUALS_PURE=PASS'
  rm -rf "$TMPDIR/avb_verify"; mkdir -p "$TMPDIR/avb_verify"
  cp "$OUT/vendor_boot_618_phase2c_v15d2_avb.img" "$TMPDIR/avb_verify/vendor_boot.img"
  "$AVBTOOL" info_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_info_final_v15d2.txt" 2>&1
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_verify_final_v15d2.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/avb_info_final_v15d2.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/avb_info_final_v15d2.txt"
  grep -Eq '^Original image size:[[:space:]]+11399168 bytes$' "$FV/avb_info_final_v15d2.txt"
  grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$FV/avb_info_final_v15d2.txt"
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$FV/avb_info_final_v15d2.txt"
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/avb_verify_final_v15d2.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$FV/avb_verify_final_v15d2.txt"
  cat "$FV/avb_info_final_v15d2.txt"; cat "$FV/avb_verify_final_v15d2.txt"
  echo 'V15D2_AVB_VERIFY=PASS'
  echo
  echo '## 4. v15D/v14 and all earlier images, v15D evidence and immutable inputs'
  test "$(wc -l < "$E/prior_images.sha256")" -eq 37
  test "$(grep -c 'vendor_boot_618_phase2c_v15d2_avb.img' "$E/prior_images.sha256" || true)" -eq 0
  test "$(grep -c 'phase2c_v15d2' "$E/prior_images.sha256" || true)" -eq 0
  test "$(grep -c 'vendor_boot_618_phase2c_v15d_avb.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'phase2c_v15d/vendor_boot_618_phase2c_v15d.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'vendor_boot_618_phase2c_v14_avb.img' "$E/prior_images.sha256" || true)" -eq 1
  (cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256") > "$FV/prior_images_check_v15d2.txt"
  cat "$FV/prior_images_check_v15d2.txt"
  test "$(grep -c ': OK$' "$FV/prior_images_check_v15d2.txt" || true)" -eq 37
  test "$(grep -c 'FAILED' "$FV/prior_images_check_v15d2.txt" || true)" -eq 0
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d_avb.img" "$V15D_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d/vendor_boot_618_phase2c_v15d.img" "$V15D_PURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$V14_AVB_SHA"
  sha_expect "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img" "$V14_PURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$V13_AVB_SHA"
  sha_expect "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img" "$V13_PURE_SHA"
  sha_expect "$OUT/vendor_dlkm_618_v7.img" "$DLKM_SHA"
  sha_expect "$KERNEL_IMAGE" "$GKI_IMAGE_SHA"
  sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15d.txt" "$V15D_FINAL_SHA"
  sha_expect "$ROOT/PHASE2C_V15D_REPORT.md" "$V15D_REPORT_SHA"
  sha_expect "$ROOT/phase2c_v15d_delta_from_v14.patch" "$V15D_PATCH_SHA"
  echo 'PRIOR_IMAGES_37_AND_V15D_EVIDENCE_PRESERVED=PASS'
  echo
  echo '## 5. DTB / fstab / bootconfig equality and image contents'
  cmp "$TMPDIR/stock/dtb" "$TMPDIR/v15d2_final/dtb"
  echo 'DTB == stock (cmp PASS)'
  cmp "$TMPDIR/v15d_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v15d2_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v15d_ref/bootconfig" "$TMPDIR/v15d2_final/bootconfig"
  test "$(wc -l < "$TMPDIR/v15d2_final/bootconfig")" -eq 7
  test "$(tail -n1 "$TMPDIR/v15d2_final/bootconfig")" = 'androidboot.selinux=permissive'
  echo 'fstab == v15D; bootconfig == v15D (cmp PASS)'
  echo 'DTB_FSTAB_BOOTCONFIG=PASS'
  echo
  echo '## 6. image ramdisk and module delta v15D -> v15D2'
  python3 - "$TMPDIR/v15d_ref/ramdisk" "$TMPDIR/v15d2_final/ramdisk" "$V15D_QCOM_SHA" "$V15D2_QCOM_SHA" "$V15D_MSM_SHA" "$FV/module_delta_v15d_to_v15d2.txt" <<'PY'
import hashlib, os, sys
base, new, old_q, new_q, msm_sha, report = sys.argv[1:7]
def hashes(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
a, b = hashes(base), hashes(new)
changed = sorted(k for k in b if a.get(k) != b[k])
added = sorted(set(b) - set(a)); removed = sorted(set(a) - set(b))
assert not added and not removed, (added, removed)
assert len(a) == 194 and len(b) == 194, (len(a), len(b))
assert changed == ['lib/modules/qcom_va_minidump.ko'], changed
assert a['lib/modules/qcom_va_minidump.ko'] == old_q and b['lib/modules/qcom_va_minidump.ko'] == new_q
assert a['lib/modules/msm_drm.ko'] == b['lib/modules/msm_drm.ko'] == msm_sha
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
for bad in ('k90_kmsg_ro.ko', 'k90_boot_dumper.ko', 'drm_fop_test.ko'):
    assert bad not in mods, bad
assert not [x for x in os.listdir(m) if x.startswith('k90')]
for mf in ('modules.alias', 'modules.softdep', 'modules.dep', 'modules.load', 'modules.load.recovery'):
    assert open(os.path.join(m, mf), 'rb').read() == open(os.path.join(base, 'lib/modules', mf), 'rb').read(), mf
load = [x.rstrip() for x in open(os.path.join(m, 'modules.load')).read().splitlines() if x.strip()]
assert len(load) == 187 and len(set(load)) == 187 and set(load) == set(mods)
assert load.index('minidump.ko') < load.index('qcom_va_minidump.ko') < load.index('msm_drm.ko')
assert all(a['lib/modules/' + x] == b['lib/modules/' + x] for x in mods if x != 'qcom_va_minidump.ko')
with open(report, 'w') as f:
    print('ramdisk_files=194', file=f)
    print('changed_files=1', file=f)
    print('changed=lib/modules/qcom_va_minidump.ko', file=f)
    print('old_qcom_va_sha256=' + old_q, file=f)
    print('new_qcom_va_sha256=' + new_q, file=f)
    print('msm_drm_sha256=' + msm_sha, file=f)
    print('msm_drm_unchanged=PASS', file=f)
    print('module_count=187', file=f)
    print('modules_load_lines=187', file=f)
    print('modules_dep_unchanged_vs_v15d=PASS', file=f)
    print('modules_load_unchanged_vs_v15d=PASS', file=f)
    print('modules_load_recovery_unchanged_vs_v15d=PASS', file=f)
    print('modules_alias_unchanged_vs_v15d=PASS', file=f)
    print('modules_softdep_unchanged_vs_v15d=PASS', file=f)
    print('modules_load_order_minidump_before_qcom_va_before_msm_drm=PASS', file=f)
    print('other_186_modules_unchanged=PASS', file=f)
    print('msm_kgsl_unchanged=PASS', file=f)
    print('MODULE_DELTA_V15D_TO_V15D2=PASS', file=f)
print(open(report).read(), end='')
PY
  echo
  echo '## 7. msm_drm (B instrumentation, fops, v13/v14 preservation) and qcom_va metadata'
  readelf -n "$MODMSM" | grep -F 'Build ID: bf440171ec30f5f4d829daf0a68d7a7fcfad82b3' > /dev/null
  readelf -p .modinfo "$MODMSM" | grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' > /dev/null
  nm -u "$MODMSM" | grep -F ' U mem_buf_dma_buf_copy_vmperm' > /dev/null
  for s in 'SDE_DIAG power_disable_failure' 'SDE_DIAG power_dev' 'SDE_DIAG power_clk' 'SDE_DIAG kms_irq' 'diag mode2:' 'diag SCC[' 'diag sw_client' 'SDE_DIAG va_md_register' 'SDE_DIAG va_md_notify_handler'; do
    strings -a "$MODMSM" | grep -F "$s" > /dev/null || { echo "missing B diagnostic string: $s" >&2; exit 1; }
  done
  nm "$MODMSM" | grep -E ' t _sde_cesta_log_dev_power$| t _sde_power_diag_disable_failure$| t _sde_kms_diag_irq_state$| t sde_md_notify_handler$| T sde_mini_dump_add_va_region$' > /dev/null
  sha_expect "$DRV/msm/msm_drv.c" "$V14_SRC_DRV_SHA"
  sha_expect "$DRV/msm/msm_smmu.c" "$V14_SRC_SMMU_SHA"
  grep -F 'FOP_UNSIGNED_OFFSET' "$DRV/msm/msm_drv.c" > /dev/null
  grep -F 'has_smmu' "$DRV/msm/msm_smmu.c" > /dev/null
  grep -F 'CONFIG_QCOM_MEM_BUF_DEV' "$DRV/targets/sun.bzl" > /dev/null
  python3 - "$MODMSM" "$OLDMSM" "$FV/fops_check_v15d2.txt" <<'PY'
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
  sha_expect "$OLDQCOM" "$V15D_QCOM_SHA"
  sha_expect "$MODQCOM" "$V15D2_QCOM_SHA"
  echo 'V13_FOP_V14_HAS_SMMU_MEM_BUF_PRESERVED=PASS; B_DIAGNOSTICS_PRESERVED=PASS; msm_drm hash 82df unchanged'
  echo
  echo '## 8. module closure: standalone 187 and merged 190'
  E_STAND="$E/standalone_closure_v15d2/evidence/summary.json"
  E_MERGED="$E/merged_closure_v15d2/evidence/summary.json"
  cat "$E/standalone_closure_v15d2.log"; cat "$E/merged_closure_v15d2.log"
  rm -rf "$TMPDIR/vendor_dlkm"; mkdir -p "$TMPDIR/vendor_dlkm"
  "$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$FV/vendor_dlkm_extract_v15d2.log" 2>&1
  python3 - "$E_STAND" "$E_MERGED" "$TMPDIR/v15d2_final/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$V15D2_QCOM_SHA" "$V15D_QCOM_SHA" "$V15D_MSM_SHA" "$FV" <<'PY'
import hashlib, json, os, sys
st, mg, payload_dir, dlkm_dir, new_q, old_q, msm_sha, FV = sys.argv[1:9]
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
    assert c['qcom_va_minidump.ko'] == new_q, (kind, c['qcom_va_minidump.ko'])
    assert c['msm_drm.ko'] == msm_sha, (kind, c['msm_drm.ko'])
    assert j['load_order'].index('minidump.ko') < j['load_order'].index('qcom_va_minidump.ko') < j['load_order'].index('msm_drm.ko')
    print(kind, 'total', total, 'final_set_equals_payload=PASS', 'qcom_va=' + c['qcom_va_minidump.ko'])
v15d = closed('out_phase2_boot/phase2c_v15d/evidence/standalone_closure_v15d/evidence/final_modules.tsv')
v15d2 = closed(os.path.join(os.path.dirname(st), 'final_modules.tsv'))
assert len(v15d) == len(v15d2) == 187
assert set(v15d) == set(v15d2)
changed = sorted(k for k in v15d if v15d[k] != v15d2[k])
assert changed == ['qcom_va_minidump.ko'], changed
assert v15d['qcom_va_minidump.ko'] == old_q and v15d2['qcom_va_minidump.ko'] == new_q
assert v15d['msm_drm.ko'] == v15d2['msm_drm.ko'] == msm_sha
with open(os.path.join(FV, 'closure_delta_v15d_to_v15d2.txt'), 'w') as f:
    print('v15d_total=187 v15d2_total=187 added=0 removed=0', file=f)
    print('changed_module=qcom_va_minidump.ko', file=f)
    print('v15d_qcom_va_sha256=' + v15d['qcom_va_minidump.ko'], file=f)
    print('v15d2_qcom_va_sha256=' + v15d2['qcom_va_minidump.ko'], file=f)
    print('all_other_186_modules_identical=PASS', file=f)
    print('CLOSURE_DELTA=PASS', file=f)
print('closure_187_190=PASS')
PY
  cat "$FV/closure_delta_v15d_to_v15d2.txt"
  echo 'note: closure missing_meta_deps remains the known sched-walt entries as in v15D; unresolved/crc/vermagic/undef/duplicate are zero'
  echo
  echo '## 9. QEMU 6.18 smoke: v15D2 187-module image payload and modules.load'
  test -f "$E/qemu_phase2c_v15d2_187.run.txt"; test -f "$E/qemu_phase2c_v15d2_187.log"
  cat "$E/qemu_phase2c_v15d2_187.run.txt"
  grep -F 'Smoke completed : True' "$E/qemu_phase2c_v15d2_187.run.txt" > /dev/null
  grep -Eq '^Modules PASS[[:space:]]*: 187$' "$E/qemu_phase2c_v15d2_187.run.txt"
  grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$E/qemu_phase2c_v15d2_187.run.txt"
  grep -Eq '^Kernel findings[[:space:]]*: 0$' "$E/qemu_phase2c_v15d2_187.run.txt"
  grep -F 'VERDICT: PASS' "$E/qemu_phase2c_v15d2_187.run.txt" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v15d2_187.log" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/qcom_va_minidump.ko' "$E/qemu_phase2c_v15d2_187.log" > /dev/null
  grep -F '[SMOKE_DONE] pass=187 fail=0' "$E/qemu_phase2c_v15d2_187.log" > /dev/null
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_phase2c_v15d2_187.log" || true)" -eq 187
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_phase2c_v15d2_187.log" || true)" -eq 0
  cmp "$E/qemu_phase2c_v15d2_187.modules.load" "$TMPDIR/v15d2_final/ramdisk/lib/modules/modules.load"
  echo 'QEMU_MODULES_LOAD_EQUALS_V15D2_IMAGE_MODULES_LOAD=PASS'
  echo 'QEMU_187_SMOKE=PASS (187 PASS / 0 FAIL / 0 Kernel findings; new qcom_va loaded)'
  echo 'QEMU_SCOPE=offline synthetic module load smoke; no device display/VA/KVA test; no runtime display enable observation'
  echo
  echo '## 10. v15D2 declaration and final artifacts'
  echo 'V15D2_CHANGE=only qcom_va display-group default enable=1 + pr_info; qcom_va_minidump.ko rebuilt; msm_drm.ko unchanged'
  echo 'B_DIAGNOSTICS=retained (msm_drm 82df unchanged)'
  echo 'NO_DEVICE_ACCESS=yes; no adb/fastboot/flashing; no device rawdump'
  echo 'KVA_CAPTURE=not_claimed; runtime qcom_va registration not observed on a device'
  echo 'ENABLE_PRINT=dmesg expected: va-minidump: qcom_va_md_register: display group default enable=1'
  echo 'ENABLE_SCOPE=display only; KGSL/Camera/other groups unchanged'
  echo 'V15D_UNCHANGED=images/final verification/report/delta patch preserved; v14/earlier preserved'
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v15d2_avb.img" \
    "$OUT/phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img" \
    "$E/qcom_va_minidump.ko" \
    "$OUT/phase2c_v15d/evidence/msm_drm.ko" \
    phase2c_v15d2_delta_from_v15d.patch \
    "$E/qcom_va_module_verify_v15d2.txt" \
    "$OUT/phase2c_v15d/evidence/config_evidence_v15d.txt" \
    "$OUT/phase2c_v15d/evidence/kva_expected_regions_v15d.txt" > "$FV/final_artifact_hashes_v15d2.txt"
  cat "$FV/final_artifact_hashes_v15d2.txt"
  echo
  echo 'FINAL_VERIFICATION_V15D2=PASS'
} > "$TMP" 2>&1
cat "$TMP"
cp "$TMP" "$ROOT/final_verification_phase2c_v15d2.txt"
cp "$TMP" "$E/final_verification_phase2c_v15d2.txt"
echo "FINAL_VERIFICATION_SHA256=$(sha256sum "$ROOT/final_verification_phase2c_v15d2.txt" | awk '{print $1}')"
