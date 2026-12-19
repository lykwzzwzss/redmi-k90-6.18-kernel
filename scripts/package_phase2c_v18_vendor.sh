#!/usr/bin/env bash
# Phase 2C-v18 vendor_boot packaging:
#   baseline: 190 modules, stock DTB, no MCA, KSU boot is separate.
#   battery candidate: 191 modules + one status property in all 8 FDT blobs;
#   REQUIRES_USER_APPROVAL_FOR_DTB_STATUS, never an approved-to-flash image.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v18"
EVID="$OUT_DIR/evidence"
WORK="$OUT_DIR/work"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$BIN/common/kernel_aarch64"
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
DTB_TOOL="$OUT/scripts/phase2c_v18_battery_dtb.py"
STAGE_TOOL="$OUT/scripts/stage_phase2c_v18_ramdisk.py"
QEMU_TOOL="$OUT/scripts/run_qemu_phase2c_v18.sh"
CLOSURE_TOOL="$OUT/scripts/phase2_module_closure.py"
V17_AVB="$OUT/vendor_boot_618_phase2c_v17_avb.img"
V17_PURE="$OUT/phase2c_v17/vendor_boot_618_phase2c_v17.img"
V17_ROOT="$OUT/phase2c_v17"
STOCK_DTB="$OUT/phase2c_v7/_stock_vendor/dtb"
V17_AVB_SHA=edb7e4d8537dea517b05decdd79331a879f4f5283325d0e6147d4504e9a75cfd
V17_PURE_SHA=be83d493a7bc121adb0556bf770983e2d40548bad16e8c8029917638bac92e5c
V17_DTB_SHA=1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924
PON="$BIN/soc-repo/sun_perf/drivers/power/reset/qcom-pon/qcom-pon.ko"
REBOOT="$BIN/soc-repo/sun_perf/drivers/power/reset/reboot-mode/reboot-mode.ko"
BATT="$BIN/soc-repo/sun_perf/drivers/power/supply/qti_battery_charger/qti_battery_charger.ko"
PON_TARGET="//soc-repo:sun_perf/drivers/power/reset/qcom-pon"
REBOOT_TARGET="//soc-repo:sun_perf/drivers/power/reset/reboot-mode"
BATT_TARGET="//soc-repo:sun_perf/drivers/power/supply/qti_battery_charger"
PON_REL="bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/power/reset/qcom-pon/qcom-pon.ko"
REBOOT_REL="bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/power/reset/reboot-mode/reboot-mode.ko"
BATT_REL="bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/power/supply/qti_battery_charger/qti_battery_charger.ko"
MODULE_LOG="$OUT/phase2c_v18_module_build.log"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"
PURE_BASE="$OUT_DIR/vendor_boot_618_phase2c_v18.img"
AVB_BASE="$OUT/vendor_boot_618_phase2c_v18_avb.img"
PURE_CAND="$OUT_DIR/vendor_boot_618_phase2c_v18_battery_candidate.img"
AVB_CAND="$OUT/vendor_boot_618_phase2c_v18_battery_candidate_avb.img"

test "$ROOT" = "/home/kokomi/projects/k90kernel"
test "$OUT_DIR" = "$ROOT/out_phase2_boot/phase2c_v18"
test "$WORK" = "$OUT_DIR/work"

mkdir -p "$EVID" "$EVID/logs" "$EVID/modules" "$EVID/qemu" "$EVID/dtb" "$WORK"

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
  "$UNPACK" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  ( cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio" ) > "$dest/cpio.log" 2>&1
}

check_closure() {
  local log="$1" expected="$2"
  grep -Eq "^modules=$expected " "$log"
  grep -Fq 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0' "$log"
}

echo '[0/12] verify immutable inputs, built modules and 84 pre-v18 images'
sha_expect "$V17_AVB" "$V17_AVB_SHA"
sha_expect "$V17_PURE" "$V17_PURE_SHA"
sha_expect "$STOCK_DTB" "$V17_DTB_SHA"
test -f "$PON" && test -f "$REBOOT" && test -f "$BATT"
test -f "$MODULE_LOG"
grep -Fq 'Build completed successfully' "$MODULE_LOG"
grep -Fq 'Target //soc-repo:sun_perf/drivers/power/reset/qcom-pon' "$MODULE_LOG" || true
( cd "$ROOT" && sha256sum -c "$EVID/pre_v18/prior_images.sha256" ) > "$EVID/logs/pre_v18_images.check.txt"
test "$(grep -c ': OK$' "$EVID/logs/pre_v18_images.check.txt" || true)" -eq 84
test "$(grep -c 'FAILED' "$EVID/logs/pre_v18_images.check.txt" || true)" -eq 0
echo 'PRE_V18_INPUTS_AND_84_IMAGES=PASS'

