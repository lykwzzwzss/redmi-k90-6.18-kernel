#!/usr/bin/env bash
# Phase 2C-v16 offline final verification. No device access.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v16/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v16_final_verify
TMP="$TMPDIR/final_verification_phase2c_v16.txt"
AOSP=/home/kokomi/kernel_work/android17-6.18
DRV="$AOSP/vendor/qcom/opensource/display-drivers"
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$BIN/common/kernel_aarch64"
GKI_SYMVERS="$GKI_ROOT/Module.symvers"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
V15_CAPTURE="$OUT/phase2c_v15_capture"
BASE="$E/pre_v16/vendor/qcom/opensource/display-drivers"
NEW_MSM_SHA=b4e7cfa525485e6ae1470347ec568e3a517445176da9778fc1beb489c1f992fd
OLD_MSM_SHA=2bab24c110bafdf32a28ff4b55676114f5da793a476f17ac7c0b15ae300ff580
QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
V15_AVB_SHA=b91d5e75edfca1a61e72eb7ee33810b1e13c88650d8ecac0cfefe3e0b499b024
V15_PURE_SHA=103f8bf41d913e4f2b41618d0a2ceed9b69f60bcea2a0c1d26bc1a5cba2fbdb0
V15_FINAL_SHA=f571253d02743a1df19eb99511830759c82d1fbd28ecf27d13cafd46439a810e
V15_REPORT_SHA=53167483563d9e37379b22126ee890c802ef4b8fa0aee1478cba955fbcb03ce6
V15_PATCH_SHA=f36c70258836abd70fc52f094f144c1ca5a0cdc8c1701502b93463491e3fdf00
V15_CAPTURE_MANIFEST_SHA=5606454ea3f54079855384a453ddf23389708b2c3701b122fe471486b66807c9
V15_CAPTURE_REPORT_SHA=dec72555a28f51d031a0f9357997672ed74d4987ad154c90257a4df135bcc2b2
V15_CAPTURE_RAW_SHA=e3d46a13cb4dce5c6a300a6ac4a111f9033e111a780a5d18d1337ebe9e115d30
V15D4_AVB_SHA=295869009fb9670b16d897ae1fa2822cf447efbf1f635d970d5797c3648df81c
V15D4_PURE_SHA=4c369a20b8b0b17474e92a30e9b12af19588a7f2b0b48efbc551148dce7733dc
V15D4_FINAL_SHA=d185a8c2e237cc4fa077d5499d8b4edb811ef68a0c264c36ab8bc4d28f9a5c08
V15D4_REPORT_SHA=310c422bf686f70033ad2f54e211ec7f04922e51e65f8564b9d332eff423e7ed
V15D4_ANALYSIS_SHA=24468c3f60108f2bed6881f8835a597dbb6d9e427d879824fad231a52d08fd16
V15D4_PATCH_SHA=d9e5cd95a968267e1202e154e80b98363707ec53a0ce57d2ed11914907cc10f5
V15D4_MSM_SHA=eed3a9e8aa89b5ee8752215c5a26a663cde26eabefdcbef48602088cb97a9a30
V15D3_AVB_SHA=11c90f4261f1224828276472a94ada00f23782e28e196bc04afa0a3e01bd4786
V15D3_PURE_SHA=7c71645a8cfc657a31de0a3f74d18df963ffbb779cc76713560009b491f66c42
V15D3_FINAL_SHA=0a0da0d4c97b079a8e3ac6b7947ed0f44c593ec2e91bf3a5b079107f49735e6f
V15D3_REPORT_SHA=6911ed64530588f3159a94b237677c391089f65a111c04f25e70f5d53fc1169d
V15D3_PATCH_SHA=3a8f93e9c010e26df0e6134ecd4c1ec76ebd62349c3b5f8c9ad9f4ebcf4e5bc6
V15D2_AVB_SHA=6bfd793ad75bf58741086b7de5572b4efcdecc979fdb67a1b10a487e1fc6f5e2
V15D2_PURE_SHA=debbc31dbf1584176cbeca92526e8bdd29632c9144470a7cca95a3f4c99a3146
V15D2_FINAL_SHA=10832d7c8e373cf81479118954d4b0f790b339edf97090bda2b2bad5de603e22
V15D2_REPORT_SHA=2ed4fe42abbd4d1a7eeb57dba590ce79ae2ea458a95c8ab8abcaabf2468972a1
V15D2_ANALYSIS_SHA=6573d7d817bde314674bf4359e17d19ba97bc73063422d6ad83c097a2835789c
V15D2_PATCH_SHA=d6f58df655c29a94680b2c6954f51f7a7a58f1580c88f697e5b8a58d4dc1f63c
V15D2_RAWD_SHA=53063bab30daf7d284859ef759643ba141163e503ab257856d093fba1305058c
V15D2_KVA_SHA=6164d891d5114d5dd191aa24b229bab63ecef4e0a4d6efbe0c4a629d284abc34
V15D2_STR_SHA=c9f70f8b27d5161020d0813cf482ac0c8d6e7c8508b7e7cf82e353b7cb1e63b4
V14_AVB_SHA=2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279
V14_PURE_SHA=b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
OLD_STOPPED_V15_REPORT_SHA=5f28dab7f5e4149b1e6c739dbdb0535d68f4d3e4166010bf861d7e6d62fd3efa
V16_PATCH_SHA=83b1834ad101073b00e38eb6860f2fea23a348a7c6c840277208a0ba76b46c30
V16_AVB_SHA=e183294eaf35354e599d6e76eb13a5fe50363257fc4ebd5f246a7ee460c62ddd
V16_PURE_SHA=310281bc997344442fb8823b6fd7ce7639e03ec7875d2aa0cbf1aa055c26c959
AUDIT_PY_SHA=579c165b2f849575c82ccfc88f7d5b054890ef18ecd78154730c8053eb7515b7
AUDIT_TXT_SHA=8b833c706e936474a8644b2327132aa6ae0492ff0439f749e63539108816a6c5
BUILD_CMD_SHA=050ea70751214bd0767d8c4c073bdc0b41697dbcd01548f236ff2f9f635bdc31
BUILD_LOG_SHA=4d40272778329adb00a3cb25f8e87e8db4e8c3040530048b39a9eec4bc3187cc
CFLAGS_SHA=fc19eb58662a2c0c766d466d78aec2d0e965d117447c1f22429370ff8f297659
CUR_DP_STUB_SHA=f5f8e41d08201d2e7b8fa8459cde9d7f078319319a987453f435aaf3db07ce2c
BASE_DP_STUB_SHA=6e052fd649c4c97879b396e33e390b20e9d8696cbfc411bfee444cf07358fc43
CUR_SUN_BZL_SHA=ee7ca08a16a615ed0c7e3ee391ec2bea09caee0861b70ddbcf6e10e4a25f7b2c
CUR_DISPLAY_MODULES_SHA=9d457775e9c5357330b9fc0fec9558f76a7ba060242e212420b6d601ab2a1fbc
CUR_MSM_DRV_H_SHA=240d4c7fb39f2c3c75796f674a5b21c17ee2e93bad855d2ef09c4e02f6679894
CUR_SDE_WB_SHA=eb79421db306e31b7244b5dd6b5574b6884a3e0645527920a98c9121d4d24d77
CUR_SDE_ENCODER_WB_SHA=de2c42cee2d7f792d68bbcd05a24d5d1c4ad4c7ab44e123038f27d2ee0f29cc5
CESTA_C_SHA=35c834e5fee6ba95c2a56660d8bd76a83d19876cb2d87cfcd30a447597a96258
CESTA_H_SHA=dd9c1519095ac0bd77dfac61bd92b605b9c75497e8acfc37d7cf695e56baea61
MSM_DRV_C_SHA=f0bb14545c598ce51d7f47c6bdd2432c36b6cd4683eee3b6f657798e45d1fd0e
MSM_SMMU_C_SHA=1438a7ae4ebf636a6a3c605b06dbffb7657214cbd8ce0453b412bef006c1aa19
QCOM_SRC_SHA=759c7f1edba61f85394cf682cc181b0c92f80c59323e730e8fe9e6dd73b464b3
test "$TMPDIR" = "/tmp/phase2c_v16_final_verify"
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
  echo 'Phase 2C-v16 DP PLL bind-only match final verification'
  echo 'offline only: no device connection, no adb, no fastboot, no flashing'
  echo
  echo '## 0. build, source scope and patch'
  grep -F 'Analyzed target //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers' "$OUT/phase2c_v16_build.log" > /dev/null
  grep -F 'Build completed successfully' "$OUT/phase2c_v16_build.log" > /dev/null
  grep -F '3 total actions' "$OUT/phase2c_v16_build.log" > /dev/null
  test "$(grep -c 'error:' "$OUT/phase2c_v16_build.log" || true)" -eq 0
  sha_expect "$OUT/phase2c_v16_build.log" "$BUILD_LOG_SHA"
  sha_expect "$E/build_command_v16.txt" "$BUILD_CMD_SHA"
  cat "$E/build_command_v16.txt"
  sha_expect "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" "$NEW_MSM_SHA"
  test "$(stat -c %s "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko")" -eq 4290296
  readelf -n "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" | grep -F 'Build ID: 956f32dd7c5f3dc9619011b563171a214146ec8e' > /dev/null
  sha_expect "$AOSP/bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko" "$QCOM_SHA"
  sha_expect phase2c_v16_fix.patch "$V16_PATCH_SHA"
  test "$(grep -c '^--- ' phase2c_v16_fix.patch)" -eq 1
  test "$(grep -c '^@@' phase2c_v16_fix.patch)" -eq 2
  test "$(grep -c '^+++ b/' phase2c_v16_fix.patch)" -eq 1
  grep -Fq '+++ b/vendor/qcom/opensource/display-drivers/msm/dp/dp_bind_stub.c' phase2c_v16_fix.patch
  grep -Fq 'qcom,dp-pll-3nm-v1' phase2c_v16_fix.patch
  TMPPATCH="$TMPDIR/patch_delta"
  rm -rf "$TMPPATCH"
  mkdir -p "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/dp"
  cp "$BASE/msm/dp/dp_bind_stub.c" "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/dp/dp_bind_stub.c"
  (cd "$TMPPATCH" && patch -p1 --no-backup-if-mismatch < "$ROOT/phase2c_v16_fix.patch") > "$FV/patch_apply_v16.txt" 2>&1
  cmp "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/dp/dp_bind_stub.c" "$DRV/msm/dp/dp_bind_stub.c"
  cat "$FV/patch_apply_v16.txt"
  echo 'PATCH_APPLY_TO_V15_BASELINE=PASS; 1 file, 2 hunks; one functional line plus comment wrap'
  sha_expect "$DRV/msm/dp/dp_bind_stub.c" "$CUR_DP_STUB_SHA"
  sha_expect "$BASE/msm/dp/dp_bind_stub.c" "$BASE_DP_STUB_SHA"
  sha_expect "$DRV/targets/sun.bzl" "$CUR_SUN_BZL_SHA"
  sha_expect "$DRV/display_modules.bzl" "$CUR_DISPLAY_MODULES_SHA"
  sha_expect "$DRV/msm/msm_drv.h" "$CUR_MSM_DRV_H_SHA"
  sha_expect "$DRV/msm/sde/sde_wb.c" "$CUR_SDE_WB_SHA"
  sha_expect "$DRV/msm/sde/sde_encoder_phys_wb.c" "$CUR_SDE_ENCODER_WB_SHA"
  sha_expect "$DRV/msm/sde_cesta.c" "$CESTA_C_SHA"
  sha_expect "$DRV/msm/sde_cesta.h" "$CESTA_H_SHA"
  sha_expect "$DRV/msm/msm_drv.c" "$MSM_DRV_C_SHA"
  sha_expect "$DRV/msm/msm_smmu.c" "$MSM_SMMU_C_SHA"
  sha_expect "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" "$QCOM_SRC_SHA"
  sha_expect phase2c_v15_fix.patch "$V15_PATCH_SHA"
  grep -Fxq -- '-DCONFIG_DRM_MSM_DP_BIND_STUB' "$E/msm_drm.cflags"
  grep -Fxq -- '-DCONFIG_DRM_SDE_WB' "$E/msm_drm.cflags"
  if grep -Fxq -- '-DCONFIG_DRM_MSM_DP' "$E/msm_drm.cflags"; then echo 'final cflags unexpectedly enable full DP' >&2; exit 1; fi
  sha_expect "$E/msm_drm.cflags" "$CFLAGS_SHA"
  grep -Fq '"CONFIG_DRM_SDE_WB",' "$DRV/targets/sun.bzl"
  grep -Fq '"CONFIG_DRM_MSM_DP_BIND_STUB",' "$DRV/targets/sun.bzl"
  if grep -Fq '"CONFIG_DRM_MSM_DP",' "$DRV/targets/sun.bzl"; then echo 'full DP unexpectedly enabled' >&2; exit 1; fi
  grep -Fq '"CONFIG_DRM_MSM_DP_BIND_STUB" : [' "$DRV/display_modules.bzl"
  grep -Fq 'msm/dp/dp_bind_stub.c' "$DRV/display_modules.bzl"
  grep -Fq 'CONFIG_QCOM_MEM_BUF_DEV' "$DRV/targets/sun.bzl"
  grep -Fq 'has_smmu' "$DRV/msm/msm_smmu.c"
  grep -Fq 'FOP_UNSIGNED_OFFSET' "$DRV/msm/msm_drv.c"
  python3 - "$BASE/msm/dp/dp_bind_stub.c" "$DRV/msm/dp/dp_bind_stub.c" <<'PY'
