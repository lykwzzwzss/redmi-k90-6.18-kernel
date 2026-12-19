#!/usr/bin/env bash
# Phase 2C-v18 final offline verification (KernelSU built-in + v18 baseline + battery candidate).
# No device access. This script only reads the AOSP tree/out and the delivered images.
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
cd "$ROOT"
OUT=out_phase2_boot
OUT_DIR="$OUT/phase2c_v18"
E="$OUT_DIR/evidence"
FV="$E/final_verify"
TMPDIR=/tmp/phase2c_v18_final_verify
TMP="$TMPDIR/final_verification_phase2c_v18.txt"
FINAL_ROOT="$ROOT/final_verification_phase2c_v18.txt"
FINAL_EVID="$E/final_verification_phase2c_v18.txt"
AOSP=/home/kokomi/kernel_work/android17-6.18
EXECROOT="$AOSP/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main"
BIN="$EXECROOT/bazel-out/k8-fastbuild/bin"
GKI_ROOT="$BIN/common/kernel_aarch64"
AVBTOOL="$AOSP/prebuilts/kernel-build-tools/linux_musl-x86/bin/avbtool"
UNPACK=/home/kokomi/.local/bin/unpack_bootimg
FSCK="$ROOT/rom/tools/erofs-tools-bin/fsck.erofs"
UPSTREAM_KSU=/home/kokomi/kernel_work/KernelSU-v3.3.1-src
KSU_COPY="$AOSP/common/drivers/kernelsu"
KSU_IMAGE="$BIN/common/kernel_aarch64/Image"
KSU_CONFIG="$BIN/common/kernel_aarch64_config/out_dir/.config"
KSU_VMLINUX="$BIN/common/kernel_aarch64/vmlinux"
KSU_SYSTEMMAP="$BIN/common/kernel_aarch64/System.map"
KSU_MODULES_BUILTIN="$BIN/common/kernel_aarch64/modules.builtin"
SUNPERF_CONFIG="$BIN/soc-repo/sun_perf_config/out_dir/.config"
V17_AVB="$OUT/vendor_boot_618_phase2c_v17_avb.img"
V17_PURE="$OUT/phase2c_v17/vendor_boot_618_phase2c_v17.img"
V17_ROOT="$OUT/phase2c_v17"
DLKM="$OUT/vendor_dlkm_618_v7.img"
STOCK_DTB="$OUT/phase2c_v7/_stock_vendor/dtb"
BOOT_AVB="$OUT/boot_618_v18_ksu_avb.img"
BOOT_PURE="$OUT_DIR/boot_618_v18_ksu.img"
BASE_AVB="$OUT/vendor_boot_618_phase2c_v18_avb.img"
BASE_PURE="$OUT_DIR/vendor_boot_618_phase2c_v18.img"
CAND_AVB="$OUT/vendor_boot_618_phase2c_v18_battery_candidate_avb.img"
CAND_PURE="$OUT_DIR/vendor_boot_618_phase2c_v18_battery_candidate.img"
V17_BOOT_AVB="$ROOT/out_phase1_boot/boot_618_avb.img"
V17_BOOT_PURE="$ROOT/out_phase1_boot/boot_618.img"
REPORT="$OUT_DIR/PHASE2C_V18_REPORT.md"
KSU_PATCH="$OUT_DIR/phase2c_v18_ksu_integration.patch"
KSU_PIN_DIFF="$E/ksu/kernelsu_v3.3.1_version_pin.diff"
QTI_FIX_DIFF="$E/battery/qti_battery_charger_6.18_fwnode_api_fix.diff"
DTB_DIFF="$E/dtb/dtb_battery_status.diff"
KERNEL_BUILD_LOG="$OUT/phase2c_v18_build.log"
MODULE_BUILD_LOG="$OUT/phase2c_v18_module_build.log"
BOOT_PKG_LOG="$OUT/phase2c_v18_boot_package.log"
VENDOR_PKG_LOG="$OUT/phase2c_v18_vendor_package.log"
STAGE_BASE_EXTRA="$E/standalone_extra_v18_baseline.tsv"
STAGE_CAND_EXTRA="$E/standalone_extra_v18_battery_candidate.tsv"
MERGED_BASE_EXTRA="$E/merged_extra_v18_baseline.tsv"
MERGED_CAND_EXTRA="$E/merged_extra_v18_battery_candidate.tsv"

BOOT_AVB_SHA=5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0
BOOT_PURE_SHA=b6187b934eacf48c979f698eca0fb8db528084e83d700520736b7bbd56b6925d
BASE_AVB_SHA=c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8
BASE_PURE_SHA=04ee1eebcada2ea79d6d3c00bbb2ed6ffb927d5bc34a83e5320edcdc8894ae70
CAND_AVB_SHA=5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec
CAND_PURE_SHA=7501f3d880be5e9a7e1e02c3976182cde9c7b0164a2e662cd07d1d352ae9896a
KERNEL_IMAGE_SHA=1164b6fd0ba31fb363b62af95b41a671f5f7f1be8efc9a4bf55b2172cab6c123
KERNEL_CONFIG_SHA=002ced95d9c3c5cd7d36adc5dcf7360ef1a1ebb93d2b002b6561e75df8964c9e
KERNEL_VMLINUX_SHA=ed096363ca6aee84a5b5cfb781c07622e233a9942d6118208158daa93d137dd6
KERNEL_SYSTEMMAP_SHA=12b8043fcb0211e4886353c44c8364f8ab03e5e4f5288614154174701d39c75b
SUNPERF_CONFIG_SHA=8c3ef37575cfd0686e2883f14785fb9262ee27ac449b5bfa2694155b1bac1f94
KERNEL_BUILD_LOG_SHA=6a4a555a443b89a23a8891bf56e011804530bf77583622fa3d27d60eac71f0b0
MODULE_BUILD_LOG_SHA=dfed9c851c2e984e49186b30a653b5e67df656996ed2b85ffc196ef7700d635f
BOOT_PKG_LOG_SHA=6568e6e6969ab576a0f1a23abb7d7093122af24d861ac2e8681a920ac8bfb12c
VENDOR_PKG_LOG_SHA=5148f4dab1be7bb6086dc2d3e0beedd2d8ae56707e67430840c4fe38697d23a9
V17_MODULES_SHA=491856dace64dd7d3356d56186d7c2add674e5e79794040e9e6b291be484fa13
KSU_SOURCE_MANIFEST_SHA=4f858ca50b5f5d1a2aa42c7706d4eaa201f722703e3e3bc3e9e368d3ef01e3eb
KSU_COPY_MANIFEST_SHA=2c056f14ae6e09a43cdb31e1395a6db2c27a3845c9db06e78ed975a9523ba97e
KSU_PATCH_SHA=dad271eb3b6c39e878d860a04985fe68b651b71a24802c42a0b535d6b4db695f
KSU_PIN_DIFF_SHA=a7e4f7f690c10e3e7d4773386f381be21b8d08a6594109f2fb65a0a0ebfaedab
QTI_FIX_DIFF_SHA=0bd9678b8a8e5a3ff1ed703cf5ae2987f2fc06ed154f821cdacd4b58a8815b53
DTB_DIFF_SHA=51a6aabc256c3eca553552785a817e537e6638088c411b6435337af8135a3770
V17_AVB_SHA=edb7e4d8537dea517b05decdd79331a879f4f5283325d0e6147d4504e9a75cfd
V17_PURE_SHA=be83d493a7bc121adb0556bf770983e2d40548bad16e8c8029917638bac92e5c
V17_BOOT_AVB_SHA=72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de
V17_BOOT_PURE_SHA=e8b5edff3dcc2e9a8175f16f6c5e9e75d6d7aa4080f2586bd399ddd8e8626052
V17_DTB_SHA=1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924
DLKM_SHA=a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb
QEMU_BASE_RUN_SHA=ec6c34a6baf07e86a4eef334e69632b9cb69a2357fb4f5ddddffb81218f1157b
QEMU_CAND_RUN_SHA=e9e468331e02614ac4c21b5a9f824a27f2be13150c34eb1b010b3fa23a0d9805
QEMU_BASE_INITRD_SHA=2d5c4e852506933cc5df3bfd8fde591135faf628d5dcca78a98d5906abc119c7
QEMU_CAND_INITRD_SHA=5ad9238960c59e43f590ee787e82bcb8e4c1c83cbc5da8579ba42cb2700f1447
NEW_PON_SHA=1c1b9b58a1db151a62500ccd8187fbc041f91957112a60113d05d8222fae7712
NEW_REBOOT_SHA=0b374421b1164801095f787b6e89b6c295f0ebe5d8a52a084d64152c406c9e55
NEW_QTI_SHA=8a18bf84002c493f26d253d78ee0c2fdfee85eba31c3fbf591c02d6b2be47854
GOODIX_CORE_SHA=2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c
MSM_DRM_SHA=b4e7cfa525485e6ae1470347ec568e3a517445176da9778fc1beb489c1f992fd
MSM_KGSL_SHA=7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad
QRTR_SMD_SHA=5dd9a91c1fd4062218a9a9134f3dba86aa64160be012f9766a9b161ff677753b
QCOM_VA_SHA=a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f
NVMEM_SDAM_SHA=d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817
WORK="$OUT_DIR/work"
GOODIX_AUDIT_MD_SHA=bca24ee8844106b1fa11ae13fd80fca73a0ae52531b4c5c154ad3839d700ca03
BATTERY_AUDIT_MD_SHA=1c7dee7e644797008d49aa664e7d9291ae38a98545bd9eee83369cfe5d2e3e18
KSU_AUDIT_MD_SHA=9bb9815e767199d6311e729278248a0fc7f1e198ccf87014c766f184f75f627c
REPORT_SHA=b82d29d09aa32f04a853f7dad3b6b1024fcf091bd31592c7cb6c1097db07ee27

