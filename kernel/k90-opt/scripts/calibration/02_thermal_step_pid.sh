#!/bin/sh
# 02 Thermal step response + PID initial values.
# Hard cutoff: battery > 45.0C (temp > 450 deci-C) or SoC > 85.0C (temp > 85000 mC).
# On cutoff or exit: stop load and restore CPU/GPU baselines captured at start.
set -u

DRY_RUN=0
MOCK_SYSFS=""
OUT=""
OUT_SET=0
DURATION=30
COOLDOWN=10

usage() {
    echo "usage: $0 [--dry-run] [--mock-sysfs DIR] [--out DIR] [--seconds N] [--cooldown N]"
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
        --seconds)
            shift
            [ $# -gt 0 ] || { echo "missing value for --seconds" >&2; exit 2; }
            DURATION=$1
            ;;
        --cooldown)
            shift
            [ $# -gt 0 ] || { echo "missing value for --cooldown" >&2; exit 2; }
            COOLDOWN=$1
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
STATE_DIR=$OUT/.c02_state.$$
mkdir -p "$STATE_DIR"
Q='"'
LOAD_PIDS=""
RESTORED=0
CUTOFF_REASON=none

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

read_bat_c10() {
    v=$(read_val "$SYS_ROOT/sys/class/power_supply/battery/temp")
    case "$v" in ''|*[!0-9]*) echo 350 ;; *) echo "$v" ;; esac
}

read_soc_mc() {
    v=$(read_val "$SOC_ZONE")
    case "$v" in ''|*[!0-9]*) echo 60000 ;; *) echo "$v" ;; esac
}

SOC_ZONE=$SYS_ROOT/sys/class/thermal/thermal_zone0/temp
for z in "$SYS_ROOT"/sys/class/thermal/thermal_zone*; do
    [ -f "$z/temp" ] || continue
    typ=$(read_val "$z/type")
    case "$typ" in
        *cpu*|*soc*|*apc*|*cluster*) SOC_ZONE=$z/temp; break ;;
    esac
done

start_load() {
    if [ "$DRY_RUN" = 1 ]; then
        return 0
    fi
    for n in 1 2 3 4; do
        dd if=/dev/zero of=/dev/null bs=1048576 >/dev/null 2>&1 &
        LOAD_PIDS="$LOAD_PIDS $!"
    done
}

stop_load() {
    for p in $LOAD_PIDS; do
        kill "$p" 2>/dev/null || true
    done
    for p in $LOAD_PIDS; do
        wait "$p" 2>/dev/null || true
    done
    LOAD_PIDS=""
}

boost_cpu() {
    : > "$STATE_DIR/cpu"
    for d in "$SYS_ROOT"/sys/devices/system/cpu/cpufreq/policy*; do
        [ -d "$d" ] || continue
        freqs=$(read_val "$d/scaling_available_frequencies")
        [ -n "$freqs" ] || continue
        last=""
        for f in $freqs; do last=$f; done
        [ -n "$last" ] || continue
        minf=$(read_val "$d/scaling_min_freq")
        maxf=$(read_val "$d/scaling_max_freq")
        [ -n "$minf" ] && [ -n "$maxf" ] || continue
        echo "$d $minf $maxf" >> "$STATE_DIR/cpu"
        if [ "$DRY_RUN" = 0 ]; then
            write_file "$d/scaling_max_freq" "$last"
            write_file "$d/scaling_min_freq" "$last"
        fi
    done
}

boost_gpu() {
    gpu_pwr=$SYS_ROOT/sys/class/kgsl/kgsl-3d0/max_pwrlevel
    if [ -f "$gpu_pwr" ]; then
        orig=$(read_val "$gpu_pwr")
        case "$orig" in
            ''|*[!0-9]*) ;;
            *)
                echo "$orig" > "$STATE_DIR/gpu_max_pwrlevel"
                if [ "$DRY_RUN" = 0 ]; then write_file "$gpu_pwr" 0; fi
                ;;
        esac
    fi
    dev_max=$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0/max_freq
    if [ -f "$dev_max" ]; then
        orig=$(read_val "$dev_max")
        freqs=$(read_val "$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0/available_frequencies")
        last=""
        for f in $freqs; do last=$f; done
        if [ -n "$orig" ] && [ -n "$last" ]; then
            echo "$orig" > "$STATE_DIR/gpu_devfreq_max"
            if [ "$DRY_RUN" = 0 ]; then write_file "$dev_max" "$last"; fi
        fi
    fi
}

restore_baseline() {
    if [ "$RESTORED" = 1 ]; then
        return 0
    fi
    RESTORED=1
    if [ "$DRY_RUN" = 1 ]; then
        return 0
    fi
    if [ -f "$STATE_DIR/cpu" ]; then
        while read -r d minf maxf; do
            [ -n "$d" ] || continue
            write_file "$d/scaling_min_freq" "$minf"
            write_file "$d/scaling_max_freq" "$maxf"
        done < "$STATE_DIR/cpu"
    fi
    gpu_pwr=$SYS_ROOT/sys/class/kgsl/kgsl-3d0/max_pwrlevel
    if [ -f "$STATE_DIR/gpu_max_pwrlevel" ]; then
        orig=$(cat "$STATE_DIR/gpu_max_pwrlevel")
        [ -n "$orig" ] && write_file "$gpu_pwr" "$orig"
    fi
    dev_max=$SYS_ROOT/sys/class/devfreq/3d00000.qcom,kgsl-3d0/max_freq
    if [ -f "$STATE_DIR/gpu_devfreq_max" ]; then
        orig=$(cat "$STATE_DIR/gpu_devfreq_max")
        [ -n "$orig" ] && write_file "$dev_max" "$orig"
    fi
}

