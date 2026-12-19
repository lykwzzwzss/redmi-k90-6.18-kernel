#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v12 live final verification.  Offline only; no device access.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
EXECROOT=/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64"
AVBTOOL=/home/kokomi/kernel_work/android17-6.18/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
E="$OUT/phase2c_v12_live/evidence"
LIVE_IMG="$OUT/vendor_boot_618_phase2c_v12_live_avb.img"
V12_IMG="$OUT/vendor_boot_618_phase2c_v12_avb.img"
V12_CAPTURE_IMG="$OUT/vendor_boot_618_phase2c_v12_capture_avb.img"
DLKM="$OUT/vendor_dlkm_618_v7.img"
NEW_MOD="$BIN/k90/stubs/k90_kmsg_ro/k90_kmsg_ro.ko"
NEW_MOD_SHA=03a5a51a350d7e5d495be18c9e1792dcb956fde704fe730071d2991b5ac973f3
LIVE_SHA=365f59e95d7278d5825bb2d0a55f35a2a012c936245e4e9248ace4303244d308
V12_NORMAL_SHA=521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0
V12_CAPTURE_SHA=3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
PATCH="phase2c_v12_live_kmsg_ro.patch"
PATCH_SHA=1d5797273103fee342350ce13f6c9be89467d656fe97e422651fc53be9153be8
WORKDIR=/tmp/phase2c_v12_live_verify
TMP="$E/final_verification_phase2c_v12_live.txt"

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
  echo "Phase 2C-v12 live final verification"
  echo "offline only: no device connection, no adb/fastboot, no flashing"
  echo
  echo "## 0. source, symbol, build and patch preconditions"
  grep -F 'Build completed successfully' "$OUT/phase2c_v12_live_build.log" > /dev/null
  grep -F 'PHASE2C_V12_LIVE_PACKAGE=PASS' "$OUT/phase2c_v12_live_package.log" > /dev/null
  sha_expect "$NEW_MOD" "$NEW_MOD_SHA"
  test "$(stat -c %s "$NEW_MOD")" -eq 16520
  sha_expect "$LIVE_IMG" "$LIVE_SHA"
  test "$(stat -c %s "$LIVE_IMG")" -eq 100663296
  sha_expect "$PATCH" "$PATCH_SHA"
  grep -F 'PATCH_APPLY=PASS' "$E/patch_apply_check.txt" > /dev/null
  grep -F 'PRIMARY_PATH_SYMBOLS_AVAILABLE=PASS' "$E/symbol_audit.txt" > /dev/null
  grep -F 'FALLBACK_REGISTER_CONSOLE_NEEDED=NO' "$E/symbol_audit.txt" > /dev/null
  grep -F 'license=GPL' "$E/k90_kmsg_ro_modinfo.txt" > /dev/null
  grep -F 'name=k90_kmsg_ro' "$E/k90_kmsg_ro_modinfo.txt" > /dev/null
  grep -F 'depends=' "$E/k90_kmsg_ro_modinfo.txt" > /dev/null
  if grep -Fq 'delay_sec=95' "$E/vendor_boot_mkbootimg.txt"; then
    echo 'live normal image unexpectedly carries delay_sec=95' >&2
    exit 1
  fi
  echo "SOURCE_SYMBOL_BUILD_PATCH_PRECONDITIONS=PASS"
  echo
  echo "## 1. v12 and all earlier images preserved"
  test "$(wc -l < "$E/prior_images.sha256")" -eq 25
  ( cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256" )
  echo "PRIOR_IMAGES_LIVE_PRESERVED=PASS"
  echo
  echo "## 2. AVB verify_image and info_image (live)"
  rm -rf /tmp/phase2c_v12_live_verify_avb
  mkdir -p /tmp/phase2c_v12_live_verify_avb
  cp "$LIVE_IMG" /tmp/phase2c_v12_live_verify_avb/vendor_boot.img
  cmp "$LIVE_IMG" /tmp/phase2c_v12_live_verify_avb/vendor_boot.img
  "$AVBTOOL" verify_image --image /tmp/phase2c_v12_live_verify_avb/vendor_boot.img
  "$AVBTOOL" info_image --image /tmp/phase2c_v12_live_verify_avb/vendor_boot.img > /tmp/phase2c_v12_live_verify_avb/avb.info.txt
  grep -Eq '^Algorithm:[[:space:]]+NONE$' /tmp/phase2c_v12_live_verify_avb/avb.info.txt
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' /tmp/phase2c_v12_live_verify_avb/avb.info.txt
  grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' /tmp/phase2c_v12_live_verify_avb/avb.info.txt
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" /tmp/phase2c_v12_live_verify_avb/avb.info.txt
  grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' /tmp/phase2c_v12_live_verify_avb/avb.info.txt
  sha_expect "$DLKM" "$DLKM_SHA"
  echo "AVB_VERIFY_LIVE=PASS"
  echo
  echo "## 3. unpack stock, v12 and live images; extract vendor_dlkm"
  rm -rf "$WORKDIR"
  mkdir -p "$WORKDIR"
  unpack_vendor "$STOCK" "$WORKDIR/stock"
  unpack_vendor "$V12_IMG" "$WORKDIR/v12"
  unpack_vendor "$LIVE_IMG" "$WORKDIR/live"
  mkdir -p "$WORKDIR/vendor_dlkm"
  "$FSCK" --extract="$WORKDIR/vendor_dlkm" --overwrite "$DLKM" > "$E/vendor_dlkm_extract_live.log" 2>&1
  test ! -s "$E/vendor_dlkm_extract_live.log"
  test "$(find "$WORKDIR/vendor_dlkm/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq 3
  echo "unpack=stock,v12,live,vendor_dlkm"
  echo
  echo "## 4. DTB/fstab/bootconfig checks"
  cmp "$WORKDIR/stock/dtb" "$WORKDIR/live/dtb"
  echo "live DTB == stock DTB"
  cmp "$WORKDIR/v12/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORKDIR/live/ramdisk/first_stage_ramdisk/fstab.qcom"
  echo "live fstab.qcom == v12 fstab.qcom"
  cmp "$WORKDIR/v12/bootconfig" "$WORKDIR/live/bootconfig"
  echo "live bootconfig == v12 bootconfig"
  test "$(wc -l < "$WORKDIR/live/bootconfig")" -eq 7
  test "$(tail -n1 "$WORKDIR/live/bootconfig")" = "androidboot.selinux=permissive"
  echo "FSTAB_BOOTCONFIG_DTB_LIVE=PASS"
  echo
  echo "## 5. exact module set and manifest delta vs v12"
  python3 - "$WORKDIR/v12/ramdisk/lib/modules" "$WORKDIR/live/ramdisk/lib/modules" "$NEW_MOD_SHA" <<'PY'
import hashlib, os, sys
old, new, newmod = sys.argv[1:4]
def load_lines(p):
    return [l.strip() for l in open(p) if l.strip()]
def hashes(d):
    return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest()
            for f in os.listdir(d) if f.endswith('.ko')}
