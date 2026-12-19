#!/usr/bin/env bash
# Phase 2C-v15 offline final verification. No device access.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v15/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v15_final_verify
TMP="$TMPDIR/final_verification_phase2c_v15.txt"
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
V15D4_CAPTURE="$OUT/phase2c_v15d4_capture"
BASE="$E/pre_v15/vendor/qcom/opensource/display-drivers"
NEW_MSM_SHA=2bab24c110bafdf32a28ff4b55676114f5da793a476f17ac7c0b15ae300ff580
OLD_MSM_SHA=eed3a9e8aa89b5ee8752215c5a26a663cde26eabefdcbef48602088cb97a9a30
QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
V15_AVB_SHA=b91d5e75edfca1a61e72eb7ee33810b1e13c88650d8ecac0cfefe3e0b499b024
V15_PURE_SHA=103f8bf41d913e4f2b41618d0a2ceed9b69f60bcea2a0c1d26bc1a5cba2fbdb0
V15D4_AVB_SHA=295869009fb9670b16d897ae1fa2822cf447efbf1f635d970d5797c3648df81c
V15D4_PURE_SHA=4c369a20b8b0b17474e92a30e9b12af19588a7f2b0b48efbc551148dce7733dc
V15D4_FINAL_SHA=d185a8c2e237cc4fa077d5499d8b4edb811ef68a0c264c36ab8bc4d28f9a5c08
V15D4_REPORT_SHA=310c422bf686f70033ad2f54e211ec7f04922e51e65f8564b9d332eff423e7ed
V15D4_ANALYSIS_SHA=24468c3f60108f2bed6881f8835a597dbb6d9e427d879824fad231a52d08fd16
V15D4_PATCH_SHA=d9e5cd95a968267e1202e154e80b98363707ec53a0ce57d2ed11914907cc10f5
V15_PATCH_SHA=f36c70258836abd70fc52f094f144c1ca5a0cdc8c1701502b93463491e3fdf00
CUR_SUN_BZL_SHA=ee7ca08a16a615ed0c7e3ee391ec2bea09caee0861b70ddbcf6e10e4a25f7b2c
CUR_DISPLAY_MODULES_SHA=9d457775e9c5357330b9fc0fec9558f76a7ba060242e212420b6d601ab2a1fbc
CUR_MSM_DRV_H_SHA=240d4c7fb39f2c3c75796f674a5b21c17ee2e93bad855d2ef09c4e02f6679894
CUR_SDE_WB_SHA=eb79421db306e31b7244b5dd6b5574b6884a3e0645527920a98c9121d4d24d77
CUR_SDE_ENCODER_WB_SHA=de2c42cee2d7f792d68bbcd05a24d5d1c4ad4c7ab44e123038f27d2ee0f29cc5
CUR_DP_STUB_SHA=6e052fd649c4c97879b396e33e390b20e9d8696cbfc411bfee444cf07358fc43
V15D4_CESTA_SHA=35c834e5fee6ba95c2a56660d8bd76a83d19876cb2d87cfcd30a447597a96258
V15D4_CESTA_H_SHA=dd9c1519095ac0bd77dfac61bd92b605b9c75497e8acfc37d7cf695e56baea61
V14_SRC_DRV_SHA=f0bb14545c598ce51d7f47c6bdd2432c36b6cd4683eee3b6f657798e45d1fd0e
V14_SRC_SMMU_SHA=1438a7ae4ebf636a6a3c605b06dbffb7657214cbd8ce0453b412bef006c1aa19
QCOM_SRC_SHA=759c7f1edba61f85394cf682cc181b0c92f80c59323e730e8fe9e6dd73b464b3
STOCK_66_MSM_SHA=f497b25341f13ada47c905e956ea2eaf53aa8e6672b5809e75b343cf642802bd
STOCK_66_DISASM_SHA=fe7bb13773d25a7e5e1d31f5bd7c5795c3e34fd82849e7ce847c4ec4c50224f9
V15_AUDIT_SHA=595bab605ebf2c0da6134b7e4f14568298345aadf6c9a15cb81b2d62272c63d5
V15_DP_MISSING_SHA=d4b227e4edbd57a26e0fec0b65f7dbd8726cdb43b7002cd71b27716da0cfb619
OLD_STOPPED_V15_REPORT_SHA=5f28dab7f5e4149b1e6c739dbdb0535d68f4d3e4166010bf861d7e6d62fd3efa
BASE_SUN_BZL_SHA=3a696e399efd2d2deeda7a76ff6044dc158b7eff0f28c4c85e62e28cd6df876c
BASE_MSM_DRV_H_SHA=012a6c7d762f5fbc34af6d5df1573b6f1a3e3cd239d72783f0af3f9a0889b0a8
BASE_DISPLAY_MODULES_SHA=9f9675a8e410cdace21a9c2f123d4454748ba7a10057f397cbaf698f92ff850b
BASE_SDE_WB_SHA=d3dcca80d45144714cfe5f445f3fb1f11efa2093b0f8c9e16f843bac2e32dabb
BASE_SDE_ENCODER_WB_SHA=c5be5a6b977f90131a7858ffcace69e69db2d454ec939d6d2a77e0434be0df44
V15D2_AVB_SHA=6bfd793ad75bf58741086b7de5572b4efcdecc979fdb67a1b10a487e1fc6f5e2
V15D2_PURE_SHA=debbc31dbf1584176cbeca92526e8bdd29632c9144470a7cca95a3f4c99a3146
V15D2_REPORT_SHA=2ed4fe42abbd4d1a7eeb57dba590ce79ae2ea458a95c8ab8abcaabf2468972a1
V15D2_FINAL_SHA=10832d7c8e373cf81479118954d4b0f790b339edf97090bda2b2bad5de603e22
V15D2_PATCH_SHA=d6f58df655c29a94680b2c6954f51f7a7a58f1580c88f697e5b8a58d4dc1f63c
V15D2_ANALYSIS_SHA=6573d7d817bde314674bf4359e17d19ba97bc73063422d6ad83c097a2835789c
V15D2_RAWD_SHA=53063bab30daf7d284859ef759643ba141163e503ab257856d093fba1305058c
V15D2_KVA_SHA=6164d891d5114d5dd191aa24b229bab63ecef4e0a4d6efbe0c4a629d284abc34
V15D2_STR_SHA=c9f70f8b27d5161020d0813cf482ac0c8d6e7c8508b7e7cf82e353b7cb1e63b4
V15D3_AVB_SHA=11c90f4261f1224828276472a94ada00f23782e28e196bc04afa0a3e01bd4786
V15D3_PURE_SHA=7c71645a8cfc657a31de0a3f74d18df963ffbb779cc76713560009b491f66c42
V15D3_FINAL_SHA=0a0da0d4c97b079a8e3ac6b7947ed0f44c593ec2e91bf3a5b079107f49735e6f
V15D3_REPORT_SHA=6911ed64530588f3159a94b237677c391089f65a111c04f25e70f5d53fc1169d
V15D3_PATCH_SHA=3a8f93e9c010e26df0e6134ecd4c1ec76ebd62349c3b5f8c9ad9f4ebcf4e5bc6
V14_AVB_SHA=2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279
V14_PURE_SHA=b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
test "$TMPDIR" = "/tmp/phase2c_v15_final_verify"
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
  echo 'Phase 2C-v15 root-cause fix final verification'
  echo 'offline only: no device connection, no adb, no fastboot, no flashing'
  echo
  echo '## 0. display-only build, source scope and patch'
  grep -F 'Analyzed target //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers' "$OUT/phase2c_v15_build.log" > /dev/null
  grep -F 'Build completed successfully' "$OUT/phase2c_v15_build.log" > /dev/null
  grep -F '3 total actions' "$OUT/phase2c_v15_build.log" > /dev/null
  cat "$E/build_command_v15.txt"
  sha_expect "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" "$NEW_MSM_SHA"
  test "$(stat -c %s "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko")" -eq 4290296
  readelf -n "$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" | grep -F 'Build ID: d61683477da881d8771101c06df410bf2f27c1db' > /dev/null
  sha_expect "$AOSP/bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko" "$QCOM_SHA"
  sha_expect phase2c_v15_fix.patch "$V15_PATCH_SHA"
  test "$(grep -c '^--- ' phase2c_v15_fix.patch)" -eq 6
  test "$(grep -c '^@@' phase2c_v15_fix.patch)" -eq 9
  test "$(grep -c '^+++ b/' phase2c_v15_fix.patch)" -eq 6
  grep -Fq '+++ b/vendor/qcom/opensource/display-drivers/msm/dp/dp_bind_stub.c' phase2c_v15_fix.patch
  TMPPATCH="$TMPDIR/patch_delta"
  mkdir -p "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/dp" "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/sde" "$TMPPATCH/vendor/qcom/opensource/display-drivers/targets"
  for f in targets/sun.bzl display_modules.bzl msm/msm_drv.h msm/sde/sde_wb.c msm/sde/sde_encoder_phys_wb.c; do
    mkdir -p "$TMPPATCH/vendor/qcom/opensource/display-drivers/$(dirname "$f")"
    cp "$BASE/$f" "$TMPPATCH/vendor/qcom/opensource/display-drivers/$f"
  done
  test ! -e "$TMPPATCH/vendor/qcom/opensource/display-drivers/msm/dp/dp_bind_stub.c"
  (cd "$TMPPATCH" && patch -p1 --no-backup-if-mismatch < "$ROOT/phase2c_v15_fix.patch") > "$FV/patch_apply_v15.txt" 2>&1
  for f in targets/sun.bzl display_modules.bzl msm/msm_drv.h msm/sde/sde_wb.c msm/sde/sde_encoder_phys_wb.c msm/dp/dp_bind_stub.c; do
    cmp "$TMPPATCH/vendor/qcom/opensource/display-drivers/$f" "$DRV/$f"
  done
  cat "$FV/patch_apply_v15.txt"
  echo 'PATCH_APPLY_TO_V15D4_BASELINE=PASS; 6 files, 9 hunks'
  sha_expect "$DRV/targets/sun.bzl" "$CUR_SUN_BZL_SHA"
  sha_expect "$DRV/display_modules.bzl" "$CUR_DISPLAY_MODULES_SHA"
  sha_expect "$DRV/msm/msm_drv.h" "$CUR_MSM_DRV_H_SHA"
  sha_expect "$DRV/msm/sde/sde_wb.c" "$CUR_SDE_WB_SHA"
  sha_expect "$DRV/msm/sde/sde_encoder_phys_wb.c" "$CUR_SDE_ENCODER_WB_SHA"
  sha_expect "$DRV/msm/dp/dp_bind_stub.c" "$CUR_DP_STUB_SHA"
  sha_expect "$DRV/msm/sde_cesta.c" "$V15D4_CESTA_SHA"
  sha_expect "$DRV/msm/sde_cesta.h" "$V15D4_CESTA_H_SHA"
  sha_expect "$DRV/msm/msm_drv.c" "$V14_SRC_DRV_SHA"
  sha_expect "$DRV/msm/msm_smmu.c" "$V14_SRC_SMMU_SHA"
  sha_expect "$AOSP/soc-repo/drivers/soc/qcom/qcom_va_minidump.c" "$QCOM_SRC_SHA"
  grep -Fq 'FOP_UNSIGNED_OFFSET' "$DRV/msm/msm_drv.c"
  grep -Fq 'has_smmu' "$DRV/msm/msm_smmu.c"
  grep -Fq 'CONFIG_QCOM_MEM_BUF_DEV' "$DRV/targets/sun.bzl"
  grep -Fq '"CONFIG_DRM_SDE_WB",' "$DRV/targets/sun.bzl"
  grep -Fq '"CONFIG_DRM_MSM_DP_BIND_STUB",' "$DRV/targets/sun.bzl"
  if grep -Fq '"CONFIG_DRM_MSM_DP",' "$DRV/targets/sun.bzl"; then echo 'full DP unexpectedly enabled' >&2; exit 1; fi
  grep -Fq '"CONFIG_DRM_MSM_DP_BIND_STUB" : [' "$DRV/display_modules.bzl"
  grep -Fq 'msm/dp/dp_bind_stub.c' "$DRV/display_modules.bzl"
  grep -Fxq -- '-DCONFIG_DRM_MSM_DP_BIND_STUB' "$E/msm_drm.cflags"
  grep -Fxq -- '-DCONFIG_DRM_SDE_WB' "$E/msm_drm.cflags"
  if grep -Fxq -- '-DCONFIG_DRM_MSM_DP' "$E/msm_drm.cflags"; then echo 'final cflags unexpectedly enable full DP' >&2; exit 1; fi
  grep -Fq 'static void sde_wb_remove' "$DRV/msm/sde/sde_wb.c"
  grep -Fq 'drm_get_format_info(dev, mode_cmd.pixel_format, mode_cmd.modifier[0])' "$DRV/msm/sde/sde_encoder_phys_wb.c"
  python3 - "$DRV/msm/dp/dp_bind_stub.c" <<'PY'
