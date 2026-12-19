#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v11 offline final verification. Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v11/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$ROOT/rom/tools/erofs-tools-bin/dump.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
NEW_SDAM_SHA="d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817"
TMP="$E/final_verification_phase2c_v11.txt"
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
  echo "Phase 2C-v11 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## 1. deliverable images"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v11_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  stat -c '%s %n' \
    "$OUT/vendor_boot_618_phase2c_v11_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_avb.img" 9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a
  sha_expect "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" 329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090
  sha_expect "$OUT/vendor_dlkm_618_v7.img" a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v11_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_dlkm_618_v7.img")" -eq 270336
  echo "IMAGE_SHA_AND_SIZE_ASSERTIONS=PASS"
  echo
  echo "## 2. every v10 and earlier image preserved"
  ( cd "$OUT" && sha256sum -c "/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v11/evidence/prior_images.sha256" )
  echo "PRIOR_IMAGES_PRESERVED=PASS"
  echo
  echo "## 3. AVB verify_image (v11 normal/capture)"
  rm -rf /tmp/phase2c_v11_avb_verify
  for pair in \
    "normal:$OUT/vendor_boot_618_phase2c_v11_avb.img" \
    "capture:$OUT/vendor_boot_618_phase2c_v11_capture_avb.img"; do
    name=${pair%%:*}
    image=${pair#*:}
    mkdir -p "/tmp/phase2c_v11_avb_verify/$name"
    cp "$image" "/tmp/phase2c_v11_avb_verify/$name/vendor_boot.img"
    cmp "$image" "/tmp/phase2c_v11_avb_verify/$name/vendor_boot.img"
    echo "-- $name --"
    "$AVBTOOL" verify_image --image "/tmp/phase2c_v11_avb_verify/$name/vendor_boot.img"
  done
  echo "AVB_VERIFY_V11=PASS"
  echo
  echo "## 4. unpack final vendor_boot images and references"
  rm -rf /tmp/phase2c_v11_verify
  mkdir -p /tmp/phase2c_v11_verify
  unpack_vendor "$STOCK" /tmp/phase2c_v11_verify/stock
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v10_avb.img" /tmp/phase2c_v11_verify/v10_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v10_capture_avb.img" /tmp/phase2c_v11_verify/v10_capture
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v11_avb.img" /tmp/phase2c_v11_verify/v11_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v11_capture_avb.img" /tmp/phase2c_v11_verify/v11_capture
  echo "unpack=stock,v10_normal,v10_capture,v11_normal,v11_capture"
  echo
  echo "## 5. DTB byte-for-byte vs stock"
  for v in normal capture; do
    cmp "/tmp/phase2c_v11_verify/stock/dtb" "/tmp/phase2c_v11_verify/v11_$v/dtb"
    echo "v11_$v DTB == stock DTB (cmp PASS)"
  done
  echo "DTB_CMP_STOCK=PASS"
  echo
  echo "## 6. fstab and bootconfig vs v10"
  for v in normal capture; do
    cmp "/tmp/phase2c_v11_verify/v10_$v/ramdisk/first_stage_ramdisk/fstab.qcom" \
        "/tmp/phase2c_v11_verify/v11_$v/ramdisk/first_stage_ramdisk/fstab.qcom"
    cmp "/tmp/phase2c_v11_verify/v10_$v/bootconfig" "/tmp/phase2c_v11_verify/v11_$v/bootconfig"
    echo "v11_$v fstab.qcom == v10 fstab.qcom; bootconfig == v10 bootconfig"
    test "$(wc -l < "/tmp/phase2c_v11_verify/v11_$v/bootconfig")" -eq 7
    test "$(tail -n1 "/tmp/phase2c_v11_verify/v11_$v/bootconfig")" = "androidboot.selinux=permissive"
  done
  echo "FSTAB_AND_BOOTCONFIG_V11_EQUALS_V10=PASS"
  echo
  echo "## 7. v11 module set, metadata and exact delta vs v10"
  python3 - <<'PY'
import os, hashlib
base='/tmp/phase2c_v11_verify'
old='/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v10'
new_sdam='d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817'
critical={
  'msm_kgsl.ko':'c04dcfc4f0a624761fdc3949bbe225ad52c2895f6c34f78f30b658fb8b596055',
  'governor_msm_adreno_tz.ko':'90b89d271b93cf101c139e300c28cd72f9af15d1607809e54bef2a9048124e7f',
  'governor_gpubw_mon.ko':'cab48326cac668cca3b97b8855576bf1238f561cbf081b1bd9a8277452976a8d',
  'debugcc-sun.ko':'7e42c14f55c098b7c96260c3249c80237bff0f4bb7abd1c33603aae0fae1fadb',
  'qti-ocp-notifier.ko':'a86c228969206f60a9f755ddf3c720ad5eb4662517b2100159974aabdea48fed',
}
def load_lines(p):
    return [l.strip() for l in open(p) if l.strip()]
def hashes(d):
    return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest()
            for f in os.listdir(d) if f.endswith('.ko')}