cleanup() {
    stop_load
    restore_baseline
    rm -rf "$STATE_DIR"
}
trap 'cleanup' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

CSV=$OUT/thermal_step.csv
TOML=$OUT/thermal_pid.toml
echo "step,battery_temp_c10,soc_temp_mc,state" > "$CSV"

batch0=$(read_bat_c10)
soc0=$(read_soc_mc)
max_bat=$batch0
max_soc=$soc0
echo "0,$batch0,$soc0,baseline" >> "$CSV"

start_load_ok=1
if [ "$batch0" -gt 450 ] || [ "$soc0" -gt 85000 ]; then
    start_load_ok=0
    if [ "$batch0" -gt 450 ]; then CUTOFF_REASON=battery; else CUTOFF_REASON=soc; fi
    echo "1,$batch0,$soc0,cutoff_$CUTOFF_REASON" >> "$CSV"
    [ "$batch0" -gt "$max_bat" ] && max_bat=$batch0
    [ "$soc0" -gt "$max_soc" ] && max_soc=$soc0
fi
if [ "$start_load_ok" = 1 ]; then
    boost_cpu
    boost_gpu
    start_load
fi

i=1
while [ "$start_load_ok" = 1 ] && [ "$i" -le "$DURATION" ]; do
    if [ "$DRY_RUN" = 0 ]; then
        sleep 1
        bat=$(read_bat_c10)
        soc=$(read_soc_mc)
    else
        bat=$((batch0 + i / 5))
        soc=$((soc0 + i * 500))
    fi
    if [ "$bat" -gt 450 ] || [ "$soc" -gt 85000 ]; then
        if [ "$bat" -gt 450 ]; then
            CUTOFF_REASON=battery
        else
            CUTOFF_REASON=soc
        fi
        stop_load
        restore_baseline
        echo "$i,$bat,$soc,cutoff_$CUTOFF_REASON" >> "$CSV"
        [ "$bat" -gt "$max_bat" ] && max_bat=$bat
        [ "$soc" -gt "$max_soc" ] && max_soc=$soc
        break
    fi
    echo "$i,$bat,$soc,load" >> "$CSV"
    [ "$bat" -gt "$max_bat" ] && max_bat=$bat
    [ "$soc" -gt "$max_soc" ] && max_soc=$soc
    i=$((i + 1))
done

stop_load
restore_baseline

i=1
while [ "$i" -le "$COOLDOWN" ]; do
    if [ "$DRY_RUN" = 0 ]; then
        sleep 1
        bat=$(read_bat_c10)
        soc=$(read_soc_mc)
    else
        bat=$((batch0 + 2))
        soc=$((soc0 + 300))
    fi
    echo "$((DURATION + i)),$bat,$soc,cooldown" >> "$CSV"
    [ "$bat" -gt "$max_bat" ] && max_bat=$bat
    [ "$soc" -gt "$max_soc" ] && max_soc=$soc
    i=$((i + 1))
done

DRY_TOML=false
[ "$DRY_RUN" = 1 ] && DRY_TOML=true
echo "# k90 thermal step calibration" > "$TOML"
echo "version = 1" >> "$TOML"
echo "dry_run = $DRY_TOML" >> "$TOML"
echo "" >> "$TOML"
echo "[step]" >> "$TOML"
echo "seconds = $DURATION" >> "$TOML"
echo "cooldown_seconds = $COOLDOWN" >> "$TOML"
echo "cutoff = $Q$CUTOFF_REASON$Q" >> "$TOML"
echo "max_battery_temp_c10 = $max_bat" >> "$TOML"
echo "max_soc_temp_mc = $max_soc" >> "$TOML"
echo "hard_cutoff_battery_c10 = 450" >> "$TOML"
echo "hard_cutoff_soc_mc = 85000" >> "$TOML"
echo "" >> "$TOML"
echo "[pid]" >> "$TOML"
echo "# safe initial values for sm8750_k90.toml; refine after a full-length step test" >> "$TOML"
echo "pid_kp = 0.08" >> "$TOML"
echo "pid_ki = 0.02" >> "$TOML"
echo "pid_kd = 0.30" >> "$TOML"
echo "deadband_mc = 300" >> "$TOML"
echo "baseline_battery_temp_c10 = $batch0" >> "$TOML"
echo "baseline_soc_temp_mc = $soc0" >> "$TOML"
echo "baseline_cpu_max_freq_restored = true" >> "$TOML"
echo "baseline_gpu_max_pwrlevel_restored = true" >> "$TOML"

echo "wrote $CSV"
echo "wrote $TOML"
echo "cutoff=$CUTOFF_REASON max_battery_c10=$max_bat max_soc_mc=$max_soc baselines_restored=$RESTORED"
