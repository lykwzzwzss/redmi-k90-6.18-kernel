#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v7 offline final verification. Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v7/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$ROOT/rom/tools/erofs-tools-bin/dump.erofs"
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
TMP="$E/final_verification_phase2c_v7.txt"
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
  echo "Phase 2C-v7 final verification"
  echo "offline only: no device connection, no fastboot, no flashing, no source/Bazel build"
  echo
  echo "## 1. deliverable images"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v7_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  stat -c '%s %n' \
    "$OUT/vendor_boot_618_phase2c_v7_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" \
    "$OUT/vendor_dlkm_618_v7.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v7_avb.img" eb76c88341449a8dcc2389a4ee91ec2a59fc396e193645a101b588760d95380f
  sha_expect "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" 03c9ecafa25669675653e0bc430ab81bc6620d4ef82451645765eda0deb4624a
  sha_expect "$OUT/vendor_dlkm_618_v7.img" a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v7_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img")" -eq 100663296
  test "$(stat -c %s "$OUT/vendor_dlkm_618_v7.img")" -eq 270336
  echo "IMAGE_SHA_AND_SIZE_ASSERTIONS=PASS"
  echo
  echo "## 2. v5/v6 artifacts preserved"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v6_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v5_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" \
    "$OUT/vendor_dlkm_618_min.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v6_avb.img" e5dc8c27805720bfd76ffc8bee0618749cb29ac0c1c278b3e6b51d061af3c734
  sha_expect "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" c8a77d2cc017817b6283e68b0d258f42586a7aeedd77f8131fa3d06cb5c96a96
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_avb.img" 056045e94465ea129f7558384b86b58ad397f618c0c29d04b84a0d099653cc0f
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" 49483f98201e1e12e95da47e520fd546cb0f56e8ea03c07c0d1062d11868ae04
  sha_expect "$OUT/vendor_dlkm_618_min.img" 36cdfe2b56f92eb352cb9e456857776f9b700eb213b2704f655e094d4a457529
  echo "V6_AND_V5_PRESERVED=PASS"
  echo
  echo "## 3. AVB verify_image (v7 vendor_boot normal/capture)"
  rm -rf /tmp/phase2c_v7_avb_verify
  for pair in \
    "normal:$OUT/vendor_boot_618_phase2c_v7_avb.img" \
    "capture:$OUT/vendor_boot_618_phase2c_v7_capture_avb.img"; do
    name=${pair%%:*}
    image=${pair#*:}
    mkdir -p "/tmp/phase2c_v7_avb_verify/$name"
    cp "$image" "/tmp/phase2c_v7_avb_verify/$name/vendor_boot.img"
    cmp "$image" "/tmp/phase2c_v7_avb_verify/$name/vendor_boot.img"
    echo "-- $name --"
    "$AVBTOOL" verify_image --image "/tmp/phase2c_v7_avb_verify/$name/vendor_boot.img"
  done
  echo
  echo "## 4. unpack final vendor_boot images, stock and v6 references"
  rm -rf /tmp/phase2c_v7_verify
  mkdir -p /tmp/phase2c_v7_verify
  unpack_vendor "$STOCK" /tmp/phase2c_v7_verify/stock
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v6_avb.img" /tmp/phase2c_v7_verify/v6_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" /tmp/phase2c_v7_verify/v6_capture
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v7_avb.img" /tmp/phase2c_v7_verify/v7_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v7_capture_avb.img" /tmp/phase2c_v7_verify/v7_capture
  echo "unpack=stock,v6_normal,v6_capture,v7_normal,v7_capture"
  echo
  echo "## 5. DTB byte-for-byte vs stock"
  for v in normal capture; do
    cmp "/tmp/phase2c_v7_verify/stock/dtb" "/tmp/phase2c_v7_verify/v7_$v/dtb"
    echo "v7_$v DTB == stock DTB (cmp PASS)"
  done
  echo "DTB_CMP_STOCK=PASS"
  echo
  echo "## 6. fstab and bootconfig vs v6"
  for v in normal capture; do
    cmp "/tmp/phase2c_v7_verify/v6_$v/ramdisk/first_stage_ramdisk/fstab.qcom" \
        "/tmp/phase2c_v7_verify/v7_$v/ramdisk/first_stage_ramdisk/fstab.qcom"
    cmp "/tmp/phase2c_v7_verify/v6_$v/bootconfig" "/tmp/phase2c_v7_verify/v7_$v/bootconfig"
    echo "v7_$v fstab.qcom == v6 fstab.qcom; bootconfig == v6 bootconfig"
    test "$(wc -l < "/tmp/phase2c_v7_verify/v7_$v/bootconfig")" -eq 7
    test "$(tail -n1 "/tmp/phase2c_v7_verify/v7_$v/bootconfig")" = "androidboot.selinux=permissive"
  done
  echo "FSTAB_AND_BOOTCONFIG_V7_EQUALS_V6=PASS"
  echo
  echo "## 7. v7 vendor_boot module set, metadata and deltas vs v6"
  python3 - <<'PY'
import os, hashlib
base='/tmp/phase2c_v7_verify'
def load_lines(p):
    return [l.strip() for l in open(p) if l.strip()]
def hashes(d):
    out={}
    for f in os.listdir(d):
        if f.endswith('.ko'):
            out[f]=hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest()
    return out
removed={'qcom_q6v5_pas.ko','goodix_core.ko'}
removed_stems={x[:-3] for x in removed}
for var,expected in [('normal',183),('capture',184)]:
    m=f'{base}/v7_{var}/ramdisk/lib/modules'
    v6=f'{base}/v6_{var}/ramdisk/lib/modules'
    h=hashes(m); h6=hashes(v6)
    assert len(h)==expected, (var,len(h))
    assert set(h6)-set(h)==removed, (var,set(h6)-set(h))
    assert not (set(h)-set(h6)), (var,set(h)-set(h6))
    assert not [k for k in h if h[k]!=h6[k]], (var,'hash changed')
    assert not os.path.exists(m+'/qcom_q6v5_pas.ko') and not os.path.exists(m+'/goodix_core.ko')
    load=load_lines(m+'/modules.load')
    load6=load_lines(v6+'/modules.load')
    assert load==[x for x in load6 if x not in removed], (var,'load filter')
    assert len(load)==expected and set(load)==set(h), (var,'load set')
    assert load_lines(m+'/modules.load.recovery')==load
    deps={}
    for line in load_lines(m+'/modules.dep'):
        lhs,rhs=line.split(':',1)
        name=os.path.basename(lhs)
        assert name not in deps
        deps[name]=[os.path.basename(x) for x in rhs.split()]
        assert name in h, (var,'dep lhs missing',name)
        for d in deps[name]:
            assert d in h, (var,'dep target missing',name,d)
    assert set(deps)==set(load) and len(deps)==expected, (var,'dep set')
    dep6={}
    for line in load_lines(v6+'/modules.dep'):
        lhs,rhs=line.split(':',1)
        dep6[os.path.basename(lhs)]=[os.path.basename(x) for x in rhs.split()]
    assert set(deps)==set(dep6)-removed, (var,'dep removal')
    assert deps=={k:v for k,v in dep6.items() if k not in removed}, (var,'dep changed')
    alias=load_lines(m+'/modules.alias')
    alias6=load_lines(v6+'/modules.alias')
    assert alias==[l for l in alias6 if l.startswith('#') or l.split()[-1] not in removed_stems], (var,'alias filter')
    soft=load_lines(m+'/modules.softdep')
    soft6=load_lines(v6+'/modules.softdep')
    assert soft==[l for l in soft6 if l.startswith('#') or not (removed_stems & set(l.split()))], (var,'softdep filter')
    assert 'eud.ko' in load and 'dwc3-msm.ko' in load and load.index('eud.ko')<load.index('dwc3-msm.ko')
    if var=='capture':
        assert load[0]=='k90_boot_dumper.ko' and 'k90_boot_dumper.ko' in h
    else:
        assert load[0]!='k90_boot_dumper.ko' and 'k90_boot_dumper.ko' not in h
    for name in ('modules.load','modules.dep','modules.alias','modules.softdep'):
        text=open(m+'/'+name).read()
        assert 'qcom_q6v5_pas' not in text and 'goodix_core' not in text, (var,name)
    print(var, 'count', expected, 'removed', sorted(removed), 'eud_index', load.index('eud.ko')+1,
          'dwc3_index', load.index('dwc3-msm.ko')+1, 'dep_lines', len(deps), 'alias_lines', len(alias))
print('MODULES_183_184_METADATA_AND_DELTA=PASS')
PY
  grep -F 'cmdline_dumper_delay=k90_boot_dumper.delay_sec=95' "$OUT/phase2c_v7/capture/evidence/phase2c_validation.txt" > /dev/null
  echo "CAPTURE_DUMPER_DELAY_95=PASS"
  echo
  echo "## 8. vendor_dlkm pure EROFS: extraction, exact metadata, hashes, modes, SELinux"
  rm -rf /tmp/phase2c_v7_verify/vendor_dlkm
  "$FSCK" --extract=/tmp/phase2c_v7_verify/vendor_dlkm --overwrite "$OUT/vendor_dlkm_618_v7.img" \
    > "$E/vendor_dlkm_extract.log" 2>&1
  test ! -s "$E/vendor_dlkm_extract.log"
  "$DUMP" --path=/lib/modules/k90_dlkm_ready.ko "$OUT/vendor_dlkm_618_v7.img"
  "$DUMP" --path=/lib/modules/qcom_q6v5_pas.ko "$OUT/vendor_dlkm_618_v7.img"
  "$DUMP" --path=/lib/modules/goodix_core.ko "$OUT/vendor_dlkm_618_v7.img"
  "$DUMP" --path=/lib/modules/modules.load "$OUT/vendor_dlkm_618_v7.img"
  "$DUMP" --path=/lib/modules/modules.dep "$OUT/vendor_dlkm_618_v7.img"
  "$DUMP" --path=/lib/modules/modules.alias "$OUT/vendor_dlkm_618_v7.img"
  "$DUMP" --path=/lib/modules/modules.softdep "$OUT/vendor_dlkm_618_v7.img"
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
root='/tmp/phase2c_v7_verify/vendor_dlkm'
mods=os.path.join(root,'lib/modules')
expected={
 'k90_dlkm_ready.ko':'dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab',
 'qcom_q6v5_pas.ko':'c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41',
 'goodix_core.ko':'2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c',
}
files=sorted(f for f in os.listdir(mods) if f.endswith('.ko'))
assert files==sorted(expected), files
for f,h in expected.items():
    got=hashlib.sha256(open(os.path.join(mods,f),'rb').read()).hexdigest()
    assert got==h, (f,got)
assert open(os.path.join(mods,'modules.load')).read()=='k90_dlkm_ready.ko\nqcom_q6v5_pas.ko\ngoodix_core.ko\n'
assert open(os.path.join(mods,'modules.dep')).read()=='k90_dlkm_ready.ko:\nqcom_q6v5_pas.ko:\ngoodix_core.ko:\n'
v6='/tmp/phase2c_v7_verify/v6_normal/ramdisk/lib/modules'
allowed={'k90_dlkm_ready','qcom_q6v5_pas','goodix_core'}
alias=[l for l in open(v6+'/modules.alias').read().splitlines() if l.startswith('#') or l.split()[-1] in allowed]
assert open(os.path.join(mods,'modules.alias')).read().splitlines()==alias
soft=[l for l in open(v6+'/modules.softdep').read().splitlines() if l.startswith('#') or l.split()[1] in allowed]
assert open(os.path.join(mods,'modules.softdep')).read().splitlines()==soft
assert not [l for l in alias if not l.startswith('#') and l.split()[-1] not in allowed]
assert not [l for l in soft if not l.startswith('#') and l.split()[1] not in allowed]
print('vendor_dlkm module hashes, exact modules.load/dep, filtered alias/softdep = PASS')
print('vendor_dlkm modules.alias_lines=%d modules.softdep_entries=%d' %
      (len(alias), sum(1 for l in soft if not l.startswith('#'))))
print('VENDOR_DLKM_CONTENT=PASS')
PY
  python3 - "$OUT/phase2c_v7/vendor_dlkm/evidence/inodes.txt" <<'PY'
import sys
text=open(sys.argv[1]).read()
assert text.count('Path : /lib/modules/')==7
assert text.count('Uid: 0   Gid: 0  Access: 0644/rw-r--r--')==7
assert text.count('Xattr size: 16')==7
assert text.count('Timestamp: 2009-01-01 08:00:00.000000000')==7
print('vendor_dlkm files=7 mode0644 uid0 gid0 datetime=2009 shared_xattr_size=16 = PASS')
PY
  grep -F 'UUID:                              dcb3819c-a714-58d0-b489-c9bffff30c3f' \
    "$OUT/phase2c_v7/vendor_dlkm/evidence/superblock.txt" > /dev/null
  grep -F 'Filesystem created:                           Thu Jan  1 08:00:00 2009' \
    "$OUT/phase2c_v7/vendor_dlkm/evidence/superblock.txt" > /dev/null
  file "$OUT/vendor_dlkm_618_v7.img"
  echo "VENDOR_DLKM_EROFS_LAYOUT=PASS"
  echo
  echo "## 9. merged closure: 183 vendor_boot + 3 vendor_dlkm = 186 == v6(185) + k90"
  printf 'filename\ttarget\tartifact\n' > "$E/empty_phase2.tsv"
  printf 'k90_dlkm_ready.ko\t//k90/stubs:k90_dlkm_ready\tbazel-out/k8-fastbuild/bin/k90/stubs/k90_dlkm_ready/k90_dlkm_ready.ko\n' > "$E/k90_extra.tsv"
  python3 - "$OUT/phase2c_v6/normal/evidence/final_modules.tsv" "$E/v7_merged_phase1.tsv" "$E/v7_standalone_phase1.tsv" <<'PY'
import sys
src, merged, standalone = sys.argv[1:4]
rows = open(src).read().splitlines()
header = rows[0]
body = rows[1:]
open(merged, 'w').write('\n'.join([header] + body) + '\n')
keep = [r for r in body if r.split('\t')[0] not in ('qcom_q6v5_pas.ko', 'goodix_core.ko')]
open(standalone, 'w').write('\n'.join([header] + keep) + '\n')
print('merged_phase1_rows=%d standalone_phase1_rows=%d' % (len(body), len(keep)))
PY
  rm -rf "$E/merged_closure" "$E/standalone_closure"
  mkdir -p "$E/merged_closure" "$E/standalone_closure"
  python3 "$OUT/scripts/phase2_module_closure.py" \
    --execroot "$EXECROOT" --phase1-tsv "$E/v7_merged_phase1.tsv" \
    --phase2-tsv "$E/empty_phase2.tsv" --extra-tsv "$E/k90_extra.tsv" \
    --out "$E/merged_closure" --gki-root "$GKI_ROOT" 2>&1 | tee "$E/merged_closure.log"
  python3 - "$E/merged_closure/evidence/summary.json" 186 <<'PY'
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
  python3 - <<'PY'
import hashlib, os
base='/tmp/phase2c_v7_verify'
def hs(d):
    return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest()
            for f in os.listdir(d) if f.endswith('.ko')}
