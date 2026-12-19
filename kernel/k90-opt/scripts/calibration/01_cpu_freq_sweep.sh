#!/bin/sh
# 01 CPU Perf/Prime sweep: throughput + realtime power -> CSV/TOML
# Toybox/sh compatible. Dry-run never writes sysfs. Original min/max restored on exit.
set -u

DRY_RUN=0
MOCK_SYSFS=""
OUT=""
OUT_SET=0
LOAD_COUNT=64

usage() {
    echo "usage: $0 [--dry-run] [--mock-sysfs DIR] [--out DIR] [--load-count N]"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --dry-run) DRY_RUN=1 ;;
        --mock-sysfs)
            shift
            [ $# -gt 0 ] || { echo "missing value for --mock-sysfs" >&2; exit 2; }
            MOCK_SYSFS=$1
            ;;
        --out)
            shift
            [ $# -gt 0 ] || { echo "missing value for --out" >&2; exit 2; }
            OUT=$1
            OUT_SET=1
            ;;
        --load-count)
            shift
            [ $# -gt 0 ] || { echo "missing value for --load-count" >&2; exit 2; }
            LOAD_COUNT=$1
            ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

SYS_ROOT=$MOCK_SYSFS
if [ "$OUT_SET" = 0 ]; then
    OUT=/data/adb/k90_opt/calib
    if ! mkdir -p "$OUT" 2>/dev/null; then
        OUT=/tmp/k90-calib-dry-run
    fi
fi
mkdir -p "$OUT" || { echo "cannot create output dir: $OUT" >&2; exit 1; }
STATE_DIR=$OUT/.c01_state.$$
mkdir -p "$STATE_DIR"
Q='"'

now_ms() {
    ns=$(date +%s%N 2>/dev/null) || ns=""
    case "$ns" in
        ''|*[!0-9]*) awk '{print int($1*1000)}' /proc/uptime ;;
        *) echo $((ns / 1000000)) ;;
    esac
}

read_val() {
    v=$(cat "$1" 2>/dev/null) || v=""
    echo "$v"
}

write_file() {
    if [ "$DRY_RUN" = 1 ]; then
        return 0
    fi
    if ! echo "$2" > "$1" 2>/dev/null; then
        echo "warn: write failed: $1" >&2
        return 1
    fi
    return 0
}

set_limits() {
    base=$1
    tmin=$2
    tmax=$3
    curmin=$(read_val "$base/scaling_min_freq")
    curmax=$(read_val "$base/scaling_max_freq")
    if [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$tmax" -lt "$curmin" ]; then
        write_file "$base/scaling_min_freq" "$tmin"
        write_file "$base/scaling_max_freq" "$tmax"
    elif [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$tmin" -gt "$curmax" ]; then
        write_file "$base/scaling_max_freq" "$tmax"
        write_file "$base/scaling_min_freq" "$tmin"
    else
        write_file "$base/scaling_min_freq" "$tmin"
        write_file "$base/scaling_max_freq" "$tmax"
    fi
}

read_power_mw() {
    i=$(read_val "$SYS_ROOT/sys/class/power_supply/battery/current_now")
    v=$(read_val "$SYS_ROOT/sys/class/power_supply/battery/voltage_now")
    i=$(echo "$i" | tr -d '-')
    v=$(echo "$v" | tr -d '-')
    case "$i" in ''|*[!0-9]*) echo 0; return ;; esac
    case "$v" in ''|*[!0-9]*) echo 0; return ;; esac
    echo $(( (i / 1000) * (v / 1000000) ))
}

cleanup() {
    if [ "$DRY_RUN" = 0 ] && [ -f "$STATE_DIR/cpu" ]; then
        while read -r base min max; do
            [ -n "$base" ] || continue
            set_limits "$base" "$min" "$max"
        done < "$STATE_DIR/cpu"
    fi
    rm -rf "$STATE_DIR"
}
trap 'cleanup' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

