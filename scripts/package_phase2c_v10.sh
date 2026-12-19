#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v10 offline repack.  Starts from the v9 vendor_boot payload and
# restores two stock vendor_dlkm modules (debugcc-sun.ko and
# qti-ocp-notifier.ko) that v9 omitted.  This restores the gpucc/gx_clkctl/
# rpmh-regulator sync_state consumers, removing the pre-sync proxy votes.
# No device access; v9 and earlier images are never modified.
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
V9_ROOT="$OUT/phase2c_v9"
V10_ROOT="$OUT/phase2c_v10"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"

NEW_KGSL="$BIN/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko"
NEW_TZ="$BIN/soc-repo/sun_perf/drivers/devfreq/governor_msm_adreno_tz/governor_msm_adreno_tz.ko"
NEW_GBW="$BIN/soc-repo/sun_perf/drivers/devfreq/governor_gpubw_mon/governor_gpubw_mon.ko"
NEW_DEBUGCC="$BIN/soc-repo/sun_perf/drivers/clk/qcom/debugcc-sun/debugcc-sun.ko"
NEW_OCP="$BIN/soc-repo/sun_perf/drivers/regulator/qti-ocp-notifier/qti-ocp-notifier.ko"

normal_avb="$OUT/vendor_boot_618_phase2c_v10_avb.img"
capture_avb="$OUT/vendor_boot_618_phase2c_v10_capture_avb.img"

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

for f in "$STOCK_VENDOR_BOOT" "$NEW_DEBUGCC" "$NEW_OCP" \
         "$V9_ROOT/normal/work/ramdisk/lib/modules/msm_kgsl.ko" \
         "$V9_ROOT/capture/work/ramdisk/lib/modules/msm_kgsl.ko" \
         "$V9_ROOT/normal/work/bootconfig_v9" \
         "$V9_ROOT/capture/work/bootconfig_v9" \
         "$V7_ROOT/_stock_vendor/dtb"; do
  test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done

# v9 and v7 deliverables must not change.
sha_expect "$OUT/vendor_boot_618_phase2c_v9_avb.img" cee19ccc9dc5064e3444fc67faf11ba6b1a397d39097a287164542b0a40daa39
sha_expect "$OUT/vendor_boot_618_phase2c_v9_capture_avb.img" 2464cc701a74b0e3cf5466a7df73f84c868065c837e7f36b6f9806201b658feb
sha_expect "$OUT/vendor_boot_618_phase2c_v7_avb.img" eb76c88341449a8dcc2389a4ee91ec2a59fc396e193645a101b588760d95380f
sha_expect "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" 03c9ecafa25669675653e0bc430ab81bc6620d4ef82451645765eda0deb4624a
sha_expect "$DLKM_OUT" a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb

mkdir -p "$V10_ROOT/evidence/modules"
cp "$NEW_DEBUGCC" "$V10_ROOT/evidence/modules/debugcc-sun.ko"
cp "$NEW_OCP" "$V10_ROOT/evidence/modules/qti-ocp-notifier.ko"
sha256sum "$V10_ROOT/evidence/modules/"*.ko > "$V10_ROOT/evidence/modules.sha256"

