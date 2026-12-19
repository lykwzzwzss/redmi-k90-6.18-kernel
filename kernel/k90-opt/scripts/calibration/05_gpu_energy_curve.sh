#!/bin/sh
# 05 GPU 14-OPP lock/busy/power/sweet-spot table (kgsl max_pwrlevel, devfreq fallback).
# Calibration only: by default also sets min_pwrlevel/min_freq to lock the OPP; use
# --no-lock to only cap max_pwrlevel/max_freq. All originals are restored on exit.
set -u

DRY_RUN=0
MOCK_SYSFS=""
OUT=""
OUT_SET=0
LOCK=1
SETTLE_MS=1000
LOAD_SECONDS=2
BUSY_LIMIT=80
WORKLOAD=""

usage() {
    echo "usage: $0 [--dry-run] [--mock-sysfs DIR] [--out DIR] [--no-lock]"
    echo "       [--settle-ms N] [--load-seconds N] [--busy-limit PCT] [--workload-command CMD]"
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
        --no-lock) LOCK=0 ;;
        --settle-ms)
            shift
            [ $# -gt 0 ] || { echo "missing value for --settle-ms" >&2; exit 2; }
            SETTLE_MS=$1
            ;;
        --load-seconds)
            shift
            [ $# -gt 0 ] || { echo "missing value for --load-seconds" >&2; exit 2; }
            LOAD_SECONDS=$1
            ;;
        --busy-limit)
            shift
            [ $# -gt 0 ] || { echo "missing value for --busy-limit" >&2; exit 2; }
            BUSY_LIMIT=$1
            ;;
        --workload-command)
            shift
            [ $# -gt 0 ] || { echo "missing value for --workload-command" >&2; exit 2; }
            WORKLOAD=$1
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
TMP_DIR=$OUT/.c05_tmp.$$
mkdir -p "$TMP_DIR"
Q='"'
KGSL=$SYS_ROOT/sys/class/kgsl/kgsl-3d0
DEV=$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0
MODE=""
RESTORED=0
WPID=""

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

sleep_ms() {
    [ "$1" -gt 0 ] || return 0
    sec=$(awk -v ms="$1" 'BEGIN { printf "%.3f", ms/1000 }')
    sleep "$sec" 2>/dev/null || true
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

stop_workload() {
    if [ -n "$WPID" ]; then
        kill "$WPID" 2>/dev/null || true
        wait "$WPID" 2>/dev/null || true
        WPID=""
    fi
}

restore_limits() {
    if [ "$RESTORED" = 1 ]; then
        return 0
    fi
    RESTORED=1
    stop_workload
    if [ "$DRY_RUN" = 1 ]; then
        return 0
    fi
    if [ "$MODE" = kgsl ]; then
        if [ -f "$TMP_DIR/kgsl_min" ]; then
            orig=$(cat "$TMP_DIR/kgsl_min")
            [ -n "$orig" ] && write_file "$KGSL/min_pwrlevel" "$orig"
        fi
        if [ -f "$TMP_DIR/kgsl_max" ]; then
            orig=$(cat "$TMP_DIR/kgsl_max")
            [ -n "$orig" ] && write_file "$KGSL/max_pwrlevel" "$orig"
        fi
    fi
    if [ -f "$TMP_DIR/dev_min" ]; then
        orig=$(cat "$TMP_DIR/dev_min")
        [ -n "$orig" ] && write_file "$DEV/min_freq" "$orig"
    fi
    if [ -f "$TMP_DIR/dev_max" ]; then
        orig=$(cat "$TMP_DIR/dev_max")
        [ -n "$orig" ] && write_file "$DEV/max_freq" "$orig"
    fi
}

cleanup() {
    restore_limits
    rm -rf "$TMP_DIR"
}
trap 'cleanup' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

if [ -f "$KGSL/max_pwrlevel" ]; then
    MODE=kgsl
elif [ -f "$DEV/max_freq" ]; then
    MODE=devfreq
elif [ "$DRY_RUN" = 1 ]; then
    MODE=kgsl
else
    echo "no kgsl max_pwrlevel or devfreq max_freq under $SYS_ROOT" >&2
    exit 1
fi

FREQ_FILE=$TMP_DIR/freqs.txt
if [ "$MODE" = kgsl ]; then
    freqs=$(read_val "$KGSL/gpu_available_frequencies")
else
    freqs=$(read_val "$DEV/available_frequencies")
fi
if [ -z "$freqs" ]; then
    if [ "$DRY_RUN" = 1 ]; then
        freqs="1100000 920000 840000 780000 720000 660000 607000 550000 484000 422000 354000 274000 202000 160000"
    else
        echo "no GPU frequencies available for mode $MODE" >&2
        exit 1
    fi
fi
if [ "$MODE" = kgsl ]; then
    echo "$freqs" | awk '{ for (i=1; i<=NF; i++) print $i }' | sort -nr > "$FREQ_FILE"
else
    echo "$freqs" | awk '{ for (i=1; i<=NF; i++) print int($i/1000) }' | sort -nr > "$FREQ_FILE"
fi
LEVEL_COUNT=$(wc -l < "$FREQ_FILE" | tr -d ' ')
[ "$LEVEL_COUNT" -gt 0 ] || { echo "empty GPU frequency table" >&2; exit 1; }
if [ "$LEVEL_COUNT" != 14 ]; then
    echo "warn: expected 14 Adreno 830 OPPs, got $LEVEL_COUNT" >&2
fi

if [ "$MODE" = kgsl ]; then
    read_val "$KGSL/min_pwrlevel" > "$TMP_DIR/kgsl_min"
    read_val "$KGSL/max_pwrlevel" > "$TMP_DIR/kgsl_max"
fi
read_val "$DEV/min_freq" > "$TMP_DIR/dev_min"
read_val "$DEV/max_freq" > "$TMP_DIR/dev_max"

set_level() {
    lvl=$1
    freq=$2
    if [ "$MODE" = kgsl ]; then
        if [ "$LOCK" = 0 ] || [ ! -f "$KGSL/min_pwrlevel" ]; then
            write_file "$KGSL/max_pwrlevel" "$lvl"
            return 0
        fi
        curmin=$(read_val "$KGSL/min_pwrlevel")
        curmax=$(read_val "$KGSL/max_pwrlevel")
        if [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$lvl" -gt "$curmax" ]; then
            write_file "$KGSL/max_pwrlevel" "$lvl"
            write_file "$KGSL/min_pwrlevel" "$lvl"
        elif [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$lvl" -lt "$curmin" ]; then
            write_file "$KGSL/min_pwrlevel" "$lvl"
            write_file "$KGSL/max_pwrlevel" "$lvl"
        else
            write_file "$KGSL/max_pwrlevel" "$lvl"
            write_file "$KGSL/min_pwrlevel" "$lvl"
        fi
    else
        if [ "$LOCK" = 0 ] || [ ! -f "$DEV/min_freq" ]; then
            write_file "$DEV/max_freq" "$freq"
            return 0
        fi
        curmin=$(read_val "$DEV/min_freq")
        curmax=$(read_val "$DEV/max_freq")
        if [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$freq" -gt "$curmax" ]; then
            write_file "$DEV/max_freq" "$freq"
            write_file "$DEV/min_freq" "$freq"
        elif [ -n "$curmin" ] && [ -n "$curmax" ] && [ "$freq" -lt "$curmin" ]; then
            write_file "$DEV/min_freq" "$freq"
            write_file "$DEV/max_freq" "$freq"
        else
            write_file "$DEV/max_freq" "$freq"
            write_file "$DEV/min_freq" "$freq"
        fi
    fi
}

CSV=$OUT/gpu_energy_curve.csv
MD=$OUT/gpu_energy_curve.md
TOML=$OUT/gpu_energy_curve.toml
echo "level,freq_khz,busy_pct,power_mw,cur_freq_khz,lock_mode,dry_run" > "$CSV"

level=0
while IFS= read -r f; do
    [ -n "$f" ] || continue
    if [ "$MODE" = kgsl ]; then
        set_level "$level" "$f" >/dev/null
        if [ "$DRY_RUN" = 0 ]; then
            sleep_ms "$SETTLE_MS"
            if [ -n "$WORKLOAD" ]; then
                sh -c "$WORKLOAD" >/dev/null 2>&1 &
                WPID=$!
                sleep "$LOAD_SECONDS" 2>/dev/null || true
            fi
            busy=$(read_val "$KGSL/gpu_busy_percentage")
            power=$(read_power_mw)
            cur=$(read_val "$KGSL/gpuclk")
            case "$cur" in ''|*[!0-9]*) cur=0 ;; esac
            cur=$(awk -v hz="$cur" 'BEGIN { printf "%d", hz/1000 }')
        else
            busy=$((30 + level * 5))
            [ "$busy" -gt 100 ] && busy=100
            power=$((f / 500))
            cur=$f
        fi
    else
        hz=$((f * 1000))
        set_level "$level" "$hz"
        if [ "$DRY_RUN" = 0 ]; then
            sleep_ms "$SETTLE_MS"
            if [ -n "$WORKLOAD" ]; then
                sh -c "$WORKLOAD" >/dev/null 2>&1 &
                WPID=$!
                sleep "$LOAD_SECONDS" 2>/dev/null || true
            fi
            busy=$(read_val "$KGSL/gpu_busy_percentage")
            power=$(read_power_mw)
            cur=$(read_val "$DEV/cur_freq")
            case "$cur" in ''|*[!0-9]*) cur=0 ;; esac
            cur=$(awk -v hz="$cur" 'BEGIN { printf "%d", hz/1000 }')
        else
            busy=$((30 + level * 5))
            [ "$busy" -gt 100 ] && busy=100
            power=$((f / 500))
            cur=$f
        fi
    fi
    busy=$(echo "$busy" | tr -d '% ')
    case "$busy" in ''|*[!0-9]*) busy=0 ;; esac
    stop_workload
    if [ "$LOCK" = 1 ]; then lock_mode=min_max; else lock_mode=max_only; fi
    echo "$level,$f,$busy,$power,$cur,$lock_mode,$DRY_RUN" >> "$CSV"
    level=$((level + 1))
done < "$FREQ_FILE"

sweet=$(awk -F, -v lim="$BUSY_LIMIT" 'NR > 1 { f=$2+0; b=$3+0; if (b <= lim) { if (best == "" || f < best) best=f } } END { if (best == "") print 0; else print best }' "$CSV")

echo "# K90 GPU energy curve ($MODE)" > "$MD"
echo "" >> "$MD"
echo "| level | freq MHz | busy % | power mW | current MHz | lock |" >> "$MD"
echo "|---:|---:|---:|---:|---:|---|" >> "$MD"
awk -F, 'NR > 1 { printf "| %s | %.0f | %s | %s | %.0f | %s |\n", $1, $2/1000, $3, $4, $5/1000, $6 }' "$CSV" >> "$MD"
echo "" >> "$MD"
echo "Suggested sweet spot (lowest freq with busy <= $BUSY_LIMIT%): $sweet kHz" >> "$MD"

echo "# k90 GPU OPP calibration" > "$TOML"
echo "version = 1" >> "$TOML"
echo "mode = $Q$MODE$Q" >> "$TOML"
echo "dry_run = $([ "$DRY_RUN" = 1 ] && echo true || echo false)" >> "$TOML"
echo "levels = $LEVEL_COUNT" >> "$TOML"
echo "" >> "$TOML"
echo "[gpu]" >> "$TOML"
echo "sweet_spot_khz = $sweet" >> "$TOML"
echo "busy_limit_pct = $BUSY_LIMIT" >> "$TOML"
echo "lock_mode = $Q$lock_mode$Q" >> "$TOML"

echo "wrote $CSV"
echo "wrote $MD"
echo "wrote $TOML"
echo "gpu_mode=$MODE levels=$LEVEL_COUNT sweet_spot_khz=$sweet lock_mode=$lock_mode"
