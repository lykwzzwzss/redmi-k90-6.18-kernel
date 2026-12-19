#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0
# QEMU-only verification for /proc/k90_kmsg (UID 2000 read + cleanup).
set -euo pipefail

ROOT=/home/kokomi/projects/k90kernel
OUT_PHASE2="$ROOT/out_phase2_boot"
LIVE_ROOT="$OUT_PHASE2/phase2c_v12_live"
AOSP=/home/kokomi/kernel_work/android17-6.18
INIT_SRC="$ROOT/test_env/qemu_618/init_kmsg.c"
TOYBOX="$LIVE_ROOT/evidence/qemu_test/toybox"
PARSE_SCRIPT="$ROOT/test_env/qemu_618/parse_boot_log.py"
BASH_BIN="$AOSP/prebuilts/build-tools/linux-arm64/bin/bash"
LIBC_MUSL="$AOSP/prebuilts/build-tools/linux-arm64/lib64/libc_musl.so"
LIBCPP="$AOSP/prebuilts/build-tools/linux-arm64/lib64/libc++.so"
KERNEL_IMAGE="/home/kokomi/kernel_work/dist_android17_618/Image"

KO_DIR=""
LOAD_ORDER=""
OUT_DIR=""
EXPECTED=188
TIMEOUT_SEC=180

while [ $# -gt 0 ]; do
    case "$1" in
        --ko-dir) KO_DIR="$2"; shift 2 ;;
        --load-order) LOAD_ORDER="$2"; shift 2 ;;
        --out-dir) OUT_DIR="$2"; shift 2 ;;
        --expected-modules) EXPECTED="$2"; shift 2 ;;
        --timeout) TIMEOUT_SEC="$2"; shift 2 ;;
        -h|--help)
            echo "Usage: $0 --ko-dir <dir> --load-order <file> --out-dir <dir> [--expected-modules 188] [--timeout 180]"
            exit 0 ;;
        *) echo "Unknown arg: $1" >&2; exit 2 ;;
    esac
done

test -n "$KO_DIR" && test -n "$LOAD_ORDER" && test -n "$OUT_DIR"
for f in "$INIT_SRC" "$TOYBOX" "$PARSE_SCRIPT" "$BASH_BIN" "$LIBC_MUSL" "$LIBCPP" "$KERNEL_IMAGE"; do
    test -f "$f" || { echo "missing input: $f" >&2; exit 1; }
done
case "$OUT_DIR" in
    "$LIVE_ROOT"/evidence/qemu*) ;;
    *) echo "refusing OUT_DIR outside $LIVE_ROOT/evidence/qemu*: $OUT_DIR" >&2; exit 2 ;;
esac
test "$(find "$KO_DIR" -maxdepth 1 -type f -name '*.ko' | wc -l)" -eq "$EXPECTED"
test "$(grep -cvE '^[[:space:]]*(#|$)' "$LOAD_ORDER")" -eq "$EXPECTED"
test "$(head -n1 "$LOAD_ORDER")" = 'k90_kmsg_ro.ko'

mkdir -p "$OUT_DIR"
ROOTDIR="$OUT_DIR/initramfs_root"
case "$ROOTDIR" in
    "$LIVE_ROOT"/evidence/qemu*/initramfs_root) ;;
    *) echo "refusing initramfs_root path: $ROOTDIR" >&2; exit 2 ;;
esac
rm -rf "$ROOTDIR"
mkdir -p "$ROOTDIR"/{proc,sys,dev,tmp,lib,lib64,bin,etc,modules}

echo '[qemu] compiling static test init'
aarch64-linux-gnu-gcc -static -O2 -Wall -Werror "$INIT_SRC" -o "$OUT_DIR/init_kmsg_aarch64"
cp "$OUT_DIR/init_kmsg_aarch64" "$ROOTDIR/init"

