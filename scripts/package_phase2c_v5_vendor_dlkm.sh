#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Build the minimal 6.18 vendor_dlkm image for Phase 2C-v5.
# It contains exactly one no-op module (k90_dlkm_ready.ko) and no AVB footer.
# The matching fstab change removes avb=vbmeta from the two vendor_dlkm lines.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_ROOT="$(cd "$OUT/.." && pwd)"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
MKFS="$PROJECT_ROOT/rom/tools/erofs-tools-bin/mkfs.erofs"
FSCK="$PROJECT_ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
DUMP="$PROJECT_ROOT/rom/tools/erofs-tools-bin/dump.erofs"
STOCK_CFG="$PROJECT_ROOT/rom/unpacked/config"
KO="$EXECROOT/bazel-out/k8-fastbuild/bin/k90/stubs/k90_dlkm_ready/k90_dlkm_ready.ko"
VROOT="$OUT/phase2c_v5/vendor_dlkm"
WORK="$VROOT/work"
EVID="$VROOT/evidence"
ROOT="$WORK/root"
PURE="$OUT/vendor_dlkm_618_min.img"
UUID=dcb3819c-a714-58d0-b489-c9bffff30c3f
TIMESTAMP=1230768000
BLOCK_SIZE=4096

rm -rf "$WORK"
mkdir -p "$ROOT/lib/modules" "$EVID"
test -f "$KO"

echo "[1/5] Stage the single no-op module and module metadata"
cp "$KO" "$ROOT/lib/modules/k90_dlkm_ready.ko"
printf 'k90_dlkm_ready.ko\n' > "$ROOT/lib/modules/modules.load"
printf 'k90_dlkm_ready.ko:\n' > "$ROOT/lib/modules/modules.dep"
: > "$ROOT/lib/modules/modules.alias"
: > "$ROOT/lib/modules/modules.softdep"
chmod 755 "$WORK" "$ROOT" "$ROOT/lib" "$ROOT/lib/modules"
chmod 644 "$ROOT/lib/modules/k90_dlkm_ready.ko" "$ROOT/lib/modules/modules."{load,dep,alias,softdep}

cp "$STOCK_CFG/vendor_dlkm_fs_config" "$EVID/vendor_dlkm_fs_config"
cp "$STOCK_CFG/vendor_dlkm_file_contexts" "$EVID/vendor_dlkm_file_contexts"
printf '/lib/modules/k90_dlkm_ready.ko 0 0 0644\n' >> "$EVID/vendor_dlkm_fs_config"
cat >> "$EVID/vendor_dlkm_file_contexts" <<'EOF'
/lib/modules/k90_dlkm_ready.ko u:object_r:vendor_file:s0
/lib/modules/modules.load u:object_r:vendor_file:s0
/lib/modules/modules.dep u:object_r:vendor_file:s0
/lib/modules/modules.alias u:object_r:vendor_file:s0
/lib/modules/modules.softdep u:object_r:vendor_file:s0
EOF

echo "[2/5] Build pure EROFS image (lz4hc, 4096-byte blocks, stock contexts/fs_config)"
rm -f "$PURE"
"$MKFS" -zlz4hc -b "$BLOCK_SIZE" -T "$TIMESTAMP" -U "$UUID" --all-time --workers 2 \
  --mount-point=/ --fs-config-file="$EVID/vendor_dlkm_fs_config" \
  --file-contexts="$EVID/vendor_dlkm_file_contexts" "$PURE" "$ROOT" \
  > "$EVID/mkfs.log" 2>&1
"$FSCK" "$PURE" > "$EVID/fsck.log" 2>&1

echo "[3/5] Independent extract and hash check"
rm -rf "$WORK/extract"
"$FSCK" --extract="$WORK/extract" --overwrite "$PURE" > "$EVID/extract.log" 2>&1
python3 - "$ROOT" "$WORK/extract" <<'PY' | tee "$EVID/extract_verify.txt"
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
print("src_files=%d extracted_files=%d missing=%d extra=%d diff=%d" % (len(a), len(b), len(missing), len(extra), len(diff)))
if missing or extra or diff:
    raise SystemExit("EXTRACT_HASH_VERIFY=FAIL")
print("EXTRACT_HASH_VERIFY=PASS")
PY

echo "[4/5] Inspect EROFS and SELinux xattrs"
export PATH="$PATH"
file "$PURE" > "$EVID/image_type.txt" 2>&1
"$DUMP" -s "$PURE" > "$EVID/superblock.txt" 2>&1
for f in /lib/modules/k90_dlkm_ready.ko /lib/modules/modules.load /lib/modules/modules.dep /lib/modules/modules.alias /lib/modules/modules.softdep; do
  "$DUMP" --path="$f" "$PURE"
done > "$EVID/inodes.txt" 2>&1
grep -E 'Xattr size: 16|Uid: 0   Gid: 0  Access: 0644|Path : /lib/modules' "$EVID/inodes.txt" > "$EVID/xattr_perms_check.txt"
test "$(grep -c 'Xattr size: 16' "$EVID/inodes.txt")" -eq 5
test "$(grep -c 'Access: 0644' "$EVID/inodes.txt")" -eq 5
echo "XATTR_PERMS_CHECK=PASS"

echo "[5/5] Record hashes and size"
sha256sum "$PURE" "$ROOT/lib/modules/k90_dlkm_ready.ko" > "$EVID/images.sha256"
stat -c '%s %n' "$PURE" > "$EVID/sizes.txt"
printf 'modules_load_lines=%s\n' "$(wc -l < "$ROOT/lib/modules/modules.load")" > "$EVID/validation.txt"
printf 'modules_load=%s\n' "$(cat "$ROOT/lib/modules/modules.load")" >> "$EVID/validation.txt"
printf 'module_count=%s\n' "$(find "$ROOT" -name '*.ko' -type f | wc -l)" >> "$EVID/validation.txt"
printf 'fsck_rc=0\n' >> "$EVID/validation.txt"
cat "$EVID/images.sha256"
cat "$EVID/validation.txt"
echo "PHASE2C_V5_VENDOR_DLKM=PASS"