for var,expected in [('normal',187),('capture',188)]:
    m=f'{base}/v11_{var}/ramdisk/lib/modules'
    p=f'{base}/v10_{var}/ramdisk/lib/modules'
    h=hashes(m); hp=hashes(p)
    assert len(h)==expected, (var,len(h))
    assert set(h)==set(hp), (var,set(h)^set(hp))
    changed=sorted(k for k in h if h[k]!=hp[k])
    assert changed==['nvmem_qcom-spmi-sdam.ko'], (var,changed)
    assert h['nvmem_qcom-spmi-sdam.ko']==new_sdam, h['nvmem_qcom-spmi-sdam.ko']
    for k,v in critical.items():
        assert h[k]==v, (var,k,h[k])
    assert not os.path.exists(m+'/qcom_q6v5_pas.ko') and not os.path.exists(m+'/goodix_core.ko')
    for mf in ('modules.load','modules.load.recovery','modules.dep','modules.alias','modules.softdep'):
        assert open(os.path.join(m,mf),'rb').read()==open(os.path.join(p,mf),'rb').read(), (var,mf)
    load=load_lines(m+'/modules.load')
    assert len(load)==expected and len(set(load))==expected, (var,'load count')
    assert set(load)==set(h), (var,'load set')
    assert load[0] is not None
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
    assert deps['nvmem_qcom-spmi-sdam.ko']==[], deps['nvmem_qcom-spmi-sdam.ko']
    assert load_lines(m+'/modules.load.recovery')==load
    print(var, 'count', expected, 'changed', changed, 'sdam', h['nvmem_qcom-spmi-sdam.ko'])
print('MODULES_187_188_DELTA_AND_METADATA=PASS')
PY
  grep -F 'cmdline_dumper_delay=k90_boot_dumper.delay_sec=95' "$OUT/phase2c_v11/capture/evidence/phase2c_validation.txt" > /dev/null
  echo "CAPTURE_DUMPER_DELAY_95=PASS"
  echo
  echo "## 8. vendor_dlkm v7 image unchanged"
  rm -rf /tmp/phase2c_v11_verify/vendor_dlkm
  "$FSCK" --extract=/tmp/phase2c_v11_verify/vendor_dlkm --overwrite "$OUT/vendor_dlkm_618_v7.img" > "$E/vendor_dlkm_extract.log" 2>&1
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
root='/tmp/phase2c_v11_verify/vendor_dlkm/lib/modules'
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
  printf 'filename\ttarget\tartifact\n' > "$E/empty_phase2.tsv"
  python3 - <<'PY'