for variant in normal capture; do
  if [ "$variant" = normal ]; then
    EXPECTED=187
    INCLUDE_DUMPER=0
    FINAL_AVB="$normal_avb"
    BASE_CMDLINE_V10="$BASE_CMDLINE"
  else
    EXPECTED=188
    INCLUDE_DUMPER=1
    FINAL_AVB="$capture_avb"
    BASE_CMDLINE_V10="$BASE_CMDLINE k90_boot_dumper.delay_sec=95"
  fi

  VROOT="$V10_ROOT/$variant"
  WORK="$VROOT/work"
  EVID="$VROOT/evidence"
  rm -rf "$VROOT"
  mkdir -p "$WORK/ramdisk" "$EVID/build"
  cp -a "$V9_ROOT/$variant/work/ramdisk/." "$WORK/ramdisk/"
  chmod -R u+rwX "$WORK/ramdisk"

  sha_expect "$WORK/ramdisk/lib/modules/msm_kgsl.ko" c04dcfc4f0a624761fdc3949bbe225ad52c2895f6c34f78f30b658fb8b596055
  sha_expect "$WORK/ramdisk/lib/modules/governor_msm_adreno_tz.ko" 90b89d271b93cf101c139e300c28cd72f9af15d1607809e54bef2a9048124e7f
  sha_expect "$WORK/ramdisk/lib/modules/governor_gpubw_mon.ko" cab48326cac668cca3b97b8855576bf1238f561cbf081b1bd9a8277452976a8d

  echo "[1/5] $variant: install debugcc-sun and qti-ocp-notifier"
  cp "$NEW_DEBUGCC" "$WORK/ramdisk/lib/modules/debugcc-sun.ko"
  cp "$NEW_OCP" "$WORK/ramdisk/lib/modules/qti-ocp-notifier.ko"
  chmod 644 "$WORK/ramdisk/lib/modules/"*.ko

  python3 - "$V9_ROOT/$variant/work/ramdisk/lib/modules" \
    "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/lib/modules" \
    "$EXPECTED" "$INCLUDE_DUMPER" "$EVID/metadata_v10.txt" <<'PY'
import os, sys
v9dir, moddir, ramdir, expected, include_dumper, report = sys.argv[1:7]
expected = int(expected); include_dumper = int(include_dumper)

load = [l.strip() for l in open(os.path.join(v9dir, 'modules.load')) if l.strip()]
for anchor in ('msm_kgsl.ko', 'governor_msm_adreno_tz.ko', 'governor_gpubw_mon.ko'):
    assert anchor in load, anchor + ' missing from v9 modules.load'
for n in ('debugcc-sun.ko', 'qti-ocp-notifier.ko'):
    assert n not in load, n + ' unexpectedly already present'
idx = load.index('governor_msm_adreno_tz.ko')
load = load[:idx] + ['debugcc-sun.ko', 'qti-ocp-notifier.ko'] + load[idx:]
assert len(load) == expected, (len(load), expected)
assert load.count('msm_kgsl.ko') == 1
assert load.index('governor_msm_adreno_tz.ko') < load.index('governor_gpubw_mon.ko') < load.index('msm_kgsl.ko')
assert load.index('debugcc-sun.ko') < load.index('msm_kgsl.ko')
assert load.index('qti-ocp-notifier.ko') < load.index('msm_kgsl.ko')
assert load.index('debugcc-sun.ko') > load.index('clk-qcom.ko')
assert load.index('debugcc-sun.ko') > load.index('clk-dummy.ko')
assert load.index('qti-ocp-notifier.ko') > load.index('qcom_ipc_logging.ko')
assert load.count('eud.ko') == 1 and load.count('dwc3-msm.ko') == 1
assert load.index('eud.ko') < load.index('dwc3-msm.ko')
if include_dumper:
    assert load[0] == 'k90_boot_dumper.ko', load[0]
else:
    assert 'k90_boot_dumper.ko' not in load
assert 'qcom_q6v5_pas.ko' not in load and 'goodix_core.ko' not in load

dep = [l.rstrip('\n') for l in open(os.path.join(v9dir, 'modules.dep')) if l.strip()]
assert not any('debugcc-sun.ko:' in l or 'qti-ocp-notifier.ko:' in l for l in dep)
gov_line = [l for l in dep if l.startswith('/lib/modules/governor_msm_adreno_tz.ko:')]
assert len(gov_line) == 1
insert_at = dep.index(gov_line[0])
dep[insert_at:insert_at] = [
    '/lib/modules/debugcc-sun.ko: /lib/modules/clk-dummy.ko /lib/modules/clk-qcom.ko',
    '/lib/modules/qti-ocp-notifier.ko: /lib/modules/qcom_ipc_logging.ko',
]
assert len(dep) == expected, (len(dep), expected)
dep_map = {}
for line in dep:
    lhs, rhs = line.split(':', 1)
    name = os.path.basename(lhs)
    assert name not in dep_map
    dep_map[name] = [os.path.basename(x) for x in rhs.split()]
    for d in dep_map[name]:
        assert os.path.exists(os.path.join(v9dir, d)), (name, d)
assert set(dep_map) == set(load) and len(dep_map) == expected

