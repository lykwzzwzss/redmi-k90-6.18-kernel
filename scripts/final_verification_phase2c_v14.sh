#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v14 offline final verification.  Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v14/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v14_final_verify
TMP="$TMPDIR/final_verification_phase2c_v14.txt"
AOSP=/home/kokomi/kernel_work/android17-6.18
DRV="$AOSP/vendor/qcom/opensource/display-drivers"
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$BIN/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$ROOT/rom/tools/erofs-tools-bin/dump.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
KERNEL_IMAGE=/home/kokomi/kernel_work/dist_android17_618/Image
VMLINUX=/home/kokomi/kernel_work/dist_android17_618/vmlinux
BOOT618_AVB="$ROOT/out_phase1_boot/boot_618_avb.img"
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
V14_AVB_SHA=2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279
V14_PURE_SHA=b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab
V13_MSM_SHA=c22abaf8bafdd8a7e6e5425426321e9f6915e48c33e6432861c6a09192b9e0ce
V14_MSM_SHA=048f7c02a3e78d6d1c21600484b27dfe2adc40941d2d5d239c26c494bfc365d1
V14_MSM_SIZE=4172624
V13_MSM_SIZE=4167808
V14_MSM_BUILD_ID=3aba45628ec576c81e75a730fddb0e8452d33897
V13_MSM_BUILD_ID=a9501d2294c7f1a3655f2adbbdecff58de682c3d
CUM_PATCH_SHA=d90c1e0c47b3af0bc2731b2f89f03d11ce67bd783bc2ecd81771846647129ce2
DELTA_PATCH_SHA=291c776983e956d4cf280351d9975e2e49fc164fb534f47e4322f2eab63818a2
V13_PATCH_SHA=8f99f173f8e2723204058b45ffb0824dec1fe3789c320c427fa42440cacbe165
TEST_KO_SHA=de727439216d64855ac9fd1793c606e58d55acbac6c8d65232b2bb287657632f
MEM_BUF_SHA=99c35878d385be3f665f3b984e9f9d20b917b1968385e994750466fd5505035b
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
GKI_IMAGE_SHA=563ce1109fbd7814dcba0361637168a13a3fa56450feae5eaaf01df5805916d2
BOOT618_AVB_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
VMLINUX_BUILD_ID=03e039c9cf6c8499578f49b05807dd37b0241f99
V12_NORMAL_SHA=521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0
V12_CAPTURE_SHA=3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5
V12_LIVE_SHA=365f59e95d7278d5825bb2d0a55f35a2a012c936245e4e9248ace4303244d308
V11_NORMAL_SHA=9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a
V11_CAPTURE_SHA=329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090
K90_STUBS_SHA=aa2306581045fd86dbcb2adc35e55d38916e0c8b9d3308a6ce3462329fb19cf0