import sys
from pathlib import Path
def strip_comments(text):
    out = []
    in_block = False
    for line in text.splitlines():
        s = line.strip()
        if in_block:
            if "*/" in s:
                in_block = False
            continue
        if s.startswith("/*"):
            if "*/" not in s:
                in_block = True
            continue
        if s.startswith("//"):
            continue
        out.append(line)
    return chr(10).join(out)
base = Path(sys.argv[1]).read_text()
cur = Path(sys.argv[2]).read_text()
assert base.count('.compatible = "qcom,dp-display"') == 1
assert "qcom,dp-pll-3nm-v1" not in base
body = strip_comments(cur)
assert body.count('.compatible = "qcom,dp-display"') == 1
assert body.count('.compatible = "qcom,dp-pll-3nm-v1"') == 1
assert body.count('.compatible =') == 2
assert "bound only for dispcc sync_state (full DP disabled)" in body
assert "suppress_bind_attrs = true" in body
assert "return 0;" in body
for bad in ("component_add", "clk_get", "clk_prepare", "clk_enable", "regulator_get", "ioremap", "readl", "writel", "pm_runtime", "usb_", "drm_"):
    assert bad not in body, bad
print("dp_bind_stub: two compatible matches; no hardware/clock/regulator/DRM/component/USB access in code")
PY
  echo 'SOURCE_SCOPE=only msm/dp/dp_bind_stub.c changed relative to v15'
  echo 'CONFIG_DRM_SDE_WB=enabled; CONFIG_DRM_MSM_DP=off; CONFIG_DRM_MSM_DP_BIND_STUB=local shim on'
  echo 'DP_PLL_MATCH=added; probe log string unchanged; bind-only behavior unchanged'
  echo
  echo '## 1. v15 real-device evidence and DP PLL root-cause audit'
  sha_expect "$V15_CAPTURE/CAPTURE_MANIFEST.sha256" "$V15_CAPTURE_MANIFEST_SHA"
  sha_expect "$V15_CAPTURE/CAPTURE_REPORT.md" "$V15_CAPTURE_REPORT_SHA"
  sha_expect "$V15_CAPTURE/rawdump_v15_strings.txt" "$V15_CAPTURE_RAW_SHA"
  (cd "$V15_CAPTURE" && sha256sum -c CAPTURE_MANIFEST.sha256) > "$FV/v15_capture_manifest_check.txt"
  test "$(grep -c ': OK$' "$FV/v15_capture_manifest_check.txt" || true)" -eq 8
  test "$(grep -c 'FAILED' "$FV/v15_capture_manifest_check.txt" || true)" -eq 0
  cat "$FV/v15_capture_manifest_check.txt"
  RAW="$V15_CAPTURE/rawdump_v15_strings.txt"
  grep -Fq 'bound soc:qcom,wb-display@1 (ops sde_wb_comp_ops [msm_drm])' "$RAW"
  grep -Fq 'bound soc:qcom,wb-display@2 (ops sde_wb_comp_ops [msm_drm])' "$RAW"
  if grep -Fq 'bound only for dispcc sync_state (full DP disabled)' "$RAW"; then echo 'unexpected DP stub probe in v15 capture' >&2; exit 1; fi
  if grep -Fq 'msm_dp_bind_stub' "$RAW"; then echo 'unexpected DP stub name in v15 capture' >&2; exit 1; fi
  if grep -Fq '88eb000.qcom,dp_pll' "$RAW"; then echo 'unexpected DP PLL bind evidence in v15 capture' >&2; exit 1; fi
  test "$(grep -c 'disp_cc-sun af00000.clock-controller: sync_state$' "$RAW" || true)" -eq 0
  test "$(grep -c 'sync_state() pending due to' "$RAW" || true)" -eq 0
  grep -Fq 'fw_devlink.strict=1' "$RAW"
  grep -Fq 'disp_cc-sun af00000.clock-controller: Registered DISP CC clocks' "$RAW"
  grep -Fq 'gcc-sun 100000.clock-controller: Registered GCC clocks' "$RAW"
  echo 'V15_REAL_DEVICE=WB1/WB2 bound; DP stub probe absent; DP PLL bind absent; dispcc sync_state success absent; Cesta mode2 still failed'
  sha_expect "$E/analysis/dp_pll_fw_devlink_audit.py" "$AUDIT_PY_SHA"
  sha_expect "$E/analysis/dp_pll_fw_devlink_audit.txt" "$AUDIT_TXT_SHA"
  cat "$E/analysis/dp_pll_fw_devlink_audit.txt"
  for m in 'DP_PLL_UNBOUND_BEFORE_V16_FIX=yes' 'DP_DISPLAY_UNBOUND_SUPPLIER_COUNT=1' 'ONLY_UNBOUND_SUPPLIER=qcom,dp-pll-3nm-v1' 'standard_supplier_count=0' 'FW_DEVLINK_STRICT_IN_V15_CMDLINE=1' 'V15_WB_DISPLAY1_BOUND=yes' 'V15_WB_DISPLAY2_BOUND=yes' 'V15_DP_BIND_STUB_PROBE=absent' 'V15_DP_PLL_BIND_EVIDENCE=absent' 'V15_DISP_CC_SUN_SYNC_STATE_SUCCESS=absent' 'AUDIT_RESULT=PASS'; do
    grep -Fq "$m" "$E/analysis/dp_pll_fw_devlink_audit.txt" || { echo "missing audit marker: $m" >&2; exit 1; }
  done
  FDT="$ROOT/k90_annibale_dump/info/fdt.dts"
  grep -Fq 'qcom,dp_pll@88eb000 {' "$FDT"
  grep -Fq 'compatible = "qcom,dp-pll-3nm-v1";' "$FDT"
  grep -Fq 'qcom,dp_display@af54000 {' "$FDT"
  grep -Fq 'compatible = "qcom,dp-display";' "$FDT"
  sed -n '41301,41341p' "$FDT" | grep -Fq 'qcom,dp_pll@88eb000 {'
  sed -n '41301,41341p' "$FDT" | grep -Fq 'qcom,dp_display@af54000 {'
  sed -n '41341p' "$FDT" | grep -Fq '0x759 0x00'
  sed -n '41341p' "$FDT" | grep -Fq '0x759 0x01'
  if strings -a "$OUT/phase2c_v15/evidence/msm_drm.ko" | grep -Fq 'qcom,dp-pll-3nm-v1'; then echo 'v15 module unexpectedly contains DP PLL compatible' >&2; exit 1; fi
  echo 'ROOT_CAUSE_CHAIN=v15 has no driver matching qcom,dp-pll-3nm-v1; fw_devlink.strict=1 blocks af54000.qcom,dp_display; msm_dp_bind_stub_probe never runs; disp_cc-sun sync_state never runs'
  echo 'DP_PLL_ONLY_UNBOUND_SUPPLIER_PASS'
  echo
  echo '## 2. final msm_drm.ko contents and provider checks'
  sha_expect "$E/msm_drm.ko" "$NEW_MSM_SHA"
  echo 'new_msm_drm_size='$(stat -c %s "$E/msm_drm.ko")
  echo 'new_msm_drm_build_id='$(readelf -n "$E/msm_drm.ko" | sed -n 's/.*Build ID: //p')
  test "$(stat -c %s "$E/msm_drm.ko")" -eq 4290296
  readelf -n "$E/msm_drm.ko" | grep -F 'Build ID: 956f32dd7c5f3dc9619011b563171a214146ec8e' > /dev/null
  for s in 'qcom,dp-pll-3nm-v1' 'qcom,dp-display' 'bound only for dispcc sync_state (full DP disabled)' 'SDE_DIAG cesta_fail_snapshot:' 'SDE_DIAG cesta_gdsc_snapshot:' 'SDE_DIAG power_disable_failure' 'SDE_DIAG kms_irq' 'diag mode2:' 'diag SCC[' 'diag sw_client' 'SDE_DIAG va_md_register' 'SDE_DIAG va_md_notify_handler'; do
    strings -a "$E/msm_drm.ko" | grep -F "$s" > /dev/null || { echo "missing string: $s" >&2; exit 1; }
  done
  nm "$E/msm_drm.ko" | grep -E ' t msm_dp_bind_stub_probe$| T dp_display_register$| T dp_display_unregister$| t sde_wb_probe$| t sde_wb_remove$| T sde_wb_register$| T sde_cesta_resource_disable$' > /dev/null
  if nm "$E/msm_drm.ko" | grep -Eq ' t dp_display_probe$| t dp_pll_driver_probe$| t dp_aux_| T dp_pll'; then echo 'full DP unexpectedly linked' >&2; exit 1; fi
  test "$(nm -u "$E/msm_drm.ko" | awk '{print $NF}' | grep -c '^drm_dp_' || true)" -eq 0
  nm -u "$E/msm_drm.ko" | awk '{print $NF}' | LC_ALL=C sort > "$FV/undefined_v16.txt"
  nm -u "$OUT/phase2c_v15/evidence/msm_drm.ko" | awk '{print $NF}' | LC_ALL=C sort > "$FV/undefined_v15.txt"
  cmp "$FV/undefined_v16.txt" "$FV/undefined_v15.txt"
  nm -u "$OUT/phase2c_v15d4/evidence/msm_drm.ko" | awk '{print $NF}' | LC_ALL=C sort > "$FV/undefined_v15d4.txt"
  LC_ALL=C comm -13 "$FV/undefined_v15d4.txt" "$FV/undefined_v16.txt" > "$FV/undefined_added_v16_vs_v15d4.txt"
  LC_ALL=C comm -23 "$FV/undefined_v15d4.txt" "$FV/undefined_v16.txt" > "$FV/undefined_removed_v16_vs_v15d4.txt"
  cat "$FV/undefined_added_v16_vs_v15d4.txt"
  test ! -s "$FV/undefined_removed_v16_vs_v15d4.txt"
  test "$(wc -l < "$FV/undefined_added_v16_vs_v15d4.txt")" -eq 7
  while read -r sym; do
    [ -z "$sym" ] && continue
    if ! grep -qw "$sym" "$GKI_SYMVERS"; then
      if ! nm --defined-only "$OUT/phase2c_v15d4/work/verify_vendor/ramdisk/lib/modules/"*.ko 2>/dev/null | grep -qw "$sym"; then
        echo "missing provider for $sym" >&2; exit 1
      fi
    fi
  done < "$FV/undefined_added_v16_vs_v15d4.txt"
  echo 'undefined_symbol_set_unchanged_vs_v15=PASS; 7 additions vs v15D4 all have providers'
  readelf -p .modinfo "$E/msm_drm.ko" | grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' > /dev/null
  python3 - "$E/msm_drm.ko" "$OUT/phase2c_v15/evidence/msm_drm.ko" "$FV/fops_check_v16.txt" <<'PY'
