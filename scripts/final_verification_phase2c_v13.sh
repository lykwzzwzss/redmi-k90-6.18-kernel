#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v13 offline final verification.  Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v13/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$ROOT/rom/tools/erofs-tools-bin/dump.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
KERNEL_IMAGE=/home/kokomi/kernel_work/dist_android17_618/Image
VMLINUX=/home/kokomi/kernel_work/dist_android17_618/vmlinux
BOOT618_AVB="$ROOT/out_phase1_boot/boot_618_avb.img"
V13_AVB_SHA=c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81
V13_PURE_SHA=21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1
NEW_MSM_SHA=c22abaf8bafdd8a7e6e5425426321e9f6915e48c33e6432861c6a09192b9e0ce
OLD_MSM_SHA=a06badf7c22078b15418a4ed233b8c640d7a5768deb5e9bafcf844b2fad09ccf
PATCH_SHA=8f99f173f8e2723204058b45ffb0824dec1fe3789c320c427fa42440cacbe165
TEST_KO_SHA=de727439216d64855ac9fd1793c606e58d55acbac6c8d65232b2bb287657632f
V12_NORMAL_SHA=521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0
V12_CAPTURE_SHA=3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5
V12_LIVE_SHA=365f59e95d7278d5825bb2d0a55f35a2a012c936245e4e9248ace4303244d308
V11_NORMAL_SHA=9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a
V11_CAPTURE_SHA=329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
GKI_IMAGE_SHA=563ce1109fbd7814dcba0361637168a13a3fa56450feae5eaaf01df5805916d2
BOOT618_AVB_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
VMLINUX_BUILD_ID=03e039c9cf6c8499578f49b05807dd37b0241f99
TMP="$E/final_verification_phase2c_v13.txt"
mkdir -p "$E"

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2
    exit 1
  fi
}

