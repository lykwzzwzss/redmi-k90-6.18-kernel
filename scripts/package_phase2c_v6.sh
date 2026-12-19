#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# v6: add eud.ko and fix dwc3-msm to propagate -EPROBE_DEFER from extcon/EUD.
# Keeps v5 fstab, 7-line permissive bootconfig, stock DTB and 96MiB AVB
# Algorithm=NONE footer conventions.  v1..v5 images are kept intact.
# Package Phase 2B (174 modules) plus the Phase 2C securemsm drivers
# (smcinvoke, QCE/crypto, tz_log, tmecom, hdcp, qrng, smmu_proxy) and
# sps_drv into a vendor_boot ramdisk.  Two variants:
#   normal  : 185 modules, no dumper
#   capture : 186 modules, k90_boot_dumper.ko first in modules.load,
#             cmdline delay_sec=95
# Local image files only; never touches a device.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_ROOT="$(cd "$OUT/.." && pwd)"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64"
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
STOCK_VENDOR_BOOT="$PROJECT_ROOT/k90_annibale_dump/images/vendor_boot_b.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"
NEW_MODULES_TSV="$OUT/evidence/p2c_new_modules.tsv"
P2B_MODULES_TSV="$OUT/evidence/p2b_new_modules.tsv"
DUMPER_ARTIFACT="bazel-out/k8-fastbuild/bin/k90/stubs/k90_boot_dumper/k90_boot_dumper.ko"
EUD_ARTIFACT="bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/soc/qcom/eud/eud.ko"

VARIANT="${1:-}"
case "$VARIANT" in
  normal)
    PURE="$OUT/vendor_boot_618_phase2c_v6.img"
    AVB="$OUT/vendor_boot_618_phase2c_v6_avb.img"
    OLD_AVB="vendor_boot_618_phase2c_v5_avb.img"
    INCLUDE_DUMPER=0
    EXPECTED_MODULES=185
    ;;
  capture)
    PURE="$OUT/vendor_boot_618_phase2c_v6_capture.img"
    AVB="$OUT/vendor_boot_618_phase2c_v6_capture_avb.img"
    OLD_AVB="vendor_boot_618_phase2c_v5_capture_avb.img"
    INCLUDE_DUMPER=1
    EXPECTED_MODULES=186
    ;;
  *)
    echo "Usage: $0 normal|capture" >&2
    exit 2
    ;;
esac

CMDLINE="$BASE_CMDLINE"
if [ "$INCLUDE_DUMPER" -eq 1 ]; then
  CMDLINE="$CMDLINE k90_boot_dumper.delay_sec=95"
fi

VROOT="$OUT/phase2c_v6/$VARIANT"
WORK="$VROOT/work"
EVID="$VROOT/evidence"

rm -rf "$WORK"
mkdir -p "$WORK/stock_vendor" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk" "$EVID/build"

echo "[1/9] module closure ($VARIANT, expected $EXPECTED_MODULES modules)"
{
  head -n 1 "$P2B_MODULES_TSV"
  tail -n +2 "$P2B_MODULES_TSV"
  tail -n +2 "$NEW_MODULES_TSV"
} > "$EVID/p2c_extra.tsv"
printf 'eud.ko\t//soc-repo:sun_perf/drivers/soc/qcom/eud\t%s\n' "$EUD_ARTIFACT" >> "$EVID/p2c_extra.tsv"
if [ "$INCLUDE_DUMPER" -eq 1 ]; then
  printf 'k90_boot_dumper.ko\t//k90/stubs:k90_boot_dumper\t%s\n' "$DUMPER_ARTIFACT" >> "$EVID/p2c_extra.tsv"
fi
python3 "$OUT/scripts/phase2_module_closure.py" \
  --execroot "$EXECROOT" \
  --phase1-tsv "$PROJECT_ROOT/out_phase1_boot/evidence/final_modules.tsv" \
  --phase2-tsv "$OUT/evidence/p2_allinone_modules.tsv" \
  --extra-tsv "$EVID/p2c_extra.tsv" \
  --out "$VROOT" \
  --gki-root "$GKI_ROOT" \
  --allinone \
  --modules-out "$WORK/modules" | tee "$EVID/build/closure.log"

