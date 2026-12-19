#!/usr/bin/env bash
# Phase 2C-v17 QRTR-SMD final offline verification. No device access.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
OUT_DIR="$OUT/phase2c_v17"
E="$OUT_DIR/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v17_final_verify
TMP="$TMPDIR/final_verification_phase2c_v17.txt"
FINAL_ROOT="$ROOT/final_verification_phase2c_v17.txt"
FINAL_EVID="$E/final_verification_phase2c_v17.txt"
AOSP=/home/kokomi/kernel_work/android17-6.18
DRV="$AOSP/vendor/qcom/opensource/display-drivers"
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$BIN/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
CAP="$OUT/phase2c_v16_capture/live_adb"
BUILD_LOG="$OUT/phase2c_v17_build.log"
REPORT="$OUT_DIR/PHASE2C_V17_REPORT.md"
PATCH="$OUT_DIR/phase2c_v17_fix.patch"
V16_AVB="$OUT/vendor_boot_618_phase2c_v16_avb.img"
V16_PURE="$OUT/phase2c_v16/vendor_boot_618_phase2c_v16.img"
V16_FINAL="$ROOT/final_verification_phase2c_v16.txt"
V16_FINAL_EVID="$OUT/phase2c_v16/evidence/final_verification_phase2c_v16.txt"
V16_REPORT="$ROOT/PHASE2C_V16_REPORT.md"
V16_PATCH="$ROOT/phase2c_v16_fix.patch"
V16_MSM_EVID="$OUT/phase2c_v16/evidence/msm_drm.ko"
DLKM="$OUT/vendor_dlkm_618_v7.img"
BOOT_AVB="$ROOT/out_phase1_boot/boot_618_avb.img"
V17_AVB="$OUT/vendor_boot_618_phase2c_v17_avb.img"
V17_PURE="$OUT_DIR/vendor_boot_618_phase2c_v17.img"

BUILD_LOG_SHA=f09ec6be2de7920eabbec54e93a6e440cf6fe8c0793340d178ff0c2f4ed92e0b
BUILD_CMD_SHA=0efc170ef9379deebc36c53ac95719e5a112a49b176314878fef06e7c2a69c8c
AUDIT_PY_SHA=4987298b90f6cad824799456058fb475452a4d96cafb3c5b7ea5d57eadca2221
AUDIT_TXT_SHA=58ed2f93d218b6c3965ed0a78701c6e8b4d898dbedcffd7a83095f94a8baa882
LIVE_MANIFEST_SHA=70f1536de4650174e420c2bb503b1299a012b87b5ec686e3b014bbb81504d95b
MODULE_SHA=5dd9a91c1fd4062218a9a9134f3dba86aa64160be012f9766a9b161ff677753b
MODINFO_SHA=6bc0d53c85d21d89c108bcf0a2bfa8b48a7193c3c78b064ac3b1abb6b3bb6ce4
AVB_SHA=edb7e4d8537dea517b05decdd79331a879f4f5283325d0e6147d4504e9a75cfd
PURE_SHA=be83d493a7bc121adb0556bf770983e2d40548bad16e8c8029917638bac92e5c
PATCH_SHA=4744a1693efec6f1df876405b5817983b225f5a5624183ef05f728261f7108bd
REPORT_SHA=8b38283a30f0f471068f5df7ec134ae0886f19eafc071583a959abb0e8f20d22
PKG_LOG_SHA=4cf4f03cbd236be61d0976602c7bd4b19f446076cd0b12222250a76be92f95cc
PKG_SCRIPT_SHA=ba8f60c3bb78eef92674180a32fd819b2931556a7ccc9749fd158b43816477bf
QEMU_LOG_SHA=9424fe3f8456a4f935f51a246a5f464dda10c65e9213faec3f3e822c9397501c
QEMU_RUN_SHA=e43d7db04a8fb595380003b1e71403bbbea69c0c09847ab27eb899fa32da3049
QEMU_LOAD_SHA=453780f0bc9ef4c027491be0a1f5a292e344b7e6172c7ddbee6c29be797c72b3
QEMU_INITRD_SHA=be80d97db2e5ab00db923bc8d8b5bbbadbf485c072c90cc796b8590b1597ba81
V16_AVB_SHA=e183294eaf35354e599d6e76eb13a5fe50363257fc4ebd5f246a7ee460c62ddd
V16_PURE_SHA=310281bc997344442fb8823b6fd7ce7639e03ec7875d2aa0cbf1aa055c26c959
V16_FINAL_SHA=6e807c7a4846675dc34a7228da30d954184d35ab2a7fe2405471ed8da9f35953
V16_REPORT_SHA=2aa684a5132a9b710e1f4b675a62a01645b9dba805fd6a92c8e966742da3b605
V16_PATCH_SHA=83b1834ad101073b00e38eb6860f2fea23a348a7c6c840277208a0ba76b46c30
V16_MSM_SHA=b4e7cfa525485e6ae1470347ec568e3a517445176da9778fc1beb489c1f992fd
MSM_KGSL_SHA=7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad
QCOM_VA_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
NVMEM_SDAM_SHA=d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
BOOT_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
SMD_SHA=e5474638e17edcdae3a8fbd953e1f5a957ad471ecb3c33855facaee40f46ee0f
QRTR_BZL_SHA=fecf4345e4714d3cbbe1bb8452d4610ef7635c03d64c8f129ba5ea6088973db7
SUN_BZL_SHA=02119598e2b2d10a1d27216121d047dc4b06611a9d0ab20a7c7f2ace48672f94
DP_STUB_SHA=f5f8e41d08201d2e7b8fa8459cde9d7f078319319a987453f435aaf3db07ce2c