v6n=hs(base+'/v6_normal/ramdisk/lib/modules')
v7n=hs(base+'/v7_normal/ramdisk/lib/modules')
dlkm=hs(base+'/vendor_dlkm/lib/modules')
v7=dict(v7n); v7.update(dlkm)
assert len(v7)==186
assert set(v7n).isdisjoint(dlkm)
expected=dict(v6n); expected['k90_dlkm_ready.ko']='dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab'
assert v7==expected, (set(v7)^set(expected), [k for k in v7 if k in expected and v7[k]!=expected[k]])
v6c=hs(base+'/v6_capture/ramdisk/lib/modules')
v7c=hs(base+'/v7_capture/ramdisk/lib/modules')
v7c_merged=dict(v7c); v7c_merged.update(dlkm)
assert v7c_merged=={**v6c, **dlkm}
def closure(p):
    out={}
    for line in open(p).read().splitlines()[1:]:
        parts=line.split('\t')
        out[parts[0]]=parts[4]
    return out
assert closure('out_phase2_boot/phase2c_v7/evidence/merged_closure/evidence/final_modules.tsv')==v7
print('merged_set_186 = v6_normal185 + k90; capture_set_187 = v6_capture186 + k90: PASS')
print('MERGED_V6_DLKM_CLOSED_LOOP=PASS')
PY
  echo
  echo "## 10. standalone closure: 183 vendor_boot modules"
  python3 "$OUT/scripts/phase2_module_closure.py" \
    --execroot "$EXECROOT" --phase1-tsv "$E/v7_standalone_phase1.tsv" \
    --phase2-tsv "$E/empty_phase2.tsv" --out "$E/standalone_closure" \
    --gki-root "$GKI_ROOT" 2>&1 | tee "$E/standalone_closure.log"
  python3 - "$E/standalone_closure/evidence/summary.json" 183 <<'PY'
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
  python3 - <<'PY'
