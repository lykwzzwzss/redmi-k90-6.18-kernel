#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v15d3 diagnostic repack (offline; no device access).
# Start from the unchanged v15D2 ramdisk and replace only msm_drm.ko with
# the v15d3 display build (Cesta failure-snapshot diagnostics).
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v15d3"
EVID="$OUT_DIR/evidence"
WORK="$OUT_DIR/work"
V15D2_ROOT="$OUT/phase2c_v15d2"
AOSP=/home/kokomi/kernel_work/android17-6.18
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
BASE_RAMDISK="$V15D2_ROOT/work/ramdisk"
BASE_BOOTCONFIG="$V15D2_ROOT/work/bootconfig_v15d2"
NEW_MSM="$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko"
OLD_MSM="$BASE_RAMDISK/lib/modules/msm_drm.ko"
QCOM="$BASE_RAMDISK/lib/modules/qcom_va_minidump.ko"
DTB="$OUT/phase2c_v7/_stock_vendor/dtb"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
V15D2_AVB="$OUT/vendor_boot_618_phase2c_v15d2_avb.img"
V15D2_PURE="$V15D2_ROOT/vendor_boot_618_phase2c_v15d2.img"
V15D2_EVID="$V15D2_ROOT/evidence"
V14_AVB="$OUT/vendor_boot_618_phase2c_v14_avb.img"
V14_PURE="$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img"
V13_AVB="$OUT/vendor_boot_618_phase2c_v13_avb.img"
V13_PURE="$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
FINAL_AVB="$OUT/vendor_boot_618_phase2c_v15d3_avb.img"
PURE_IMAGE="$OUT_DIR/vendor_boot_618_phase2c_v15d3.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"
NEW_MSM_SHA=904a2cfe5958c9dfd85ca50565effde85ad26eff2a3ca23caa4b506e082a5c43
OLD_MSM_SHA=82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6
QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
V15D2_AVB_SHA=6bfd793ad75bf58741086b7de5572b4efcdecc979fdb67a1b10a487e1fc6f5e2
V15D2_PURE_SHA=debbc31dbf1584176cbeca92526e8bdd29632c9144470a7cca95a3f4c99a3146
V15D2_FINAL_SHA=10832d7c8e373cf81479118954d4b0f790b339edf97090bda2b2bad5de603e22
V15D2_REPORT_SHA=2ed4fe42abbd4d1a7eeb57dba590ce79ae2ea458a95c8ab8abcaabf2468972a1
V15D2_PATCH_SHA=d6f58df655c29a94680b2c6954f51f7a7a58f1580c88f697e5b8a58d4dc1f63c
V15D2_ANALYSIS_SHA=6573d7d817bde314674bf4359e17d19ba97bc73063422d6ad83c097a2835789c
V14_AVB_SHA=2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279
V14_PURE_SHA=b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2; exit 1
  fi
}

