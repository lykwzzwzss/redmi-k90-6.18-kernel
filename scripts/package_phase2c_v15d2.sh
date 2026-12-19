#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v15d2 diagnostic repack (offline; no device access).
# Start from the unchanged v15D normal ramdisk and replace only
# qcom_va_minidump.ko with the v15d2 build (display group default enable=1).
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v15d2"
EVID="$OUT_DIR/evidence"
WORK="$OUT_DIR/work"
V15D_ROOT="$OUT/phase2c_v15d"
AOSP=/home/kokomi/kernel_work/android17-6.18
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
BASE_RAMDISK="$V15D_ROOT/work/ramdisk"
BASE_BOOTCONFIG="$V15D_ROOT/work/bootconfig_v15d"
NEW_QCOM="$AOSP/bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko"
OLD_QCOM="$BASE_RAMDISK/lib/modules/qcom_va_minidump.ko"
OLD_MSM="$BASE_RAMDISK/lib/modules/msm_drm.ko"
DTB="$OUT/phase2c_v7/_stock_vendor/dtb"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
V15D_AVB="$OUT/vendor_boot_618_phase2c_v15d_avb.img"
V15D_PURE="$V15D_ROOT/vendor_boot_618_phase2c_v15d.img"
V14_AVB="$OUT/vendor_boot_618_phase2c_v14_avb.img"
V14_PURE="$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img"
V13_AVB="$OUT/vendor_boot_618_phase2c_v13_avb.img"
V13_PURE="$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
FINAL_AVB="$OUT/vendor_boot_618_phase2c_v15d2_avb.img"
PURE_IMAGE="$OUT_DIR/vendor_boot_618_phase2c_v15d2.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"
NEW_QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
OLD_QCOM_SHA=8ff28866182d7ca360b5b16a19966491d7e395a91d06e9e1827d0ec904311985
V15D_MSM_SHA=82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6
V15D_AVB_SHA=af771aaa430bb4a48b03c353914974b3570213cd88e217de3dbb55d39cc658f9
V15D_PURE_SHA=ebbfac8fe6291038f5833fc3d8163d8f7d2f2102fcb2a0b056fe5d07ba1f1a02
V15D_FINAL_SHA=b47bc8c28a2209ae93fe237c24a39b07b7e20cf225c0523d9dab37edfc593401
V15D_REPORT_SHA=49d65d4fd4f83e7665bb3f59194c3d95abc558260b018c01157a5344c26b9f35
V15D_PATCH_SHA=8cf8c29f77b7c86c0c84032cdbbe4581514e208aca30cb8777b4a224ec3524e3
V14_AVB_SHA=2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279
V14_PURE_SHA=b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
GKI_IMAGE_SHA=563ce1109fbd7814dcba0361637168a13a3fa56450feae5eaaf01df5805916d2
BOOT618_AVB_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
GKI_IMAGE=/home/kokomi/kernel_work/dist_android17_618/Image
BOOT618_AVB="$ROOT/out_phase1_boot/boot_618_avb.img"

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2
    exit 1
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

for f in "$DTB" "$NEW_QCOM" "$OLD_QCOM" "$OLD_MSM" "$BASE_BOOTCONFIG" \
         "$GKI_IMAGE" "$BOOT618_AVB" "$V15D_AVB" "$V15D_PURE" \
         "$V14_AVB" "$V14_PURE" "$V13_AVB" "$V13_PURE" "$DLKM_OUT" \
         "$BASE_RAMDISK/lib/modules/modules.load" \
         "$BASE_RAMDISK/lib/modules/modules.load.recovery" \
         "$BASE_RAMDISK/lib/modules/modules.dep" \
         "$BASE_RAMDISK/lib/modules/modules.alias" \
         "$BASE_RAMDISK/lib/modules/modules.softdep"; do
  test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done