test "$TMPDIR" = "/tmp/phase2c_v14_final_verify"
test "$FV" = "out_phase2_boot/phase2c_v14/evidence/final_verify"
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
  echo "Phase 2C-v14 final verification"
  echo "offline only: no device connection, no adb, no fastboot, no flashing"
  echo
  echo "## 0. build, source, patch and cleanup preconditions"
  grep -F 'Build completed successfully' "$OUT/phase2c_v14_build.log" > /dev/null
  grep -F 'Analyzed target //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers' "$OUT/phase2c_v14_build.log" > /dev/null
  grep -F 'sun_perf_msm_drm' "$OUT/phase2c_v14_build.log" > /dev/null
  BUILT_MOD="$BIN/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko"
  sha_expect "$BUILT_MOD" "$V14_MSM_SHA"
  test "$(stat -c %s "$BUILT_MOD")" -eq "$V14_MSM_SIZE"
  readelf -n "$BUILT_MOD" | grep -F "Build ID: $V14_MSM_BUILD_ID" > /dev/null
  sha_expect "$E/msm_drm.ko" "$V14_MSM_SHA"
  test "$(stat -c %s "$E/msm_drm.ko")" -eq "$V14_MSM_SIZE"
  sha_expect phase2c_v14_fix.patch "$CUM_PATCH_SHA"
  sha_expect phase2c_v14_delta_from_v13.patch "$DELTA_PATCH_SHA"
  sha_expect phase2c_v13_fix.patch "$V13_PATCH_SHA"
  test "$(grep -c '^@@' phase2c_v14_fix.patch)" -eq 12
  test "$(grep -c '^@@' phase2c_v14_delta_from_v13.patch)" -eq 11
  grep -Fq '.fop_flags          = FOP_UNSIGNED_OFFSET,' phase2c_v14_fix.patch
  grep -Fq 'mem_buf_dev' phase2c_v14_fix.patch
  grep -Fq 'CONFIG_QCOM_MEM_BUF_DEV' phase2c_v14_fix.patch
  grep -Fq 'mem_buf_dev' phase2c_v14_delta_from_v13.patch
  grep -Fq 'CONFIG_QCOM_MEM_BUF_DEV' phase2c_v14_delta_from_v13.patch
  if grep -Fq 'fop_flags' phase2c_v14_delta_from_v13.patch; then
    echo 'delta patch unexpectedly contains the v13 fops hunk' >&2
    exit 1
  fi
  sha_expect "$E/msm_drv.c.pre_v13.orig" 0aca18e606859ce0f12d72880b9c3394f3d8cb23045ca55fbb7ea6848fe77d9f
  sha_expect "$E/msm_drv.c.v14.patched" f0bb14545c598ce51d7f47c6bdd2432c36b6cd4683eee3b6f657798e45d1fd0e
  sha_expect "$E/pre_v14/msm_drv.c" c0d0d40b1e61f8315cc9e4d7e1f8dd5c7e584bab541c27918e6a8e57e026d066
  sha_expect "$E/pre_v14/msm_drv.h" 0235da5a7c4c3ac30ca86336b000ed135d784cfd58f428c62afd0be8ad3b2048
  sha_expect "$E/pre_v14/msm_smmu.c" 2de07573aca0d97df12008550e2e21148ca80d229f35fefc57c7e02515f16e54
  sha_expect "$E/pre_v14/msm_gem.c" 8ea39e02115caed541a9c0e8d75d475085224b8ce094e058535e6589eeb52b55
  sha_expect "$E/pre_v14/msm_gem_prime.c" 5cb9c731dbe8aa6a9cc9a9c0f5053dd7a645dde344af2e2a6ffbd35776c0dad8
  sha_expect "$E/pre_v14/display_driver_build.bzl" 0df4cfa1c1d79b8ed162af459b1edb8453d535ba212e22622c34594d1063b902
  sha_expect "$E/pre_v14/sun.bzl" 1bd915f7b78a5379974e860d438ed1d4cc210893bfcd418a2f0945d236525013
  cmp "$E/msm_drv.c.pre_v13.orig" "$OUT/phase2c_v13/evidence/msm_drv.c.pre_v13.orig"
  cmp "$E/pre_v14/msm_drv.c" "$OUT/phase2c_v13/evidence/msm_drv.c.v13.patched"
  sha_expect "$DRV/msm/msm_drv.h" 012a6c7d762f5fbc34af6d5df1573b6f1a3e3cd239d72783f0af3f9a0889b0a8
  sha_expect "$DRV/msm/msm_smmu.c" 1438a7ae4ebf636a6a3c605b06dbffb7657214cbd8ce0453b412bef006c1aa19
  sha_expect "$DRV/msm/msm_drv.c" f0bb14545c598ce51d7f47c6bdd2432c36b6cd4683eee3b6f657798e45d1fd0e
  sha_expect "$DRV/msm/msm_gem.c" 11c87108dce4c94e3d64853e3717e2728a3c0a210b5a2c454c9c2e72ec65eff4
  sha_expect "$DRV/msm/msm_gem_prime.c" a5f07028872f26af206fd5e0323c18adcc8c2982625370459cd4cab9236e8ddd
  sha_expect "$DRV/display_driver_build.bzl" 1bbe452d8ac66c8eca87734c4e17f1b418d1760ce14e77ee1b60cf1a6963d1ed
  sha_expect "$DRV/targets/sun.bzl" e700cd07ebe73fb998abaf7cabbb8cf4cf9838b9e56f57b20752ca3abd5c80d0
  cmp "$E/msm_drv.c.v14.patched" "$DRV/msm/msm_drv.c"
  {
    echo '=== v14 evidence source baseline ==='
    sha256sum "$E/msm_drv.c.pre_v13.orig" "$E/msm_drv.c.v14.patched" "$E/pre_v14/msm_drv.c" "$E/pre_v14/msm_drv.h" "$E/pre_v14/msm_smmu.c" "$E/pre_v14/msm_gem.c" "$E/pre_v14/msm_gem_prime.c" "$E/pre_v14/display_driver_build.bzl" "$E/pre_v14/sun.bzl"
    echo '=== current v14 display-driver source ==='
    sha256sum "$DRV/msm/msm_drv.h" "$DRV/msm/msm_smmu.c" "$DRV/msm/msm_drv.c" "$DRV/msm/msm_gem.c" "$DRV/msm/msm_gem_prime.c" "$DRV/display_driver_build.bzl" "$DRV/targets/sun.bzl"
  } > "$FV/source_hashes_v14.txt"
  cat "$FV/source_hashes_v14.txt"
  CUMTREE="$TMPDIR/patch_cumulative"
  mkdir -p "$CUMTREE/vendor/qcom/opensource/display-drivers/msm" "$CUMTREE/vendor/qcom/opensource/display-drivers/targets"
  cp "$E/msm_drv.c.pre_v13.orig" "$CUMTREE/vendor/qcom/opensource/display-drivers/msm/msm_drv.c"
  cp "$E/pre_v14/msm_drv.h" "$CUMTREE/vendor/qcom/opensource/display-drivers/msm/msm_drv.h"
  cp "$E/pre_v14/msm_smmu.c" "$CUMTREE/vendor/qcom/opensource/display-drivers/msm/msm_smmu.c"
  cp "$E/pre_v14/msm_gem.c" "$CUMTREE/vendor/qcom/opensource/display-drivers/msm/msm_gem.c"
  cp "$E/pre_v14/msm_gem_prime.c" "$CUMTREE/vendor/qcom/opensource/display-drivers/msm/msm_gem_prime.c"
  cp "$E/pre_v14/display_driver_build.bzl" "$CUMTREE/vendor/qcom/opensource/display-drivers/display_driver_build.bzl"
  cp "$E/pre_v14/sun.bzl" "$CUMTREE/vendor/qcom/opensource/display-drivers/targets/sun.bzl"
  {
    echo 'patch=phase2c_v14_fix.patch'
    echo 'baseline=pre_v13 msm_drv.c + pre_v14 other six files'
    echo 'note: the baseline already contains earlier v3/v5 display changes; this patch is cumulative over v13+v14, not over the earliest untouched upstream file set.'
    (cd "$CUMTREE" && patch -p1 --no-backup-if-mismatch < "$ROOT/phase2c_v14_fix.patch")
    echo 'result_compare_to_current_source:'
    for rel in msm/msm_drv.h msm/msm_smmu.c msm/msm_drv.c msm/msm_gem.c msm/msm_gem_prime.c display_driver_build.bzl targets/sun.bzl; do
      cmp "$CUMTREE/vendor/qcom/opensource/display-drivers/$rel" "$DRV/$rel"
      echo "match $rel"
    done
    echo 'PATCH_APPLY_CUMULATIVE=PASS'
  } > "$FV/patch_apply_cumulative_v14.txt" 2>&1
  cat "$FV/patch_apply_cumulative_v14.txt"
  DELTATREE="$TMPDIR/patch_delta"
  mkdir -p "$DELTATREE/vendor/qcom/opensource/display-drivers/msm" "$DELTATREE/vendor/qcom/opensource/display-drivers/targets"
  cp "$E/pre_v14/msm_drv.c" "$DELTATREE/vendor/qcom/opensource/display-drivers/msm/msm_drv.c"
  cp "$E/pre_v14/msm_drv.h" "$DELTATREE/vendor/qcom/opensource/display-drivers/msm/msm_drv.h"
  cp "$E/pre_v14/msm_smmu.c" "$DELTATREE/vendor/qcom/opensource/display-drivers/msm/msm_smmu.c"
  cp "$E/pre_v14/msm_gem.c" "$DELTATREE/vendor/qcom/opensource/display-drivers/msm/msm_gem.c"
  cp "$E/pre_v14/msm_gem_prime.c" "$DELTATREE/vendor/qcom/opensource/display-drivers/msm/msm_gem_prime.c"
  cp "$E/pre_v14/display_driver_build.bzl" "$DELTATREE/vendor/qcom/opensource/display-drivers/display_driver_build.bzl"
  cp "$E/pre_v14/sun.bzl" "$DELTATREE/vendor/qcom/opensource/display-drivers/targets/sun.bzl"
  {
    echo 'patch=phase2c_v14_delta_from_v13.patch'
    echo 'baseline=pre_v14 snapshots (v13 working tree)'
    (cd "$DELTATREE" && patch -p1 --no-backup-if-mismatch < "$ROOT/phase2c_v14_delta_from_v13.patch")
    echo 'result_compare_to_current_source:'
    for rel in msm/msm_drv.h msm/msm_smmu.c msm/msm_drv.c msm/msm_gem.c msm/msm_gem_prime.c display_driver_build.bzl targets/sun.bzl; do
      cmp "$DELTATREE/vendor/qcom/opensource/display-drivers/$rel" "$DRV/$rel"
      echo "match $rel"
    done
    echo 'PATCH_APPLY_DELTA_FROM_V13=PASS'
  } > "$FV/patch_apply_delta_from_v13_v14.txt" 2>&1
  cat "$FV/patch_apply_delta_from_v13_v14.txt"
  sha_expect "$AOSP/k90/stubs/BUILD.bazel" "$K90_STUBS_SHA"
  test ! -e "$AOSP/k90/stubs/drm_fop_test.c"
  if grep -R -q 'drm_fop_test' "$AOSP/k90/stubs"; then
    echo 'temporary DRM test target still present in k90/stubs' >&2
    exit 1
  fi
  sha_expect "$E/qemu_drm_fop/drm_fop_test.ko" "$TEST_KO_SHA"
  {
    echo 'TEMP_K90_TEST_TARGET_CLEANED=PASS'
    echo 'k90_stubs_BUILD_restored=yes'
    echo 'k90_stubs_drm_fop_test_c_removed=yes'
    echo 'test_module_source=test_env/qemu_618/drm_fop_test.c'
    echo 'test_module_ko=out_phase2_boot/phase2c_v14/evidence/qemu_drm_fop/drm_fop_test.ko'
    echo 'drm_fop_test_absent_from_v14_image=yes_section4'
  } > "$FV/tree_cleanup_v14.txt"
  echo "build_log_success=yes ($OUT/phase2c_v14_build.log)"
  echo "msm_drm_ko_build_output_sha256=$V14_MSM_SHA"
  echo "msm_drm_ko_build_output_size=$V14_MSM_SIZE"
  echo "msm_drm_ko_build_id=$V14_MSM_BUILD_ID"
  echo "phase2c_v14_fix.patch_sha256=$CUM_PATCH_SHA (hunks=12)"
  echo "phase2c_v14_delta_from_v13.patch_sha256=$DELTA_PATCH_SHA (hunks=11)"
  echo "phase2c_v13_fix.patch_sha256=$V13_PATCH_SHA (unchanged)"
  echo "current_source_matches_patch_results=PASS"
  cat "$FV/tree_cleanup_v14.txt"
  echo 'BUILD_SOURCE_CLEANUP_PATCH_PRECONDITIONS=PASS'
  echo
  echo "## 1. deliverable image, size, hash and AVB verification"
  {
    sha256sum "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img" "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
    stat -c '%s %n' "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img" "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
  } > "$FV/image_hashes_v14.txt"
  cat "$FV/image_hashes_v14.txt"
  sha_expect "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$V14_AVB_SHA"
  sha_expect "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img" "$V14_PURE_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v14_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img")" -eq 11390976
  sha_expect "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$V13_AVB_SHA"
  sha_expect "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img" "$V13_PURE_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v13_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img")" -eq 11390976
  cmp -n 11390976 "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
  echo 'V13_IMAGE_AND_PURE_UNCHANGED=PASS'
  rm -rf "$TMPDIR/avb_verify"
  mkdir -p "$TMPDIR/avb_verify"
  cp "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$TMPDIR/avb_verify/vendor_boot.img"
  cmp "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$TMPDIR/avb_verify/vendor_boot.img"
  "$AVBTOOL" info_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_info_final_v14.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/avb_info_final_v14.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/avb_info_final_v14.txt"
  grep -Eq '^Original image size:[[:space:]]+11390976 bytes$' "$FV/avb_info_final_v14.txt"
  grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$FV/avb_info_final_v14.txt"
  grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$FV/avb_info_final_v14.txt"
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$FV/avb_info_final_v14.txt"
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_verify_final_v14.txt" 2>&1
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/avb_verify_final_v14.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$FV/avb_verify_final_v14.txt"
  cmp -n 11390976 "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img"
  echo 'V14_AVB_PREFIX_EQUALS_PURE=PASS'
  cat "$FV/avb_info_final_v14.txt"
  cat "$FV/avb_verify_final_v14.txt"
  echo 'V14_AVB_SIZE_AND_VERIFY=PASS'
  echo
  echo "## 2. every historical vendor_boot image and vendor_dlkm preserved"
  test "$(wc -l < "$E/prior_images.sha256")" -eq 33
  test "$(grep -c 'vendor_boot_618_phase2c_v13_avb.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'phase2c_v13/vendor_boot_618_phase2c_v13.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'vendor_dlkm_618_v7.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'phase2c_v14' "$E/prior_images.sha256" || true)" -eq 0
  test "$(grep -c 'vendor_boot_618_phase2c_v14' "$E/prior_images.sha256" || true)" -eq 0
  (cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256") > "$FV/prior_images_check_v14.txt"
  cat "$FV/prior_images_check_v14.txt"
  test "$(grep -c ': OK$' "$FV/prior_images_check_v14.txt" || true)" -eq 33
  test "$(grep -c 'FAILED' "$FV/prior_images_check_v14.txt" || true)" -eq 0
  sha_expect "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$V13_AVB_SHA"
  sha_expect "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img" "$V13_PURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_avb.img" "$V12_NORMAL_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" "$V12_CAPTURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_live_avb.img" "$V12_LIVE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_avb.img" "$V11_NORMAL_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" "$V11_CAPTURE_SHA"
  sha_expect "$OUT/vendor_dlkm_618_v7.img" "$DLKM_SHA"
  test "$(stat -c %s "$OUT/vendor_dlkm_618_v7.img")" -eq 270336
  sha_expect "$KERNEL_IMAGE" "$GKI_IMAGE_SHA"
  sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
  echo 'PRIOR_IMAGES_PRESERVED=PASS'
  echo
  echo "## 3. unpack final v14, v13 reference and stock vendor_boot"
  unpack_vendor "$STOCK" "$TMPDIR/stock"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$TMPDIR/v13_ref"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$TMPDIR/v14_final"
  echo 'unpack=stock,v13_ref,v14_final'
  echo "## 4. DTB, fstab, bootconfig and mkbootimg metadata equality"
  cmp "$TMPDIR/stock/dtb" "$TMPDIR/v14_final/dtb"
  echo 'v14 DTB == stock DTB (cmp PASS)'
  cmp "$TMPDIR/v13_ref/dtb" "$TMPDIR/v14_final/dtb"
  echo 'v14 DTB == v13 DTB (cmp PASS)'
  cmp "$TMPDIR/v13_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v14_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  echo 'v14 fstab == v13 fstab (cmp PASS)'
  sha256sum "$TMPDIR/v14_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v13_ref/bootconfig" "$TMPDIR/v14_final/bootconfig"
  echo 'v14 bootconfig == v13 bootconfig (cmp PASS)'
  test "$(wc -l < "$TMPDIR/v14_final/bootconfig")" -eq 7
  test "$(tail -n1 "$TMPDIR/v14_final/bootconfig")" = 'androidboot.selinux=permissive'
  if grep -Fq 'delay_sec=95' "$TMPDIR/v14_final/bootconfig"; then
    echo 'v14 bootconfig unexpectedly contains delay_sec=95' >&2
    exit 1
  fi
  "$UNPACK" --boot_img "$OUT/vendor_boot_618_phase2c_v14_avb.img" --format=mkbootimg > "$FV/vendor_boot_mkbootimg_v14.txt" 2>&1
  "$UNPACK" --boot_img "$OUT/vendor_boot_618_phase2c_v13_avb.img" --format=mkbootimg > "$FV/vendor_boot_mkbootimg_v13.txt" 2>&1
  cat "$FV/vendor_boot_mkbootimg_v14.txt"
  cmp "$FV/vendor_boot_mkbootimg_v13.txt" "$FV/vendor_boot_mkbootimg_v14.txt"
  echo 'mkbootimg_metadata_v14_equals_v13=PASS'
  if grep -Fq 'delay_sec=95' "$FV/vendor_boot_mkbootimg_v14.txt"; then
    echo 'v14 mkbootimg metadata unexpectedly contains delay_sec=95' >&2
    exit 1
  fi
  echo 'delay_sec_95_absent=PASS'
  echo 'DTB_FSTAB_BOOTCONFIG=PASS'
  echo
  echo "## 5. exact ramdisk and module delta v13 -> v14"
  python3 - "$TMPDIR/v13_ref/ramdisk" "$TMPDIR/v14_final/ramdisk" "$V13_MSM_SHA" "$V14_MSM_SHA" "$FV/module_delta_v13_to_v14.txt" <<'PY'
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
added = sorted(set(b) - set(a))
removed = sorted(set(a) - set(b))
assert not added and not removed, (added, removed)
assert len(a) == 194 and len(b) == 194, (len(a), len(b))
assert changed == ['lib/modules/modules.dep', 'lib/modules/msm_drm.ko'], changed
assert a['lib/modules/msm_drm.ko'] == old_sha and b['lib/modules/msm_drm.ko'] == new_sha
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
assert not [x for x in os.listdir(m) if x.startswith('k90')], [x for x in os.listdir(m) if x.startswith('k90')]
for bad in ('k90_kmsg_ro.ko', 'k90_boot_dumper.ko', 'drm_fop_test.ko'):
    assert bad not in mods, bad
for mf in ('modules.load', 'modules.load.recovery', 'modules.alias', 'modules.softdep', 'modules.blocklist'):
    x = open(os.path.join(m, mf), 'rb').read()
    y = open(os.path.join(base, 'lib/modules', mf), 'rb').read()
    assert x == y, mf
load = [x.strip() for x in open(os.path.join(m, 'modules.load')) if x.strip()]
assert len(load) == 187 and len(set(load)) == 187
assert set(load) == set(mods)
assert load.index('mem_buf_dev.ko') < load.index('msm_drm.ko')
assert [x.strip() for x in open(os.path.join(m, 'modules.load.recovery')) if x.strip()] == load
old_dep = lines(os.path.join(base, 'lib/modules/modules.dep'))
new_dep = lines(os.path.join(m, 'modules.dep'))
assert len(old_dep) == 187 and len(new_dep) == 187
dep_changed = [(i + 1, x, y) for i, (x, y) in enumerate(zip(old_dep, new_dep)) if x != y]
assert len(dep_changed) == 1, dep_changed
lineno, old_line, new_line = dep_changed[0]
assert old_line == '/lib/modules/msm_drm.ko: /lib/modules/clk-qcom.ko /lib/modules/crm-v2.ko /lib/modules/pinctrl-msm.ko /lib/modules/pm8941-pwrkey.ko /lib/modules/qcom-scm.ko /lib/modules/qcom_iommu_util.ko', old_line
assert new_line == '/lib/modules/msm_drm.ko: /lib/modules/clk-qcom.ko /lib/modules/crm-v2.ko /lib/modules/mem_buf_dev.ko /lib/modules/pinctrl-msm.ko /lib/modules/pm8941-pwrkey.ko /lib/modules/qcom-scm.ko /lib/modules/qcom_iommu_util.ko', new_line
deps = [x.strip() for x in open(os.path.join(m, 'modules.dep')) if x.strip()]
assert len(deps) == 187
for line in deps:
    lhs, rhs = line.split(':', 1)
    assert os.path.basename(lhs) in mods
    for d in rhs.split():
        assert os.path.basename(d) in mods
assert a['first_stage_ramdisk/fstab.qcom'] == b['first_stage_ramdisk/fstab.qcom']
unchanged = sum(1 for k in a if k not in changed and a[k] == b[k])
assert unchanged == 192, unchanged
assert all(a['lib/modules/' + x] == b['lib/modules/' + x] for x in mods if x != 'msm_drm.ko')
with open(report, 'w') as f:
    print('ramdisk_files=194', file=f)
    print('changed_files=2', file=f)
    print('changed=lib/modules/msm_drm.ko', file=f)
    print('changed=lib/modules/modules.dep', file=f)
    print('old_msm_drm_sha256=' + old_sha, file=f)
    print('new_msm_drm_sha256=' + new_sha, file=f)
    print('module_count=187', file=f)
    print('modules_load_lines=187', file=f)
    print('modules_load_recovery_lines=187', file=f)
    print('modules_dep_lines=187', file=f)
    print('modules_dep_diff_lines=1', file=f)
    print('modules_dep_diff_line=' + str(lineno), file=f)
    print('modules_dep_old_line=' + old_line, file=f)
    print('modules_dep_new_line=' + new_line, file=f)
    print('modules_dep_added_dep=/lib/modules/mem_buf_dev.ko', file=f)
    print('modules_load_order_mem_buf_before_msm_drm=PASS', file=f)
    print('modules_load_recovery_equals_load=PASS', file=f)
    print('modules_alias_unchanged=PASS', file=f)
    print('modules_softdep_unchanged=PASS', file=f)
    print('modules_blocklist_unchanged=PASS', file=f)
    print('other_186_modules_unchanged=PASS', file=f)
    print('other_192_files_unchanged=PASS', file=f)
    print('fstab_unchanged=PASS', file=f)
    print('k90_present=0', file=f)
    print('drm_fop_test_present=0', file=f)
    print('MODULE_DELTA_V13_TO_V14=PASS', file=f)
print(open(report).read(), end='')
PY
  echo
  echo "## 6. msm_drm metadata, Build ID, nm -u diff and fops flag"
  V14_MOD="$TMPDIR/v14_final/ramdisk/lib/modules/msm_drm.ko"
  V13_MOD="$TMPDIR/v13_ref/ramdisk/lib/modules/msm_drm.ko"
  {
    echo '=== msm_drm.ko v14 (final image) ==='
    readelf -p .modinfo "$V14_MOD"
    echo
    echo '=== msm_drm.ko v13 (reference) ==='
    readelf -p .modinfo "$V13_MOD"
    echo
    echo '=== Build IDs ==='
    echo -n 'v14 '
    readelf -n "$V14_MOD" | grep 'Build ID'
    echo -n 'v13 '
    readelf -n "$V13_MOD" | grep 'Build ID'
    echo
    echo '=== sizes ==='
    stat -c '%s %n' "$V14_MOD" "$V13_MOD"
  } > "$FV/modinfo_v14.txt"
  cat "$FV/modinfo_v14.txt"
  readelf -n "$V14_MOD" | grep -F "Build ID: $V14_MSM_BUILD_ID" > /dev/null
  readelf -n "$V13_MOD" | grep -F "Build ID: $V13_MSM_BUILD_ID" > /dev/null
  test "$(stat -c %s "$V14_MOD")" -eq "$V14_MSM_SIZE"
  test "$(stat -c %s "$V13_MOD")" -eq "$V13_MSM_SIZE"
  grep -F 'depends=qcom-scm,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' "$FV/modinfo_v14.txt" > /dev/null
  grep -F 'depends=qcom-scm,pinctrl-msm,clk-qcom,crm-v2,qcom_iommu_util,pm8941-pwrkey' "$FV/modinfo_v14.txt" > /dev/null
  test "$(grep -c 'vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64' "$FV/modinfo_v14.txt")" -eq 2
  grep -F 'name=msm_drm' "$FV/modinfo_v14.txt" > /dev/null
  echo 'msm_drm_modinfo_depends_includes_mem_buf_dev=PASS'
  nm -u "$V13_MOD" | awk '{print $NF}' | LC_ALL=C sort > "$TMPDIR/v13_undef.txt"
  nm -u "$V14_MOD" | awk '{print $NF}' | LC_ALL=C sort > "$TMPDIR/v14_undef.txt"
  diff "$TMPDIR/v13_undef.txt" "$TMPDIR/v14_undef.txt" > "$FV/undefined_symbols_diff_v14.txt" || true
  cat "$FV/undefined_symbols_diff_v14.txt"
  test "$(grep -c '^> ' "$FV/undefined_symbols_diff_v14.txt" || true)" -eq 1
  test "$(grep -c '^< ' "$FV/undefined_symbols_diff_v14.txt" || true)" -eq 0
  grep -Fq '> mem_buf_dma_buf_copy_vmperm' "$FV/undefined_symbols_diff_v14.txt"
  echo 'nm_undefined_diff_only_mem_buf_symbol=PASS'
  nm -g "$TMPDIR/v14_final/ramdisk/lib/modules/mem_buf_dev.ko" | grep -F ' T mem_buf_dma_buf_copy_vmperm' | tee "$FV/mem_buf_dev_export_v14.txt"
  echo 'mem_buf_dev_exports_mem_buf_dma_buf_copy_vmperm=PASS'
  python3 - "$V14_MOD" "$V13_MOD" "$FV/fops_check_v14.txt" <<'PY'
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
    shoff = struct.unpack_from('<Q', data, 0x28)[0]
    shent = struct.unpack_from('<H', data, 0x3a)[0]
    shnum = struct.unpack_from('<H', data, 0x3c)[0]
    shstr = struct.unpack_from('<H', data, 0x3e)[0]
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
na, nb = fop_flags(new)
oa, ob = fop_flags(old)
with open(report, 'w') as f:
    print('new_fops_offset=0x%x new_fop_flags=0x%02x new_bit5=%d' % (na, nb, (nb >> 5) & 1), file=f)
    print('old_fops_offset=0x%x old_fop_flags=0x%02x old_bit5=%d' % (oa, ob, (ob >> 5) & 1), file=f)
    print('MSM_DRM_FOP_UNSIGNED_OFFSET=%s' % ('PASS' if (na, nb, oa, ob) == (0x59328, 0x20, 0x59290, 0x20) else 'FAIL'), file=f)
print(open(report).read(), end='')
assert (na, nb, oa, ob) == (0x59328, 0x20, 0x59290, 0x20)
PY
  echo 'MSM_DRM_METADATA_AND_FOPS=PASS'
  echo
  echo "## 7. 6.18 vmlinux drm_open_helper fop check (disassembly)"
  {
    echo '=== kernel identity ==='
    sha256sum "$KERNEL_IMAGE" "$VMLINUX"
    readelf -n "$VMLINUX" | grep 'Build ID'
    echo "GKI_Image_sha256=$GKI_IMAGE_SHA"
    echo "boot_618_avb_sha256=$BOOT618_AVB_SHA"
  } > "$FV/kernel_identity_v14.txt"
  cat "$FV/kernel_identity_v14.txt"
  sha_expect "$KERNEL_IMAGE" "$GKI_IMAGE_SHA"
  readelf -n "$VMLINUX" | grep -F "Build ID: $VMLINUX_BUILD_ID" > /dev/null
  aarch64-linux-gnu-objdump -d --start-address=0xffffffc080c537b0 --stop-address=0xffffffc080c538f4 "$VMLINUX" > "$FV/vmlinux_drm_open_helper_disasm_v14.txt"
  sha256sum "$FV/vmlinux_drm_open_helper_disasm_v14.txt"
  cmp "$FV/vmlinux_drm_open_helper_disasm_v14.txt" "$OUT/phase2c_v13/evidence/vmlinux_drm_open_helper_disasm.txt"
  echo 'v14_vmlinux_disasm_equals_v13_evidence (cmp PASS)'
  grep -E 'ldrb[[:space:]]+w8, .x8, #8.' "$FV/vmlinux_drm_open_helper_disasm_v14.txt" > /dev/null
  grep -E 'tbz[[:space:]]+w8, #5' "$FV/vmlinux_drm_open_helper_disasm_v14.txt" > /dev/null
  grep -E 'brk[[:space:]]+#0x800' "$FV/vmlinux_drm_open_helper_disasm_v14.txt" > /dev/null
  grep -E 'mov[[:space:]]+w0, #0xffffffea' "$FV/vmlinux_drm_open_helper_disasm_v14.txt" > /dev/null
  grep -F 'drm_open_helper' "$FV/vmlinux_drm_open_helper_disasm_v14.txt" > /dev/null
  grep -E 'ldrb[[:space:]]+w8, .x8, #8.|tbz[[:space:]]+w8, #5|brk[[:space:]]+#0x800|mov[[:space:]]+w0, #0xffffffea' "$FV/vmlinux_drm_open_helper_disasm_v14.txt"
  echo 'KERNEL_FOP_CHECK_DISASSEMBLY=PASS'
  echo
  echo "## 8. vendor_dlkm v7 unchanged and content check"
  sha_expect "$OUT/vendor_dlkm_618_v7.img" "$DLKM_SHA"
  rm -rf "$TMPDIR/vendor_dlkm"
  "$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$FV/vendor_dlkm_extract_v14.log" 2>&1
  test ! -s "$FV/vendor_dlkm_extract_v14.log"
  echo 'fsck_vendor_dlkm=PASS'
  python3 "$OUT/scripts/erofs_selinux_check.py" --image "$OUT/vendor_dlkm_618_v7.img" --dump "$DUMP" --expected-label u:object_r:vendor_file:s0 /lib/modules/k90_dlkm_ready.ko /lib/modules/qcom_q6v5_pas.ko /lib/modules/goodix_core.ko /lib/modules/modules.load /lib/modules/modules.dep /lib/modules/modules.alias /lib/modules/modules.softdep | tee "$FV/vendor_dlkm_selinux_v14.txt"
  grep -Fq 'EROFS_SELINUX_XATTR=PASS' "$FV/vendor_dlkm_selinux_v14.txt"
  python3 - "$TMPDIR/vendor_dlkm/lib/modules" <<'PY'
import hashlib, os, sys
root = sys.argv[1]
expected = {'k90_dlkm_ready.ko': 'dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab', 'qcom_q6v5_pas.ko': 'c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41', 'goodix_core.ko': '2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c'}
files = sorted(f for f in os.listdir(root) if f.endswith('.ko'))
assert files == sorted(expected), files
for f, h in expected.items():
    assert hashlib.sha256(open(os.path.join(root, f), 'rb').read()).hexdigest() == h, f
print('VENDOR_DLKM_CONTENT=PASS')
PY
  echo 'VENDOR_DLKM_UNCHANGED=PASS'
  echo
  echo "## 9. module closure evidence: standalone 187 and merged 190"
  echo 'note: phase1 TSV is the historical module list; its msm_drm hash column is stale. closure recomputes artifact hashes and the final-set check below compares against the v14 image payload.'
  {
    sha256sum "$E/phase1_v14_normal.tsv" "$E/empty_phase2.tsv" "$E/standalone_extra.tsv" "$E/merged_extra.tsv"
  } > "$FV/closure_inputs_v14.txt"
  cat "$FV/closure_inputs_v14.txt"
  cmp "$E/phase1_v14_normal.tsv" "$OUT/phase2c_v13/evidence/phase1_v13_normal.tsv"
  cmp "$E/standalone_extra.tsv" "$OUT/phase2c_v13/evidence/standalone_extra.tsv"
  cmp "$E/merged_extra.tsv" "$OUT/phase2c_v13/evidence/merged_extra.tsv"
  cmp "$E/empty_phase2.tsv" "$OUT/phase2c_v13/evidence/empty_phase2.tsv"
  cat "$E/standalone_closure_v14.log"
  python3 - "$E/standalone_closure_v14/evidence/summary.json" 187 "$TMPDIR/v14_final/ramdisk/lib/modules" "" "$V14_MSM_SHA" "$FV/closure_standalone_187_check_v14.txt" <<'PY'
import hashlib, json, os, sys
summary_path, total_s, payload_dir, dlkm_dir, expected_msm, report = sys.argv[1:7]
TAB = chr(9)
total = int(total_s)
j = json.load(open(summary_path))
assert j['module_counts']['total'] == total, j['module_counts']
assert len(j['load_order']) == total
assert j['unresolved_count'] == 0 and not j['unresolved']
assert j['crc_mismatch_count'] == 0 and not j['crc_mismatches']
assert not j['bad_vermagic']
assert j['undef_without_version_count'] == 0
assert j['duplicate_exports_count'] == 0
def hs(d):
    return {f: hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload = hs(payload_dir)
expected = dict(payload)
if dlkm_dir:
    dl = hs(dlkm_dir)
    assert len(dl) == 3, len(dl)
    expected.update(dl)
assert len(expected) == total, len(expected)
rows = open(os.path.join(os.path.dirname(summary_path), 'final_modules.tsv')).read().splitlines()[1:]
closed = {r.split(TAB)[0]: r.split(TAB)[4] for r in rows}
assert closed == expected, (set(closed) ^ set(expected), [k for k in closed if k in expected and closed[k] != expected[k]])
assert closed['msm_drm.ko'] == expected_msm, closed['msm_drm.ko']
assert 'mem_buf_dev.ko' in closed
assert j['load_order'].index('mem_buf_dev.ko') < j['load_order'].index('msm_drm.ko')
with open(report, 'w') as f:
    print('total=' + str(total), file=f)
    print('UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0', file=f)
    print('msm_drm_sha256=' + closed['msm_drm.ko'], file=f)
    print('mem_buf_dev_sha256=' + closed['mem_buf_dev.ko'], file=f)
    print('final_set_equals_vendor_boot_payload=PASS', file=f)
    print('load_order_mem_buf_before_msm_drm=PASS', file=f)
print(open(report).read(), end='')
PY
  echo 'CLOSURE_STANDALONE_187=PASS'
  cat "$E/merged_closure_v14.log"
  python3 - "$E/merged_closure_v14/evidence/summary.json" 190 "$TMPDIR/v14_final/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$V14_MSM_SHA" "$FV/closure_merged_190_check_v14.txt" <<'PY'
import hashlib, json, os, sys
summary_path, total_s, payload_dir, dlkm_dir, expected_msm, report = sys.argv[1:7]
TAB = chr(9)
total = int(total_s)
j = json.load(open(summary_path))
assert j['module_counts']['total'] == total, j['module_counts']
assert len(j['load_order']) == total
assert j['unresolved_count'] == 0 and not j['unresolved']
assert j['crc_mismatch_count'] == 0 and not j['crc_mismatches']
assert not j['bad_vermagic']
assert j['undef_without_version_count'] == 0
assert j['duplicate_exports_count'] == 0
def hs(d):
    return {f: hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload = hs(payload_dir)
expected = dict(payload)
if dlkm_dir:
    dl = hs(dlkm_dir)
    assert len(dl) == 3, len(dl)
    expected.update(dl)
assert len(expected) == total, len(expected)
rows = open(os.path.join(os.path.dirname(summary_path), 'final_modules.tsv')).read().splitlines()[1:]
closed = {r.split(TAB)[0]: r.split(TAB)[4] for r in rows}
assert closed == expected, (set(closed) ^ set(expected), [k for k in closed if k in expected and closed[k] != expected[k]])
assert closed['msm_drm.ko'] == expected_msm, closed['msm_drm.ko']
assert 'mem_buf_dev.ko' in closed
assert j['load_order'].index('mem_buf_dev.ko') < j['load_order'].index('msm_drm.ko')
with open(report, 'w') as f:
    print('total=' + str(total), file=f)
    print('UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0', file=f)
    print('msm_drm_sha256=' + closed['msm_drm.ko'], file=f)
    print('mem_buf_dev_sha256=' + closed['mem_buf_dev.ko'], file=f)
    print('final_set_equals_vendor_boot_payload_plus_vendor_dlkm=PASS', file=f)
    print('load_order_mem_buf_before_msm_drm=PASS', file=f)
print(open(report).read(), end='')
PY
  echo 'CLOSURE_MERGED_190=PASS'
  echo
  echo "## 10. QEMU 187 smoke and targeted DRM fops evidence"
  test -f "$E/qemu_phase2c_v14_187.run.txt"
  test -f "$E/qemu_phase2c_v14_187.log"
  grep -F 'Smoke completed : True' "$E/qemu_phase2c_v14_187.run.txt" > /dev/null
  grep -Eq '^Modules PASS[[:space:]]*: 187$' "$E/qemu_phase2c_v14_187.run.txt"
  grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$E/qemu_phase2c_v14_187.run.txt"
  grep -Eq '^Kernel findings[[:space:]]*: 0$' "$E/qemu_phase2c_v14_187.run.txt"
  grep -F 'VERDICT: PASS' "$E/qemu_phase2c_v14_187.run.txt" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v14_187.log" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/mem_buf_dev.ko' "$E/qemu_phase2c_v14_187.log" > /dev/null
  grep -F '[SMOKE_DONE] pass=187 fail=0' "$E/qemu_phase2c_v14_187.log" > /dev/null
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_phase2c_v14_187.log" || true)" -eq 187
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_phase2c_v14_187.log" || true)" -eq 0
  test -f "$E/qemu_drm_fop_v14.run.txt"
  test -f "$E/qemu_drm_fop/qemu_drm_fop_summary.txt"
  grep -F 'QEMU_DRM_FOP_TEST=PASS' "$E/qemu_drm_fop_v14.run.txt" > /dev/null
  grep -F 'QEMU_DRM_FOP_TEST qemu_rc=0 expected_normal_modules=187' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'normal_module_pass=187 normal_module_fail=0' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'scan_by_name PASS' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'card0 open PASS' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'card1 open FAIL errno=22' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'expected_warn_count=1' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'drm_open_helper+0x13c/0x158' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'VERDICT: PASS' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_drm_fop/qemu_drm_fop_test.log" || true)" -eq 187
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_drm_fop/qemu_drm_fop_test.log" || true)" -eq 0
  grep -F '[DRM_FOP_TEST] PASS good open + VERSION + GET_UNIQUE; bad open EINVAL' "$E/qemu_drm_fop/qemu_drm_fop_test.log" > /dev/null
  grep -F '[DRM_FOP_TEST] test_rc=0' "$E/qemu_drm_fop/qemu_drm_fop_test.log" > /dev/null
  test "$(grep -c -F 'drivers/gpu/drm/drm_file.c:329' "$E/qemu_drm_fop/qemu_drm_fop_test.log" || true)" -eq 1
  rm -rf "$TMPDIR/drm_initramfs"
  mkdir -p "$TMPDIR/drm_initramfs"
  (cd "$TMPDIR/drm_initramfs" && zcat "$ROOT/$E/qemu_drm_fop/initramfs_drm_fop.cpio.gz" | cpio -idmu --quiet)
  sha_expect "$TMPDIR/drm_initramfs/modules/msm_drm.ko" "$V14_MSM_SHA"
  sha_expect "$TMPDIR/drm_initramfs/modules/mem_buf_dev.ko" "$MEM_BUF_SHA"
  sha_expect "$TMPDIR/drm_initramfs/modules/drm_fop_test.ko" "$TEST_KO_SHA"
  test "$(find "$TMPDIR/drm_initramfs/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 188
  if [ -f "test_env/qemu_618/out/initramfs_smoke.cpio.gz" ]; then
    rm -rf "$TMPDIR/smoke_initramfs"
    mkdir -p "$TMPDIR/smoke_initramfs"
    (cd "$TMPDIR/smoke_initramfs" && zcat "$ROOT/test_env/qemu_618/out/initramfs_smoke.cpio.gz" | cpio -idmu --quiet)
    sha_expect "$TMPDIR/smoke_initramfs/modules/msm_drm.ko" "$V14_MSM_SHA"
    sha_expect "$TMPDIR/smoke_initramfs/modules/mem_buf_dev.ko" "$MEM_BUF_SHA"
    test "$(find "$TMPDIR/smoke_initramfs/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
    echo 'smoke_initramfs_current_v14=PASS'
  else
    echo 'smoke_initramfs_current_v14=SKIPPED_NOT_PRESENT'
  fi
  {
    echo '=== QEMU 187 smoke run ==='
    cat "$E/qemu_phase2c_v14_187.run.txt"
    echo '=== QEMU 187 smoke key log lines ==='
    grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v14_187.log"
    grep -F '[SMOKE_MOD] PASS /modules/mem_buf_dev.ko' "$E/qemu_phase2c_v14_187.log"
    grep -F '[SMOKE_DONE] pass=187 fail=0' "$E/qemu_phase2c_v14_187.log"
    echo '=== QEMU DRM fops summary ==='
    cat "$E/qemu_drm_fop/qemu_drm_fop_summary.txt"
    echo '=== QEMU DRM initramfs module hashes ==='
    sha256sum "$TMPDIR/drm_initramfs/modules/msm_drm.ko" "$TMPDIR/drm_initramfs/modules/mem_buf_dev.ko" "$TMPDIR/drm_initramfs/modules/drm_fop_test.ko"
    echo 'existing_qemu_evidence_verified=PASS'
  } > "$FV/qemu_evidence_check_v14.txt"
  cat "$FV/qemu_evidence_check_v14.txt"
  echo 'QEMU_187_SMOKE=PASS'
  echo 'QEMU_DRM_FOP_REGRESSION=PASS'
  echo 'note: the targeted DRM test intentionally registers a bad fops device and therefore triggers exactly one drm_file.c:329 WARN; the normal 187 modules still pass and the parser reports Kernel findings: 0 because WARN is not a fatal finding.'
  echo 'note: the QEMU evidence was produced by the root-agent v14 run; this final verification verified the existing run/log/summary/initramfs and did not launch a second QEMU.'
  echo
  echo "## 11. final hashes and evidence listing"
  {
    sha256sum "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img" "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
    sha256sum phase2c_v14_fix.patch phase2c_v14_delta_from_v13.patch
    sha256sum "$E/msm_drm.ko" "$E/qemu_drm_fop/drm_fop_test.ko" "$E/qemu_phase2c_v14_187.run.txt" "$E/qemu_phase2c_v14_187.log" "$E/qemu_drm_fop_v14.run.txt" "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" "$E/qemu_drm_fop/qemu_drm_fop_test.log" "$E/qemu_drm_fop/initramfs_drm_fop.cpio.gz"
    sha256sum "$E/standalone_closure_v14/evidence/summary.json" "$E/standalone_closure_v14/evidence/final_modules.tsv" "$E/merged_closure_v14/evidence/summary.json" "$E/merged_closure_v14/evidence/final_modules.tsv"
    sha256sum "$FV/source_hashes_v14.txt" "$FV/patch_apply_cumulative_v14.txt" "$FV/patch_apply_delta_from_v13_v14.txt" "$FV/module_delta_v13_to_v14.txt" "$FV/modinfo_v14.txt" "$FV/fops_check_v14.txt" "$FV/undefined_symbols_diff_v14.txt" "$FV/mem_buf_dev_export_v14.txt" "$FV/vmlinux_drm_open_helper_disasm_v14.txt" "$FV/vendor_dlkm_selinux_v14.txt" "$FV/kernel_identity_v14.txt" "$FV/closure_standalone_187_check_v14.txt" "$FV/closure_merged_190_check_v14.txt" "$FV/qemu_evidence_check_v14.txt" "$FV/prior_images_check_v14.txt" "$FV/image_hashes_v14.txt" "$FV/avb_info_final_v14.txt" "$FV/avb_verify_final_v14.txt" "$FV/vendor_boot_mkbootimg_v14.txt" "$FV/vendor_boot_mkbootimg_v13.txt" "$FV/tree_cleanup_v14.txt" "$FV/vendor_dlkm_extract_v14.log"
  } > "$FV/final_hashes_v14.txt"
  cat "$FV/final_hashes_v14.txt"
  echo '=== new final verification evidence files ==='
  find "$FV" -type f -print | sort
  echo
  echo 'NOTES:'
  echo '- offline only: no device connection, no adb, no fastboot, no flashing.'
  echo '- no real-device SMMU / first-frame test was performed; QEMU smoke and the targeted DRM fops regression are synthetic/offline.'
  echo '- modules.dep was intentionally updated by exactly one line to add /lib/modules/mem_buf_dev.ko to the msm_drm line; msm_drm .modinfo depends adds mem_buf_dev.'
  echo '- the cumulative v14 patch was verified against the pre-v13 working baseline, which already contains earlier v3/v5 display changes; the patch contains the v13 fops hunk plus the v14 changes. If a cumulative patch from the earliest untouched 6.18 display source is required, the earlier v3/v5 hunks are not included.'
  echo '- the v14 QEMU smoke and targeted DRM fops evidence were produced by the root agent; this script verified the existing logs and initramfs contents and did not launch a second QEMU.'
  echo '- v13 and earlier images/evidence were treated as read-only; the prior image manifest was verified.'
  echo "- The user's complete v14 acceptance/packaging requirements were not provided yet; this verification covers the lead-provided v14 checklist."
  echo 'PHASE2C_FINAL_VERIFICATION_V14=PASS'
} > "$TMP" 2>&1
cp "$TMP" "$E/final_verification_phase2c_v14.txt"
cp "$TMP" "$ROOT/final_verification_phase2c_v14.txt"
chmod 644 "$E/final_verification_phase2c_v14.txt" "$ROOT/final_verification_phase2c_v14.txt"
echo "wrote $E/final_verification_phase2c_v14.txt and $ROOT/final_verification_phase2c_v14.txt"