if [ "$INCLUDE_DUMPER" -eq 1 ]; then
  echo "[1b/9] move k90_boot_dumper.ko to the head of modules.load"
  python3 - "$WORK/modules/modules.load" <<"PY"
import sys
p = sys.argv[1]
lines = [l.strip() for l in open(p) if l.strip()]
if lines.count("k90_boot_dumper.ko") != 1:
    raise SystemExit("k90_boot_dumper.ko not listed exactly once")
rest = [l for l in lines if l != "k90_boot_dumper.ko"]
open(p, "w").write("k90_boot_dumper.ko\n" + "\n".join(rest) + "\n")
print("modules.load entries=%d first=k90_boot_dumper.ko" % (len(rest) + 1))
PY
fi

echo "[1c/9] ensure eud.ko precedes dwc3-msm.ko in modules.load"
python3 - "$WORK/modules/modules.load" <<"PY"
import sys
p = sys.argv[1]
lines = [l.strip() for l in open(p) if l.strip()]
for name in ("eud.ko", "dwc3-msm.ko"):
    if lines.count(name) != 1:
        raise SystemExit("%s listed %d times" % (name, lines.count(name)))
if lines.index("eud.ko") > lines.index("dwc3-msm.ko"):
    lines.remove("eud.ko")
    lines.insert(lines.index("dwc3-msm.ko"), "eud.ko")
    open(p, "w").write("\n".join(lines) + "\n")
    print("moved eud.ko before dwc3-msm.ko")
else:
    print("eud.ko already before dwc3-msm.ko")
print("eud_index=%d dwc3_index=%d" % (lines.index("eud.ko"), lines.index("dwc3-msm.ko")))
PY

echo "[1d/9] verify staged module count and dumper state"
STAGED=$(find "$WORK/modules" -maxdepth 1 -type f -name "*.ko" | wc -l)
LOADED=$(wc -l < "$WORK/modules/modules.load")
test "$STAGED" -eq "$EXPECTED_MODULES"
test "$LOADED" -eq "$EXPECTED_MODULES"
if [ "$INCLUDE_DUMPER" -eq 1 ]; then
  test "$(head -n1 "$WORK/modules/modules.load")" = "k90_boot_dumper.ko"
else
  test "$(grep -cx "k90_boot_dumper.ko" "$WORK/modules/modules.load")" -eq 0
  test ! -e "$WORK/modules/k90_boot_dumper.ko"
fi
test "$(grep -cx "eud.ko" "$WORK/modules/modules.load")" -eq 1
test "$(grep -cx "dwc3-msm.ko" "$WORK/modules/modules.load")" -eq 1
python3 - "$WORK/modules/modules.load" <<"PY"
import sys
lines = [l.strip() for l in open(sys.argv[1]) if l.strip()]
if not lines.index("eud.ko") < lines.index("dwc3-msm.ko"):
    raise SystemExit("eud.ko is not before dwc3-msm.ko")
print("module_order: eud.ko before dwc3-msm.ko")
PY

echo "[2/9] unpack stock vendor_boot and extract stock vendor ramdisk"
"$UNPACK_BOOTIMG" --boot_img "$STOCK_VENDOR_BOOT" --out "$WORK/stock_vendor" > "$EVID/stock_vendor_unpack.txt" 2>&1
lz4 -d -f -q "$WORK/stock_vendor/vendor_ramdisk00" "$WORK/stock_vendor/vendor_ramdisk00.cpio"
mkdir -p "$WORK/stock_vendor/ramdisk"
(cd "$WORK/stock_vendor/ramdisk" && cpio -idmu --quiet < ../vendor_ramdisk00.cpio) > "$EVID/stock_ramdisk_extract.log" 2>&1

echo "[3/9] stage complete vendor ramdisk"
cp -a "$WORK/stock_vendor/ramdisk/first_stage_ramdisk/." "$WORK/ramdisk/first_stage_ramdisk/"
cp -a "$WORK/modules/." "$WORK/ramdisk/lib/modules/"
cp -a "$WORK/stock_vendor/ramdisk/lib/modules/modules.blocklist" "$WORK/ramdisk/lib/modules/modules.blocklist"
cp "$WORK/modules/modules.load" "$WORK/ramdisk/lib/modules/modules.load.recovery"
chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"

