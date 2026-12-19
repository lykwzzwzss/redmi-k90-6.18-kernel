#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v12 offline repack.  Starts from the v11 vendor_boot payloads and
# replaces only msm_kgsl.ko with the build that restores the stock normal
# H2F_MSG_START call.  No device access; v11 and earlier images are read-only.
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
V11_ROOT="$OUT/phase2c_v11"
V12_ROOT="$OUT/phase2c_v12"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"

NEW_KGSL="$BIN/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko"
NEW_KGSL_SHA="7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad"
OLD_KGSL_SHA="c04dcfc4f0a624761fdc3949bbe225ad52c2895f6c34f78f30b658fb8b596055"
NEW_SDAM_SHA="d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817"
V11_NORMAL_SHA="9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a"
V11_CAPTURE_SHA="329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090"

normal_avb="$OUT/vendor_boot_618_phase2c_v12_avb.img"
capture_avb="$OUT/vendor_boot_618_phase2c_v12_capture_avb.img"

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

mkdir -p "$V12_ROOT/evidence/modules" "$V12_ROOT/evidence/baseline"

for f in "$STOCK_VENDOR_BOOT" "$NEW_KGSL" \
         "$V11_ROOT/normal/work/ramdisk/lib/modules/msm_kgsl.ko" \
         "$V11_ROOT/capture/work/ramdisk/lib/modules/msm_kgsl.ko" \
         "$V11_ROOT/normal/work/bootconfig_v11" \
         "$V11_ROOT/capture/work/bootconfig_v11" \
         "$V7_ROOT/_stock_vendor/dtb" \
         "$V11_ROOT/evidence/prior_images.sha256"; do
  test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done

sha_expect "$NEW_KGSL" "$NEW_KGSL_SHA"
sha_expect "$V11_ROOT/normal/work/ramdisk/lib/modules/msm_kgsl.ko" "$OLD_KGSL_SHA"
sha_expect "$V11_ROOT/capture/work/ramdisk/lib/modules/msm_kgsl.ko" "$OLD_KGSL_SHA"
sha_expect "$V11_ROOT/normal/work/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" "$NEW_SDAM_SHA"
sha_expect "$V11_ROOT/capture/work/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" "$NEW_SDAM_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v11_avb.img" "$V11_NORMAL_SHA"
sha_expect "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" "$V11_CAPTURE_SHA"

echo '[0/5] build prior-image manifest including v11 and verify all prior images'
cp "$V11_ROOT/evidence/prior_images.sha256" "$V12_ROOT/evidence/prior_images.sha256"
cat >> "$V12_ROOT/evidence/prior_images.sha256" <<'EOF'
9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a  vendor_boot_618_phase2c_v11_avb.img
329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090  vendor_boot_618_phase2c_v11_capture_avb.img
EOF
test "$(wc -l < "$V12_ROOT/evidence/prior_images.sha256")" -eq 23
( cd "$OUT" && sha256sum -c "$V12_ROOT/evidence/prior_images.sha256" ) | tee "$V12_ROOT/evidence/prior_images.check.txt"

cp "$NEW_KGSL" "$V12_ROOT/evidence/modules/msm_kgsl.ko"
sha256sum "$V12_ROOT/evidence/modules/msm_kgsl.ko" > "$V12_ROOT/evidence/modules.sha256"

