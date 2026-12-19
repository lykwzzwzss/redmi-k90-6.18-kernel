#!/bin/sh
# 03 SurfaceFlinger/gfxinfo A/B: average FPS, 1% low, jank, power -> Markdown + CSV.
# gfxinfo is primary; SurfaceFlinger --latency is the fallback.
set -u

DRY_RUN=0
MOCK_SYSFS=""
OUT=""
OUT_SET=0
A_PKG=""
B_PKG=""
A_LABEL=baseline
B_LABEL=k90-opt
SECONDS_WINDOW=10
BETWEEN_CMD=""

usage() {
    echo "usage: $0 [--dry-run] [--mock-sysfs DIR] [--out DIR] [--package PKG] [--b-package PKG]"
    echo "       [--a-label L] [--b-label L] [--seconds N] [--between-command CMD]"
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
        --package)
            shift
            [ $# -gt 0 ] || { echo "missing value for --package" >&2; exit 2; }
            A_PKG=$1
            ;;
        --b-package)
            shift
            [ $# -gt 0 ] || { echo "missing value for --b-package" >&2; exit 2; }
            B_PKG=$1
            ;;
        --a-label)
            shift
            [ $# -gt 0 ] || { echo "missing value for --a-label" >&2; exit 2; }
            A_LABEL=$1
            ;;
        --b-label)
            shift
            [ $# -gt 0 ] || { echo "missing value for --b-label" >&2; exit 2; }
            B_LABEL=$1
            ;;
        --seconds)
            shift
            [ $# -gt 0 ] || { echo "missing value for --seconds" >&2; exit 2; }
            SECONDS_WINDOW=$1
            ;;
        --between-command)
            shift
            [ $# -gt 0 ] || { echo "missing value for --between-command" >&2; exit 2; }
            BETWEEN_CMD=$1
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
TMP_DIR=$OUT/.c03_tmp.$$
mkdir -p "$TMP_DIR"
Q='"'

if [ -z "$A_PKG" ]; then
    if [ "$DRY_RUN" = 1 ]; then
        A_PKG=com.example.game
    else
        echo "no --package given; use --package <foreground.package>" >&2
        exit 2
    fi
fi
[ -n "$B_PKG" ] || B_PKG=$A_PKG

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
    rm -rf "$TMP_DIR"
}
trap 'cleanup' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

R_TOTAL=0
R_FPS=0.0
R_LOW=0.0
R_JANK=0.0
R_P99=0.0
R_POWER=0
R_ELAPSED=0
R_SOURCE=unavailable

measure_surfaceflinger() {
    pkg=$1
    dumpsys SurfaceFlinger --list > "$TMP_DIR/layers.txt" 2>/dev/null || true
    layer=$(grep "$pkg" "$TMP_DIR/layers.txt" 2>/dev/null | head -1) || layer=""
    [ -n "$layer" ] || return 1
    dumpsys SurfaceFlinger --latency "$layer" > "$TMP_DIR/sf.txt" 2>/dev/null || return 1
    awk 'NR>1 && $2>0 { if (prev>0) print $2-prev; prev=$2 }' "$TMP_DIR/sf.txt" > "$TMP_DIR/deltas.txt"
    n=$(wc -l < "$TMP_DIR/deltas.txt" | tr -d ' ')
    [ "$n" -gt 0 ] || return 1
    avg_ns=$(awk '{s+=$1} END { if (NR>0) printf "%d", s/NR }' "$TMP_DIR/deltas.txt")
    idx=$(( (n * 99 + 99) / 100 ))
    [ "$idx" -lt 1 ] && idx=1
    p99_ns=$(sort -n "$TMP_DIR/deltas.txt" | awk -v i="$idx" 'NR==i { print; exit }')
    jank=$(awk '$1 > 33333333 { c++ } END { print c+0 }' "$TMP_DIR/deltas.txt")
    R_TOTAL=$n
    R_SOURCE=surfaceflinger
    R_FPS=$(awk -v ns="$avg_ns" 'BEGIN { if (ns>0) printf "%.1f", 1000000000/ns; else print "0.0" }')
    R_LOW=$(awk -v ns="$p99_ns" 'BEGIN { if (ns>0) printf "%.1f", 1000000000/ns; else print "0.0" }')
    R_JANK=$(awk -v j="$jank" -v t="$n" 'BEGIN { if (t>0) printf "%.2f", j*100/t; else print "0.00" }')
    R_P99=$(awk -v ns="$p99_ns" 'BEGIN { printf "%.2f", ns/1000000 }')
    return 0
}

