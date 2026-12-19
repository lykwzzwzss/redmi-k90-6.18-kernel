#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v15d4 diagnostic repack (offline; no device access).
# Start from the unchanged v15D3 ramdisk and replace only msm_drm.ko with
# the v15d4 display build (Cesta failure snapshot + read-only GDSC page).
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v15d4"
EVID="$OUT_DIR/evidence"
WORK="$OUT_DIR/work"
V15D3_ROOT="$OUT/phase2c_v15d3"
AOSP=/home/kokomi/kernel_work/android17-6.18
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
BASE_RAMDISK="$V15D3_ROOT/work/ramdisk"
BASE_BOOTCONFIG="$V15D3_ROOT/work/bootconfig_v15d3"
NEW_MSM="$AOSP/bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko"
OLD_MSM="$BASE_RAMDISK/lib/modules/msm_drm.ko"
QCOM="$BASE_RAMDISK/lib/modules/qcom_va_minidump.ko"
DTB="$OUT/phase2c_v7/_stock_vendor/dtb"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
V15D3_AVB="$OUT/vendor_boot_618_phase2c_v15d3_avb.img"
V15D3_PURE="$V15D3_ROOT/vendor_boot_618_phase2c_v15d3.img"
V15D3_EVID="$V15D3_ROOT/evidence"
V14_AVB="$OUT/vendor_boot_618_phase2c_v14_avb.img"
V14_PURE="$OUT/phase2c_v14/vendor_boot_618_phase2c_v14.img"
V13_AVB="$OUT/vendor_boot_618_phase2c_v13_avb.img"
V13_PURE="$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
FINAL_AVB="$OUT/vendor_boot_618_phase2c_v15d4_avb.img"
PURE_IMAGE="$OUT_DIR/vendor_boot_618_phase2c_v15d4.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"
NEW_MSM_SHA=eed3a9e8aa89b5ee8752215c5a26a663cde26eabefdcbef48602088cb97a9a30
OLD_MSM_SHA=904a2cfe5958c9dfd85ca50565effde85ad26eff2a3ca23caa4b506e082a5c43
QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
V15D3_AVB_SHA=11c90f4261f1224828276472a94ada00f23782e28e196bc04afa0a3e01bd4786
V15D3_PURE_SHA=7c71645a8cfc657a31de0a3f74d18df963ffbb779cc76713560009b491f66c42
V15D3_FINAL_SHA=0a0da0d4c97b079a8e3ac6b7947ed0f44c593ec2e91bf3a5b079107f49735e6f
V15D3_REPORT_SHA=6911ed64530588f3159a94b237677c391089f65a111c04f25e70f5d53fc1169d
V15D3_PATCH_SHA=3a8f93e9c010e26df0e6134ecd4c1ec76ebd62349c3b5f8c9ad9f4ebcf4e5bc6
BASE_CESTA_SHA=edac684fcbfa872648bdebbf78ab1ec6dffdffa8104c9093f7ca63b5f2b523b5
V15D4_CESTA_SHA=35c834e5fee6ba95c2a56660d8bd76a83d19876cb2d87cfcd30a447597a96258
V15D4_CESTA_H_SHA=dd9c1519095ac0bd77dfac61bd92b605b9c75497e8acfc37d7cf695e56baea61
V15D4_PATCH_SHA=d9e5cd95a968267e1202e154e80b98363707ec53a0ce57d2ed11914907cc10f5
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
         "$V15D3_AVB" "$V15D3_PURE" \
         "$V15D3_ROOT/evidence/final_verification_phase2c_v15d3.txt" \
         "$ROOT/PHASE2C_V15D3_REPORT.md" \
         "$ROOT/phase2c_v15d3_delta_from_v15d2.patch" \
         "$BASE_RAMDISK/lib/modules/modules.load" \
         "$BASE_RAMDISK/lib/modules/modules.load.recovery" \
         "$BASE_RAMDISK/lib/modules/modules.dep" \
         "$BASE_RAMDISK/lib/modules/modules.alias" \
         "$BASE_RAMDISK/lib/modules/modules.softdep"; do
  test -e "$f" || { echo "missing input: $f" >&2; exit 1; }
done