import struct, subprocess, sys
new, old, report = sys.argv[1:4]
def fop_flags(path):
    data = open(path, "rb").read()
    nm = subprocess.check_output(["nm", "-an", path], text=True, errors="replace")
    addr = None
    for line in nm.splitlines():
        p = line.split()
        if len(p) >= 3 and p[2] == "fops": addr = int(p[0], 16)
    assert addr is not None
    shoff = struct.unpack_from("<Q", data, 0x28)[0]; shent = struct.unpack_from("<H", data, 0x3a)[0]
    shnum = struct.unpack_from("<H", data, 0x3c)[0]; shstr = struct.unpack_from("<H", data, 0x3e)[0]
    secs = []
    for i in range(shnum):
        off = shoff + i * shent
        name, typ, flags, saddr, soff, size = struct.unpack_from("<IIQQQQ", data, off)
        secs.append((name, saddr, soff, size))
    names = data[secs[shstr][2]:secs[shstr][2] + secs[shstr][3]]
    def sn(n): return names[n:names.find(bytes([0]), n)].decode()
    for name, saddr, soff, size in secs:
        if sn(name) == ".rodata" and saddr <= addr < saddr + size:
            return addr, data[soff + (addr - saddr) + 8]
    raise AssertionError(".rodata fops not found")