for variant in normal capture; do
  if [ "$variant" = normal ]; then
    EXPECTED=187
    INCLUDE_DUMPER=0
    FINAL_AVB="$normal_avb"
    CMDLINE="$BASE_CMDLINE"
  else
    EXPECTED=188
    INCLUDE_DUMPER=1
    FINAL_AVB="$capture_avb"
    CMDLINE="$BASE_CMDLINE k90_boot_dumper.delay_sec=95"
  fi
  VROOT="$V12_ROOT/$variant"
  WORK="$VROOT/work"
  EVID="$VROOT/evidence"
  rm -rf "$VROOT"
  mkdir -p "$WORK/ramdisk" "$EVID/build"
  cp -a "$V11_ROOT/$variant/work/ramdisk/." "$WORK/ramdisk/"
  chmod -R u+rwX "$WORK/ramdisk"

  echo "[1/5] $variant: replace msm_kgsl.ko and verify no other ramdisk file changed"
  cp "$NEW_KGSL" "$WORK/ramdisk/lib/modules/msm_kgsl.ko"
  chmod 644 "$WORK/ramdisk/lib/modules/"*.ko
  python3 - "$V11_ROOT/$variant/work/ramdisk" "$WORK/ramdisk" "$EXPECTED" \
    "$NEW_KGSL_SHA" "$OLD_KGSL_SHA" "$EVID/module_hash_verify.txt" <<'PY'
import hashlib, os, sys
v11dir, v12dir, expected, newkgsl, oldkgsl, report = sys.argv[1:7]
expected = int(expected)
def sha(path):
    return hashlib.sha256(open(path, 'rb').read()).hexdigest()
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = sha(p)
    return out
a, b = files(v11dir), files(v12dir)
assert set(a) == set(b), sorted(set(a) ^ set(b))
changed = sorted(name for name in a if a[name] != b[name])
assert changed == ['lib/modules/msm_kgsl.ko'], changed
assert a['lib/modules/msm_kgsl.ko'] == oldkgsl
assert b['lib/modules/msm_kgsl.ko'] == newkgsl
kocount = sum(1 for name in b if name.endswith('.ko'))
assert kocount == expected, (kocount, expected)
assert b['lib/modules/nvmem_qcom-spmi-sdam.ko'] == a['lib/modules/nvmem_qcom-spmi-sdam.ko']
with open(report, 'w') as f:
    f.write('expected_modules=%d\n' % expected)
    f.write('compared_modules=%d\n' % kocount)
    f.write('changed_files=' + ','.join(changed) + '\n')
    f.write('other_files_unchanged=%d\n' % (len(b) - len(changed)))
    f.write('new_kgsl_sha256=%s\n' % b['lib/modules/msm_kgsl.ko'])
    f.write('new_sdam_sha256=%s\n' % b['lib/modules/nvmem_qcom-spmi-sdam.ko'])
    f.write('MODULE_HASH_VERIFY=PASS\n')