from pathlib import Path
import sys
t=Path(sys.argv[1]).read_text()
code=[]; in_block=False
for line in t.splitlines():
    s=line.strip()
    if s.startswith('/*'): in_block=True
    if not in_block: code.append(line)
    if '*/' in s: in_block=False
body='\n'.join(code)
for bad in ('component_add','clk_get','clk_prepare','clk_enable','regulator_get','ioremap','readl','writel','pm_runtime','usb_','drm_'):
    assert bad not in body, bad
assert '.compatible = "qcom,dp-display"' in t
assert 'return 0;' in t
assert 'dev_info(&pdev->dev, "bound only for dispcc sync_state (full DP disabled)\\n")' in t
assert 'platform_driver_register(&msm_dp_bind_stub_driver)' in t
print('dp_bind_stub: no hardware/clock/regulator/DRM/component/USB access in code')
PY
  echo 'SOURCE_SCOPE=targets/sun.bzl, display_modules.bzl, msm_drv.h, sde_wb.c, sde_encoder_phys_wb.c, new dp_bind_stub.c'
  echo 'CONFIG_DRM_SDE_WB=enabled; CONFIG_DRM_MSM_DP=off; CONFIG_DRM_MSM_DP_BIND_STUB=local shim on'
  echo 'WB_API_ADAPTATIONS=sde_wb_remove void; drm_get_format_info 3-arg API'
  echo 'FULL_DP_NOT_LINKED=yes (no drm_dp_* undefined symbols in final msm_drm.ko)'
  echo
  echo '## 1. Root-cause verification: stock 6.6 disassembly and v15D4 rawdump'
  (cd "$V15D4_CAPTURE" && sha256sum -c CAPTURE_MANIFEST.sha256) > "$FV/capture_manifest_check_v15.txt"
  cat "$FV/capture_manifest_check_v15.txt"
  RAW="$V15D4_CAPTURE/rawdump_v15d4_strings.txt"
  test "$(grep -c 'disp_cc-sun af00000.clock-controller: sync_state() pending due to' "$RAW" || true)" -eq 3
  test "$(grep -c 'disp_cc-sun af00000.clock-controller: sync_state$' "$RAW" || true)" -eq 0
  grep -Fq 'disp_cc-sun af00000.clock-controller: sync_state() pending due to af54000.qcom,dp_display' "$RAW"
  grep -Fq 'disp_cc-sun af00000.clock-controller: sync_state() pending due to soc:qcom,wb-display@1' "$RAW"
  grep -Fq 'disp_cc-sun af00000.clock-controller: sync_state() pending due to soc:qcom,wb-display@2' "$RAW"
  grep -Eq 'disp_cc_mx-sun .*: sync_state$' "$RAW"
  grep -Eq 'gpu_cc-sun .*: sync_state$' "$RAW"
  grep -Fq 'genpd=disp_cc_mdss_core_gdsc status=on' "$RAW"
  grep -Fq 'SDE_DIAG cesta_gdsc_snapshot: checkpoint=pre_clk gdscr=0xfa22f802 gdsc_cfg=0x4070000 gdsc_ok=1 checkpoint=post_clk gdscr=0xfa22f802 gdsc_cfg=0x4070000 gdsc_ok=1 checkpoint=post_check gdscr=0xfa22f802 gdsc_cfg=0x4070000 gdsc_ok=1' "$RAW"
  echo 'V15D4_RUNTIME_EVIDENCE: disp_cc-sun has 3 pending consumers (DP + WB1 + WB2), 0 successful sync_state lines; GDSC remains ON'
  sha_expect "$E/analysis/dispcc_consumer_audit.txt" "$V15_AUDIT_SHA"
  cat "$E/analysis/dispcc_consumer_audit.txt"
  grep -Fq 'pending_count=3' "$E/analysis/dispcc_consumer_audit.txt"
  grep -Fq 'disp_cc_sun_success_sync_state_count=0' "$E/analysis/dispcc_consumer_audit.txt"
  echo 'OTHER_DISPCC_CONSUMERS=all active non-pending consumers already bound; disabled mmrm-test and dsi-display-secondary excluded'
  sha_expect "$OUT/phase2c_v15/evidence/analysis/stock_6.6_msm_drm.ko" "$STOCK_66_MSM_SHA"
  sha_expect "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" "$STOCK_66_DISASM_SHA"
  nm -an "$E/analysis/stock_6.6_msm_drm.ko" | grep -F '0000000000136d10 T sde_cesta_resource_disable' > /dev/null
  grep -F '136e14:' "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" | grep -F 'mov	w2, wzr' > /dev/null
  grep -F '136e18:' "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" | grep -F 'bl	d6584 <msm_dss_enable_clk>' > /dev/null
  grep -F '136e48:' "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" | grep -F 'tbnz	w0, #12' > /dev/null
  grep -F '1372d4:' "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" | grep -F '#-16' > /dev/null
  grep -F '137204:' "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" | grep -F '#500' > /dev/null
  test "$(grep -c 'bl	0 <__const_udelay>' "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" || true)" -eq 10
  python3 - "$E/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt" <<'PY'
