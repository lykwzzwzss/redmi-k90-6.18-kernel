#!/usr/bin/env bash
# Phase 2C-v17 QRTR-SMD minimal inclusion repack (offline; no device access).
# Start from the delivered v16 vendor_boot image and add only qrtr-smd.ko plus its
# load/dep/alias metadata. No kernel source, bzl or Kconfig change.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v17"
EVID="$OUT_DIR/evidence"
WORK="$OUT_DIR/work"
V16_ROOT="$OUT/phase2c_v16"
AOSP=/home/kokomi/kernel_work/android17-6.18
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
V16_IMAGE="$OUT/vendor_boot_618_phase2c_v16_avb.img"
V16_PURE="$V16_ROOT/vendor_boot_618_phase2c_v16.img"
BASE_RAMDISK="$V16_ROOT/work/ramdisk"
BASE_BOOTCONFIG="$V16_ROOT/work/bootconfig_v16"
DTB="$OUT/phase2c_v7/_stock_vendor/dtb"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
BOOT_OUT="$ROOT/out_phase1_boot/boot_618_avb.img"
NEW_QRTR="$AOSP/bazel-bin/soc-repo/sun_perf/net/qrtr/qrtr-smd/qrtr-smd.ko"
BUILD_LOG="$OUT/phase2c_v17_build.log"
FINAL_AVB="$OUT/vendor_boot_618_phase2c_v17_avb.img"
PURE_IMAGE="$OUT_DIR/vendor_boot_618_phase2c_v17.img"
PATCH="$OUT_DIR/phase2c_v17_fix.patch"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"
NEW_QRTR_SHA=5dd9a91c1fd4062218a9a9134f3dba86aa64160be012f9766a9b161ff677753b
V16_AVB_SHA=e183294eaf35354e599d6e76eb13a5fe50363257fc4ebd5f246a7ee460c62ddd
V16_PURE_SHA=310281bc997344442fb8823b6fd7ce7639e03ec7875d2aa0cbf1aa055c26c959
V16_FINAL_SHA=6e807c7a4846675dc34a7228da30d954184d35ab2a7fe2405471ed8da9f35953
V16_REPORT_SHA=2aa684a5132a9b710e1f4b675a62a01645b9dba805fd6a92c8e966742da3b605
V16_PATCH_SHA=83b1834ad101073b00e38eb6860f2fea23a348a7c6c840277208a0ba76b46c30
V16_MSM_SHA=b4e7cfa525485e6ae1470347ec568e3a517445176da9778fc1beb489c1f992fd
QCOM_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
BOOT_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
BUILD_LOG_SHA=f09ec6be2de7920eabbec54e93a6e440cf6fe8c0793340d178ff0c2f4ed92e0b

test "$ROOT" = "/home/kokomi/projects/k90kernel"
test "$OUT_DIR" = "/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v17"
test "$WORK" = "$OUT_DIR/work"
test -n "$PART_SIZE"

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

mkdir -p "$OUT_DIR" "$EVID" "$EVID/analysis" "$EVID/build"
rm -rf "$WORK"
rm -f "$FINAL_AVB" "$PURE_IMAGE" "$PATCH"

for f in "$V16_IMAGE" "$V16_PURE" "$BASE_RAMDISK/lib/modules/msm_drm.ko" "$BASE_BOOTCONFIG" "$DTB" "$DLKM_OUT" "$BOOT_OUT" "$NEW_QRTR" "$BUILD_LOG" "$ROOT/PHASE2C_V16_REPORT.md" "$ROOT/final_verification_phase2c_v16.txt" "$ROOT/phase2c_v16_fix.patch" "$AOSP/soc-repo/net/qrtr/smd.c" "$AOSP/soc-repo/net/qrtr/modules.bzl" "$AOSP/soc-repo/configs/sun_perf.bzl"; do
  test -e "$f" || { echo "missing input: $f" >&2; exit 1; }
done

