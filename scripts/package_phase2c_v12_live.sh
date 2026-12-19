#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v12 live: add k90_kmsg_ro.ko to the v12 normal image.
# Offline only.  Starts from the v12 187-module ramdisk and never modifies
# the v12 image or any earlier image.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
STOCK_VENDOR_BOOT="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
V7_ROOT="$OUT/phase2c_v7"
V12_ROOT="$OUT/phase2c_v12"
LIVE_ROOT="$OUT/phase2c_v12_live"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"

NEW_MOD="$BIN/k90/stubs/k90_kmsg_ro/k90_kmsg_ro.ko"
NEW_MOD_SHA="03a5a51a350d7e5d495be18c9e1792dcb956fde704fe730071d2991b5ac973f3"
V12_NORMAL_SHA="521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0"
V12_CAPTURE_SHA="3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5"
DLKM_SHA="a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb"
BASE_RAMDISK="$V12_ROOT/normal/work/ramdisk"
BASE_BOOTCONFIG="$V12_ROOT/normal/work/bootconfig_v12"
FINAL_AVB="$OUT/vendor_boot_618_phase2c_v12_live_avb.img"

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
  rm -rf "$dest"
  mkdir -p "$dest"
  "$UNPACK_BOOTIMG" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  (cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio") > "$dest/cpio.log" 2>&1
}

mkdir -p "$LIVE_ROOT/evidence"
for f in "$STOCK_VENDOR_BOOT" "$NEW_MOD" "$BASE_BOOTCONFIG" \
         "$V7_ROOT/_stock_vendor/dtb" \
         "$BASE_RAMDISK/lib/modules/modules.load" \
         "$BASE_RAMDISK/lib/modules/modules.load.recovery" \
         "$BASE_RAMDISK/lib/modules/modules.dep" \
         "$V12_ROOT/evidence/prior_images.sha256"; do
  test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done

sha_expect "$NEW_MOD" "$NEW_MOD_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v12_avb.img" "$V12_NORMAL_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" "$V12_CAPTURE_SHA"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
test "$(find "$BASE_RAMDISK/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187

echo '[0/6] verify v12 and all earlier images before packaging'
cp "$V12_ROOT/evidence/prior_images.sha256" "$LIVE_ROOT/evidence/prior_images.sha256"
cat >> "$LIVE_ROOT/evidence/prior_images.sha256" <<'EOF'
521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0  vendor_boot_618_phase2c_v12_avb.img
3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5  vendor_boot_618_phase2c_v12_capture_avb.img
EOF
test "$(wc -l < "$LIVE_ROOT/evidence/prior_images.sha256")" -eq 25
( cd "$OUT" && sha256sum -c "$LIVE_ROOT/evidence/prior_images.sha256" ) | tee "$LIVE_ROOT/evidence/prior_images.check.txt"

WORK="$LIVE_ROOT/work"
EVID="$LIVE_ROOT/evidence"
rm -rf "$WORK"
mkdir -p "$WORK/ramdisk" "$EVID/build"
cp -a "$BASE_RAMDISK/." "$WORK/ramdisk/"
chmod -R u+rwX "$WORK/ramdisk"

echo '[1/6] add k90_kmsg_ro.ko and update only the required manifests'
cp "$NEW_MOD" "$WORK/ramdisk/lib/modules/k90_kmsg_ro.ko"
chmod 644 "$WORK/ramdisk/lib/modules/k90_kmsg_ro.ko"
cp "$NEW_MOD" "$EVID/k90_kmsg_ro.ko"
sha256sum "$EVID/k90_kmsg_ro.ko" > "$EVID/modules.sha256"

python3 - "$BASE_RAMDISK" "$WORK/ramdisk" "$NEW_MOD_SHA" "$EVID" <<'PY'
import hashlib, os, sys
v12dir, livedir, newsha, evid = sys.argv[1:5]
def sha(path):
    return hashlib.sha256(open(path, 'rb').read()).hexdigest()
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = sha(p)
    return out
a, b = files(v12dir), files(livedir)
expected_changed = {
    'lib/modules/modules.load',
    'lib/modules/modules.load.recovery',
    'lib/modules/modules.dep',
}
added = set(b) - set(a)
assert added == {'lib/modules/k90_kmsg_ro.ko'}, sorted(added)
assert not (set(a) - set(b)), sorted(set(a) - set(b))
assert all(a[name] == b[name] for name in a), 'v12 files changed before manifest update'
assert b['lib/modules/k90_kmsg_ro.ko'] == newsha
def read_lines(path):
    return open(path).read().splitlines()
