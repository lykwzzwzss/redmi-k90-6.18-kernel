#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# Package the Phase 2 6.18 USB/GLINK modules into vendor_dlkm with the
# stock EROFS and AVB-hashtree parameters.  Build artifacts and the Phase 1
# module set must already exist; this script never touches a device.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_ROOT="$(cd "$OUT/.." && pwd)"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
GKI_ROOT="$EXECROOT/bazel-out/k8-fastbuild/bin/common/kernel_aarch64_dist.runfiles/_main/common/kernel_aarch64"
AVB_BIN="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin"
AVBTOOL="$AVB_BIN/avbtool"
MKFS="$PROJECT_ROOT/rom/tools/erofs-tools-bin/mkfs.erofs"
FSCK="$PROJECT_ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
EXTRACT="$PROJECT_ROOT/rom/tools/erofs-tools-bin/extract.erofs"
STOCK="$PROJECT_ROOT/rom/unpacked/vendor_dlkm"
STOCK_CFG="$PROJECT_ROOT/rom/unpacked/config"
WORK="$OUT/work"
EVID="$OUT/evidence"
ROOT="$WORK/vendor_dlkm_root"
PURE="$OUT/vendor_dlkm_618.img"
AVB="$OUT/vendor_dlkm_618_avb.img"
UUID=dcb3819c-a714-58d0-b489-c9bffff30c3f
TIMESTAMP=1230768000
PART_SIZE=55922688
SALT=1c76278a856869ba00a95ee808a6ea424692c712276428ab29b2b2de05cad311
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"

export PATH="$AVB_BIN:$PATH"
rm -rf "$WORK/vendor_dlkm" "$ROOT" "$WORK/avb_verify" "$WORK/extract_verify"
mkdir -p "$WORK/vendor_dlkm/lib/modules" "$EVID/build"

echo "[1/6] Phase 1 (112) + Phase 2 (34) symbol closure"
python3 "$OUT/scripts/phase2_module_closure.py" \
  --execroot "$EXECROOT" \
  --phase1-tsv "$PROJECT_ROOT/out_phase1_boot/evidence/final_modules.tsv" \
  --phase2-tsv "$EVID/p2_new_modules.tsv" \
  --out "$OUT" \
  --gki-root "$GKI_ROOT" \
  --modules-out "$WORK/vendor_dlkm/lib/modules" | tee "$EVID/closure_run.txt"

echo "[2/6] Stage vendor_dlkm content"
mkdir -p "$ROOT/lib/modules" "$ROOT/etc"
cp -a "$STOCK/etc/." "$ROOT/etc/"
cp -a "$WORK/vendor_dlkm/lib/modules/." "$ROOT/lib/modules/"
cp -a "$STOCK/lib/modules/modules.blocklist" "$ROOT/lib/modules/modules.blocklist"
chmod 644 "$ROOT/lib/modules/"*
cp "$STOCK_CFG/vendor_dlkm_fs_config" "$EVID/vendor_dlkm_fs_config"
cp "$STOCK_CFG/vendor_dlkm_file_contexts" "$EVID/vendor_dlkm_file_contexts"
printf "/lib/modules/qcom_pd_mapper.ko 0 0 0644\n/lib/modules/qcom_pdr_msg.ko 0 0 0644\n" >> "$EVID/vendor_dlkm_fs_config"
printf "/lib/modules/qcom_pd_mapper\\.ko u:object_r:vendor_file:s0\n/lib/modules/qcom_pdr_msg\\.ko u:object_r:vendor_file:s0\n" >> "$EVID/vendor_dlkm_file_contexts"

echo "[3/6] Build EROFS image"
rm -f "$PURE"
"$MKFS" -zlz4hc -T "$TIMESTAMP" -U "$UUID" --all-time --workers 2 \
  --mount-point=/ --fs-config-file="$EVID/vendor_dlkm_fs_config" \
  --file-contexts="$EVID/vendor_dlkm_file_contexts" "$PURE" "$ROOT" \
  > "$EVID/build/vendor_dlkm_mkfs.log" 2>&1
"$FSCK" "$PURE" > "$EVID/build/vendor_dlkm_fsck.log" 2>&1

echo "[4/6] Add stock-aligned AVB hashtree footer"
cp "$PURE" "$AVB"
"$AVBTOOL" add_hashtree_footer --image "$AVB" \
  --partition_size "$PART_SIZE" --partition_name vendor_dlkm \
  --hash_algorithm sha256 --salt "$SALT" --fec_num_roots 2 \
  --algorithm NONE \
  --prop com.android.build.vendor_dlkm.os_version:15 \
  --prop "com.android.build.vendor_dlkm.fingerprint:$FINGERPRINT" \
  > "$EVID/build/vendor_dlkm_avb_add.log" 2>&1
"$AVBTOOL" info_image --image "$AVB" > "$EVID/vendor_dlkm_avb_info.txt"
mkdir -p "$WORK/avb_verify"
cp "$AVB" "$WORK/avb_verify/vendor_dlkm.img"
(cd "$WORK/avb_verify" && "$AVBTOOL" verify_image --image vendor_dlkm.img) \
  > "$EVID/vendor_dlkm_avb_verify.txt" 2>&1

echo "[5/6] Independent extract and SHA256 check"
mkdir -p "$WORK/extract_verify"
"$EXTRACT" -i "$AVB" -x -T 2 -o "$WORK/extract_verify" \
  > "$EVID/build/vendor_dlkm_extract.log" 2>&1
python3 - "$ROOT" "$WORK/extract_verify" <<"PY" | tee "$EVID/build/vendor_dlkm_extract_verify.txt"
import hashlib, os, sys
src, dst = sys.argv[1], sys.argv[2]

def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, "rb").read()).hexdigest()
    return out

root = None
for dp, dn, fn in os.walk(dst):
    if os.path.basename(dp) == "modules" and os.path.basename(os.path.dirname(dp)) == "lib":
        root = os.path.dirname(os.path.dirname(dp))
        break
if root is None:
    raise SystemExit("EXTRACT_ROOT_NOT_FOUND")
a, b = files(src), files(root)
missing = sorted(set(a) - set(b))
extra = sorted(set(b) - set(a))
diff = sorted(k for k in a if k in b and a[k] != b[k])
print("src_files=%d extracted_files=%d missing=%d extra=%d diff=%d" % (len(a), len(b), len(missing), len(extra), len(diff)))
if missing or extra or diff:
    raise SystemExit("EXTRACT_HASH_VERIFY=FAIL")
print("EXTRACT_HASH_VERIFY=PASS")
PY

echo "[6/6] Record hashes"
stat -c "%s %n" "$PURE" "$AVB" > "$EVID/vendor_dlkm_sizes.txt"
(cd "$OUT" && sha256sum vendor_dlkm_618.img vendor_dlkm_618_avb.img) > "$EVID/images.sha256"
cat "$EVID/images.sha256"
echo "PHASE2_VENDOR_DLKM_PACKAGE=PASS"