echo '[1/12] unpack the immutable v17 image and verify the base payload'
unpack_image "$V17_AVB" "$WORK/base_v17"
python3 - "$V17_ROOT/work/ramdisk" "$WORK/base_v17/ramdisk" "$EVID/base_v17_payload.txt" <<'PY'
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
assert len(a) == 195, len(a)
assert len([k for k in a if k.endswith('.ko')]) == 188
assert a == b, 'v17 image payload differs from phase2c_v17/work/ramdisk'
with open(report, 'w') as f:
    f.write('v17_ramdisk_files=195\n')
    f.write('v17_ramdisk_ko=188\n')
    f.write('v17_image_payload_matches_phase2c_v17_work_ramdisk=PASS\n')
print(open(report).read(), end='')
PY
cmp "$STOCK_DTB" "$WORK/base_v17/dtb"
cmp "$V17_ROOT/work/bootconfig_v17" "$WORK/base_v17/bootconfig"
cmp "$V17_ROOT/work/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/base_v17/ramdisk/first_stage_ramdisk/fstab.qcom"
test "$(wc -l < "$WORK/base_v17/bootconfig")" -eq 7
test "$(tail -n1 "$WORK/base_v17/bootconfig")" = 'androidboot.selinux=permissive'
echo 'V17_BASE_PAYLOAD=PASS'

echo '[2/12] generate and verify the gated battery candidate DTB'
python3 "$DTB_TOOL" --stock-dtb "$STOCK_DTB" --out-dtb "$WORK/dtb/dtb_battery_candidate" --work-dir "$WORK/dtb/blobs" --evidence-dir "$EVID/dtb" --diff-out "$EVID/dtb/dtb_battery_status.diff" > "$EVID/logs/dtb_generate.log" 2>&1
cat "$EVID/logs/dtb_generate.log"
DTB_CANDIDATE="$WORK/dtb/dtb_battery_candidate"
test -f "$DTB_CANDIDATE"
sha_expect "$STOCK_DTB" "$V17_DTB_SHA"
grep -Fq 'fdt_blob_count=8' "$EVID/dtb/dtb_battery_status_verify.txt"
grep -Fq 'ONLY_STATUS_PROPERTY_CHANGED_IN_ALL_8_FDTS=PASS' "$EVID/dtb/dtb_battery_status_verify.txt"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS' "$EVID/dtb/dtb_battery_status_verify.txt"

echo '[3/12] stage the 190-module baseline and 191-module battery-candidate ramdisks'
python3 "$STAGE_TOOL" --base-ramdisk "$WORK/base_v17/ramdisk" --out-ramdisk "$WORK/ramdisk_baseline" --reboot-mode "$REBOOT" --qcom-pon "$PON" --evidence-dir "$EVID" --variant baseline > "$EVID/logs/stage_baseline.log" 2>&1
cat "$EVID/logs/stage_baseline.log"
python3 "$STAGE_TOOL" --base-ramdisk "$WORK/base_v17/ramdisk" --out-ramdisk "$WORK/ramdisk_battery_candidate" --reboot-mode "$REBOOT" --qcom-pon "$PON" --qti-battery-charger "$BATT" --evidence-dir "$EVID" --variant candidate > "$EVID/logs/stage_candidate.log" 2>&1
cat "$EVID/logs/stage_candidate.log"
test "$(find "$WORK/ramdisk_baseline/lib/modules" -maxdepth 1 -name '*.ko' | wc -l)" -eq 190
test "$(find "$WORK/ramdisk_battery_candidate/lib/modules" -maxdepth 1 -name '*.ko' | wc -l)" -eq 191
test "$(find "$WORK/ramdisk_baseline" -type f | wc -l)" -eq 197
test "$(find "$WORK/ramdisk_battery_candidate" -type f | wc -l)" -eq 198

