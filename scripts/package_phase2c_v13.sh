#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v13 offline repack: start from the v12 normal 187-module ramdisk,
# replace only msm_drm.ko (FOP_UNSIGNED_OFFSET fix), and produce a new
# 96 MiB vendor_boot AVB image.  No device access.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v13"
EVID="$OUT_DIR/evidence"
WORK="$OUT_DIR/work"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
STOCK_VENDOR_BOOT="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
V7_ROOT="$OUT/phase2c_v7"
V12_ROOT="$OUT/phase2c_v12"
BASE_RAMDISK="$V12_ROOT/normal/work/ramdisk"
BASE_BOOTCONFIG="$V12_ROOT/normal/work/bootconfig_v12"
NEW_MOD="$BIN/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko"
OLD_MOD="$BASE_RAMDISK/lib/modules/msm_drm.ko"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
FINAL_AVB="$OUT/vendor_boot_618_phase2c_v13_avb.img"
PURE_IMAGE="$OUT_DIR/vendor_boot_618_phase2c_v13.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"

NEW_MOD_SHA=c22abaf8bafdd8a7e6e5425426321e9f6915e48c33e6432861c6a09192b9e0ce
OLD_MOD_SHA=a06badf7c22078b15418a4ed233b8c640d7a5768deb5e9bafcf844b2fad09ccf
V12_NORMAL_SHA=521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0
V12_CAPTURE_SHA=3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5
V12_LIVE_SHA=365f59e95d7278d5825bb2d0a55f35a2a012c936245e4e9248ace4303244d308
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
  rm -rf "$dest"
  mkdir -p "$dest"
  "$UNPACK_BOOTIMG" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  (cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio") > "$dest/cpio.log" 2>&1
}

mkdir -p "$OUT_DIR" "$EVID/build"
rm -f "$FINAL_AVB" "$PURE_IMAGE"

for f in "$STOCK_VENDOR_BOOT" "$NEW_MOD" "$OLD_MOD" "$BASE_BOOTCONFIG" \
         "$V7_ROOT/_stock_vendor/dtb" "$GKI_IMAGE" "$BOOT618_AVB" \
         "$BASE_RAMDISK/lib/modules/modules.load" \
         "$BASE_RAMDISK/lib/modules/modules.load.recovery" \
         "$BASE_RAMDISK/lib/modules/modules.dep" \
         "$BASE_RAMDISK/lib/modules/modules.alias" \
         "$BASE_RAMDISK/lib/modules/modules.softdep"; do
  test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done

echo '[0/6] verify immutable inputs and build the historical-image manifest'
sha_expect "$NEW_MOD" "$NEW_MOD_SHA"
sha_expect "$OLD_MOD" "$OLD_MOD_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v12_avb.img" "$V12_NORMAL_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" "$V12_CAPTURE_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v12_live_avb.img" "$V12_LIVE_SHA"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$GKI_IMAGE" "$GKI_IMAGE_SHA"
sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
test "$(find "$BASE_RAMDISK/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Eq '^(k90_kmsg_ro|k90_boot_dumper)\.ko$' "$BASE_RAMDISK/lib/modules/modules.load"; then
  echo 'v12 base unexpectedly contains a k90 capture/live module' >&2; exit 1
fi

# Verify every pre-existing top-level vendor_boot AVB image and vendor_dlkm.
( cd "$OUT" && {
    ls -1 vendor_boot_618_*_avb.img | grep -v '^vendor_boot_618_phase2c_v13_avb.img$' | LC_ALL=C sort | xargs sha256sum
    sha256sum vendor_dlkm_618_v7.img
  } ) > "$EVID/prior_images.sha256"
test "$(wc -l < "$EVID/prior_images.sha256")" -eq 31
test "$(grep -c 'vendor_boot_618_phase2c_v13_avb.img' "$EVID/prior_images.sha256" || true)" -eq 0
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.check.txt"
cat "$EVID/prior_images.check.txt"

echo '[1/6] stage the v12 normal ramdisk and replace only msm_drm.ko'
rm -rf "$WORK"
mkdir -p "$WORK/ramdisk"
cp -a "$BASE_RAMDISK/." "$WORK/ramdisk/"
chmod -R u+rwX "$WORK/ramdisk"
cp "$NEW_MOD" "$WORK/ramdisk/lib/modules/msm_drm.ko"
chmod 644 "$WORK/ramdisk/lib/modules/msm_drm.ko"
cp "$BASE_BOOTCONFIG" "$WORK/bootconfig_v13"

