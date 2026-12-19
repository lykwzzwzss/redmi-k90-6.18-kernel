#!/usr/bin/env bash
# Phase 2C-v18 offline boot image packaging with built-in KernelSU.
# Reproduces the Phase 1 boot layout: 96 MiB, header_version=4, empty cmdline,
# empty ramdisk, AVB Algorithm=NONE, sha256 hash, stock AVB properties.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT="$ROOT/out_phase2_boot"
OUT_DIR="$OUT/phase2c_v18"
EVID="$OUT_DIR/evidence"
WORK="$OUT_DIR/work"
AOSP=/home/kokomi/kernel_work/android17-6.18
MKBOOTIMG=/home/kokomi/.local/bin/mkbootimg
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
IMAGE="$AOSP/bazel-bin/common/kernel_aarch64/Image"
BUILD_INFO="$EVID/build/build_artifacts_v18.txt"
OLD_AVB="$ROOT/out_phase1_boot/boot_618_avb.img"
OLD_PURE="$ROOT/out_phase1_boot/boot_618.img"
OUT_AVB="$OUT/boot_618_v18_ksu_avb.img"
OUT_PURE="$OUT_DIR/boot_618_v18_ksu.img"
PART_SIZE=100663296
FINGERPRINT="Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys"
OLD_AVB_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
OLD_PURE_SHA=e8b5edff3dcc2e9a8175f16f6c5e9e75d6d7aa4080f2586bd399ddd8e8626052
V17_KERNEL_SHA=563ce1109fbd7814dcba0361637168a13a3fa56450feae5eaaf01df5805916d2

test "$ROOT" = "/home/kokomi/projects/k90kernel"
test "$OUT_DIR" = "$ROOT/out_phase2_boot/phase2c_v18"
test "$WORK" = "$OUT_DIR/work"

mkdir -p "$EVID/boot" "$WORK"

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2; exit 1
  fi
}

sha_expect "$OLD_AVB" "$OLD_AVB_SHA"
sha_expect "$OLD_PURE" "$OLD_PURE_SHA"
test -f "$IMAGE"
test -f "$BUILD_INFO"
BUILD_IMAGE_SHA=$(awk -F= '$1=="image_sha256"{print $2}' "$BUILD_INFO")
test -n "$BUILD_IMAGE_SHA"
sha_expect "$IMAGE" "$BUILD_IMAGE_SHA"

rm -f "$OUT_AVB" "$OUT_PURE"
rm -rf "$WORK/boot_v17" "$WORK/boot_v18" "$WORK/boot_avb_verify" "$WORK/boot_header_check"
mkdir -p "$WORK/boot_v17" "$WORK/boot_v18" "$WORK/boot_header_check"
: > "$WORK/boot_header_check/empty_ramdisk"

echo '[1/5] unpack the immutable v17 boot image and record its header'
"$UNPACK" --boot_img "$OLD_PURE" --out "$WORK/boot_v17" > "$EVID/boot/v17_boot_unpack.txt" 2>&1
"$UNPACK" --boot_img "$OLD_PURE" --format=mkbootimg > "$EVID/boot/v17_boot_mkbootimg.txt" 2>&1
test "$(stat -c %s "$WORK/boot_v17/ramdisk")" -eq 0
cmp "$WORK/boot_v17/kernel" "/home/kokomi/kernel_work/dist_android17_618/Image"
sha_expect "$WORK/boot_v17/kernel" "$V17_KERNEL_SHA"

echo '[2/5] pack the new KSU Image with the exact Phase 1 boot layout'
"$MKBOOTIMG" --header_version 4 --kernel "$IMAGE" --ramdisk "$WORK/boot_header_check/empty_ramdisk" --cmdline '' -o "$OUT_PURE" > "$EVID/boot/mkbootimg_boot_v18.log" 2>&1
"$UNPACK" --boot_img "$OUT_PURE" --out "$WORK/boot_v18" > "$EVID/boot/v18_boot_unpack.txt" 2>&1
"$UNPACK" --boot_img "$OUT_PURE" --format=mkbootimg > "$EVID/boot/v18_boot_mkbootimg.txt" 2>&1
cmp "$IMAGE" "$WORK/boot_v18/kernel"
test "$(stat -c %s "$WORK/boot_v18/ramdisk")" -eq 0
sha_expect "$WORK/boot_v18/kernel" "$BUILD_IMAGE_SHA"