echo '[qemu] staging 188 modules and test tools'
find "$KO_DIR" -maxdepth 1 -type f -name '*.ko' -exec cp {} "$ROOTDIR/modules/" \;
cp "$LOAD_ORDER" "$ROOTDIR/modules/load.order"
cp "$TOYBOX" "$ROOTDIR/bin/toybox"
ln -s toybox "$ROOTDIR/bin/ls"
ln -s toybox "$ROOTDIR/bin/cat"
ln -s toybox "$ROOTDIR/bin/head"
ln -s toybox "$ROOTDIR/bin/wc"
cp "$BASH_BIN" "$ROOTDIR/bin/bash"
cp "$LIBC_MUSL" "$ROOTDIR/lib/ld-musl.so.1"
cp "$LIBC_MUSL" "$ROOTDIR/lib64/libc_musl.so"
cp "$LIBCPP" "$ROOTDIR/lib64/libc++.so"
cat > "$ROOTDIR/etc/passwd" <<'EOF'
root:x:0:0:root:/root:/bin/sh
shell:x:2000:2000:shell:/tmp:/bin/sh
EOF
cat > "$ROOTDIR/etc/group" <<'EOF'
root:x:0:
shell:x:2000:
EOF
chmod 755 "$ROOTDIR" "$ROOTDIR/proc" "$ROOTDIR/sys" "$ROOTDIR/dev" \
    "$ROOTDIR/lib" "$ROOTDIR/lib64" "$ROOTDIR/bin" "$ROOTDIR/etc" "$ROOTDIR/modules"
chmod 1777 "$ROOTDIR/tmp"
chmod 755 "$ROOTDIR/init" "$ROOTDIR/bin/toybox" "$ROOTDIR/bin/bash" "$ROOTDIR/lib/ld-musl.so.1"
chmod 644 "$ROOTDIR/lib64/libc_musl.so" "$ROOTDIR/lib64/libc++.so" \
    "$ROOTDIR/etc/passwd" "$ROOTDIR/etc/group" "$ROOTDIR/modules/"*.ko "$ROOTDIR/modules/load.order"

echo '[qemu] packing initramfs'
( cd "$ROOTDIR" && find . -print0 | cpio --null -o -H newc --owner 0:0 --quiet | gzip -9 > "$OUT_DIR/initramfs_kmsg_live.cpio.gz" )

LOG="$OUT_DIR/qemu_kmsg_live.log"
echo "[qemu] launching 6.18 Image, $EXPECTED modules, timeout=${TIMEOUT_SEC}s"
set +e
timeout "$TIMEOUT_SEC" qemu-system-aarch64 \
    -machine virt -cpu cortex-a76 -smp 2 -m 512 -nographic -no-reboot \
    -kernel "$KERNEL_IMAGE" -initrd "$OUT_DIR/initramfs_kmsg_live.cpio.gz" \
    -append 'console=ttyAMA0 earlycon=pl011,0x09000000 panic=-1 loglevel=7 rdinit=/init' \
    > "$LOG" 2>&1
QEMU_RC=$?
set -e
echo "[qemu] Exited rc=$QEMU_RC, log saved to $LOG"
test "$QEMU_RC" -eq 0

set +e
python3 "$PARSE_SCRIPT" "$LOG" > "$OUT_DIR/qemu_parse.txt" 2>&1
PARSE_RC=$?
set -e
cat "$OUT_DIR/qemu_parse.txt"

python3 - "$LOG" "$OUT_DIR/qemu_parse.txt" "$PARSE_RC" "$EXPECTED" "$OUT_DIR/qemu_kmsg_summary.txt" <<'PY'
import re, sys
log_path, parse_path, parse_rc, expected, summary_path = sys.argv[1:6]
expected = int(expected)
parse_rc = int(parse_rc)
log = open(log_path, encoding='utf-8', errors='replace').read()
parse = open(parse_path, encoding='utf-8', errors='replace').read()
lines = log.splitlines()
checks = []
def check(name, ok, detail=''):
    checks.append((name, bool(ok), detail))
