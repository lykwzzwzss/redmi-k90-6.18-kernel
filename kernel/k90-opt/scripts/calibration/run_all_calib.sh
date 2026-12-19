#!/bin/sh
# Run calibration suites 1-5. --suite supports 1..5, comma lists, or all.
# Saves CPU/GPU baselines and restores them on normal exit or INT/TERM/HUP.
set -u

DRY_RUN=0
MOCK_SYSFS=""
OUT=""
OUT_SET=0
SUITE=all
DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
SYS_ROOT=$MOCK_SYSFS
CHILD=""
CLEANED=0

usage() {
    echo "usage: $0 [--suite 1|2|3|4|5|all|1,3] [--dry-run] [--mock-sysfs DIR] [--out DIR]"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --dry-run) DRY_RUN=1 ;;
        --mock-sysfs)
            shift
            [ $# -gt 0 ] || { echo "missing value for --mock-sysfs" >&2; exit 2; }
            MOCK_SYSFS=$1
            SYS_ROOT=$MOCK_SYSFS
            ;;
        --out)
            shift
            [ $# -gt 0 ] || { echo "missing value for --out" >&2; exit 2; }
            OUT=$1
            OUT_SET=1
            ;;
        --suite)
            shift
            [ $# -gt 0 ] || { echo "missing value for --suite" >&2; exit 2; }
            SUITE=$1
            ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if [ "$OUT_SET" = 0 ]; then
    OUT=/data/adb/k90_opt/calib
    if ! mkdir -p "$OUT" 2>/dev/null; then
        OUT=/tmp/k90-calib-dry-run
    fi
fi
mkdir -p "$OUT" || { echo "cannot create output dir: $OUT" >&2; exit 1; }
STATE_DIR=$OUT/.runall_state.$$
mkdir -p "$STATE_DIR"

read_val() {
    v=$(cat "$1" 2>/dev/null) || v=""
    echo "$v"
}

write_sys() {
    if [ "$DRY_RUN" = 1 ]; then
        return 0
    fi
    if ! echo "$2" > "$1" 2>/dev/null; then
        echo "warn: write failed: $1" >&2
        return 1
    fi
    return 0
}

set_cpu_limits() {
    base=$1
    tmin=$2
    tmax=$3
    curmin=$(read_val "$base/scaling_min_freq")
    curmax=$(read_val "$base/scaling_max_freq")
    if [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$tmax" -lt "$curmin" ]; then
        write_sys "$base/scaling_min_freq" "$tmin"
        write_sys "$base/scaling_max_freq" "$tmax"
    elif [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$tmin" -gt "$curmax" ]; then
        write_sys "$base/scaling_max_freq" "$tmax"
        write_sys "$base/scaling_min_freq" "$tmin"
    else
        write_sys "$base/scaling_min_freq" "$tmin"
        write_sys "$base/scaling_max_freq" "$tmax"
    fi
}

save_baselines() {
    if [ "$DRY_RUN" = 1 ]; then
        return 0
    fi
    for d in "$SYS_ROOT"/sys/devices/system/cpu/cpufreq/policy*; do
        [ -d "$d" ] || continue
        minf=$(read_val "$d/scaling_min_freq")
        maxf=$(read_val "$d/scaling_max_freq")
        [ -n "$minf" ] && [ -n "$maxf" ] && echo "$d $minf $maxf" >> "$STATE_DIR/cpu"
    done
    read_val "$SYS_ROOT/sys/class/kgsl/kgsl-3d0/min_pwrlevel" > "$STATE_DIR/kgsl_min"
    read_val "$SYS_ROOT/sys/class/kgsl/kgsl-3d0/max_pwrlevel" > "$STATE_DIR/kgsl_max"
    read_val "$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0/min_freq" > "$STATE_DIR/dev_min"
    read_val "$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0/max_freq" > "$STATE_DIR/dev_max"
}

restore_baselines() {
    if [ "$DRY_RUN" = 1 ]; then
        return 0
    fi
    if [ -f "$STATE_DIR/cpu" ]; then
        while read -r base min max; do
            [ -n "$base" ] || continue
            set_cpu_limits "$base" "$min" "$max"
        done < "$STATE_DIR/cpu"
    fi
    if [ -s "$STATE_DIR/kgsl_min" ]; then
        orig=$(cat "$STATE_DIR/kgsl_min")
        write_sys "$SYS_ROOT/sys/class/kgsl/kgsl-3d0/min_pwrlevel" "$orig"
    fi
    if [ -s "$STATE_DIR/kgsl_max" ]; then
        orig=$(cat "$STATE_DIR/kgsl_max")
        write_sys "$SYS_ROOT/sys/class/kgsl/kgsl-3d0/max_pwrlevel" "$orig"
    fi
    if [ -s "$STATE_DIR/dev_min" ]; then
        orig=$(cat "$STATE_DIR/dev_min")
        write_sys "$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0/min_freq" "$orig"
    fi
    if [ -s "$STATE_DIR/dev_max" ]; then
        orig=$(cat "$STATE_DIR/dev_max")
        write_sys "$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0/max_freq" "$orig"
    fi
}

cleanup() {
    if [ "$CLEANED" = 1 ]; then
        return 0
    fi
    CLEANED=1
    if [ -n "$CHILD" ]; then
        kill -TERM "$CHILD" 2>/dev/null || true
        wait "$CHILD" 2>/dev/null || true
        CHILD=""
    fi
    restore_baselines
    rm -rf "$STATE_DIR"
}
on_signal() {
    cleanup
    exit 130
}
trap 'cleanup' EXIT
trap 'on_signal' INT
trap 'on_signal' TERM
trap 'on_signal' HUP

script_for() {
    case "$1" in
        1) echo 01_cpu_freq_sweep.sh ;;
        2) echo 02_thermal_step_pid.sh ;;
        3) echo 03_fps_power_ab.sh ;;
        4) echo 04_cgroup_freezer_mglru.sh ;;
        5) echo 05_gpu_energy_curve.sh ;;
        *) return 1 ;;
    esac
}