echo "[3b/9] patch only the two vendor_dlkm fstab lines (remove avb=vbmeta)"
python3 - "$WORK/stock_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom" "$EVID/fstab_v6_patch.diff" <<"PY"
import difflib, sys
stock, dst, diffp = sys.argv[1:4]
raw = open(stock, "rb").read()
orig = raw.splitlines(keepends=True)
lines = list(orig)
changed = []
for i, line in enumerate(lines):
    if line.startswith(b"vendor_dlkm") and b"/vendor_dlkm" in line and b",avb=vbmeta" in line:
        new = line.replace(b",avb=vbmeta", b"", 1)
        if new == line:
            raise SystemExit("fstab replace made no change at line %d" % (i + 1))
        if not new.rstrip(b"\n").endswith(b"wait,slotselect,logical,first_stage_mount"):
            raise SystemExit("unexpected vendor_dlkm flags at line %d: %r" % (i + 1, new))
        lines[i] = new
        changed.append(i)
if len(changed) != 2:
    raise SystemExit("expected exactly 2 vendor_dlkm fstab lines, changed=%d" % len(changed))
for i, (a, b) in enumerate(zip(orig, lines)):
    if i in changed:
        if b != a.replace(b",avb=vbmeta", b"", 1):
            raise SystemExit("unexpected edited line %d" % (i + 1))
    elif a != b:
        raise SystemExit("unexpected non-target change at line %d" % (i + 1))
new_raw = b"".join(lines)
if len(new_raw) != len(raw) - 2 * len(b",avb=vbmeta"):
    raise SystemExit("fstab unexpected size change")
open(dst, "wb").write(new_raw)
with open(diffp, "w") as f:
    f.writelines(difflib.unified_diff([l.decode() for l in orig], [l.decode() for l in lines],
                                      fromfile="stock/fstab.qcom", tofile="v6/fstab.qcom", n=2))
print("fstab_changed_lines=%s" % ",".join(str(i + 1) for i in changed))
for i in changed:
    print("fstab_new_line_%d=%s" % (i + 1, lines[i].decode().rstrip()))
PY

echo "[4/9] build permissive bootconfig"
cp "$WORK/stock_vendor/bootconfig" "$WORK/bootconfig_phase2c"
if ! grep -qx "androidboot.selinux=permissive" "$WORK/bootconfig_phase2c"; then
  printf "androidboot.selinux=permissive\n" >> "$WORK/bootconfig_phase2c"
fi
test "$(wc -l < "$WORK/bootconfig_phase2c")" -eq 7
set +e
diff -u "$WORK/stock_vendor/bootconfig" "$WORK/bootconfig_phase2c" > "$EVID/bootconfig_phase2c.diff"
diff_rc=$?
set -e
if [ "$diff_rc" -ne 1 ]; then echo "unexpected bootconfig diff rc=$diff_rc"; exit 1; fi
cp "$WORK/stock_vendor/bootconfig" "$EVID/bootconfig_stock.txt"
cp "$WORK/bootconfig_phase2c" "$EVID/bootconfig_phase2c.txt"

echo "[5/9] pack vendor ramdisk and vendor_boot image"
(
  cd "$WORK/ramdisk"
  find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c.cpio"
) > "$EVID/cpio_pack.log" 2>&1
lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c.cpio" "$WORK/vendor_ramdisk_phase2c.lz4"
lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c.lz4" "$WORK/vendor_ramdisk_phase2c.roundtrip.cpio"
cmp "$WORK/vendor_ramdisk_phase2c.cpio" "$WORK/vendor_ramdisk_phase2c.roundtrip.cpio"

"$MKBOOTIMG" --vendor_boot "$PURE" --header_version 4 \
  --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
  --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
  --dtb_offset 0x0000000001f00000 \
  --vendor_cmdline "$CMDLINE" --board "" \
  --dtb "$WORK/stock_vendor/dtb" --vendor_bootconfig "$WORK/bootconfig_phase2c" \
  --ramdisk_type 1 --ramdisk_name "" \
  --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c.lz4" > "$EVID/mkbootimg_phase2c.log" 2>&1