CSV=$OUT/cpu_sweep.csv
TOML=$OUT/cpu_sweep.toml
if [ "$DRY_RUN" = 1 ]; then DRY_TOML=true; else DRY_TOML=false; fi
echo "policy,role,freq_khz,load_bytes,elapsed_ms,throughput_mb_s,power_mw,dry_run" > "$CSV"
echo "# k90 CPU frequency sweep calibration" > "$TOML"
echo "version = 1" >> "$TOML"
echo "" >> "$TOML"

POLICIES=""
for d in "$SYS_ROOT"/sys/devices/system/cpu/cpufreq/policy*; do
    [ -d "$d" ] || continue
    pname=$(basename "$d")
    POLICIES="$POLICIES $pname"
done
SELECTED=""
for p in $POLICIES; do
    case "$p" in
        policy0|policy6) SELECTED="$SELECTED $p" ;;
    esac
done
[ -n "$SELECTED" ] || SELECTED=$POLICIES
if [ -z "$SELECTED" ]; then
    if [ "$DRY_RUN" = 1 ]; then
        SELECTED="policy0 policy6"
    else
        echo "no cpufreq policies found under $SYS_ROOT/sys/devices/system/cpu/cpufreq" >&2
        exit 1
    fi
fi

for p in $SELECTED; do
    base=$SYS_ROOT/sys/devices/system/cpu/cpufreq/$p
    case "$p" in
        policy0) role=perf ;;
        policy6) role=prime ;;
        *) role=$p ;;
    esac
    freqs=$(read_val "$base/scaling_available_frequencies")
    if [ -z "$freqs" ]; then
        if [ "$DRY_RUN" = 1 ]; then
            if [ "$role" = prime ]; then
                freqs="1017600 1190400 1555200 1785600 2054400 2323200 2438400 2611200 2918400 3187200 3283200 3513600 3801600 4089600 4320000"
            else
                freqs="556800 768000 1017600 1190400 1497600 1785600 1996800 2054400 2323200 2515200 2745600 2918400 3072000 3321600"
            fi
        elif [ "$role" != "$p" ]; then
            freqs=""
        else
            echo "warn: no scaling_available_frequencies for $p" >&2
            continue
        fi
    fi
    [ -n "$freqs" ] || continue
    orig_min=$(read_val "$base/scaling_min_freq")
    orig_max=$(read_val "$base/scaling_max_freq")
    if [ -n "$orig_min" ] && [ -n "$orig_max" ] && [ "$DRY_RUN" = 0 ]; then
        echo "$base $orig_min $orig_max" >> "$STATE_DIR/cpu"
    fi
    for f in $freqs; do
        set_limits "$base" "$f" "$f"
        if [ "$DRY_RUN" = 1 ]; then
            bytes=0
            elapsed=0
            thr=0
            power=0
        else
            bytes=$((LOAD_COUNT * 1048576))
            t0=$(now_ms)
            dd if=/dev/zero of=/dev/null bs=1048576 count=$LOAD_COUNT >/dev/null 2>&1 || true
            t1=$(now_ms)
            elapsed=$((t1 - t0))
            [ "$elapsed" -gt 0 ] || elapsed=1
            thr=$((bytes * 1000 / elapsed / 1048576))
            power=$(read_power_mw)
        fi
        echo "$p,$role,$f,$bytes,$elapsed,$thr,$power,$DRY_RUN" >> "$CSV"
        echo "[[sweep]]" >> "$TOML"
        echo "policy = $Q$p$Q" >> "$TOML"
        echo "role = $Q$role$Q" >> "$TOML"
        echo "freq_khz = $f" >> "$TOML"
        echo "load_bytes = $bytes" >> "$TOML"
        echo "elapsed_ms = $elapsed" >> "$TOML"
        echo "throughput_mb_s = $thr" >> "$TOML"
        echo "power_mw = $power" >> "$TOML"
        echo "dry_run = $DRY_TOML" >> "$TOML"
        echo "" >> "$TOML"
    done
done
echo "wrote $CSV"
echo "wrote $TOML"