na, nb = fop_flags(new); oa, ob = fop_flags(old)
with open(report, "w") as f:
    print("new_fops_offset=0x%x new_fop_flags=0x%02x new_bit5=%d" % (na, nb, (nb >> 5) & 1), file=f)
    print("old_fops_offset=0x%x old_fop_flags=0x%02x old_bit5=%d" % (oa, ob, (ob >> 5) & 1), file=f)
    print("MSM_DRM_FOP_UNSIGNED_OFFSET=%s" % ("PASS" if nb == 0x20 else "FAIL"), file=f)
print(open(report).read(), end="")
assert nb == 0x20 and ob == 0x20
PY
  sha_expect "$E/qcom_va_minidump.ko" "$QCOM_SHA"
  strings -a "$E/qcom_va_minidump.ko" | grep -F 'display group default enable=1' > /dev/null
  echo 'V13_FOP_V14_SMMU_MEM_BUF_V15D2_DISPLAY_V15D4_CESTA_DIAGNOSTICS_RETAINED=PASS'
  echo
  echo '## 3. deliverable images and AVB'
  sha_expect "$OUT/phase2c_v16/vendor_boot_618_phase2c_v16.img" "$V16_PURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v16_avb.img" "$V16_AVB_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v16_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v16/vendor_boot_618_phase2c_v16.img")" -eq 11452416
  cmp -n 11452416 "$OUT/vendor_boot_618_phase2c_v16_avb.img" "$OUT/phase2c_v16/vendor_boot_618_phase2c_v16.img"
  rm -rf "$TMPDIR/avb_verify"; mkdir -p "$TMPDIR/avb_verify"
  cp "$OUT/vendor_boot_618_phase2c_v16_avb.img" "$TMPDIR/avb_verify/vendor_boot.img"
  "$AVBTOOL" info_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_info_final_v16.txt" 2>&1
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_verify_final_v16.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/avb_info_final_v16.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/avb_info_final_v16.txt"
  grep -Eq '^Original image size:[[:space:]]+11452416 bytes$' "$FV/avb_info_final_v16.txt"
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/avb_verify_final_v16.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$FV/avb_verify_final_v16.txt"
  cat "$FV/avb_info_final_v16.txt"
  cat "$FV/avb_verify_final_v16.txt"
  echo 'V16_AVB_VERIFY=PASS; NONE footer; 96 MiB partition'
  echo
  echo '## 4. historical images and evidence preservation'
  test "$(wc -l < "$E/prior_images.sha256")" -eq 45
  test "$(grep -c 'vendor_boot_618_phase2c_v16_avb.img' "$E/prior_images.sha256" || true)" -eq 0
  test "$(grep -c 'vendor_boot_618_phase2c_v15_avb.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'phase2c_v15/vendor_boot_618_phase2c_v15.img' "$E/prior_images.sha256" || true)" -eq 1
  (cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256") > "$FV/prior_images_check_v16.txt"
  test "$(grep -c ': OK$' "$FV/prior_images_check_v16.txt" || true)" -eq 45
  test "$(grep -c 'FAILED' "$FV/prior_images_check_v16.txt" || true)" -eq 0
  echo 'HISTORICAL_IMAGES_45=PASS'
  sha_expect "$OUT/vendor_boot_618_phase2c_v15_avb.img" "$V15_AVB_SHA"
  sha_expect "$OUT/phase2c_v15/vendor_boot_618_phase2c_v15.img" "$V15_PURE_SHA"
  sha_expect "$ROOT/PHASE2C_V15_REPORT.md" "$V15_REPORT_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15.txt" "$V15_FINAL_SHA"
  sha_expect "$ROOT/phase2c_v15_fix.patch" "$V15_PATCH_SHA"
  sha_expect "$OUT/phase2c_v15/evidence/msm_drm.ko" "$OLD_MSM_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" "$V15D4_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img" "$V15D4_PURE_SHA"
  sha_expect "$ROOT/PHASE2C_V15D4_REPORT.md" "$V15D4_REPORT_SHA"
  sha_expect "$ROOT/PHASE2C_V15D4_ANALYSIS.md" "$V15D4_ANALYSIS_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15d4.txt" "$V15D4_FINAL_SHA"
  sha_expect "$ROOT/phase2c_v15d4_delta_from_v15d3.patch" "$V15D4_PATCH_SHA"
  sha_expect "$OUT/phase2c_v15d4/evidence/msm_drm.ko" "$V15D4_MSM_SHA"
  sha_expect "$OUT/phase2c_v15/evidence/prior_phase2c_v15_report_stopped_20261216.md" "$OLD_STOPPED_V15_REPORT_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d3_avb.img" "$V15D3_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d3/vendor_boot_618_phase2c_v15d3.img" "$V15D3_PURE_SHA"
  sha_expect "$ROOT/PHASE2C_V15D3_REPORT.md" "$V15D3_REPORT_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15d3.txt" "$V15D3_FINAL_SHA"
  sha_expect "$ROOT/phase2c_v15d3_delta_from_v15d2.patch" "$V15D3_PATCH_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d2_avb.img" "$V15D2_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img" "$V15D2_PURE_SHA"
  sha_expect "$ROOT/PHASE2C_V15D2_REPORT.md" "$V15D2_REPORT_SHA"
  sha_expect "$ROOT/PHASE2C_V15D2_ANALYSIS.md" "$V15D2_ANALYSIS_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15d2.txt" "$V15D2_FINAL_SHA"
  sha_expect "$ROOT/phase2c_v15d2_delta_from_v15d.patch" "$V15D2_PATCH_SHA"
  sha_expect "$OUT/phase2c_v15d2/evidence/qcom_va_minidump.ko" "$QCOM_SHA"
  sha_expect "$OUT/phase2c_v15d2_capture/rawdump_v15d2.bin" "$V15D2_RAWD_SHA"
  sha_expect "$OUT/phase2c_v15d2_capture/kva_dump_v15d2.elf" "$V15D2_KVA_SHA"
  sha_expect "$OUT/phase2c_v15d2_capture/rawdump_v15d2_strings.txt" "$V15D2_STR_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$V14_AVB_SHA"
  sha_expect "$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img" "$V14_PURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$V13_AVB_SHA"
  sha_expect "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img" "$V13_PURE_SHA"
  sha_expect "$OUT/vendor_dlkm_618_v7.img" "$DLKM_SHA"
  echo 'V15_V15D4_V15D3_V15D2_EVIDENCE_PRESERVED=PASS'
  echo
  echo '## 5. DTB / fstab / bootconfig and ramdisk payload'
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v16_avb.img" "$TMPDIR/v16_final"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15_avb.img" "$TMPDIR/v15_ref"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$TMPDIR/v14_ref"
  unpack_vendor "$STOCK" "$TMPDIR/stock"
  cmp "$TMPDIR/stock/dtb" "$TMPDIR/v16_final/dtb"
  cmp "$TMPDIR/v15_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v16_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v14_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v16_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v15_ref/bootconfig" "$TMPDIR/v16_final/bootconfig"
  cmp "$TMPDIR/v14_ref/bootconfig" "$TMPDIR/v16_final/bootconfig"
  test "$(wc -l < "$TMPDIR/v16_final/bootconfig")" -eq 7
  test "$(tail -n1 "$TMPDIR/v16_final/bootconfig")" = 'androidboot.selinux=permissive'
  if grep -Fq 'delay_sec=95' "$E/vendor_boot_mkbootimg_v16.txt"; then echo 'v16 image carries delay_sec=95' >&2; exit 1; fi
  test "$(find "$TMPDIR/v16_final/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
  sha_expect "$TMPDIR/v16_final/ramdisk/lib/modules/msm_drm.ko" "$NEW_MSM_SHA"
  sha_expect "$TMPDIR/v16_final/ramdisk/lib/modules/qcom_va_minidump.ko" "$QCOM_SHA"
  echo 'DTB_FSTAB_BOOTCONFIG=V15_AND_V14_MATCH; 7 bootconfig lines; no delay_sec=95'
  python3 - "$TMPDIR/v15_ref/ramdisk" "$TMPDIR/v16_final/ramdisk" "$OLD_MSM_SHA" "$NEW_MSM_SHA" "$QCOM_SHA" "$FV/module_delta_v15_to_v16.txt" <<'PY'
import hashlib, os, sys
base, new, old_msm, new_msm, qcom, report = sys.argv[1:7]
def h(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, "rb").read()).hexdigest()
    return out