{
  for m in reboot-mode qcom-pon qti_battery_charger; do
    case "$m" in
      reboot-mode) path="$REBOOT" ;;
      qcom-pon) path="$PON" ;;
      qti_battery_charger) path="$BATT" ;;
    esac
    echo "=== $m ($path) ==="
    /usr/sbin/modinfo "$path"
    echo "--- readelf -n ---"
    readelf -n "$path"
  done
} > "$EVID/modules/new_modules_all.txt" 2>&1
cat "$EVID/modules/new_modules_all.txt"

echo '[4/12] run QEMU 6.18 smoke tests with the new KernelSU Image'
QEMU_IMAGE="$BIN/common/kernel_aarch64/Image"
"$QEMU_TOOL" --image "$QEMU_IMAGE" --ramdisk "$WORK/ramdisk_baseline" --load "$WORK/ramdisk_baseline/lib/modules/modules.load" --label baseline --expected-kos 190 --log "$EVID/qemu/qemu_phase2c_v18_baseline_190.log" --run "$EVID/qemu/qemu_phase2c_v18_baseline_190.run.txt" --initrd "$EVID/qemu/initramfs_phase2c_v18_baseline_190.cpio.gz" > "$EVID/logs/qemu_baseline_run.log" 2>&1
cat "$EVID/logs/qemu_baseline_run.log"
"$QEMU_TOOL" --image "$QEMU_IMAGE" --ramdisk "$WORK/ramdisk_battery_candidate" --load "$WORK/ramdisk_battery_candidate/lib/modules/modules.load" --label battery_candidate --expected-kos 191 --log "$EVID/qemu/qemu_phase2c_v18_battery_candidate_191.log" --run "$EVID/qemu/qemu_phase2c_v18_battery_candidate_191.run.txt" --initrd "$EVID/qemu/initramfs_phase2c_v18_battery_candidate_191.cpio.gz" > "$EVID/logs/qemu_candidate_run.log" 2>&1
cat "$EVID/logs/qemu_candidate_run.log"

echo '[5/12] build closure inputs and run standalone/merged closures'
cp "$V17_ROOT/evidence/standalone_extra_v17.tsv" "$EVID/standalone_extra_v18_baseline.tsv"
printf '%s\n' "qcom-pon.ko	$PON_TARGET	$PON_REL" >> "$EVID/standalone_extra_v18_baseline.tsv"
printf '%s\n' "reboot-mode.ko	$REBOOT_TARGET	$REBOOT_REL" >> "$EVID/standalone_extra_v18_baseline.tsv"
cp "$V17_ROOT/evidence/merged_extra_v17.tsv" "$EVID/merged_extra_v18_baseline.tsv"
printf '%s\n' "qcom-pon.ko	$PON_TARGET	$PON_REL" >> "$EVID/merged_extra_v18_baseline.tsv"
printf '%s\n' "reboot-mode.ko	$REBOOT_TARGET	$REBOOT_REL" >> "$EVID/merged_extra_v18_baseline.tsv"
cp "$EVID/standalone_extra_v18_baseline.tsv" "$EVID/standalone_extra_v18_battery_candidate.tsv"
printf '%s\n' "qti_battery_charger.ko	$BATT_TARGET	$BATT_REL" >> "$EVID/standalone_extra_v18_battery_candidate.tsv"
cp "$EVID/merged_extra_v18_baseline.tsv" "$EVID/merged_extra_v18_battery_candidate.tsv"
printf '%s\n' "qti_battery_charger.ko	$BATT_TARGET	$BATT_REL" >> "$EVID/merged_extra_v18_battery_candidate.tsv"

