#!/bin/sh
# 04 cgroup v2 freezer latency + whitelist keepalive + PSI/MGLRU retention.
# Measures freeze/thaw latency, memory.current retained after memory.reclaim,
# and counts whitelist UID cgroups that are frozen. Restores original freeze state.
set -u

DRY_RUN=0
MOCK_SYSFS=""
OUT=""
OUT_SET=0
UID_ARG=""
PID_ARG=""
WHITELIST_UIDS=1000
RECLAIM=32M
TIMEOUT_MS=1000

usage() {
    echo "usage: $0 [--dry-run] [--mock-sysfs DIR] [--out DIR] [--uid UID] [--pid PID]"
    echo "       [--whitelist-uids U1,U2] [--reclaim BYTES] [--timeout-ms N]"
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
        --uid)
            shift
            [ $# -gt 0 ] || { echo "missing value for --uid" >&2; exit 2; }
            UID_ARG=$1
            ;;
        --pid)
            shift
            [ $# -gt 0 ] || { echo "missing value for --pid" >&2; exit 2; }
            PID_ARG=$1
            ;;
        --whitelist-uids)
            shift
            [ $# -gt 0 ] || { echo "missing value for --whitelist-uids" >&2; exit 2; }
            WHITELIST_UIDS=$1
            ;;
        --reclaim)
            shift
            [ $# -gt 0 ] || { echo "missing value for --reclaim" >&2; exit 2; }
            RECLAIM=$1
            ;;
        --timeout-ms)
            shift
            [ $# -gt 0 ] || { echo "missing value for --timeout-ms" >&2; exit 2; }
            TIMEOUT_MS=$1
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
STATE_DIR=$OUT/.c04_state.$$
mkdir -p "$STATE_DIR"
Q='"'
CG_ROOT=$SYS_ROOT/sys/fs/cgroup
CAND=""
T0=0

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

wait_state() {
    expected=$1
    start=$2
    deadline=$((start + TIMEOUT_MS))
    while [ "$(now_ms)" -lt "$deadline" ]; do
        ev=$(read_val "$CAND/cgroup.events")
        case "$ev" in
            *"frozen $expected"*)
                now=$(now_ms)
                echo $((now - start))
                return 0
                ;;
        esac
        sleep 0.01 2>/dev/null || sleep 1
    done
    now=$(now_ms)
    echo $((now - start))
    return 1
}

read_psi() {
    f=$SYS_ROOT/proc/pressure/memory
    some=$(awk '/^some / { print $2 }' "$f" 2>/dev/null | cut -d= -f2)
    full=$(awk '/^full / { print $2 }' "$f" 2>/dev/null | cut -d= -f2)
    [ -n "$some" ] || some=0.00
    [ -n "$full" ] || full=0.00
    echo "$some $full"
}

count_whitelist() {
    WL_COUNT=0
    WL_FROZEN=0
    for d in "$CG_ROOT"/uid_*/pid_*; do
        [ -f "$d/cgroup.freeze" ] || continue
        parent=$(basename "$(dirname "$d")")
        wuid=$(echo "$parent" | cut -c5-)
        case ",$WHITELIST_UIDS," in
            *",$wuid,"*)
                WL_COUNT=$((WL_COUNT + 1))
                fv=$(read_val "$d/cgroup.freeze")
                [ "$fv" = "1" ] && WL_FROZEN=$((WL_FROZEN + 1))
                ;;
        esac
    done
}

find_candidate() {
    if [ -n "$UID_ARG" ] && [ -n "$PID_ARG" ]; then
        d=$CG_ROOT/uid_$UID_ARG/pid_$PID_ARG
        if [ -d "$d" ] && [ -f "$d/cgroup.freeze" ]; then
            CAND=$d
            return 0
        fi
        return 1
    fi
    for d in "$CG_ROOT"/uid_*/pid_*; do
        [ -f "$d/cgroup.freeze" ] || continue
        parent=$(basename "$(dirname "$d")")
        uid=$(echo "$parent" | cut -c5-)
        if [ -n "$UID_ARG" ] && [ "$uid" != "$UID_ARG" ]; then
            continue
        fi
        if [ -n "$PID_ARG" ]; then
            pid=$(basename "$d" | cut -c5-)
            [ "$pid" = "$PID_ARG" ] || continue
        fi
        case ",$WHITELIST_UIDS," in
            *",$uid,"*) continue ;;
        esac
        CAND=$d
        return 0
    done
    return 1
}

restore_state() {
    if [ "$DRY_RUN" = 1 ] || [ -z "$CAND" ]; then
        return 0
    fi
    if [ -f "$STATE_DIR/orig_freeze" ]; then
        orig=$(cat "$STATE_DIR/orig_freeze")
        write_file "$CAND/cgroup.freeze" "$orig"
    fi
}

cleanup() {
    restore_state
    rm -rf "$STATE_DIR"
}
trap 'cleanup' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

CSV=$OUT/freezer_mglru.csv
TOML=$OUT/freezer_mglru.toml
echo "uid,pid,freeze_ms,thaw_ms,psi_some_avg10,psi_full_avg10,mglru_enabled,mglru_min_ttl_ms,memory_before_bytes,memory_after_bytes,retention_pct,whitelist_cgroups,whitelist_frozen,dry_run" > "$CSV"