import re,sys
t=open(sys.argv[1]).read().splitlines()
def one(pat):
    m=[l for l in t if re.search(pat,l)]
    assert len(m)==1,(pat,len(m))
    return int(m[0].split(':')[0].strip(),16)
call=one(r'bl\s+d6584 <msm_dss_enable_clk>')
test=one(r'136e48:.*tbnz\s+w0, #12')
first_loop=one(r'136e54:.*__const_udelay')
assert call < test < first_loop, (hex(call),hex(test),hex(first_loop))
print('STOCK_6.6_ORDER: msm_dss_enable_clk(false) at 0x%x, first BIT(12) test at 0x%x; clock disable precedes mode2 poll' % (call,test))
PY
  echo 'STOCK_6.6_POLLING=10 status tests and 10 50us delays; failure path returns -16; success-path usleep_range(500,510)'
  echo 'STOCK_6.6_ORDER_CONFIRMED=yes; changing clock-disable order would deviate from stock, not restore it'
  echo
  echo '## 2. WB enable and DP missing-symbol investigation'
  sha_expect "$E/analysis/dp_missing_symbols.txt" "$V15_DP_MISSING_SHA"
  cat "$E/analysis/dp_missing_symbols.txt"
  test "$(grep -c 'Module.symvers_exports=0' "$E/analysis/dp_missing_symbols.txt" || true)" -eq 15
  test "$(grep -c 'drm_dp_' "$GKI_SYMVERS" || true)" -eq 0
  if grep -Fq 'drm_display_helper' "$OUT/phase2c_v15d4/work/verify_vendor/ramdisk/lib/modules/modules.load"; then echo 'unexpected drm_display_helper in base modules.load' >&2; exit 1; fi
  grep -n -E 'error:' "$E/analysis/trial_wb_build.log" | head -5 || true
  grep -F 'Build completed successfully' "$E/analysis/trial_wb_fixed_build.log" > /dev/null
  grep -n -E 'error:' "$E/analysis/trial_wb_dp_build.log" | head -8 || true
  grep -n 'ERROR: modpost: "drm_dp_' "$E/analysis/trial_wb_dp_fixed_build.log" | head -15 || true
  echo 'WB_ROUTE=normal SDE WB driver enabled after 2 API compatibility fixes; compiles and loads with no missing symbols'
  echo 'DP_ROUTE=full DP rejected: GKI Module.symvers exports 0 drm_dp_* symbols; 15 helpers missing, drm_display_helper not in image'
  echo 'DP_SHIM=bind-only qcom,dp-display driver, no hardware/clock/regulator/DRM/component/USB access'
  echo
  echo '## 3. Final msm_drm.ko contents and provider checks'
  sha_expect "$E/msm_drm.ko" "$NEW_MSM_SHA"
  echo 'new_msm_drm_size='$(stat -c %s "$E/msm_drm.ko")
  echo 'new_msm_drm_build_id='$(readelf -n "$E/msm_drm.ko" | sed -n 's/.*Build ID: //p')
  for s in 'bound only for dispcc sync_state (full DP disabled)' 'SDE_DIAG cesta_fail_snapshot:' 'SDE_DIAG cesta_gdsc_snapshot:' 'SDE_DIAG power_disable_failure' 'SDE_DIAG kms_irq' 'diag mode2:' 'diag SCC[' 'diag sw_client' 'SDE_DIAG va_md_register' 'SDE_DIAG va_md_notify_handler'; do
    strings -a "$E/msm_drm.ko" | grep -F "$s" > /dev/null || { echo "missing string: $s" >&2; exit 1; }
  done
  nm "$E/msm_drm.ko" | grep -E ' t msm_dp_bind_stub_probe$| T dp_display_register$| T dp_display_unregister$| t sde_wb_probe$| t sde_wb_remove$| T sde_wb_register$| T sde_cesta_resource_disable$| U devm_ioremap$' > /dev/null
  if nm "$E/msm_drm.ko" | grep -Eq ' t dp_display_probe$| t dp_aux_| T dp_pll'; then echo 'full DP unexpectedly linked' >&2; exit 1; fi
  test "$(nm -u "$E/msm_drm.ko" | awk '{print $NF}' | grep -c '^drm_dp_' || true)" -eq 0
  nm -u "$E/msm_drm.ko" | awk '{print $NF}' | LC_ALL=C sort > "$FV/undefined_v15.txt"
  nm -u "$OUT/phase2c_v15d4/evidence/msm_drm.ko" | awk '{print $NF}' | LC_ALL=C sort > "$FV/undefined_v15d4.txt"
  LC_ALL=C comm -13 "$FV/undefined_v15d4.txt" "$FV/undefined_v15.txt" > "$FV/undefined_added_v15.txt"
  LC_ALL=C comm -23 "$FV/undefined_v15d4.txt" "$FV/undefined_v15.txt" > "$FV/undefined_removed_v15.txt"
  cat "$FV/undefined_added_v15.txt"
  test ! -s "$FV/undefined_removed_v15.txt"
  test "$(wc -l < "$FV/undefined_added_v15.txt")" -eq 7
  while read -r sym; do
    [ -z "$sym" ] && continue
    if ! grep -qw "$sym" "$GKI_SYMVERS"; then
      if ! nm --defined-only "$OUT/phase2c_v15d4/work/verify_vendor/ramdisk/lib/modules/"*.ko 2>/dev/null | grep -qw "$sym"; then
        echo "missing provider for $sym" >&2; exit 1
      fi
    fi
  done < "$FV/undefined_added_v15.txt"
  echo 'new_undefined_symbols=7; all provided by GKI/vmlinux or image modules'
  readelf -p .modinfo "$E/msm_drm.ko" | grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' > /dev/null
  python3 - "$E/msm_drm.ko" "$OUT/phase2c_v15d4/evidence/msm_drm.ko" "$FV/fops_check_v15.txt" <<'PY'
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
  sha_expect "$E/qcom_va_minidump.ko" "$QCOM_SHA"
  strings -a "$E/qcom_va_minidump.ko" | grep -F 'display group default enable=1' > /dev/null
  echo 'V15D2_DISPLAY_ENABLE_AND_V15D3_V15D4_DIAGNOSTICS_RETAINED=PASS'
  echo
  echo '## 4. Deliverable images and AVB'
  sha_expect "$OUT/vendor_boot_618_phase2c_v15_avb.img" "$V15_AVB_SHA"
  sha_expect "$OUT/phase2c_v15/vendor_boot_618_phase2c_v15.img" "$V15_PURE_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v15_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v15/vendor_boot_618_phase2c_v15.img")" -eq 11452416
  cmp -n 11452416 "$OUT/vendor_boot_618_phase2c_v15_avb.img" "$OUT/phase2c_v15/vendor_boot_618_phase2c_v15.img"
  rm -rf "$TMPDIR/avb_verify"; mkdir -p "$TMPDIR/avb_verify"
  cp "$OUT/vendor_boot_618_phase2c_v15_avb.img" "$TMPDIR/avb_verify/vendor_boot.img"
  "$AVBTOOL" info_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_info_final_v15.txt" 2>&1
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_verify_final_v15.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/avb_info_final_v15.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/avb_info_final_v15.txt"
  grep -Eq '^Original image size:[[:space:]]+11452416 bytes$' "$FV/avb_info_final_v15.txt"
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/avb_verify_final_v15.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$FV/avb_verify_final_v15.txt"
  cat "$FV/avb_info_final_v15.txt"
  cat "$FV/avb_verify_final_v15.txt"
  echo 'V15_AVB_VERIFY=PASS; NONE footer; 96 MiB partition' 
  echo
  echo '## 5. Historical images and evidence preservation'
  test "$(wc -l < "$E/prior_images.sha256")" -eq 43
  test "$(grep -c 'vendor_boot_618_phase2c_v15_avb.img' "$E/prior_images.sha256" || true)" -eq 0
  test "$(grep -c 'vendor_boot_618_phase2c_v15d4_avb.img' "$E/prior_images.sha256" || true)" -eq 1
  test "$(grep -c 'phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img' "$E/prior_images.sha256" || true)" -eq 1
  (cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256") > "$FV/prior_images_check_v15.txt"
  test "$(grep -c ': OK$' "$FV/prior_images_check_v15.txt" || true)" -eq 43
  test "$(grep -c 'FAILED' "$FV/prior_images_check_v15.txt" || true)" -eq 0
  echo 'HISTORICAL_IMAGES_43=PASS'
  sha_expect "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" "$V15D4_AVB_SHA"
  sha_expect "$OUT/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img" "$V15D4_PURE_SHA"
  sha_expect "$ROOT/PHASE2C_V15D4_REPORT.md" "$V15D4_REPORT_SHA"
  sha_expect "$ROOT/PHASE2C_V15D4_ANALYSIS.md" "$V15D4_ANALYSIS_SHA"
  sha_expect "$ROOT/final_verification_phase2c_v15d4.txt" "$V15D4_FINAL_SHA"
  sha_expect "$ROOT/phase2c_v15d4_delta_from_v15d3.patch" "$V15D4_PATCH_SHA"
  sha_expect "$OUT/phase2c_v15d4/evidence/msm_drm.ko" "$OLD_MSM_SHA"
  sha_expect "$E/prior_phase2c_v15_report_stopped_20261216.md" "$OLD_STOPPED_V15_REPORT_SHA"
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
  echo 'V15D4_AND_V15D3_AND_V15D2_EVIDENCE_PRESERVED=PASS'
  echo
  echo '## 6. DTB / fstab / bootconfig and ramdisk payload'
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15_avb.img" "$TMPDIR/v15_final"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v15d4_avb.img" "$TMPDIR/v15d4_ref"
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v14_avb.img" "$TMPDIR/v14_ref"
  unpack_vendor "$STOCK" "$TMPDIR/stock"
  cmp "$TMPDIR/stock/dtb" "$TMPDIR/v15_final/dtb"
  cmp "$TMPDIR/v15d4_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v15_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v14_ref/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v15_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v15d4_ref/bootconfig" "$TMPDIR/v15_final/bootconfig"
  cmp "$TMPDIR/v14_ref/bootconfig" "$TMPDIR/v15_final/bootconfig"
  test "$(wc -l < "$TMPDIR/v15_final/bootconfig")" -eq 7
  test "$(tail -n1 "$TMPDIR/v15_final/bootconfig")" = 'androidboot.selinux=permissive'
  if grep -Fq 'delay_sec=95' "$E/vendor_boot_mkbootimg_v15.txt"; then echo 'v15 image carries delay_sec=95' >&2; exit 1; fi
  test "$(find "$TMPDIR/v15_final/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
  sha_expect "$TMPDIR/v15_final/ramdisk/lib/modules/msm_drm.ko" "$NEW_MSM_SHA"
  sha_expect "$TMPDIR/v15_final/ramdisk/lib/modules/qcom_va_minidump.ko" "$QCOM_SHA"
  echo 'DTB_FSTAB_BOOTCONFIG=V14_AND_V15D4_MATCH; 7 bootconfig lines; no delay_sec=95'
  python3 - "$TMPDIR/v15d4_ref/ramdisk" "$TMPDIR/v15_final/ramdisk" "$OLD_MSM_SHA" "$NEW_MSM_SHA" "$QCOM_SHA" "$FV/module_delta_v15d4_to_v15.txt" <<'PY'
import hashlib, os, sys
base,new,old_msm,new_msm,qcom,report=sys.argv[1:7]
def h(root):
    out={}
    for dp,dn,fn in os.walk(root):
        for name in fn:
            p=os.path.join(dp,name); out[os.path.relpath(p,root)]=hashlib.sha256(open(p,'rb').read()).hexdigest()
    return out
a,b=h(base),h(new)
changed=sorted(k for k in b if a.get(k)!=b[k]); added=sorted(set(b)-set(a)); removed=sorted(set(a)-set(b))
assert not added and not removed,(added,removed)
assert len(a)==len(b)==194,(len(a),len(b))
assert changed==['lib/modules/msm_drm.ko'],changed
assert a['lib/modules/msm_drm.ko']==old_msm and b['lib/modules/msm_drm.ko']==new_msm
assert a['lib/modules/qcom_va_minidump.ko']==b['lib/modules/qcom_va_minidump.ko']==qcom
m=os.path.join(new,'lib/modules'); mods=sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods)==187 and not [x for x in os.listdir(m) if x.startswith('k90')]
for mf in ('modules.alias','modules.softdep','modules.dep','modules.load','modules.load.recovery'):
    assert open(os.path.join(m,mf),'rb').read()==open(os.path.join(base,'lib/modules',mf),'rb').read(),mf