unpack_vendor() {
  local image="$1" dest="$2"
  rm -rf "$dest"
  mkdir -p "$dest"
  "$UNPACK" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  (cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio") > "$dest/cpio.log" 2>&1
}

{
  echo "Phase 2C-v13 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## 0. build, source, cleanup and patch preconditions"
  grep -F 'Build completed successfully' "$OUT/phase2c_v13_build.log" > /dev/null
  grep -F 'Build completed successfully' "$OUT/phase2c_v13_drm_fop_test_build.log" > /dev/null
  sha_expect "$BIN/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko" "$NEW_MSM_SHA"
  sha_expect "phase2c_v13_fix.patch" "$PATCH_SHA"
  sha_expect "$E/msm_drv.c.pre_v13.orig" "0aca18e606859ce0f12d72880b9c3394f3d8cb23045ca55fbb7ea6848fe77d9f"
  sha_expect "$E/msm_drv.c.v13.patched" "c0d0d40b1e61f8315cc9e4d7e1f8dd5c7e584bab541c27918e6a8e57e026d066"
  sha_expect "$AOSP/vendor/qcom/opensource/display-drivers/msm/msm_drv.c" "c0d0d40b1e61f8315cc9e4d7e1f8dd5c7e584bab541c27918e6a8e57e026d066"
  test "$(grep -c '^@@' phase2c_v13_fix.patch)" -eq 1
  test "$(grep -c '^+[^+]' phase2c_v13_fix.patch)" -eq 1
  grep -Fq '.fop_flags          = FOP_UNSIGNED_OFFSET,' phase2c_v13_fix.patch
  grep -F 'PATCH_APPLY=PASS' "$E/patch_apply_check.txt" > /dev/null
  sha_expect "$E/qemu_drm_fop/drm_fop_test.ko" "$TEST_KO_SHA"
  cmp "$E/k90_stubs_BUILD.bazel.before_test" "$AOSP/k90/stubs/BUILD.bazel"
  test ! -e "$AOSP/k90/stubs/drm_fop_test.c"
  if grep -R -q 'drm_fop_test' "$AOSP/k90/stubs"; then
    echo 'temporary DRM test target still present in k90/stubs' >&2; exit 1
  fi
  {
    echo 'TEMP_K90_TEST_TARGET_CLEANED=PASS'
    echo 'k90_stubs_BUILD_restored=yes'
    echo 'k90_stubs_drm_fop_test_c_removed=yes'
    echo 'test_module_source=test_env/qemu_618/drm_fop_test.c'
    echo 'test_module_ko=out_phase2_boot/phase2c_v13/evidence/qemu_drm_fop/drm_fop_test.ko'
    echo 'drm_fop_test_absent_from_v13_image=yes_section5'
  } > "$E/tree_cleanup.txt"
  sha_expect "$KERNEL_IMAGE" "$GKI_IMAGE_SHA"
  sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
  readelf -n "$VMLINUX" | grep -F "Build ID: $VMLINUX_BUILD_ID" > /dev/null
  grep -F "$VMLINUX_BUILD_ID" "$OUT/phase2c_v11/dmesg_phase2c_v11_95s.log" > /dev/null
  echo "BUILD_SOURCE_CLEANUP_PATCH_PRECONDITIONS=PASS"
  echo
  echo "## 1. deliverable image, size, hash and AVB verification"
  sha256sum "$OUT/vendor_boot_618_phase2c_v13_avb.img" \
    "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
  stat -c '%s %n' "$OUT/vendor_boot_618_phase2c_v13_avb.img" \
    "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v13_avb.img" "$V13_AVB_SHA"
  sha_expect "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img" "$V13_PURE_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v13_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img")" -eq 11390976
  rm -rf /tmp/phase2c_v13_avb_verify
  mkdir -p /tmp/phase2c_v13_avb_verify
  cp "$OUT/vendor_boot_618_phase2c_v13_avb.img" /tmp/phase2c_v13_avb_verify/vendor_boot.img
  cmp "$OUT/vendor_boot_618_phase2c_v13_avb.img" /tmp/phase2c_v13_avb_verify/vendor_boot.img
  "$AVBTOOL" info_image --image /tmp/phase2c_v13_avb_verify/vendor_boot.img > "$E/avb.info.final.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$E/avb.info.final.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$E/avb.info.final.txt"
  grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$E/avb.info.final.txt"
  grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$E/avb.info.final.txt"
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$E/avb.info.final.txt"
  "$AVBTOOL" verify_image --image /tmp/phase2c_v13_avb_verify/vendor_boot.img > "$E/avb.verify.final.txt" 2>&1
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$E/avb.verify.final.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$E/avb.verify.final.txt"
  echo 'V13_AVB_SIZE_AND_VERIFY=PASS'
  echo
  echo "## 2. every historical vendor_boot image and vendor_dlkm preserved"
  test "$(wc -l < "$E/prior_images.sha256")" -eq 31
  test "$(grep -c 'vendor_boot_618_phase2c_v13_avb.img' "$E/prior_images.sha256" || true)" -eq 0
  ( cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256" )
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_avb.img" "$V12_NORMAL_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" "$V12_CAPTURE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_live_avb.img" "$V12_LIVE_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_avb.img" "$V11_NORMAL_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" "$V11_CAPTURE_SHA"
  sha_expect "$OUT/vendor_dlkm_618_v7.img" "$DLKM_SHA"
  test "$(stat -c %s "$OUT/vendor_dlkm_618_v7.img")" -eq 270336
  sha_expect "$KERNEL_IMAGE" "$GKI_IMAGE_SHA"
  sha_expect "$BOOT618_AVB" "$BOOT618_AVB_SHA"
  echo 'PRIOR_IMAGES_PRESERVED=PASS'
  echo
  echo "## 3. unpack final v13, v12 normal reference and stock vendor_boot"
  rm -rf /tmp/phase2c_v13_verify
  mkdir -p /tmp/phase2c_v13_verify
  unpack_vendor "$STOCK" /tmp/phase2c_v13_verify/stock
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v12_avb.img" /tmp/phase2c_v13_verify/v12_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v13_avb.img" /tmp/phase2c_v13_verify/v13_normal
  echo 'unpack=stock,v12_normal,v13_normal'
  echo
  echo "## 4. DTB, fstab and bootconfig equality"
  cmp /tmp/phase2c_v13_verify/stock/dtb /tmp/phase2c_v13_verify/v13_normal/dtb
  echo 'v13 DTB == stock DTB (cmp PASS)'
  cmp /tmp/phase2c_v13_verify/v12_normal/dtb /tmp/phase2c_v13_verify/v13_normal/dtb
  cmp /tmp/phase2c_v13_verify/v12_normal/ramdisk/first_stage_ramdisk/fstab.qcom \
      /tmp/phase2c_v13_verify/v13_normal/ramdisk/first_stage_ramdisk/fstab.qcom
  cmp /tmp/phase2c_v13_verify/v12_normal/bootconfig /tmp/phase2c_v13_verify/v13_normal/bootconfig
  test "$(wc -l < /tmp/phase2c_v13_verify/v13_normal/bootconfig)" -eq 7
  test "$(tail -n1 /tmp/phase2c_v13_verify/v13_normal/bootconfig)" = 'androidboot.selinux=permissive'
  if grep -Fq 'delay_sec=95' /tmp/phase2c_v13_verify/v13_normal/bootconfig; then
    echo 'v13 bootconfig unexpectedly contains delay_sec=95' >&2; exit 1
  fi
  "$UNPACK" --boot_img "$OUT/vendor_boot_618_phase2c_v13_avb.img" --format=mkbootimg > "$E/vendor_boot_mkbootimg.final.txt" 2>&1
  if grep -Fq 'delay_sec=95' "$E/vendor_boot_mkbootimg.final.txt"; then
    echo 'v13 mkbootimg metadata unexpectedly contains delay_sec=95' >&2; exit 1
  fi
  echo 'DTB_FSTAB_BOOTCONFIG=PASS'
  echo
  echo "## 5. exact ramdisk and module delta vs v12 normal"
  python3 - /tmp/phase2c_v13_verify/v12_normal/ramdisk /tmp/phase2c_v13_verify/v13_normal/ramdisk "$OLD_MSM_SHA" "$NEW_MSM_SHA" "$E" <<'PY'
import hashlib, os, sys
base, new, old_sha, new_sha, evid = sys.argv[1:6]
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
assert changed == ['lib/modules/msm_drm.ko'], changed
assert a['lib/modules/msm_drm.ko'] == old_sha and b['lib/modules/msm_drm.ko'] == new_sha
m = os.path.join(new, 'lib/modules')
mods = sorted(x for x in os.listdir(m) if x.endswith('.ko'))
assert len(mods) == 187, len(mods)
for bad in ('k90_kmsg_ro.ko', 'k90_boot_dumper.ko', 'drm_fop_test.ko'):
    assert bad not in mods, bad
for mf in ('modules.load', 'modules.load.recovery', 'modules.dep', 'modules.alias', 'modules.softdep'):
    x = open(os.path.join(m, mf), 'rb').read()
    y = open(os.path.join(base, 'lib/modules', mf), 'rb').read()
    assert x == y, mf
load = [l.strip() for l in open(os.path.join(m, 'modules.load')) if l.strip()]
assert len(load) == 187 and len(set(load)) == 187
assert set(load) == set(mods)
assert [l.strip() for l in open(os.path.join(m, 'modules.load.recovery')) if l.strip()] == load
deps = [l.strip() for l in open(os.path.join(m, 'modules.dep')) if l.strip()]
assert len(deps) == 187
for line in deps:
    lhs, rhs = line.split(':', 1)
    assert os.path.basename(lhs) in mods
    for d in rhs.split():
        assert os.path.basename(d) in mods
unchanged = sum(1 for k in a if k != 'lib/modules/msm_drm.ko' and a[k] == b[k])
assert unchanged == 193, unchanged
with open(os.path.join(evid, 'final_module_delta.txt'), 'w') as f:
    f.write('ramdisk_files=%d\n' % len(b))
    f.write('changed_files=1\n')
    f.write('changed=lib/modules/msm_drm.ko\n')
    f.write('old_msm_drm_sha256=%s\n' % old_sha)
    f.write('new_msm_drm_sha256=%s\n' % new_sha)
    f.write('module_count=187\n')
    f.write('modules_load_lines=187\n')
    f.write('modules_load_recovery_lines=187\n')
    f.write('modules_dep_lines=187\n')
    f.write('other_186_modules_unchanged=PASS\n')
    f.write('other_files_unchanged=PASS\n')
    f.write('k90_kmsg_ro_present=0\nk90_boot_dumper_present=0\ndrm_fop_test_present=0\n')
    f.write('MODULE_DELTA_VS_V12_NORMAL=PASS\n')
print(open(os.path.join(evid, 'final_module_delta.txt')).read(), end='')
PY
  echo
  echo "## 6. msm_drm metadata, Build ID and fops flag"
  {
    echo '=== msm_drm.ko v13 (final image) ==='
    readelf -p .modinfo /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/msm_drm.ko
    echo
    echo '=== msm_drm.ko v12 (reference, old) ==='
    readelf -p .modinfo /tmp/phase2c_v13_verify/v12_normal/ramdisk/lib/modules/msm_drm.ko
    echo
    echo '=== Build IDs ==='
    echo -n 'v13 '; readelf -n /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/msm_drm.ko | grep 'Build ID'
    echo -n 'v12 '; readelf -n /tmp/phase2c_v13_verify/v12_normal/ramdisk/lib/modules/msm_drm.ko | grep 'Build ID'
    echo
    echo '=== size ==='
    stat -c '%s %n' /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/msm_drm.ko \
      /tmp/phase2c_v13_verify/v12_normal/ramdisk/lib/modules/msm_drm.ko
  } > "$E/modinfo_v13.txt"
  cat "$E/modinfo_v13.txt"
  test "$(grep -c 'vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64' "$E/modinfo_v13.txt")" -eq 2
  grep -F 'name=msm_drm' "$E/modinfo_v13.txt" > /dev/null
  readelf -n /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/msm_drm.ko | grep -F 'Build ID: a9501d2294c7f1a3655f2adbbdecff58de682c3d' > /dev/null
  readelf -n /tmp/phase2c_v13_verify/v12_normal/ramdisk/lib/modules/msm_drm.ko | grep -F 'Build ID: 915a51fb7adb5d98c6c70fae3177be9233095783' > /dev/null
  test "$(stat -c %s /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/msm_drm.ko)" -eq 4167808
  python3 - /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/msm_drm.ko \
    /tmp/phase2c_v13_verify/v12_normal/ramdisk/lib/modules/msm_drm.ko "$E/fops_check_final.txt" <<'PY'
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
  echo 'MSM_DRM_METADATA_AND_FOPS=PASS'
  echo
  echo "## 7. 6.18 vmlinux drm_open_helper fop check (disassembly)"
  aarch64-linux-gnu-objdump -d --start-address=0xffffffc080c537b0 --stop-address=0xffffffc080c538f4 \
    "$VMLINUX" > "$E/vmlinux_drm_open_helper_disasm.txt"
  grep -E 'ldrb[[:space:]]+w8, \[x8, #8\]' "$E/vmlinux_drm_open_helper_disasm.txt"
  grep -E 'tbz[[:space:]]+w8, #5' "$E/vmlinux_drm_open_helper_disasm.txt"
  grep -E 'brk[[:space:]]+#0x800' "$E/vmlinux_drm_open_helper_disasm.txt"
  grep -E 'mov[[:space:]]+w0, #0xffffffea' "$E/vmlinux_drm_open_helper_disasm.txt"
  grep -F 'drm_open_helper' "$E/vmlinux_drm_open_helper_disasm.txt" > /dev/null
  echo 'KERNEL_FOP_CHECK_DISASSEMBLY=PASS'
  echo
  echo "## 8. vendor_dlkm v7 unchanged and content check"
  rm -rf /tmp/phase2c_v13_verify/vendor_dlkm
  "$FSCK" --extract=/tmp/phase2c_v13_verify/vendor_dlkm --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$E/vendor_dlkm_extract.log" 2>&1
  test ! -s "$E/vendor_dlkm_extract.log"
  echo 'fsck_vendor_dlkm=PASS'
  python3 "$OUT/scripts/erofs_selinux_check.py" \
    --image "$OUT/vendor_dlkm_618_v7.img" --dump "$DUMP" \
    --expected-label u:object_r:vendor_file:s0 \
    /lib/modules/k90_dlkm_ready.ko /lib/modules/qcom_q6v5_pas.ko /lib/modules/goodix_core.ko \
    /lib/modules/modules.load /lib/modules/modules.dep /lib/modules/modules.alias /lib/modules/modules.softdep \
    | tee "$E/vendor_dlkm_selinux.txt"
  grep -Fq 'EROFS_SELINUX_XATTR=PASS' "$E/vendor_dlkm_selinux.txt"
  python3 - <<'PY'
import hashlib, os
root='/tmp/phase2c_v13_verify/vendor_dlkm/lib/modules'
expected={'k90_dlkm_ready.ko':'dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab',
          'qcom_q6v5_pas.ko':'c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41',
          'goodix_core.ko':'2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c'}
files=sorted(f for f in os.listdir(root) if f.endswith('.ko'))
assert files==sorted(expected), files
for f,h in expected.items():
    assert hashlib.sha256(open(os.path.join(root,f),'rb').read()).hexdigest()==h, f
print('VENDOR_DLKM_CONTENT=PASS')
PY
  echo 'VENDOR_DLKM_UNCHANGED=PASS'
  echo
  echo "## 9. merged closure: 187 vendor_boot + 3 vendor_dlkm = 190"
  cp "$OUT/phase2c_v11/evidence/phase1_v11_normal.tsv" "$E/phase1_v13_normal.tsv"
  printf 'filename\ttarget\tartifact\n' > "$E/empty_phase2.tsv"
  cat > "$E/standalone_extra.tsv" <<'EOF'
debugcc-sun.ko	//soc-repo:sun_perf/drivers/clk/qcom/debugcc-sun	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/clk/qcom/debugcc-sun/debugcc-sun.ko
qti-ocp-notifier.ko	//soc-repo:sun_perf/drivers/regulator/qti-ocp-notifier	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/regulator/qti-ocp-notifier/qti-ocp-notifier.ko
msm_kgsl.ko	//kgsl:sun_perf_msm_kgsl	bazel-out/k8-fastbuild/bin/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko
governor_msm_adreno_tz.ko	//soc-repo:sun_perf/drivers/devfreq/governor_msm_adreno_tz	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_msm_adreno_tz/governor_msm_adreno_tz.ko
governor_gpubw_mon.ko	//soc-repo:sun_perf/drivers/devfreq/governor_gpubw_mon	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_gpubw_mon/governor_gpubw_mon.ko
EOF
  cat > "$E/merged_extra.tsv" <<'EOF'
debugcc-sun.ko	//soc-repo:sun_perf/drivers/clk/qcom/debugcc-sun	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/clk/qcom/debugcc-sun/debugcc-sun.ko
qti-ocp-notifier.ko	//soc-repo:sun_perf/drivers/regulator/qti-ocp-notifier	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/regulator/qti-ocp-notifier/qti-ocp-notifier.ko
msm_kgsl.ko	//kgsl:sun_perf_msm_kgsl	bazel-out/k8-fastbuild/bin/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko
governor_msm_adreno_tz.ko	//soc-repo:sun_perf/drivers/devfreq/governor_msm_adreno_tz	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_msm_adreno_tz/governor_msm_adreno_tz.ko
governor_gpubw_mon.ko	//soc-repo:sun_perf/drivers/devfreq/governor_gpubw_mon	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_gpubw_mon/governor_gpubw_mon.ko
k90_dlkm_ready.ko	//k90/stubs:k90_dlkm_ready	bazel-out/k8-fastbuild/bin/k90/stubs/k90_dlkm_ready/k90_dlkm_ready.ko
qcom_q6v5_pas.ko	//soc-repo:sun_perf/drivers/remoteproc/qcom_q6v5_pas	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/remoteproc/qcom_q6v5_pas/qcom_q6v5_pas.ko
goodix_core.ko	//vendor/xiaomi/proprietary/touch/driver:sun_perf_goodix_core	bazel-out/k8-fastbuild/bin/vendor/xiaomi/proprietary/touch/driver/sun_perf_goodix_core/goodix_core.ko
EOF
  echo 'note: phase1 TSV is the historical v11 module list; its msm_drm hash column is stale. closure recomputes artifact hashes and the final-set check below compares against the v13 image payload.'
  rm -rf "$E/merged_closure_v13" "/tmp/phase2c_v13_verify/merged_closure"
  mkdir -p "$E/merged_closure_v13"
  python3 "$OUT/scripts/phase2_module_closure.py" \
    --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v13_normal.tsv" \
    --phase2-tsv "$E/empty_phase2.tsv" --extra-tsv "$E/merged_extra.tsv" \
    --out "$E/merged_closure_v13" --gki-root "$GKI_ROOT" > "$E/merged_closure_v13.log" 2>&1
  cat "$E/merged_closure_v13.log"
  python3 - "$E/merged_closure_v13/evidence/summary.json" 190 <<'PY'
import json, sys
j=json.load(open(sys.argv[1])); total=int(sys.argv[2])
assert j['module_counts']['total']==total, j['module_counts']
assert len(j['load_order'])==total
assert j['unresolved_count']==0 and not j['unresolved']
assert j['crc_mismatch_count']==0 and not j['crc_mismatches']
assert not j['bad_vermagic']
assert j['undef_without_version_count']==0
assert j['duplicate_exports_count']==0
print('merged total', total, 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0')
PY
  python3 - <<'PY'
import hashlib, os
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs('/tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules')
dl=hs('/tmp/phase2c_v13_verify/vendor_dlkm/lib/modules')
merged=dict(payload); merged.update(dl)
rows=open('out_phase2_boot/phase2c_v13/evidence/merged_closure_v13/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==merged, (set(closed)^set(merged), [k for k in closed if k in merged and closed[k]!=merged[k]])
assert len(closed)==190
assert closed['msm_drm.ko']=='c22abaf8bafdd8a7e6e5425426321e9f6915e48c33e6432861c6a09192b9e0ce'
print('merged set', len(merged), '== vendor_boot payload + vendor_dlkm: PASS')
PY
  echo 'MERGED_CLOSURE_V13=PASS'
  echo
  echo "## 10. standalone closure: 187 vendor_boot modules"
  rm -rf "$E/standalone_closure_v13"
  mkdir -p "$E/standalone_closure_v13"
  python3 "$OUT/scripts/phase2_module_closure.py" \
    --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v13_normal.tsv" \
    --phase2-tsv "$E/empty_phase2.tsv" --extra-tsv "$E/standalone_extra.tsv" \
    --out "$E/standalone_closure_v13" --gki-root "$GKI_ROOT" > "$E/standalone_closure_v13.log" 2>&1
  cat "$E/standalone_closure_v13.log"
  python3 - "$E/standalone_closure_v13/evidence/summary.json" 187 <<'PY'
import json, sys
j=json.load(open(sys.argv[1])); total=int(sys.argv[2])
assert j['module_counts']['total']==total, j['module_counts']
assert len(j['load_order'])==total
assert j['unresolved_count']==0 and not j['unresolved']
assert j['crc_mismatch_count']==0 and not j['crc_mismatches']
assert not j['bad_vermagic']
assert j['undef_without_version_count']==0
assert j['duplicate_exports_count']==0
print('standalone total', total, 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0')
PY
  python3 - <<'PY'
import hashlib, os
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs('/tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules')
rows=open('out_phase2_boot/phase2c_v13/evidence/standalone_closure_v13/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==payload, (set(closed)^set(payload), [k for k in closed if k in payload and closed[k]!=payload[k]])
assert len(closed)==187
assert closed['msm_drm.ko']=='c22abaf8bafdd8a7e6e5425426321e9f6915e48c33e6432861c6a09192b9e0ce'
print('standalone set', len(payload), '== vendor_boot payload: PASS')
PY
  echo 'STANDALONE_CLOSURE_V13=PASS'
  echo
  echo "## 11. QEMU smoke: final v13 module set (187 modules)"
  QEMU_RUN="$E/qemu_phase2c_v13_187.run.txt"
  set +e
  test_env/qemu_618/run_qemu_smoke.sh \
    --image "$KERNEL_IMAGE" \
    --ko-dir /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules \
    --load-order /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/modules.load \
    --timeout 120 --mem 512 --log "$E/qemu_phase2c_v13_187.log" 2>&1 | tee "$QEMU_RUN"
  qemu_rc=${PIPESTATUS[0]}
  set -e
  test "$qemu_rc" -eq 0
  grep -F 'Smoke completed : True' "$QEMU_RUN" > /dev/null
  grep -E 'Modules PASS[[:space:]]*: 187' "$QEMU_RUN" > /dev/null
  grep -E 'Modules FAIL[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -E 'Kernel findings[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -F 'VERDICT: PASS' "$QEMU_RUN" > /dev/null
  grep -F '[SMOKE_MOD] PASS /modules/msm_drm.ko' "$E/qemu_phase2c_v13_187.log" > /dev/null
  echo 'QEMU_187_SMOKE=PASS'
  echo
  echo "## 12. QEMU targeted DRM fops regression: good open + bad EINVAL"
  test -f "$E/qemu_drm_fop/drm_fop_test.ko"
  bash "$OUT/scripts/run_qemu_drm_fop_test.sh" \
    --ko-dir /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules \
    --load-order /tmp/phase2c_v13_verify/v13_normal/ramdisk/lib/modules/modules.load \
    --out-dir "$ROOT/$E/qemu_drm_fop" \
    --test-ko "$ROOT/$E/qemu_drm_fop/drm_fop_test.ko" \
    --expected-modules 187 --timeout 180 2>&1 | tee "$E/qemu_drm_fop_v13.run.txt"
  grep -F 'QEMU_DRM_FOP_TEST=PASS' "$E/qemu_drm_fop_v13.run.txt" > /dev/null
  grep -F 'normal_module_pass=187 normal_module_fail=0' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F '[DRM_FOP_TEST] scan_by_name PASS' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F '[DRM_FOP_TEST] card0 open PASS' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F '[DRM_FOP_TEST] card1 open FAIL errno=22' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  grep -F 'expected_warn_count=1' "$E/qemu_drm_fop/qemu_drm_fop_summary.txt" > /dev/null
  echo 'note: the targeted test intentionally registers a bad fops device and therefore triggers exactly one drm_file.c:329 WARN; the normal 187 modules still pass and the parser reports Kernel findings: 0 because WARN is not a fatal finding.'
  echo 'QEMU_DRM_FOP_REGRESSION=PASS'
  echo
  echo "## 13. final hashes and source/evidence files"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v13_avb.img" \
    "$OUT/phase2c_v13/vendor_boot_618_phase2c_v13.img" \
    phase2c_v13_fix.patch \
    "$E/msm_drm.ko" \
    "$E/qemu_drm_fop/drm_fop_test.ko" \
    "$E/kernel_drm_fops_sources.txt" \
    "$E/libdrm_drmopen_disasm.txt" \
    "$E/libdrmutils_drmmaster_disasm.txt" \
    "$E/libsdmdal_hwinfo_disasm.txt" \
    "$E/selinux_drm_check.txt" \
    "$E/vmlinux_drm_open_helper_disasm.txt" \
    "$E/modinfo_v13.txt" \
    "$E/fops_check_final.txt"
  echo "PHASE2C_FINAL_VERIFICATION_V13=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v13.txt
chmod 644 final_verification_phase2c_v13.txt "$TMP"
echo "wrote $TMP and final_verification_phase2c_v13.txt"
