#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v12 offline final verification.  Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v12/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$ROOT/rom/tools/erofs-tools-bin/dump.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
NEW_KGSL_SHA=7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad
NEW_SDAM_SHA=d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817
V12_NORMAL_SHA=521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0
V12_CAPTURE_SHA=3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5
V11_NORMAL_SHA=9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a
V11_CAPTURE_SHA=329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
PATCH_SHA=16e5978c79a4a8ff3e118dddef42c1eeab64661d8d0c66731f94d58ffa096f35
TMP="$E/final_verification_phase2c_v12.txt"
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
  echo "Phase 2C-v12 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## 0. build, source and patch preconditions"
  grep -F 'Build completed successfully' "$OUT/phase2c_v12_build.log" > /dev/null
  sha_expect "$BIN/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko" "$NEW_KGSL_SHA"
  sha_expect "phase2c_v12_fix.patch" "$PATCH_SHA"
  grep -F 'V12_KGSL_START_CALL=PASS' "$E/kgsl_v12_call_verify.txt" > /dev/null
  grep -F 'MSM_KGSL_MODINFO_IDENTICAL=PASS' "$E/kgsl_v12_call_verify.txt" > /dev/null
  grep -F 'MSM_KGSL_UNDEFINED_SYMBOLS_IDENTICAL=PASS' "$E/kgsl_v12_call_verify.txt" > /dev/null
  grep -F 'PATCH_APPLY=PASS' "$E/patch_apply_check.txt" > /dev/null
  test -s "gmu_cm3_fault_v11_disasm.txt"
  test -s "$E/gmu_fault_v11/gmu_fault_summary.json"
  echo "BUILD_SOURCE_PATCH_PRECONDITIONS=PASS"
  echo
  echo "## 1. deliverable images"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v12_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  stat -c '%s %n' \
    "$OUT/vendor_boot_618_phase2c_v12_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_avb.img" "$V12_NORMAL_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" "$V12_CAPTURE_SHA"
  sha_expect "$OUT/vendor_dlkm_618_v7.img" "$DLKM_SHA"
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v12_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_dlkm_618_v7.img")" -eq 270336
  echo "IMAGE_SHA_AND_SIZE_ASSERTIONS=PASS"
  echo
  echo "## 2. every v11 and earlier image preserved"
  ( cd "$OUT" && sha256sum -c "$ROOT/$E/prior_images.sha256" )
  echo "PRIOR_IMAGES_PRESERVED=PASS"
  echo
  echo "## 3. AVB verify_image (v12 normal/capture)"
  rm -rf /tmp/phase2c_v12_avb_verify
  for pair in \
    "normal:$OUT/vendor_boot_618_phase2c_v12_avb.img" \
    "capture:$OUT/vendor_boot_618_phase2c_v12_capture_avb.img"; do
    name=${pair%%:*}
    image=${pair#*:}
    mkdir -p "/tmp/phase2c_v12_avb_verify/$name"
    cp "$image" "/tmp/phase2c_v12_avb_verify/$name/vendor_boot.img"
    cmp "$image" "/tmp/phase2c_v12_avb_verify/$name/vendor_boot.img"
    echo "-- $name --"
    "$AVBTOOL" verify_image --image "/tmp/phase2c_v12_avb_verify/$name/vendor_boot.img"
  done
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_avb.img" "$V11_NORMAL_SHA"
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" "$V11_CAPTURE_SHA"
  echo "AVB_VERIFY_V12=PASS"
  echo
  echo "## 4. unpack final vendor_boot images and references"
  rm -rf /tmp/phase2c_v12_verify
  mkdir -p /tmp/phase2c_v12_verify
  unpack_vendor "$STOCK" /tmp/phase2c_v12_verify/stock
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v11_avb.img" /tmp/phase2c_v12_verify/v11_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" /tmp/phase2c_v12_verify/v11_capture
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v12_avb.img" /tmp/phase2c_v12_verify/v12_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v12_capture_avb.img" /tmp/phase2c_v12_verify/v12_capture
  echo "unpack=stock,v11_normal,v11_capture,v12_normal,v12_capture"
  echo
  echo "## 5. DTB byte-for-byte vs stock"
  for v in normal capture; do
    cmp "/tmp/phase2c_v12_verify/stock/dtb" "/tmp/phase2c_v12_verify/v12_$v/dtb"
    echo "v12_$v DTB == stock DTB (cmp PASS)"
  done
  echo "DTB_CMP_STOCK=PASS"
  echo
  echo "## 6. fstab and bootconfig vs v11"
  for v in normal capture; do
    cmp "/tmp/phase2c_v12_verify/v11_$v/ramdisk/first_stage_ramdisk/fstab.qcom" \
        "/tmp/phase2c_v12_verify/v12_$v/ramdisk/first_stage_ramdisk/fstab.qcom"
    cmp "/tmp/phase2c_v12_verify/v11_$v/bootconfig" "/tmp/phase2c_v12_verify/v12_$v/bootconfig"
    echo "v12_$v fstab.qcom == v11 fstab.qcom; bootconfig == v11 bootconfig"
    test "$(wc -l < "/tmp/phase2c_v12_verify/v12_$v/bootconfig")" -eq 7
    test "$(tail -n1 "/tmp/phase2c_v12_verify/v12_$v/bootconfig")" = "androidboot.selinux=permissive"
  done
  echo "FSTAB_AND_BOOTCONFIG_V12_EQUALS_V11=PASS"
  echo
  echo "## 7. v12 module set, metadata and exact delta vs v11"
  python3 - <<'PY'
import os, hashlib
base='/tmp/phase2c_v12_verify'
new_kgsl='7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad'
old_kgsl='c04dcfc4f0a624761fdc3949bbe225ad52c2895f6c34f78f30b658fb8b596055'
critical={
  'nvmem_qcom-spmi-sdam.ko':'d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817',
  'debugcc-sun.ko':'7e42c14f55c098b7c96260c3249c80237bff0f4bb7abd1c33603aae0fae1fadb',
  'qti-ocp-notifier.ko':'a86c228969206f60a9f755ddf3c720ad5eb4662517b2100159974aabdea48fed',
  'governor_msm_adreno_tz.ko':'90b89d271b93cf101c139e300c28cd72f9af15d1607809e54bef2a9048124e7f',
  'governor_gpubw_mon.ko':'cab48326cac668cca3b97b8855576bf1238f561cbf081b1bd9a8277452976a8d',
}
def load_lines(p):
    return [l.strip() for l in open(p) if l.strip()]
def hashes(d):
    return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest()
            for f in os.listdir(d) if f.endswith('.ko')}