a, b = hashes(old), hashes(new)
assert len(a) == 187 and len(b) == 188, (len(a), len(b))
assert set(b) - set(a) == {'k90_kmsg_ro.ko'}, set(b) - set(a)
assert not (set(a) - set(b))
assert all(a[n] == b[n] for n in a)
assert b['k90_kmsg_ro.ko'] == newmod
assert 'k90_boot_dumper.ko' not in b
oldload = load_lines(os.path.join(old, 'modules.load'))
newload = load_lines(os.path.join(new, 'modules.load'))
assert len(oldload) == 187 and len(newload) == 188
assert newload[0] == 'k90_kmsg_ro.ko'
assert newload[1:] == oldload
assert newload.count('k90_kmsg_ro.ko') == 1
assert load_lines(os.path.join(new, 'modules.load.recovery')) == newload
olddep = load_lines(os.path.join(old, 'modules.dep'))
newdep = load_lines(os.path.join(new, 'modules.dep'))
assert len(olddep) == 187 and len(newdep) == 188
assert newdep.count('/lib/modules/k90_kmsg_ro.ko:') == 1
assert [l for l in newdep if l != '/lib/modules/k90_kmsg_ro.ko:'] == olddep
assert set(os.path.basename(l.split(':',1)[0]) for l in newdep) == set(b)
for name in ('modules.alias', 'modules.softdep'):
    assert open(os.path.join(old, name),'rb').read() == open(os.path.join(new, name),'rb').read()
