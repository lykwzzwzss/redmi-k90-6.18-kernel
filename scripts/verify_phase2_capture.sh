#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Independent verification of the 160-module k90_boot_dumper capture image.
# Local files only; never touches a device.
set -euo pipefail
OUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PROJECT_ROOT="$(cd "$OUT/.." && pwd)"
AOSP=/home/kokomi/kernel_work/android17-6.18
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
AVB="$OUT/vendor_boot_618_allinone_capture_avb.img"
PURE="$OUT/vendor_boot_618_allinone_capture.img"
ORIG="$OUT/vendor_boot_618_allinone_avb.img"
CAP="$OUT/capture/evidence"
TMP="$(mktemp -d /tmp/verify_capture.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

cp "$AVB" "$TMP/vendor_boot_avb.img"
cp "$AVB" "$TMP/vendor_boot.img"
"$AVBTOOL" info_image --image "$AVB" > "$TMP/avb.info"
"$AVBTOOL" verify_image --image "$TMP/vendor_boot.img" > "$TMP/avb.verify" 2>&1

"$UNPACK_BOOTIMG" --boot_img "$AVB" --out "$TMP/unpack" > "$TMP/unpack.txt" 2>&1
cmp "$OUT/capture/work/stock_vendor/dtb" "$TMP/unpack/dtb"
cmp "$OUT/capture/work/bootconfig_allinone" "$TMP/unpack/bootconfig"
cmp "$PURE" <(head -c "$(stat -c %s "$PURE")" "$AVB")
lz4 -d -f -q "$TMP/unpack/vendor_ramdisk00" "$TMP/vendor_ramdisk.cpio"
mkdir -p "$TMP/ramdisk"
(cd "$TMP/ramdisk" && cpio -idmu --quiet < "$TMP/vendor_ramdisk.cpio")

{
  echo "=== image sizes and sha256 ==="
  sha256sum "$PURE" "$AVB"
  stat -c "%s %n" "$PURE" "$AVB"
  echo "original_159_sha256=$(sha256sum "$ORIG" | cut -d' ' -f1)"
  echo "=== AVB info ==="
  grep -E "^(Image size|Original image size|Algorithm|VBMeta offset|VBMeta size|Partition Name|Prop):" "$TMP/avb.info"
  echo "=== AVB verify ==="
  cat "$TMP/avb.verify"
  echo "=== payload ==="
  echo "dtb_cmp_vs_stock=PASS"
  echo "bootconfig_cmp_vs_staged=PASS"
  echo "pure_matches_avb_prefix=PASS"
  echo "module_count=$(find "$TMP/ramdisk/lib/modules" -maxdepth 1 -type f -name "*.ko" | wc -l)"
  echo "modules_load_lines=$(wc -l < "$TMP/ramdisk/lib/modules/modules.load")"
  echo "modules_load_first_line=$(head -n1 "$TMP/ramdisk/lib/modules/modules.load")"
  echo "modules_load_dumper_count=$(grep -cx "k90_boot_dumper.ko" "$TMP/ramdisk/lib/modules/modules.load")"
  echo "dumper_size=$(stat -c %s "$TMP/ramdisk/lib/modules/k90_boot_dumper.ko")"
  echo "dumper_sha256=$(sha256sum "$TMP/ramdisk/lib/modules/k90_boot_dumper.ko" | cut -d' ' -f1)"
  echo "modules_dep_dumper=$(grep -F "/lib/modules/k90_boot_dumper.ko" "$TMP/ramdisk/lib/modules/modules.dep")"
  echo "modules_load_recovery_cmp=$(cmp -s "$TMP/ramdisk/lib/modules/modules.load" "$TMP/ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
  echo "bootconfig_lines=$(wc -l < "$TMP/unpack/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$TMP/unpack/bootconfig")"
  echo "=== closure ==="
  python3 - "$CAP/summary.json" <<"PY"
import json, sys
j = json.load(open(sys.argv[1]))
print("counts=%s" % j.get("module_counts", {}))
print("UNRESOLVED=%s CRC_MISMATCH=%s BAD_VERMAGIC=%s UNDEF_NO_VERSION=%s DUPLICATE_EXPORTS=%s" % (j.get("unresolved_count"), j.get("crc_mismatch_count"), len(j.get("bad_vermagic", [])), j.get("undef_without_version_count", "?"), j.get("duplicate_exports_count")))
print("load_order_len=%s first=%s" % (len(j.get("load_order", [])), (j.get("load_order") or ["?"])[0]))
PY
  echo "=== dumper module metadata ==="
  strings "$TMP/ramdisk/lib/modules/k90_boot_dumper.ko" | grep -E "^(vermagic=|parm=delay_sec|k90_boot_dumper:)" || true
} | tee "$CAP/final_verification_capture.txt"

grep -Fq "Successfully verified footer and NONE vbmeta struct" "$TMP/avb.verify"
grep -Fq "vendor_boot: Successfully verified sha256 hash" "$TMP/avb.verify"
grep -Eq "^Algorithm:[[:space:]]+NONE$" "$TMP/avb.info"
grep -Eq "^Image size:[[:space:]]+100663296 bytes$" "$TMP/avb.info"
grep -Eq "^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$" "$TMP/avb.info"
test "$(find "$TMP/ramdisk/lib/modules" -maxdepth 1 -type f -name "*.ko" | wc -l)" -eq 160
test "$(wc -l < "$TMP/ramdisk/lib/modules/modules.load")" -eq 160
test "$(head -n1 "$TMP/ramdisk/lib/modules/modules.load")" = "k90_boot_dumper.ko"
echo "CAPTURE_VERIFICATION=PASS" | tee -a "$CAP/final_verification_capture.txt"