alias = open(os.path.join(v9dir, 'modules.alias')).read()
softdep = open(os.path.join(v9dir, 'modules.softdep')).read()
assert 'debugcc-sun' not in alias and 'qti_ocp_notifier' not in alias
assert 'debugcc-sun' not in softdep and 'qti-ocp-notifier' not in softdep
alias = alias.rstrip('\n') + '\n' + '\n'.join([
    'alias of:N*T*Cqcom,regulator-ocp-notifier qti_ocp_notifier',
    'alias of:N*T*Cqcom,regulator-ocp-notifierC* qti_ocp_notifier',
]) + '\n'

for d in (moddir, ramdir):
    open(os.path.join(d, 'modules.load'), 'w').write('\n'.join(load) + '\n')
    open(os.path.join(d, 'modules.load.recovery'), 'w').write('\n'.join(load) + '\n')
    open(os.path.join(d, 'modules.dep'), 'w').write('\n'.join(dep) + '\n')
    open(os.path.join(d, 'modules.alias'), 'w').write(alias)
    open(os.path.join(d, 'modules.softdep'), 'w').write(softdep)
with open(report, 'w') as f:
    f.write('expected=%d load=%d dep=%d\n' % (expected, len(load), len(dep)))
    f.write('inserted_before_governors=debugcc-sun.ko,qti-ocp-notifier.ko\n')
    f.write('debugcc_depends=clk-dummy.ko,clk-qcom.ko\n')
    f.write('qti_ocp_depends=qcom_ipc_logging.ko\n')
    f.write('eud_before_dwc3=PASS\n')
    f.write('first_line=%s\n' % load[0])
    f.write('modules_load_recovery_matches=PASS\n')
print('metadata: expected=%d load=%d dep=%d debugcc/qti inserted before governors' % (expected, len(load), len(dep)))
PY

  echo "[2/5] $variant: pack ramdisk and vendor_boot"
  chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
  chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
  (
    cd "$WORK/ramdisk"
    find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v10.cpio"
  ) > "$EVID/cpio_pack.log" 2>&1
  lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v10.cpio" "$WORK/vendor_ramdisk_phase2c_v10.lz4"
  lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v10.lz4" "$WORK/vendor_ramdisk_phase2c_v10.roundtrip.cpio"
  cmp "$WORK/vendor_ramdisk_phase2c_v10.cpio" "$WORK/vendor_ramdisk_phase2c_v10.roundtrip.cpio"

  cp "$V9_ROOT/$variant/work/bootconfig_v9" "$WORK/bootconfig_v10"
  "$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v10.img" --header_version 4 \
    --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
    --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
    --dtb_offset 0x0000000001f00000 \
    --vendor_cmdline "$BASE_CMDLINE_V10" --board "" \
    --dtb "$V7_ROOT/_stock_vendor/dtb" --vendor_bootconfig "$WORK/bootconfig_v10" \
    --ramdisk_type 1 --ramdisk_name "" \
    --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v10.lz4" > "$EVID/mkbootimg_phase2c.log" 2>&1

  unpack_image "$WORK/vendor_boot_618_phase2c_v10.img" "$WORK/verify_vendor"
  "$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v10.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg.txt" 2>&1
  cmp "$V7_ROOT/_stock_vendor/dtb" "$WORK/verify_vendor/dtb"
  cmp "$WORK/bootconfig_v10" "$WORK/verify_vendor/bootconfig"
  cmp "$WORK/vendor_ramdisk_phase2c_v10.lz4" "$WORK/verify_vendor/vendor_ramdisk00"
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

  echo "[3/5] $variant: verify fstab/bootconfig/DTB identical to v9"
  cmp "$V9_ROOT/$variant/work/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom"
  cmp "$V9_ROOT/$variant/work/bootconfig_v9" "$WORK/verify_vendor/bootconfig"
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
    echo "governor_tz_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/governor_msm_adreno_tz.ko" | awk '{print $1}')"
    echo "governor_gpubw_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/governor_gpubw_mon.ko" | awk '{print $1}')"
    echo "debugcc_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/debugcc-sun.ko" | awk '{print $1}')"
    echo "qti_ocp_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/qti-ocp-notifier.ko" | awk '{print $1}')"
    echo "qcom_q6v5_pas_present=$(test -e "$WORK/verify_vendor/ramdisk/lib/modules/qcom_q6v5_pas.ko" && echo yes || echo no)"
    echo "goodix_core_present=$(test -e "$WORK/verify_vendor/ramdisk/lib/modules/goodix_core.ko" && echo yes || echo no)"
    echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
    echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
    echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
    echo "dtb_cmp_vs_stock=PASS"
    echo "fstab_cmp_vs_v9=PASS"
    echo "bootconfig_cmp_vs_v9=PASS"
    echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
    echo "governor_before_kgsl=$(python3 - "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" <<'PY'