python3 - "$BASE_RAMDISK" "$WORK/ramdisk" "$OLD_MOD_SHA" "$NEW_MOD_SHA" "$EVID" <<'PY'
import hashlib, os, sys
base, new, old_sha, new_sha, evid = sys.argv[1:6]

def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out

def lines(path):
    return [x.rstrip('\n') for x in open(path, 'rb').read().decode().splitlines()]

a, b = files(base), files(new)
changed = sorted(k for k in b if a.get(k) != b[k])
added = sorted(set(b) - set(a)); removed = sorted(set(a) - set(b))
assert not added and not removed, (added, removed)
assert changed == ['lib/modules/msm_drm.ko'], changed
assert a['lib/modules/msm_drm.ko'] == old_sha and b['lib/modules/msm_drm.ko'] == new_sha
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
for mf in ('modules.load', 'modules.load.recovery', 'modules.dep', 'modules.alias', 'modules.softdep'):
    x = open(os.path.join(m, mf), 'rb').read()
    y = open(os.path.join(base, 'lib/modules', mf), 'rb').read()
    assert x == y, mf
load = lines(os.path.join(m, 'modules.load'))
assert len(load) == 187 and len(set(load)) == 187
assert set(load) == set(mods)
assert 'k90_kmsg_ro.ko' not in mods and 'k90_boot_dumper.ko' not in mods
assert lines(os.path.join(m, 'modules.load.recovery')) == load
deps = lines(os.path.join(m, 'modules.dep'))
assert len(deps) == 187
with open(os.path.join(evid, 'module_hash_verify.txt'), 'w') as f:
    f.write('changed_files=1\n')
    f.write('changed=lib/modules/msm_drm.ko\n')
    f.write('old_msm_drm_sha256=%s\n' % old_sha)
    f.write('new_msm_drm_sha256=%s\n' % new_sha)
    f.write('module_count=187\n')
    f.write('modules_load_lines=187\n')
    f.write('modules_dep_lines=187\n')
    f.write('other_186_modules_unchanged=PASS\n')
    f.write('MODULE_DELTA=PASS\n')
print(open(os.path.join(evid, 'module_hash_verify.txt')).read(), end='')
PY