echo '[0/6] verify immutable v15D3 inputs and historical-image manifest'
sha_expect "$NEW_MSM" "$NEW_MSM_SHA"
sha_expect "$OLD_MSM" "$OLD_MSM_SHA"
sha_expect "$QCOM" "$QCOM_SHA"
sha_expect "$V15D3_AVB" "$V15D3_AVB_SHA"
sha_expect "$V15D3_PURE" "$V15D3_PURE_SHA"
sha_expect "$ROOT/final_verification_phase2c_v15d3.txt" "$V15D3_FINAL_SHA"
sha_expect "$V15D3_ROOT/evidence/final_verification_phase2c_v15d3.txt" "$V15D3_FINAL_SHA"
sha_expect "$ROOT/PHASE2C_V15D3_REPORT.md" "$V15D3_REPORT_SHA"
sha_expect "$ROOT/phase2c_v15d3_delta_from_v15d2.patch" "$V15D3_PATCH_SHA"
sha_expect "$OUT_DIR/evidence/pre_v15d4/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$BASE_CESTA_SHA"
sha_expect "$AOSP/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$V15D4_CESTA_SHA"
sha_expect "$AOSP/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h" "$V15D4_CESTA_H_SHA"
sha_expect "$ROOT/phase2c_v15d4_delta_from_v15d3.patch" "$V15D4_PATCH_SHA"
sha_expect "$V14_AVB" "$V14_AVB_SHA"
sha_expect "$V14_PURE" "$V14_PURE_SHA"
sha_expect "$V13_AVB" "$V13_AVB_SHA"
sha_expect "$V13_PURE" "$V13_PURE_SHA"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
test "$(find "$BASE_RAMDISK/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Eq '^(k90_kmsg_ro|k90_boot_dumper)\.ko$' "$BASE_RAMDISK/lib/modules/modules.load"; then
  echo 'v15D3 base unexpectedly contains a k90 capture/live module' >&2; exit 1
fi

( cd "$OUT" && {
    ls -1 vendor_boot_618_*_avb.img | grep -v '^vendor_boot_618_phase2c_v15d4_avb.img$' | LC_ALL=C sort | xargs sha256sum
    sha256sum vendor_dlkm_618_v7.img
    sha256sum phase2c_v13/vendor_boot_618_phase2c_v13.img
    sha256sum phase2c_v14/vendor_boot_618_phase2c_v14.img
    sha256sum phase2c_v15d/vendor_boot_618_phase2c_v15d.img
    sha256sum phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img
    sha256sum phase2c_v15d3/vendor_boot_618_phase2c_v15d3.img
  } ) > "$EVID/prior_images.sha256"
test "$(wc -l < "$EVID/prior_images.sha256")" -eq 41
test "$(grep -c 'vendor_boot_618_phase2c_v15d4_avb.img' "$EVID/prior_images.sha256" || true)" -eq 0
test "$(grep -c 'vendor_boot_618_phase2c_v15d3_avb.img' "$EVID/prior_images.sha256" || true)" -eq 1
test "$(grep -c 'phase2c_v15d3/vendor_boot_618_phase2c_v15d3.img' "$EVID/prior_images.sha256" || true)" -eq 1
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.check.txt"
cat "$EVID/prior_images.check.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.check.txt" || true)" -eq 41
test "$(grep -c 'FAILED' "$EVID/prior_images.check.txt" || true)" -eq 0

echo '[1/6] stage the v15D3 ramdisk, replace only msm_drm.ko and verify module delta'
mkdir -p "$WORK/ramdisk"
cp -a "$BASE_RAMDISK/." "$WORK/ramdisk/"
chmod -R u+rwX "$WORK/ramdisk"
cp "$NEW_MSM" "$WORK/ramdisk/lib/modules/msm_drm.ko"
chmod 644 "$WORK/ramdisk/lib/modules/msm_drm.ko"
cp "$BASE_BOOTCONFIG" "$WORK/bootconfig_v15d4"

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
    f.write('modules_dep_unchanged_vs_v15d3=PASS\n')
    f.write('modules_load_unchanged_vs_v15d3=PASS\n')
    f.write('modules_load_recovery_unchanged_vs_v15d3=PASS\n')
    f.write('modules_alias_unchanged_vs_v15d3=PASS\n')
    f.write('modules_softdep_unchanged_vs_v15d3=PASS\n')
    f.write('modules_load_order_minidump_before_qcom_va_before_msm_drm=PASS\n')
    f.write('other_186_modules_unchanged=PASS\n')
    f.write('msm_kgsl_unchanged=PASS\n')
    f.write('MODULE_DELTA_V15D3_TO_V15D4=PASS\n')