load=[x.rstrip() for x in open(os.path.join(m,'modules.load')).read().splitlines() if x.strip()]
assert len(load)==187 and len(set(load))==187 and set(load)==set(mods)
assert load.index('minidump.ko')<load.index('qcom_va_minidump.ko')<load.index('msm_drm.ko')
assert all(a['lib/modules/'+x]==b['lib/modules/'+x] for x in mods if x!='msm_drm.ko')
with open(report,'w') as f:
    f.write('ramdisk_files=194\nchanged_files=1\nchanged=lib/modules/msm_drm.ko\n')
    f.write('old_msm_drm_sha256='+old_msm+'\nnew_msm_drm_sha256='+new_msm+'\n')
    f.write('qcom_va_sha256='+qcom+'\nqcom_va_unchanged=PASS\nmodule_count=187\nmodules_metadata_unchanged=PASS\n')
    f.write('other_186_modules_unchanged=PASS\nmodules_load_order_minidump_before_qcom_va_before_msm_drm=PASS\nMODULE_DELTA_V15D4_TO_V15=PASS\n')
print(open(report).read(),end='')
PY
  echo
  echo '## 7. Closures: standalone 187 and merged 190'
  E_STAND="$E/standalone_closure_v15/evidence/summary.json"
  E_MERGED="$E/merged_closure_v15/evidence/summary.json"
  cat "$E/standalone_closure_v15.log"; cat "$E/merged_closure_v15.log"
  rm -rf "$TMPDIR/vendor_dlkm"; mkdir -p "$TMPDIR/vendor_dlkm"
  "$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$FV/vendor_dlkm_extract_v15.log" 2>&1
  python3 - "$E_STAND" "$E_MERGED" "$TMPDIR/v15_final/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$NEW_MSM_SHA" "$QCOM_SHA" "$FV" "$OUT/phase2c_v15d4/evidence/standalone_closure_v15d4/evidence/final_modules.tsv" <<'PY'