echo "[6/9] verify unpacked vendor_boot payload"
rm -rf "$WORK/verify_vendor" "$WORK/verify_ramdisk"
"$UNPACK_BOOTIMG" --boot_img "$PURE" --out "$WORK/verify_vendor" > "$EVID/vendor_boot_unpack.txt" 2>&1
"$UNPACK_BOOTIMG" --boot_img "$PURE" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg.txt" 2>&1
cmp "$WORK/stock_vendor/dtb" "$WORK/verify_vendor/dtb"
cmp "$WORK/bootconfig_phase2c" "$WORK/verify_vendor/bootconfig"
cmp "$WORK/vendor_ramdisk_phase2c.lz4" "$WORK/verify_vendor/vendor_ramdisk00"
lz4 -d -f -q "$WORK/verify_vendor/vendor_ramdisk00" "$WORK/verify_vendor/vendor_ramdisk00.cpio"
mkdir -p "$WORK/verify_ramdisk"
(cd "$WORK/verify_ramdisk" && cpio -idmu --quiet < ../verify_vendor/vendor_ramdisk00.cpio) > "$EVID/verify_ramdisk_extract.log" 2>&1
python3 - "$WORK/ramdisk" "$WORK/verify_ramdisk" <<"PY" | tee "$EVID/ramdisk_hash_verify.txt"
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
missing = sorted(set(a) - set(b)); extra = sorted(set(b) - set(a))
diff = sorted(k for k in a if k in b and a[k] != b[k])
print("staged_files=%d extracted_files=%d missing=%d extra=%d diff=%d" % (len(a), len(b), len(missing), len(extra), len(diff)))
if missing or extra or diff:
    raise SystemExit("RAMDISK_HASH_VERIFY=FAIL")
print("RAMDISK_HASH_VERIFY=PASS")
PY

echo "[7/9] add verified 96MiB AVB hash footer (Algorithm=NONE)"
cp "$PURE" "$AVB"
"$AVBTOOL" add_hash_footer --image "$AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
  > "$EVID/build/avbtool.log" 2>&1
test "$(stat -c %s "$AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$PURE")" "$PURE" "$AVB"
"$AVBTOOL" info_image --image "$AVB" > "$EVID/avb.info.txt" 2>&1
grep -Eq "^Algorithm:[[:space:]]+NONE$" "$EVID/avb.info.txt"
grep -Eq "^Image size:[[:space:]]+100663296 bytes$" "$EVID/avb.info.txt"
grep -Eq "^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$" "$EVID/avb.info.txt"
grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> '$FINGERPRINT'" "$EVID/avb.info.txt"
grep -Eq "^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$" "$EVID/avb.info.txt"
rm -rf "$WORK/avb_verify"
mkdir -p "$WORK/avb_verify"
cp "$AVB" "$WORK/avb_verify/vendor_boot.img"
"$AVBTOOL" verify_image --image "$WORK/avb_verify/vendor_boot.img" > "$EVID/avb.verify.txt" 2>&1
grep -Fq "Successfully verified footer and NONE vbmeta struct" "$EVID/avb.verify.txt"
grep -Fq "vendor_boot: Successfully verified sha256 hash" "$EVID/avb.verify.txt"

