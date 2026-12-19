#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# Standalone compile check for the clean-room drivers in re_drivers/.
# It never writes to the kernel tree and never invokes any kernel build
# system (the Android 6.18 tree is normally built with Bazel).  Sources are
# compiled with the 6.18 prebuilt clang against the 6.18.39 common headers
# plus the generated headers captured from the 6.18 Bazel build output.
#
# Output: re_drivers/logs/obj_<module>/*.o and re_drivers/logs/check_<module>.log
set -u

mod=${1:?usage: check_module.sh <mipps|mitee>}
ROOT=$(cd "$(dirname "$0")/.." && pwd)

CLANG=${CLANG:-/home/kokomi/kernel_work/android17-6.18/prebuilts/clang/host/linux-x86/clang-r596125/bin/clang}
K=${K:-/home/kokomi/kernel_work/android17-6.18/common}
HDR=${HDR:-/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64_headers_unpacked}
SOC=${SOC:-/home/kokomi/kernel_work/android17-6.18/soc-repo}

SRC=$ROOT/$mod/src
# Defaults preserve the historical layout; audit runs can redirect all
# objects and logs to /tmp with OBJ_DIR and LOG_FILE.
OUT=${OBJ_DIR:-$ROOT/logs/obj_$mod}
LOG=${LOG_FILE:-$ROOT/logs/check_$mod.log}
EXTRA_CFLAGS=${EXTRA_CFLAGS:-}

if [ ! -d "$SRC" ] || [ ! -x "$CLANG" ] || [ ! -d "$K/include" ] || [ ! -d "$HDR/include" ] || [ ! -d "$SOC/include" ]; then
	echo "missing source or toolchain: SRC=$SRC CLANG=$CLANG K=$K HDR=$HDR SOC=$SOC" | tee "$LOG"
	exit 2
fi

mkdir -p "$OUT"
: > "$LOG"
status=0
files=$(ls "$SRC"/*.c 2>/dev/null)
if [ -z "$files" ]; then
	echo "no .c files in $SRC" | tee -a "$LOG"
	exit 2
fi

RES=$($CLANG -print-resource-dir)
MODNAME=mipps_pd
[ "$mod" = mitee ] && MODNAME=mitee_dlkm

for f in $files; do
	b=$(basename "$f" .c)
	echo "=== $mod/$b.c" | tee -a "$LOG"
	"$CLANG" --target=aarch64-linux-gnu -std=gnu11 -nostdinc -isystem "$RES/include" \
		-isystem "$K/arch/arm64/include" -isystem "$HDR/arch/arm64/include/generated" \
		-isystem "$K/include" -isystem "$K/arch/arm64/include/uapi" -isystem "$K/include/uapi" \
		-isystem "$HDR/include/generated/uapi" -isystem "$HDR/arch/arm64/include/generated/uapi" \
		-isystem "$HDR/include" -isystem "$HDR/usr/include" -isystem "$SOC/include" \
		-I"$SRC" \
		-D__KERNEL__ -DMODULE -DKBUILD_MODNAME=\"$MODNAME\" \
		$EXTRA_CFLAGS \
		-include "$K/include/linux/compiler-version.h" \
		-include "$K/include/linux/kconfig.h" \
		-include "$K/include/linux/compiler_types.h" \
		-march=armv8-a -mgeneral-regs-only -mno-outline-atomics \
		-O2 -fno-PIC -fno-stack-protector -Wno-unused-value \
		-c "$f" -o "$OUT/$b.o" >> "$LOG" 2>&1
	rc=$?
	if [ $rc -ne 0 ]; then
		echo "FAIL rc=$rc" | tee -a "$LOG"
		status=1
	else
		echo "OK" | tee -a "$LOG"
	fi
done

if [ $status -eq 0 ]; then
	echo "ALL OK ($mod)" | tee -a "$LOG"
else
	echo "FAILED ($mod)" | tee -a "$LOG"
fi
exit $status