import hashlib,json,os,sys
st,mg,payload_dir,dlkm_dir,msm_sha,qcom_sha,FV,old_closure=sys.argv[1:9]
TAB=chr(9)
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
def closed(path):
    rows=open(path).read().splitlines()[1:]
    return {r.split(TAB)[0]:r.split(TAB)[4] for r in rows}
payload=hs(payload_dir); dl=hs(dlkm_dir)
assert len(payload)==187 and len(dl)==3,(len(payload),len(dl))
for kind,path,total,expected in (('standalone',st,187,payload),('merged',mg,190,{**payload,**dl})):
    j=json.load(open(path))
    assert j['module_counts']['total']==total,(kind,j['module_counts'])
    assert len(j['load_order'])==total
    assert j['unresolved_count']==0 and not j['unresolved']
    assert j['crc_mismatch_count']==0 and not j['crc_mismatches']
    assert not j['bad_vermagic']
    assert j['undef_without_version_count']==0
    assert j['duplicate_exports_count']==0
    c=closed(os.path.join(os.path.dirname(path),'final_modules.tsv'))
    assert len(c)==total,(kind,len(c))
    assert c==expected,(kind,sorted(set(c)^set(expected)))
    assert c['msm_drm.ko']==msm_sha,(kind,c['msm_drm.ko'])
    assert c['qcom_va_minidump.ko']==qcom_sha,(kind,c['qcom_va_minidump.ko'])
    assert j['load_order'].index('minidump.ko')<j['load_order'].index('qcom_va_minidump.ko')<j['load_order'].index('msm_drm.ko')
    print(kind,'total',total,'final_set_equals_payload=PASS','msm='+c['msm_drm.ko'])