import sys
l=[x.strip() for x in open(sys.argv[1]) if x.strip()]
print('PASS' if l.index('governor_msm_adreno_tz.ko') < l.index('msm_kgsl.ko') and l.index('governor_gpubw_mon.ko') < l.index('msm_kgsl.ko') else 'FAIL')
PY
)"
    echo "eud_before_dwc3=$(python3 - "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" <<'PY'
import sys
l=[x.strip() for x in open(sys.argv[1]) if x.strip()]
print('PASS' if l.index('eud.ko') < l.index('dwc3-msm.ko') else 'FAIL')
PY
)"
    echo "debugcc_qti_before_kgsl=$(python3 - "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" <<'PY'
import sys
l=[x.strip() for x in open(sys.argv[1]) if x.strip()]
print('PASS' if l.index('debugcc-sun.ko') < l.index('msm_kgsl.ko') and l.index('qti-ocp-notifier.ko') < l.index('msm_kgsl.ko') else 'FAIL')
PY
)"
    echo "qti_ocp_alias_count=$(grep -c 'qti_ocp_notifier' "$WORK/verify_vendor/ramdisk/lib/modules/modules.alias" || true)"
    echo "cmdline_ramoops=$(grep -o 'ramoops[^ ]*' "$EVID/vendor_boot_mkbootimg.txt" | tr '\n' ' ' || true)"
    if [ "$INCLUDE_DUMPER" -eq 1 ]; then
      echo "cmdline_dumper_delay=$(grep -o 'k90_boot_dumper.delay_sec=[0-9]*' "$EVID/vendor_boot_mkbootimg.txt" 2>/dev/null | head -n1 || true)"
    fi
    cat "$EVID/metadata_v10.txt"
  } > "$EVID/phase2c_validation.txt"

  echo "[4/5] $variant: add 96MiB AVB NONE footer and verify"
  cp "$WORK/vendor_boot_618_phase2c_v10.img" "$FINAL_AVB"
  "$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
    --partition_size "$PART_SIZE" --partition_name vendor_boot \
    --algorithm NONE --hash_algorithm sha256 \
    --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
    > "$EVID/build/avbtool.log" 2>&1
  test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
  cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v10.img")" "$WORK/vendor_boot_618_phase2c_v10.img" "$FINAL_AVB"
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

  echo "[5/5] $variant: record hashes"
  {
    echo "variant=$variant"
    echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
    echo "avb_size=$(stat -c %s "$FINAL_AVB")"
    echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v10.img" | awk '{print $1}')"
    echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v10.img")"
  } > "$EVID/image_v10.txt"
  cp "$WORK/vendor_boot_618_phase2c_v10.img" "$VROOT/vendor_boot_618_phase2c_v10.img"
done

(cd "$OUT" && sha256sum "$(basename "$normal_avb")" "$(basename "$capture_avb")" "$(basename "$DLKM_OUT")") > "$V10_ROOT/evidence/images.sha256"
stat -c '%s %n' "$normal_avb" "$capture_avb" "$DLKM_OUT" > "$V10_ROOT/evidence/sizes.txt"
chmod 755 "$V10_ROOT" "$V10_ROOT/evidence" "$V10_ROOT/normal" "$V10_ROOT/capture"
chmod 644 "$normal_avb" "$capture_avb" "$DLKM_OUT"
cat "$V10_ROOT/evidence/images.sha256"
cat "$V10_ROOT/evidence/sizes.txt"
echo "PHASE2C_V10_PACKAGE=PASS"