print('v12_modules=187 live_modules=188 added=k90_kmsg_ro.ko first_load_line=' + newload[0])
print('new_mod_sha256=' + b['k90_kmsg_ro.ko'])
print('MODULE_DELTA_AND_MANIFESTS_LIVE=PASS')
PY
  echo
  echo "## 6. standalone closure 188 and merged closure 191"
  cp "$OUT/phase2c_v12/evidence/phase1_v12_normal.tsv" "$E/phase1_v12_live.tsv"
  printf 'filename\ttarget\tartifact\n' > "$E/empty_phase2.tsv"
  cat > "$E/standalone_extra_live.tsv" <<'EOF'
debugcc-sun.ko	//soc-repo:sun_perf/drivers/clk/qcom/debugcc-sun	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/clk/qcom/debugcc-sun/debugcc-sun.ko
qti-ocp-notifier.ko	//soc-repo:sun_perf/drivers/regulator/qti-ocp-notifier	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/regulator/qti-ocp-notifier/qti-ocp-notifier.ko
msm_kgsl.ko	//kgsl:sun_perf_msm_kgsl	bazel-out/k8-fastbuild/bin/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko
governor_msm_adreno_tz.ko	//soc-repo:sun_perf/drivers/devfreq/governor_msm_adreno_tz	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_msm_adreno_tz/governor_msm_adreno_tz.ko
governor_gpubw_mon.ko	//soc-repo:sun_perf/drivers/devfreq/governor_gpubw_mon	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_gpubw_mon/governor_gpubw_mon.ko
k90_kmsg_ro.ko	//k90/stubs:k90_kmsg_ro	bazel-out/k8-fastbuild/bin/k90/stubs/k90_kmsg_ro/k90_kmsg_ro.ko
EOF
  cat > "$E/merged_extra_live.tsv" <<'EOF'
debugcc-sun.ko	//soc-repo:sun_perf/drivers/clk/qcom/debugcc-sun	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/clk/qcom/debugcc-sun/debugcc-sun.ko
qti-ocp-notifier.ko	//soc-repo:sun_perf/drivers/regulator/qti-ocp-notifier	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/regulator/qti-ocp-notifier/qti-ocp-notifier.ko
msm_kgsl.ko	//kgsl:sun_perf_msm_kgsl	bazel-out/k8-fastbuild/bin/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko
governor_msm_adreno_tz.ko	//soc-repo:sun_perf/drivers/devfreq/governor_msm_adreno_tz	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_msm_adreno_tz/governor_msm_adreno_tz.ko
governor_gpubw_mon.ko	//soc-repo:sun_perf/drivers/devfreq/governor_gpubw_mon	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/devfreq/governor_gpubw_mon/governor_gpubw_mon.ko
k90_kmsg_ro.ko	//k90/stubs:k90_kmsg_ro	bazel-out/k8-fastbuild/bin/k90/stubs/k90_kmsg_ro/k90_kmsg_ro.ko
k90_dlkm_ready.ko	//k90/stubs:k90_dlkm_ready	bazel-out/k8-fastbuild/bin/k90/stubs/k90_dlkm_ready/k90_dlkm_ready.ko
qcom_q6v5_pas.ko	//soc-repo:sun_perf/drivers/remoteproc/qcom_q6v5_pas	bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/remoteproc/qcom_q6v5_pas/qcom_q6v5_pas.ko
goodix_core.ko	//vendor/xiaomi/proprietary/touch/driver:sun_perf_goodix_core	bazel-out/k8-fastbuild/bin/vendor/xiaomi/proprietary/touch/driver/sun_perf_goodix_core/goodix_core.ko
EOF
  for kind in standalone merged; do
    if [ "$kind" = standalone ]; then total=188; extra="$E/standalone_extra_live.tsv"; else total=191; extra="$E/merged_extra_live.tsv"; fi
    outdir="$E/${kind}_closure_live"
    rm -rf "$outdir"
    mkdir -p "$outdir"
    python3 "$OUT/scripts/phase2_module_closure.py" \
      --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v12_live.tsv" \
      --phase2-tsv "$E/empty_phase2.tsv" --extra-tsv "$extra" \
      --out "$outdir" --gki-root "$GKI_ROOT" 2>&1 | tee "$E/${kind}_closure_live.log"
    python3 - "$outdir/evidence/summary.json" "$total" <<'PY'