test "$TMPDIR" = "/tmp/phase2c_v18_final_verify"
test "$FV" = "$OUT_DIR/evidence/final_verify"
rm -rf "$TMPDIR" "$FV"
rm -f "$FINAL_ROOT" "$FINAL_EVID"
mkdir -p "$TMPDIR" "$FV"
exec > "$TMP" 2>&1

sha_expect() {
  local path="$1" expected="$2" actual
  actual=$(sha256sum "$path" | awk '{print $1}')
  if [ "$actual" != "$expected" ]; then
    echo "SHA256 MISMATCH: $path actual=$actual expected=$expected" >&2; exit 1
  fi
}

unpack_vendor() {
  local image="$1" dest="$2"
  rm -rf "$dest"; mkdir -p "$dest"
  "$UNPACK" --boot_img "$image" --out "$dest" > "$dest/unpack.log" 2>&1
  lz4 -d -f -q "$dest/vendor_ramdisk00" "$dest/vendor_ramdisk.cpio"
  mkdir -p "$dest/ramdisk"
  ( cd "$dest/ramdisk" && cpio -idmu --quiet < "$dest/vendor_ramdisk.cpio" ) > "$dest/cpio.log" 2>&1
}

check_zero_closure() {
  local log="$1" expected="$2"
  grep -Eq "^modules=$expected " "$log"
  grep -Fq 'UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0' "$log"
}

echo 'Phase 2C-v18 final offline verification'
echo "Time: $(date -Is)"
echo 'Scope: offline only; no adb/fastboot/flash/device access.'
echo 'NO_DEVICE_ACCESS=yes'
echo 'REAL_DEVICE_VALIDATION=PENDING'
echo
echo '## 1. KernelSU v3.3.1 source, integration, kernel config and built-in symbols'
test "$(git -C "$UPSTREAM_KSU" rev-parse HEAD)" = '0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d'
test "$(git -C "$UPSTREAM_KSU" describe --tags --always)" = 'v3.3.1'
test "$(git -C "$UPSTREAM_KSU" rev-parse --is-shallow-repository)" = 'true'
test -z "$(git -C "$UPSTREAM_KSU" status --porcelain)"
test ! -e "$KSU_COPY/.git"
test -z "$(find "$KSU_COPY" -type l -print -quit)"
test "$(find "$KSU_COPY" -type f | wc -l)" -eq 100
if diff -qr --exclude=uapi "$UPSTREAM_KSU/kernel" "$KSU_COPY" > "$FV/ksu_copy_diff.txt" 2>&1; then echo 'unexpected identical KernelSU copy' >&2; exit 1; fi
test "$(wc -l < "$FV/ksu_copy_diff.txt")" -eq 1
grep -Fq 'Kbuild' "$FV/ksu_copy_diff.txt"
diff -qr "$UPSTREAM_KSU/uapi" "$KSU_COPY/include/uapi" > "$FV/ksu_uapi_diff.txt" 2>&1
test ! -s "$FV/ksu_uapi_diff.txt"
grep -Fq 'ccflags-y += -DKSU_VERSION=32680' "$KSU_COPY/Kbuild"
test "$(grep -c -- '-DKSU_VERSION=16' "$KSU_COPY/Kbuild" || true)" -eq 0
sha_expect "$E/ksu/kernelsu_v3.3.1_source.sha256" "$KSU_SOURCE_MANIFEST_SHA"
sha_expect "$E/ksu/kernelsu_copied_tree.sha256" "$KSU_COPY_MANIFEST_SHA"
grep -Fq 'obj-$(CONFIG_KSU)' "$AOSP/common/drivers/Makefile"
grep -Fq 'source "drivers/kernelsu/Kconfig"' "$AOSP/common/drivers/Kconfig"
grep -Fq '"CONFIG_KSU": "y"' "$AOSP/soc-repo/configs/sun_perf.bzl"
cmp "$E/pre_v18/gki_defconfig" "$AOSP/common/arch/arm64/configs/gki_defconfig"
sha_expect "$E/pre_v18/gki_defconfig" 887059725669bb5a8abe54386a3ed2d92438e94515b9132ce47f0883f4f10563
sha_expect "$KSU_CONFIG" "$KERNEL_CONFIG_SHA"
grep -q '^CONFIG_KSU=y$' "$KSU_CONFIG"
grep -q '^# CONFIG_KSU_DEBUG is not set$' "$KSU_CONFIG"
diff -u "$E/pre_v18/kernel_aarch64.config" "$KSU_CONFIG" > "$FV/kernel_aarch64.config.diff" || true
test "$(grep -c '^+[^+]' "$FV/kernel_aarch64.config.diff" || true)" -eq 8
test "$(grep -c '^+$' "$FV/kernel_aarch64.config.diff" || true)" -eq 1
test "$(grep -c '^-[^-]' "$FV/kernel_aarch64.config.diff" || true)" -eq 0
grep -Fq '+CONFIG_KSU=y' "$FV/kernel_aarch64.config.diff"
sha_expect "$SUNPERF_CONFIG" "$SUNPERF_CONFIG_SHA"
diff -u "$E/pre_v18/sun_perf.config" "$SUNPERF_CONFIG" > "$FV/sun_perf.config.diff" || true
test "$(grep -c '^+[^+]' "$FV/sun_perf.config.diff" || true)" -eq 8
test "$(grep -c '^+$' "$FV/sun_perf.config.diff" || true)" -eq 1
test "$(grep -c '^-[^-]' "$FV/sun_perf.config.diff" || true)" -eq 0
grep -Fq '+CONFIG_KSU=y' "$FV/sun_perf.config.diff"
test "$(find "$BIN/common" -type f -name 'kernelsu.ko' | wc -l)" -eq 0
test "$(find "$WORK/ramdisk_baseline/lib/modules" -name 'kernelsu.ko' | wc -l)" -eq 0
test "$(find "$WORK/ramdisk_battery_candidate/lib/modules" -name 'kernelsu.ko' | wc -l)" -eq 0
grep -Fq 'kernel/drivers/kernelsu/kernelsu.ko' "$KSU_MODULES_BUILTIN"
sha_expect "$KSU_IMAGE" "$KERNEL_IMAGE_SHA"
sha_expect "$KSU_VMLINUX" "$KERNEL_VMLINUX_SHA"
sha_expect "$KSU_SYSTEMMAP" "$KERNEL_SYSTEMMAP_SHA"
test "$(grep -cE ' [tT] ksu_' "$KSU_SYSTEMMAP")" -eq 199
for sym in kernelsu_init ksu_supercall_handle_ioctl ksu_handle_execveat_ksud ksu_handle_setresuid ksu_lsm_hook ksu_handle_execve_sucompat ksu_handle_umount; do
  grep -Eq " [tT] $sym$" "$KSU_SYSTEMMAP"