echo '[0/6] verify immutable inputs and the historical-image manifest'
sha_expect "$NEW_QCOM" "$NEW_QCOM_SHA"
sha_expect "$OLD_QCOM" "$OLD_QCOM_SHA"
sha_expect "$OLD_MSM" "$V15D_MSM_SHA"
sha_expect "$V15D_AVB" "$V15D_AVB_SHA"
sha_expect "$V15D_PURE" "$V15D_PURE_SHA"
sha_expect "$ROOT/final_verification_phase2c_v15d.txt" "$V15D_FINAL_SHA"
sha_expect "$ROOT/PHASE2C_V15D_REPORT.md" "$V15D_REPORT_SHA"
sha_expect "$ROOT/phase2c_v15d_delta_from_v14.patch" "$V15D_PATCH_SHA"
sha_expect "$V14_AVB" "$V14_AVB_SHA"
sha_expect "$V14_PURE" "$V14_PURE_SHA"
sha_expect "$V13_AVB" "$V13_AVB_SHA"
sha_expect "$V13_PURE" "$V13_PURE_SHA"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$GKI_IMAGE" "$GKI_IMAGE_SHA"
sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
test "$(find "$BASE_RAMDISK/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Eq '^(k90_kmsg_ro|k90_boot_dumper)\.ko$' "$BASE_RAMDISK/lib/modules/modules.load"; then
  echo 'v15d base unexpectedly contains a k90 capture/live module' >&2; exit 1
fi

( cd "$OUT" && {
    ls -1 vendor_boot_618_*_avb.img | grep -v '^vendor_boot_618_phase2c_v15d2_avb.img$' | LC_ALL=C sort | xargs sha256sum
    sha256sum vendor_dlkm_618_v7.img
    sha256sum phase2c_v13/vendor_boot_618_phase2c_v13.img
    sha256sum phase2c_v14/vendor_boot_618_phase2c_v14.img
    sha256sum phase2c_v15d/vendor_boot_618_phase2c_v15d.img
  } ) > "$EVID/prior_images.sha256"
test "$(wc -l < "$EVID/prior_images.sha256")" -eq 37
test "$(grep -c 'vendor_boot_618_phase2c_v15d_avb.img' "$EVID/prior_images.sha256" || true)" -eq 1
test "$(grep -c 'phase2c_v15d/vendor_boot_618_phase2c_v15d.img' "$EVID/prior_images.sha256" || true)" -eq 1
test "$(grep -c 'vendor_boot_618_phase2c_v15d2_avb.img' "$EVID/prior_images.sha256" || true)" -eq 0
test "$(grep -c 'phase2c_v15d2' "$EVID/prior_images.sha256" || true)" -eq 0
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.check.txt"
cat "$EVID/prior_images.check.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.check.txt" || true)" -eq 37
test "$(grep -c 'FAILED' "$EVID/prior_images.check.txt" || true)" -eq 0

echo '[1/6] stage the v15D ramdisk, replace only qcom_va_minidump.ko and verify module delta'
mkdir -p "$WORK/ramdisk"
cp -a "$BASE_RAMDISK/." "$WORK/ramdisk/"
chmod -R u+rwX "$WORK/ramdisk"
cp "$NEW_QCOM" "$WORK/ramdisk/lib/modules/qcom_va_minidump.ko"
chmod 644 "$WORK/ramdisk/lib/modules/qcom_va_minidump.ko"
cp "$BASE_BOOTCONFIG" "$WORK/bootconfig_v15d2"

python3 - "$BASE_RAMDISK" "$WORK/ramdisk" "$OLD_QCOM_SHA" "$NEW_QCOM_SHA" "$V15D_MSM_SHA" "$EVID" "$OLD_QCOM" "$NEW_QCOM" <<'PY'
import hashlib, os, sys
base, new, old_qsha, new_qsha, msm_sha, evid, old_mod, new_mod = sys.argv[1:9]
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
assert changed == ['lib/modules/qcom_va_minidump.ko'], changed
assert a['lib/modules/qcom_va_minidump.ko'] == old_qsha and b['lib/modules/qcom_va_minidump.ko'] == new_qsha
assert a['lib/modules/msm_drm.ko'] == b['lib/modules/msm_drm.ko'] == msm_sha
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
assert not [x for x in os.listdir(m) if x.startswith('k90')]
assert all(a['lib/modules/' + x] == b['lib/modules/' + x] for x in mods if x != 'qcom_va_minidump.ko')
for mf in ('modules.alias', 'modules.softdep', 'modules.dep', 'modules.load', 'modules.load.recovery'):
    assert open(os.path.join(m, mf), 'rb').read() == open(os.path.join(base, 'lib/modules', mf), 'rb').read(), mf
