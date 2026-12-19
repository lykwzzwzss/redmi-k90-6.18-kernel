#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Phase 2C-v7 pure repack. No source or Bazel target is built.
#
# Split the two firmware-dependent leaf modules (qcom_q6v5_pas.ko,
# goodix_core.ko) from the v6 vendor_boot payload into a second-stage
# vendor_dlkm image, so init.qti.kernel.rc can set force_sysfs_fallback=1
# before they are loaded.  v1..v6 images are never modified.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
MKFS="$ROOT/rom/tools/erofs-tools-bin/mkfs.erofs"
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$ROOT/rom/tools/erofs-tools-bin/dump.erofs"
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK_BOOTIMG=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
STOCK_VENDOR_BOOT="$ROOT/k90_annibale_dump/images/vendor_boot_b.img"
STOCK_CFG="$ROOT/rom/unpacked/config"
V6_ROOT="$OUT/phase2c_v6"
V7_ROOT="$OUT/phase2c_v7"
K90_DLKM_KO="$EXECROOT/bazel-out/k8-fastbuild/bin/k90/stubs/k90_dlkm_ready/k90_dlkm_ready.ko"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
BASE_CMDLINE="video=vfb:640x400,bpp=32,memsize=3072000 erofs.reserved_pages=64 swinfo.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user mtdoops.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootmonitor.fingerprint=annibale:15/OS4.0.7.0.XPKCN:user bootconfig ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0"
DLKM_OUT="$OUT/vendor_dlkm_618_v7.img"
DLKM_UUID=dcb3819c-a714-58d0-b489-c9bffff30c3f
TIMESTAMP=1230768000
BLOCK_SIZE=4096
REMOVED='qcom_q6v5_pas.ko goodix_core.ko'

normal_avb="$OUT/vendor_boot_618_phase2c_v7_avb.img"
capture_avb="$OUT/vendor_boot_618_phase2c_v7_capture_avb.img"

for f in "$STOCK_VENDOR_BOOT" "$STOCK_CFG/vendor_dlkm_fs_config" \
         "$STOCK_CFG/vendor_dlkm_file_contexts" "$K90_DLKM_KO" \
         "$V6_ROOT/normal/work/modules/modules.load" \
         "$V6_ROOT/capture/work/modules/modules.load" \
         "$OUT/vendor_boot_618_phase2c_v6.img" \
         "$OUT/vendor_boot_618_phase2c_v6_capture.img"; do
  test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done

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

rm -rf "$V7_ROOT"
mkdir -p "$V7_ROOT/evidence"
rm -f "$normal_avb" "$capture_avb" "$DLKM_OUT"

sha_expect "$K90_DLKM_KO" dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab
sha_expect "$V6_ROOT/normal/work/modules/qcom_q6v5_pas.ko" c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41
sha_expect "$V6_ROOT/normal/work/modules/goodix_core.ko" 2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c
sha_expect "$V6_ROOT/capture/work/modules/qcom_q6v5_pas.ko" c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41
sha_expect "$V6_ROOT/capture/work/modules/goodix_core.ko" 2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c

echo "[1/7] build second-stage vendor_dlkm (3 modules, pure EROFS)"
DLKM_WORK="$V7_ROOT/vendor_dlkm/work"
DLKM_EVID="$V7_ROOT/vendor_dlkm/evidence"
DLKM_ROOT="$DLKM_WORK/root"
mkdir -p "$DLKM_ROOT/lib/modules" "$DLKM_EVID"

cp "$K90_DLKM_KO" "$DLKM_ROOT/lib/modules/k90_dlkm_ready.ko"
cp "$V6_ROOT/normal/work/modules/qcom_q6v5_pas.ko" "$DLKM_ROOT/lib/modules/qcom_q6v5_pas.ko"
cp "$V6_ROOT/normal/work/modules/goodix_core.ko" "$DLKM_ROOT/lib/modules/goodix_core.ko"
printf 'k90_dlkm_ready.ko\nqcom_q6v5_pas.ko\ngoodix_core.ko\n' > "$DLKM_ROOT/lib/modules/modules.load"
printf 'k90_dlkm_ready.ko:\nqcom_q6v5_pas.ko:\ngoodix_core.ko:\n' > "$DLKM_ROOT/lib/modules/modules.dep"