echo '[0/8] verify immutable v16 inputs, build log and all 82 pre-v17 images'
sha_expect "$V16_IMAGE" "$V16_AVB_SHA"
sha_expect "$V16_PURE" "$V16_PURE_SHA"
sha_expect "$ROOT/PHASE2C_V16_REPORT.md" "$V16_REPORT_SHA"
sha_expect "$ROOT/final_verification_phase2c_v16.txt" "$V16_FINAL_SHA"
sha_expect "$ROOT/phase2c_v16_fix.patch" "$V16_PATCH_SHA"
sha_expect "$BASE_RAMDISK/lib/modules/msm_drm.ko" "$V16_MSM_SHA"
sha_expect "$BASE_RAMDISK/lib/modules/qcom_va_minidump.ko" "$QCOM_SHA"
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$BOOT_OUT" "$BOOT_SHA"
sha_expect "$NEW_QRTR" "$NEW_QRTR_SHA"
sha_expect "$BUILD_LOG" "$BUILD_LOG_SHA"
test "$(stat -c %s "$NEW_QRTR")" -eq 17072
grep -Fq 'Analyzed target //soc-repo:sun_perf/net/qrtr/qrtr-smd' "$BUILD_LOG"
grep -Fq 'Build completed successfully' "$BUILD_LOG"
grep -Fq '5 total actions' "$BUILD_LOG"
grep -Fq 'Elapsed time: 72.473s' "$BUILD_LOG"
test "$(grep -c 'error:' "$BUILD_LOG" || true)" -eq 0
sha_expect "$AOSP/soc-repo/net/qrtr/smd.c" e5474638e17edcdae3a8fbd953e1f5a957ad471ecb3c33855facaee40f46ee0f
sha_expect "$AOSP/soc-repo/net/qrtr/modules.bzl" fecf4345e4714d3cbbe1bb8452d4610ef7635c03d64c8f129ba5ea6088973db7
sha_expect "$AOSP/soc-repo/configs/sun_perf.bzl" 02119598e2b2d10a1d27216121d047dc4b06611a9d0ab20a7c7f2ace48672f94

( cd "$ROOT" && {
    find out_phase1_boot -maxdepth 1 -type f -name '*.img'
    find out_phase2_boot -maxdepth 1 -type f -name '*.img'
    find out_phase2_boot -maxdepth 2 -type f -path '*/phase2c*/*' -name 'vendor_boot_618_*.img'
  } | grep -v 'v17' | LC_ALL=C sort | xargs sha256sum ) > "$EVID/prior_images.sha256"
test "$(wc -l < "$EVID/prior_images.sha256")" -eq 82
test "$(grep -c 'v17' "$EVID/prior_images.sha256" || true)" -eq 0
( cd "$ROOT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.check.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.check.txt" || true)" -eq 82
test "$(grep -c 'FAILED' "$EVID/prior_images.check.txt" || true)" -eq 0
echo 'V16_INPUTS_BUILD_LOG_AND_82_HISTORICAL_IMAGES=PASS'

echo '[1/8] unpack the delivered v16 image and verify it is the immutable base'
unpack_image "$V16_IMAGE" "$WORK/base_v16"
cmp "$DTB" "$WORK/base_v16/dtb"
cmp "$BASE_BOOTCONFIG" "$WORK/base_v16/bootconfig"
cmp "$BASE_RAMDISK/first_stage_ramdisk/fstab.qcom" "$WORK/base_v16/ramdisk/first_stage_ramdisk/fstab.qcom"
test "$(find "$WORK/base_v16/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 187
python3 - "$BASE_RAMDISK" "$WORK/base_v16/ramdisk" "$EVID/base_v16_vs_v16_work.txt" <<'PY'
import hashlib, os, sys
a_root, b_root, report = sys.argv[1:4]
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
a, b = files(a_root), files(b_root)
assert a == b, 'v16 image payload differs from phase2c_v16/work/ramdisk'
with open(report, 'w') as f:
    f.write('v16_ramdisk_files=%d\n' % len(a))
    f.write('v16_image_payload_matches_v16_work_ramdisk=PASS\n')
print(open(report).read(), end='')
PY
echo 'V16_IMAGE_BASE_PAYLOAD=PASS'

echo '[2/8] stage v16 ramdisk, add qrtr-smd.ko and update only load/dep/alias metadata'
mkdir -p "$WORK/ramdisk"
cp -a "$WORK/base_v16/ramdisk/." "$WORK/ramdisk/"
chmod -R u+rwX "$WORK/ramdisk"
cp "$NEW_QRTR" "$WORK/ramdisk/lib/modules/qrtr-smd.ko"
chmod 644 "$WORK/ramdisk/lib/modules/qrtr-smd.ko"
cp "$WORK/base_v16/bootconfig" "$WORK/bootconfig_v17"