import json, sys
j=json.load(open(sys.argv[1])); total=int(sys.argv[2])
assert j['module_counts']['total'] == total, j['module_counts']
assert len(j['load_order']) == total
assert j['unresolved_count'] == 0 and not j['unresolved']
assert j['crc_mismatch_count'] == 0 and not j['crc_mismatches']
assert not j['bad_vermagic']
assert j['undef_without_version_count'] == 0
assert j['duplicate_exports_count'] == 0
print('closure total', total, 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0')
PY
    python3 - "$kind" "$outdir/evidence/final_modules.tsv" <<'PY'
import hashlib, os, sys
kind, tsv = sys.argv[1:3]
base='/tmp/phase2c_v12_live_verify'
def hs(d):
    return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs(base+'/live/ramdisk/lib/modules')
if kind == 'merged':
    payload.update(hs(base+'/vendor_dlkm/lib/modules'))
rows=open(tsv).read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed == payload, (kind, set(closed)^set(payload), [k for k in closed if k in payload and closed[k]!=payload[k]])
print(kind, 'closure_set', len(payload), '== extracted payload: PASS')
PY
  done
  echo "STANDALONE_CLOSURE_LIVE_188=PASS"
  echo "MERGED_CLOSURE_LIVE_191=PASS"
  echo
  echo "## 7. QEMU 6.18 test with the live image's 188 modules"
  QEMU_RUN="$E/qemu_kmsg_live_run.txt"
  set +e
  bash "$OUT/scripts/run_qemu_kmsg_live.sh" \
    --ko-dir "$WORKDIR/live/ramdisk/lib/modules" \
    --load-order "$WORKDIR/live/ramdisk/lib/modules/modules.load" \
    --out-dir "$ROOT/$E/qemu" --expected-modules 188 --timeout 180 2>&1 | tee "$QEMU_RUN"
  qemu_rc=${PIPESTATUS[0]}
  set -e
  test "$qemu_rc" -eq 0
  grep -F 'Smoke completed : True' "$QEMU_RUN" > /dev/null
  grep -E 'Modules PASS[[:space:]]*: 188' "$QEMU_RUN" > /dev/null
  grep -E 'Modules FAIL[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -E 'Kernel findings[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -F 'VERDICT: PASS' "$QEMU_RUN" > /dev/null
  grep -F 'QEMU_KMSG_RO_LIVE_TEST=PASS' "$QEMU_RUN" > /dev/null
  grep -F '[K90_KMSG_UID] UID=2000 EUID=2000' "$E/qemu/qemu_kmsg_summary.txt" > /dev/null
  grep -E '^-r--r--r--[[:space:]].*/proc/k90_kmsg' "$E/qemu/qemu_kmsg_summary.txt" > /dev/null
  grep -F '[K90_KMSG_READ] PASS complete read as UID 2000' "$E/qemu/qemu_kmsg_summary.txt" > /dev/null
  grep -F '[K90_KMSG_UNLOAD] PASS /proc/k90_kmsg removed' "$E/qemu/qemu_kmsg_summary.txt" > /dev/null
  echo "QEMU_KMSG_RO_LIVE_TEST=PASS"
  echo
  echo "## 8. metadata, symbols and final hashes"
  cat "$E/k90_kmsg_ro_modinfo.txt"
  echo
  cat "$E/k90_kmsg_ro_undef_symbols.txt"
  echo
  grep -F 'PRIMARY_PATH_SYMBOLS_AVAILABLE=PASS' "$E/symbol_audit.txt"
  grep -F 'FALLBACK_REGISTER_CONSOLE_NEEDED=NO' "$E/symbol_audit.txt"
  sha256sum "$LIVE_IMG" "$DLKM" "$PATCH" "$E/k90_kmsg_ro.ko" "$E/qemu/qemu_kmsg_summary.txt"
  echo "PHASE2C_V12_LIVE_FINAL_VERIFICATION=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v12_live.txt
chmod 644 final_verification_phase2c_v12_live.txt "$TMP"
echo "wrote $TMP and final_verification_phase2c_v12_live.txt"