unpack_image() {
  local image="$1" dest="$2"
  rm -rf "$dest"; mkdir -p "$dest"
  "$UNPACK_BOOTIMG" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  (cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio") > "$dest/cpio.log" 2>&1
}

mkdir -p "$OUT_DIR" "$EVID/build"
rm -rf "$WORK"
rm -f "$FINAL_AVB" "$PURE_IMAGE"

for f in "$DTB" "$NEW_MSM" "$OLD_MSM" "$QCOM" "$BASE_BOOTCONFIG" \
         "$V15D2_AVB" "$V15D2_PURE" \
         "$V15D2_ROOT/evidence/final_verification_phase2c_v15d2.txt" \
         "$ROOT/PHASE2C_V15D2_REPORT.md" \
         "$ROOT/phase2c_v15d2_delta_from_v15d.patch" \
         "$ROOT/PHASE2C_V15D2_ANALYSIS.md" \
         "$BASE_RAMDISK/lib/modules/modules.load" \
         "$BASE_RAMDISK/lib/modules/modules.load.recovery" \
         "$BASE_RAMDISK/lib/modules/modules.dep" \
         "$BASE_RAMDISK/lib/modules/modules.alias" \
         "$BASE_RAMDISK/lib/modules/modules.softdep"; do
  test -e "$f" || { echo "missing input: $f" >&2; exit 1; }
done

echo '[0/6] verify immutable v15D2 inputs and historical-image manifest'
sha_expect "$NEW_MSM" "$NEW_MSM_SHA"
sha_expect "$OLD_MSM" "$OLD_MSM_SHA"
sha_expect "$QCOM" "$QCOM_SHA"
sha_expect "$V15D2_AVB" "$V15D2_AVB_SHA"
sha_expect "$V15D2_PURE" "$V15D2_PURE_SHA"
sha_expect "$ROOT/final_verification_phase2c_v15d2.txt" "$V15D2_FINAL_SHA"
sha_expect "$V15D2_ROOT/evidence/final_verification_phase2c_v15d2.txt" "$V15D2_FINAL_SHA"
sha_expect "$ROOT/PHASE2C_V15D2_REPORT.md" "$V15D2_REPORT_SHA"
sha_expect "$ROOT/phase2c_v15d2_delta_from_v15d.patch" "$V15D2_PATCH_SHA"
sha_expect "$ROOT/PHASE2C_V15D2_ANALYSIS.md" "$V15D2_ANALYSIS_SHA"
sha_expect "$V14_AVB" "$V14_AVB_SHA"
sha_expect "$V14_PURE" "$V14_PURE_SHA"
sha_expect "$V13_AVB" "$V13_AVB_SHA"
sha_expect "$V13_PURE" "$V13_PURE_SHA"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
test "$(find "$BASE_RAMDISK/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Eq '^(k90_kmsg_ro|k90_boot_dumper)\.ko$' "$BASE_RAMDISK/lib/modules/modules.load"; then
  echo 'v15D2 base unexpectedly contains a k90 capture/live module' >&2; exit 1
fi

( cd "$OUT" && {
    ls -1 vendor_boot_618_*_avb.img | grep -v '^vendor_boot_618_phase2c_v15d3_avb.img$' | LC_ALL=C sort | xargs sha256sum
    sha256sum vendor_dlkm_618_v7.img
    sha256sum phase2c_v13/vendor_boot_618_phase2c_v13.img
    sha256sum phase2c_v14/vendor_boot_618_phase2c_v14.img
    sha256sum phase2c_v15d/vendor_boot_618_phase2c_v15d.img
    sha256sum phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img
  } ) > "$EVID/prior_images.sha256"
test "$(wc -l < "$EVID/prior_images.sha256")" -eq 39
test "$(grep -c 'vendor_boot_618_phase2c_v15d3_avb.img' "$EVID/prior_images.sha256" || true)" -eq 0
test "$(grep -c 'vendor_boot_618_phase2c_v15d2_avb.img' "$EVID/prior_images.sha256" || true)" -eq 1
test "$(grep -c 'phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img' "$EVID/prior_images.sha256" || true)" -eq 1
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.check.txt"
cat "$EVID/prior_images.check.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.check.txt" || true)" -eq 39
test "$(grep -c 'FAILED' "$EVID/prior_images.check.txt" || true)" -eq 0

echo '[1/6] stage the v15D2 ramdisk, replace only msm_drm.ko and verify module delta'
mkdir -p "$WORK/ramdisk"
cp -a "$BASE_RAMDISK/." "$WORK/ramdisk/"
chmod -R u+rwX "$WORK/ramdisk"
cp "$NEW_MSM" "$WORK/ramdisk/lib/modules/msm_drm.ko"
chmod 644 "$WORK/ramdisk/lib/modules/msm_drm.ko"
cp "$BASE_BOOTCONFIG" "$WORK/bootconfig_v15d3"

