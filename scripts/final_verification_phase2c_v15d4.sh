#!/usr/bin/env bash
# Phase 2C-v15d4 offline final verification. No device access.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v15d4/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v15d4_final_verify
TMP="$TMPDIR/final_verification_phase2c_v15d4.txt"
AOSP=/home/kokomi/kernel_work/android17-6.18
DRV="$AOSP/vendor/qcom/opensource/display-drivers"
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$BIN/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
NEW_MSM_SHA=eed3a9e8aa89b5ee8752215c5a26a663cde26eabefdcbef48602088cb97a9a30
OLD_MSM_SHA=904a2cfe5958c9dfd85ca50565effde85ad26eff2a3ca23caa4b506e082a5c43
QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
V15D4_AVB_SHA=295869009fb9670b16d897ae1fa2822cf447efbf1f635d970d5797c3648df81c
V15D4_PURE_SHA=4c369a20b8b0b17474e92a30e9b12af19588a7f2b0b48efbc551148dce7733dc
V15D3_AVB_SHA=11c90f4261f1224828276472a94ada00f23782e28e196bc04afa0a3e01bd4786
V15D3_PURE_SHA=7c71645a8cfc657a31de0a3f74d18df963ffbb779cc76713560009b491f66c42
V15D3_FINAL_SHA=0a0da0d4c97b079a8e3ac6b7947ed0f44c593ec2e91bf3a5b079107f49735e6f
V15D3_REPORT_SHA=6911ed64530588f3159a94b237677c391089f65a111c04f25e70f5d53fc1169d
V15D3_PATCH_SHA=3a8f93e9c010e26df0e6134ecd4c1ec76ebd62349c3b5f8c9ad9f4ebcf4e5bc6
V15D3_PRE_CESTA_SHA=825fbccf9e73217cf14e495b4513a528b60a4506b2eb19217786bec6c8039501
V15D3_CESTA_SHA=edac684fcbfa872648bdebbf78ab1ec6dffdffa8104c9093f7ca63b5f2b523b5
V15D3_CESTA_H_SHA=0d74efd59fc41f5005cd0b5f128ca13fcd8a38cd493fff9c1e5b7d96d894e115
V15D4_CESTA_SHA=35c834e5fee6ba95c2a56660d8bd76a83d19876cb2d87cfcd30a447597a96258
V15D4_CESTA_H_SHA=dd9c1519095ac0bd77dfac61bd92b605b9c75497e8acfc37d7cf695e56baea61
V15D4_PATCH_SHA=d9e5cd95a968267e1202e154e80b98363707ec53a0ce57d2ed11914907cc10f5
V15D2_AVB_SHA=6bfd793ad75bf58741086b7de5572b4efcdecc979fdb67a1b10a487e1fc6f5e2
V15D2_PURE_SHA=debbc31dbf1584176cbeca92526e8bdd29632c9144470a7cca95a3f4c99a3146
V15D2_FINAL_SHA=10832d7c8e373cf81479118954d4b0f790b339edf97090bda2b2bad5de603e22
V15D2_REPORT_SHA=2ed4fe42abbd4d1a7eeb57dba590ce79ae2ea458a95c8ab8abcaabf2468972a1
V15D2_PATCH_SHA=d6f58df655c29a94680b2c6954f51f7a7a58f1580c88f697e5b8a58d4dc1f63c
V15D2_ANALYSIS_SHA=6573d7d817bde314674bf4359e17d19ba97bc73063422d6ad83c097a2835789c
V15D2_RAWD_SHA=53063bab30daf7d284859ef759643ba141163e503ab257856d093fba1305058c
V15D2_KVA_SHA=6164d891d5114d5dd191aa24b229bab63ecef4e0a4d6efbe0c4a629d284abc34
V15D2_STR_SHA=c9f70f8b27d5161020d0813cf482ac0c8d6e7c8508b7e7cf82e353b7cb1e63b4
V14_SRC_DRV_SHA=f0bb14545c598ce51d7f47c6bdd2432c36b6cd4683eee3b6f657798e45d1fd0e
V14_SRC_SMMU_SHA=1438a7ae4ebf636a6a3c605b06dbffb7657214cbd8ce0453b412bef006c1aa19
QCOM_SRC_SHA=759c7f1edba61f85394cf682cc181b0c92f80c59323e730e8fe9e6dd73b464b3
PATCH_SHA=$(sha256sum phase2c_v15d4_delta_from_v15d3.patch | awk '{print $1}')
test "$TMPDIR" = "/tmp/phase2c_v15d4_final_verify"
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
  echo 'Phase 2C-v15d4 GDSC read-only snapshot diagnostic final verification'
  echo 'offline only: no device connection, no adb, no fastboot, no flashing'
  echo
  echo '## 0. display-only build and v15D3 source delta'
  grep -F 'Analyzed target //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers' "$OUT/phase2c_v15d4_build.log" > /dev/null
  grep -F 'Build completed successfully' "$OUT/phase2c_v15d4_build.log" > /dev/null
  grep -F 'action cache hit' "$OUT/phase2c_v15d4_build.log" > /dev/null
  cat "$E/build_command_v15d4.txt"
  sha_expect "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" "$NEW_MSM_SHA"
  test "$(stat -c %s "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko")" -eq 4183016
  readelf -n "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" | grep -F 'Build ID: 638ad56730319c832ab9da73a39748cdd28b5a50' > /dev/null
  sha_expect "$AOSP/bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko" "$QCOM_SHA"
  sha_expect "$E/pre_v15d4/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$V15D3_CESTA_SHA"
  sha_expect "$E/pre_v15d4/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h" "$V15D3_CESTA_H_SHA"
  sha_expect "$DRV/msm/sde_cesta.c" "$V15D4_CESTA_SHA"
  sha_expect "$DRV/msm/sde_cesta.h" "$V15D4_CESTA_H_SHA"
  sha_expect phase2c_v15d4_delta_from_v15d3.patch "$V15D4_PATCH_SHA"
  test "$(grep -c '^--- a/' phase2c_v15d4_delta_from_v15d3.patch)" -eq 2
  test "$(grep -c '^+++ b/' phase2c_v15d4_delta_from_v15d3.patch)" -eq 2
  grep -Fq -- '--- a/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c' phase2c_v15d4_delta_from_v15d3.patch
  grep -Fq -- '+++ b/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c' phase2c_v15d4_delta_from_v15d3.patch
  grep -Fq -- '--- a/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h' phase2c_v15d4_delta_from_v15d3.patch
  grep -Fq -- '+++ b/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h' phase2c_v15d4_delta_from_v15d3.patch
  test "$(grep -c '^@@' phase2c_v15d4_delta_from_v15d3.patch)" -eq 8
  TMPPATCH="$TMPDIR/patch_delta"
  mkdir -p "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm"
  cp "$E/pre_v15d4/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c"
  cp "$E/pre_v15d4/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h" "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h"
  (cd "$TMPPATCH" && patch -p1 --no-backup-if-mismatch < "$ROOT/phase2c_v15d4_delta_from_v15d3.patch") > "$FV/patch_apply_v15d4.txt" 2>&1
  cmp "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$DRV/msm/sde_cesta.c"
  cmp "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h" "$DRV/msm/sde_cesta.h"
  cat "$FV/patch_apply_v15d4.txt"
  echo 'PATCH_APPLY_TO_V15D3=PASS'
  echo 'SOURCE_CHANGE_SCOPE=only vendor/qcom/opensource/display-drivers/msm/sde_cesta.c and sde_cesta.h; 2 files, 8 hunks'
  echo 'GDSC_SNAPSHOT_HELPER_READ_ONLY=yes; dss_reg_r only, no dss_reg_w/writel/regmap_write'
  if sed -n '934,963p' "$DRV/msm/sde_cesta.c" | grep -Eq 'dss_reg_w|writel|wmb|regmap_write'; then
    echo 'snapshot helper unexpectedly contains a write' >&2; exit 1
  fi
  grep -F 'cesta->gdsc_io.base = devm_ioremap(dev, SDE_CESTA_DISP_CC_GDSC_BASE,' "$DRV/msm/sde_cesta.c" > /dev/null
  grep -F '#define SDE_CESTA_DISP_CC_GDSC_BASE' "$DRV/msm/sde_cesta.c" | grep -F '0xAF09000' > /dev/null
  grep -F '#define SDE_CESTA_DISP_CC_GDSC_LEN' "$DRV/msm/sde_cesta.c" | grep -F '0x1000' > /dev/null
  if grep -Fq 'msm_dss_iounmap(&cesta->gdsc_io)' "$DRV/msm/sde_cesta.c"; then
    echo 'gdsc_io unexpectedly has an explicit unmap despite devm ownership' >&2; exit 1
  fi
  if sed -n '1363,1375p' "$DRV/msm/sde_cesta.c" | grep -Fq 'goto fail'; then
    echo 'gdsc mapping failure unexpectedly becomes fatal' >&2; exit 1
  fi
  echo 'GDSC_MAPPING=devm_ioremap 0xaf09000 length 0x1000 (4KiB page); devres-managed, automatically released on remove/probe failure; mapping failure non-fatal'
  echo 'GDSC_MAPPING_NOT_WRITE_PROTECTED_NOTE=Linux devm_ioremap is a normal MMIO mapping; readonly here means the diagnostic performs reads only and never writes'
  grep -F 'clk_ret = msm_dss_enable_clk(mp->clk_config, mp->num_clk, false);' "$DRV/msm/sde_cesta.c" > /dev/null
  if grep -Fq 'if (clk_ret)' "$DRV/msm/sde_cesta.c"; then echo 'clk_ret unexpectedly controls flow' >&2; exit 1; fi
  grep -F 'usleep_range(500, 510);' "$DRV/msm/sde_cesta.c" > /dev/null
  grep -F 'udelay(50);' "$DRV/msm/sde_cesta.c" > /dev/null
  test "$(grep -Fc 'trial_status[10]' "$DRV/msm/sde_cesta.c")" -eq 1
  if grep -E '^\+' phase2c_v15d4_delta_from_v15d3.patch | grep -E 'dss_reg_w|writel|regmap_write|timeout|panic|if \(clk_ret\)|goto '; then
    echo 'patch unexpectedly adds a write/timeout/panic/control-flow line' >&2; exit 1
  fi
  echo 'CONTROL_FLOW_TIMEOUT_PANIC_POLICY=UNCHANGED; existing 10x50us trial and return paths preserved'
  echo 'PATCH_SHA256='"$PATCH_SHA"
  echo
  echo '## 1. GDSC mapping, snapshot code, exact output string and register semantics'
  nl -ba "$DRV/msm/sde_cesta.c" | sed -n '47,65p;934,963p;1008,1035p;1363,1375p' > "$FV/cesta_gdsc_source_v15d4.txt"
  nl -ba "$DRV/msm/sde_cesta.h" | sed -n '205,242p' >> "$FV/cesta_gdsc_source_v15d4.txt"
  cat "$FV/cesta_gdsc_source_v15d4.txt"
  echo 'GDSC_ABSOLUTE_ADDRESSES: dispcc base 0xaf00000; disp_cc_mdss_core_gdsc GDSCR 0xaf09000 (disp_cc+0x9000), CFG_GDSCR 0xaf09004 (disp_cc+0x9004)'
  echo 'GDSC_DT: clock-controller@af00000 reg 0xaf00000+0x20000; qcom,gdsc@af09000 reg 0xaf09000+0x04; gdsc offset 0x9000 is outside the existing Cesta disp_cc mapping 0xaf0f000+0x10'
  echo 'GDSC_SNAPSHOT_READ_POINTS: pre_clk at line 1013, post_clk at line 1015, post_check at line 1020; reads performed by _sde_cesta_read_fail_snapshot via dss_reg_r'
  echo 'GDSC_SNAPSHOT_PRINT: SDE_DIAG cesta_gdsc_snapshot: checkpoint=pre_clk gdscr=0x%x gdsc_cfg=0x%x gdsc_ok=%d checkpoint=post_clk gdscr=0x%x gdsc_cfg=0x%x gdsc_ok=%d checkpoint=post_check gdscr=0x%x gdsc_cfg=0x%x gdsc_ok=%d'
  echo 'GDSC_SNAPSHOT_OUTPUT_ONLY_ON_MODE2_FAILURE=yes; the second SDE_DIAG line is inside the existing if (ret) failure branch; success path emits none'
  echo 'GDSC_SNAPSHOT_GDSC_OK=1 means the devm mapping existed and both reads were attempted; 0 means mapping unavailable and gdscr/gdsc_cfg are zero-filled, not hardware readings'
  echo 'GDSC_GDSCR_BITS (gdsc.c): BIT(0)=SW_COLLAPSE (1 requests collapse/power-down; 0 requests power-up when HW_CONTROL=0); BIT(1)=HW_CONTROL (1=hardware controls GDSC); BIT(2)=SW_OVERRIDE; BIT(31)=PWR_ON status when not using CFG_GDSCR/gds_hw_ctrl'
  echo 'GDSC_GDSCR_WAIT_FIELDS (gdsc.c): CLK_DIS_WAIT=GENMASK(15,12), EN_FEW_WAIT=GENMASK(19,16), EN_REST_WAIT=GENMASK(23,20)'
  echo 'GDSC_CFG_GDSCR_BITS (gdsc.c): BIT(15)=GDSC_POWER_DOWN_COMPLETE, BIT(16)=GDSC_POWER_UP_COMPLETE, BIT(11)=GDSC_RETAIN_FF_ENABLE'
  echo 'GDSC_STATUS_SOURCE: DT has qcom,support-cfg-gdscr; gdsc_check_status therefore polls CFG_GDSCR (offset +0x4) bits 16/15, not GDSCR BIT(31)'
  grep -F '#define SW_COLLAPSE_MASK' "$AOSP/soc-repo/drivers/clk/qcom/gdsc.c"
  grep -F '#define HW_CONTROL_MASK' "$AOSP/soc-repo/drivers/clk/qcom/gdsc.c"
  grep -F '#define SW_OVERRIDE_MASK' "$AOSP/soc-repo/drivers/clk/qcom/gdsc.c"
  grep -F '#define GDSC_POWER_DOWN_COMPLETE' "$AOSP/soc-repo/drivers/clk/qcom/gdsc.c"
  grep -F '#define GDSC_POWER_UP_COMPLETE' "$AOSP/soc-repo/drivers/clk/qcom/gdsc.c"
  grep -F '#define GDSC_RETAIN_FF_ENABLE' "$AOSP/soc-repo/drivers/clk/qcom/gdsc.c"
  grep -F '#define CFG_GDSCR_OFFSET' "$AOSP/soc-repo/drivers/clk/qcom/gdsc.c"
  sed -n '10181,10194p' k90_annibale_dump/info/fdt.dts | grep -E 'gdsc@af09000|reg = <0xaf09000|regulator-name = "disp_cc_mdss_core_gdsc"|qcom,support-hw-trigger|qcom,support-cfg-gdscr'
  echo 'GDSC_ACTUAL_VALUES_OFFLINE=not observed; this build has no device run, so no actual GDSCR/CFG_GDSCR values are claimed; only format strings and offsets are validated'
  echo 'GDSC_SNAPSHOT_TIMING: pre_clk = immediately before msm_dss_enable_clk(false) in this failing resource_disable call; post_clk = immediately after that call and before the existing mode2 check; post_check = after _sde_cesta_check_mode2_entry_status returned failure and after its existing diagnostic writes, before return'
  echo 'GDSC_SNAPSHOT_IS_NOT_EXACT_FIRST_FAILURE_INSTANT=yes; no interrupt/trigger capture; post_check follows the 10x50us trial and existing B diagnostic register writes'
  echo 'CLOCK_ENABLE_COUNT=unavailable; no clock framework/export changes; SCC gates, DISP_CC_MISC_CMD, clk_get_rate and clk_ret are not enable counts for Cesta branch/core/xo'
  echo
  echo '## 2. new msm_drm module strings, symbols and qcom_va preservation'
  strings -a "$E/msm_drm.ko" | grep -F 'SDE_DIAG cesta_gdsc_snapshot:' > "$FV/gdsc_string_v15d4.txt"
  cat "$FV/gdsc_string_v15d4.txt"
  for s in 'SDE_DIAG cesta_fail_snapshot:' 'SDE_DIAG cesta_gdsc_snapshot:' 'checkpoint=pre_clk' 'checkpoint=post_clk' 'checkpoint=post_check' 'gdscr=0x%x' 'gdsc_cfg=0x%x' 'gdsc_ok=%d' 'dispcc gdsc io mapping failed' 'SDE_DIAG power_disable_failure' 'SDE_DIAG kms_irq' 'diag mode2:' 'diag SCC[' 'diag sw_client' 'SDE_DIAG va_md_register' 'SDE_DIAG va_md_notify_handler'; do
    strings -a "$E/msm_drm.ko" | grep -F "$s" > /dev/null || { echo "missing string: $s" >&2; exit 1; }
  done
  nm "$E/msm_drm.ko" | grep -E ' t _sde_cesta_read_fail_snapshot$| T sde_cesta_resource_disable$| U devm_ioremap$' > /dev/null
  nm "$E/msm_drm.ko" | grep -E ' T dss_reg_r$' > /dev/null
  nm -u "$E/msm_drm.ko" | awk '{print $NF}' | LC_ALL=C sort > "$FV/undefined_v15d4.txt"
  nm -u "$OUT/phase2c_v15d3/evidence/msm_drm.ko" | awk '{print $NF}' | LC_ALL=C sort > "$FV/undefined_v15d3.txt"
  diff -u "$FV/undefined_v15d3.txt" "$FV/undefined_v15d4.txt" > "$FV/undefined_diff_v15d3_to_v15d4.txt" || true
  cat "$FV/undefined_diff_v15d3_to_v15d4.txt"
  test ! -s "$FV/undefined_diff_v15d3_to_v15d4.txt"
  readelf -p .modinfo "$E/msm_drm.ko" | grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' > /dev/null
  sha_expect "$E/qcom_va_minidump.ko" "$QCOM_SHA"
  strings -a "$E/qcom_va_minidump.ko" | grep -F 'display group default enable=1' > /dev/null
  readelf -n "$E/qcom_va_minidump.ko" | grep -F 'Build ID: a4de36356aa7b1826b8985d0e1c6535ec02f0e36' > /dev/null
  echo 'QCOM_VA_UNCHANGED=PASS (a0d8ec35...; display enable print present)'
  echo 'NEW_UNDEFINED_SYMBOLS=0; devm_ioremap was already imported by msm_drm.ko'
  echo
  echo '## 3. deliverable image, size, hash and AVB verification'
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" "$V15D4_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img" "$V15D4_PURE_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v15d4_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img")" -eq 11399168
  cmp -n 11399168 "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" "$OUT/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img"
  echo 'V15D4_AVB_PREFIX_EQUALS_PURE=PASS'
  rm -rf "$TMPDIR/avb_verify"; mkdir -p "$TMPDIR/avb_verify"
  cp "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" "$TMPDIR/avb_verify/vendor_boot.img"
  "$AVBTOOL" info_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_info_final_v15d4.txt" 2>&1
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_verify_final_v15d4.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/avb_info_final_v15d4.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/avb_info_final_v15d4.txt"
  grep -Eq '^Original image size:[[:space:]]+11399168 bytes$' "$FV/avb_info_final_v15d4.txt"
  grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$FV/avb_info_final_v15d4.txt"
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$FV/avb_info_final_v15d4.txt"
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/avb_verify_final_v15d4.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$FV/avb_verify_final_v15d4.txt"
  cat "$FV/avb_info_final_v15d4.txt"; cat "$FV/avb_verify_final_v15d4.txt"
  echo 'V15D4_AVB_VERIFY=PASS'
  echo
  echo '## 4. historical images and v15D3/v15D2 evidence preservation'
  test "$(wc -l < "$E/prior_images.sha256")" -eq 41
  test "$(grep -c 'vendor_boot_618_phase2c_v15d4_avb.img' "$E/prior_images.sha256" || true)" -eq 0
  test "$(grep -c 'vendor_boot_618_phase2c_v15d3_avb.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'phase2c_v15d3/vendor_boot_618_phase2c_v15d3.img' "$E/prior_images.sha256" || true)" -eq 1
  (cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256") > "$FV/prior_images_check_v15d4.txt"
  cat "$FV/prior_images_check_v15d4.txt"
  test "$(grep -c ': OK$' "$FV/prior_images_check_v15d4.txt" || true)" -eq 41
  test "$(grep -c 'FAILED' "$FV/prior_images_check_v15d4.txt" || true)" -eq 0
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d3_avb.img" "$V15D3_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d3/vendor_boot_618_phase2c_v15d3.img" "$V15D3_PURE_SHA"
  sha_expect "$ROOT/PHASE2C_V15D3_REPORT.md" "$V15D3_REPORT_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15d3.txt" "$V15D3_FINAL_SHA"
  sha_expect "$OUT/phase2c_v15d3/evidence/final_verification_phase2c_v15d3.txt" "$V15D3_FINAL_SHA"
  sha_expect "$ROOT/phase2c_v15d3_delta_from_v15d2.patch" "$V15D3_PATCH_SHA"
  sha_expect "$OUT/phase2c_v15d3/evidence/pre_v15d3/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$V15D3_PRE_CESTA_SHA"
  sha_expect "$OUT/phase2c_v15d3/evidence/msm_drm.ko" "$OLD_MSM_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d2_avb.img" "$V15D2_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img" "$V15D2_PURE_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15d2.txt" "$V15D2_FINAL_SHA"
  sha_expect "$OUT/phase2c_v15d2/evidence/final_verification_phase2c_v15d2.txt" "$V15D2_FINAL_SHA"
  sha_expect "$ROOT/PHASE2C_V15D2_REPORT.md" "$V15D2_REPORT_SHA"
  sha_expect "$ROOT/phase2c_v15d2_delta_from_v15d.patch" "$V15D2_PATCH_SHA"
  sha_expect "$ROOT/PHASE2C_V15D2_ANALYSIS.md" "$V15D2_ANALYSIS_SHA"
  sha_expect "$OUT/phase2c_v15d2/evidence/qcom_va_minidump.ko" "$QCOM_SHA"
  sha_expect "$OUT/phase2c_v15d2_capture/rawdump_v15d2.bin" "$V15D2_RAWD_SHA"
  sha_expect "$OUT/phase2c_v15d2_capture/kva_dump_v15d2.elf" "$V15D2_KVA_SHA"
  sha_expect "$OUT/phase2c_v15d2_capture/rawdump_v15d2_strings.txt" "$V15D2_STR_SHA"
  echo 'HISTORICAL_IMAGES_41_AND_V15D3_V15D2_EVIDENCE_PRESERVED=PASS'
  echo
  echo '## 5. DTB / fstab / bootconfig and image contents'
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" "$TMPDIR/v15d4_final"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15d3_avb.img" "$TMPDIR/v15d3_ref"
  unpack_vendor "$STOCK" "$TMPDIR/stock"
  cmp "$TMPDIR/stock/dtb" "$TMPDIR/v15d4_final/dtb"
  cmp "$TMPDIR/v15d3_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v15d4_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v15d3_ref/bootconfig" "$TMPDIR/v15d4_final/bootconfig"
  test "$(wc -l < "$TMPDIR/v15d4_final/bootconfig")" -eq 7
  test "$(tail -n1 "$TMPDIR/v15d4_final/bootconfig")" = 'androidboot.selinux=permissive'
  if grep -Fq 'delay_sec=95' "$E/vendor_boot_mkbootimg_v15d4.txt"; then echo 'v15d4 image unexpectedly carries delay_sec=95' >&2; exit 1; fi
  test "$(find "$TMPDIR/v15d4_final/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
  sha_expect "$TMPDIR/v15d4_final/ramdisk/lib/modules/msm_drm.ko" "$NEW_MSM_SHA"
  sha_expect "$TMPDIR/v15d4_final/ramdisk/lib/modules/qcom_va_minidump.ko" "$QCOM_SHA"
  echo 'DTB_FSTAB_BOOTCONFIG=PASS; image msm_drm and qcom_va hashes match'
  echo
  echo '## 6. module delta v15D3 -> v15D4 and preservation checks'
  python3 - "$TMPDIR/v15d3_ref/ramdisk" "$TMPDIR/v15d4_final/ramdisk" "$OLD_MSM_SHA" "$NEW_MSM_SHA" "$QCOM_SHA" "$FV/module_delta_v15d3_to_v15d4.txt" <<'PY'
import hashlib, os, sys
base, new, old_msm, new_msm, qcom, report = sys.argv[1:7]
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
assert changed == ['lib/modules/msm_drm.ko'], changed
assert a['lib/modules/msm_drm.ko'] == old_msm and b['lib/modules/msm_drm.ko'] == new_msm
assert a['lib/modules/qcom_va_minidump.ko'] == b['lib/modules/qcom_va_minidump.ko'] == qcom
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
assert not [x for x in os.listdir(m) if x.startswith('k90')]
for mf in ('modules.alias', 'modules.softdep', 'modules.dep', 'modules.load', 'modules.load.recovery'):
    assert open(os.path.join(m, mf), 'rb').read() == open(os.path.join(base, 'lib/modules', mf), 'rb').read(), mf
load = [x.rstrip() for x in open(os.path.join(m, 'modules.load')).read().splitlines() if x.strip()]
assert len(load) == 187 and len(set(load)) == 187 and set(load) == set(mods)
assert load.index('minidump.ko') < load.index('qcom_va_minidump.ko') < load.index('msm_drm.ko')
with open(report, 'w') as f:
    print('ramdisk_files=194', file=f)
    print('changed_files=1', file=f)
    print('changed=lib/modules/msm_drm.ko', file=f)
    print('old_msm_drm_sha256=' + old_msm, file=f)
    print('new_msm_drm_sha256=' + new_msm, file=f)
    print('qcom_va_sha256=' + qcom, file=f)
    print('qcom_va_unchanged=PASS', file=f)
    print('module_count=187', file=f)
    print('modules_load_lines=187', file=f)
    print('modules_metadata_unchanged=PASS', file=f)
    print('modules_load_order_minidump_before_qcom_va_before_msm_drm=PASS', file=f)
    print('MODULE_DELTA_V15D3_TO_V15D4=PASS', file=f)
print(open(report).read(), end='')
PY
  sha_expect "$DRV/msm/msm_drv.c" "$V14_SRC_DRV_SHA"
  sha_expect "$DRV/msm/msm_smmu.c" "$V14_SRC_SMMU_SHA"
  sha_expect "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" "$QCOM_SRC_SHA"
  grep -F 'FOP_UNSIGNED_OFFSET' "$DRV/msm/msm_drv.c" > /dev/null
  grep -F 'has_smmu' "$DRV/msm/msm_smmu.c" > /dev/null
  grep -F 'CONFIG_QCOM_MEM_BUF_DEV' "$DRV/targets/sun.bzl" > /dev/null
  python3 - "$E/msm_drm.ko" "$TMPDIR/v15d3_ref/ramdisk/lib/modules/msm_drm.ko" "$FV/fops_check_v15d4.txt" <<'PY'
import struct, subprocess, sys
new, old, report = sys.argv[1:4]
def fop_flags(path):
    data = open(path, 'rb').read()
    nm = subprocess.check_output(['nm', '-an', path], text=True, errors='replace')
    addr = None
    for line in nm.splitlines():
        p = line.split()
        if len(p) >= 3 and p[2] == 'fops': addr = int(p[0], 16)
    assert addr is not None
    shoff = struct.unpack_from('<Q', data, 0x28)[0]; shent = struct.unpack_from('<H', data, 0x3a)[0]
    shnum = struct.unpack_from('<H', data, 0x3c)[0]; shstr = struct.unpack_from('<H', data, 0x3e)[0]
    secs = []
    for i in range(shnum):
        off = shoff + i * shent
        name, typ, flags, saddr, soff, size = struct.unpack_from('<IIQQQQ', data, off)
        secs.append((name, saddr, soff, size))
    names = data[secs[shstr][2]:secs[shstr][2] + secs[shstr][3]]
    def sn(n): return names[n:names.find(b'\0', n)].decode()
    for name, saddr, soff, size in secs:
        if sn(name) == '.rodata' and saddr <= addr < saddr + size:
            return addr, data[soff + (addr - saddr) + 8]
    raise AssertionError('.rodata fops not found')
na, nb = fop_flags(new); oa, ob = fop_flags(old)
with open(report, 'w') as f:
    f.write('new_fops_offset=0x%x new_fop_flags=0x%02x new_bit5=%d\n' % (na, nb, (nb >> 5) & 1))
    f.write('old_fops_offset=0x%x old_fop_flags=0x%02x old_bit5=%d\n' % (oa, ob, (ob >> 5) & 1))
    f.write('MSM_DRM_FOP_UNSIGNED_OFFSET=%s\n' % ('PASS' if nb == 0x20 else 'FAIL'))
print(open(report).read(), end='')
assert nb == 0x20 and ob == 0x20
PY
  echo 'V13_FOP_V14_HAS_SMMU_MEM_BUF_PRESERVED=PASS; B_DIAGNOSTICS_PRESERVED=PASS'
  echo 'V15D2_DISPLAY_ENABLE_AND_V15D3_FAILURE_SNAPSHOT_PRESERVED=PASS'
  echo 'GDSC_SNAPSHOT_CODE_READONLY_AND_NO_CONTROL_FLOW_CHANGE=PASS'
  echo
  echo '## 7. module closure: standalone 187 and merged 190'
  E_STAND="$E/standalone_closure_v15d4/evidence/summary.json"
  E_MERGED="$E/merged_closure_v15d4/evidence/summary.json"
  cat "$E/standalone_closure_v15d4.log"; cat "$E/merged_closure_v15d4.log"
  rm -rf "$TMPDIR/vendor_dlkm"; mkdir -p "$TMPDIR/vendor_dlkm"
  "$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$FV/vendor_dlkm_extract_v15d4.log" 2>&1
  python3 - "$E_STAND" "$E_MERGED" "$TMPDIR/v15d4_final/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$NEW_MSM_SHA" "$QCOM_SHA" "$FV" <<'PY'
import hashlib, json, os, sys
st, mg, payload_dir, dlkm_dir, msm_sha, qcom_sha, FV = sys.argv[1:8]
TAB = chr(9)
def hs(d):
    return {f: hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
def closed(path):
    rows = open(path).read().splitlines()[1:]
    return {r.split(TAB)[0]: r.split(TAB)[4] for r in rows}
payload = hs(payload_dir); dl = hs(dlkm_dir)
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
    assert c['msm_drm.ko'] == msm_sha, (kind, c['msm_drm.ko'])
    assert c['qcom_va_minidump.ko'] == qcom_sha, (kind, c['qcom_va_minidump.ko'])
    assert j['load_order'].index('minidump.ko') < j['load_order'].index('qcom_va_minidump.ko') < j['load_order'].index('msm_drm.ko')
    print(kind, 'total', total, 'final_set_equals_payload=PASS', 'msm=' + c['msm_drm.ko'])
v15d3 = closed('out_phase2_boot/phase2c_v15d3/evidence/standalone_closure_v15d3/evidence/final_modules.tsv')
v15d4 = closed(os.path.join(os.path.dirname(st), 'final_modules.tsv'))
assert len(v15d3) == len(v15d4) == 187 and set(v15d3) == set(v15d4)
changed = sorted(k for k in v15d3 if v15d3[k] != v15d4[k])
assert changed == ['msm_drm.ko'], changed
with open(os.path.join(FV, 'closure_delta_v15d3_to_v15d4.txt'), 'w') as f:
    print('v15d3_total=187 v15d4_total=187 added=0 removed=0', file=f)
    print('changed_module=msm_drm.ko', file=f)
    print('v15d3_msm_drm_sha256=' + v15d3['msm_drm.ko'], file=f)
    print('v15d4_msm_drm_sha256=' + v15d4['msm_drm.ko'], file=f)
    print('all_other_186_modules_identical=PASS', file=f)
    print('CLOSURE_DELTA=PASS', file=f)
print('closure_187_190=PASS')
PY
  cat "$FV/closure_delta_v15d3_to_v15d4.txt"
  echo 'note: closure missing_meta_deps remains the known sched-walt entries as in v15D; unresolved/crc/vermagic/undef/duplicate are zero'
  echo
  echo '## 8. QEMU 6.18 smoke: v15D4 187-module image payload and modules.load'
  test -f "$E/qemu_phase2c_v15d4_187.run.txt"; test -f "$E/qemu_phase2c_v15d4_187.log"
  cat "$E/qemu_phase2c_v15d4_187.run.txt"
  grep -F 'Smoke completed : True' "$E/qemu_phase2c_v15d4_187.run.txt" > /dev/null
  grep -Eq '^Modules PASS[[:space:]]*: 187$' "$E/qemu_phase2c_v15d4_187.run.txt"
  grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$E/qemu_phase2c_v15d4_187.run.txt"
  grep -Eq '^Kernel findings[[:space:]]*: 0$' "$E/qemu_phase2c_v15d4_187.run.txt"
  grep -F 'VERDICT: PASS' "$E/qemu_phase2c_v15d4_187.run.txt" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v15d4_187.log" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/qcom_va_minidump.ko' "$E/qemu_phase2c_v15d4_187.log" > /dev/null
  grep -F '[SMOKE_DONE] pass=187 fail=0' "$E/qemu_phase2c_v15d4_187.log" > /dev/null
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_phase2c_v15d4_187.log" || true)" -eq 187
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_phase2c_v15d4_187.log" || true)" -eq 0
  cmp "$E/qemu_phase2c_v15d4_187.modules.load" "$TMPDIR/v15d4_final/ramdisk/lib/modules/modules.load"
  rm -rf "$TMPDIR/qemu_init"; mkdir -p "$TMPDIR/qemu_init"
  (cd "$TMPDIR/qemu_init" && zcat "$ROOT/test_env/qemu_618/out/initramfs_smoke.cpio.gz" | cpio -idmu --quiet)
  sha_expect "$TMPDIR/qemu_init/modules/msm_drm.ko" "$NEW_MSM_SHA"
  sha_expect "$TMPDIR/qemu_init/modules/qcom_va_minidump.ko" "$QCOM_SHA"
  cmp "$TMPDIR/qemu_init/modules/load.order" "$TMPDIR/v15d4_final/ramdisk/lib/modules/modules.load"
  echo 'QEMU_MODULES_LOAD_EQUALS_V15D4_IMAGE_MODULES_LOAD=PASS'
  echo 'QEMU_INITRAMFS_PAYLOAD_MSM_AND_QCOM_MATCH_V15D4_IMAGE=PASS'
  echo 'QEMU_187_SMOKE=PASS (187 PASS / 0 FAIL / 0 Kernel findings; new msm_drm and qcom_va loaded)'
  echo 'QEMU_SCOPE=offline synthetic module load smoke; no device display/Cesta execution'
  echo
  echo '## 9. v15D4 declaration and final artifacts'
  echo 'V15D4_CHANGE=only sde_cesta.c + sde_cesta.h: read-only devm_ioremap GDSC page, GDSCR/CFG_GDSCR reads in pre_clk/post_clk/post_check, GDSC SDE_DIAG line on mode2 failure; msm_drm.ko rebuilt'
  echo 'NEW_MAPPING=0xaf09000 length 0x1000 via devm_ioremap in probe; devres release on remove/probe failure; non-fatal mapping failure; no explicit unmap and no writes'
  echo 'GDSC_FIELDS=gdscr (0xaf09000 GDSCR) and gdsc_cfg (0xaf09004 CFG_GDSCR), plus gdsc_ok per checkpoint'
  echo 'GDSC_ACTUAL_VALUES=not observed offline; no device run; only register addresses and print format are validated'
  echo 'GDSC_TIMING=pre_clk before the clock call, post_clk after it, post_check after the existing mode2 check failure; not an exact interrupt/trigger capture of the first failing instant'
  echo 'GDSC_DECODE=GDSCR SW_COLLAPSE bit0/HW_CONTROL bit1/SW_OVERRIDE bit2; CFG_GDSCR POWER_DOWN_COMPLETE bit15/POWER_UP_COMPLETE bit16; DT uses qcom,support-cfg-gdscr'
  echo 'CONTROL_FLOW=unchanged; no timeout/panic/retry changes; 10x50us preserved; caller -EBUSY handling unchanged'
  echo 'CLOCK_ENABLE_COUNT=unavailable; no clock framework or export changes; SCC registers/clk_get_rate/clk_ret are not enable counts'
  echo 'QCOM_VA_UNCHANGED=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f'
  echo 'NO_DEVICE_ACCESS=yes; no adb/fastboot/flashing; no device rawdump/kva capture'
  echo 'KVA_CAPTURE=not_claimed; this image is for a future reviewed device run'
  echo 'HISTORICAL_IMAGES=41 OK; v15D3 images/evidence and v15D2 evidence/rawdump/KVA preserved'
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" \
    "$OUT/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img" \
    "$E/msm_drm.ko" \
    "$E/qcom_va_minidump.ko" \
    phase2c_v15d4_delta_from_v15d3.patch \
    "$E/build_command_v15d4.txt" \
    "$E/phase2c_v15d4_validation.txt" > "$FV/final_artifact_hashes_v15d4.txt"
  cat "$FV/final_artifact_hashes_v15d4.txt"
  echo
  echo 'FINAL_VERIFICATION_V15D4=PASS'
} > "$TMP" 2>&1
cat "$TMP"
cp "$TMP" "$ROOT/final_verification_phase2c_v15d4.txt"
cp "$TMP" "$E/final_verification_phase2c_v15d4.txt"
echo "FINAL_VERIFICATION_SHA256=$(sha256sum "$ROOT/final_verification_phase2c_v15d4.txt" | awk '{print $1}')"