python3 "$CLOSURE_TOOL" --execroot "$EXECROOT" --phase1-tsv "$OUT/phase2c_v14/evidence/phase1_v14_normal.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$EVID/standalone_extra_v18_baseline.tsv" --out "$WORK/closure_baseline_standalone" --gki-root "$GKI_ROOT" > "$EVID/logs/closures_standalone_baseline.log" 2>&1
cat "$EVID/logs/closures_standalone_baseline.log"
check_closure "$EVID/logs/closures_standalone_baseline.log" 190
python3 "$CLOSURE_TOOL" --execroot "$EXECROOT" --phase1-tsv "$OUT/phase2c_v14/evidence/phase1_v14_normal.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$EVID/merged_extra_v18_baseline.tsv" --out "$WORK/closure_baseline_merged" --gki-root "$GKI_ROOT" > "$EVID/logs/closures_merged_baseline.log" 2>&1
cat "$EVID/logs/closures_merged_baseline.log"
check_closure "$EVID/logs/closures_merged_baseline.log" 193
python3 "$CLOSURE_TOOL" --execroot "$EXECROOT" --phase1-tsv "$OUT/phase2c_v14/evidence/phase1_v14_normal.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$EVID/standalone_extra_v18_battery_candidate.tsv" --out "$WORK/closure_candidate_standalone" --gki-root "$GKI_ROOT" > "$EVID/logs/closures_standalone_candidate.log" 2>&1
cat "$EVID/logs/closures_standalone_candidate.log"
check_closure "$EVID/logs/closures_standalone_candidate.log" 191
python3 "$CLOSURE_TOOL" --execroot "$EXECROOT" --phase1-tsv "$OUT/phase2c_v14/evidence/phase1_v14_normal.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$EVID/merged_extra_v18_battery_candidate.tsv" --out "$WORK/closure_candidate_merged" --gki-root "$GKI_ROOT" > "$EVID/logs/closures_merged_candidate.log" 2>&1
cat "$EVID/logs/closures_merged_candidate.log"
check_closure "$EVID/logs/closures_merged_candidate.log" 194
echo 'CLOSURE_190_193_191_194=PASS'