load = [x.rstrip() for x in open(os.path.join(m, 'modules.load')).read().splitlines() if x.strip()]
assert len(load) == 187 and len(set(load)) == 187 and set(load) == set(mods)
assert load.index('minidump.ko') < load.index('qcom_va_minidump.ko') < load.index('msm_drm.ko')
with open(os.path.join(evid, 'module_hash_verify.txt'), 'w') as f:
    f.write('ramdisk_files=194\n')
    f.write('changed_files=1\n')
    f.write('changed=lib/modules/qcom_va_minidump.ko\n')
    f.write('old_qcom_va_sha256=' + old_qsha + '\n')
    f.write('new_qcom_va_sha256=' + new_qsha + '\n')
    f.write('msm_drm_sha256=' + msm_sha + '\n')
    f.write('msm_drm_unchanged=PASS\n')
    f.write('module_count=187\n')
    f.write('modules_load_lines=187\n')
    f.write('modules_dep_unchanged_vs_v15d=PASS\n')
    f.write('modules_load_unchanged_vs_v15d=PASS\n')
    f.write('modules_load_recovery_unchanged_vs_v15d=PASS\n')
    f.write('modules_alias_unchanged_vs_v15d=PASS\n')
    f.write('modules_softdep_unchanged_vs_v15d=PASS\n')
    f.write('modules_load_order_minidump_before_qcom_va_before_msm_drm=PASS\n')
    f.write('other_186_modules_unchanged=PASS\n')
    f.write('MODULE_DELTA_V15D_TO_V15D2=PASS\n')
print(open(os.path.join(evid, 'module_hash_verify.txt')).read(), end='')
PY

echo '[2/6] verify qcom_va metadata, new pr_info and undefined symbol delta'
readelf -n "$NEW_QCOM" > "$EVID/qcom_va.new.readelf_n.txt"
readelf -p .modinfo "$NEW_QCOM" > "$EVID/qcom_va.new.modinfo.txt"
readelf -p .modinfo "$OLD_QCOM" > "$EVID/qcom_va.old.modinfo.txt"
grep -F 'depends=minidump' "$EVID/qcom_va.new.modinfo.txt" > /dev/null
grep -F 'depends=minidump' "$EVID/qcom_va.old.modinfo.txt" > /dev/null
strings -a "$NEW_QCOM" | grep -F 'display group default enable=1' > "$EVID/qcom_va.enable_string.txt"
cat "$EVID/qcom_va.enable_string.txt"
if strings -a "$OLD_QCOM" | grep -Fq 'display group default enable=1'; then
  echo 'old qcom_va unexpectedly contains the new enable string' >&2; exit 1
fi
nm -u "$OLD_QCOM" | awk '{print $NF}' | LC_ALL=C sort > "$EVID/qcom_va.undefined.old.txt"
nm -u "$NEW_QCOM" | awk '{print $NF}' | LC_ALL=C sort > "$EVID/qcom_va.undefined.new.txt"
diff -u "$EVID/qcom_va.undefined.old.txt" "$EVID/qcom_va.undefined.new.txt" > "$EVID/qcom_va.undefined.diff.txt" || true
cat "$EVID/qcom_va.undefined.diff.txt"
test "$(grep -c '^+[^+]' "$EVID/qcom_va.undefined.diff.txt" || true)" -eq 1
test "$(grep -c '^-[^-]' "$EVID/qcom_va.undefined.diff.txt" || true)" -eq 0
grep -Fq '+strcmp' "$EVID/qcom_va.undefined.diff.txt"
{
  echo 'variant=v15d2_normal'
  echo "new_qcom_va_sha256=$NEW_QCOM_SHA"
  echo "old_qcom_va_sha256=$OLD_QCOM_SHA"
  echo "msm_drm_sha256=$V15D_MSM_SHA"
  echo "new_qcom_va_size=$(stat -c %s "$NEW_QCOM")"
  echo "new_qcom_va_build_id=$(readelf -n "$NEW_QCOM" | sed -n 's/.*Build ID: //p')"
  echo 'qcom_va_modinfo_depends=minidump'
  echo 'qcom_va_new_enable_print=display group default enable=1'
  echo 'qcom_va_new_undefined=+strcmp (kernel export)'
  echo 'msm_drm_rebuilt=no; hash unchanged'
} > "$EVID/qcom_va_module_verify_v15d2.txt"
cat "$EVID/qcom_va_module_verify_v15d2.txt"

