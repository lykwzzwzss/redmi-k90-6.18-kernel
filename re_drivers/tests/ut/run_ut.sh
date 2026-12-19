#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# Build and run the host-side MiTEE / SC8581 unit and SiL regression tests.
# The driver C sources are compiled into the test translation unit against the
# minimal kernel shim in tests/ut/include; no kernel tree is touched.
set -u

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
UT=$ROOT/tests/ut
# Defaults preserve the historical layout; callers doing a read-only audit can
# redirect every build artifact/log to /tmp without touching re_drivers/logs.
OUT=${UT_OUT:-$ROOT/logs/ut}
LOG=${UT_LOG:-$ROOT/logs/ut.log}
CC=${CC:-gcc}

CFLAGS="-std=gnu11 -O0 -g -Wall -Wextra -Werror -pthread \
-Wno-unused-function -Wno-unused-parameter -Wno-sign-compare -Wno-parentheses"

if [ "${ASAN:-0}" = 1 ]; then
	LOG=${UT_LOG:-$ROOT/logs/ut_asan.log}
	CFLAGS="$CFLAGS -O1 -fsanitize=address -fno-omit-frame-pointer"
	export ASAN_OPTIONS=detect_leaks=0
fi

mkdir -p "$OUT"
: > "$LOG"
status=0

run_test() {
	name=$1
	shift
	echo "=== $name" | tee -a "$LOG"
	if ! $CC $CFLAGS -I"$UT/include" -I"$ROOT/mipps/src" -I"$ROOT/mitee/src" \
		"$@" -o "$OUT/$name" >>"$LOG" 2>&1; then
		echo "COMPILE FAIL ($name)" | tee -a "$LOG"
		status=1
		return
	fi
	if "$OUT/$name" >>"$LOG" 2>&1; then
		echo "PASS ($name)" | tee -a "$LOG"
	else
		echo "FAIL ($name)" | tee -a "$LOG"
		status=1
	fi
}

run_test test_sc8581 "$UT/test_sc8581.c" "$UT/mock_kernel.c"
run_test test_mitee_core "$UT/test_mitee_core.c" "$UT/mock_kernel.c"
run_test test_mitee_ipc "$UT/test_mitee_ipc.c" "$UT/mock_mitee_ipc.c" "$UT/mock_kernel.c"
run_test test_mitee_supp "$UT/test_mitee_supp.c" "$UT/mock_kernel.c"
run_test test_mitee_shm_rm "$UT/test_mitee_shm_rm.c" "$UT/mock_mitee_ipc.c" "$UT/mock_kernel.c"
run_test test_mitee_shm_id "$UT/test_mitee_shm_id.c" "$UT/mock_kernel.c"
run_test test_mipps_pd "$UT/test_mipps_pd.c" "$UT/mock_kernel.c"
run_test test_mipps_glink "$UT/test_mipps_glink.c" "$UT/mock_kernel.c"
run_test test_mitee_tui "$UT/test_mitee_tui.c" "$UT/mock_kernel.c"

if [ $status -eq 0 ]; then
	echo "ALL UT PASS" | tee -a "$LOG"
else
	echo "UT FAILED" | tee -a "$LOG"
fi
cat "$LOG"
exit $status