print(open(os.path.join(evid, 'module_hash_verify.txt')).read(), end='')
PY

echo '[2/6] verify v15D4 msm_drm strings/symbols and retained diagnostics'
readelf -n "$NEW_MSM" > "$EVID/msm_drm.new.readelf_n.txt"
readelf -n "$OLD_MSM" > "$EVID/msm_drm.old.readelf_n.txt"
readelf -p .modinfo "$NEW_MSM" > "$EVID/msm_drm.new.modinfo.txt"
grep -F 'depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey' "$EVID/msm_drm.new.modinfo.txt" > /dev/null
for s in 'SDE_DIAG cesta_fail_snapshot:' 'SDE_DIAG cesta_gdsc_snapshot:' 'checkpoint=pre_clk' 'checkpoint=post_clk' 'checkpoint=post_check' 'gdscr=0x%x' 'gdsc_cfg=0x%x' 'gdsc_ok=%d' 'dispcc gdsc io mapping failed' 'SDE_DIAG power_disable_failure' 'SDE_DIAG kms_irq' 'diag mode2:' 'diag SCC[' 'diag sw_client' 'SDE_DIAG va_md_register' 'SDE_DIAG va_md_notify_handler'; do
  strings -a "$NEW_MSM" | grep -F "$s" > /dev/null || { echo "missing diagnostic string: $s" >&2; exit 1; }
done
nm "$NEW_MSM" | grep -E ' t _sde_cesta_read_fail_snapshot$| T sde_cesta_resource_disable$| U devm_ioremap$' > /dev/null
nm -u "$OLD_MSM" | awk '{print $NF}' | LC_ALL=C sort > "$EVID/msm_drm.undefined.old.txt"
nm -u "$NEW_MSM" | awk '{print $NF}' | LC_ALL=C sort > "$EVID/msm_drm.undefined.new.txt"
diff -u "$EVID/msm_drm.undefined.old.txt" "$EVID/msm_drm.undefined.new.txt" > "$EVID/msm_drm.undefined.diff.txt" || true
cat "$EVID/msm_drm.undefined.diff.txt"
test ! -s "$EVID/msm_drm.undefined.diff.txt"
echo 'qcom_va_sha256='"$(sha256sum "$QCOM" | awk '{print $1}')"
echo 'new_msm_drm_sha256='"$(sha256sum "$NEW_MSM" | awk '{print $1}')"
echo 'new_msm_drm_size='$(stat -c %s "$NEW_MSM")
echo 'new_msm_drm_build_id='$(readelf -n "$NEW_MSM" | sed -n 's/.*Build ID: //p')
echo 'gdsc_snapshot_strings_present=PASS'
echo 'new_undefined_symbols=0'
echo 'retained_diagnostics=PASS'