echo '[3/6] pack the vendor ramdisk and check roundtrip'
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
( cd "$WORK/ramdisk" && find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v15d2.cpio" )
lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v15d2.cpio" "$WORK/vendor_ramdisk_phase2c_v15d2.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v15d2.lz4" "$WORK/vendor_ramdisk_phase2c_v15d2.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_phase2c_v15d2.cpio" "$WORK/vendor_ramdisk_phase2c_v15d2.roundtrip.cpio"

echo '[4/6] build the vendor_boot image and validate contents'
"$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v15d2.img" --header_version 4 \
  --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
  --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
  --dtb_offset 0x0000000001f00000 \
  --vendor_cmdline "$BASE_CMDLINE" --board "" \
  --dtb "$DTB" --vendor_bootconfig "$WORK/bootconfig_v15d2" \
  --ramdisk_type 1 --ramdisk_name "" \
  --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v15d2.lz4" > "$EVID/mkbootimg_phase2c_v15d2.log" 2>&1
unpack_image "$WORK/vendor_boot_618_phase2c_v15d2.img" "$WORK/verify_vendor"
"$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v15d2.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg_v15d2.txt" 2>&1
cmp "$DTB" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_v15d2" "$WORK/verify_vendor/bootconfig"
cmp "$BASE_RAMDISK/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
cmp "$NEW_QCOM" "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko"
cmp "$OLD_MSM" "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko"
test "$(wc -l < "$WORK/verify_vendor/bootconfig")" -eq 7
test "$(tail -n1 "$WORK/verify_vendor/bootconfig")" = 'androidboot.selinux=permissive'
test "$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Fq 'delay_sec=95' "$EVID/vendor_boot_mkbootimg_v15d2.txt"; then
  echo 'v15d2 image unexpectedly carries delay_sec=95' >&2; exit 1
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
  echo 'variant=v15d2_normal'
  echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
  echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
  echo 'modules_load_cmp_v15d=UNCHANGED'
  echo 'modules_load_recovery_cmp_v15d=UNCHANGED'
  echo 'modules_dep_cmp_v15d=UNCHANGED'
  echo "qcom_va_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko" | awk '{print $1}')"
  echo "msm_drm_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" | awk '{print $1}')"
  echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
  echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
  echo 'dtb_cmp_vs_stock=PASS'
  echo 'fstab_cmp_vs_v15d=PASS'
  echo 'bootconfig_cmp_vs_v15d=PASS'
  cat "$EVID/module_hash_verify.txt"
  cat "$EVID/qcom_va_module_verify_v15d2.txt"
} > "$EVID/phase2c_v15d2_validation.txt"
cat "$EVID/phase2c_v15d2_validation.txt"

echo '[5/6] add the AVB NONE footer, verify it and record hashes'
cp "$WORK/vendor_boot_618_phase2c_v15d2.img" "$FINAL_AVB"
"$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
  > "$EVID/build/avbtool.log" 2>&1
test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v15d2.img")" "$WORK/vendor_boot_618_phase2c_v15d2.img" "$FINAL_AVB"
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
  echo 'variant=v15d2_normal'
  echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
  echo "avb_size=$(stat -c %s "$FINAL_AVB")"
  echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v15d2.img" | awk '{print $1}')"
  echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v15d2.img")"
} > "$EVID/image_v15d2.txt"
cat "$EVID/image_v15d2.txt"
cp "$WORK/vendor_boot_618_phase2c_v15d2.img" "$PURE_IMAGE"

echo '[6/6] re-check all prior images and immutable references after packaging'
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.recheck.txt"
cat "$EVID/prior_images.recheck.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.recheck.txt" || true)" -eq 37
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$GKI_IMAGE" "$GKI_IMAGE_SHA"
sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
sha_expect "$V15D_AVB" "$V15D_AVB_SHA"
sha_expect "$V15D_PURE" "$V15D_PURE_SHA"
sha_expect "$ROOT/final_verification_phase2c_v15d.txt" "$V15D_FINAL_SHA"
sha_expect "$ROOT/PHASE2C_V15D_REPORT.md" "$V15D_REPORT_SHA"
sha_expect "$ROOT/phase2c_v15d_delta_from_v14.patch" "$V15D_PATCH_SHA"
sha_expect "$V14_AVB" "$V14_AVB_SHA"
sha_expect "$V14_PURE" "$V14_PURE_SHA"
sha_expect "$V13_AVB" "$V13_AVB_SHA"
sha_expect "$V13_PURE" "$V13_PURE_SHA"
cp "$NEW_QCOM" "$EVID/qcom_va_minidump.ko"
chmod 644 "$EVID/prior_images.sha256" "$EVID/image_v15d2.txt" "$EVID/phase2c_v15d2_validation.txt" "$EVID/module_hash_verify.txt" "$EVID/qcom_va_module_verify_v15d2.txt"
chmod 755 "$OUT_DIR" "$EVID" 2>/dev/null || true
chmod 644 "$FINAL_AVB" "$PURE_IMAGE"
echo 'PHASE2C_V15D2_PACKAGE=PASS'