measure() {
    label=$1
    pkg=$2
    phase=$3
    if [ "$DRY_RUN" = 1 ]; then
        if [ "$phase" = "B" ]; then
            R_TOTAL=600
            R_ELAPSED=10000
            R_FPS=60.0
            R_P99=16.8
            R_LOW=59.5
            R_JANK=0.40
            R_POWER=1100
        else
            R_TOTAL=598
            R_ELAPSED=10000
            R_FPS=59.8
            R_P99=17.2
            R_LOW=58.1
            R_JANK=1.20
            R_POWER=1200
        fi
        R_SOURCE=synthetic
        return 0
    fi

    dumpsys gfxinfo "$pkg" reset >/dev/null 2>&1 || true
    p0=$(read_power_mw)
    t0=$(now_ms)
    sleep "$SECONDS_WINDOW"
    t1=$(now_ms)
    p1=$(read_power_mw)
    elapsed=$((t1 - t0))
    [ "$elapsed" -gt 0 ] || elapsed=$((SECONDS_WINDOW * 1000))
    R_ELAPSED=$elapsed
    R_POWER=$(( (p0 + p1) / 2 ))
    dumpsys gfxinfo "$pkg" > "$TMP_DIR/gfx.txt" 2>/dev/null || true
    total=$(awk -F: '/^Total frames rendered:/ { gsub(/ /, "", $2); print $2; exit }' "$TMP_DIR/gfx.txt")
    jank_count=$(awk -F'[():%]+' '/^Janky frames:/ { gsub(/ /, "", $2); print $2; exit }' "$TMP_DIR/gfx.txt")
    p99=$(awk -F: '/^99th percentile:/ { gsub(/[ m]/, "", $2); print $2; exit }' "$TMP_DIR/gfx.txt")
    case "$total" in ''|*[!0-9]*) total="" ;; esac
    case "$jank_count" in ''|*[!0-9]*) jank_count=0 ;; esac
    case "$p99" in ''|*[!0-9.]*) p99=0 ;; esac
    if [ -n "$total" ] && [ "$total" -gt 0 ]; then
        R_TOTAL=$total
        R_SOURCE=gfxinfo
        R_FPS=$(awk -v n="$total" -v e="$elapsed" 'BEGIN { if (e>0) printf "%.1f", n*1000/e; else print "0.0" }')
        R_LOW=$(awk -v ms="$p99" 'BEGIN { if (ms>0) printf "%.1f", 1000/ms; else print "0.0" }')
        R_JANK=$(awk -v j="$jank_count" -v n="$total" 'BEGIN { if (n>0) printf "%.2f", j*100/n; else print "0.00" }')
        R_P99=$p99
        return 0
    fi
    if measure_surfaceflinger "$pkg"; then
        return 0
    fi
    echo "warn: no gfxinfo/SurfaceFlinger data for $pkg" >&2
    R_SOURCE=unavailable
    return 0
}

measure "$A_LABEL" "$A_PKG" A
A_TOTAL=$R_TOTAL
A_FPS=$R_FPS
A_LOW=$R_LOW
A_JANK=$R_JANK
A_P99=$R_P99
A_POWER=$R_POWER
A_ELAPSED=$R_ELAPSED
A_SOURCE=$R_SOURCE

if [ -n "$BETWEEN_CMD" ] && [ "$DRY_RUN" = 0 ]; then
    sh -c "$BETWEEN_CMD" || echo "warn: between-command failed" >&2
fi

measure "$B_LABEL" "$B_PKG" B
B_TOTAL=$R_TOTAL
B_FPS=$R_FPS
B_LOW=$R_LOW
B_JANK=$R_JANK
B_P99=$R_P99
B_POWER=$R_POWER
B_ELAPSED=$R_ELAPSED
B_SOURCE=$R_SOURCE

CSV=$OUT/fps_power_ab.csv
MD=$OUT/fps_power_ab.md
echo "label,package,avg_fps,one_percent_low_fps,jank_pct,p99_ms,power_mw,frames,elapsed_ms,source,dry_run" > "$CSV"
echo "$A_LABEL,$A_PKG,$A_FPS,$A_LOW,$A_JANK,$A_P99,$A_POWER,$A_TOTAL,$A_ELAPSED,$A_SOURCE,$DRY_RUN" >> "$CSV"
echo "$B_LABEL,$B_PKG,$B_FPS,$B_LOW,$B_JANK,$B_P99,$B_POWER,$B_TOTAL,$B_ELAPSED,$B_SOURCE,$DRY_RUN" >> "$CSV"
echo "# K90 FPS / power A/B" > "$MD"
echo "" >> "$MD"
echo "| label | package | avg FPS | 1% low FPS | jank % | p99 ms | power mW | frames | source |" >> "$MD"
echo "|---|---|---:|---:|---:|---:|---:|---:|---|" >> "$MD"
echo "| $A_LABEL | $A_PKG | $A_FPS | $A_LOW | $A_JANK | $A_P99 | $A_POWER | $A_TOTAL | $A_SOURCE |" >> "$MD"
echo "| $B_LABEL | $B_PKG | $B_FPS | $B_LOW | $B_JANK | $B_P99 | $B_POWER | $B_TOTAL | $B_SOURCE |" >> "$MD"
echo "" >> "$MD"
echo "A: $SECONDS_WINDOW s window; B runs after optional --between-command." >> "$MD"
if [ "$A_LABEL" = "$B_LABEL" ] && [ "$A_PKG" = "$B_PKG" ]; then
    echo "note: A and B labels/packages are identical; use --b-package or --between-command to compare configurations." >> "$MD"
fi
echo "wrote $CSV"
echo "wrote $MD"