echo '[6/12] pack and verify the baseline and battery-candidate vendor_boot images'
pack_variant() {
  local variant="$1" ramdisk="$2" dtb="$3" pure="$4" avb="$5" expected="$6" label="$7"
  local cpio="$WORK/vendor_ramdisk_$variant.cpio"
  local lz4file="$WORK/vendor_ramdisk_$variant.lz4"
  local roundtrip="$WORK/vendor_ramdisk_$variant.roundtrip.cpio"
  local raw="$WORK/vendor_boot_$variant.img"
  local verify="$WORK/verify_$variant"
  local avbdir="$WORK/avb_verify_$variant"
  local mf

  rm -rf "$verify" "$avbdir"
  mkdir -p "$verify"
  chmod 755 "$ramdisk" "$ramdisk/lib" "$ramdisk/lib/modules" "$ramdisk/first_stage_ramdisk"
  chmod 644 "$ramdisk/lib/modules/"* "$ramdisk/first_stage_ramdisk/fstab.qcom"
  ( cd "$ramdisk" && find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$cpio" )
  lz4 -l -f -q "$cpio" "$lz4file"
  lz4 -d -f -q "$lz4file" "$roundtrip"
  cmp "$cpio" "$roundtrip"
  rm -f "$pure" "$avb"
  "$MKBOOTIMG" --vendor_boot "$pure" --header_version 4 --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100 --dtb_offset 0x0000000001f00000 --vendor_cmdline "$BASE_CMDLINE" --board "" --dtb "$dtb" --vendor_bootconfig "$WORK/base_v17/bootconfig" --ramdisk_type 1 --ramdisk_name "" --vendor_ramdisk_fragment "$lz4file" > "$EVID/logs/mkbootimg_$label.log" 2>&1
  "$UNPACK" --boot_img "$pure" --out "$verify" > "$verify/unpack.log" 2>&1
  lz4 -d -f -q "$verify/vendor_ramdisk00" "$verify/vendor_ramdisk.cpio"
  mkdir -p "$verify/ramdisk"
  ( cd "$verify/ramdisk" && cpio -idmu --quiet < "$verify/vendor_ramdisk.cpio" ) > "$verify/cpio.log" 2>&1
  "$UNPACK" --boot_img "$pure" --format=mkbootimg > "$EVID/logs/vendor_boot_mkbootimg_$label.txt" 2>&1
  if grep -Fq 'delay_sec=95' "$EVID/logs/vendor_boot_mkbootimg_$label.txt"; then
    echo "unexpected delay_sec=95 in $label" >&2; exit 1
  fi
  cmp "$dtb" "$verify/dtb"
  cmp "$WORK/base_v17/bootconfig" "$verify/bootconfig"
  cmp "$WORK/base_v17/ramdisk/first_stage_ramdisk/fstab.qcom" "$verify/ramdisk/first_stage_ramdisk/fstab.qcom"
  test "$(find "$verify/ramdisk/lib/modules" -maxdepth 1 -name '*.ko' | wc -l)" -eq "$expected"
  for mf in modules.alias modules.softdep modules.dep modules.load modules.load.recovery modules.blocklist; do
    cmp "$ramdisk/lib/modules/$mf" "$verify/ramdisk/lib/modules/$mf"
  done
  python3 - "$ramdisk" "$verify/ramdisk" "$EVID/logs/ramdisk_hash_$variant.txt" "$expected" <<'PY'
import hashlib, os, sys
src, dst, report, expected = sys.argv[1:5]
expected = int(expected)
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
a, b = files(src), files(dst)
assert a == b, 'image ramdisk differs from staged ramdisk'
assert len(a) == (197 if expected == 190 else 198), len(a)
with open(report, 'w') as f:
    f.write('ramdisk_files=%d\n' % len(a))
    f.write('ramdisk_modules=%d\n' % len([x for x in a if x.endswith('.ko')]))
    f.write('image_payload_matches_staged_ramdisk=PASS\n')
print(open(report).read(), end='')
PY
  cp "$pure" "$avb"
  "$AVBTOOL" add_hash_footer --image "$avb" --partition_size "$PART_SIZE" --partition_name vendor_boot --algorithm NONE --hash_algorithm sha256 --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" > "$EVID/logs/avbtool_$label.log" 2>&1
  test "$(stat -c %s "$avb")" -eq "$PART_SIZE"
  cmp -n "$(stat -c %s "$pure")" "$pure" "$avb"
  "$AVBTOOL" info_image --image "$avb" > "$EVID/logs/avb_info_$label.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$EVID/logs/avb_info_$label.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$EVID/logs/avb_info_$label.txt"
  grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$EVID/logs/avb_info_$label.txt"
  grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$EVID/logs/avb_info_$label.txt"
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> '$FINGERPRINT'" "$EVID/logs/avb_info_$label.txt"
  rm -rf "$avbdir"; mkdir -p "$avbdir"
  cp "$avb" "$avbdir/vendor_boot.img"
  "$AVBTOOL" verify_image --image "$avbdir/vendor_boot.img" > "$EVID/logs/avb_verify_$label.txt" 2>&1
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$EVID/logs/avb_verify_$label.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash' "$EVID/logs/avb_verify_$label.txt"
  {
    echo "variant=$label"
    echo "pure=$pure"
    echo "pure_size=$(stat -c %s "$pure")"
    echo "pure_sha256=$(sha256sum "$pure" | awk '{print $1}')"
    echo "avb=$avb"
    echo "avb_size=$(stat -c %s "$avb")"
    echo "avb_sha256=$(sha256sum "$avb" | awk '{print $1}')"
    echo "module_count=$expected"
    echo "raw_ramdisk_files=$(find "$verify/ramdisk" -type f | wc -l)"
    echo "dtb_sha256=$(sha256sum "$dtb" | awk '{print $1}')"
    echo "dtb_matches_expected=PASS"
    echo "fstab_bootconfig_dtb_and_metadata_verified=PASS"
    echo 'avb_algorithm=NONE; avb_hash=sha256; avb_partition_size=100663296'
    if [ "$variant" = "candidate" ]; then echo 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS=yes'; fi
  } > "$EVID/logs/image_$label.txt"
  cat "$EVID/logs/image_$label.txt"
}

pack_variant baseline "$WORK/ramdisk_baseline" "$STOCK_DTB" "$PURE_BASE" "$AVB_BASE" 190 baseline
pack_variant candidate "$WORK/ramdisk_battery_candidate" "$DTB_CANDIDATE" "$PURE_CAND" "$AVB_CAND" 191 battery_candidate

echo '[7/12] verify v17 -> v18 module deltas and preserved 188 module hashes'
( cd "$WORK/verify_baseline/ramdisk/lib/modules" && sha256sum *.ko ) > "$EVID/v18_modules_baseline.sha256"
( cd "$WORK/verify_candidate/ramdisk/lib/modules" && sha256sum *.ko ) > "$EVID/v18_modules_battery_candidate.sha256"
python3 - "$V17_ROOT/evidence/v17_modules.sha256" "$EVID/v18_modules_baseline.sha256" "$EVID/v18_modules_battery_candidate.sha256" "$EVID" <<'PY'
import sys, os
oldp, basep, candp, evid = sys.argv[1:5]
def parse(p):
    d = {}
    for line in open(p):
        h, name = line.split()
        d[name] = h
    return d
old, base, cand = parse(oldp), parse(basep), parse(candp)
assert len(old) == 188 and len(base) == 190 and len(cand) == 191
assert set(base) - set(old) == {'qcom-pon.ko', 'reboot-mode.ko'}
assert set(cand) - set(old) == {'qcom-pon.ko', 'reboot-mode.ko', 'qti_battery_charger.ko'}
assert not (set(old) - set(base)) and not (set(old) - set(cand))
assert all(old[k] == base[k] for k in old)
assert all(old[k] == cand[k] for k in old)
assert base['qcom-pon.ko'] == cand['qcom-pon.ko']
assert base['reboot-mode.ko'] == cand['reboot-mode.ko']
with open(os.path.join(evid, 'module_delta_v17_to_v18_baseline.txt'), 'w') as f:
    f.write('v17_modules=188 v18_baseline_modules=190 added=qcom-pon.ko,reboot-mode.ko removed=0 changed=0\n')
    f.write('original_188_ko_byte_identical=PASS\n')
with open(os.path.join(evid, 'module_delta_v17_to_v18_candidate.txt'), 'w') as f:
    f.write('v17_modules=188 v18_candidate_modules=191 added=qcom-pon.ko,reboot-mode.ko,qti_battery_charger.ko removed=0 changed=0\n')
    f.write('original_188_ko_byte_identical=PASS\n')
print(open(os.path.join(evid, 'module_delta_v17_to_v18_baseline.txt')).read(), end='')
print(open(os.path.join(evid, 'module_delta_v17_to_v18_candidate.txt')).read(), end='')
PY

echo '[8/12] verify metadata ordering and contents inside final images'
echo 'baseline modules.load order markers:'
grep -nE '^(reboot-mode|qcom-pon|pm8941-pwrkey)\.ko$' "$WORK/verify_baseline/ramdisk/lib/modules/modules.load"
echo 'candidate modules.load order markers:'
grep -nE '^(reboot-mode|qcom-pon|pm8941-pwrkey|qti_battery_charger)\.ko$' "$WORK/verify_candidate/ramdisk/lib/modules/modules.load"
grep -Fq '/lib/modules/qcom-pon.ko: /lib/modules/reboot-mode.ko' "$WORK/verify_baseline/ramdisk/lib/modules/modules.dep"
grep -Fq 'alias of:N*T*Cqcom,pm8998-pon qcom_pon' "$WORK/verify_baseline/ramdisk/lib/modules/modules.alias"
grep -Fq 'alias of:N*T*Cqcom,pm8998-pon qcom_pon' "$WORK/verify_baseline/ramdisk/lib/modules/modules.alias"
if grep -Eq '^alias .* qti_battery_charger$' "$WORK/verify_candidate/ramdisk/lib/modules/modules.alias"; then
  echo 'qti_battery_charger unexpectedly has a module alias; source has no MODULE_DEVICE_TABLE' >&2; exit 1
fi
cmp "$WORK/verify_baseline/ramdisk/lib/modules/modules.load" "$WORK/verify_baseline/ramdisk/lib/modules/modules.load.recovery"
cmp "$WORK/verify_candidate/ramdisk/lib/modules/modules.load" "$WORK/verify_candidate/ramdisk/lib/modules/modules.load.recovery"
cmp "$WORK/verify_baseline/ramdisk/lib/modules/modules.softdep" "$WORK/verify_candidate/ramdisk/lib/modules/modules.softdep"
cmp "$V17_ROOT/work/ramdisk/lib/modules/modules.blocklist" "$WORK/verify_baseline/ramdisk/lib/modules/modules.blocklist"
cmp "$V17_ROOT/work/ramdisk/lib/modules/modules.blocklist" "$WORK/verify_candidate/ramdisk/lib/modules/modules.blocklist"

echo '[9/12] verify the final image DTB and candidate gating markers'
cmp "$STOCK_DTB" "$WORK/verify_baseline/dtb"
cmp "$DTB_CANDIDATE" "$WORK/verify_candidate/dtb"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS=yes' "$EVID/logs/image_battery_candidate.txt"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS' "$EVID/dtb/dtb_battery_status_verify.txt"
echo 'BASELINE_DTB_MATCHES_STOCK=PASS; CANDIDATE_DTB_MATCHES_GATED_PAYLOAD=PASS'

echo '[10/12] record new-module modinfo, Build IDs and image/manifest hashes'
( cd "$WORK/verify_baseline/ramdisk/lib/modules" && sha256sum qcom-pon.ko reboot-mode.ko ) > "$EVID/new_modules_baseline.sha256"
( cd "$WORK/verify_candidate/ramdisk/lib/modules" && sha256sum qcom-pon.ko reboot-mode.ko qti_battery_charger.ko ) > "$EVID/new_modules_battery_candidate.sha256"
for f in qcom-pon.ko reboot-mode.ko qti_battery_charger.ko; do
  case "$f" in
    qcom-pon.ko) p="$WORK/verify_baseline/ramdisk/lib/modules/$f" ;;
    reboot-mode.ko) p="$WORK/verify_baseline/ramdisk/lib/modules/$f" ;;
    qti_battery_charger.ko) p="$WORK/verify_candidate/ramdisk/lib/modules/$f" ;;
  esac
  /usr/sbin/modinfo "$p" > "$EVID/modules/$f.modinfo.txt"
  readelf -n "$p" > "$EVID/modules/$f.readelf_n.txt"