import os
removed={'qcom_q6v5_pas.ko','goodix_core.ko','msm_kgsl.ko'}
for var in ('normal','capture'):
    src=f'out_phase2_boot/phase2c_v6/{var}/evidence/final_modules.tsv'
    rows=open(src).read().splitlines()
    header=rows[0]; body=[r for r in rows[1:] if r.split('\t')[0] not in removed]
    open(f'out_phase2_boot/phase2c_v11/evidence/phase1_v11_{var}.tsv','w').write('\n'.join([header]+body)+'\n')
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
      --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v11_$var.tsv" \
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
var=sys.argv[1]; base='/tmp/phase2c_v11_verify'
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs(f'{base}/v11_{var}/ramdisk/lib/modules')
dl=hs(f'{base}/vendor_dlkm/lib/modules')
merged=dict(payload); merged.update(dl)
rows=open(f'out_phase2_boot/phase2c_v11/evidence/merged_closure_{var}/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==merged, (var, set(closed)^set(merged), [k for k in closed if k in merged and closed[k]!=merged[k]])
print(var, 'merged_set', len(merged), '== vendor_boot + vendor_dlkm: PASS')
PY
  done
  echo "MERGED_CLOSURE_V11=PASS"
  echo
  echo "## 10. standalone closure: 187/188 vendor_boot modules"
  for var in normal capture; do
    total=187; [ "$var" = capture ] && total=188
    rm -rf "$E/standalone_closure_$var"
    mkdir -p "$E/standalone_closure_$var"
    python3 "$OUT/scripts/phase2_module_closure.py" \
      --execroot "$EXECROOT" --phase1-tsv "$E/phase1_v11_$var.tsv" \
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
var=sys.argv[1]; base='/tmp/phase2c_v11_verify'
def hs(d): return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
payload=hs(f'{base}/v11_{var}/ramdisk/lib/modules')
rows=open(f'out_phase2_boot/phase2c_v11/evidence/standalone_closure_{var}/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==payload, (var, set(closed)^set(payload))
print(var, 'standalone_set', len(payload), '== vendor_boot payload: PASS')
PY
  done
  echo "STANDALONE_CLOSURE_V11=PASS"
  echo
  echo "## 11. QEMU smoke (normal, 187 modules)"
  QEMU_RUN="$E/qemu_phase2c_v11_187.run.txt"
  set +e
  test_env/qemu_618/run_qemu_smoke.sh \
    --ko-dir /tmp/phase2c_v11_verify/v11_normal/ramdisk/lib/modules \
    --load-order /tmp/phase2c_v11_verify/v11_normal/ramdisk/lib/modules/modules.load \
    --timeout 120 --mem 512 --log "$E/qemu_phase2c_v11_187.log" 2>&1 | tee "$QEMU_RUN"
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
  echo "## 12. targeted QEMU synthetic DT: sdam@7000 + sm1510_present@5d + ocp-log@76"
  SDAM_E="$E/qemu_sdam_synthetic"
  SDAM_KO=/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/soc-repo/sun_perf/drivers/nvmem/nvmem_qcom-spmi-sdam/nvmem_qcom-spmi-sdam.ko
  rm -rf /tmp/phase2c_v11_sdam_qemu
  mkdir -p /tmp/phase2c_v11_sdam_qemu
  cp /tmp/phase2c_v11_verify/v11_normal/ramdisk/lib/modules/nvmem_qcom-spmi-sdam.ko /tmp/phase2c_v11_sdam_qemu/
  cp "$SDAM_E/sdam_nvmem_test.ko" /tmp/phase2c_v11_sdam_qemu/
  printf 'nvmem_qcom-spmi-sdam.ko\nsdam_nvmem_test.ko\n' > /tmp/phase2c_v11_sdam_qemu/load.order
  test_env/qemu_618/build_initramfs.sh /tmp/phase2c_v11_sdam_qemu /tmp/phase2c_v11_sdam_qemu/load.order /tmp/phase2c_v11_sdam_qemu/initramfs.cpio.gz
  set +e
  timeout 60 qemu-system-aarch64 -machine virt -cpu cortex-a76 -smp 2 -m 512 -nographic -no-reboot \
    -kernel /home/kokomi/kernel_work/dist_android17_618/Image \
    -initrd /tmp/phase2c_v11_sdam_qemu/initramfs.cpio.gz \
    -dtb "$SDAM_E/qemu_sdam_test.dtb" \
    -append 'console=ttyAMA0 earlycon=pl011,0x09000000 panic=-1 loglevel=7 rdinit=/init' \
    > "$SDAM_E/final_rerun.log" 2>&1
  sdam_qemu_rc=$?
  set -e
  test "$sdam_qemu_rc" -eq 0
  grep -F 'SDAM_TEST_PARENT sdam-test regmap ready' "$SDAM_E/final_rerun.log" > /dev/null
  grep -F 'nvmem: invalid bits on /sdam-test/sdam@7000/sm1510_present@5d (bit_offset=5, nbits=5, bytes=1); clamping nbits to 3' "$SDAM_E/final_rerun.log" > /dev/null
  grep -F 'SDAM_TEST_CONSUMER ocp-consumer PASS len=6 value=0x00' "$SDAM_E/final_rerun.log" > /dev/null
  grep -F 'SDAM_TEST_CONSUMER present-consumer PASS len=1 value=0x05' "$SDAM_E/final_rerun.log" > /dev/null
  grep -F '[SMOKE_DONE] pass=2 fail=0' "$SDAM_E/final_rerun.log" > /dev/null
  if grep -F 'Failed to register SDAM nvmem device' "$SDAM_E/final_rerun.log" > /dev/null; then
    echo 'unexpected SDAM registration failure' >&2
    exit 1
  fi
  if grep -F 'rc=-22' "$SDAM_E/final_rerun.log" > /dev/null; then
    echo 'unexpected rc=-22 in QEMU SDAM test' >&2
    exit 1
  fi
  grep -E 'SDAM_TEST_(PARENT|CONSUMER)|clamping nbits|SMOKE_DONE' "$SDAM_E/final_rerun.log" | sed 's/^<[0-9]*>//'
  echo "QEMU_SDAM_SYNTHETIC_REGRESSION=PASS"
  echo
  echo "## 13. module metadata, build and packaging log"
  cat "$E/modinfo_v11.txt"
  sha256sum "$SDAM_KO" "$E/qemu_sdam_synthetic/sdam_nvmem_test.ko"
  grep -F 'PHASE2C_V11_PACKAGE=PASS' "$E/package_phase2c_v11.log" > /dev/null
  test "$(wc -l < "$E/modinfo_v11.txt")" -gt 5
  echo "BUILD_AND_PACKAGE_LOGS=PASS"
  echo
  echo "PHASE2C_FINAL_VERIFICATION_V11=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v11.txt
chmod 644 final_verification_phase2c_v11.txt "$TMP"
echo "wrote $TMP and final_verification_phase2c_v11.txt"