python3 - "$V6_ROOT/normal/work/modules/modules.alias" \
  "$DLKM_ROOT/lib/modules/modules.alias" "$DLKM_EVID/modules_alias_filter.txt" <<'PY'
import sys
src, dst, report = sys.argv[1:4]
allowed = {'k90_dlkm_ready', 'qcom_q6v5_pas', 'goodix_core'}
kept, dropped = [], []
for line in open(src):
    stripped = line.rstrip('\n')
    if not stripped or stripped.startswith('#'):
        kept.append(stripped)
        continue
    parts = stripped.split()
    if len(parts) != 3 or parts[0] != 'alias':
        raise SystemExit('unexpected alias line: ' + stripped)
    if parts[2] in allowed:
        kept.append(stripped)
    else:
        dropped.append(stripped)
with open(dst, 'w') as f:
    f.write('\n'.join(kept) + '\n')
with open(report, 'w') as f:
    f.write('kept=%d dropped=%d\n' % (sum(1 for x in kept if x.startswith('alias ')), len(dropped)))
    for line in dropped:
        f.write('DROPPED ' + line + '\n')
print('vendor_dlkm modules.alias kept=%d dropped=%d' %
      (sum(1 for x in kept if x.startswith('alias ')), len(dropped)))
PY

python3 - "$V6_ROOT/normal/work/modules/modules.softdep" \
  "$DLKM_ROOT/lib/modules/modules.softdep" "$DLKM_EVID/modules_softdep_filter.txt" <<'PY'
import sys
src, dst, report = sys.argv[1:4]
allowed = {'k90_dlkm_ready', 'qcom_q6v5_pas', 'goodix_core'}
kept, dropped = [], []
for line in open(src):
    stripped = line.rstrip('\n')
    if not stripped or stripped.startswith('#'):
        kept.append(stripped)
        continue
    parts = stripped.split()
    if len(parts) < 3 or parts[0] != 'softdep':
        raise SystemExit('unexpected softdep line: ' + stripped)
    mod = parts[1]
    deps = [p for p in parts[2:] if p not in ('pre:', 'post:')]
    if mod in allowed:
        kept.append(stripped)
    else:
        dropped.append(stripped)
        if any(d in allowed for d in deps):
            raise SystemExit('unexpected cross-module softdep: ' + stripped)
with open(dst, 'w') as f:
    f.write('\n'.join(kept) + '\n')
with open(report, 'w') as f:
    f.write('kept=%d dropped=%d\n' % (sum(1 for x in kept if x.startswith('softdep ')), len(dropped)))
    for line in dropped:
        f.write('DROPPED ' + line + '\n')
print('vendor_dlkm modules.softdep kept=%d dropped=%d' %
      (sum(1 for x in kept if x.startswith('softdep ')), len(dropped)))
PY

python3 - "$STOCK_CFG/vendor_dlkm_fs_config" "$DLKM_EVID/vendor_dlkm_fs_config" \
  "fs" "$DLKM_ROOT/lib/modules/k90_dlkm_ready.ko" \
  "$DLKM_ROOT/lib/modules/qcom_q6v5_pas.ko" "$DLKM_ROOT/lib/modules/goodix_core.ko" \
  "$DLKM_ROOT/lib/modules/modules.load" "$DLKM_ROOT/lib/modules/modules.dep" \
  "$DLKM_ROOT/lib/modules/modules.alias" "$DLKM_ROOT/lib/modules/modules.softdep" <<'PY'