for var,expected in [('normal',187),('capture',188)]:
    m=f'{base}/v12_{var}/ramdisk/lib/modules'
    p=f'{base}/v11_{var}/ramdisk/lib/modules'
    h=hashes(m); hp=hashes(p)
    assert len(h)==expected, (var,len(h))
    assert set(h)==set(hp), (var,set(h)^set(hp))
    changed=sorted(k for k in h if h[k]!=hp[k])
    assert changed==['msm_kgsl.ko'], (var,changed)
    assert h['msm_kgsl.ko']==new_kgsl, h['msm_kgsl.ko']
    assert hp['msm_kgsl.ko']==old_kgsl, hp['msm_kgsl.ko']
    for k,v in critical.items():
        assert h[k]==v, (var,k,h[k])
    assert not os.path.exists(m+'/qcom_q6v5_pas.ko') and not os.path.exists(m+'/goodix_core.ko')
    for mf in ('modules.load','modules.load.recovery','modules.dep','modules.alias','modules.softdep'):
        assert open(os.path.join(m,mf),'rb').read()==open(os.path.join(p,mf),'rb').read(), (var,mf)
    load=load_lines(m+'/modules.load')
    assert len(load)==expected and len(set(load))==expected, (var,'load count')
    assert set(load)==set(h), (var,'load set')
    if var=='capture':
        assert load[0]=='k90_boot_dumper.ko' and 'k90_boot_dumper.ko' in h
    else:
        assert load[0]!='k90_boot_dumper.ko' and 'k90_boot_dumper.ko' not in h
    deps={}
    for line in load_lines(m+'/modules.dep'):
        lhs,rhs=line.split(':',1); name=os.path.basename(lhs)
        assert name not in deps, (var,'dup dep',name)
        deps[name]=[os.path.basename(x) for x in rhs.split()]
        assert name in h, (var,'dep lhs missing',name)
        for d in deps[name]:
            assert d in h, (var,'dep target missing',name,d)
    assert set(deps)==set(load) and len(deps)==expected, (var,'dep set')
    assert load_lines(m+'/modules.load.recovery')==load
    print(var, 'count', expected, 'changed', changed, 'kgsl', h['msm_kgsl.ko'], 'sdam', h['nvmem_qcom-spmi-sdam.ko'])
