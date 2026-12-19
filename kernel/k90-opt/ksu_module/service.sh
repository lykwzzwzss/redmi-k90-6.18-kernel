#!/system/bin/sh
# k90-optd KernelSU late_start 服务脚本
# 默认首启以只读 dry-run 方式运行；通过 /data/adb/k90_opt/daemon.conf 的 DRY_RUN=0 启用写入。
MODDIR=${0%/*}
DATA_DIR=/data/adb/k90_opt
CONF="$DATA_DIR/daemon.conf"
BIN="$MODDIR/bin/k90-optd"
LOG="$DATA_DIR/k90-optd.log"
PIDFILE="$DATA_DIR/k90-optd.pid"

mkdir -p "$DATA_DIR"
if [ ! -f "$CONF" ] && [ -f "$MODDIR/config/daemon.conf" ]; then
    cp "$MODDIR/config/daemon.conf" "$CONF"
fi

DRY_RUN=1
INTERVAL_MS=500
CONFIG_FILE="$MODDIR/config/sm8750_k90.toml"
if [ -f "$CONF" ]; then
    . "$CONF"
fi

# 停止旧实例（daemon 收到 SIGTERM 会全量解冻后退出）
if [ -f "$PIDFILE" ]; then
    OLD_PID=$(cat "$PIDFILE" 2>/dev/null)
    if [ -n "$OLD_PID" ] && kill -0 "$OLD_PID" 2>/dev/null; then
        kill "$OLD_PID" 2>/dev/null
        sleep 1
    fi
fi

# 等待开机完成（最多 10 分钟，超时后仍尝试启动）
WAITED=0
while [ "$(getprop sys.boot_completed)" != "1" ] && [ "$WAITED" -lt 300 ]; do
    sleep 2
    WAITED=$((WAITED + 1))
done

if [ ! -x "$BIN" ]; then
    echo "[service] k90-optd binary missing: $BIN" >> "$LOG"
    exit 0
fi

# 日志超过 1MB 时简单轮转
if [ -f "$LOG" ]; then
    SIZE=$(wc -c < "$LOG" 2>/dev/null || echo 0)
    if [ "$SIZE" -gt 1048576 ]; then
        mv "$LOG" "$LOG.1"
    fi
fi

set -- --config "$CONFIG_FILE" --interval-ms "$INTERVAL_MS"
case "$DRY_RUN" in
    0|false|off|no) ;;
    *) set -- "$@" --dry-run ;;
esac

echo "[service] starting k90-optd: $* (DRY_RUN=$DRY_RUN)" >> "$LOG"
nohup "$BIN" "$@" >> "$LOG" 2>&1 &
echo $! > "$PIDFILE"