import os, sys
stock, dst, kind = sys.argv[1:4]
required = sys.argv[4:]
# The caller passes source paths; map them to the image layout.
image_paths = ['/lib/modules/' + os.path.basename(p) for p in required]
target = set(image_paths)
lines = open(stock).read().splitlines()
kept = []
if kind == 'fs':
    for line in lines:
        if line and not line.startswith('#') and line.split()[0] in target:
            continue
        kept.append(line)
    for path in sorted(target):
        kept.append('%s 0 0 0644' % path)
else:
    import re
    def unescape(s):
        return re.sub(r'\\(.)', r'\1', s)
    for line in lines:
        if line and not line.startswith('#'):
            parts = line.split()
            if len(parts) >= 2 and unescape(parts[0]) in target:
                continue
        kept.append(line)
    for path in sorted(target):
        esc = re.sub(r'([.^$+()|\[\]{}*?\\])', r'\\\1', path)
        kept.append('%s u:object_r:vendor_file:s0' % esc)
open(dst, 'w').write('\n'.join(kept) + '\n')
PY

python3 - "$STOCK_CFG/vendor_dlkm_file_contexts" "$DLKM_EVID/vendor_dlkm_file_contexts" \
  "contexts" "$DLKM_ROOT/lib/modules/k90_dlkm_ready.ko" \
  "$DLKM_ROOT/lib/modules/qcom_q6v5_pas.ko" "$DLKM_ROOT/lib/modules/goodix_core.ko" \
  "$DLKM_ROOT/lib/modules/modules.load" "$DLKM_ROOT/lib/modules/modules.dep" \
  "$DLKM_ROOT/lib/modules/modules.alias" "$DLKM_ROOT/lib/modules/modules.softdep" <<'PY'
import os, re, sys
stock, dst, kind = sys.argv[1:4]
required = sys.argv[4:]
target = {'/lib/modules/' + os.path.basename(p) for p in required}
def unescape(s):
    return re.sub(r'\\(.)', r'\1', s)
kept = []
for line in open(stock).read().splitlines():
    if line and not line.startswith('#'):
        parts = line.split()
        if len(parts) >= 2 and unescape(parts[0]) in target:
            continue
    kept.append(line)
for path in sorted(target):
    esc = re.sub(r'([.^$+()|\[\]{}*?\\])', r'\\\1', path)
    kept.append('%s u:object_r:vendor_file:s0' % esc)
open(dst, 'w').write('\n'.join(kept) + '\n')
PY

chmod 755 "$DLKM_WORK" "$DLKM_ROOT" "$DLKM_ROOT/lib" "$DLKM_ROOT/lib/modules"
chmod 644 "$DLKM_ROOT/lib/modules/"*

"$MKFS" -zlz4hc -b "$BLOCK_SIZE" -T "$TIMESTAMP" -U "$DLKM_UUID" --all-time --workers 2 \
  --mount-point=/ --fs-config-file="$DLKM_EVID/vendor_dlkm_fs_config" \
  --file-contexts="$DLKM_EVID/vendor_dlkm_file_contexts" "$DLKM_OUT" "$DLKM_ROOT" \
  > "$DLKM_EVID/mkfs.log" 2>&1
"$FSCK" "$DLKM_OUT" > "$DLKM_EVID/fsck.log" 2>&1
test ! -s "$DLKM_EVID/fsck.log"

rm -rf "$DLKM_WORK/extract"
"$FSCK" --extract="$DLKM_WORK/extract" --overwrite "$DLKM_OUT" > "$DLKM_EVID/extract.log" 2>&1
python3 - "$DLKM_ROOT" "$DLKM_WORK/extract" "$DLKM_EVID/extract_verify.txt" <<'PY'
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
    f.write('src_files=%d extracted_files=%d missing=%d extra=%d diff=%d\n' %
            (len(a), len(b), len(missing), len(extra), len(diff)))
    for k in missing + extra + diff:
        f.write(k + '\n')
    f.write('EXTRACT_HASH_VERIFY=%s\n' % ('FAIL' if (missing or extra or diff) else 'PASS'))