( cd "$WORK/base_v16/ramdisk/lib/modules" && sha256sum *.ko ) > "$EVID/v16_modules.sha256"
( cd "$WORK/ramdisk/lib/modules" && sha256sum *.ko ) > "$EVID/v17_modules.sha256"

python3 - "$WORK/base_v16/ramdisk" "$WORK/ramdisk" "$NEW_QRTR_SHA" "$EVID" <<'PY'
import hashlib, os, sys
base, new, new_sha, evid = sys.argv[1:5]
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
def split_lines(path):
    return open(path, 'rb').read().decode().splitlines()
def write_lines(path, lines):
    with open(path, 'w') as f:
        f.write('\n'.join(lines) + '\n')

old = files(base)
assert len(old) == 194, len(old)
mods = os.path.join(new, 'lib/modules')
old_mods = sorted(x for x in os.listdir(os.path.join(base, 'lib/modules')) if x.endswith('.ko'))
assert len(old_mods) == 187
assert 'lib/modules/qrtr-smd.ko' not in old

deps = ['qrtr.ko', 'qcom_glink.ko', 'qcom_ipc_logging.ko', 'minidump.ko', 'debug_symbol.ko', 'smem.ko']

# modules.load and modules.load.recovery: insert after qrtr.ko (and after qcom_smd).
base_load = split_lines(os.path.join(new, 'lib/modules/modules.load'))
base_rec = split_lines(os.path.join(new, 'lib/modules/modules.load.recovery'))
assert base_load == base_rec, 'v16 load and recovery lists differ'
for name in ('modules.load', 'modules.load.recovery'):
    p = os.path.join(new, 'lib/modules', name)
    lines = split_lines(p)
    assert 'qrtr-smd.ko' not in lines
    i = lines.index('qrtr.ko')
    assert lines.index('qcom_smd.ko') < i
    assert lines.index('qcom_glink.ko') < i
    lines.insert(i + 1, 'qrtr-smd.ko')
    assert len(lines) == 188 and len(set(lines)) == 188
    j = lines.index('qrtr-smd.ko')
    for d in deps:
        assert lines.index(d) < j, (name, d)
    write_lines(p, lines)

# modules.dep: exact generated dependency line for qrtr-smd (direct + transitive).
dep_line = '/lib/modules/qrtr-smd.ko: ' + ' '.join('/lib/modules/' + d for d in deps)
dep_path = os.path.join(new, 'lib/modules/modules.dep')
dep = split_lines(dep_path)
assert not [x for x in dep if x.startswith('/lib/modules/qrtr-smd.ko:')]
i = dep.index('/lib/modules/qrtr.ko: /lib/modules/qcom_ipc_logging.ko')
dep.insert(i, dep_line)
write_lines(dep_path, dep)

# modules.alias: add the sole module alias.
alias_line = 'alias rpmsg:IPCRTR qrtr_smd'
alias_path = os.path.join(new, 'lib/modules/modules.alias')
alias = split_lines(alias_path)
assert alias_line not in alias
i = alias.index('alias rpmsg:glink_ssr qcom_glink')
alias.insert(i, alias_line)
write_lines(alias_path, alias)

# modules.softdep and modules.blocklist must remain untouched (module has no softdep).
for mf in ('modules.softdep', 'modules.blocklist'):
    assert open(os.path.join(base, 'lib/modules', mf), 'rb').read() == open(os.path.join(new, 'lib/modules', mf), 'rb').read(), mf

newmap = files(new)
added = sorted(set(newmap) - set(old))
removed = sorted(set(old) - set(newmap))
changed = sorted(k for k in old if newmap.get(k) != old[k])
assert added == ['lib/modules/qrtr-smd.ko'], added
assert not removed, removed
assert changed == ['lib/modules/modules.alias', 'lib/modules/modules.dep', 'lib/modules/modules.load', 'lib/modules/modules.load.recovery'], changed
assert len(newmap) == 195, len(newmap)
assert newmap['lib/modules/qrtr-smd.ko'] == new_sha
assert all(old[k] == newmap[k] for k in old if k.endswith('.ko'))
assert len([x for x in os.listdir(mods) if x.endswith('.ko')]) == 188

