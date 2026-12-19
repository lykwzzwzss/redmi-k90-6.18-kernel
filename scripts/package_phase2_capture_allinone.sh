#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Package the complete Phase 1 + Phase 2 6.18 module set plus the
# k90_boot_dumper controlled-panic module into one vendor_boot ramdisk.
# The dumper is placed first in modules.load so its 20s timer fires even if
# a later module blocks module loading.  Evidence is written under
# out_phase2_boot/capture/ so the 159-module evidence is left untouched.
# This script only operates on local image files and never touches a device.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_ROOT="$(cd "$OUT/.." && pwd)"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64_dist.runfiles/_main/common/kernel_aarch64"
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
STOCK_VENDOR_BOOT="$PROJECT_ROOT/k90_annibale_dump/images/vendor_boot_b.img"
CAPROOT="$OUT/capture"
WORK="$CAPROOT/work"
EVID="$CAPROOT/evidence"
PURE="$OUT/vendor_boot_618_allinone_capture.img"
AVB="$OUT/vendor_boot_618_allinone_capture_avb.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
VENDOR_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"

rm -rf "$WORK"
mkdir -p "$WORK/stock_vendor" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk" "$EVID/build"

echo "[1/8] full module closure (Phase 1 + Phase 2 + capture module)"
cp "$OUT/evidence/p2_allinone_modules.tsv" "$EVID/p2_allinone_modules.tsv"
printf 'k90_boot_dumper.ko\t//k90/stubs:k90_boot_dumper\t%s\n' \
  "bazel-out/k8-fastbuild/bin/k90/stubs/k90_boot_dumper/k90_boot_dumper.ko" > "$EVID/capture_extra.tsv"
python3 "$OUT/scripts/phase2_module_closure.py" \
  --execroot "$EXECROOT" \
  --phase1-tsv "$PROJECT_ROOT/out_phase1_boot/evidence/final_modules.tsv" \
  --phase2-tsv "$OUT/evidence/p2_allinone_modules.tsv" \
  --extra-tsv "$EVID/capture_extra.tsv" \
  --out "$CAPROOT" \
  --gki-root "$GKI_ROOT" \
  --allinone \
  --modules-out "$WORK/modules" | tee "$EVID/build/allinone_closure.log"

echo "[1b/8] force k90_boot_dumper.ko to the head of modules.load"
python3 - "$WORK/modules/modules.load" <<"PY"
import sys
p = sys.argv[1]
lines = [l.strip() for l in open(p) if l.strip()]
if "k90_boot_dumper.ko" not in lines:
    raise SystemExit("k90_boot_dumper.ko missing from modules.load")
if lines.count("k90_boot_dumper.ko") != 1:
    raise SystemExit("k90_boot_dumper.ko listed more than once")
rest = [l for l in lines if l != "k90_boot_dumper.ko"]
open(p, "w").write("k90_boot_dumper.ko\n" + "\n".join(rest) + "\n")
print("modules.load reordered: %d entries, first=%s" % (len(rest) + 1, "k90_boot_dumper.ko"))
PY

echo "[2/8] unpack stock vendor_boot and extract stock vendor ramdisk"
"$UNPACK_BOOTIMG" --boot_img "$STOCK_VENDOR_BOOT" --out "$WORK/stock_vendor" > "$EVID/stock_vendor_unpack.txt" 2>&1
lz4 -d -f -q "$WORK/stock_vendor/vendor_ramdisk00" "$WORK/stock_vendor/vendor_ramdisk00.cpio"
mkdir -p "$WORK/stock_vendor/ramdisk"
(cd "$WORK/stock_vendor/ramdisk" && cpio -idmu --quiet < ../vendor_ramdisk00.cpio) > "$EVID/stock_ramdisk_extract.log" 2>&1

echo "[3/8] stage complete vendor ramdisk"
cp -a "$WORK/stock_vendor/ramdisk/first_stage_ramdisk/." "$WORK/ramdisk/first_stage_ramdisk/"
cp -a "$WORK/modules/." "$WORK/ramdisk/lib/modules/"
cp -a "$WORK/stock_vendor/ramdisk/lib/modules/modules.blocklist" "$WORK/ramdisk/lib/modules/modules.blocklist"
cp "$WORK/modules/modules.load" "$WORK/ramdisk/lib/modules/modules.load.recovery"
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"

echo "[4/8] build permissive bootconfig"
cp "$WORK/stock_vendor/bootconfig" "$WORK/bootconfig_allinone"
if ! grep -qx "androidboot.selinux=permissive" "$WORK/bootconfig_allinone"; then
  printf "androidboot.selinux=permissive\n" >> "$WORK/bootconfig_allinone"