echo "[8/9] module and manifest validation"
{
  echo "variant=$VARIANT"
  echo "dtb_cmp_vs_stock=PASS"
  echo "bootconfig_cmp=PASS"
  echo "vendor_ramdisk_cmp=PASS"
  echo "pure_size=$(stat -c %s "$PURE")"
  echo "avb_size=$(stat -c %s "$AVB")"
  echo "module_count=$(find "$WORK/verify_ramdisk/lib/modules" -maxdepth 1 -type f -name "*.ko" | wc -l)"
  echo "expected_module_count=$EXPECTED_MODULES"
  echo "modules_load_lines=$(wc -l < "$WORK/verify_ramdisk/lib/modules/modules.load")"
  echo "modules_dep_lines=$(wc -l < "$WORK/verify_ramdisk/lib/modules/modules.dep")"
  echo "modules_load_first_line=$(head -n1 "$WORK/verify_ramdisk/lib/modules/modules.load")"
  echo "modules_load_dumper_count=$(grep -cx "k90_boot_dumper.ko" "$WORK/verify_ramdisk/lib/modules/modules.load")"
  echo "dumper_present=$(test -e "$WORK/verify_ramdisk/lib/modules/k90_boot_dumper.ko" && echo yes || echo no)"
  if [ "$INCLUDE_DUMPER" -eq 1 ]; then
    echo "dumper_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/k90_boot_dumper.ko" | cut -d" " -f1)"
  fi
  echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_ramdisk/lib/modules/modules.load" "$WORK/verify_ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
  echo "fstab_vendor_dlkm_lines:"
  grep -E '^vendor_dlkm[[:space:]]+/vendor_dlkm' "$WORK/verify_ramdisk/first_stage_ramdisk/fstab.qcom" | sed 's/^/  /'
  echo "fstab_vendor_dlkm_avb_count=$(grep -E '^vendor_dlkm[[:space:]]+/vendor_dlkm' "$WORK/verify_ramdisk/first_stage_ramdisk/fstab.qcom" | grep -c 'avb=vbmeta' || true)"
  echo "msm_drm_crm_get_device_undef=$(readelf -sW "$WORK/verify_ramdisk/lib/modules/msm_drm.ko" | grep -c 'UND crm_get_device' || true)"
  echo "msm_drm_modinfo_depends=$(readelf -p .modinfo "$WORK/verify_ramdisk/lib/modules/msm_drm.ko" | grep -o 'depends=.*' | head -n1)"
  echo "crm_v2_probe_log_strings=$(strings "$WORK/verify_ramdisk/lib/modules/crm-v2.ko" | grep -c 'crm_probe: enter' || true)"
  echo "crm_v2_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/crm-v2.ko" | cut -d" " -f1)"
  echo "msm_drm_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/msm_drm.ko" | cut -d" " -f1)"
  echo "eud_modinfo=$(readelf -p .modinfo "$WORK/verify_ramdisk/lib/modules/eud.ko" | grep -E 'alias=of:N\*T\*Cqcom,msm-eud|depends=' | tr '\n' ' ')"
  echo "eud_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/eud.ko" | cut -d" " -f1)"
  echo "dwc3_sha256=$(sha256sum "$WORK/verify_ramdisk/lib/modules/dwc3-msm.ko" | cut -d" " -f1)"
  python3 - "$WORK/verify_ramdisk/lib/modules/modules.load" "$WORK/verify_ramdisk/lib/modules/modules.load.recovery" <<"PYE"
import sys
for p in sys.argv[1:]:
    lines = [l.strip() for l in open(p) if l.strip()]
    assert lines.count("eud.ko") == 1 and lines.count("dwc3-msm.ko") == 1
    assert lines.index("eud.ko") < lines.index("dwc3-msm.ko"), p
print("eud_before_dwc3=PASS")
PYE
  echo "new_modules:"
  for m in eud nvmem_qfprom smp2p smp2p_sleepstate pinctrl-spmi-gpio pinctrl-spmi-mpp i2c-msm-geni spi-msm-geni msm_gpi qcom_spss qseecom_proxy qcom-vadc-common qcom-spmi-adc5-gen3 qcom-spmi-temp-alarm si_core_module mem_object smcinvoke_dlkm qce50_dlkm qcedev-mod_dlkm qcrypto-msm_dlkm tz_log_dlkm tmecom-intf_dlkm hdcp_qseecom_dlkm qrng_dlkm smmu_proxy_dlkm sps_drv; do
    test -e "$WORK/verify_ramdisk/lib/modules/$m.ko" && echo "  $m.ko=present" || echo "  $m.ko=MISSING"
    grep -qx "$m.ko" "$WORK/verify_ramdisk/lib/modules/modules.load" && echo "  $m.ko=listed" || echo "  $m.ko=NOT_LISTED"
  done
  echo "smcinvoke_modalias=$(strings "$WORK/verify_ramdisk/lib/modules/smcinvoke_dlkm.ko" | grep '^alias=of:' | tr '\n' ' ')"
  echo "smcinvoke_modalias_expected=of:N*T*Cqcom,smcinvoke"
  echo "closure:"
  python3 - "$EVID/summary.json" <<"PY2"