a, b = h(base), h(new)
changed = sorted(k for k in b if a.get(k) != b[k]); added = sorted(set(b) - set(a)); removed = sorted(set(a) - set(b))
assert not added and not removed, (added, removed)
assert len(a) == len(b) == 194, (len(a), len(b))
assert changed == ["lib/modules/msm_drm.ko"], changed
assert a["lib/modules/msm_drm.ko"] == old_msm and b["lib/modules/msm_drm.ko"] == new_msm
assert a["lib/modules/qcom_va_minidump.ko"] == b["lib/modules/qcom_va_minidump.ko"] == qcom
m = os.path.join(new, "lib/modules"); mods = sorted(x for x in os.listdir(m) if x.endswith(".ko"))
assert len(mods) == 187 and not [x for x in os.listdir(m) if x.startswith("k90")]
for mf in ("modules.alias", "modules.softdep", "modules.dep", "modules.load", "modules.load.recovery"):
    assert open(os.path.join(m, mf), "rb").read() == open(os.path.join(base, "lib/modules", mf), "rb").read(), mf
load = [x.rstrip() for x in open(os.path.join(m, "modules.load")).read().splitlines() if x.strip()]
assert len(load) == 187 and len(set(load)) == 187 and set(load) == set(mods)
assert load.index("minidump.ko") < load.index("qcom_va_minidump.ko") < load.index("msm_drm.ko")
assert all(a["lib/modules/" + x] == b["lib/modules/" + x] for x in mods if x != "msm_drm.ko")
with open(report, "w") as f:
    print("ramdisk_files=194", file=f)
    print("changed_files=1", file=f)
    print("changed=lib/modules/msm_drm.ko", file=f)
    print("old_msm_drm_sha256=" + old_msm, file=f)
    print("new_msm_drm_sha256=" + new_msm, file=f)
    print("qcom_va_sha256=" + qcom, file=f)
    print("qcom_va_unchanged=PASS", file=f)
    print("module_count=187", file=f)
    print("modules_metadata_unchanged=PASS", file=f)
    print("other_186_modules_unchanged=PASS", file=f)
    print("modules_load_order_minidump_before_qcom_va_before_msm_drm=PASS", file=f)
    print("MODULE_DELTA_V15_TO_V16=PASS", file=f)
