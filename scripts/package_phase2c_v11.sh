#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v11 offline repack.  Starts from the v10 vendor_boot payload and
# replaces only nvmem_qcom-spmi-sdam.ko with the version that tolerates the
# stock DT's invalid sm1510_present bit range while still registering
# ocp-log@76.  No device access; all v10 and earlier images are read-only.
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
V8_ROOT="$OUT/phase2c_v8"
V9_ROOT="$OUT/phase2c_v9"
V10_ROOT="$OUT/phase2c_v10"
V11_ROOT="$OUT/phase2c_v11"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"

NEW_SDAM="$BIN/soc-repo/sun_perf/drivers/nvmem/nvmem_qcom-spmi-sdam/nvmem_qcom-spmi-sdam.ko"
NEW_SDAM_SHA="d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817"
OLD_SDAM_SHA="b2ddb055a3f1ee180a96b72a8493450ea1156f7dd1e2e0e0730df22da57fc183"

normal_avb="$OUT/vendor_boot_618_phase2c_v11_avb.img"
capture_avb="$OUT/vendor_boot_618_phase2c_v11_capture_avb.img"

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

mkdir -p "$V11_ROOT/evidence/modules" "$V11_ROOT/evidence/baseline"

cat > "$V11_ROOT/evidence/prior_images.sha256" <<'EOF'
466638d43acd1ecff1660fe6d50a44efc22b0877aa4c76366bd15fa256202af0  vendor_boot_618_phase2c_avb.img
7f282badc5b7ed0b67ff912c71d64dd46f44bf024019c1152ffdee1abb16f94d  vendor_boot_618_phase2c_capture_avb.img
3364524f54212c7e53315d1c267ec4deac29cb956f8a5fa7f7b0a3ea41711c7d  vendor_boot_618_phase2c_v2_avb.img
515fd553bb5a2ddba3b30b853d0a6dbf2ceb0efa9789d79b6c36dbaa5b98be52  vendor_boot_618_phase2c_v2_capture_avb.img
0b1b436db3dfe3efb9b8e13461929f0390f575b5522978dad20366a7392d9089  vendor_boot_618_phase2c_v3_avb.img
88a1a0909d46cd8b3f81482e2c4ffc8e26bd43645ab60a811ab1381f5103f4e4  vendor_boot_618_phase2c_v3_capture_avb.img
40537acaae667ceefcac4a4f34cdeb062e5a631edc2a3efd4802644b0348ac65  vendor_boot_618_phase2c_v4_avb.img
1af1802fa0b7ac174b09d2818490a0b22354c6c4a5659c1bbe9df5711476ac77  vendor_boot_618_phase2c_v4_capture_avb.img
056045e94465ea129f7558384b86b58ad397f618c0c29d04b84a0d099653cc0f  vendor_boot_618_phase2c_v5_avb.img
49483f98201e1e12e95da47e520fd546cb0f56e8ea03c07c0d1062d11868ae04  vendor_boot_618_phase2c_v5_capture_avb.img
e5dc8c27805720bfd76ffc8bee0618749cb29ac0c1c278b3e6b51d061af3c734  vendor_boot_618_phase2c_v6_avb.img
c8a77d2cc017817b6283e68b0d258f42586a7aeedd77f8131fa3d06cb5c96a96  vendor_boot_618_phase2c_v6_capture_avb.img
eb76c88341449a8dcc2389a4ee91ec2a59fc396e193645a101b588760d95380f  vendor_boot_618_phase2c_v7_avb.img
03c9ecafa25669675653e0bc430ab81bc6620d4ef82451645765eda0deb4624a  vendor_boot_618_phase2c_v7_capture_avb.img
29604578318593940db95fd99656c53dd43467a80179dfb9ffc9683a72bc4aa7  vendor_boot_618_phase2c_v8_avb.img
fefd840e00cef9fbd3d6f9d374cd0f09944c40d772b4b0e1ac674ae382db100a  vendor_boot_618_phase2c_v8_capture_avb.img
cee19ccc9dc5064e3444fc67faf11ba6b1a397d39097a287164542b0a40daa39  vendor_boot_618_phase2c_v9_avb.img
2464cc701a74b0e3cf5466a7df73f84c868065c837e7f36b6f9806201b658feb  vendor_boot_618_phase2c_v9_capture_avb.img
9539bbebd0cb8a2aa9eb8f8c3cb6dc23f834545795afde84cac361c10b5e436e  vendor_boot_618_phase2c_v10_avb.img
43dc91b8e39d36f21db44a6d84a3fe296d5fdb1f15d31c76990d84cbf998c119  vendor_boot_618_phase2c_v10_capture_avb.img
a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb  vendor_dlkm_618_v7.img
EOF