print(open(report).read(), end='')
if missing or extra or diff:
    raise SystemExit(1)
PY

file "$DLKM_OUT" > "$DLKM_EVID/image_type.txt" 2>&1
"$DUMP" -s "$DLKM_OUT" > "$DLKM_EVID/superblock.txt" 2>&1
for f in k90_dlkm_ready.ko qcom_q6v5_pas.ko goodix_core.ko modules.load modules.dep modules.alias modules.softdep; do
  "$DUMP" --path="/lib/modules/$f" "$DLKM_OUT"
done > "$DLKM_EVID/inodes.txt" 2>&1

python3 - "$DLKM_OUT" "$DUMP" "$DLKM_EVID/selinux_xattr.txt" \
  /lib/modules/k90_dlkm_ready.ko /lib/modules/qcom_q6v5_pas.ko /lib/modules/goodix_core.ko \
  /lib/modules/modules.load /lib/modules/modules.dep /lib/modules/modules.alias /lib/modules/modules.softdep <<'PY'
import subprocess, sys
image, dump, report = sys.argv[1:4]
paths = sys.argv[4:]
p = subprocess.run([sys.executable, '/home/kokomi/projects/k90kernel/out_phase2_boot/scripts/erofs_selinux_check.py',
                    '--image', image, '--dump', dump,
                    '--expected-label', 'u:object_r:vendor_file:s0'] + paths,
                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
open(report, 'w').write(p.stdout)
print(p.stdout, end='')
raise SystemExit(p.returncode)
PY

python3 - "$DLKM_ROOT/lib/modules/modules.load" "$DLKM_ROOT/lib/modules/modules.dep" <<'PY'
import sys
load = [l.strip() for l in open(sys.argv[1]) if l.strip()]
dep = [l.strip() for l in open(sys.argv[2]) if l.strip()]
expected = ['k90_dlkm_ready.ko', 'qcom_q6v5_pas.ko', 'goodix_core.ko']
assert load == expected, load
assert dep == [x + ':' for x in expected], dep
print('vendor_dlkm modules.load=exact-3 order=PASS; modules.dep=exact-3 empty-deps=PASS')
PY

{
  echo "image=$DLKM_OUT"
  echo "image_sha256=$(sha256sum "$DLKM_OUT" | awk '{print $1}')"
  echo "image_size=$(stat -c %s "$DLKM_OUT")"
  sha256sum "$DLKM_ROOT/lib/modules/"*.ko
  echo "fsck_rc=0"
  cat "$DLKM_EVID/extract_verify.txt"
  cat "$DLKM_EVID/modules_alias_filter.txt"
  cat "$DLKM_EVID/modules_softdep_filter.txt"
} > "$DLKM_EVID/validation.txt"

echo "[2/7] unpack stock and v6 reference payloads"
STOCK_WORK="$V7_ROOT/_stock_vendor"
unpack_image "$STOCK_VENDOR_BOOT" "$STOCK_WORK"

for variant in normal capture; do
  if [ "$variant" = normal ]; then
    EXPECTED=183
    INCLUDE_DUMPER=0
    V6_IMAGE="$OUT/vendor_boot_618_phase2c_v6.img"
    FINAL_AVB="$normal_avb"
    BASE_CMDLINE_V7="$BASE_CMDLINE"
  else
    EXPECTED=184
    INCLUDE_DUMPER=1
    V6_IMAGE="$OUT/vendor_boot_618_phase2c_v6_capture.img"
    FINAL_AVB="$capture_avb"
    BASE_CMDLINE_V7="$BASE_CMDLINE k90_boot_dumper.delay_sec=95"
  fi

  VROOT="$V7_ROOT/$variant"
  WORK="$VROOT/work"
  EVID="$VROOT/evidence"
  mkdir -p "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk" "$EVID/build"

  echo "[3/7] $variant: filter v6 metadata and stage $EXPECTED modules"
  SRC_META="$V6_ROOT/$variant/work/modules"
  unpack_image "$V6_IMAGE" "$WORK/v6_reference"
  cp -a "$SRC_META/." "$WORK/modules"
  for m in $REMOVED; do rm -f "$WORK/modules/$m"; done
  chmod 644 "$WORK/modules/"*

  python3 - "$SRC_META" "$WORK/modules" "$EXPECTED" "$EVID/metadata_filter.txt" <<'PY'
import os, sys
src, dst, expected, report = sys.argv[1:5]
expected = int(expected)
removed = {'qcom_q6v5_pas.ko', 'goodix_core.ko'}
removed_stems = {x[:-3] for x in removed}
removed_names = removed_stems

load = [l for l in open(os.path.join(src, 'modules.load')).read().splitlines() if l.strip()]
removed_load = [x for x in load if x in removed]
new_load = [x for x in load if x not in removed]
if len(new_load) != expected:
    raise SystemExit('load count %d != expected %d' % (len(new_load), expected))

dep_in = open(os.path.join(src, 'modules.dep')).read().splitlines()
dep_out = []
dep_removed = []
for line in dep_in:
    if not line.strip():
        continue
    lhs, rhs = line.split(':', 1)
    lhs_name = os.path.basename(lhs.strip())
    deps = [os.path.basename(x) for x in rhs.split()]
    if lhs_name in removed:
        dep_removed.append(lhs_name)
        continue
    bad = sorted(set(deps) & removed)
    if bad:
        raise SystemExit('remaining module %s depends on removed %s' % (lhs_name, bad))
    dep_out.append(line)

alias_in = open(os.path.join(src, 'modules.alias')).read().splitlines()
alias_out = []
alias_removed = []
for line in alias_in:
    stripped = line.strip()
    if stripped and not stripped.startswith('#') and stripped.split()[-1] in removed_names:
        alias_removed.append(stripped)
        continue
    alias_out.append(line)

softdep_in = open(os.path.join(src, 'modules.softdep')).read().splitlines()
softdep_out = []
softdep_removed = []
for line in softdep_in:
    stripped = line.strip()
    if not stripped or stripped.startswith('#'):
        softdep_out.append(line)
        continue
    parts = stripped.split()
    mod = parts[1] if len(parts) > 1 else ''
    deps = [p for p in parts[2:] if p not in ('pre:', 'post:')]
    if mod in removed_names:
        softdep_removed.append(stripped)
        continue
    bad = sorted(d for d in deps if d in removed_names)
    if bad:
        raise SystemExit('remaining module %s has softdep on removed %s' % (mod, bad))
    softdep_out.append(line)

if sorted(dep_removed) != ['goodix_core.ko', 'qcom_q6v5_pas.ko']:
    raise SystemExit('unexpected removed dep entries: %s' % dep_removed)
if len(dep_out) != expected:
    raise SystemExit('dep count %d != expected %d' % (len(dep_out), expected))
open(os.path.join(dst, 'modules.load'), 'w').write('\n'.join(new_load) + '\n')
open(os.path.join(dst, 'modules.dep'), 'w').write('\n'.join(dep_out) + '\n')
open(os.path.join(dst, 'modules.alias'), 'w').write('\n'.join(alias_out) + '\n')
open(os.path.join(dst, 'modules.softdep'), 'w').write('\n'.join(softdep_out) + '\n')
open(os.path.join(dst, 'modules.load.recovery'), 'w').write('\n'.join(new_load) + '\n')
with open(report, 'w') as f:
    f.write('expected=%d load=%d dep=%d alias=%d softdep=%d\n' %
            (expected, len(new_load), len(dep_out), len(alias_out), len(softdep_out)))
    f.write('removed_load=%s\n' % ','.join(removed_load))
    f.write('removed_dep=%s\n' % ','.join(sorted(dep_removed)))
    f.write('removed_alias_count=%d\n' % len(alias_removed))
    f.write('removed_softdep=%s\n' % ','.join(softdep_removed))
    for line in alias_removed:
        f.write('ALIAS_REMOVED ' + line + '\n')
print('metadata_rewritten count=%d load=%d dep=%d aliases=%d softdep=%d' %
      (expected, len(new_load), len(dep_out), len(alias_out), len(softdep_out)))
PY

  python3 - "$WORK/modules/modules.load" "$INCLUDE_DUMPER" <<'PY'
import sys
lines = [l.strip() for l in open(sys.argv[1]) if l.strip()]
include_dumper = int(sys.argv[2])
assert lines.count('eud.ko') == 1 and lines.count('dwc3-msm.ko') == 1
assert lines.index('eud.ko') < lines.index('dwc3-msm.ko')
if include_dumper:
    assert lines[0] == 'k90_boot_dumper.ko', lines[0]
else:
    assert 'k90_boot_dumper.ko' not in lines
assert 'qcom_q6v5_pas.ko' not in lines and 'goodix_core.ko' not in lines
print('module_order: first=%s eud_index=%d dwc3_index=%d' %
      (lines[0], lines.index('eud.ko') + 1, lines.index('dwc3-msm.ko') + 1))
PY

  echo "[4/7] $variant: reuse stock first stage + v6 fstab/bootconfig/DTB"
  cp -a "$STOCK_WORK/ramdisk/first_stage_ramdisk/." "$WORK/ramdisk/first_stage_ramdisk/"
  cp -a "$STOCK_WORK/ramdisk/lib/modules/modules.blocklist" "$WORK/ramdisk/lib/modules/modules.blocklist"
  cp "$WORK/v6_reference/ramdisk/first_stage_ramdisk/fstab.qcom" "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
  cp "$WORK/v6_reference/bootconfig" "$WORK/bootconfig_v7"
  cp "$WORK/v6_reference/ramdisk/first_stage_ramdisk/fstab.qcom" "$EVID/fstab_v6.qcom"
  cp "$WORK/bootconfig_v7" "$EVID/bootconfig_v7.txt"
  python3 - "$WORK/bootconfig_v7" "$STOCK_WORK/ramdisk/first_stage_ramdisk/fstab.qcom" \
    "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom" "$EVID/fstab_check.txt" <<'PY'
import sys
boot, stockp, curp, report = sys.argv[1:5]
boot_lines = open(boot).read().splitlines()
assert len(boot_lines) == 7, boot_lines
assert boot_lines[-1] == 'androidboot.selinux=permissive'
stock = open(stockp, 'rb').readlines()
cur = open(curp, 'rb').readlines()
assert len(stock) == len(cur)
changed = [i for i, (a, b) in enumerate(zip(stock, cur)) if a != b]
assert len(changed) == 2, changed
for i in changed:
    assert stock[i].startswith(b'vendor_dlkm') and b'/vendor_dlkm' in stock[i] and b',avb=vbmeta' in stock[i]
    assert cur[i] == stock[i].replace(b',avb=vbmeta', b'', 1)
    assert cur[i].rstrip().endswith(b'wait,slotselect,logical,first_stage_mount')
with open(report, 'w') as f:
    f.write('bootconfig_lines=7 last=androidboot.selinux=permissive\n')
    f.write('fstab_changed_lines=%s\n' % ','.join(str(i + 1) for i in changed))
    f.write('FSTAB_STOCK_MINUS_AVB=PASS\n')
print(open(report).read(), end='')
PY

  echo "[5/7] $variant: pack ramdisk/vendor_boot and verify payload"
  cp "$WORK/modules/modules.load" "$WORK/ramdisk/lib/modules/modules.load.recovery"
  cp -a "$WORK/modules/." "$WORK/ramdisk/lib/modules/"
  chmod 755 "$WORK/ramdisk" "$WORK/ramdisk/lib" "$WORK/ramdisk/lib/modules" "$WORK/ramdisk/first_stage_ramdisk"
  chmod 644 "$WORK/ramdisk/lib/modules/"* "$WORK/ramdisk/first_stage_ramdisk/fstab.qcom"
  (
    cd "$WORK/ramdisk"
    find first_stage_ramdisk lib -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --owner 0:0 --quiet > "$WORK/vendor_ramdisk_phase2c_v7.cpio"
  ) > "$EVID/cpio_pack.log" 2>&1
  lz4 -l -f -q "$WORK/vendor_ramdisk_phase2c_v7.cpio" "$WORK/vendor_ramdisk_phase2c_v7.lz4"
  lz4 -d -f -q "$WORK/vendor_ramdisk_phase2c_v7.lz4" "$WORK/vendor_ramdisk_phase2c_v7.roundtrip.cpio"
  cmp "$WORK/vendor_ramdisk_phase2c_v7.cpio" "$WORK/vendor_ramdisk_phase2c_v7.roundtrip.cpio"

  "$MKBOOTIMG" --vendor_boot "$WORK/vendor_boot_618_phase2c_v7.img" --header_version 4 \
    --pagesize 0x00001000 --base 0x00000000 --kernel_offset 0x00008000 \
    --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
    --dtb_offset 0x0000000001f00000 \
    --vendor_cmdline "$BASE_CMDLINE_V7" --board "" \
    --dtb "$STOCK_WORK/dtb" --vendor_bootconfig "$WORK/bootconfig_v7" \
    --ramdisk_type 1 --ramdisk_name "" \
    --vendor_ramdisk_fragment "$WORK/vendor_ramdisk_phase2c_v7.lz4" > "$EVID/mkbootimg_phase2c.log" 2>&1

  unpack_image "$WORK/vendor_boot_618_phase2c_v7.img" "$WORK/verify_vendor"
  "$UNPACK_BOOTIMG" --boot_img "$WORK/vendor_boot_618_phase2c_v7.img" --format=mkbootimg > "$EVID/vendor_boot_mkbootimg.txt" 2>&1
  cmp "$STOCK_WORK/dtb" "$WORK/verify_vendor/dtb"
  cmp "$WORK/bootconfig_v7" "$WORK/verify_vendor/bootconfig"
  cmp "$WORK/vendor_ramdisk_phase2c_v7.lz4" "$WORK/verify_vendor/vendor_ramdisk00"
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
    f.write('staged_files=%d extracted_files=%d missing=%d extra=%d diff=%d\n' %
            (len(a), len(b), len(missing), len(extra), len(diff)))
    f.write('RAMDISK_HASH_VERIFY=%s\n' % ('FAIL' if (missing or extra or diff) else 'PASS'))
print(open(report).read(), end='')
if missing or extra or diff:
    raise SystemExit(1)
PY

  echo "[6/7] $variant: add 96MiB AVB NONE footer and verify"
  cp "$WORK/vendor_boot_618_phase2c_v7.img" "$FINAL_AVB"
  "$AVBTOOL" add_hash_footer --image "$FINAL_AVB" \
    --partition_size "$PART_SIZE" --partition_name vendor_boot \
    --algorithm NONE --hash_algorithm sha256 \
    --prop "com.android.build.vendor_boot.fingerprint:$FINGERPRINT" \
    > "$EVID/build/avbtool.log" 2>&1
  test "$(stat -c %s "$FINAL_AVB")" -eq "$PART_SIZE"
  cmp -n "$(stat -c %s "$WORK/vendor_boot_618_phase2c_v7.img")" "$WORK/vendor_boot_618_phase2c_v7.img" "$FINAL_AVB"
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

  {
    echo "variant=$variant"
    echo "avb_sha256=$(sha256sum "$FINAL_AVB" | awk '{print $1}')"
    echo "avb_size=$(stat -c %s "$FINAL_AVB")"
    echo "pure_sha256=$(sha256sum "$WORK/vendor_boot_618_phase2c_v7.img" | awk '{print $1}')"
    echo "pure_size=$(stat -c %s "$WORK/vendor_boot_618_phase2c_v7.img")"
    echo "module_count=$(find "$WORK/verify_vendor/ramdisk/lib/modules" -maxdepth 1 -type f -name '*.ko' | wc -l)"
    echo "expected_module_count=$EXPECTED"
    echo "modules_load_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
    echo "modules_dep_lines=$(wc -l < "$WORK/verify_vendor/ramdisk/lib/modules/modules.dep")"
    echo "modules_load_first_line=$(head -n1 "$WORK/verify_vendor/ramdisk/lib/modules/modules.load")"
    echo "modules_load_dumper_count=$(grep -cx 'k90_boot_dumper.ko' "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" || true)"
    echo "qcom_q6v5_pas_present=$(test -e "$WORK/verify_vendor/ramdisk/lib/modules/qcom_q6v5_pas.ko" && echo yes || echo no)"
    echo "goodix_core_present=$(test -e "$WORK/verify_vendor/ramdisk/lib/modules/goodix_core.ko" && echo yes || echo no)"
    echo "eud_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/eud.ko" | awk '{print $1}')"
    echo "dwc3_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/lib/modules/dwc3-msm.ko" | awk '{print $1}')"
    echo "fstab_sha256=$(sha256sum "$WORK/verify_vendor/ramdisk/first_stage_ramdisk/fstab.qcom" | awk '{print $1}')"
    echo "bootconfig_lines=$(wc -l < "$WORK/verify_vendor/bootconfig")"
    echo "bootconfig_last_line=$(tail -n1 "$WORK/verify_vendor/bootconfig")"
    echo "dtb_cmp_vs_stock=PASS"
    echo "fstab_cmp_vs_v6=PASS"
    echo "bootconfig_cmp_vs_v6=PASS"
    echo "modules_load_recovery_cmp=$(cmp -s "$WORK/verify_vendor/ramdisk/lib/modules/modules.load" "$WORK/verify_vendor/ramdisk/lib/modules/modules.load.recovery" && echo PASS || echo FAIL)"
    echo "metadata_filter:"
    sed 's/^/  /' "$EVID/metadata_filter.txt"
    echo "cmdline_ramoops=$(grep -o 'ramoops[^ ]*' "$EVID/vendor_boot_mkbootimg.txt" | tr '\n' ' ' || true)"
    if [ "$INCLUDE_DUMPER" -eq 1 ]; then
      echo "cmdline_dumper_delay=$(grep -o 'k90_boot_dumper.delay_sec=[0-9]*' "$EVID/vendor_boot_mkbootimg.txt" 2>/dev/null | head -n1 || true)"
    fi
  } > "$EVID/phase2c_validation.txt"

  cp "$WORK/vendor_boot_618_phase2c_v7.img" "$VROOT/vendor_boot_618_phase2c_v7.img"
done

echo "[7/7] record deliverable hashes"
(cd "$OUT" && sha256sum "$(basename "$normal_avb")" "$(basename "$capture_avb")" "$(basename "$DLKM_OUT")") > "$V7_ROOT/evidence/images.sha256"
stat -c '%s %n' "$normal_avb" "$capture_avb" "$DLKM_OUT" > "$V7_ROOT/evidence/sizes.txt"

chmod 755 "$V7_ROOT" "$V7_ROOT/evidence" "$V7_ROOT/vendor_dlkm" "$V7_ROOT/vendor_dlkm/evidence" \
  "$V7_ROOT/normal" "$V7_ROOT/normal/evidence" "$V7_ROOT/capture" "$V7_ROOT/capture/evidence"
chmod 644 "$V7_ROOT/evidence/"* "$V7_ROOT/vendor_dlkm/evidence/"* "$V7_ROOT/normal/evidence/"* "$V7_ROOT/capture/evidence/"*
chmod 644 "$normal_avb" "$capture_avb" "$DLKM_OUT"

cat "$V7_ROOT/evidence/images.sha256"
cat "$V7_ROOT/evidence/sizes.txt"
echo "PHASE2C_V7_PACKAGE=PASS"