echo '[3/6] pack the vendor ramdisk and check roundtrip'
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
( cd "$WORK/ramdisk" && find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v15d4.cpio" )
lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v15d4.cpio" "$WORK/vendor_ramdisk_phase2c_v15d4.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v15d4.lz4" "$WORK/vendor_ramdisk_phase2c_v15d4.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_phase2c_v15d4.cpio" "$WORK/vendor_ramdisk_phase2c_v15d4.roundtrip.cpio"

echo '[4/6] build the vendor_boot image and validate contents'
"$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v15d4.img" --header_version 4 \
  --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
  --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
  --dtb_offset 0x0000000001f00000 \
  --vendor_cmdline "$BASE_CMDLINE" --board "" \
  --dtb "$DTB" --vendor_bootconfig "$WORK/bootconfig_v15d4" \
  --ramdisk_type 1 --ramdisk_name "" \
  --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v15d4.lz4" > "$EVID/mkbootimg_phase2c_v15d4.log" 2>&1
unpack_image "$WORK/vendor_boot_618_phase2c_v15d4.img" "$WORK/verify_vendor"
"$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v15d4.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg_v15d4.txt" 2>&1
cmp "$DTB" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_v15d4" "$WORK/verify_vendor/bootconfig"
cmp "$BASE_RAMDISK/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
cmp "$NEW_MSM" "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko"
cmp "$QCOM" "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko"
test "$(wc -l < "$WORK/verify_vendor/bootconfig")" -eq 7
test "$(tail -n1 "$WORK/verify_vendor/bootconfig")" = 'androidboot.selinux=permissive'
test "$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Fq 'delay_sec=95' "$EVID/vendor_boot_mkbootimg_v15d4.txt"; then
  echo 'v15d4 image unexpectedly carries delay_sec=95' >&2; exit 1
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
  echo 'variant=v15d4_normal'
  echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
  echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
  echo 'modules_load_cmp_v15d3=UNCHANGED'
  echo 'modules_load_recovery_cmp_v15d3=UNCHANGED'
  echo 'modules_dep_cmp_v15d3=UNCHANGED'
  echo "qcom_va_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko" | awk '{print $1}')"
  echo "msm_drm_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" | awk '{print $1}')"
  echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
  echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
  echo 'dtb_cmp_vs_stock=PASS'
  echo 'fstab_cmp_vs_v15d3=PASS'
  echo 'bootconfig_cmp_vs_v15d3=PASS'
  cat "$EVID/module_hash_verify.txt"
} > "$EVID/phase2c_v15d4_validation.txt"
cat "$EVID/phase2c_v15d4_validation.txt"

echo '[5/6] add the AVB NONE footer, verify it and record hashes'
cp "$WORK/vendor_boot_618_phase2c_v15d4.img" "$FINAL_AVB"
"$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
  > "$EVID/build/avbtool.log" 2>&1
test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v15d4.img")" "$WORK/vendor_boot_618_phase2c_v15d4.img" "$FINAL_AVB"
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
  echo 'variant=v15d4_normal'
  echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
  echo "avb_size=$(stat -c %s "$FINAL_AVB")"
  echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v15d4.img" | awk '{print $1}')"
  echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v15d4.img")"
} > "$EVID/image_v15d4.txt"
cat "$EVID/image_v15d4.txt"
cp "$WORK/vendor_boot_618_phase2c_v15d4.img" "$PURE_IMAGE"

echo '[6/6] re-check all prior images and immutable references after packaging'
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.recheck.txt"
cat "$EVID/prior_images.recheck.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.recheck.txt" || true)" -eq 41
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$V15D3_AVB" "$V15D3_AVB_SHA"
sha_expect "$V15D3_PURE" "$V15D3_PURE_SHA"
sha_expect "$ROOT/final_verification_phase2c_v15d3.txt" "$V15D3_FINAL_SHA"
sha_expect "$V15D3_ROOT/evidence/final_verification_phase2c_v15d3.txt" "$V15D3_FINAL_SHA"
sha_expect "$ROOT/PHASE2C_V15D3_REPORT.md" "$V15D3_REPORT_SHA"
sha_expect "$ROOT/phase2c_v15d3_delta_from_v15d2.patch" "$V15D3_PATCH_SHA"
sha_expect "$OUT_DIR/evidence/pre_v15d4/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$BASE_CESTA_SHA"
sha_expect "$ROOT/phase2c_v15d4_delta_from_v15d3.patch" "$V15D4_PATCH_SHA"
sha_expect "$AOSP/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c" "$V15D4_CESTA_SHA"
sha_expect "$AOSP/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h" "$V15D4_CESTA_H_SHA"
sha_expect "$V14_AVB" "$V14_AVB_SHA"
sha_expect "$V14_PURE" "$V14_PURE_SHA"
sha_expect "$V13_AVB" "$V13_AVB_SHA"
sha_expect "$V13_PURE" "$V13_PURE_SHA"
cp "$NEW_MSM" "$EVID/msm_drm.ko"
cp "$QCOM" "$EVID/qcom_va_minidump.ko"
chmod 644 "$EVID/prior_images.sha256" "$EVID/image_v15d4.txt" "$EVID/phase2c_v15d4_validation.txt" "$EVID/module_hash_verify.txt" "$EVID/msm_drm.ko" "$EVID/qcom_va_minidump.ko"
chmod 755 "$OUT_DIR" "$EVID" 2>/dev/null || true
chmod 644 "$FINAL_AVB" "$PURE_IMAGE"
echo 'PHASE2C_V15D4_PACKAGE=PASS'