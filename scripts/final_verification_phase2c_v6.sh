#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v6 offline verification. Never connects to a device.
set -euo pipefail
ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
E="$OUT/phase2c_v6/evidence"
AOSP=/home/kokomi/kernel_work/android17-6.18
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
STOCK="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
TMP="$E/final_verification_phase2c_v6.txt"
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
  echo "Phase 2C-v6 final verification"
  echo "offline only: no device connection, no fastboot, no flashing"
  echo
  echo "## 1. deliverable images"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v6_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img"
  stat -c '%s %n' \
    "$OUT/vendor_boot_618_phase2c_v6_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v6.img" \
    "$OUT/vendor_boot_618_phase2c_v6_capture.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v6_avb.img" e5dc8c27805720bfd76ffc8bee0618749cb29ac0c1c278b3e6b51d061af3c734
  sha_expect "$OUT/vendor_boot_618_phase2c_v6_capture_avb.img" c8a77d2cc017817b6283e68b0d258f42586a7aeedd77f8131fa3d06cb5c96a96
  echo "SHA256_ASSERTIONS=PASS"
  echo
  echo "## 2. v5 artifacts preserved"
  sha256sum \
    "$OUT/vendor_boot_618_phase2c_v5_avb.img" \
    "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" \
    "$OUT/vendor_dlkm_618_min.img"
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_avb.img" 056045e94465ea129f7558384b86b58ad397f618c0c29d04b84a0d099653cc0f
  sha_expect "$OUT/vendor_boot_618_phase2c_v5_capture_avb.img" 49483f98201e1e12e95da47e520fd546cb0f56e8ea03c07c0d1062d11868ae04
  sha_expect "$OUT/vendor_dlkm_618_min.img" 36cdfe2b56f92eb352cb9e456857776f9b700eb213b2704f655e094d4a457529
  echo "V5_PRESERVED=PASS"
  echo
  echo "## 3. AVB verify_image (v6 vendor_boot)"
  rm -rf /tmp/phase2c_v6_avb_verify
  for pair in \
    "normal:$OUT/vendor_boot_618_phase2c_v6_avb.img" \
    "capture:$OUT/vendor_boot_618_phase2c_v6_capture_avb.img"; do
    name=${pair%%:*}
    image=${pair#*:}
    mkdir -p "/tmp/phase2c_v6_avb_verify/$name"
    cp "$image" "/tmp/phase2c_v6_avb_verify/$name/vendor_boot.img"
    cmp "$image" "/tmp/phase2c_v6_avb_verify/$name/vendor_boot.img"
    echo "-- $name --"
    "$AVBTOOL" verify_image --image "/tmp/phase2c_v6_avb_verify/$name/vendor_boot.img"
  done
  echo
  echo "## 4. unpack payload from final images and stock"
  rm -rf /tmp/phase2c_v6_verify
  mkdir -p /tmp/phase2c_v6_verify
  unpack_vendor "$STOCK" /tmp/phase2c_v6_verify/stock
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v5.img" /tmp/phase2c_v6_verify/v5_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v5_capture.img" /tmp/phase2c_v6_verify/v5_capture
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v6.img" /tmp/phase2c_v6_verify/v6_normal
  unpack_vendor "$OUT/vendor_boot_618_phase2c_v6_capture.img" /tmp/phase2c_v6_verify/v6_capture
  echo "unpack=5 payloads"
  echo
  echo "## 5. DTB byte-for-byte vs stock"
  for v in normal capture; do
    cmp "/tmp/phase2c_v6_verify/stock/dtb" "/tmp/phase2c_v6_verify/v6_$v/dtb"
    echo "v6_$v DTB == stock DTB (cmp PASS)"
  done
  echo "DTB_CMP_STOCK=PASS"
  echo
  echo "## 6. fstab and bootconfig vs v5"
  for v in normal capture; do
    cmp "/tmp/phase2c_v6_verify/v5_$v/ramdisk/first_stage_ramdisk/fstab.qcom" "/tmp/phase2c_v6_verify/v6_$v/ramdisk/first_stage_ramdisk/fstab.qcom"
    cmp "/tmp/phase2c_v6_verify/v5_$v/bootconfig" "/tmp/phase2c_v6_verify/v6_$v/bootconfig"
    echo "v6_$v fstab.qcom == v5 fstab.qcom; bootconfig == v5 bootconfig"
    test "$(wc -l < "/tmp/phase2c_v6_verify/v6_$v/bootconfig")" -eq 7
    test "$(tail -n1 "/tmp/phase2c_v6_verify/v6_$v/bootconfig")" = "androidboot.selinux=permissive"
  done
  python3 - <<'PY'
import sys
stock = open('/tmp/phase2c_v6_verify/stock/ramdisk/first_stage_ramdisk/fstab.qcom','rb').readlines()
for v in ('normal','capture'):
    cur = open(f'/tmp/phase2c_v6_verify/v6_{v}/ramdisk/first_stage_ramdisk/fstab.qcom','rb').readlines()
    assert len(cur)==len(stock)
    changed=[i for i,(a,b) in enumerate(zip(stock,cur)) if a!=b]
    assert len(changed)==2, changed
    for i in changed:
        assert stock[i].startswith(b'vendor_dlkm') and b'/vendor_dlkm' in stock[i] and b',avb=vbmeta' in stock[i]
        assert cur[i] == stock[i].replace(b',avb=vbmeta', b'', 1)
        assert cur[i].rstrip().endswith(b'wait,slotselect,logical,first_stage_mount')
    print(v, 'fstab changed lines:', [i+1 for i in changed], 'all other bytes identical')
PY
  echo "FSTAB_V6_EQUALS_V5=PASS"
  echo
  echo "## 7. EUD alias and load order in final payload"
  for v in normal capture; do
    M="/tmp/phase2c_v6_verify/v6_$v/ramdisk/lib/modules"
    test "$(find "$M" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq "$([ "$v" = normal ] && echo 185 || echo 186)"
    test "$(wc -l < "$M/modules.load")" -eq "$([ "$v" = normal ] && echo 185 || echo 186)"
    readelf -p .modinfo "$M/eud.ko" > "$E/eud_modinfo_$v.txt"
    grep -F 'alias=of:N*T*Cqcom,msm-eud' "$E/eud_modinfo_$v.txt" > /dev/null
    grep -F 'alias=of:N*T*Cqcom,msm-eudC*' "$E/eud_modinfo_$v.txt" > /dev/null
    python3 - "$M/modules.load" "$M/modules.load.recovery" "$v" <<'PY'
import sys
v=sys.argv[3]
for p in sys.argv[1:3]:
    lines=[l.strip() for l in open(p) if l.strip()]
    assert lines.count('eud.ko')==1 and lines.count('dwc3-msm.ko')==1, p
    assert lines.index('eud.ko') < lines.index('dwc3-msm.ko'), p
    if v=='capture':
        assert lines[0]=='k90_boot_dumper.ko', p
    else:
        assert 'k90_boot_dumper.ko' not in lines, p
    print(v, p, 'first=', lines[0], 'eud_index=', lines.index('eud.ko')+1, 'dwc3_index=', lines.index('dwc3-msm.ko')+1)
print(v, 'eud.ko before dwc3-msm.ko in modules.load and recovery')
PY
    if [ "$v" = capture ]; then
      grep -F 'cmdline_dumper_delay=k90_boot_dumper.delay_sec=95' "$OUT/phase2c_v6/capture/evidence/phase2c_validation.txt" > /dev/null
    fi
  done
  echo "EUD_BEFORE_DWC3=PASS"
  echo
  echo "## 8. closure"
  python3 - <<'PY'
import json
for v,total in [('normal',185),('capture',186)]:
    j=json.load(open(f'out_phase2_boot/phase2c_v6/{v}/evidence/summary.json'))
    assert j['module_counts']['total']==total, (v,j['module_counts'])
    assert len(j['load_order'])==total
    assert j['unresolved_count']==0 and not j['unresolved']
    assert j['crc_mismatch_count']==0 and not j['crc_mismatches']
    assert not j['bad_vermagic']
    assert j['undef_without_version_count']==0
    assert j['duplicate_exports_count']==0
    print(v, 'total', total, 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0')
PY
  echo
  echo "## 9. module deltas vs v5 (final payloads)"
  python3 - <<'PY'
import os,hashlib
for var in ('normal','capture'):
    def hs(base):
        d={}
        root=f'/tmp/phase2c_v6_verify/{base}_{var}/ramdisk/lib/modules'
        for f in os.listdir(root):
            if f.endswith('.ko'):
                d[f]=hashlib.sha256(open(os.path.join(root,f),'rb').read()).hexdigest()
        return d
    a,b=hs('v5'),hs('v6')
    added=sorted(set(b)-set(a)); removed=sorted(set(a)-set(b))
    changed=sorted(k for k in a if k in b and a[k]!=b[k])
    assert added==['eud.ko'], (var,added)
    assert removed==[], (var,removed)
    assert changed==['dwc3-msm.ko'], (var,changed)
    print(var, 'added=', added, 'removed=', removed, 'changed=', changed, 'same=', len(a)-len(changed))
PY
  echo
  echo "## 10. eud/dwc3 hashes and patch"
  sha256sum \
    "/tmp/phase2c_v6_verify/v6_normal/ramdisk/lib/modules/eud.ko" \
    "/tmp/phase2c_v6_verify/v6_normal/ramdisk/lib/modules/dwc3-msm.ko" \
    "/tmp/phase2c_v6_verify/v5_normal/ramdisk/lib/modules/dwc3-msm.ko"
  sha_expect "/tmp/phase2c_v6_verify/v6_normal/ramdisk/lib/modules/eud.ko" 9bb9351dc801b7e83aeeeed30dbf9679ac5091940b0cb8e3a8f3539033a8b49b
  sha_expect "/tmp/phase2c_v6_verify/v6_normal/ramdisk/lib/modules/dwc3-msm.ko" c63929d6c7d50d2e6bf463432a33392734924cbac0a910a98000da21c91d773d
  sha_expect "/tmp/phase2c_v6_verify/v5_normal/ramdisk/lib/modules/dwc3-msm.ko" ad48b7389fa9c0b2d9234b2ff5565dfbc8b2e7c5b0dec5b96d6214dcb41238dd
  cat "$E/patch_hashes.txt"
  sha_expect "$E/phase2c_v6_dwc3_eud_fix.patch" 54521cd70abf7abe02a684184804a0e545b8916669a659b8e425769b29a5e2a4
  echo
  echo "## 11. QEMU smoke (normal, 185 modules)"
  cat "$OUT/phase2c_v6/normal/evidence/qemu_phase2c_v6_185.run.txt"
  grep -F 'Smoke completed : True' "$OUT/phase2c_v6/normal/evidence/qemu_phase2c_v6_185.run.txt" > /dev/null
  grep -E 'Modules PASS[[:space:]]*: 185' "$OUT/phase2c_v6/normal/evidence/qemu_phase2c_v6_185.run.txt" > /dev/null
  grep -E 'Modules FAIL[[:space:]]*: 0' "$OUT/phase2c_v6/normal/evidence/qemu_phase2c_v6_185.run.txt" > /dev/null
  grep -E 'Kernel findings[[:space:]]*: 0' "$OUT/phase2c_v6/normal/evidence/qemu_phase2c_v6_185.run.txt" > /dev/null
  grep -F 'VERDICT: PASS' "$OUT/phase2c_v6/normal/evidence/qemu_phase2c_v6_185.run.txt" > /dev/null
  echo
  echo "## 12. build logs"
  grep -E 'BUILD_RC=0|Build completed successfully|Elapsed time' "$OUT/evidence/build/phase2c_v6_eud_build.log" | tail -5
  grep -E 'BUILD_RC=0|Build completed successfully|Elapsed time' "$OUT/evidence/build/phase2c_v6_dwc3_build.log" | tail -5
  grep -E 'PHASE2C_PACKAGE_(normal|capture)=PASS' \
    "$OUT/phase2c_v6_package_normal.log" "$OUT/phase2c_v6_package_capture.log"
  echo
  echo "PHASE2C_FINAL_VERIFICATION=PASS"
} > "$TMP" 2>&1
cp "$TMP" final_verification_phase2c_v6.txt
echo "wrote $TMP and final_verification_phase2c_v6.txt"