echo '[3/5] verify header fields and that only the kernel payload changed'
python3 - "$OLD_PURE" "$OUT_PURE" "$IMAGE" "$EVID/boot/boot_header_compare.txt" <<'PY'
import struct, sys, hashlib
old = open(sys.argv[1], 'rb').read()
new = open(sys.argv[2], 'rb').read()
image = open(sys.argv[3], 'rb').read()

def fields(x):
    return {
        'magic': x[:8],
        'kernel_size': struct.unpack_from('<I', x, 8)[0],
        'ramdisk_size': struct.unpack_from('<I', x, 12)[0],
        'os_version': struct.unpack_from('<I', x, 16)[0],
        'header_size': struct.unpack_from('<I', x, 20)[0],
        'reserved': x[24:40],
        'header_version': struct.unpack_from('<I', x, 40)[0],
        'cmdline': x[44:1580],
        'signature_size': struct.unpack_from('<I', x, 1580)[0],
    }
a, b = fields(old), fields(new)
assert a['magic'] == b['magic'] == b'ANDROID!'
assert a['header_version'] == b['header_version'] == 4
assert b['cmdline'] == b'\x00' * 1536
assert b['ramdisk_size'] == 0 and len(new) > b['kernel_size']
assert b['kernel_size'] == len(image)
assert hashlib.sha256(new[4096:4096 + b['kernel_size']]).hexdigest() == hashlib.sha256(image).hexdigest()
for key in a:
    if key == 'kernel_size':
        assert a[key] != b[key]
    else:
        assert a[key] == b[key], (key, a[key], b[key])
# The 4 KiB header page must be identical except kernel_size (bytes 8..11).
# The kernel starts at 4096; the remaining 1536-byte zero tail must match too.
diffs = [i for i, (x, y) in enumerate(zip(old[:4096], new[:4096])) if x != y]
assert diffs and min(diffs) >= 8 and max(diffs) <= 11, diffs[:20]
old_tail = old[4096 + a['kernel_size']:]
new_tail = new[4096 + b['kernel_size']:]
assert old_tail == new_tail and old_tail == b'\x00' * len(old_tail), (len(old_tail), len(new_tail))
assert len(old_tail) == 1536, len(old_tail)
with open(sys.argv[4], 'w') as f:
    f.write('old_boot=%s\n' % sys.argv[1])
    f.write('old_size=%d old_kernel_size=%d old_ramdisk_size=%d old_header_version=%d\n' % (len(old), a['kernel_size'], a['ramdisk_size'], a['header_version']))
    f.write('new_boot=%s\n' % sys.argv[2])
    f.write('new_size=%d new_kernel_size=%d new_ramdisk_size=%d new_header_version=%d\n' % (len(new), b['kernel_size'], b['ramdisk_size'], b['header_version']))
    f.write('new_kernel_sha256=%s\n' % hashlib.sha256(image).hexdigest())
    f.write('kernel_payload_matches_image=PASS\n')
    f.write('header_fields_cmdline_ramdisk_avb_layout_only_kernel_size_diff=PASS\n')
    f.write('header_page_diff_offsets=' + ','.join(str(x) for x in diffs) + '\n')
    f.write('kernel_offset=4096\n')
    f.write('post_kernel_zero_padding=%d\n' % len(new_tail))
    f.write('post_kernel_padding_unchanged=PASS\n')
    f.write('BOOT_HEADER_ONLY_KERNEL_CHANGED=PASS\n')
print(open(sys.argv[4]).read(), end='')
PY