done
sha256sum "$PURE_BASE" "$AVB_BASE" "$PURE_CAND" "$AVB_CAND" > "$EVID/logs/final_vendor_images.sha256"
cat "$EVID/logs/final_vendor_images.sha256"

echo '[11/12] record a consolidated validation summary'
python3 - "$OUT_DIR" "$EVID" "$ROOT" <<'PY'
import hashlib, json, os, sys
out_dir, evid, root = sys.argv[1:4]
def h(p):
    return hashlib.sha256(open(p, 'rb').read()).hexdigest()
paths = {
    'boot_avb': os.path.join(root, 'out_phase2_boot/boot_618_v18_ksu_avb.img'),
    'boot_pure': os.path.join(out_dir, 'boot_618_v18_ksu.img'),
    'vendor_base_avb': os.path.join(root, 'out_phase2_boot/vendor_boot_618_phase2c_v18_avb.img'),
    'vendor_base_pure': os.path.join(out_dir, 'vendor_boot_618_phase2c_v18.img'),
    'vendor_candidate_avb': os.path.join(root, 'out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img'),
    'vendor_candidate_pure': os.path.join(out_dir, 'vendor_boot_618_phase2c_v18_battery_candidate.img'),
}
with open(os.path.join(evid, 'phase2c_v18_validation.txt'), 'w') as f:
    f.write('variant=phase2c_v18_baseline_and_battery_candidate\n')
    f.write('baseline_modules=190\n')
    f.write('candidate_modules=191\n')
    f.write('v17_original_modules=188\n')
    f.write('v17_original_188_byte_identical=PASS\n')
    f.write('baseline_dtb=stock_dtb\n')
    f.write('candidate_dtb=REQUIRES_USER_APPROVAL_FOR_DTB_STATUS\n')
    for label, path in paths.items():
        if not os.path.isfile(path):
            continue
        f.write('%s_size=%d\n' % (label, os.path.getsize(path)))
        f.write('%s_sha256=%s\n' % (label, h(path)))
    f.write('NO_DEVICE_ACCESS=yes\n')
    f.write('REAL_DEVICE_VALIDATION=PENDING\n')
print(open(os.path.join(evid, 'phase2c_v18_validation.txt')).read(), end='')
PY

echo '[12/12] recheck 84 pre-v18 images and finish'
( cd "$ROOT" && sha256sum -c "$EVID/pre_v18/prior_images.sha256" ) > "$EVID/logs/pre_v18_images.recheck.txt"
test "$(grep -c ': OK$' "$EVID/logs/pre_v18_images.recheck.txt" || true)" -eq 84
test "$(grep -c 'FAILED' "$EVID/logs/pre_v18_images.recheck.txt" || true)" -eq 0
sha_expect "$V17_AVB" "$V17_AVB_SHA"
sha_expect "$V17_PURE" "$V17_PURE_SHA"
sha_expect "$STOCK_DTB" "$V17_DTB_SHA"
echo 'HISTORICAL_IMAGES_84=PASS'
echo 'PHASE2C_V18_VENDOR_PACKAGE=PASS'