print(open(report).read(), end='')
PY

  echo "[2/5] $variant: verify manifests and critical consumers unchanged"
  for mf in modules.load modules.load.recovery modules.dep modules.alias modules.softdep; do
    cmp "$V11_ROOT/$variant/work/ramdisk/lib/modules/$mf" \
        "$WORK/ramdisk/lib/modules/$mf"
  done
  cmp "$V11_ROOT/$variant/work/ramdisk/first_stage_ramdisk/fstab.qcom" \
      "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"

  echo "[3/5] $variant: pack ramdisk and vendor_boot"
  chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
  chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
  (
    cd "$WORK/ramdisk"
    find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v12.cpio"
  ) > "$EVID/cpio_pack.log" 2>&1
  lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v12.cpio" "$WORK/vendor_ramdisk_phase2c_v12.lz4"
  lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v12.lz4" "$WORK/vendor_ramdisk_phase2c_v12.roundtrip.cpio"
  cmp "$WORK/vendor_ramdisk_phase2c_v12.cpio" "$WORK/vendor_ramdisk_phase2c_v12.roundtrip.cpio"

  cp "$V11_ROOT/$variant/work/bootconfig_v11" "$WORK/bootconfig_v12"
  "$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v12.img" --header_version 4 \
    --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
    --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
    --dtb_offset 0x0000000001f00000 \
    --vendor_cmdline "$CMDLINE" --board "" \
    --dtb "$V7_ROOT/_stock_vendor/dtb" --vendor_bootconfig "$WORK/bootconfig_v12" \
    --ramdisk_type 1 --ramdisk_name "" \
    --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v12.lz4" > "$EVID/mkbootimg_phase2c.log" 2>&1

  unpack_image "$WORK/vendor_boot_618_phase2c_v12.img" "$WORK/verify_vendor"
  "$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v12.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg.txt" 2>&1
  cmp "$V7_ROOT/_stock_vendor/dtb" "$WORK/verify_vendor/dtb"
  cmp "$WORK/bootconfig_v12" "$WORK/verify_vendor/bootconfig"
  cmp "$WORK/vendor_ramdisk_phase2c_v12.lz4" "$WORK/verify_vendor/vendor_ramdisk00"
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

  echo "[4/5] $variant: verify fstab/bootconfig/DTB identical to v11"
  cmp "$V11_ROOT/$variant/work/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$V11_ROOT/$variant/work/bootconfig_v11" "$WORK/verify_vendor/bootconfig"
  cmp "$V7_ROOT/_stock_vendor/dtb" "$WORK/verify_vendor/dtb"
  {
    echo "variant=$variant"
    echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
    echo "expected_module_count=$EXPECTED"
    echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
    echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
    echo "modules_load_first_line=$(head -n1 "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
    echo "modules_load_dumper_count=$(grep -cx 'k90_boot_dumper.ko' "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" || true)"
    echo "msm_kgsl_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/msm_kgsl.ko" | awk '{print $1}')"
    echo "nvmem_sdam_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" | awk '{print $1}')"
    echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
    echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
    echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
    echo "dtb_cmp_vs_stock=PASS"
    echo "fstab_cmp_vs_v11=PASS"
    echo "bootconfig_cmp_vs_v11=PASS"
    echo "manifests_cmp_vs_v11=PASS"
    echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
    cat "$EVID/module_hash_verify.txt"
    if [ "$INCLUDE_DUMPER" -eq 1 ]; then
      echo "cmdline_dumper_delay=$(grep -o 'k90_boot_dumper.delay_sec=[0-9]*' "$EVID/vendor_boot_mkbootimg.txt" 2>/dev/null | head -n1 || true)"
    fi
  } > "$EVID/phase2c_validation.txt"

  echo "[5/5] $variant: add 96MiB AVB NONE footer, verify and record hashes"
  cp "$WORK/vendor_boot_618_phase2c_v12.img" "$FINAL_AVB"
  "$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
    --partition_size "$PART_SIZE" --partition_name vendor_boot \
    --algorithm NONE --hash_algorithm sha256 \
    --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
    > "$EVID/build/avbtool.log" 2>&1
  test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
  cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v12.img")" "$WORK/vendor_boot_618_phase2c_v12.img" "$FINAL_AVB"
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
    echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v12.img" | awk '{print $1}')"
    echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v12.img")"
  } > "$EVID/image_v12.txt"
  cp "$WORK/vendor_boot_618_phase2c_v12.img" "$VROOT/vendor_boot_618_phase2c_v12.img"
done

echo '[verify] re-check all v11 and earlier images after package'
( cd "$OUT" && sha256sum -c "$V12_ROOT/evidence/prior_images.sha256" ) > "$V12_ROOT/evidence/prior_images.recheck.txt"
cat "$V12_ROOT/evidence/prior_images.recheck.txt"

(cd "$OUT" && sha256sum "$(basename "$normal_avb")" "$(basename "$capture_avb")" "$(basename "$DLKM_OUT")") > "$V12_ROOT/evidence/images.sha256"
stat -c '%s %n' "$normal_avb" "$capture_avb" "$DLKM_OUT" > "$V12_ROOT/evidence/sizes.txt"
chmod 755 "$V12_ROOT" "$V12_ROOT/evidence" "$V12_ROOT/normal" "$V12_ROOT/capture"
chmod 644 "$normal_avb" "$capture_avb" "$DLKM_OUT"
cat "$V12_ROOT/evidence/images.sha256"
cat "$V12_ROOT/evidence/sizes.txt"
echo 'PHASE2C_V12_PACKAGE=PASS'