if [ "$DRY_RUN" = 1 ]; then
    if [ -n "$UID_ARG" ]; then uid=$UID_ARG; else uid=1000; fi
    if [ -n "$PID_ARG" ]; then pid=$PID_ARG; else pid=201; fi
    freeze_ms=12
    thaw_ms=8
    psi_some=1.00
    psi_full=0.20
    mglru_enabled=0x0007
    min_ttl=0
    mem_before=134217728
    mem_after=100663296
    retention=75.0
    wl_count=1
    wl_frozen=0
    echo "$uid,$pid,$freeze_ms,$thaw_ms,$psi_some,$psi_full,$mglru_enabled,$min_ttl,$mem_before,$mem_after,$retention,$wl_count,$wl_frozen,1" >> "$CSV"
else
    if ! find_candidate; then
        echo "no eligible cgroup found under $CG_ROOT (use --uid/--pid or --whitelist-uids)" >&2
        exit 1
    fi
    parent=$(basename "$(dirname "$CAND")")
    uid=$(echo "$parent" | cut -c5-)
    pid=$(basename "$CAND" | cut -c5-)
    orig_freeze=$(read_val "$CAND/cgroup.freeze")
    case "$orig_freeze" in ''|*[!0-9]*) orig_freeze=0 ;; esac
    echo "$orig_freeze" > "$STATE_DIR/orig_freeze"
    if [ "$orig_freeze" = "1" ]; then
        write_file "$CAND/cgroup.freeze" 0
        wait_state 0 "$(now_ms)" >/dev/null 2>&1 || true
    fi
    t0=$(now_ms)
    write_file "$CAND/cgroup.freeze" 1
    freeze_ms=$(wait_state 1 "$t0")
    t0=$(now_ms)
    write_file "$CAND/cgroup.freeze" 0
    thaw_ms=$(wait_state 0 "$t0")
    mem_before=$(read_val "$CAND/memory.current")
    case "$mem_before" in ''|*[!0-9]*) mem_before=0 ;; esac
    if [ -f "$CAND/memory.reclaim" ]; then
        t0=$(now_ms)
        write_file "$CAND/cgroup.freeze" 1
        wait_state 1 "$t0" >/dev/null 2>&1 || true
        write_file "$CAND/memory.reclaim" "$RECLAIM"
        sleep 0.2 2>/dev/null || sleep 1
        mem_after=$(read_val "$CAND/memory.current")
        case "$mem_after" in ''|*[!0-9]*) mem_after=0 ;; esac
        t0=$(now_ms)
        write_file "$CAND/cgroup.freeze" 0
        wait_state 0 "$t0" >/dev/null 2>&1 || true
    else
        mem_after=$mem_before
    fi
    psi=$(read_psi)
    psi_some=$(echo "$psi" | cut -d' ' -f1)
    psi_full=$(echo "$psi" | cut -d' ' -f2)
    mglru_enabled=$(read_val "$SYS_ROOT/sys/kernel/mm/lru_gen/enabled")
    [ -n "$mglru_enabled" ] || mglru_enabled=0
    min_ttl=$(read_val "$SYS_ROOT/sys/kernel/mm/lru_gen/min_ttl_ms")
    [ -n "$min_ttl" ] || min_ttl=0
    retention=$(awk -v a="$mem_before" -v b="$mem_after" 'BEGIN { if (a>0) printf "%.1f", b*100/a; else print "0.0" }')
    count_whitelist
    wl_count=$WL_COUNT
    wl_frozen=$WL_FROZEN
    echo "$uid,$pid,$freeze_ms,$thaw_ms,$psi_some,$psi_full,$mglru_enabled,$min_ttl,$mem_before,$mem_after,$retention,$wl_count,$wl_frozen,0" >> "$CSV"
fi

DRY_TOML=false
[ "$DRY_RUN" = 1 ] && DRY_TOML=true
echo "# k90 cgroup freezer / PSI / MGLRU calibration" > "$TOML"
echo "version = 1" >> "$TOML"
echo "dry_run = $DRY_TOML" >> "$TOML"
echo "" >> "$TOML"
echo "[freezer]" >> "$TOML"
echo "uid = $uid" >> "$TOML"
echo "pid = $pid" >> "$TOML"
echo "freeze_ms = $freeze_ms" >> "$TOML"
echo "thaw_ms = $thaw_ms" >> "$TOML"
echo "whitelist_cgroups = $wl_count" >> "$TOML"
echo "whitelist_frozen = $wl_frozen" >> "$TOML"
echo "" >> "$TOML"
echo "[psi_mglru]" >> "$TOML"
echo "psi_some_avg10 = $psi_some" >> "$TOML"
echo "psi_full_avg10 = $psi_full" >> "$TOML"
echo "mglru_enabled = $Q$mglru_enabled$Q" >> "$TOML"
echo "mglru_min_ttl_ms = $min_ttl" >> "$TOML"
echo "memory_before_bytes = $mem_before" >> "$TOML"
echo "memory_after_bytes = $mem_after" >> "$TOML"
echo "retention_pct = $retention" >> "$TOML"

echo "wrote $CSV"
echo "wrote $TOML"
echo "freeze_ms=$freeze_ms thaw_ms=$thaw_ms retention_pct=$retention whitelist_frozen=$wl_frozen"