with open(os.path.join(evid, 'module_hash_verify.txt'), 'w') as f:
    f.write('ramdisk_files_v16=194\n')
    f.write('ramdisk_files_v17=195\n')
    f.write('module_count_v16=187\n')
    f.write('module_count_v17=188\n')
    f.write('added_module=lib/modules/qrtr-smd.ko\n')
    f.write('added_module_sha256=' + new_sha + '\n')
    f.write('removed_files=0\n')
    f.write('changed_files=4\n')
    for k in changed:
        f.write('changed=' + k + '\n')
    f.write('original_187_ko_byte_identical_v16_to_v17=PASS\n')
    f.write('modules_softdep_unchanged=PASS\n')
    f.write('modules_blocklist_unchanged=PASS\n')
    f.write('modules_load_added=qrtr-smd.ko\n')
    f.write('modules_load_order_qcom_smd_before_qrtr_before_qrtr-smd=PASS\n')
    f.write('modules_load_qrtr_smd_deps_precede_module=PASS\n')
    f.write('modules_load_recovery_matches_normal=PASS\n')
    f.write('modules_dep_added=' + dep_line + '\n')
    f.write('modules_alias_added=' + alias_line + '\n')
    f.write('MODULE_DELTA_V16_TO_V17=PASS\n')
with open(os.path.join(evid, 'module_delta_v16_to_v17.txt'), 'w') as f:
    f.write('v16_modules=187 v17_modules=188 added=1 removed=0 changed=0\n')
    f.write('added_module=qrtr-smd.ko sha256=' + new_sha + '\n')
    f.write('original_187_ko_sha256_unchanged=PASS\n')
    f.write('metadata_changed=modules.load,modules.load.recovery,modules.dep,modules.alias\n')
    f.write('metadata_unchanged=modules.softdep,modules.blocklist\n')
print(open(os.path.join(evid, 'module_hash_verify.txt')).read(), end='')
PY

# Export the only v17 delta (metadata manifest) as a patch against v16.
{
  for mf in modules.load modules.load.recovery modules.dep modules.alias; do
    diff -u --label "a/lib/modules/$mf" --label "b/lib/modules/$mf" "$WORK/base_v16/ramdisk/lib/modules/$mf" "$WORK/ramdisk/lib/modules/$mf" || true
  done
} > "$PATCH"
test -s "$PATCH"
for mf in modules.load modules.load.recovery modules.dep modules.alias; do
  grep -Fq -- "+++ b/lib/modules/$mf" "$PATCH"
done

echo '[3/8] verify qrtr-smd.ko identity, modinfo, symbols and metadata consistency'
readelf -n "$NEW_QRTR" > "$EVID/qrtr-smd.readelf_n.txt"
readelf -p .modinfo "$NEW_QRTR" > "$EVID/qrtr-smd.modinfo.txt"
grep -F 'Build ID: 2571d8a835fcfdbd809a0fbf550092ec1af3f664' "$EVID/qrtr-smd.readelf_n.txt" > /dev/null
grep -F 'name=qrtr_smd' "$EVID/qrtr-smd.modinfo.txt" > /dev/null
grep -F 'alias=rpmsg:IPCRTR' "$EVID/qrtr-smd.modinfo.txt" > /dev/null
grep -F 'depends=qrtr,qcom_glink' "$EVID/qrtr-smd.modinfo.txt" > /dev/null
grep -F 'license=GPL v2' "$EVID/qrtr-smd.modinfo.txt" > /dev/null
grep -F 'vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64' "$EVID/qrtr-smd.modinfo.txt" > /dev/null
if grep -F 'softdep=' "$EVID/qrtr-smd.modinfo.txt" > /dev/null; then echo 'qrtr-smd unexpectedly declares softdep' >&2; exit 1; fi
strings -a "$NEW_QRTR" | grep -F 'IPCRTR' > /dev/null
strings -a "$NEW_QRTR" | grep -F 'Qualcomm IPC-Router SMD interface driver' > /dev/null
nm "$NEW_QRTR" | grep -E ' t qcom_smd_qrtr_callback$| t qcom_smd_qrtr_probe$| t qcom_smd_qrtr_remove$| t qcom_smd_qrtr_send$' > /dev/null
nm -u "$NEW_QRTR" | awk '{print $NF}' | LC_ALL=C sort > "$EVID/qrtr-smd.undefined.txt"
grep -Fq '/lib/modules/qrtr-smd.ko: /lib/modules/qrtr.ko /lib/modules/qcom_glink.ko /lib/modules/qcom_ipc_logging.ko /lib/modules/minidump.ko /lib/modules/debug_symbol.ko /lib/modules/smem.ko' "$WORK/ramdisk/lib/modules/modules.dep"
grep -Fq 'alias rpmsg:IPCRTR qrtr_smd' "$WORK/ramdisk/lib/modules/modules.alias"
test "$(grep -c '^alias rpmsg:IPCRTR' "$WORK/ramdisk/lib/modules/modules.alias")" -eq 1
test "$(grep -c '^qrtr-smd.ko$' "$WORK/ramdisk/lib/modules/modules.load")" -eq 1
test "$(grep -c '^qrtr-smd.ko$' "$WORK/ramdisk/lib/modules/modules.load.recovery")" -eq 1
echo 'qrtr_smd_sha256='"$NEW_QRTR_SHA"
echo 'qrtr_smd_size='$(stat -c %s "$NEW_QRTR")
echo 'qrtr_smd_modinfo=PASS; alias rpmsg:IPCRTR; depends qrtr,qcom_glink; no softdep'
echo 'metadata_load_dep_alias_consistency=PASS'