fi
set +e
diff -u "$WORK/stock_vendor/bootconfig" "$WORK/bootconfig_allinone" > "$EVID/bootconfig_allinone.diff"
diff_rc=$?
set -e
if [ "$diff_rc" -ne 1 ]; then echo "unexpected bootconfig diff rc=$diff_rc"; exit 1; fi
cp "$WORK/stock_vendor/bootconfig" "$EVID/bootconfig_stock.txt"
cp "$WORK/bootconfig_allinone" "$EVID/bootconfig_allinone.txt"

echo "[5/8] pack vendor ramdisk and vendor_boot image"
(
  cd "$WORK/ramdisk"
  find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_allinone.cpio"
) > "$EVID/cpio_pack.log" 2>&1
lz4 -l -f -q "$WORK/vendor_ramdisk_allinone.cpio" "$WORK/vendor_ramdisk_allinone.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_allinone.lz4" "$WORK/vendor_ramdisk_allinone.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_allinone.cpio" "$WORK/vendor_ramdisk_allinone.roundtrip.cpio"

"$MKBOOTIMG" --vendor_boot "$PURE" --header_version 4 \
  --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
  --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
  --dtb_offset 0x0000000001f00000 \
  --vendor_cmdline "$VENDOR_CMDLINE" --board "" \
  --dtb "$WORK/stock_vendor/dtb" --vendor_bootconfig "$WORK/bootconfig_allinone" \
  --ramdisk_type 1 --ramdisk_name "" \
  --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_allinone.lz4" > "$EVID/mkbootimg_allinone.log" 2>&1

echo "[6/8] verify unpacked vendor_boot payload"
rm -rf "$WORK/verify_vendor" "$WORK/verify_ramdisk"
"$UNPACK_BOOTIMG" --boot_img "$PURE" --out "$WORK/verify_vendor" > "$EVID/vendor_boot_allinone_unpack.txt" 2>&1
"$UNPACK_BOOTIMG" --boot_img "$PURE" --format=mkbootimg > "$EVID/vendor_boot_allinone_mkbootimg.txt" 2>&1
cmp "$WORK/stock_vendor/dtb" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_allinone" "$WORK/verify_vendor/bootconfig"
cmp "$WORK/vendor_ramdisk_allinone.lz4" "$WORK/verify_vendor/vendor_ramdisk00"
lz4 -d -f -q "$WORK/verify_vendor/vendor_ramdisk00" "$WORK/verify_vendor/vendor_ramdisk00.cpio"
mkdir -p "$WORK/verify_ramdisk"
(cd "$WORK/verify_ramdisk" && cpio -idmu --quiet < ../verify_vendor/vendor_ramdisk00.cpio) > "$EVID/verify_ramdisk_extract.log" 2>&1
python3 - "$WORK/ramdisk" "$WORK/verify_ramdisk" <<"PY" | tee "$EVID/build/allinone_ramdisk_hash_verify.txt"
import hashlib, os, sys
src, dst = sys.argv[1], sys.argv[2]
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, "rb").read()).hexdigest()
    return out
a, b = files(src), files(dst)
missing = sorted(set(a) - set(b))
extra = sorted(set(b) - set(a))
diff = sorted(k for k in a if k in b and a[k] != b[k])
print("staged_files=%d extracted_files=%d missing=%d extra=%d diff=%d" % (len(a), len(b), len(missing), len(extra), len(diff)))
if missing or extra or diff:
    raise SystemExit("RAMDISK_HASH_VERIFY=FAIL")
print("RAMDISK_HASH_VERIFY=PASS")
PY

echo "[7/8] add verified 96MiB AVB hash footer (Algorithm=NONE)"
cp "$PURE" "$AVB"
"$AVBTOOL" add_hash_footer --image "$AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
  > "$EVID/build/avbtool_vendor_boot_allinone.log" 2>&1
test "$(stat -c %s "$AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$PURE")" "$PURE" "$AVB"
"$AVBTOOL" info_image --image "$AVB" > "$EVID/vendor_boot_allinone_avb.info.txt" 2>&1
grep -Eq "^Algorithm:[[:space:]]+NONE$" "$EVID/vendor_boot_allinone_avb.info.txt"
grep -Eq "^Image size:[[:space:]]+100663296 bytes$" "$EVID/vendor_boot_allinone_avb.info.txt"
grep -Eq "^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$" "$EVID/vendor_boot_allinone_avb.info.txt"
grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> '$FINGERPRINT'" "$EVID/vendor_boot_allinone_avb.info.txt"
grep -Eq "^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$" "$EVID/vendor_boot_allinone_avb.info.txt"
rm -rf "$WORK/avb_verify"
mkdir -p "$WORK/avb_verify"
cp "$AVB" "$WORK/avb_verify/vendor_boot.img"
"$AVBTOOL" verify_image --image "$WORK/avb_verify/vendor_boot.img" > "$EVID/vendor_boot_allinone_avb.verify.txt" 2>&1
grep -Fq "Successfully verified footer and NONE vbmeta struct in $WORK/avb_verify/vendor_boot.img" "$EVID/vendor_boot_allinone_avb.verify.txt"
grep -Fq "vendor_boot: Successfully verified sha256 hash of $WORK/avb_verify/vendor_boot.img" "$EVID/vendor_boot_allinone_avb.verify.txt"