oldload = read_lines(os.path.join(v12dir, 'lib/modules/modules.load'))
oldrec = read_lines(os.path.join(v12dir, 'lib/modules/modules.load.recovery'))
assert oldload == oldrec, 'v12 modules.load.recovery differs from modules.load'
assert len(oldload) == 187
assert 'k90_kmsg_ro.ko' not in oldload
newload = ['k90_kmsg_ro.ko'] + oldload
assert len(newload) == 188
assert newload[0] == 'k90_kmsg_ro.ko'
assert newload[1:] == oldload
for name in ('modules.load', 'modules.load.recovery'):
    open(os.path.join(livedir, 'lib/modules', name), 'w').write('\n'.join(newload) + '\n')
    assert read_lines(os.path.join(livedir, 'lib/modules', name)) == newload
olddep = [l for l in read_lines(os.path.join(v12dir, 'lib/modules/modules.dep')) if l.strip()]
assert len(olddep) == 187
assert not any('k90_kmsg_ro.ko' in l for l in olddep)
keys = [l.split(':', 1)[0] for l in olddep]
newpath = '/lib/modules/k90_kmsg_ro.ko'
assert all(k != newpath for k in keys)
insert_at = next(i for i, k in enumerate(keys) if k > newpath)
assert keys[insert_at - 1] < newpath < keys[insert_at]
newdep = olddep[:insert_at] + [newpath + ':'] + olddep[insert_at:]
newkeys = [l.split(':', 1)[0] for l in newdep]
assert len(newdep) == 188
assert newkeys[insert_at] == newpath
open(os.path.join(livedir, 'lib/modules/modules.dep'), 'w').write('\n'.join(newdep) + '\n')
for name in ('modules.alias', 'modules.softdep'):
    assert open(os.path.join(v12dir, 'lib/modules', name), 'rb').read() == \
           open(os.path.join(livedir, 'lib/modules', name), 'rb').read()
assert 'k90_kmsg_ro' not in open(os.path.join(livedir, 'lib/modules/modules.alias')).read()
assert 'k90_kmsg_ro' not in open(os.path.join(livedir, 'lib/modules/modules.softdep')).read()
b = files(livedir)
changed = {name for name in a if a[name] != b[name]}
assert changed == expected_changed, sorted(changed)
assert set(b) - set(a) == {'lib/modules/k90_kmsg_ro.ko'}
assert b['lib/modules/k90_kmsg_ro.ko'] == newsha
with open(os.path.join(evid, 'module_hash_verify.txt'), 'w') as f:
    f.write('v12_modules=187\n')
    f.write('live_modules=188\n')
    f.write('added=lib/modules/k90_kmsg_ro.ko\n')
    f.write('changed_manifests=' + ','.join(sorted(expected_changed)) + '\n')
    f.write('unchanged_files=%d\n' % (len(a) - len(expected_changed)))
    f.write('k90_kmsg_ro_sha256=%s\n' % b['lib/modules/k90_kmsg_ro.ko'])
    f.write('MODULE_HASH_VERIFY=PASS\n')
print(open(os.path.join(evid, 'module_hash_verify.txt')).read(), end='')
PY

echo '[2/6] verify manifests and module ordering'
cmp "$BASE_RAMDISK/lib/modules/modules.alias" "$WORK/ramdisk/lib/modules/modules.alias"
cmp "$BASE_RAMDISK/lib/modules/modules.softdep" "$WORK/ramdisk/lib/modules/modules.softdep"
cmp "$WORK/ramdisk/lib/modules/modules.load" "$WORK/ramdisk/lib/modules/modules.load.recovery"
grep -F 'k90_kmsg_ro.ko:' "$WORK/ramdisk/lib/modules/modules.dep" > /dev/null
test "$(head -n1 "$WORK/ramdisk/lib/modules/modules.load")" = 'k90_kmsg_ro.ko'
test "$(wc -l < "$WORK/ramdisk/lib/modules/modules.load")" -eq 188
test "$(wc -l < "$WORK/ramdisk/lib/modules/modules.dep")" -eq 188
test "$(grep -cx 'k90_boot_dumper.ko' "$WORK/ramdisk/lib/modules/modules.load" || true)" -eq 0

echo '[3/6] pack vendor ramdisk'
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
(
  cd "$WORK/ramdisk"
  find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v12_live.cpio"
) > "$EVID/cpio_pack.log" 2>&1
lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v12_live.cpio" "$WORK/vendor_ramdisk_phase2c_v12_live.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v12_live.lz4" "$WORK/vendor_ramdisk_phase2c_v12_live.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_phase2c_v12_live.cpio" "$WORK/vendor_ramdisk_phase2c_v12_live.roundtrip.cpio"

echo '[4/6] build and unpack vendor_boot (normal + k90_kmsg_ro)'
cp "$BASE_BOOTCONFIG" "$WORK/bootconfig_v12_live"
"$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v12_live.img" --header_version 4 \
  --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
  --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
  --dtb_offset 0x0000000001f00000 \
  --vendor_cmdline "$BASE_CMDLINE" --board "" \
  --dtb "$V7_ROOT/_stock_vendor/dtb" --vendor_bootconfig "$WORK/bootconfig_v12_live" \
  --ramdisk_type 1 --ramdisk_name "" \
  --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v12_live.lz4" > "$EVID/mkbootimg_phase2c.log" 2>&1
