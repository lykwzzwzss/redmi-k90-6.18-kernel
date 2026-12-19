#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v10 offline final verification. Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v10/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$ROOT/rom/tools/erofs-tools-bin/dump.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
TMP="$E/final_verification_phase2c_v10.txt"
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
  echo "Phase 2C-v10 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## 1. deliverable images"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v10_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v10_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  stat -c '%s %n' \
    "$OUT/vendor_boot_618_phase2c_v10_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v10_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v10_avb.img" 9539bbebd0cb8a2aa9eb8f8c3cb6dc23f834545795afde84cac361c10b5e436e
  sha_expect "$OUT/vendor_boot_618_phase2c_v10_capture_avb.img" 43dc91b8e39d36f21db44a6d84a3fe296d5fdb1f15d31c76990d84cbf998c119
  sha_expect "$OUT/vendor_dlkm_618_v7.img" a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v10_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v10_capture_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_dlkm_618_v7.img")" -eq 270336
  echo "IMAGE_SHA_AND_SIZE_ASSERTIONS=PASS"
  echo
  echo "## 2. v9/v8/v7/v6/v5 artifacts preserved"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v9_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v9_capture_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v8_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v8_capture_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v7_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v6_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v5_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v9_avb.img" cee19ccc9dc5064e3444fc67faf11ba6b1a397d39097a287164542b0a40daa39
  sha_expect "$OUT/vendor_boot_618_phase2c_v9_capture_avb.img" 2464cc701a74b0e3cf5466a7df73f84c868065c837e7f36b6f9806201b658feb
  sha_expect "$OUT/vendor_boot_618_phase2c_v8_avb.img" 29604578318593940db95fd99656c53dd43467a80179dfb9ffc9683a72bc4aa7
  sha_expect "$OUT/vendor_boot_618_phase2c_v8_capture_avb.img" fefd840e00cef9fbd3d6f9d374cd0f09944c40d772b4b0e1ac674ae382db100a
  sha_expect "$OUT/vendor_boot_618_phase2c_v7_avb.img" eb76c88341449a8dcc2389a4ee91ec2a59fc396e193645a101b588760d95380f
  sha_expect "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" 03c9ecafa25669675653e0bc430ab81bc6620d4ef82451645765eda0deb4624a
  sha_expect "$OUT/vendor_boot_618_phase2c_v6_avb.img" e5dc8c27805720bfd76ffc8bee0618749cb29ac0c1c278b3e6b51d061af3c734
  sha_expect "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" c8a77d2cc017817b6283e68b0d258f42586a7aeedd77f8131fa3d06cb5c96a96
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_avb.img" 056045e94465ea129f7558384b86b58ad397f618c0c29d04b84a0d099653cc0f
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" 49483f98201e1e12e95da47e520fd546cb0f56e8ea03c07c0d1062d11868ae04
  echo "V9_V8_V7_V6_V5_PRESERVED=PASS"
  echo
  echo "## 3. AVB verify_image (v10 normal/capture)"
  rm -rf /tmp/phase2c_v10_avb_verify
  for pair in \
    "normal:$OUT/vendor_boot_618_phase2c_v10_avb.img" \
    "capture:$OUT/vendor_boot_618_phase2c_v10_capture_avb.img"; do
    name=${pair%%:*}
    image=${pair#*:}
    mkdir -p "/tmp/phase2c_v10_avb_verify/$name"
    cp "$image" "/tmp/phase2c_v10_avb_verify/$name/vendor_boot.img"
    cmp "$image" "/tmp/phase2c_v10_avb_verify/$name/vendor_boot.img"
    echo "-- $name --"
    "$AVBTOOL" verify_image --image "/tmp/phase2c_v10_avb_verify/$name/vendor_boot.img"
  done
  echo
  echo "## 4. unpack final vendor_boot images and references"
  rm -rf /tmp/phase2c_v10_verify
  mkdir -p /tmp/phase2c_v10_verify
  unpack_vendor "$STOCK" /tmp/phase2c_v10_verify/stock
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v6_avb.img" /tmp/phase2c_v10_verify/v6_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" /tmp/phase2c_v10_verify/v6_capture
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v7_avb.img" /tmp/phase2c_v10_verify/v7_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" /tmp/phase2c_v10_verify/v7_capture
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v9_avb.img" /tmp/phase2c_v10_verify/v9_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v9_capture_avb.img" /tmp/phase2c_v10_verify/v9_capture
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v10_avb.img" /tmp/phase2c_v10_verify/v10_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v10_capture_avb.img" /tmp/phase2c_v10_verify/v10_capture
  echo "unpack=stock,v6_normal,v6_capture,v7_normal,v7_capture,v9_normal,v9_capture,v10_normal,v10_capture"
  echo
  echo "## 5. DTB byte-for-byte vs stock"
  for v in normal capture; do
    cmp "/tmp/phase2c_v10_verify/stock/dtb" "/tmp/phase2c_v10_verify/v10_$v/dtb"
    echo "v10_$v DTB == stock DTB (cmp PASS)"
  done
  echo "DTB_CMP_STOCK=PASS"
  echo
  echo "## 6. fstab and bootconfig vs v9"
  for v in normal capture; do
    cmp "/tmp/phase2c_v10_verify/v9_$v/ramdisk/first_stage_ramdisk/fstab.qcom" \
        "/tmp/phase2c_v10_verify/v10_$v/ramdisk/first_stage_ramdisk/fstab.qcom"
    cmp "/tmp/phase2c_v10_verify/v9_$v/bootconfig" "/tmp/phase2c_v10_verify/v10_$v/bootconfig"
    echo "v10_$v fstab.qcom == v9 fstab.qcom; bootconfig == v9 bootconfig"
    test "$(wc -l < "/tmp/phase2c_v10_verify/v10_$v/bootconfig")" -eq 7
    test "$(tail -n1 "/tmp/phase2c_v10_verify/v10_$v/bootconfig")" = "androidboot.selinux=permissive"
  done
  echo "FSTAB_AND_BOOTCONFIG_V10_EQUALS_V9=PASS"
  echo
  echo "## 7. v10 module set, metadata and exact delta vs v9"
  python3 - <<'PY'
import os, hashlib
base='/tmp/phase2c_v10_verify'
def load_lines(p):
    return [l.strip() for l in open(p) if l.strip()]
def hashes(d):
    out={}
    for f in os.listdir(d):
        if f.endswith('.ko'):
            out[f]=hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest()
    return out
new={'debugcc-sun.ko':'7e42c14f55c098b7c96260c3249c80237bff0f4bb7abd1c33603aae0fae1fadb',
     'qti-ocp-notifier.ko':'a86c228969206f60a9f755ddf3c720ad5eb4662517b2100159974aabdea48fed'}
for var,expected in [('normal',187),('capture',188)]:
    m=f'{base}/v10_{var}/ramdisk/lib/modules'
    p=f'{base}/v9_{var}/ramdisk/lib/modules'
    h=hashes(m); hp=hashes(p)
    assert len(h)==expected, (var,len(h))
    assert set(h)==set(hp)|set(new), (var,set(h)^set(hp))
    assert set(h)-set(hp)==set(new)
    for k in hp:
        assert h[k]==hp[k], (var,k,h[k],hp[k])
    for k in new:
        assert h[k]==new[k], (var,k,h[k])
    assert not os.path.exists(m+'/qcom_q6v5_pas.ko') and not os.path.exists(m+'/goodix_core.ko')
    load=load_lines(m+'/modules.load'); load9=load_lines(p+'/modules.load')
    expected_load=load9[:load9.index('governor_msm_adreno_tz.ko')]+['debugcc-sun.ko','qti-ocp-notifier.ko']+load9[load9.index('governor_msm_adreno_tz.ko'):]
    assert load==expected_load, (var,'load')
    assert len(load)==expected and set(load)==set(h), (var,'load set')
    assert load_lines(m+'/modules.load.recovery')==load
    assert load.count('msm_kgsl.ko')==1 and load.count('eud.ko')==1 and load.count('dwc3-msm.ko')==1
    assert load.index('governor_msm_adreno_tz.ko')<load.index('governor_gpubw_mon.ko')<load.index('msm_kgsl.ko')
    assert load.index('eud.ko')<load.index('dwc3-msm.ko')
    assert load.index('debugcc-sun.ko')<load.index('msm_kgsl.ko')
    assert load.index('qti-ocp-notifier.ko')<load.index('msm_kgsl.ko')
    assert load.index('debugcc-sun.ko')>load.index('clk-qcom.ko')
    assert load.index('debugcc-sun.ko')>load.index('clk-dummy.ko')
    assert load.index('qti-ocp-notifier.ko')>load.index('qcom_ipc_logging.ko')
    if var=='capture':
        assert load[0]=='k90_boot_dumper.ko' and 'k90_boot_dumper.ko' in h
    else:
        assert load[0]!='k90_boot_dumper.ko' and 'k90_boot_dumper.ko' not in h
    deps={}
    for line in load_lines(m+'/modules.dep'):
        lhs,rhs=line.split(':',1); name=os.path.basename(lhs)
        assert name not in deps
        deps[name]=[os.path.basename(x) for x in rhs.split()]
        assert name in h, (var,'dep lhs missing',name)
        for d in deps[name]:
            assert d in h, (var,'dep target missing',name,d)
    assert set(deps)==set(load) and len(deps)==expected, (var,'dep set')
    assert deps['debugcc-sun.ko']==['clk-dummy.ko','clk-qcom.ko'], deps['debugcc-sun.ko']
    assert deps['qti-ocp-notifier.ko']==['qcom_ipc_logging.ko'], deps['qti-ocp-notifier.ko']
    dep9={}
    for line in load_lines(p+'/modules.dep'):
        lhs,rhs=line.split(':',1); dep9[os.path.basename(lhs)]=[os.path.basename(x) for x in rhs.split()]
    for k,v in dep9.items():
        assert deps[k]==v, (var,'dep changed',k)
    alias=load_lines(m+'/modules.alias'); alias9=load_lines(p+'/modules.alias')
    extra=['alias of:N*T*Cqcom,regulator-ocp-notifier qti_ocp_notifier',
           'alias of:N*T*Cqcom,regulator-ocp-notifierC* qti_ocp_notifier']
    assert alias==alias9+extra, (var,'alias')
    assert load_lines(m+'/modules.softdep')==load_lines(p+'/modules.softdep')
    print(var, 'count', expected, 'new', sorted(new), 'dep_lines', len(deps))
print('MODULES_187_188_DELTA_AND_METADATA=PASS')
PY
  grep -F 'cmdline_dumper_delay=k90_boot_dumper.delay_sec=95' "$OUT/phase2c_v10/capture/evidence/phase2c_validation.txt" > /dev/null
  echo "CAPTURE_DUMPER_DELAY_95=PASS"
  echo
  echo "## 8. vendor_dlkm v7 image unchanged"
  rm -rf /tmp/phase2c_v10_verify/vendor_dlkm
  "$FSCK" --extract=/tmp/phase2c_v10_verify/vendor_dlkm --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$E/vendor_dlkm_extract.log" 2>&1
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
root='/tmp/phase2c_v10_verify/vendor_dlkm/lib/modules'
expected={'k90_dlkm_ready.ko':'dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab',
 'qcom_q6v5_pas.ko':'c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41',
 'goodix_core.ko':'2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c'}
files=sorted(f for f in os.listdir(root) if f.endswith('.ko'))
assert files==sorted(expected), files
for f,h in expected.items():
    assert hashlib.sha256(open(os.path.join(root,f),'rb').read()).hexdigest()==h, f
for f in expected:
    assert os.path.exists(os.path.join(root,f))
print('VENDOR_DLKM_CONTENT=PASS')
PY
  echo
  echo "## 9. merged closure: 187 vendor_boot + 3 vendor_dlkm = 190 (capture 191)"
  printf 'filename\ttarget\tartifact\n' > "$E/empty_phase2.tsv"
  python3 - <<'PY'
import os
base='/tmp/phase2c_v10_verify'
# phase1 rows: v6 final TSV without the three replaced/removed modules
removed={'qcom_q6v5_pas.ko','goodix_core.ko','msm_kgsl.ko'}
for var in ('normal','capture'):
    src=f'out_phase2_boot/phase2c_v6/{var}/evidence/final_modules.tsv'
    rows=open(src).read().splitlines()
    header=rows[0]; body=[r for r in rows[1:] if r.split('\t')[0] not in removed]
    open(f'out_phase2_boot/phase2c_v10/evidence/phase1_v10_{var}.tsv','w').write('\n'.join([header]+body)+'\n')
    print(var,'phase1_rows',len(body))
PY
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
      --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v10_$var.tsv" \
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
var=sys.argv[1]; base='/tmp/phase2c_v10_verify'
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
v10=hs(f'{base}/v10_{var}/ramdisk/lib/modules')
dl=hs(f'{base}/vendor_dlkm/lib/modules')
merged=dict(v10); merged.update(dl)
rows=open(f'out_phase2_boot/phase2c_v10/evidence/merged_closure_{var}/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==merged, (var, set(closed)^set(merged), [k for k in closed if k in merged and closed[k]!=merged[k]])
print(var, 'merged_set', len(merged), '== vendor_boot + vendor_dlkm: PASS')
PY
  done
  echo "MERGED_CLOSURE_V10=PASS"
  echo
  echo "## 10. standalone closure: 187/188 vendor_boot modules"
  for var in normal capture; do
    total=187; [ "$var" = capture ] && total=188
    rm -rf "$E/standalone_closure_$var"
    mkdir -p "$E/standalone_closure_$var"
    python3 "$OUT/scripts/phase2_module_closure.py" \
      --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v10_$var.tsv" \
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
var=sys.argv[1]; base='/tmp/phase2c_v10_verify'
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs(f'{base}/v10_{var}/ramdisk/lib/modules')
rows=open(f'out_phase2_boot/phase2c_v10/evidence/standalone_closure_{var}/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==payload, (var, set(closed)^set(payload))
print(var, 'standalone_set', len(payload), '== vendor_boot payload: PASS')
PY
  done
  echo "STANDALONE_CLOSURE_V10=PASS"
  echo
  echo "## 11. QEMU smoke (normal, 187 modules)"
  QEMU_RUN="$E/qemu_phase2c_v10_187.run.txt"
  set +e
  test_env/qemu_618/run_qemu_smoke.sh \
    --ko-dir /tmp/phase2c_v10_verify/v10_normal/ramdisk/lib/modules \
    --load-order /tmp/phase2c_v10_verify/v10_normal/ramdisk/lib/modules/modules.load \
    --timeout 120 --mem 512 --log "$E/qemu_phase2c_v10_187.log" 2>&1 | tee "$QEMU_RUN"
  qemu_rc=${PIPESTATUS[0]}
  set -e
  test "$qemu_rc" -eq 0
  grep -F 'Smoke completed : True' "$QEMU_RUN" > /dev/null
  grep -E 'Modules PASS[[:space:]]*: 187' "$QEMU_RUN" > /dev/null
  grep -E 'Modules FAIL[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -E 'Kernel findings[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -F 'VERDICT: PASS' "$QEMU_RUN" > /dev/null
  echo
  echo "## 12. new module hashes and packaging log"
  sha256sum \
    /tmp/phase2c_v10_verify/v10_normal/ramdisk/lib/modules/msm_kgsl.ko \
    /tmp/phase2c_v10_verify/v10_normal/ramdisk/lib/modules/governor_msm_adreno_tz.ko \
    /tmp/phase2c_v10_verify/v10_normal/ramdisk/lib/modules/governor_gpubw_mon.ko \
    /tmp/phase2c_v10_verify/v10_normal/ramdisk/lib/modules/debugcc-sun.ko \
    /tmp/phase2c_v10_verify/v10_normal/ramdisk/lib/modules/qti-ocp-notifier.ko
  grep -E 'PHASE2C_V10_PACKAGE=PASS' "$OUT/phase2c_v10/evidence/package_phase2c_v10.log"
  echo
  echo "PHASE2C_FINAL_VERIFICATION_V10=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v10.txt
chmod 644 final_verification_phase2c_v10.txt "$TMP"
echo "wrote $TMP and final_verification_phase2c_v10.txt"