import hashlib, os
base='/tmp/phase2c_v7_verify'
def hs(d):
    return {f:hashlib.sha256(open(os.path.join(d,f),'rb').read()).hexdigest()
            for f in os.listdir(d) if f.endswith('.ko')}
v7n=hs(base+'/v7_normal/ramdisk/lib/modules')
rows=open('out_phase2_boot/phase2c_v7/evidence/standalone_closure/evidence/final_modules.tsv').read().splitlines()[1:]
closed={r.split('\t')[0]:r.split('\t')[4] for r in rows}
assert closed==v7n, (set(closed)^set(v7n))
print('standalone_set_183 == vendor_boot payload: PASS')
PY
  echo
  echo "## 11. QEMU smoke (normal, 183 modules)"
  QEMU_RUN="$E/qemu_phase2c_v7_183.run.txt"
  set +e
  test_env/qemu_618/run_qemu_smoke.sh \
    --ko-dir /tmp/phase2c_v7_verify/v7_normal/ramdisk/lib/modules \
    --load-order /tmp/phase2c_v7_verify/v7_normal/ramdisk/lib/modules/modules.load \
    --timeout 120 --mem 512 --log "$E/qemu_phase2c_v7_183.log" 2>&1 | tee "$QEMU_RUN"
  qemu_rc=${PIPESTATUS[0]}
  set -e
  test "$qemu_rc" -eq 0
  grep -F 'Smoke completed : True' "$QEMU_RUN" > /dev/null
  grep -E 'Modules PASS[[:space:]]*: 183' "$QEMU_RUN" > /dev/null
  grep -E 'Modules FAIL[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -E 'Kernel findings[[:space:]]*: 0' "$QEMU_RUN" > /dev/null
  grep -F 'VERDICT: PASS' "$QEMU_RUN" > /dev/null
  echo
  echo "## 12. key module hashes and packaging logs"
  sha256sum \
    /tmp/phase2c_v7_verify/v7_normal/ramdisk/lib/modules/eud.ko \
    /tmp/phase2c_v7_verify/v7_normal/ramdisk/lib/modules/dwc3-msm.ko
  sha256sum /tmp/phase2c_v7_verify/vendor_dlkm/lib/modules/qcom_q6v5_pas.ko \
    /tmp/phase2c_v7_verify/vendor_dlkm/lib/modules/goodix_core.ko
  grep -E 'PHASE2C_V7_PACKAGE=PASS' "$OUT/phase2c_v7_package.log"
  echo
  echo "PHASE2C_FINAL_VERIFICATION_V7=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v7.txt
chmod 644 final_verification_phase2c_v7.txt "$TMP"
chmod 755 "$E"
echo "wrote $TMP and final_verification_phase2c_v7.txt"