print('MODULES_187_188_DELTA_AND_METADATA=PASS')
PY
  grep -F 'cmdline_dumper_delay=k90_boot_dumper.delay_sec=95' \
    "$OUT/phase2c_v12/capture/evidence/phase2c_validation.txt" > /dev/null
  if grep -Fq 'delay_sec=95' "$OUT/phase2c_v12/normal/evidence/vendor_boot_mkbootimg.txt"; then
    echo 'normal image unexpectedly carries delay_sec=95' >&2
    exit 1
  fi
  echo "CAPTURE_DUMPER_DELAY_95=PASS"
  echo
  echo "## 8. vendor_dlkm v7 image unchanged"
  rm -rf /tmp/phase2c_v12_verify/vendor_dlkm
  "$FSCK" --extract=/tmp/phase2c_v12_verify/vendor_dlkm --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$E/vendor_dlkm_extract.log" 2>&1
  test ! -s "$E/vendor_dlkm_extract.log"
  echo "fsck_vendor_dlkm=PASS"
  python3 "$OUT/scripts/erofs_selinux_check.py" \
    --image "$OUT/vendor_dlkm_618_v7.img" --dump "$DUMP" \
    --expected-label u:object_r:vendor_file:s0 \
    /lib/modules/k90_dlkm_ready.ko /lib/modules/qcom_q6v5_pas.ko /lib/modules/goodix_core.ko \
    /lib/modules/modules.load /lib/modules/modules.dep /lib/modules/modules.alias /lib/modules/modules.softdep \
    | tee "$E/vendor_dlkm_selinux.txt"
  grep -Fq 'EROFS_SELINUX_XATTR=PASS' "$E/vendor_dlkm_selinux.txt"
  python3 - <<'PY'
import hashlib, os
root='/tmp/phase2c_v12_verify/vendor_dlkm/lib/modules'
expected={'k90_dlkm_ready.ko':'dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab',
 'qcom_q6v5_pas.ko':'c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41',
 'goodix_core.ko':'2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c'}
files=sorted(f for f in os.listdir(root) if f.endswith('.ko'))
assert files==sorted(expected), files
for f,h in expected.items():
    assert hashlib.sha256(open(os.path.join(root,f),'rb').read()).hexdigest()==h, f
print('VENDOR_DLKM_CONTENT=PASS')
PY
  echo
  echo "## 9. merged closure: 187 vendor_boot + 3 vendor_dlkm = 190 (capture 191)"
  cp "$OUT/phase2c_v11/evidence/phase1_v11_normal.tsv" "$E/phase1_v12_normal.tsv"
  cp "$OUT/phase2c_v11/evidence/phase1_v11_capture.tsv" "$E/phase1_v12_capture.tsv"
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
  for var in normal capture; do
    total=190; [ "$var" = capture ] && total=191
    rm -rf "$E/merged_closure_$var"
    mkdir -p "$E/merged_closure_$var"
    python3 "$OUT/scripts/phase2_module_closure.py" \
      --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v12_$var.tsv" \
      --phase2-tsv "$E/empty_phase2.tsv" --extra-tsv "$E/merged_extra.tsv" \
      --out "$E/merged_closure_$var" --gki-root "$GKI_ROOT" 2>&1 | tee "$E/merged_closure_$var.log"
    python3 - "$E/merged_closure_$var/evidence/summary.json" "$total" <<'PY'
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
    python3 - "$var" <<'PY'