print(open(report).read(), end="")
PY
  echo
  echo '## 6. closures: standalone 187 and merged 190'
  E_STAND="$E/standalone_closure_v16/evidence/summary.json"
  E_MERGED="$E/merged_closure_v16/evidence/summary.json"
  cat "$E/standalone_closure_v16.log"; cat "$E/merged_closure_v16.log"
  rm -rf "$TMPDIR/vendor_dlkm"; mkdir -p "$TMPDIR/vendor_dlkm"
  "$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$FV/vendor_dlkm_extract_v16.log" 2>&1
  python3 - "$E_STAND" "$E_MERGED" "$TMPDIR/v16_final/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$NEW_MSM_SHA" "$QCOM_SHA" "$FV" "$OUT/phase2c_v15/evidence/standalone_closure_v15/evidence/final_modules.tsv" <<'PY'
import hashlib, json, os, sys
st, mg, payload_dir, dlkm_dir, msm_sha, qcom_sha, FV, old_closure = sys.argv[1:9]
TAB = chr(9)
def hs(d): return {f: hashlib.sha256(open(os.path.join(d, f), "rb").read()).hexdigest() for f in os.listdir(d) if f.endswith(".ko")}
def closed(path):
    rows = open(path).read().splitlines()[1:]
    return {r.split(TAB)[0]: r.split(TAB)[4] for r in rows}