echo '[2/6] pack the vendor ramdisk and check roundtrip'
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
( cd "$WORK/ramdisk" && find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v13.cpio" )
lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v13.cpio" "$WORK/vendor_ramdisk_phase2c_v13.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v13.lz4" "$WORK/vendor_ramdisk_phase2c_v13.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_phase2c_v13.cpio" "$WORK/vendor_ramdisk_phase2c_v13.roundtrip.cpio"

echo '[3/6] build the vendor_boot image'
"$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v13.img" --header_version 4 \
  --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
  --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
  --dtb_offset 0x0000000001f00000 \
  --vendor_cmdline "$BASE_CMDLINE" --board "" \
  --dtb "$V7_ROOT/_stock_vendor/dtb" --vendor_bootconfig "$WORK/bootconfig_v13" \
  --ramdisk_type 1 --ramdisk_name "" \
  --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v13.lz4" > "$EVID/mkbootimg_phase2c.log" 2>&1
unpack_image "$WORK/vendor_boot_618_phase2c_v13.img" "$WORK/verify_vendor"
"$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v13.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg.txt" 2>&1
cmp "$V7_ROOT/_stock_vendor/dtb" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_v13" "$WORK/verify_vendor/bootconfig"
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

echo '[4/6] verify image contents and msm_drm fop_flags'
test "$(wc -l < "$WORK/verify_vendor/bootconfig")" -eq 7
test "$(tail -n1 "$WORK/verify_vendor/bootconfig")" = 'androidboot.selinux=permissive'
test "$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
if grep -Fq 'delay_sec=95' "$EVID/vendor_boot_mkbootimg.txt"; then
  echo 'v13 image unexpectedly carries delay_sec=95' >&2; exit 1
fi
for mf in modules.load modules.load.recovery modules.dep modules.alias modules.softdep; do
  cmp "$BASE_RAMDISK/lib/modules/$mf" "$WORK/verify_vendor/ramdisk/lib/modules/$mf"
done
cmp "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" "$NEW_MOD"
sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" > "$EVID/modules.sha256"
python3 - "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" "$BASE_RAMDISK/lib/modules/msm_drm.ko" "$EVID/fops_check.txt" <<'PY'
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
na, nb = fop_flags(new)
oa, ob = fop_flags(old)
with open(report, 'w') as f:
    f.write('new_fops_offset=0x%x new_fop_flags=0x%02x new_bit5=%d\n' % (na, nb, (nb >> 5) & 1))
    f.write('old_fops_offset=0x%x old_fop_flags=0x%02x old_bit5=%d\n' % (oa, ob, (ob >> 5) & 1))
    f.write('MSM_DRM_FOP_UNSIGNED_OFFSET=%s\n' % ('PASS' if nb == 0x20 and ob == 0x00 else 'FAIL'))
print(open(report).read(), end='')
assert nb == 0x20 and ob == 0x00
PY

{
  echo 'variant=v13_normal'
  echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
  echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
  echo "modules_load_cmp_v12=$(cmp -s "$BASE_RAMDISK/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" && echo PASS || echo FAIL)"
  echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
  echo "modules_dep_cmp_v12=$(cmp -s "$BASE_RAMDISK/lib/modules/modules.dep" "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep" && echo PASS || echo FAIL)"
  echo "modules_alias_cmp_v12=$(cmp -s "$BASE_RAMDISK/lib/modules/modules.alias" "$WORK/verify_vendor/ramdisk/lib/modules/modules.alias" && echo PASS || echo FAIL)"
  echo "modules_softdep_cmp_v12=$(cmp -s "$BASE_RAMDISK/lib/modules/modules.softdep" "$WORK/verify_vendor/ramdisk/lib/modules/modules.softdep" && echo PASS || echo FAIL)"
  echo "msm_drm_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" | awk '{print $1}')"
  echo "msm_drm_prev_sha256=$OLD_MOD_SHA"
  echo "k90_kmsg_ro_present=$(grep -cx 'k90_kmsg_ro.ko' "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" || true)"
  echo "k90_boot_dumper_present=$(grep -cx 'k90_boot_dumper.ko' "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" || true)"
  echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
  echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
  echo 'dtb_cmp_vs_stock=PASS'
  echo 'fstab_cmp_vs_v12=PASS'
  echo 'bootconfig_cmp_vs_v12=PASS'
  cat "$EVID/module_hash_verify.txt"
  cat "$EVID/fops_check.txt"
} > "$EVID/phase2c_validation.txt"
cat "$EVID/phase2c_validation.txt"

echo '[5/6] add the AVB NONE footer, verify it and record hashes'
cp "$WORK/vendor_boot_618_phase2c_v13.img" "$FINAL_AVB"
"$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
  > "$EVID/build/avbtool.log" 2>&1
test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v13.img")" "$WORK/vendor_boot_618_phase2c_v13.img" "$FINAL_AVB"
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
  echo 'variant=v13_normal'
  echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
  echo "avb_size=$(stat -c %s "$FINAL_AVB")"
  echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v13.img" | awk '{print $1}')"
  echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v13.img")"
} > "$EVID/image_v13.txt"
cat "$EVID/image_v13.txt"
cp "$WORK/vendor_boot_618_phase2c_v13.img" "$PURE_IMAGE"

echo '[6/6] re-check all prior images and immutable references after packaging'
( cd "$OUT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.recheck.txt"
cat "$EVID/prior_images.recheck.txt"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$GKI_IMAGE" "$GKI_IMAGE_SHA"
sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v12_avb.img" "$V12_NORMAL_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v12_live_avb.img" "$V12_LIVE_SHA"
cp "$NEW_MOD" "$EVID/msm_drm.ko"
chmod 644 "$EVID/msm_drm.ko" "$EVID/prior_images.sha256" "$EVID/image_v13.txt" "$EVID/phase2c_validation.txt"
chmod 755 "$OUT_DIR" "$EVID" "$WORK" 2>/dev/null || true
chmod 644 "$FINAL_AVB"
echo 'PHASE2C_V13_PACKAGE=PASS'