echo '[4/8] pack the vendor ramdisk and check roundtrip'
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
( cd "$WORK/ramdisk" && find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v17.cpio" )
lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v17.cpio" "$WORK/vendor_ramdisk_phase2c_v17.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v17.lz4" "$WORK/vendor_ramdisk_phase2c_v17.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_phase2c_v17.cpio" "$WORK/vendor_ramdisk_phase2c_v17.roundtrip.cpio"

echo '[5/8] build the vendor_boot image and validate contents'
"$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v17.img" --header_version 4 --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100 --dtb_offset 0x0000000001f00000 --vendor_cmdline "$BASE_CMDLINE" --board "" --dtb "$DTB" --vendor_bootconfig "$WORK/bootconfig_v17" --ramdisk_type 1 --ramdisk_name "" --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v17.lz4" > "$EVID/mkbootimg_phase2c_v17.log" 2>&1
unpack_image "$WORK/vendor_boot_618_phase2c_v17.img" "$WORK/verify_vendor"
"$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v17.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg_v17.txt" 2>&1
cmp "$DTB" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_v17" "$WORK/verify_vendor/bootconfig"
cmp "$WORK/base_v16/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
cmp "$NEW_QRTR" "$WORK/verify_vendor/ramdisk/lib/modules/qrtr-smd.ko"
cmp "$WORK/base_v16/ramdisk/lib/modules/msm_drm.ko" "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko"
cmp "$WORK/base_v16/ramdisk/lib/modules/qcom_va_minidump.ko" "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko"
test "$(wc -l < "$WORK/verify_vendor/bootconfig")" -eq 7
test "$(tail -n1 "$WORK/verify_vendor/bootconfig")" = 'androidboot.selinux=permissive'
test "$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 188
if grep -Fq 'delay_sec=95' "$EVID/vendor_boot_mkbootimg_v17.txt"; then echo 'v17 image unexpectedly carries delay_sec=95' >&2; exit 1; fi
for mf in modules.alias modules.softdep modules.dep modules.load modules.load.recovery modules.blocklist; do
  cmp "$WORK/ramdisk/lib/modules/$mf" "$WORK/verify_vendor/ramdisk/lib/modules/$mf"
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
  echo 'variant=v17_normal'
  echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
  echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
  echo "modules_alias_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.alias")"
  echo "qrtr_smd_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/qrtr-smd.ko" | awk '{print $1}')"
  echo "msm_drm_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_drm.ko" | awk '{print $1}')"
  echo "qcom_va_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/qcom_va_minidump.ko" | awk '{print $1}')"
  echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
  echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
  echo 'dtb_cmp_vs_stock=PASS'
  echo 'fstab_cmp_vs_v16=PASS'
  echo 'bootconfig_cmp_v16=PASS'
  echo 'modules_load_order=qcom_smd < qrtr < qrtr-smd'
  echo 'modules_load_recovery_cmp_normal=PASS'
  cat "$EVID/module_hash_verify.txt"
} > "$EVID/phase2c_v17_validation.txt"
cat "$EVID/phase2c_v17_validation.txt"