for f in "$STOCK_VENDOR_BOOT" "$NEW_SDAM" \
         "$V10_ROOT/normal/work/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" \
         "$V10_ROOT/capture/work/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" \
         "$V10_ROOT/normal/work/bootconfig_v10" \
         "$V10_ROOT/capture/work/bootconfig_v10" \
         "$V7_ROOT/_stock_vendor/dtb"; do
  test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done

sha_expect "$NEW_SDAM" "$NEW_SDAM_SHA"
sha_expect "$V10_ROOT/normal/work/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" "$OLD_SDAM_SHA"
sha_expect "$V10_ROOT/capture/work/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" "$OLD_SDAM_SHA"

echo '[0/5] verify all v10 and earlier images unchanged'
( cd "$OUT" && sha256sum -c "$V11_ROOT/evidence/prior_images.sha256" ) | tee "$V11_ROOT/evidence/prior_images.check.txt"

cp "$NEW_SDAM" "$V11_ROOT/evidence/modules/nvmem_qcom-spmi-sdam.ko"
sha256sum "$V11_ROOT/evidence/modules/nvmem_qcom-spmi-sdam.ko" > "$V11_ROOT/evidence/modules.sha256"

for variant in normal capture; do
  if [ "$variant" = normal ]; then
    EXPECTED=187
    INCLUDE_DUMPER=0
    FINAL_AVB="$normal_avb"
    BASE_CMDLINE_V11="$BASE_CMDLINE"
  else
    EXPECTED=188
    INCLUDE_DUMPER=1
    FINAL_AVB="$capture_avb"
    BASE_CMDLINE_V11="$BASE_CMDLINE k90_boot_dumper.delay_sec=95"
  fi

  VROOT="$V11_ROOT/$variant"
  WORK="$VROOT/work"
  EVID="$VROOT/evidence"
  rm -rf "$VROOT"
  mkdir -p "$WORK/ramdisk" "$EVID/build"
  cp -a "$V10_ROOT/$variant/work/ramdisk/." "$WORK/ramdisk/"
  chmod -R u+rwX "$WORK/ramdisk"

  echo "[1/5] $variant: replace nvmem_qcom-spmi-sdam.ko and verify all other modules unchanged"
  cp "$NEW_SDAM" "$WORK/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko"
  chmod 644 "$WORK/ramdisk/lib/modules/"*.ko

  python3 - "$V10_ROOT/$variant/work/ramdisk/lib/modules" \
    "$WORK/ramdisk/lib/modules" "$EXPECTED" "$NEW_SDAM_SHA" "$OLD_SDAM_SHA" "$EVID/module_hash_verify.txt" <<'PY'
import hashlib, os, sys
v10dir, v11dir, expected, newsdam, oldsdam, report = sys.argv[1:7]
expected = int(expected)
def sha(path):
    return hashlib.sha256(open(path, 'rb').read()).hexdigest()
def files(root):
    return {name: sha(os.path.join(root, name))
            for name in os.listdir(root) if name.endswith('.ko')}
a, b = files(v10dir), files(v11dir)
assert len(a) == expected and len(b) == expected, (len(a), len(b), expected)
assert set(a) == set(b), (sorted(set(a) ^ set(b)))
changed = sorted(name for name in a if a[name] != b[name])
assert changed == ['nvmem_qcom-spmi-sdam.ko'], changed
assert a['nvmem_qcom-spmi-sdam.ko'] == oldsdam
assert b['nvmem_qcom-spmi-sdam.ko'] == newsdam
with open(report, 'w') as f:
    f.write('expected_modules=%d\n' % expected)
    f.write('compared_modules=%d\n' % len(b))
    f.write('changed_modules=' + ','.join(changed) + '\n')
    f.write('other_modules_unchanged=%d\n' % (len(b) - 1))
    f.write('new_sdam_sha256=%s\n' % b['nvmem_qcom-spmi-sdam.ko'])
    f.write('MODULE_HASH_VERIFY=PASS\n')