test "$TMPDIR" = "/tmp/phase2c_v17_final_verify"
rm -rf "$TMPDIR" "$FV"
rm -f "$FINAL_ROOT" "$FINAL_EVID"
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
  echo 'Phase 2C-v17 QRTR-SMD minimal-inclusion final verification'
  echo 'offline only: no device connection, no adb, no fastboot, no flashing'
  echo
  echo '## 0. incremental build, new module, patch and source scope'
  sha_expect "$BUILD_LOG" "$BUILD_LOG_SHA"
  sha_expect "$E/phase2c_v17_build.log" "$BUILD_LOG_SHA"
  sha_expect "$E/build_command_v17.txt" "$BUILD_CMD_SHA"
  sha_expect "$E/qrtr-smd.ko" "$MODULE_SHA"
  sha_expect "$E/qrtr-smd.modinfo.txt" "$MODINFO_SHA"
  sha_expect "$PATCH" "$PATCH_SHA"
  sha_expect "$REPORT" "$REPORT_SHA"
  grep -Fq 'Analyzed target //soc-repo:sun_perf/net/qrtr/qrtr-smd' "$BUILD_LOG"
  grep -Fq 'Build completed successfully' "$BUILD_LOG"
  grep -Fq '5 total actions' "$BUILD_LOG"
  grep -Fq 'Elapsed time: 72.473s' "$BUILD_LOG"
  test "$(grep -c 'error:' "$BUILD_LOG" || true)" -eq 0
  cat "$E/build_command_v17.txt"
  echo 'build_log_sha256='"$BUILD_LOG_SHA"
  echo 'build_log_full_evidence=out_phase2_boot/phase2c_v17/evidence/phase2c_v17_build.log (872 lines)'
  echo 'build_log_result_lines:'
  grep -E 'Analyzed target|Target //soc-repo|bazel-bin/soc-repo/sun_perf/net/qrtr/qrtr-smd/qrtr-smd\.ko|Elapsed time|total actions|Build completed successfully' "$BUILD_LOG" || true
  test "$(stat -c %s "$E/qrtr-smd.ko")" -eq 17072
  readelf -n "$E/qrtr-smd.ko" | grep -F 'Build ID: 2571d8a835fcfdbd809a0fbf550092ec1af3f664' > /dev/null
  echo 'new qrtr-smd.ko sha256='"$MODULE_SHA"
  cat "$E/qrtr-smd.modinfo.txt"
  echo 'SOURCE_CONFIG_SCOPE=only qrtr-smd packaging delta; no kernel source, Kconfig, bzl or device config change'
  sha_expect "$AOSP/soc-repo/net/qrtr/smd.c" "$SMD_SHA"
  sha_expect "$AOSP/soc-repo/net/qrtr/modules.bzl" "$QRTR_BZL_SHA"
  sha_expect "$AOSP/soc-repo/configs/sun_perf.bzl" "$SUN_BZL_SHA"
  sha_expect "$DRV/msm/dp/dp_bind_stub.c" "$DP_STUB_SHA"
  grep -Fq 'name = "net/qrtr/qrtr-smd"' "$AOSP/soc-repo/net/qrtr/modules.bzl"
  grep -Fq 'config = "CONFIG_QRTR_SMD"' "$AOSP/soc-repo/net/qrtr/modules.bzl"
  grep -Fq '"CONFIG_QRTR_SMD": "m"' "$AOSP/soc-repo/configs/sun_perf.bzl"
  echo 'NO_KERNEL_SOURCE_OR_CONFIG_CHANGE=PASS; v16 DP bind-only source retains sha256 '"$DP_STUB_SHA"
  echo
  echo '## 1. v16 live_adb audit and QRTR/FAST-RPC evidence'
  sha_expect "$E/analysis/qrtr_smd_fastrpc_audit.py" "$AUDIT_PY_SHA"
  sha_expect "$E/analysis/qrtr_smd_fastrpc_audit.txt" "$AUDIT_TXT_SHA"
  sha_expect "$E/analysis/live_adb_sha256.txt" "$LIVE_MANIFEST_SHA"
  ( cd "$CAP" && sha256sum -c "$ROOT/$E/analysis/live_adb_sha256.txt" ) > "$FV/live_adb_manifest_check.txt"
  test "$(grep -c ': OK$' "$FV/live_adb_manifest_check.txt" || true)" -eq 8
  test "$(grep -c 'FAILED' "$FV/live_adb_manifest_check.txt" || true)" -eq 0
  echo 'LIVE_ADB_MANIFEST_8=PASS'
  sed -E 's/^## /#### /' "$E/analysis/qrtr_smd_fastrpc_audit.txt"
  tail -n 1 "$E/analysis/qrtr_smd_fastrpc_audit.txt" | grep -Fxq 'AUDIT_RESULT=PASS'
  echo
  echo '## 2. v17 AVB image, DTB/fstab/bootconfig and ramdisk payload'
  sha_expect "$V17_AVB" "$AVB_SHA"
  sha_expect "$V17_PURE" "$PURE_SHA"
  test "$(stat -c %s "$V17_AVB")" -eq 100663296
  test "$(stat -c %s "$V17_PURE")" -eq 11452416
  rm -rf "$TMPDIR/avb_verify"; mkdir -p "$TMPDIR/avb_verify"
  cp "$V17_AVB" "$TMPDIR/avb_verify/vendor_boot.img"
  "$AVBTOOL" info_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_info_final_v17.txt" 2>&1
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_verify/vendor_boot.img" > "$FV/avb_verify_final_v17.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/avb_info_final_v17.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/avb_info_final_v17.txt"
  grep -Eq '^Original image size:[[:space:]]+11452416 bytes$' "$FV/avb_info_final_v17.txt"
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$FV/avb_info_final_v17.txt"
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/avb_verify_final_v17.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash of' "$FV/avb_verify_final_v17.txt"
  cmp -n 11452416 "$V17_AVB" "$V17_PURE"
  cat "$FV/avb_info_final_v17.txt"
  cat "$FV/avb_verify_final_v17.txt"
  echo 'V17_AVB_VERIFY=PASS; Algorithm NONE; 96 MiB partition; Original image size 11452416'
  unpack_vendor "$V17_AVB" "$TMPDIR/v17_final"
  unpack_vendor "$V16_AVB" "$TMPDIR/v16_final"
  unpack_vendor "$STOCK" "$TMPDIR/stock"
  cmp "$TMPDIR/stock/dtb" "$TMPDIR/v17_final/dtb"
  cmp "$TMPDIR/v16_final/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/v17_final/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$TMPDIR/v16_final/bootconfig" "$TMPDIR/v17_final/bootconfig"
  test "$(wc -l < "$TMPDIR/v17_final/bootconfig")" -eq 7
  test "$(tail -n1 "$TMPDIR/v17_final/bootconfig")" = 'androidboot.selinux=permissive'
  if grep -Fq 'delay_sec=95' "$E/vendor_boot_mkbootimg_v17.txt"; then echo 'v17 carries delay_sec=95' >&2; exit 1; fi
  test "$(find "$TMPDIR/v16_final/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
  test "$(find "$TMPDIR/v17_final/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 188
  cmp "$E/qrtr-smd.ko" "$TMPDIR/v17_final/ramdisk/lib/modules/qrtr-smd.ko"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/qrtr-smd.ko" "$MODULE_SHA"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/msm_drm.ko" "$V16_MSM_SHA"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/msm_kgsl.ko" "$MSM_KGSL_SHA"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/qcom_va_minidump.ko" "$QCOM_VA_SHA"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" "$NVMEM_SDAM_SHA"
  echo 'DTB_RAMDISK_FSTAB_BOOTCONFIG=PASS; DTB matches stock and v16; fstab and 7-line bootconfig match v16; no delay_sec=95'
  grep -nE '^(qcom_smd|qrtr|qcom_glink)' "$TMPDIR/v17_final/ramdisk/lib/modules/modules.load"
  grep -n '^qrtr-smd\.ko$' "$TMPDIR/v17_final/ramdisk/lib/modules/modules.load"
  grep -n '^qrtr-smd\.ko$' "$TMPDIR/v17_final/ramdisk/lib/modules/modules.load.recovery"
  grep -n '^/lib/modules/qrtr-smd\.ko:' "$TMPDIR/v17_final/ramdisk/lib/modules/modules.dep"
  grep -n '^alias rpmsg:IPCRTR' "$TMPDIR/v17_final/ramdisk/lib/modules/modules.alias"
  test "$(grep -c '^alias rpmsg:IPCRTR qrtr_smd$' "$TMPDIR/v17_final/ramdisk/lib/modules/modules.alias")" -eq 1
  test "$(grep -c 'softdep.*qrtr.smd\|softdep qrtr_smd' "$TMPDIR/v17_final/ramdisk/lib/modules/modules.softdep" || true)" -eq 0
  cmp "$TMPDIR/v16_final/ramdisk/lib/modules/modules.softdep" "$TMPDIR/v17_final/ramdisk/lib/modules/modules.softdep"
  cmp "$TMPDIR/v16_final/ramdisk/lib/modules/modules.blocklist" "$TMPDIR/v17_final/ramdisk/lib/modules/modules.blocklist"
  python3 - "$TMPDIR/v17_final/ramdisk" "$E/qrtr-smd.ko" "$FV/ramdisk_hash_verify_v17.txt" <<'PY'