python3 - "$BASE_RAMDISK" "$WORK/ramdisk" "$OLD_MSM_SHA" "$NEW_MSM_SHA" "$QCOM_SHA" "$EVID" "$OLD_MSM" "$NEW_MSM" <<'PY'
import hashlib, os, sys
base, new, old_msm_sha, new_msm_sha, qcom_sha, evid, old_mod, new_mod = sys.argv[1:9]
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
a, b = files(base), files(new)
changed = sorted(k for k in b if a.get(k) != b[k])
added = sorted(set(b) - set(a)); removed = sorted(set(a) - set(b))
assert not added and not removed, (added, removed)
assert len(a) == 194 and len(b) == 194, (len(a), len(b))
assert changed == ['lib/modules/msm_drm.ko'], changed
assert a['lib/modules/msm_drm.ko'] == old_msm_sha and b['lib/modules/msm_drm.ko'] == new_msm_sha
assert a['lib/modules/qcom_va_minidump.ko'] == b['lib/modules/qcom_va_minidump.ko'] == qcom_sha
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
assert not [x for x in os.listdir(m) if x.startswith('k90')]
for mf in ('modules.alias', 'modules.softdep', 'modules.dep', 'modules.load', 'modules.load.recovery'):
    assert open(os.path.join(m, mf), 'rb').read() == open(os.path.join(base, 'lib/modules', mf), 'rb').read(), mf
load = [x.rstrip() for x in open(os.path.join(m, 'modules.load')).read().splitlines() if x.strip()]
assert len(load) == 187 and len(set(load)) == 187 and set(load) == set(mods)
assert load.index('minidump.ko') < load.index('qcom_va_minidump.ko') < load.index('msm_drm.ko')
assert all(a['lib/modules/' + x] == b['lib/modules/' + x] for x in mods if x != 'msm_drm.ko')
with open(os.path.join(evid, 'module_hash_verify.txt'), 'w') as f:
    f.write('ramdisk_files=194\n')
    f.write('changed_files=1\n')
    f.write('changed=lib/modules/msm_drm.ko\n')
    f.write('old_msm_drm_sha256=' + old_msm_sha + '\n')
    f.write('new_msm_drm_sha256=' + new_msm_sha + '\n')
    f.write('qcom_va_sha256=' + qcom_sha + '\n')
    f.write('qcom_va_unchanged=PASS\n')
    f.write('module_count=187\n')
    f.write('modules_load_lines=187\n')
    f.write('modules_dep_unchanged_vs_v15d2=PASS\n')
    f.write('modules_load_unchanged_vs_v15d2=PASS\n')
    f.write('modules_load_recovery_unchanged_vs_v15d2=PASS\n')
    f.write('modules_alias_unchanged_vs_v15d2=PASS\n')
    f.write('modules_softdep_unchanged_vs_v15d2=PASS\n')
    f.write('modules_load_order_minidump_before_qcom_va_before_msm_drm=PASS\n')
    f.write('other_186_modules_unchanged=PASS\n')
    f.write('msm_kgsl_unchanged=PASS\n')
    f.write('MODULE_DELTA_V15D2_TO_V15D3=PASS\n')
print(open(os.path.join(evid, 'module_hash_verify.txt')).read(), end='')
PY

echo '[2/6] verify v15D3 msm_drm snapshot strings/symbols and retained B diagnostics'
readelf -n "$NEW_MSM" > "$EVID/msm_drm.new.readelf_n.txt"
readelf -n "$OLD_MSM" > "$EVID/msm_drm.old.readelf_n.txt"
readelf -p .modinfo "$NEW_MSM" > "$EVID/msm_drm.new.modinfo.txt"
grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' "$EVID/msm_drm.new.modinfo.txt" > /dev/null
for s in 'SDE_DIAG cesta_fail_snapshot:' 'checkpoint=pre_clk' 'checkpoint=post_clk' 'checkpoint=post_check' 'scc_clk_gate=0x%x' 'disp_cc_misc=0x%x' 'clk_ret=%d' 'SDE_DIAG power_disable_failure' 'SDE_DIAG kms_irq' 'diag mode2:' 'diag SCC[' 'diag sw_client' 'SDE_DIAG va_md_register' 'SDE_DIAG va_md_notify_handler'; do
  strings -a "$NEW_MSM" | grep -F "$s" > /dev/null || { echo "missing diagnostic string: $s" >&2; exit 1; }