payload = hs(payload_dir); dl = hs(dlkm_dir)
assert len(payload) == 187 and len(dl) == 3, (len(payload), len(dl))
for kind, path, total, expected in (("standalone", st, 187, payload), ("merged", mg, 190, {**payload, **dl})):
    j = json.load(open(path))
    assert j["module_counts"]["total"] == total, (kind, j["module_counts"])
    assert len(j["load_order"]) == total
    assert j["unresolved_count"] == 0 and not j["unresolved"]
    assert j["crc_mismatch_count"] == 0 and not j["crc_mismatches"]
    assert not j["bad_vermagic"]
    assert j["undef_without_version_count"] == 0
    assert j["duplicate_exports_count"] == 0
    c = closed(os.path.join(os.path.dirname(path), "final_modules.tsv"))
    assert len(c) == total, (kind, len(c))
    assert c == expected, (kind, sorted(set(c) ^ set(expected)))
    assert c["msm_drm.ko"] == msm_sha, (kind, c["msm_drm.ko"])
    assert c["qcom_va_minidump.ko"] == qcom_sha, (kind, c["qcom_va_minidump.ko"])
    assert j["load_order"].index("minidump.ko") < j["load_order"].index("qcom_va_minidump.ko") < j["load_order"].index("msm_drm.ko")
    print(kind, "total", total, "final_set_equals_payload=PASS", "msm=" + c["msm_drm.ko"])
old = closed(old_closure); new = closed(os.path.join(os.path.dirname(st), "final_modules.tsv"))
assert len(old) == len(new) == 187 and set(old) == set(new)
changed = sorted(k for k in old if old[k] != new[k])
assert changed == ["msm_drm.ko"], changed
with open(os.path.join(FV, "closure_delta_v15_to_v16.txt"), "w") as f:
    print("v15_total=187 v16_total=187 added=0 removed=0", file=f)
    print("changed_module=msm_drm.ko", file=f)
    print("v15_msm_drm_sha256=" + old["msm_drm.ko"], file=f)
    print("v16_msm_drm_sha256=" + new["msm_drm.ko"], file=f)
    print("all_other_186_modules_identical=PASS", file=f)
    print("CLOSURE_DELTA=PASS", file=f)