import hashlib, os, sys
root, mod, report = sys.argv[1:4]
files = []
for dp, dn, fn in os.walk(root):
    for name in fn:
        files.append(os.path.relpath(os.path.join(dp, name), root))
assert len(files) == 195, len(files)
assert hashlib.sha256(open(mod, 'rb').read()).hexdigest() == hashlib.sha256(open(os.path.join(root, 'lib/modules/qrtr-smd.ko'), 'rb').read()).hexdigest()
with open(report, 'w') as f:
    f.write('ramdisk_files=195\n')
    f.write('ramdisk_modules=188\n')
    f.write('qrtr_smd_sha256=' + hashlib.sha256(open(mod, 'rb').read()).hexdigest() + '\n')
    f.write('RAMDISK_IMAGE_PAYLOAD=PASS\n')
print(open(report).read(), end='')
PY
  echo
  echo '## 3. module delta v16 -> v17'
  ( cd "$TMPDIR/v16_final/ramdisk/lib/modules" && sha256sum *.ko ) > "$FV/v16_modules.sha256"
  ( cd "$TMPDIR/v17_final/ramdisk/lib/modules" && sha256sum *.ko ) > "$FV/v17_modules.sha256"
  diff -u "$FV/v16_modules.sha256" "$FV/v17_modules.sha256" > "$FV/module_delta_v16_to_v17.diff" || true
  cat "$FV/module_delta_v16_to_v17.diff"
  python3 - "$FV/v16_modules.sha256" "$FV/v17_modules.sha256" "$FV/module_delta_check_v17.txt" <<'PY'