old=closed(old_closure); new=closed(os.path.join(os.path.dirname(st),'final_modules.tsv'))
assert len(old)==len(new)==187 and set(old)==set(new)
changed=sorted(k for k in old if old[k]!=new[k])
assert changed==['msm_drm.ko'],changed
with open(os.path.join(FV,'closure_delta_v15d4_to_v15.txt'),'w') as f:
    print('v15d4_total=187 v15_total=187 added=0 removed=0',file=f)
    print('changed_module=msm_drm.ko',file=f)
    print('v15d4_msm_drm_sha256='+old['msm_drm.ko'],file=f)
    print('v15_msm_drm_sha256='+new['msm_drm.ko'],file=f)
    print('all_other_186_modules_identical=PASS',file=f)
    print('CLOSURE_DELTA=PASS',file=f)
print('closure_187_190=PASS')
PY
  cat "$FV/closure_delta_v15d4_to_v15.txt"
  echo 'known residual: missing_meta_deps remains sched-walt entries; unresolved/crc/vermagic/undef/duplicate are zero'
  echo
  echo '## 8. QEMU 6.18 smoke'
  test -f "$E/qemu_phase2c_v15_187.run.txt"; test -f "$E/qemu_phase2c_v15_187.log"
  cat "$E/qemu_phase2c_v15_187.run.txt"
  grep -F 'Smoke completed : True' "$E/qemu_phase2c_v15_187.run.txt" > /dev/null
  grep -Eq '^Modules PASS[[:space:]]*: 187$' "$E/qemu_phase2c_v15_187.run.txt"
  grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$E/qemu_phase2c_v15_187.run.txt"
  grep -Eq '^Kernel findings[[:space:]]*: 0$' "$E/qemu_phase2c_v15_187.run.txt"
  grep -F 'VERDICT: PASS' "$E/qemu_phase2c_v15_187.run.txt" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v15_187.log" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/qcom_va_minidump.ko' "$E/qemu_phase2c_v15_187.log" > /dev/null
  grep -F '[SMOKE_DONE] pass=187 fail=0' "$E/qemu_phase2c_v15_187.log" > /dev/null
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_phase2c_v15_187.log" || true)" -eq 187
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_phase2c_v15_187.log" || true)" -eq 0
  cmp "$E/qemu_phase2c_v15_187.modules.load" "$TMPDIR/v15_final/ramdisk/lib/modules/modules.load"
  rm -rf "$TMPDIR/qemu_init"; mkdir -p "$TMPDIR/qemu_init"
  (cd "$TMPDIR/qemu_init" && zcat "$ROOT/test_env/qemu_618/out/initramfs_smoke.cpio.gz" | cpio -idmu --quiet)
  sha_expect "$TMPDIR/qemu_init/modules/msm_drm.ko" "$NEW_MSM_SHA"
  sha_expect "$TMPDIR/qemu_init/modules/qcom_va_minidump.ko" "$QCOM_SHA"
  cmp "$TMPDIR/qemu_init/modules/load.order" "$TMPDIR/v15_final/ramdisk/lib/modules/modules.load"
  echo 'QEMU_187_SMOKE=PASS; image payload and modules.load match; QEMU does not exercise device-tree display probes'
  echo
  echo '## 9. Root-cause/fix declaration and final artifacts'
  echo 'ROOT_CAUSE_VERIFIED=disp_cc-sun sync_state pending due to unbound qcom,dp-display and wb-display@1/2; v15D4 rawdump shows no successful disp_cc-sun sync_state while disp_cc_mx/gpu_cc sync; GDSC remains ON'
  echo 'STOCK_6.6_ORDER_CONFIRMED=msm_dss_enable_clk(false) then BIT(12) polling; changing clock order was rejected'
  echo 'FIX=enable real SDE WB driver (2 API adaptations) for WB1/WB2; add bind-only DP shim because GKI lacks 15 drm_dp_* helpers'
  echo 'DP_MISSING_SYMBOLS=15; drm_dp_* exports in GKI Module.symvers=0; drm_display_helper not in image'
  echo 'CONTROL_FLOW=unchanged; no -EBUSY masking, timeout/panic change, or msm_dss_enable_clk timing change'
  echo 'V13_V14_PRESERVED=yes; v13 FOP flags remain 0x20; msm_drv.c hash unchanged; v14 has_smmu/mem_buf_dev kept'
  echo 'V15D4_DIAGNOSTICS_PRESERVED=yes; cesta_gdsc_snapshot and cesta_fail_snapshot retained'
  echo 'CLOCK_ENABLE_COUNT=unavailable; not claimed from clk_get_rate/SCC/clk_ret'
  echo 'REAL_DEVICE_VALIDATION=PENDING; no device connection, no adb/fastboot, no flashing, no new rawdump/KVA'
  echo 'DEVICE_ACCEPTANCE_POINTS=disp_cc-sun sync_state line; no DP/WB pending line; sde_wb and msm_dp_bind_stub bound; cesta_gdsc_snapshot absent on successful mode2; no panic'
  echo 'QCOM_VA_UNCHANGED=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f'
  echo 'NO_DEVICE_ACCESS=yes'
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v15_avb.img" \
    "$OUT/phase2c_v15/vendor_boot_618_phase2c_v15.img" \
    "$E/msm_drm.ko" \
    "$E/qcom_va_minidump.ko" \
    phase2c_v15_fix.patch \
    "$E/build_command_v15.txt" \
    "$E/phase2c_v15_validation.txt" > "$FV/final_artifact_hashes_v15.txt"
  cat "$FV/final_artifact_hashes_v15.txt"
  echo
  echo 'FINAL_VERIFICATION_V15=PASS'
} > "$TMP" 2>&1
cat "$TMP"
cp "$TMP" "$ROOT/final_verification_phase2c_v15.txt"
cp "$TMP" "$E/final_verification_phase2c_v15.txt"
echo "FINAL_VERIFICATION_SHA256=$(sha256sum "$ROOT/final_verification_phase2c_v15.txt" | awk '{print $1}')"