unpack_image "$WORK/vendor_boot_618_phase2c_v12_live.img" "$WORK/verify_vendor"
"$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v12_live.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg.txt" 2>&1
cmp "$V7_ROOT/_stock_vendor/dtb" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_v12_live" "$WORK/verify_vendor/bootconfig"
cmp "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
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

echo '[5/6] verify DTB/fstab/bootconfig and record image metadata'
test "$(wc -l < "$WORK/verify_vendor/bootconfig")" -eq 7
test "$(tail -n1 "$WORK/verify_vendor/bootconfig")" = 'androidboot.selinux=permissive'
test "$(cmp -s "$BASE_RAMDISK/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" && echo PASS)" = 'PASS'
test "$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 188
if grep -Fq 'delay_sec=95' "$EVID/vendor_boot_mkbootimg.txt"; then
  echo 'normal image unexpectedly carries delay_sec=95' >&2
  exit 1
fi
{
  echo 'variant=normal+k90_kmsg_ro'
  echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
  echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
  echo "modules_load_first_line=$(head -n1 "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
  echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
  echo "modules_alias_cmp_v12=$(cmp -s "$BASE_RAMDISK/lib/modules/modules.alias" "$WORK/verify_vendor/ramdisk/lib/modules/modules.alias" && echo PASS || echo FAIL)"
  echo "modules_softdep_cmp_v12=$(cmp -s "$BASE_RAMDISK/lib/modules/modules.softdep" "$WORK/verify_vendor/ramdisk/lib/modules/modules.softdep" && echo PASS || echo FAIL)"
  echo "modules_load_rest_cmp_v12=$(python3 - "$BASE_RAMDISK/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" <<'PY'
import sys
old=open(sys.argv[1]).read().splitlines()
new=open(sys.argv[2]).read().splitlines()
print('PASS' if new[0]=='k90_kmsg_ro.ko' and new[1:]==old else 'FAIL')
PY
)"
  echo "k90_kmsg_ro_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/k90_kmsg_ro.ko" | awk '{print $1}')"
  echo "k90_boot_dumper_present=$(grep -cx 'k90_boot_dumper.ko' "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" || true)"
  echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
  echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
  echo 'dtb_cmp_vs_stock=PASS'
  echo 'fstab_cmp_vs_v12=PASS'
  echo 'bootconfig_cmp_vs_v12=PASS'
  echo 'modules_dep_contains_ro=PASS'
  cat "$EVID/module_hash_verify.txt"
} > "$EVID/phase2c_validation.txt"
cat "$EVID/phase2c_validation.txt"

echo '[6/6] add AVB NONE footer, verify and record hashes'
cp "$WORK/vendor_boot_618_phase2c_v12_live.img" "$FINAL_AVB"
"$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
  > "$EVID/build/avbtool.log" 2>&1
test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v12_live.img")" "$WORK/vendor_boot_618_phase2c_v12_live.img" "$FINAL_AVB"
"$AVBTOOL" info_image --image "$FINAL_AVB" > "$EVID/avb.info.txt" 2>&1
grep -Eq '^Algorithm:[[:space:]]+NONE$' "$EVID/avb.info.txt"
grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$EVID/avb.info.txt"
grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$EVID/avb.info.txt"
grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> '$FINGERPRINT'" "$EVID/avb.info.txt"
grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$EVID/avb.info.txt"
rm -rf "$WORK/avb_verify"
mkdir -p "$WORK/avb_verify"
cp "$FINAL_AVB" "$WORK/avb_verify/vendor_boot.img"
"$AVBTOOL" verify_image --image "$WORK/avb_verify/vendor_boot.img" > "$EVID/avb.verify.txt" 2>&1
grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$EVID/avb.verify.txt"
grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$EVID/avb.verify.txt"
{
  echo 'variant=v12_live'
  echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
  echo "avb_size=$(stat -c %s "$FINAL_AVB")"
  echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v12_live.img" | awk '{print $1}')"
  echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v12_live.img")"
} > "$EVID/image_v12_live.txt"
cat "$EVID/image_v12_live.txt"
cp "$WORK/vendor_boot_618_phase2c_v12_live.img" "$LIVE_ROOT/vendor_boot_618_phase2c_v12_live.img"

echo '[verify] re-check all v12 and earlier images after package'
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.recheck.txt"
cat "$EVID/prior_images.recheck.txt"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
chmod 755 "$LIVE_ROOT" "$EVID" "$WORK" 2>/dev/null || true
chmod 644 "$FINAL_AVB"
echo 'PHASE2C_V12_LIVE_PACKAGE=PASS'