done
nm "$NEW_MSM" | grep -E ' t _sde_cesta_read_fail_snapshot$| T sde_cesta_resource_disable$' > /dev/null
nm -u "$OLD_MSM" | awk '{print $NF}' | LC_ALL=C sort > "$EVID/msm_drm.undefined.old.txt"
nm -u "$NEW_MSM" | awk '{print $NF}' | LC_ALL=C sort > "$EVID/msm_drm.undefined.new.txt"
diff -u "$EVID/msm_drm.undefined.old.txt" "$EVID/msm_drm.undefined.new.txt" > "$EVID/msm_drm.undefined.diff.txt" || true
cat "$EVID/msm_drm.undefined.diff.txt"
test ! -s "$EVID/msm_drm.undefined.diff.txt"
echo 'qcom_va_sha256='"$(sha256sum "$QCOM" | awk '{print $1}')"
echo 'new_msm_drm_sha256='"$(sha256sum "$NEW_MSM" | awk '{print $1}')"
echo 'new_msm_drm_size='$(stat -c %s "$NEW_MSM")
echo 'new_msm_drm_build_id='$(readelf -n "$NEW_MSM" | sed -n 's/.*Build ID: //p')
echo 'snapshot_strings_present=PASS'
echo 'new_undefined_symbols=0'
echo 'retained_B_diagnostics=PASS'

echo '[3/6] pack the vendor ramdisk and check roundtrip'
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
( cd "$WORK/ramdisk" && find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v15d3.cpio" )
lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v15d3.cpio" "$WORK/vendor_ramdisk_phase2c_v15d3.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v15d3.lz4" "$WORK/vendor_ramdisk_phase2c_v15d3.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_phase2c_v15d3.cpio" "$WORK/vendor_ramdisk_phase2c_v15d3.roundtrip.cpio"

echo '[4/6] build the vendor_boot image and validate contents'
"$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v15d3.img" --header_version 4 \
  --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
  --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
  --dtb_offset 0x0000000001f00000 \
  --vendor_cmdline "$BASE_CMDLINE" --board "" \
  --dtb "$DTB" --vendor_bootconfig "$WORK/bootconfig_v15d3" \
  --ramdisk_type 1 --ramdisk_name "" \
  --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v15d3.lz4" > "$EVID/mkbootimg_phase2c_v15d3.log" 2>&1
unpack_image "$WORK/vendor_boot_618_phase2c_v15d3.img" "$WORK/verify_vendor"
"$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v15d3.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg_v15d3.txt" 2>&1
cmp "$DTB" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_v15d3" "$WORK/verify_vendor/bootconfig"
cmp "$BASE_RAMDISK/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
cmp "$NEW_MSM" "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko"
cmp "$QCOM" "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko"
test "$(wc -l < "$WORK/verify_vendor/bootconfig")" -eq 7
test "$(tail -n1 "$WORK/verify_vendor/bootconfig")" = 'androidboot.selinux=permissive'
test "$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Fq 'delay_sec=95' "$EVID/vendor_boot_mkbootimg_v15d3.txt"; then
  echo 'v15d3 image unexpectedly carries delay_sec=95' >&2; exit 1
fi
for mf in modules.alias modules.softdep modules.dep modules.load modules.load.recovery; do
  cmp "$BASE_RAMDISK/lib/modules/$mf" "$WORK/verify_vendor/ramdisk/lib/modules/$mf"
done

python3 - "$WORK/ramdisk" "$WORK/verify_vendor/ramdisk" "$EVID/ramdisk_hash_verify.txt" <<'PY'
import hashlib, os, sys
src, dst, report = sys.argv[1:4]
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
a, b = files(src), files(dst)
missing = sorted(set(a) - set(b)); extra = sorted(set(b) - set(a))
diff = sorted(k for k in a if k in b and a[k] != b[k])
with open(report, 'w') as f:
    f.write('staged_files=%d extracted_files=%d missing=%d extra=%d diff=%d\n' % (len(a), len(b), len(missing), len(extra), len(diff)))
    f.write('RAMDISK_HASH_VERIFY=%s\n' % ('FAIL' if (missing or extra or diff) else 'PASS'))
print(open(report).read(), end='')
if missing or extra or diff:
    raise SystemExit(1)
PY

{
  echo 'variant=v15d3_normal'
  echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
  echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
  echo 'modules_load_cmp_v15d2=UNCHANGED'
  echo 'modules_load_recovery_cmp_v15d2=UNCHANGED'
  echo 'modules_dep_cmp_v15d2=UNCHANGED'
  echo "qcom_va_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko" | awk '{print $1}')"
  echo "msm_drm_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" | awk '{print $1}')"
  echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
  echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
  echo 'dtb_cmp_vs_stock=PASS'
  echo 'fstab_cmp_vs_v15d2=PASS'
  echo 'bootconfig_cmp_vs_v15d2=PASS'
  cat "$EVID/module_hash_verify.txt"
} > "$EVID/phase2c_v15d3_validation.txt"
cat "$EVID/phase2c_v15d3_validation.txt"