done
grep -aFq 'KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu' "$KSU_IMAGE"
sha_expect "$KERNEL_BUILD_LOG" "$KERNEL_BUILD_LOG_SHA"
grep -Fq 'Build completed successfully, 21 total actions' "$KERNEL_BUILD_LOG"
grep -Fq 'Elapsed time: 845.400s' "$KERNEL_BUILD_LOG"
test "$(cat "$OUT/phase2c_v18_build.rc")" = '0'
sha_expect "$MODULE_BUILD_LOG" "$MODULE_BUILD_LOG_SHA"
grep -Fq 'Build completed successfully, 3 total actions' "$MODULE_BUILD_LOG"
test "$(cat "$OUT/phase2c_v18_module_build.rc")" = '0'
echo 'KernelSU copy (only Kbuild version pin differs):'; cat "$FV/ksu_copy_diff.txt"
echo 'KSU config delta:'; cat "$FV/kernel_aarch64.config.diff"
echo 'KSU symbols matched (global/local): 199; required symbols present; welcome=32680'
echo 'KSU source/config/build evidence=PASS'
echo
echo '## 2. Boot KSU image (96 MiB, header v4, empty cmdline/ramdisk, AVB NONE/sha256)'
sha_expect "$V17_BOOT_AVB" "$V17_BOOT_AVB_SHA"
sha_expect "$V17_BOOT_PURE" "$V17_BOOT_PURE_SHA"
sha_expect "$BOOT_PURE" "$BOOT_PURE_SHA"
sha_expect "$BOOT_AVB" "$BOOT_AVB_SHA"
test "$(stat -c %s "$BOOT_AVB")" -eq 100663296
rm -rf "$TMPDIR/boot_avb_dir"; mkdir -p "$TMPDIR/boot_avb_dir"
cp "$BOOT_AVB" "$TMPDIR/boot_avb_dir/boot.img"
"$AVBTOOL" verify_image --image "$TMPDIR/boot_avb_dir/boot.img" > "$FV/boot_avb_verify.txt" 2>&1
grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/boot_avb_verify.txt"
grep -Fq 'boot: Successfully verified sha256 hash of' "$FV/boot_avb_verify.txt"
"$AVBTOOL" info_image --image "$BOOT_AVB" > "$FV/boot_avb_info.txt" 2>&1
grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/boot_avb_info.txt"
grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/boot_avb_info.txt"
grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$FV/boot_avb_info.txt"
grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+boot$' "$FV/boot_avb_info.txt"
grep -Fq "Prop: com.android.build.boot.os_version -> '15'" "$FV/boot_avb_info.txt"
grep -Fq "Prop: com.android.build.boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$FV/boot_avb_info.txt"
grep -Fq "Prop: com.android.build.boot.security_patch -> '2026-11-01'" "$FV/boot_avb_info.txt"
BOOT_ORIG=$(awk -F: '/^Original image size:/{gsub(/[^0-9]/,"",$2); print $2}' "$FV/boot_avb_info.txt")
test "$BOOT_ORIG" = "$(stat -c %s "$BOOT_PURE")"
cmp -n "$(stat -c %s "$BOOT_PURE")" "$BOOT_PURE" "$BOOT_AVB"
rm -rf "$TMPDIR/boot"; mkdir -p "$TMPDIR/boot"
"$UNPACK" --boot_img "$BOOT_PURE" --out "$TMPDIR/boot" > "$FV/boot_unpack.txt" 2>&1
"$UNPACK" --boot_img "$BOOT_PURE" --format=mkbootimg > "$FV/boot_mkbootimg.txt" 2>&1
grep -Fq -- '--header_version 4' "$FV/boot_mkbootimg.txt"
grep -Fq -- "--cmdline ''" "$FV/boot_mkbootimg.txt"
test ! -s "$TMPDIR/boot/ramdisk"
sha_expect "$TMPDIR/boot/kernel" "$KERNEL_IMAGE_SHA"
python3 - "$V17_BOOT_PURE" "$BOOT_PURE" "$KSU_IMAGE" "$FV/boot_header_compare.txt" <<'PY'
import hashlib, struct, sys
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
assert b['ramdisk_size'] == 0
assert b['kernel_size'] == len(image)
assert hashlib.sha256(new[4096:4096 + b['kernel_size']]).hexdigest() == hashlib.sha256(image).hexdigest()
for key in a:
    if key == 'kernel_size':
        assert a[key] != b[key]
    else:
        assert a[key] == b[key], (key, a[key], b[key])