import sys
def parse(p):
    d = {}
    for line in open(p):
        h, name = line.split()
        d[name] = h
    return d
a, b = parse(sys.argv[1]), parse(sys.argv[2])
assert len(a) == 187 and len(b) == 188
assert set(b) - set(a) == {'qrtr-smd.ko'}
assert not (set(a) - set(b))
assert all(a[k] == b[k] for k in a)
with open(sys.argv[3], 'w') as f:
    f.write('v16_modules=187 v17_modules=188 added=qrtr-smd.ko removed=0 changed=0\n')
    f.write('original_187_ko_byte_identical=PASS\n')
    f.write('MODULE_DELTA_V16_TO_V17=PASS\n')
print(open(sys.argv[3]).read(), end='')
PY
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/msm_drm.ko" "$V16_MSM_SHA"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/msm_kgsl.ko" "$MSM_KGSL_SHA"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/qcom_va_minidump.ko" "$QCOM_VA_SHA"
  sha_expect "$TMPDIR/v17_final/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" "$NVMEM_SDAM_SHA"
  cat "$E/module_delta_v16_to_v17.txt"
  echo
  echo '## 4. standalone 188 and merged 191 module closures'
  python3 "$OUT/scripts/phase2_module_closure.py" --execroot "$EXECROOT" --phase1-tsv "$OUT/phase2c_v14/evidence/phase1_v14_normal.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$E/standalone_extra_v17.tsv" --out "$TMPDIR/closure_standalone_v17" --gki-root "$GKI_ROOT" > "$FV/standalone_closure_final.log" 2>&1
  python3 "$OUT/scripts/phase2_module_closure.py" --execroot "$EXECROOT" --phase1-tsv "$OUT/phase2c_v14/evidence/phase1_v14_normal.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$E/merged_extra_v17.tsv" --out "$TMPDIR/closure_merged_v17" --gki-root "$GKI_ROOT" > "$FV/merged_closure_final.log" 2>&1
  cat "$FV/standalone_closure_final.log"
  cat "$FV/merged_closure_final.log"
  grep -Fq 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0' "$FV/standalone_closure_final.log"
  grep -Fq 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0' "$FV/merged_closure_final.log"
  rm -rf "$TMPDIR/vendor_dlkm"; mkdir -p "$TMPDIR/vendor_dlkm"
  "$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$DLKM" > "$FV/vendor_dlkm_extract_v17.log" 2>&1
  python3 - "$TMPDIR/closure_standalone_v17/evidence/summary.json" "$TMPDIR/closure_merged_v17/evidence/summary.json" "$TMPDIR/closure_standalone_v17/evidence/final_modules.tsv" "$TMPDIR/closure_merged_v17/evidence/final_modules.tsv" "$TMPDIR/v17_final/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$OUT/phase2c_v16/evidence/standalone_closure_v16/evidence/final_modules.tsv" "$MODULE_SHA" "$FV" <<'PY'