echo '[5/6] add the AVB NONE footer, verify it and record hashes'
cp "$WORK/vendor_boot_618_phase2c_v15d3.img" "$FINAL_AVB"
"$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
  > "$EVID/build/avbtool.log" 2>&1
test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v15d3.img")" "$WORK/vendor_boot_618_phase2c_v15d3.img" "$FINAL_AVB"
"$AVBTOOL" info_image --image "$FINAL_AVB" > "$EVID/avb.info.final.txt" 2>&1
grep -Eq '^Algorithm:[[:space:]]+NONE$' "$EVID/avb.info.final.txt"
grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$EVID/avb.info.final.txt"
grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$EVID/avb.info.final.txt"
grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> '$FINGERPRINT'" "$EVID/avb.info.final.txt"
grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$EVID/avb.info.final.txt"
rm -rf "$WORK/avb_verify"; mkdir -p "$WORK/avb_verify"
cp "$FINAL_AVB" "$WORK/avb_verify/vendor_boot.img"
"$AVBTOOL" verify_image --image "$WORK/avb_verify/vendor_boot.img" > "$EVID/avb.verify.final.txt" 2>&1
grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$EVID/avb.verify.final.txt"
grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$EVID/avb.verify.final.txt"
{
  echo 'variant=v15d3_normal'
  echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
  echo "avb_size=$(stat -c %s "$FINAL_AVB")"
  echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v15d3.img" | awk '{print $1}')"
  echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v15d3.img")"
} > "$EVID/image_v15d3.txt"
cat "$EVID/image_v15d3.txt"
cp "$WORK/vendor_boot_618_phase2c_v15d3.img" "$PURE_IMAGE"

echo '[6/6] re-check all prior images and immutable references after packaging'
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.recheck.txt"
cat "$EVID/prior_images.recheck.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.recheck.txt" || true)" -eq 39
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$V15D2_AVB" "$V15D2_AVB_SHA"
sha_expect "$V15D2_PURE" "$V15D2_PURE_SHA"
sha_expect "$ROOT/final_verification_phase2c_v15d2.txt" "$V15D2_FINAL_SHA"
sha_expect "$V15D2_ROOT/evidence/final_verification_phase2c_v15d2.txt" "$V15D2_FINAL_SHA"
sha_expect "$ROOT/PHASE2C_V15D2_REPORT.md" "$V15D2_REPORT_SHA"
sha_expect "$ROOT/phase2c_v15d2_delta_from_v15d.patch" "$V15D2_PATCH_SHA"
sha_expect "$ROOT/PHASE2C_V15D2_ANALYSIS.md" "$V15D2_ANALYSIS_SHA"
sha_expect "$V14_AVB" "$V14_AVB_SHA"
sha_expect "$V14_PURE" "$V14_PURE_SHA"
sha_expect "$V13_AVB" "$V13_AVB_SHA"
sha_expect "$V13_PURE" "$V13_PURE_SHA"
cp "$NEW_MSM" "$EVID/msm_drm.ko"
cp "$QCOM" "$EVID/qcom_va_minidump.ko"
chmod 644 "$EVID/prior_images.sha256" "$EVID/image_v15d3.txt" "$EVID/phase2c_v15d3_validation.txt" "$EVID/module_hash_verify.txt" "$EVID/msm_drm.ko" "$EVID/qcom_va_minidump.ko"
chmod 755 "$OUT_DIR" "$EVID" 2>/dev/null || true
chmod 644 "$FINAL_AVB" "$PURE_IMAGE"
echo 'PHASE2C_V15D3_PACKAGE=PASS'