diffs = [i for i, (x, y) in enumerate(zip(old[:4096], new[:4096])) if x != y]
assert diffs and min(diffs) >= 8 and max(diffs) <= 11, diffs[:20]
old_tail = old[4096 + a['kernel_size']:]
new_tail = new[4096 + b['kernel_size']:]
assert old_tail == new_tail and old_tail == b'\x00' * len(old_tail), (len(old_tail), len(new_tail))
assert len(old_tail) == 1536, len(old_tail)
with open(sys.argv[4], 'w') as f:
    f.write('old_boot=%s\n' % sys.argv[1])
    f.write('old_size=%d old_kernel_size=%d new_size=%d new_kernel_size=%d\n' % (len(old), a['kernel_size'], len(new), b['kernel_size']))
    f.write('new_kernel_sha256=%s\n' % hashlib.sha256(image).hexdigest())
    f.write('kernel_payload_matches_image=PASS\n')
    f.write('header_fields_cmdline_ramdisk_only_kernel_size_diff=PASS\n')
    f.write('header_page_diff_offsets=' + ','.join(str(x) for x in diffs) + '\n')
    f.write('kernel_offset=4096\n')
    f.write('post_kernel_zero_padding=%d\n' % len(new_tail))
    f.write('post_kernel_padding_unchanged=PASS\n')
    f.write('BOOT_HEADER_ONLY_KERNEL_CHANGED=PASS\n')
print(open(sys.argv[4]).read(), end='')
PY
cat "$FV/boot_header_compare.txt"
sha_expect "$V17_BOOT_AVB" "$V17_BOOT_AVB_SHA"
sha_expect "$V17_BOOT_PURE" "$V17_BOOT_PURE_SHA"
echo 'BOOT_IMAGE_V18=PASS; AVB props preserved; only kernel payload changed vs v17 boot; v17 boot untouched'
echo
echo '## 3. v18 vendor_boot baseline (190) and battery candidate (191)'
sha_expect "$V17_AVB" "$V17_AVB_SHA"
sha_expect "$V17_PURE" "$V17_PURE_SHA"
sha_expect "$STOCK_DTB" "$V17_DTB_SHA"
sha_expect "$BASE_AVB" "$BASE_AVB_SHA"
sha_expect "$BASE_PURE" "$BASE_PURE_SHA"
sha_expect "$CAND_AVB" "$CAND_AVB_SHA"
sha_expect "$CAND_PURE" "$CAND_PURE_SHA"
test "$(stat -c %s "$BASE_PURE")" -eq 11460608
test "$(stat -c %s "$CAND_PURE")" -eq 11489280
test "$(stat -c %s "$BASE_AVB")" -eq 100663296
test "$(stat -c %s "$CAND_AVB")" -eq 100663296
for probe in base cand; do
  if [ "$probe" = base ]; then IMG="$BASE_AVB"; PURE="$BASE_PURE"; LABEL=baseline; else IMG="$CAND_AVB"; PURE="$CAND_PURE"; LABEL=battery_candidate; fi
  rm -rf "$TMPDIR/avb_$LABEL"; mkdir -p "$TMPDIR/avb_$LABEL"
  cp "$IMG" "$TMPDIR/avb_$LABEL/vendor_boot.img"
  "$AVBTOOL" verify_image --image "$TMPDIR/avb_$LABEL/vendor_boot.img" > "$FV/${LABEL}_avb_verify.txt" 2>&1
  grep -Fq 'Successfully verified footer and NONE vbmeta struct' "$FV/${LABEL}_avb_verify.txt"
  grep -Fq 'vendor_boot: Successfully verified sha256 hash of' "$FV/${LABEL}_avb_verify.txt"
  "$AVBTOOL" info_image --image "$IMG" > "$FV/${LABEL}_avb_info.txt" 2>&1
  grep -Eq '^Algorithm:[[:space:]]+NONE$' "$FV/${LABEL}_avb_info.txt"
  grep -Eq '^Image size:[[:space:]]+100663296 bytes$' "$FV/${LABEL}_avb_info.txt"
  grep -Eq '^[[:space:]]+Hash Algorithm:[[:space:]]+sha256$' "$FV/${LABEL}_avb_info.txt"
  grep -Eq '^[[:space:]]+Partition Name:[[:space:]]+vendor_boot$' "$FV/${LABEL}_avb_info.txt"
  grep -Fq "Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'" "$FV/${LABEL}_avb_info.txt"
  ORIG=$(awk -F: '/^Original image size:/{gsub(/[^0-9]/,"",$2); print $2}' "$FV/${LABEL}_avb_info.txt")
  test "$ORIG" = "$(stat -c %s "$PURE")"
  cmp -n "$(stat -c %s "$PURE")" "$PURE" "$IMG"