import json, sys
j = json.load(open(sys.argv[1]))
print("counts=%s" % j.get("module_counts", {}))
print("UNRESOLVED=%s CRC_MISMATCH=%s BAD_VERMAGIC=%s UNDEF_NO_VERSION=%s DUPLICATE_EXPORTS=%s" % (j.get("unresolved_count"), j.get("crc_mismatch_count"), len(j.get("bad_vermagic", [])), j.get("undef_without_version_count", "?"), j.get("duplicate_exports_count")))
PY2
  echo "cmdline_ramoops=$(grep -o 'ramoops[^ ]*' "$EVID/vendor_boot_mkbootimg.txt" | tr "\n" " ")"
  if [ "$INCLUDE_DUMPER" -eq 1 ]; then
    echo "cmdline_dumper_delay=$(grep -o 'k90_boot_dumper.delay_sec=[0-9]*' "$EVID/vendor_boot_mkbootimg.txt" | head -n1)"
  else
    echo "cmdline_dumper_param_present=$(grep -c 'k90_boot_dumper' "$EVID/vendor_boot_mkbootimg.txt" || true)"
  fi
  echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
  echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
} > "$EVID/phase2c_validation.txt"

strings "$WORK/verify_ramdisk/lib/modules/smcinvoke_dlkm.ko" > "$EVID/smcinvoke_strings.txt"
if ! grep -Fq 'alias=of:N*T*Cqcom,smcinvoke' "$EVID/smcinvoke_strings.txt"; then
  echo "smcinvoke modalias missing expected of:N*T*Cqcom,smcinvoke" >&2
  exit 1
fi
test "$(grep -E '^vendor_dlkm[[:space:]]+/vendor_dlkm' "$WORK/verify_ramdisk/first_stage_ramdisk/fstab.qcom" | grep -c 'avb=vbmeta' || true)" -eq 0
test "$(readelf -sW "$WORK/verify_ramdisk/lib/modules/msm_drm.ko" | grep -c 'UND crm_get_device' || true)" -ge 1
readelf -p .modinfo "$WORK/verify_ramdisk/lib/modules/msm_drm.ko" > "$EVID/msm_drm_modinfo.txt"
grep -F 'crm-v2' "$EVID/msm_drm_modinfo.txt" > /dev/null
strings "$WORK/verify_ramdisk/lib/modules/crm-v2.ko" > "$EVID/crm_v2_strings.txt"
grep -F 'crm_probe: enter' "$EVID/crm_v2_strings.txt" > /dev/null
strings "$WORK/verify_ramdisk/lib/modules/eud.ko" > "$EVID/eud_strings.txt"
grep -F 'alias=of:N*T*Cqcom,msm-eud' "$EVID/eud_strings.txt" > /dev/null
grep -F 'alias=of:N*T*Cqcom,msm-eudC*' "$EVID/eud_strings.txt" > /dev/null
readelf -p .modinfo "$WORK/verify_ramdisk/lib/modules/eud.ko" > "$EVID/eud_modinfo.txt"
grep -F 'alias=of:N*T*Cqcom,msm-eud' "$EVID/eud_modinfo.txt" > /dev/null

echo "[9/9] record hashes"
(cd "$OUT" && sha256sum "$(basename "$PURE")" "$(basename "$AVB")") > "$EVID/images_phase2c.sha256"
stat -c "%s %n" "$PURE" "$AVB" > "$EVID/sizes_phase2c.txt"
(cd "$OUT" && { sha256sum "$OLD_AVB"; sha256sum "$(basename "$AVB")"; }) > "$EVID/old_vs_new.sha256"
cat "$EVID/images_phase2c.sha256"
cat "$EVID/phase2c_validation.txt"
echo "PHASE2C_PACKAGE_$VARIANT=PASS"