print(open(report).read(), end='')
PY

  echo '[2/5] verify manifests/bootconfig/fstab are unchanged from v10'
  for mf in modules.load modules.load.recovery modules.dep modules.alias modules.softdep; do
    cmp "$V10_ROOT/$variant/work/ramdisk/lib/modules/$mf" \
        "$WORK/ramdisk/lib/modules/$mf"
  done
  cmp "$V10_ROOT/$variant/work/ramdisk/first_stage_ramdisk/fstab.qcom" \
      "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"

  echo '[3/5] pack ramdisk and vendor_boot'
  chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
  chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
  (
    cd "$WORK/ramdisk"
    find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v11.cpio"
  ) > "$EVID/cpio_pack.log" 2>&1
  lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v11.cpio" "$WORK/vendor_ramdisk_phase2c_v11.lz4"
  lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v11.lz4" "$WORK/vendor_ramdisk_phase2c_v11.roundtrip.cpio"
  cmp "$WORK/vendor_ramdisk_phase2c_v11.cpio" "$WORK/vendor_ramdisk_phase2c_v11.roundtrip.cpio"

  cp "$V10_ROOT/$variant/work/bootconfig_v10" "$WORK/bootconfig_v11"
  "$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v11.img" --header_version 4 \
    --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
    --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
    --dtb_offset 0x0000000001f00000 \
    --vendor_cmdline "$BASE_CMDLINE_V11" --board "" \
    --dtb "$V7_ROOT/_stock_vendor/dtb" --vendor_bootconfig "$WORK/bootconfig_v11" \
    --ramdisk_type 1 --ramdisk_name "" \
    --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v11.lz4" > "$EVID/mkbootimg_phase2c.log" 2>&1

  unpack_image "$WORK/vendor_boot_618_phase2c_v11.img" "$WORK/verify_vendor"
  "$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v11.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg.txt" 2>&1
  cmp "$V7_ROOT/_stock_vendor/dtb" "$WORK/verify_vendor/dtb"
  cmp "$WORK/bootconfig_v11" "$WORK/verify_vendor/bootconfig"
  cmp "$WORK/vendor_ramdisk_phase2c_v11.lz4" "$WORK/verify_vendor/vendor_ramdisk00"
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

  echo '[4/5] verify fstab/bootconfig/DTB identical to v10'
  cmp "$V10_ROOT/$variant/work/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$V10_ROOT/$variant/work/bootconfig_v10" "$WORK/verify_vendor/bootconfig"
  cmp "$V7_ROOT/_stock_vendor/dtb" "$WORK/verify_vendor/dtb"
  {
    echo "variant=$variant"
    echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
    echo "expected_module_count=$EXPECTED"
    echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
    echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
    echo "modules_load_first_line=$(head -n1 "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
    echo "modules_load_dumper_count=$(grep -cx 'k90_boot_dumper.ko' "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" || true)"
    echo "nvmem_sdam_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" | awk '{print $1}')"
    echo "msm_kgsl_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_kgsl.ko" | awk '{print $1}')"
    echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
    echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
    echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
    echo "dtb_cmp_vs_stock=PASS"
    echo "fstab_cmp_vs_v10=PASS"
    echo "bootconfig_cmp_vs_v10=PASS"
    echo "manifests_cmp_vs_v10=PASS"
    echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
    cat "$EVID/module_hash_verify.txt"
    if [ "$INCLUDE_DUMPER" -eq 1 ]; then
      echo "cmdline_dumper_delay=$(grep -o 'k90_boot_dumper.delay_sec=[0-9]*' "$EVID/vendor_boot_mkbootimg.txt" 2>/dev/null | head -n1 || true)"
    fi
  } > "$EVID/phase2c_validation.txt"

  echo '[5/5] add 96MiB AVB NONE footer, verify and record hashes'
  cp "$WORK/vendor_boot_618_phase2c_v11.img" "$FINAL_AVB"
  "$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
    --partition_size "$PART_SIZE" --partition_name vendor_boot \
    --algorithm NONE --hash_algorithm sha256 \
    --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
    > "$EVID/build/avbtool.log" 2>&1
  test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
  cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v11.img")" "$WORK/vendor_boot_618_phase2c_v11.img" "$FINAL_AVB"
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
    echo "variant=$variant"
    echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
    echo "avb_size=$(stat -c %s "$FINAL_AVB")"
    echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v11.img" | awk '{print $1}')"
    echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v11.img")"
  } > "$EVID/image_v11.txt"
  cp "$WORK/vendor_boot_618_phase2c_v11.img" "$VROOT/vendor_boot_618_phase2c_v11.img"
done

echo '[verify] re-check all v10 and earlier images after package'
( cd "$OUT" && sha256sum -c "$V11_ROOT/evidence/prior_images.sha256" ) > "$V11_ROOT/evidence/prior_images.recheck.txt"
cat "$V11_ROOT/evidence/prior_images.recheck.txt"

(cd "$OUT" && sha256sum "$(basename "$normal_avb")" "$(basename "$capture_avb")" "$(basename "$DLKM_OUT")") > "$V11_ROOT/evidence/images.sha256"
stat -c '%s %n' "$normal_avb" "$capture_avb" "$DLKM_OUT" > "$V11_ROOT/evidence/sizes.txt"
chmod 755 "$V11_ROOT" "$V11_ROOT/evidence" "$V11_ROOT/normal" "$V11_ROOT/capture"
chmod 644 "$normal_avb" "$capture_avb" "$DLKM_OUT"
cat "$V11_ROOT/evidence/images.sha256"
cat "$V11_ROOT/evidence/sizes.txt"
echo 'PHASE2C_V11_PACKAGE=PASS'
