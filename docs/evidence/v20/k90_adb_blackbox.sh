#!/system/bin/sh
# k90_adb_blackbox.sh
# Offline-provided device-side black box for REDMI K90 (annibale) 6.18 ADB-drop diagnosis.
# Writes ONLY under /data/local/tmp/k90_adbb/. No sysfs writes, no USB reset, no reboot.
# Start once as root after boot; it survives adb/USB drops because it never talks to adb.
# Stop: touch /data/local/tmp/k90_adbb/stop  (or reboot).

BASE=/data/local/tmp/k90_adbb
HB=$BASE/heartbeat.log
DM=$BASE/dmesg.log
LC=$BASE/logcat.log
CTX=$BASE/context.log

mkdir -p "$BASE" 2>/dev/null || exit 1

# single-instance guard
if [ -f "$BASE/pid" ]; then
    old=$(cat "$BASE/pid" 2>/dev/null)
    if [ -n "$old" ] && kill -0 "$old" 2>/dev/null; then
        echo "k90_adb_blackbox already running (pid $old)"
        exit 0
    fi
fi
echo $$ > "$BASE/pid"
rm -f "$BASE/stop"

# one-shot context snapshot
{
    echo "=== date / uptime ==="
    date 2>&1
    cat /proc/uptime 2>&1
    echo "=== usb/adb props ==="
    getprop 2>/dev/null | grep -E '^(sys\.usb|persist\.sys\.usb|init\.svc\.adbd|vendor\.usb|ro\.boot\.mode|sys\.boot_completed)' | sort
    echo "=== adbd/usbd ==="
    ps -A 2>/dev/null | grep -E 'adbd|usbd'
    echo "=== /dev/usb-ffs/adb ==="
    ls -la /dev/usb-ffs/adb 2>&1
    echo "=== UDC ==="
    ls -la /sys/class/udc 2>&1
    for u in /sys/class/udc/*; do
        [ -e "$u/state" ] || continue
        echo "$u: state=$(cat "$u/state" 2>/dev/null) speed=$(cat "$u/current_speed" 2>/dev/null) function=$(cat "$u/function" 2>/dev/null)"
    done
    echo "=== modules ==="
    grep -E 'dwc3|f_fs|usb_f|phy_msm' /proc/modules 2>&1
    echo "=== dumpsys usb (head 120) ==="
    dumpsys usb 2>&1 | head -n 120
} > "$CTX" 2>&1

# kernel log stream; SDE_DIAG is the dominant noise source on this device.
dmesg -w 2>/dev/null | grep --line-buffered -v SDE_DIAG >> "$DM" &
DM_PID=$!

# logcat writes directly to rotating files on the device; no host adb stream involved.
logcat -b all -v threadtime -f "$LC" -r 8192 -n 4 &
LC_PID=$!

echo "start $(date '+%Y-%m-%d %H:%M:%S') uptime=$(cut -d' ' -f1 /proc/uptime) pid=$$" >> "$HB"

while [ ! -f "$BASE/stop" ]; do
    ts=$(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null)
    up=$(cut -d' ' -f1 /proc/uptime 2>/dev/null)
    boot=$(getprop sys.boot_completed 2>/dev/null)
    adbsvc=$(getprop init.svc.adbd 2>/dev/null)
    usbstate=$(getprop sys.usb.state 2>/dev/null)
    usbcfg=$(getprop sys.usb.config 2>/dev/null)
    ffsready=$(getprop sys.usb.ffs.ready 2>/dev/null)
    adbpid=$(pidof adbd 2>/dev/null)
    adbstate=""
    if [ -n "$adbpid" ]; then
        set -- $(cat /proc/$adbpid/stat 2>/dev/null)
        adbstate="state=${3:-?}"
    fi
    udc=""
    for u in /sys/class/udc/*; do
        [ -e "$u/state" ] || continue
        udc="$udc $(basename "$u")=$(cat "$u/state" 2>/dev/null)"
    done
    echo "$ts up=$up boot=$boot adbd_svc=$adbsvc adbd=$adbpid/$adbstate usb_state=$usbstate usb_config=$usbcfg ffs_ready=$ffsready udc=$udc" >> "$HB"
    sleep 2
done

kill "$DM_PID" "$LC_PID" 2>/dev/null
pkill -f 'dmesg -w' 2>/dev/null
pkill -f 'logcat -b all -v threadtime' 2>/dev/null
rm -f "$BASE/pid"
echo "stop $(date '+%Y-%m-%d %H:%M:%S')" >> "$HB"