echo '[4/5] add the verified 96 MiB AVB hash footer with all three stock boot props'
cp "$OUT_PURE" "$OUT_AVB"
"$AVBTOOL" add_hash_footer --image "$OUT_AVB" \
  --partition_size "$PART_SIZE" --partition_name boot \
  --algorithm NONE --hash_algorithm sha256 \
  --prop com.android.build.boot.os_version:15 \
  --prop "com.android.build.boot.fingerprint:$FINGERPRINT" \
  --prop com.android.build.boot.security_patch:2026-11-01 \
  > "$EVID/boot/avbtool_boot_v18.log" 2>&1
test "$(stat -c %s "$OUT_AVB")" -eq "$PART_SIZE"
cmp -n "$(stat -c %s "$OUT_PURE")" "$OUT_PURE" "$OUT_AVB"
"$AVBTOOL" info_image --image "$OUT_AVB" > "$EVID/boot/boot_v18_avb.info.txt" 2>&1
grep -Eq '^Algorithm:[[:space:]]+NONE$' "$EVID/boot/boot_v18_avb.info.txt"
grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$EVID/boot/boot_v18_avb.info.txt"
grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$EVID/boot/boot_v18_avb.info.txt"
grep -Erq '^[[:space:]]+Partition Name:[[:space:]]+boot$' "$EVID/boot/boot_v18_avb.info.txt"
grep -Fq "Prop: com.android.build.boot.os_version -> '15'" "$EVID/boot/boot_v18_avb.info.txt"
grep -Fq "Prop: com.android.build.boot.fingerprint -> '$FINGERPRINT'" "$EVID/boot/boot_v18_avb.info.txt"
grep -Fq "Prop: com.android.build.boot.security_patch -> '2026-11-01'" "$EVID/boot/boot_v18_avb.info.txt"

rm -rf "$WORK/boot_avb_verify"; mkdir -p "$WORK/boot_avb_verify"
cp "$OUT_AVB" "$WORK/boot_avb_verify/boot.img"
"$AVBTOOL" verify_image --image "$WORK/boot_avb_verify/boot.img" > "$EVID/boot/boot_v18_avb.verify.txt" 2>&1
grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$EVID/boot/boot_v18_avb.verify.txt"
grep -Fq 'boot: Successfully verified sha256 hash of' "$EVID/boot/boot_v18_avb.verify.txt"

echo '[5/5] record final boot artifacts and ensure the v17 boot is untouched'
{
  echo 'variant=boot_v18_ksu'
  echo "kernel_source=$IMAGE"
  echo "kernel_sha256=$(sha256sum "$IMAGE" | awk '{print $1}')"
  echo "kernel_size=$(stat -c %s "$IMAGE")"
  echo "boot_pure=$OUT_PURE"
  echo "boot_pure_size=$(stat -c %s "$OUT_PURE")"
  echo "boot_pure_sha256=$(sha256sum "$OUT_PURE" | awk '{print $1}')"
  echo "boot_avb=$OUT_AVB"
  echo "boot_avb_size=$(stat -c %s "$OUT_AVB")"
  echo "boot_avb_sha256=$(sha256sum "$OUT_AVB" | awk '{print $1}')"
  echo "old_boot_pure_sha256=$OLD_PURE_SHA"
  echo "old_boot_avb_sha256=$OLD_AVB_SHA"
  echo 'header_version=4'
  echo 'cmdline=empty'
  echo 'ramdisk=empty'
  echo 'avb_algorithm=NONE'
  echo 'avb_hash=sha256'
  echo 'avb_partition_size=100663296'
  echo "avb_props=os_version=15,fingerprint=$FINGERPRINT,security_patch=2026-11-01"
} > "$EVID/boot/boot_v18_hashes.txt"
cat "$EVID/boot/boot_v18_hashes.txt"

sha_expect "$OLD_AVB" "$OLD_AVB_SHA"
sha_expect "$OLD_PURE" "$OLD_PURE_SHA"
echo 'PHASE2C_V18_BOOT_PACKAGE=PASS'