done
unpack_vendor "$V17_AVB" "$TMPDIR/v17base"
unpack_vendor "$BASE_AVB" "$TMPDIR/baseline"
unpack_vendor "$CAND_AVB" "$TMPDIR/candidate"
test "$(find "$TMPDIR/v17base/ramdisk" -type f | wc -l)" -eq 195
test "$(find "$TMPDIR/v17base/ramdisk/lib/modules" -maxdepth 1 -name '*.ko' | wc -l)" -eq 188
test "$(find "$TMPDIR/baseline/ramdisk" -type f | wc -l)" -eq 197
test "$(find "$TMPDIR/baseline/ramdisk/lib/modules" -maxdepth 1 -name '*.ko' | wc -l)" -eq 190
test "$(find "$TMPDIR/candidate/ramdisk" -type f | wc -l)" -eq 198
test "$(find "$TMPDIR/candidate/ramdisk/lib/modules" -maxdepth 1 -name '*.ko' | wc -l)" -eq 191
cmp "$STOCK_DTB" "$TMPDIR/v17base/dtb"
cmp "$STOCK_DTB" "$TMPDIR/baseline/dtb"
test "$(wc -l < "$TMPDIR/v17base/bootconfig")" -eq 7
test "$(tail -n1 "$TMPDIR/v17base/bootconfig")" = 'androidboot.selinux=permissive'
cmp "$TMPDIR/v17base/bootconfig" "$TMPDIR/baseline/bootconfig"
cmp "$TMPDIR/v17base/bootconfig" "$TMPDIR/candidate/bootconfig"
cmp "$TMPDIR/v17base/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/baseline/ramdisk/first_stage_ramdisk/fstab.qcom"
cmp "$TMPDIR/v17base/ramdisk/first_stage_ramdisk/fstab.qcom" "$TMPDIR/candidate/ramdisk/first_stage_ramdisk/fstab.qcom"
python3 "$OUT/scripts/phase2c_v18_battery_dtb.py" --stock-dtb "$STOCK_DTB" --out-dtb "$TMPDIR/dtb_candidate_check" --work-dir "$TMPDIR/dtb_check_blobs" --evidence-dir "$TMPDIR/dtb_check_evidence" --diff-out "$TMPDIR/dtb_check.diff" > "$FV/dtb_check.log" 2>&1
sha_expect "$TMPDIR/dtb_candidate_check" 1b4eaa5e1ff75c8113df46198191562eda2c7ba1d6cf9cc897f080fa2b21d284
cmp "$TMPDIR/dtb_candidate_check" "$TMPDIR/candidate/dtb"
test "$(grep -c '^+.*status = "okay";' "$TMPDIR/dtb_check.diff" || true)" -eq 8
test "$(grep -c '^-.*status = "disabled";' "$TMPDIR/dtb_check.diff" || true)" -eq 8
grep -Fq 'DTB_SEMANTIC_DIFF_ZERO_OTHER_CHANGES=PASS' "$TMPDIR/dtb_check_evidence/dtb_battery_status_verify.txt"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS' "$TMPDIR/dtb_check_evidence/dtb_battery_status_verify.txt"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS=yes' "$E/logs/image_battery_candidate.txt"
sha_expect "$V17_ROOT/evidence/v17_modules.sha256" "$V17_MODULES_SHA"
python3 - "$TMPDIR/v17base/ramdisk" "$TMPDIR/baseline/ramdisk" "$TMPDIR/candidate/ramdisk" "$V17_ROOT/evidence/v17_modules.sha256" "$FV" <<'PY'
import hashlib, os, sys
v17_root, base_root, cand_root, v17_manifest, fv = sys.argv[1:6]
def files(root):
    out = {}
    for dp, dn, fn in os.walk(root):
        for name in fn:
            p = os.path.join(dp, name)
            out[os.path.relpath(p, root)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
def ko(f):
    return {os.path.basename(k): v for k, v in f.items() if k.endswith('.ko')}
def lines(path):
    return open(path).read().splitlines()
v17, base, cand = files(v17_root), files(base_root), files(cand_root)
assert len(v17) == 195 and len(ko(v17)) == 188
assert len(base) == 197 and len(ko(base)) == 190
assert len(cand) == 198 and len(ko(cand)) == 191
assert set(base) - set(v17) == {'lib/modules/qcom-pon.ko', 'lib/modules/reboot-mode.ko'}
assert set(cand) - set(v17) == {'lib/modules/qcom-pon.ko', 'lib/modules/reboot-mode.ko', 'lib/modules/qti_battery_charger.ko'}
assert not (set(v17) - set(base)) and not (set(v17) - set(cand))
meta = {'lib/modules/modules.alias', 'lib/modules/modules.dep', 'lib/modules/modules.load', 'lib/modules/modules.load.recovery'}
changed_base = {k for k in v17 if base[k] != v17[k]}
changed_cand = {k for k in v17 if cand[k] != v17[k]}
assert changed_base == meta, sorted(changed_base ^ meta)
assert changed_cand == meta, sorted(changed_cand ^ meta)
for k, h in v17.items():
    if k.endswith('.ko'):
        assert base[k] == h and cand[k] == h, k
for k, h in ko(base).items():
    if k not in ('qcom-pon.ko', 'reboot-mode.ko'):
        assert ko(cand)[k] == h, k
want_old = {
    'msm_drm.ko': 'b4e7cfa525485e6ae1470347ec568e3a517445176da9778fc1beb489c1f992fd',
    'msm_kgsl.ko': '7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad',
    'qrtr-smd.ko': '5dd9a91c1fd4062218a9a9134f3dba86aa64160be012f9766a9b161ff677753b',
    'qcom_va_minidump.ko': 'a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f',
    'nvmem_qcom-spmi-sdam.ko': 'd7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817',
}
for k, h in want_old.items():
    assert ko(v17)[k] == h and ko(base)[k] == h and ko(cand)[k] == h, k
assert ko(base)['qcom-pon.ko'] == '1c1b9b58a1db151a62500ccd8187fbc041f91957112a60113d05d8222fae7712'
assert ko(base)['reboot-mode.ko'] == '0b374421b1164801095f787b6e89b6c295f0ebe5d8a52a084d64152c406c9e55'
assert ko(cand)['qti_battery_charger.ko'] == '8a18bf84002c493f26d253d78ee0c2fdfee85eba31c3fbf591c02d6b2be47854'
assert ko(cand)['qcom-pon.ko'] == ko(base)['qcom-pon.ko']
assert ko(cand)['reboot-mode.ko'] == ko(base)['reboot-mode.ko']
manifest = {}
for line in lines(v17_manifest):
    h, name = line.split()
    manifest[name] = h
assert len(manifest) == 188
assert manifest == ko(v17), 'v17 extracted modules differ from v17_modules.sha256'
v17load = lines(os.path.join(v17_root, 'lib/modules/modules.load'))
baseload = lines(os.path.join(base_root, 'lib/modules/modules.load'))
candload = lines(os.path.join(cand_root, 'lib/modules/modules.load'))
assert len(v17load) == 188 and len(baseload) == 190 and len(candload) == 191
assert baseload == lines(os.path.join(base_root, 'lib/modules/modules.load.recovery'))
assert candload == lines(os.path.join(cand_root, 'lib/modules/modules.load.recovery'))
assert [x for x in baseload if x in v17load] == v17load
assert [x for x in candload if x in v17load] == v17load
assert set(baseload) == set(ko(base)) and set(candload) == set(ko(cand))
assert baseload.index('reboot-mode.ko') < baseload.index('qcom-pon.ko') < baseload.index('pm8941-pwrkey.ko')
assert candload[:190] == baseload and candload[-1] == 'qti_battery_charger.ko'
assert candload.index('qti_battery_charger.ko') > candload.index('panel_event_notifier.ko') and candload.index('qti_battery_charger.ko') > candload.index('qti_pmic_glink.ko')
v17alias = set(lines(os.path.join(v17_root, 'lib/modules/modules.alias')))
basealias = set(lines(os.path.join(base_root, 'lib/modules/modules.alias')))
candalias = set(lines(os.path.join(cand_root, 'lib/modules/modules.alias')))
newaliases = {
    'alias of:N*T*Cqcom,pm8916-pon qcom_pon', 'alias of:N*T*Cqcom,pm8916-ponC* qcom_pon',
    'alias of:N*T*Cqcom,pm8941-pon qcom_pon', 'alias of:N*T*Cqcom,pm8941-ponC* qcom_pon',
    'alias of:N*T*Cqcom,pms405-pon qcom_pon', 'alias of:N*T*Cqcom,pms405-ponC* qcom_pon',
    'alias of:N*T*Cqcom,pm8998-pon qcom_pon', 'alias of:N*T*Cqcom,pm8998-ponC* qcom_pon',
    'alias of:N*T*Cqcom,pmk8350-pon qcom_pon', 'alias of:N*T*Cqcom,pmk8350-ponC* qcom_pon',
}
assert basealias - v17alias == newaliases
assert candalias - v17alias == newaliases
assert not any(line.endswith(' qti_battery_charger') for line in candalias), 'qti has alias unexpectedly'
v17dep = lines(os.path.join(v17_root, 'lib/modules/modules.dep'))
basedep = lines(os.path.join(base_root, 'lib/modules/modules.dep'))
canddep = lines(os.path.join(cand_root, 'lib/modules/modules.dep'))
assert len(v17dep) == 188 and len(basedep) == 190 and len(canddep) == 191
assert basedep[:188] == v17dep and canddep[:190] == basedep
assert basedep[-2:] == ['/lib/modules/reboot-mode.ko:', '/lib/modules/qcom-pon.ko: /lib/modules/reboot-mode.ko']
assert canddep[-1] == '/lib/modules/qti_battery_charger.ko: /lib/modules/panel_event_notifier.ko /lib/modules/qti_pmic_glink.ko'
assert open(os.path.join(v17_root, 'lib/modules/modules.softdep'), 'rb').read() == open(os.path.join(base_root, 'lib/modules/modules.softdep'), 'rb').read() == open(os.path.join(cand_root, 'lib/modules/modules.softdep'), 'rb').read()
assert open(os.path.join(v17_root, 'lib/modules/modules.blocklist'), 'rb').read() == open(os.path.join(base_root, 'lib/modules/modules.blocklist'), 'rb').read() == open(os.path.join(cand_root, 'lib/modules/modules.blocklist'), 'rb').read()
with open(os.path.join(fv, 'module_checks_v18.txt'), 'w') as f:
    f.write('v17_files=195 v17_modules=188\n')
    f.write('baseline_files=197 baseline_modules=190 added=qcom-pon.ko,reboot-mode.ko\n')
    f.write('candidate_files=198 candidate_modules=191 added=qcom-pon.ko,reboot-mode.ko,qti_battery_charger.ko\n')
    f.write('original_188_ko_byte_identical_to_v17=PASS\n')
    f.write('only_expected_files_added_and_only_metadata_changed=PASS\n')
    f.write('load_order_reboot-mode_lt_qcom-pon_lt_pm8941-pwrkey=PASS\n')
    f.write('qti_battery_charger appended after its direct deps=PASS\n')
    f.write('qti_has_no_module_alias=PASS\n')
    f.write('qcom-pon_has_10_of_aliases=PASS\n')
    f.write('metadata_softdep_blocklist_unchanged=PASS\n')
print(open(os.path.join(fv, 'module_checks_v18.txt')).read(), end='')
PY
cat "$FV/module_checks_v18.txt"
echo 'V18_VENDOR_IMAGE_PAYLOADS_AND_MODULE_METADATA=PASS'
echo
echo '## 4. standalone and merged module closures (190/193/191/194)'
python3 - "$OUT/phase2c_v14/evidence/phase1_v14_normal.tsv" "$TMPDIR/phase1_v18_image_backed.tsv" "$TMPDIR/v17base/ramdisk/lib/modules" "$FV" <<'PY'
import os, sys
src, dst, imgdir, fv = sys.argv[1:5]
out = []
replaced = []
for line in open(src):
    raw = line.rstrip('\n')
    if not raw or raw.startswith('filename\t'):
        out.append(raw); continue
    parts = raw.split('\t')
    if parts[0] in ('zram.ko', 'zsmalloc.ko'):
        abs_path = os.path.join(os.path.abspath(imgdir), parts[0])
        assert os.path.isfile(abs_path), abs_path
        parts[3] = abs_path
        replaced.append(parts[0])
    out.append('\t'.join(parts))
assert set(replaced) == {'zram.ko', 'zsmalloc.ko'}, replaced
open(dst, 'w').write('\n'.join(out) + '\n')
with open(os.path.join(fv, 'closure_inputs_v18.txt'), 'w') as f:
    f.write('phase1_tsv_source=%s\n' % os.path.abspath(src))
    f.write('phase1_tsv_image_backed=%s\n' % os.path.abspath(dst))
    f.write('replaced_with_shipped_v17_bytes=%s\n' % ','.join(sorted(replaced)))
    f.write('reason=zram.ko and zsmalloc.ko were rebuilt by the KSU kernel build; the images retain the v17 bytes per the 188-unchanged rule\n')
print(open(os.path.join(fv, 'closure_inputs_v18.txt')).read(), end='')
PY
python3 "$OUT/scripts/phase2_module_closure.py" --execroot "$EXECROOT" --phase1-tsv "$TMPDIR/phase1_v18_image_backed.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$STAGE_BASE_EXTRA" --out "$TMPDIR/closure_base_standalone" --gki-root "$GKI_ROOT" > "$FV/closure_base_standalone.log" 2>&1
check_zero_closure "$FV/closure_base_standalone.log" 190
python3 "$OUT/scripts/phase2_module_closure.py" --execroot "$EXECROOT" --phase1-tsv "$TMPDIR/phase1_v18_image_backed.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$MERGED_BASE_EXTRA" --out "$TMPDIR/closure_base_merged" --gki-root "$GKI_ROOT" > "$FV/closure_base_merged.log" 2>&1
check_zero_closure "$FV/closure_base_merged.log" 193
python3 "$OUT/scripts/phase2_module_closure.py" --execroot "$EXECROOT" --phase1-tsv "$TMPDIR/phase1_v18_image_backed.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$STAGE_CAND_EXTRA" --out "$TMPDIR/closure_cand_standalone" --gki-root "$GKI_ROOT" > "$FV/closure_cand_standalone.log" 2>&1
check_zero_closure "$FV/closure_cand_standalone.log" 191
python3 "$OUT/scripts/phase2_module_closure.py" --execroot "$EXECROOT" --phase1-tsv "$TMPDIR/phase1_v18_image_backed.tsv" --phase2-tsv "$OUT/phase2c_v14/evidence/empty_phase2.tsv" --extra-tsv "$MERGED_CAND_EXTRA" --out "$TMPDIR/closure_cand_merged" --gki-root "$GKI_ROOT" > "$FV/closure_cand_merged.log" 2>&1
check_zero_closure "$FV/closure_cand_merged.log" 194
sha_expect "$DLKM" "$DLKM_SHA"
rm -rf "$TMPDIR/vendor_dlkm"; mkdir -p "$TMPDIR/vendor_dlkm"
"$FSCK" --extract="$TMPDIR/vendor_dlkm" --overwrite "$DLKM" > "$FV/vendor_dlkm_extract.log" 2>&1
python3 - "$TMPDIR/closure_base_standalone/evidence/summary.json" "$TMPDIR/closure_base_standalone/evidence/final_modules.tsv" "$TMPDIR/closure_base_merged/evidence/summary.json" "$TMPDIR/closure_base_merged/evidence/final_modules.tsv" "$TMPDIR/closure_cand_standalone/evidence/summary.json" "$TMPDIR/closure_cand_standalone/evidence/final_modules.tsv" "$TMPDIR/closure_cand_merged/evidence/summary.json" "$TMPDIR/closure_cand_merged/evidence/final_modules.tsv" "$TMPDIR/baseline/ramdisk/lib/modules" "$TMPDIR/candidate/ramdisk/lib/modules" "$TMPDIR/vendor_dlkm/lib/modules" "$FV" <<'PY'
import hashlib, json, os, sys
args = sys.argv[1:13]
pairs = [('baseline_standalone', args[0], args[1], 190, 'base', False),
         ('baseline_merged', args[2], args[3], 193, 'base', True),
         ('candidate_standalone', args[4], args[5], 191, 'cand', False),
         ('candidate_merged', args[6], args[7], 194, 'cand', True)]
payload_base_dir, payload_cand_dir, dlkm_dir, fv = args[8:12]
def hmap(d):
    return {f: hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
def tsvmap(path):
    out = {}
    for line in open(path).read().splitlines()[1:]:
        p = line.split('\t')
        out[p[0]] = p[4]
    return out
base_payload = hmap(payload_base_dir)
cand_payload = hmap(payload_cand_dir)
dl = hmap(dlkm_dir)
assert len(base_payload) == 190 and len(cand_payload) == 191 and len(dl) == 3, (len(base_payload), len(cand_payload), len(dl))
assert dl['goodix_core.ko'] == '2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c'
for kind, spath, tpath, total, which, merged in pairs:
    j = json.load(open(spath))
    assert j['module_counts']['total'] == total, (kind, j['module_counts'])
    assert len(j['load_order']) == total, (kind, len(j['load_order']))
    assert j['unresolved_count'] == 0 and not j['unresolved'], kind
    assert j['crc_mismatch_count'] == 0 and not j['crc_mismatches'], kind
    assert not j['bad_vermagic'], kind
    assert j['undef_without_version_count'] == 0, kind
    assert j['duplicate_exports_count'] == 0, kind
    c = tsvmap(tpath)
    expected = (base_payload if which == 'base' else cand_payload).copy()
    if merged:
        expected.update(dl)
    assert c == expected, (kind, sorted(set(c) ^ set(expected)))
    lo = j['load_order']
    assert lo.index('qcom_smd.ko') < lo.index('qrtr.ko') < lo.index('qrtr-smd.ko'), kind
    # The closure's topological order is not the ramdisk load order; only the
    # mandatory reboot-mode -> qcom-pon relation is required here. The actual
    # ramdisk modules.load order is checked in section 3 above.
    assert lo.index('reboot-mode.ko') < lo.index('qcom-pon.ko'), kind
    if which == 'cand':
        i = lo.index('qti_battery_charger.ko')
        assert i > lo.index('panel_event_notifier.ko') and i > lo.index('qti_pmic_glink.ko'), kind
    print(kind, 'total', total, 'unresolved=0 crc=0 bad_vermagic=0 undef_no_version=0 duplicate_exports=0 final_set_equals_image_payload=PASS')
with open(os.path.join(fv, 'closure_checks_v18.txt'), 'w') as f:
    f.write('baseline_standalone=190 baseline_merged=193\n')
    f.write('candidate_standalone=191 candidate_merged=194\n')
    f.write('unresolved=0 crc_mismatch=0 bad_vermagic=0 undef_no_version=0 duplicate_exports=0\n')
    f.write('baseline_final_set_equals_image_payload=PASS\n')
    f.write('candidate_final_set_equals_image_payload=PASS\n')
    f.write('merged_final_sets_include_vendor_dlkm_3_modules=PASS\n')
    f.write('vendor_dlkm_extra_modules=' + ','.join(sorted(dl)) + '\n')
    f.write('qcom-pon/reboot-mode order and qti dependency order=PASS\n')
print(open(os.path.join(fv, 'closure_checks_v18.txt')).read(), end='')
PY
echo 'CLOSURE_190_193_191_194=PASS'
echo
echo '## 5. QEMU 6.18 smoke (190 baseline, 191 battery candidate)'
QEMU_BASE_LOG="$E/qemu/qemu_phase2c_v18_baseline_190.log"
QEMU_CAND_LOG="$E/qemu/qemu_phase2c_v18_battery_candidate_191.log"
QEMU_BASE_RUN="$E/qemu/qemu_phase2c_v18_baseline_190.run.txt"
QEMU_CAND_RUN="$E/qemu/qemu_phase2c_v18_battery_candidate_191.run.txt"
QEMU_BASE_VAL="$E/qemu/qemu_phase2c_v18_baseline_190.log.validation.txt"
QEMU_CAND_VAL="$E/qemu/qemu_phase2c_v18_battery_candidate_191.log.validation.txt"
QEMU_BASE_INITRD="$E/qemu/initramfs_phase2c_v18_baseline_190.cpio.gz"
QEMU_CAND_INITRD="$E/qemu/initramfs_phase2c_v18_battery_candidate_191.cpio.gz"
sha_expect "$QEMU_BASE_RUN" "$QEMU_BASE_RUN_SHA"
sha_expect "$QEMU_CAND_RUN" "$QEMU_CAND_RUN_SHA"
sha_expect "$QEMU_BASE_INITRD" "$QEMU_BASE_INITRD_SHA"
sha_expect "$QEMU_CAND_INITRD" "$QEMU_CAND_INITRD_SHA"
grep -Fq 'Smoke completed : True' "$QEMU_BASE_RUN"
grep -Fq 'Smoke completed : True' "$QEMU_CAND_RUN"
grep -Eq '^Modules PASS[[:space:]]*: 190$' "$QEMU_BASE_RUN"
grep -Eq '^Modules PASS[[:space:]]*: 191$' "$QEMU_CAND_RUN"
grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$QEMU_BASE_RUN"
grep -Eq '^Modules FAIL[[:space:]]*: 0$' "$QEMU_CAND_RUN"
grep -Eq '^Kernel findings[[:space:]]*: 0$' "$QEMU_BASE_RUN"
grep -Eq '^Kernel findings[[:space:]]*: 0$' "$QEMU_CAND_RUN"
grep -Fq 'VERDICT: PASS' "$QEMU_BASE_RUN"
grep -Fq 'VERDICT: PASS' "$QEMU_CAND_RUN"
grep -Fq "image_sha256=$KERNEL_IMAGE_SHA" "$QEMU_BASE_VAL"
grep -Fq "image_sha256=$KERNEL_IMAGE_SHA" "$QEMU_CAND_VAL"
grep -Fq 'KernelSU: welcome to KernelSU version 32680' "$QEMU_BASE_LOG"
grep -Fq 'KernelSU: welcome to KernelSU version 32680' "$QEMU_CAND_LOG"
grep -Fq '[SMOKE_DONE] pass=190 fail=0' "$QEMU_BASE_LOG"
grep -Fq '[SMOKE_DONE] pass=191 fail=0' "$QEMU_CAND_LOG"
test "$(grep -c -F '[SMOKE_MOD] PASS ' "$QEMU_BASE_LOG" || true)" -eq 190
test "$(grep -c -F '[SMOKE_MOD] PASS ' "$QEMU_CAND_LOG" || true)" -eq 191
test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$QEMU_BASE_LOG" || true)" -eq 0
test "$(grep -c -F '[SMOKE_MOD] FAIL ' "$QEMU_CAND_LOG" || true)" -eq 0
grep -Eq '^qcom_pon[[:space:]]' "$QEMU_BASE_LOG"
grep -Eq '^reboot_mode[[:space:]]' "$QEMU_BASE_LOG"
grep -Eq '^qcom_pon[[:space:]]' "$QEMU_CAND_LOG"
grep -Eq '^reboot_mode[[:space:]]' "$QEMU_CAND_LOG"
grep -Eq '^qti_battery_charger[[:space:]]' "$QEMU_CAND_LOG"
rm -rf "$TMPDIR/qemu_base_init" "$TMPDIR/qemu_cand_init"; mkdir -p "$TMPDIR/qemu_base_init" "$TMPDIR/qemu_cand_init"
gzip -dc "$QEMU_BASE_INITRD" | ( cd "$TMPDIR/qemu_base_init" && cpio -idmu --quiet )
gzip -dc "$QEMU_CAND_INITRD" | ( cd "$TMPDIR/qemu_cand_init" && cpio -idmu --quiet )
python3 - "$TMPDIR/qemu_base_init/modules" "$TMPDIR/baseline/ramdisk/lib/modules" "$TMPDIR/qemu_cand_init/modules" "$TMPDIR/candidate/ramdisk/lib/modules" "$FV" <<'PY'
import hashlib, os, sys
qb, ib, qc, ic, fv = sys.argv[1:6]
def hmap(d):
    return {f: hashlib.sha256(open(os.path.join(d, f), 'rb').read()).hexdigest() for f in os.listdir(d) if f.endswith('.ko')}
for label, qdir, idir, count in (('baseline', qb, ib, 190), ('candidate', qc, ic, 191)):
    q, i = hmap(qdir), hmap(idir)
    assert len(q) == count and len(i) == count, (label, len(q), len(i))
    assert q == i, label
    assert open(os.path.join(qdir, 'load.order')).read() == open(os.path.join(idir, 'modules.load')).read(), label
    print(label, 'initramfs_modules', count, 'payload_hashes_and_load_order=PASS')
with open(os.path.join(fv, 'qemu_checks_v18.txt'), 'w') as f:
    f.write('baseline=190 PASS/0 FAIL; candidate=191 PASS/0 FAIL\n')
    f.write('both_logs_have_KSU_builtin_version_32680=PASS\n')
    f.write('baseline_and_candidate_qcom_pon_reboot_mode_loaded=PASS\n')
    f.write('candidate_qti_battery_charger_loaded=PASS\n')
    f.write('initramfs_module_hashes_equal_image_payloads=PASS\n')
    f.write('initramfs_load_order_equals_image_modules.load=PASS\n')
    f.write('QEMU only validates module load and KSU init; it does not exercise pmic/ADSP/charger hardware\n')
PY
cat "$FV/qemu_checks_v18.txt"
echo 'QEMU_190_191_SMOKE=PASS'
echo
echo '## 6. static audit reports, gating and report integrity'
GOODIX_MD="$E/goodix/goodix_static_audit.md"
BATTERY_MD="$E/battery/qti_battery_charger_audit.md"
KSU_MD="$E/ksu/kernelsu_v3.3.1_static_audit.md"
sha_expect "$GOODIX_MD" "$GOODIX_AUDIT_MD_SHA"
sha_expect "$BATTERY_MD" "$BATTERY_AUDIT_MD_SHA"
sha_expect "$KSU_MD" "$KSU_AUDIT_MD_SHA"
grep -Fq 'GOODIX_AUDIT_RESULT=PASS' "$GOODIX_MD"
grep -Fq 'BATTERY_AUDIT_RESULT=PASS' "$BATTERY_MD"
grep -Fq 'KSU_AUDIT_RESULT=PASS' "$KSU_MD"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS' "$BATTERY_MD"
test -f "$QTI_FIX_DIFF"
sha_expect "$QTI_FIX_DIFF" "$QTI_FIX_DIFF_SHA"
grep -Fq 'psy_cfg.of_node = bcdev->dev->of_node;' "$QTI_FIX_DIFF"
grep -Fq 'psy_cfg.fwnode = dev_fwnode(bcdev->dev);' "$QTI_FIX_DIFF"
grep -Fq 'psy_cfg.fwnode = dev_fwnode(bcdev->dev)' "$AOSP/soc-repo/drivers/power/supply/qti_battery_charger.c"
sha_expect "$QTI_FIX_DIFF" "$QTI_FIX_DIFF_SHA"
echo 'QTI_BATTERY_COMPILE_API_FIX_PRESENT=PASS'
echo 'Static audits: KSU=PASS GOODIX=PASS BATTERY=PASS (candidate remains gated by REQUIRES_USER_APPROVAL_FOR_DTB_STATUS)'
echo
echo '## 7. historical images and protected artifacts'
test "$(wc -l < "$E/pre_v18/prior_images.sha256")" -eq 84
if grep -q 'phase2c_v18\|boot_618_v18_ksu\|vendor_boot_618_phase2c_v18' "$E/pre_v18/prior_images.sha256"; then echo 'v18 artifact present in pre-v18 manifest' >&2; exit 1; fi
( cd "$ROOT" && sha256sum -c "$E/pre_v18/prior_images.sha256" ) > "$FV/prior_images_check_v18.txt"
test "$(grep -c ': OK$' "$FV/prior_images_check_v18.txt" || true)" -eq 84
test "$(grep -c 'FAILED' "$FV/prior_images_check_v18.txt" || true)" -eq 0
sha_expect "$V17_BOOT_AVB" "$V17_BOOT_AVB_SHA"
sha_expect "$V17_BOOT_PURE" "$V17_BOOT_PURE_SHA"
sha_expect "$V17_AVB" "$V17_AVB_SHA"
sha_expect "$V17_PURE" "$V17_PURE_SHA"
sha_expect "$DLKM" "$DLKM_SHA"
sha_expect "$STOCK_DTB" "$V17_DTB_SHA"
echo 'PRE_V18_IMAGES_84=PASS; v17 boot/vendor_boot/vendor_dlkm/stock_dtb untouched'
echo
echo '## 8. final artifact hashes and report integrity'
test -f "$REPORT"
sha_expect "$REPORT" "$REPORT_SHA"
grep -Fq 'NO_DEVICE_ACCESS=yes' "$REPORT"
grep -Fq 'REAL_DEVICE_VALIDATION=PENDING' "$REPORT"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS' "$REPORT"
grep -Fq '待用户批准' "$REPORT"
if grep -Fq 'APPROVED_TO_FLASH' "$REPORT"; then echo 'report contains forbidden APPROVED_TO_FLASH marker' >&2; exit 1; fi
sha_expect "$KSU_PATCH" "$KSU_PATCH_SHA"
sha_expect "$KSU_PIN_DIFF" "$KSU_PIN_DIFF_SHA"
sha_expect "$DTB_DIFF" "$DTB_DIFF_SHA"
sha_expect "$BOOT_PKG_LOG" "$BOOT_PKG_LOG_SHA"
sha_expect "$VENDOR_PKG_LOG" "$VENDOR_PKG_LOG_SHA"
grep -Fq 'REQUIRES_USER_APPROVAL_FOR_DTB_STATUS=yes' "$E/logs/image_battery_candidate.txt"
test -f "$E/phase2c_v18_validation.txt"
grep -Fq 'NO_DEVICE_ACCESS=yes' "$E/phase2c_v18_validation.txt"
grep -Fq 'REAL_DEVICE_VALIDATION=PENDING' "$E/phase2c_v18_validation.txt"
{
  echo 'Final v18 artifact SHA256 (sha256sum):'
  sha256sum "$BOOT_AVB" "$BOOT_PURE" "$BASE_AVB" "$BASE_PURE" "$CAND_AVB" "$CAND_PURE"
  sha256sum "$KSU_PATCH" "$KSU_PIN_DIFF" "$QTI_FIX_DIFF" "$DTB_DIFF"
  sha256sum "$REPORT" "$GOODIX_MD" "$BATTERY_MD" "$KSU_MD"
} | tee "$FV/final_artifacts.sha256"
echo 'REPORT_SHA256='"$REPORT_SHA"
echo 'FINAL_VERIFICATION_V18=PASS'
cp "$TMP" "$FINAL_ROOT"
cp "$TMP" "$FINAL_EVID"
chmod 644 "$FINAL_ROOT" "$FINAL_EVID"