import hashlib, os, sys
var=sys.argv[1]; base='/tmp/phase2c_v12_verify'
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs(f'{base}/v12_{var}/ramdisk/lib/modules')
dl=hs(f'{base}/vendor_dlkm/lib/modules')
merged=dict(payload); merged.update(dl)
rows=open(f'out_phase2_boot/phase2c_v12/evidence/merged_closure_{var}/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==merged, (var, set(closed)^set(merged), [k for k in closed if k in merged and closed[k]!=merged[k]])
print(var, 'merged_set', len(merged), '== vendor_boot + vendor_dlkm: PASS')
PY
  done
  echo "MERGED_CLOSURE_V12=PASS"
  echo
  echo "## 10. standalone closure: 187/188 vendor_boot modules"
  for var in normal capture; do
    total=187; [ "$var" = capture ] && total=188
    rm -rf "$E/standalone_closure_$var"
    mkdir -p "$E/standalone_closure_$var"
    python3 "$OUT/scripts/phase2_module_closure.py" \
      --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v12_$var.tsv" \
      --phase2-tsv "$E/empty_phase2.tsv" --extra-tsv "$E/standalone_extra.tsv" \
      --out "$E/standalone_closure_$var" --gki-root "$GKI_ROOT" 2>&1 | tee "$E/standalone_closure_$var.log"
    python3 - "$E/standalone_closure_$var/evidence/summary.json" "$total" <<'PY'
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
    python3 - "$var" <<'PY'
import hashlib, os, sys
var=sys.argv[1]; base='/tmp/phase2c_v12_verify'
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs(f'{base}/v12_{var}/ramdisk/lib/modules')
rows=open(f'out_phase2_boot/phase2c_v12/evidence/standalone_closure_{var}/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==payload, (var, set(closed)^set(payload))
print(var, 'standalone_set', len(payload), '== vendor_boot payload: PASS')
PY
  done
  echo "STANDALONE_CLOSURE_V12=PASS"
  echo
  echo "## 11. QEMU smoke (normal, 187 modules)"
  QEMU_RUN="$E/qemu_phase2c_v12_187.run.txt"
  set +e
  test_env/qemu_618/run_qemu_smoke.sh \
    --ko-dir /tmp/phase2c_v12_verify/v12_normal/ramdisk/lib/modules \
    --load-order /tmp/phase2c_v12_verify/v12_normal/ramdisk/lib/modules/modules.load \
    --timeout 120 --mem 512 --log "$E/qemu_phase2c_v12_187.log" 2>&1 | tee "$QEMU_RUN"
  qemu_rc=${PIPESTATUS[0]}
  set -e
  test "$qemu_rc" -eq 0
  grep -F 'Smoke completed : True' "$QEMU_RUN" > /dev/null
  grep -E 'Modules PASS[[:space:]]*: 187' "$QEMU_RUN" > /dev/null
  grep -E 'Modules FAIL[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -E 'Kernel findings[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -F 'VERDICT: PASS' "$QEMU_RUN" > /dev/null
  echo "QEMU_187_SMOKE=PASS"
  echo
  echo "## 12. preserved v11 SDAM targeted regression evidence (not rerun)"
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_avb.img" "$V11_NORMAL_SHA"
  sha_expect "$OUT/phase2c_v11/normal/work/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko" "$NEW_SDAM_SHA"
  grep -F 'QEMU_SDAM_SYNTHETIC_REGRESSION=PASS' "$OUT/phase2c_v11/evidence/final_verification_phase2c_v11.txt" > /dev/null
  grep -F '[SMOKE_DONE] pass=2 fail=0' "$OUT/phase2c_v11/evidence/qemu_sdam_synthetic/final_rerun.log" > /dev/null
  echo "SDAM_TARGETED_EVIDENCE_V11_UNCHANGED=PASS"
  echo
  echo "## 13. module metadata, source patch and build evidence"
  cat "$E/modinfo_v12.txt"
  echo
  cat "$E/kgsl_v12_call_verify.txt"
  echo
  sha256sum phase2c_v12_fix.patch gmu_cm3_fault_v11_disasm.txt \
    "$E/gmu_fault_v11/gmu_fault_summary.json" \
    "$E/modinfo_v12.txt" "$E/kgsl_v12_call_verify.txt"
  echo "PHASE2C_FINAL_VERIFICATION_V12=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v12.txt
chmod 644 final_verification_phase2c_v12.txt "$TMP"
echo "wrote $TMP and final_verification_phase2c_v12.txt"