spawn() {
    script=$1
    if [ "$DRY_RUN" = 1 ]; then
        if [ -n "$MOCK_SYSFS" ]; then
            sh "$DIR/$script" --dry-run --mock-sysfs "$MOCK_SYSFS" --out "$OUT" &
        else
            sh "$DIR/$script" --dry-run --out "$OUT" &
        fi
    else
        if [ -n "$MOCK_SYSFS" ]; then
            sh "$DIR/$script" --mock-sysfs "$MOCK_SYSFS" --out "$OUT" &
        else
            sh "$DIR/$script" --out "$OUT" &
        fi
    fi
    CHILD=$!
}

run_one() {
    n=$1
    script=$(script_for "$n") || { echo "invalid suite number: $n" >&2; return 2; }
    if [ ! -f "$DIR/$script" ]; then
        echo "missing script: $DIR/$script" >&2
        return 2
    fi
    echo "== suite $n: $script =="
    spawn "$script"
    if wait "$CHILD"; then
        CHILD=""
        echo "== suite $n: PASS =="
        return 0
    fi
    rc=$?
    CHILD=""
    echo "== suite $n: FAIL ($rc) ==" >&2
    return "$rc"
}

save_baselines

case "$SUITE" in
    all) NUMS="1 2 3 4 5" ;;
    *) NUMS=$(echo "$SUITE" | tr ',' ' ') ;;
esac
if [ -z "$NUMS" ]; then
    echo "empty --suite" >&2
    exit 2
fi

FAILED=0
for n in $NUMS; do
    case "$n" in
        1|2|3|4|5) ;;
        *) echo "invalid suite number: $n" >&2; FAILED=1; continue ;;
    esac
    if ! run_one "$n"; then
        FAILED=1
    fi
done

if [ "$FAILED" = 0 ]; then
    echo "all selected calibration suites passed; outputs in $OUT"
    exit 0
fi
echo "one or more calibration suites failed; outputs in $OUT" >&2
exit 1