print("closure_187_190=PASS")
PY
  cat "$FV/closure_delta_v15_to_v16.txt"
  echo 'known residual: missing_meta_deps remains sched-walt entries; unresolved/crc/vermagic/undef/duplicate are zero'
  echo
  echo '## 7. QEMU 6.18 smoke'
  test -f "$E/qemu_phase2c_v16_187.run.txt"; test -f "$E/qemu_phase2c_v16_187.log"
  cat "$E/qemu_phase2c_v16_187.run.txt"
  grep -F 'Smoke completed : True' "$E/qemu_phase2c_v16_187.run.txt" > /dev/null
  grep -Eq '^Modules PASS[[:space:]]*: 187$' "$E/qemu_phase2c_v16_187.run.txt"
  grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$E/qemu_phase2c_v16_187.run.txt"
  grep -Eq '^Kernel findings[[:space:]]*: 0$' "$E/qemu_phase2c_v16_187.run.txt"
  grep -F 'VERDICT: PASS' "$E/qemu_phase2c_v16_187.run.txt" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v16_187.log" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/qcom_va_minidump.ko' "$E/qemu_phase2c_v16_187.log" > /dev/null
  grep -F '[SMOKE_DONE] pass=187 fail=0' "$E/qemu_phase2c_v16_187.log" > /dev/null
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_phase2c_v16_187.log" || true)" -eq 187
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_phase2c_v16_187.log" || true)" -eq 0
  cmp "$E/qemu_phase2c_v16_187.modules.load" "$TMPDIR/v16_final/ramdisk/lib/modules/modules.load"
  rm -rf "$TMPDIR/qemu_init"; mkdir -p "$TMPDIR/qemu_init"
  (cd "$TMPDIR/qemu_init" && zcat "$ROOT/test_env/qemu_618/out/initramfs_smoke.cpio.gz" | cpio -idmu --quiet)
  sha_expect "$TMPDIR/qemu_init/modules/msm_drm.ko" "$NEW_MSM_SHA"
  sha_expect "$TMPDIR/qemu_init/modules/qcom_va_minidump.ko" "$QCOM_SHA"
  cmp "$TMPDIR/qemu_init/modules/load.order" "$TMPDIR/v16_final/ramdisk/lib/modules/modules.load"
  echo 'QEMU_187_SMOKE=PASS; image payload and modules.load match; QEMU does not exercise device-tree display probes'
  echo
  echo '## 8. root-cause/fix declaration and final artifacts'
  echo 'V15_REAL_DEVICE_WB1_BOUND=yes; V15_REAL_DEVICE_WB2_BOUND=yes; V15_REAL_DEVICE_DP_STUB_PROBE=absent; V15_REAL_DEVICE_DISPCC_SYNC_STATE_SUCCESS=absent'
  echo 'ROOT_CAUSE=dp_pll has no matching driver; fw_devlink.strict=1 keeps af54000.qcom,dp_display deferred; stub probe and dispcc sync_state never run'
  echo 'V16_FIX=add qcom,dp-pll-3nm-v1 compatible to bind-only msm_dp_bind_stub match; probe log and no-hardware behavior unchanged'
  echo 'DP_PLL_DRIVER_REAL_SOURCE=msm/dp/dp_pll.c:205 (full DP remains disabled)'
  echo 'CONTROL_FLOW=unchanged; no -EBUSY masking, timeout/panic change, or msm_dss_enable_clk timing change'
  echo 'V13_V14_V15D4_PRESERVED=yes; v13 FOP flags remain 0x20; msm_drv.c hash unchanged; v14 has_smmu/mem_buf_dev kept; v15D4 cesta diagnostics retained'
  echo 'V15_CAPTURE_PENDING_NOTE=v15 rawdump pending lines are absent and successful dispcc sync_state is also absent; pending disappearance alone must not be treated as success'
  echo 'REAL_DEVICE_VALIDATION=PENDING; no device connection, no adb/fastboot, no flashing, no new rawdump/KVA'
  echo 'DEVICE_ACCEPTANCE_POINTS=probe log for both 88eb000.qcom,dp_pll and af54000.qcom,dp_display; disp_cc-sun sync_state success line; no DP/WB pending lines; Cesta mode2/GDSC success; no -16/timeout/panic'
  echo 'QCOM_VA_UNCHANGED=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f'
  echo 'NO_DEVICE_ACCESS=yes'
  sha256sum "$OUT/vendor_boot_618_phase2c_v16_avb.img" "$OUT/phase2c_v16/vendor_boot_618_phase2c_v16.img" "$E/msm_drm.ko" "$E/qcom_va_minidump.ko" phase2c_v16_fix.patch "$E/build_command_v16.txt" "$E/phase2c_v16_validation.txt" "$E/analysis/dp_pll_fw_devlink_audit.txt" > "$FV/final_artifact_hashes_v16.txt"
  cat "$FV/final_artifact_hashes_v16.txt"
  echo
  echo 'FINAL_VERIFICATION_V16=PASS'
} > "$TMP" 2>&1
cat "$TMP"
cp "$TMP" "$ROOT/final_verification_phase2c_v16.txt"
cp "$TMP" "$E/final_verification_phase2c_v16.txt"
echo "FINAL_VERIFICATION_SHA256=$(sha256sum "$ROOT/final_verification_phase2c_v16.txt" | awk '{print $1}')"