echo "[8/8] module and manifest validation"
{
  echo "dtb_cmp=PASS"
  echo "bootconfig_cmp=PASS"
  echo "vendor_ramdisk_cmp=PASS"
  echo "pure_size=$(stat -c %s "$PURE")"
  echo "avb_size=$(stat -c %s "$AVB")"
  echo "module_count=$(find "$WORK/verify_ramdisk/lib/modules" -maxdepth 1 -type f -name "*.ko" | wc -l)"
  echo "manifest_files:"
  find "$WORK/verify_ramdisk/lib/modules" -maxdepth 1 -type f ! -name "*.ko" -printf "  %f\n" | sort
  echo "modules_load_lines=$(wc -l < "$WORK/verify_ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_ramdisk/lib/modules/modules.dep")"
  echo "modules_alias_lines=$(wc -l < "$WORK/verify_ramdisk/lib/modules/modules.alias")"
  echo "modules_softdep_lines=$(wc -l < "$WORK/verify_ramdisk/lib/modules/modules.softdep")"
  echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_ramdisk/lib/modules/modules.load" "$WORK/verify_ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
  echo "new_module_presence:"
  for m in arm_smmu.ko phy-generic.ko phy-msm-snps-eusb2.ko msm_kgsl.ko synx-driver.ko ipclite.ko msm_drm.ko xiaomi_touch.ko goodix_core.ko pm8941-pwrkey.ko panel_event_notifier.ko sched_walt_stub.ko; do
    test -e "$WORK/verify_ramdisk/lib/modules/$m" && echo "  $m=present" || echo "  $m=MISSING"
  done
  echo "ipclite_test_present=$(test -e "$WORK/verify_ramdisk/lib/modules/ipclite_test.ko" && echo yes || echo no)"
  echo "arm_smmu_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/arm_smmu.ko" | cut -d" " -f1)"
  echo "ipclite_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/ipclite.ko" | cut -d" " -f1)"
  echo "sched_walt_stub_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/sched_walt_stub.ko" | cut -d" " -f1)"
  echo "closure_override_lines:"
  python3 - "$EVID/summary.json" <<"PY2"
import json, sys
j = json.load(open(sys.argv[1]))
print("changes=%s" % j.get("changes", []))
print("overrides=%s" % j.get("overrides", []))
print("counts=%s" % j.get("module_counts", {}))
print("unresolved=%s crc_mismatch=%s bad_vermagic=%s duplicate_exports=%s" % (j.get("unresolved_count"), j.get("crc_mismatch_count"), len(j.get("bad_vermagic", [])), j.get("duplicate_exports_count")))
PY2
  echo "modules_load_has_new_modules:"
  for m in arm_smmu.ko phy-generic.ko phy-msm-snps-eusb2.ko msm_kgsl.ko synx-driver.ko ipclite.ko msm_drm.ko xiaomi_touch.ko goodix_core.ko sched_walt_stub.ko; do
    grep -qx "$m" "$WORK/verify_ramdisk/lib/modules/modules.load" && echo "  $m=listed" || echo "  $m=NOT_LISTED"
  done
  echo "capture_dumper_present=$(test -e "$WORK/verify_ramdisk/lib/modules/k90_boot_dumper.ko" && echo yes || echo no)"
  echo "capture_dumper_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/k90_boot_dumper.ko" | cut -d" " -f1)"
  echo "capture_dumper_loaded_after=$(grep -A2 -n "^k90_boot_dumper.ko$" "$WORK/verify_ramdisk/lib/modules/modules.load" | tr "\n" " ")"
  echo "modules_load_first_line=$(head -n1 "$WORK/verify_ramdisk/lib/modules/modules.load")"
  echo "modules_load_dumper_count=$(grep -cx "k90_boot_dumper.ko" "$WORK/verify_ramdisk/lib/modules/modules.load")"
  echo "modules_load_order_of_new:"
  grep -nE "^(arm_smmu|phy-generic|phy-msm-snps-eusb2|msm_kgsl|synx-driver|ipclite|msm_drm|xiaomi_touch|goodix_core|pm8941-pwrkey|panel_event_notifier|sched_walt_stub)\.ko$" "$WORK/verify_ramdisk/lib/modules/modules.load"
} > "$EVID/allinone_validation.txt"

(cd "$OUT" && sha256sum vendor_boot_618_allinone_capture.img vendor_boot_618_allinone_capture_avb.img) > "$EVID/images_capture.sha256"
stat -c "%s %n" "$PURE" "$AVB" > "$EVID/vendor_boot_allinone_sizes.txt"
cat "$EVID/images_capture.sha256"
cat "$EVID/allinone_validation.txt"
echo "PHASE2_CAPTURE_PACKAGE=PASS"