import hashlib, json, os, sys
st_sum, mg_sum, st_tsv, mg_tsv, payload_dir, dlkm_dir, old_closure, qrtr_sha, FV = sys.argv[1:10]
def hmap(d):
    return {f: hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
def tsvmap(path):
    out = {}
    for line in open(path).read().splitlines()[1:]:
        p = line.split('\t')
        out[p[0]] = p[4]
    return out
payload = hmap(payload_dir)
dl = hmap(dlkm_dir)
assert len(payload) == 188, len(payload)
assert len(dl) == 3, len(dl)
for kind, spath, tpath, total, expected in (('standalone', st_sum, st_tsv, 188, payload), ('merged', mg_sum, mg_tsv, 191, {**payload, **dl})):
    j = json.load(open(spath))
    assert j['module_counts']['total'] == total, (kind, j['module_counts'])
    assert len(j['load_order']) == total, (kind, len(j['load_order']))
    assert j['unresolved_count'] == 0 and not j['unresolved'], kind
    assert j['crc_mismatch_count'] == 0 and not j['crc_mismatches'], kind
    assert not j['bad_vermagic'], kind
    assert j['undef_without_version_count'] == 0, kind
    assert j['duplicate_exports_count'] == 0, kind
    c = tsvmap(tpath)
    assert c == expected, (kind, sorted(set(c) ^ set(expected)))
    assert c['qrtr-smd.ko'] == qrtr_sha, kind
    lo = j['load_order']
    assert lo.index('qcom_smd.ko') < lo.index('qrtr.ko') < lo.index('qrtr-smd.ko'), (kind, lo)
    print(kind, 'total', total, 'unresolved=0 crc=0 bad_vermagic=0 undef_no_version=0 duplicate_exports=0 final_set_equals_image_payload=PASS')
old = tsvmap(old_closure); new = tsvmap(st_tsv)
assert len(old) == 187 and len(new) == 188
assert set(new) - set(old) == {'qrtr-smd.ko'}
assert not (set(old) - set(new))
assert all(old[k] == new[k] for k in old)
with open(os.path.join(FV, 'closure_delta_v16_to_v17.txt'), 'w') as f:
    f.write('v16_total=187 v17_total=188 added=qrtr-smd.ko removed=0 changed=0\n')
    f.write('all_other_187_modules_identical=PASS\n')
    f.write('vendor_dlkm_extra_3_modules=present\n')
    f.write('CLOSURE_DELTA_V16_TO_V17=PASS\n')
print('vendor_dlkm modules:', ', '.join(sorted(dl)))
print(open(os.path.join(FV, 'closure_delta_v16_to_v17.txt')).read(), end='')
PY
  echo 'CLOSURE_188_191=PASS; known residual missing_meta_deps remains sched-walt entries; unresolved/crc/vermagic/undef/duplicate are zero'
  echo
  echo '## 5. QEMU 6.18 normal smoke'
  sha_expect "$E/qemu_phase2c_v17_188.run.txt" "$QEMU_RUN_SHA"
  sha_expect "$E/qemu_phase2c_v17_188.log" "$QEMU_LOG_SHA"
  sha_expect "$E/qemu_phase2c_v17_188.modules.load" "$QEMU_LOAD_SHA"
  sha_expect "$ROOT/test_env/qemu_618/out/initramfs_smoke.cpio.gz" "$QEMU_INITRD_SHA"
  cat "$E/qemu_phase2c_v17_188.run.txt"
  grep -Fq 'Smoke completed : True' "$E/qemu_phase2c_v17_188.run.txt"
  grep -Eq '^Modules PASS[[:space:]]*: 188$' "$E/qemu_phase2c_v17_188.run.txt"
  grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$E/qemu_phase2c_v17_188.run.txt"
  grep -Eq '^Kernel findings[[:space:]]*: 0$' "$E/qemu_phase2c_v17_188.run.txt"
  grep -Fq 'VERDICT: PASS' "$E/qemu_phase2c_v17_188.run.txt"
  grep -Fq '[SMOKE_MOD] PASS /modules/qrtr-smd.ko' "$E/qemu_phase2c_v17_188.log"
  grep -Fq '[SMOKE_DONE] pass=188 fail=0' "$E/qemu_phase2c_v17_188.log"
  test "$(grep -c -F '[SMOKE_MOD] PASS ' "$E/qemu_phase2c_v17_188.log" || true)" -eq 188
  test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$E/qemu_phase2c_v17_188.log" || true)" -eq 0
  grep -aE '^qrtr_smd[[:space:]]' "$E/qemu_phase2c_v17_188.log" > /dev/null
  cmp "$E/qemu_phase2c_v17_188.modules.load" "$TMPDIR/v17_final/ramdisk/lib/modules/modules.load"
  rm -rf "$TMPDIR/qemu_init"; mkdir -p "$TMPDIR/qemu_init"
  ( cd "$TMPDIR/qemu_init" && zcat "$ROOT/test_env/qemu_618/out/initramfs_smoke.cpio.gz" | cpio -idmu --quiet )
  test "$(find "$TMPDIR/qemu_init/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 188
  sha_expect "$TMPDIR/qemu_init/modules/qrtr-smd.ko" "$MODULE_SHA"
  sha_expect "$TMPDIR/qemu_init/modules/msm_drm.ko" "$V16_MSM_SHA"
  cmp "$TMPDIR/qemu_init/modules/load.order" "$TMPDIR/v17_final/ramdisk/lib/modules/modules.load"
  echo 'QEMU_188_SMOKE=PASS; qrtr-smd loaded; image payload and modules.load match; QEMU does not exercise GLINK/QRTR/QMI hardware flows'
  echo
  echo '## 6. historical images and protected artifacts'
  test "$(wc -l < "$E/prior_images.sha256")" -eq 82
  test "$(grep -c 'v17' "$E/prior_images.sha256" || true)" -eq 0
  ( cd "$ROOT" && sha256sum -c "$E/prior_images.sha256" ) > "$FV/prior_images_check_v17.txt"
  test "$(grep -c ': OK$' "$FV/prior_images_check_v17.txt" || true)" -eq 82
  test "$(grep -c 'FAILED' "$FV/prior_images_check_v17.txt" || true)" -eq 0
  echo 'HISTORICAL_IMAGES_82=PASS'
  sha_expect "$BOOT_AVB" "$BOOT_SHA"
  sha_expect "$DLKM" "$DLKM_SHA"
  sha_expect "$V16_AVB" "$V16_AVB_SHA"
  sha_expect "$V16_PURE" "$V16_PURE_SHA"
  sha_expect "$V16_REPORT" "$V16_REPORT_SHA"
  sha_expect "$V16_FINAL" "$V16_FINAL_SHA"
  sha_expect "$V16_FINAL_EVID" "$V16_FINAL_SHA"
  sha_expect "$V16_PATCH" "$V16_PATCH_SHA"
  echo 'BOOT_618_AVB_PRESERVED=PASS; VENDOR_DLKM_V7_PRESERVED=PASS; V16_AVB_AND_PURE_PRESERVED=PASS; V16_EVIDENCE_PRESERVED=PASS'
  echo
  echo '## 7. metadata patch apply check'
  rm -rf "$TMPDIR/patchcheck"; mkdir -p "$TMPDIR/patchcheck/lib/modules"
  for mf in modules.load modules.load.recovery modules.dep modules.alias; do cp "$TMPDIR/v16_final/ramdisk/lib/modules/$mf" "$TMPDIR/patchcheck/lib/modules/$mf"; done
  ( cd "$TMPDIR/patchcheck" && patch -p1 --no-backup-if-mismatch < "$ROOT/$PATCH" ) > "$FV/patch_apply_v17.txt" 2>&1
  cat "$FV/patch_apply_v17.txt"
  for mf in modules.load modules.load.recovery modules.dep modules.alias; do cmp "$TMPDIR/patchcheck/lib/modules/$mf" "$TMPDIR/v17_final/ramdisk/lib/modules/$mf"; done
  test "$(grep -c '^+[^+]' "$PATCH")" -eq 4
  test "$(grep -c '^-[^-]' "$PATCH" || true)" -eq 0
  echo 'PATCH_APPLIES_TO_V16_METADATA=PASS; 4 metadata hunks, 4 added lines, 0 removed lines; binary module supplied separately'
  echo
  echo '## 8. final artifact hashes'
  sha256sum "$V17_AVB" "$V17_PURE" "$E/qrtr-smd.ko" "$PATCH" "$REPORT" "$E/analysis/qrtr_smd_fastrpc_audit.txt" "$E/analysis/qrtr_smd_fastrpc_audit.py" "$BUILD_LOG" "$E/phase2c_v17_build.log" "$E/build_command_v17.txt" "$E/phase2c_v17_validation.txt" "$E/module_hash_verify.txt" "$E/module_delta_v16_to_v17.txt" "$E/qrtr-smd.modinfo.txt" "$OUT/phase2c_v17_package.log" "$OUT/scripts/package_phase2c_v17.sh" "$OUT/scripts/final_verification_phase2c_v17.sh" "$E/final_verification_phase2c_v17.sh" "$E/qemu_phase2c_v17_188.log" "$E/qemu_phase2c_v17_188.run.txt" "$ROOT/test_env/qemu_618/out/initramfs_smoke.cpio.gz" > "$FV/final_artifact_hashes_v17.txt"
  cat "$FV/final_artifact_hashes_v17.txt"
  echo
  echo 'NO_DEVICE_ACCESS=yes'
  echo 'REAL_DEVICE_VALIDATION=PENDING'
  echo 'V17_SCOPE=QRTR_SMD_ONLY; FAST_RPC_DEFERRED_TO_V18'
  echo 'FINAL_VERIFICATION_V17=PASS'
} > "$TMP" 2>&1
cat "$TMP"
cp "$TMP" "$FINAL_ROOT"
cp "$TMP" "$FINAL_EVID"
chmod 644 "$FINAL_ROOT" "$FINAL_EVID"
echo "FINAL_VERIFICATION_SHA256=$(sha256sum "$FINAL_EVID" | awk '{print $1}')"
echo "FINAL_VERIFICATION_ROOT_SHA256=$(sha256sum "$FINAL_ROOT" | awk '{print $1}')"