mod_pass = [l for l in lines if l.startswith('[SMOKE_MOD] PASS ')]
mod_fail = [l for l in lines if l.startswith('[SMOKE_MOD] FAIL ')]
check('module_pass_count', len(mod_pass) == expected, 'count=%d' % len(mod_pass))
check('module_fail_zero', len(mod_fail) == 0, 'count=%d' % len(mod_fail))
check('parse_rc_zero', parse_rc == 0, 'rc=%d' % parse_rc)
check('parse_modules_pass', re.search(r'Modules PASS\s*:\s*%d\b' % expected, parse) is not None)
check('parse_modules_fail_zero', re.search(r'Modules FAIL\s*:\s*0\b', parse) is not None)
check('parse_findings_zero', re.search(r'Kernel findings\s*:\s*0\b', parse) is not None)
check('parse_verdict_pass', 'VERDICT: PASS' in parse)
ls_lines = [l for l in lines if re.match(r'^-r--r--r--\s+.*\s/proc/k90_kmsg\s*$', l)]
check('ls_mode_line', len(ls_lines) > 0, 'matches=%d' % len(ls_lines))
check('uid_2000', '[K90_KMSG_UID] UID=2000 EUID=2000' in log)
check('mode_pass', '[K90_KMSG_MODE] PASS mode=0444' in log)
check('write_denied', '[K90_KMSG_WRITE] DENIED' in log)
check('unload_pass', '[K90_KMSG_UNLOAD] PASS /proc/k90_kmsg removed' in log)
check('test_pass', '[K90_KMSG_TEST] PASS' in log)
check('smoke_done', '[SMOKE_DONE] pass=%d fail=0' % expected in log)
check('ls_cmd_marker', '[K90_KMSG_CMD] ls -l /proc/k90_kmsg' in log)
check('cat_head_cmd_marker', '[K90_KMSG_CMD] cat /proc/k90_kmsg | head' in log)
read_line = next((l for l in lines if l.startswith('[K90_KMSG_READ] bytes=')), '')
m = re.search(r'bytes=(\d+) lines=(\d+) boot_first=1 linux_marker=1 module_marker=1', read_line)
check('full_read_metadata', m is not None and int(m.group(1)) > 0 and int(m.group(2)) >= 100, read_line)
first_line = next((l for l in lines if l.startswith('[K90_KMSG_FIRST_LINE] ')), '')
check('first_line_boot', 'Booting Linux' in first_line, first_line)
start = next((i for i,l in enumerate(lines) if '[K90_KMSG_CMD] cat /proc/k90_kmsg | head' in l), None)
end = next((i for i,l in enumerate(lines) if '[K90_KMSG_CMD] cat /proc/k90_kmsg > /tmp/kmsg.uid2000' in l), None)
head_segment = []
if start is not None and end is not None and end > start:
    head_segment = lines[start:end]
head_dmesg = [l for l in head_segment if re.match(r'^\[\s*[0-9]', l)]
check('head_has_boot_line', any('Booting Linux' in l for l in head_segment))
check('head_has_version_line', any('Linux version' in l for l in head_segment))
check('head_line_count', len(head_dmesg) >= 8, 'dmesg_lines=%d' % len(head_dmesg))

out = []
out.append('QEMU /proc/k90_kmsg verification summary')
out.append('expected_modules=%d' % expected)
out.append('')
out.append('== parser output ==')
out.append(parse.rstrip())
out.append('')
out.append('== required evidence lines ==')
for l in lines:
    if l.startswith('[K90_KMSG_STAT] ') or re.match(r'^-r--r--r--\s+.*\s/proc/k90_kmsg\s*$', l) or \
       l.startswith('[K90_KMSG_UID] ') or l.startswith('[K90_KMSG_FIRST_LINE] ') or \
       l.startswith('[K90_KMSG_READ] ') or l.startswith('[K90_KMSG_TEST] ') or \
       l.startswith('[K90_KMSG_UNLOAD] ') or l.startswith('[SMOKE_DONE] '):
        out.append(l)
out.append('')
out.append('== cat /proc/k90_kmsg | head output segment ==')
out.extend(head_segment)
out.append('')
out.append('== checks ==')
for name, ok, detail in checks:
    out.append('%-24s %s%s' % (name, 'PASS' if ok else 'FAIL', (' ' + detail) if detail else ''))
open(summary_path, 'w').write('\n'.join(out) + '\n')
print('\n'.join(out))
failed = [c for c in checks if not c[1]]
if failed:
    print('QEMU_KMSG_RO_LIVE_TEST=FAIL')
    raise SystemExit(1)
print('QEMU_KMSG_RO_LIVE_TEST=PASS')
PY

echo 'PHASE2C_V12_LIVE_QEMU_TEST=PASS'