echo '[6/8] add the AVB NONE footer, verify it and record hashes'
cp "$WORK/vendor_boot_618_phase2c_v17.img" "$FINAL_AVB"
"$AVBTOOL" add_hash_footer --image "$FINAL_AVB" --partition_size "$PART_SIZE" --partition_name vendor_boot --algorithm NONE --hash_algorithm sha256 --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" > "$EVID/build/avbtool.log" 2>&1
test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v17.img")" "$WORK/vendor_boot_618_phase2c_v17.img" "$FINAL_AVB"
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
  echo 'variant=v17_normal'
  echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
  echo "avb_size=$(stat -c %s "$FINAL_AVB")"
  echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v17.img" | awk '{print $1}')"
  echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v17.img")"
} > "$EVID/image_v17.txt"
cat "$EVID/image_v17.txt"
cp "$WORK/vendor_boot_618_phase2c_v17.img" "$PURE_IMAGE"

echo '[7/8] re-check all historical images and immutable references after packaging'
( cd "$ROOT" && sha256sum -c "$EVID/prior_images.sha256" ) > "$EVID/prior_images.recheck.txt"
test "$(grep -c ': OK$' "$EVID/prior_images.recheck.txt" || true)" -eq 82
test "$(grep -c 'FAILED' "$EVID/prior_images.recheck.txt" || true)" -eq 0
sha_expect "$DLKM_OUT" "$DLKM_SHA"
sha_expect "$BOOT_OUT" "$BOOT_SHA"
sha_expect "$V16_IMAGE" "$V16_AVB_SHA"
sha_expect "$V16_PURE" "$V16_PURE_SHA"
sha_expect "$V16_ROOT/evidence/msm_drm.ko" "$V16_MSM_SHA"
sha_expect "$OUT/phase2c_v16/evidence/final_verification_phase2c_v16.txt" "$V16_FINAL_SHA"
sha_expect "$ROOT/PHASE2C_V16_REPORT.md" "$V16_REPORT_SHA"
sha_expect "$ROOT/final_verification_phase2c_v16.txt" "$V16_FINAL_SHA"
sha_expect "$ROOT/phase2c_v16_fix.patch" "$V16_PATCH_SHA"
echo 'HISTORICAL_IMAGES_82=PASS; BOOT_618_AVB_AND_V16_PRESERVED=PASS'

echo '[8/8] archive v17 evidence, logs and module metadata'
cp "$NEW_QRTR" "$EVID/qrtr-smd.ko"
cp "$BUILD_LOG" "$EVID/phase2c_v17_build.log"
cp "$WORK/base_v16/ramdisk/lib/modules/msm_drm.ko" "$EVID/msm_drm.ko"
cp "$WORK/base_v16/ramdisk/lib/modules/qcom_va_minidump.ko" "$EVID/qcom_va_minidump.ko"
if [ -f "$ROOT/out_phase2_boot/phase2c_v16_capture/live_adb/v16_logcat.txt" ]; then
  ( cd "$ROOT/out_phase2_boot/phase2c_v16_capture/live_adb" && sha256sum v16_logcat.txt v16_events.txt v16_sys.txt v16_crash.txt v16_main_nocam.txt v16_props.txt v16_ps.txt v16_dmesg.txt ) > "$EVID/analysis/live_adb_sha256.txt"
fi
chmod 644 "$EVID/prior_images.sha256" "$EVID/image_v17.txt" "$EVID/phase2c_v17_validation.txt" "$EVID/module_hash_verify.txt" "$EVID/module_delta_v16_to_v17.txt" "$EVID/v16_modules.sha256" "$EVID/v17_modules.sha256" "$EVID/qrtr-smd.ko" "$EVID/msm_drm.ko" "$EVID/qcom_va_minidump.ko" "$EVID/qrtr-smd.modinfo.txt" "$EVID/qrtr-smd.readelf_n.txt" "$EVID/qrtr-smd.undefined.txt" "$PATCH"
chmod 755 "$OUT_DIR" "$EVID" 2>/dev/null || true
chmod 644 "$FINAL_AVB" "$PURE_IMAGE"
echo 'PHASE2C_V17_PACKAGE=PASS'
