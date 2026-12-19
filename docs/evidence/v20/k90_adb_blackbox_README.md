# k90_adb_blackbox.sh — 设备端 ADB 掉线黑盒采集（离线提供，未在设备执行）

文件：`evidence/k90_adb_blackbox.sh`

- 已通过 `sh -n` 与 `dash -n` 语法检查；**未上机执行**。
- 仅写 `/data/local/tmp/k90_adbb/`；不写 sysfs、不复位 USB、不重启、不依赖 adb。
- 设计用途：在 host 侧 adb 掉线后继续记录设备状态，区分 adbd 用户态、USB 组合、控制器三类原因。

## 启动（由用户/root agent 在设备连接时执行）

```bash
adb -P 5038 push /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v20/evidence/k90_adb_blackbox.sh /data/local/tmp/
adb -P 5038 shell 'su -c "chmod 755 /data/local/tmp/k90_adb_blackbox.sh; nohup sh /data/local/tmp/k90_adb_blackbox.sh >/dev/null 2>&1 &"'
adb -P 5038 shell 'su -c "tail -n 3 /data/local/tmp/k90_adbb/heartbeat.log"'
```

建议在 `sys.boot_completed=1` 后再启动，避免 boot 期 USB 组合切换混入。

## 采集内容

| 文件 | 内容 |
|---|---|
| `context.log` | 启动时 props、adbd/usbd、`/dev/usb-ffs/adb`、UDC、模块、`dumpsys usb` 前 120 行 |
| `heartbeat.log` | 每 2s：时间、uptime、boot_completed、`init.svc.adbd`、adbd PID/状态、`sys.usb.state/config`、`sys.usb.ffs.ready`、UDC state |
| `dmesg.log` | `dmesg -w` 过滤 `SDE_DIAG`；包含 `USB_STATE`、`cur_role`、PULLUP、adbd 服务等 |
| `logcat.log` | `logcat -b all -v threadtime -f ... -r 8192 -n 4`，设备端旋转落盘；包含 adbd/usbd/UsbFfs |

## 回收

```bash
adb -P 5038 shell 'su -c "tar -cf /data/local/tmp/k90_adbb.tar -C /data/local/tmp k90_adbb"'
adb -P 5038 pull /data/local/tmp/k90_adbb.tar .
```

## 停止

```bash
adb -P 5038 shell 'su -c "touch /data/local/tmp/k90_adbb/stop"'
```

或重启设备。脚本会杀掉 dmesg/logcat 子进程并删除 pid 文件。

## 分析要点

1. 先看 `heartbeat.log` 是否在掉线时间点连续；若断档，设备可能整体卡死/挂起（或脚本被杀）。
2. `adbd` PID 是否变化、`init.svc.adbd` 是否变化；变化 → adbd 进程级重启。
3. UDC state、`sys.usb.state`、`sys.usb.ffs.ready` 是否变化；变化 → USB 组合/UDC 级。
4. `dmesg.log` 在掉线时刻是否有 `USB_STATE`、`cur_role`、`PULLUP`、`dwc3`、`adbd`；没有 → 控制器没掉。
5. `logcat.log` 中 adbd 的 `UsbFfs: connection terminated`、`failed with error`、`read/write ... failed`、`opening control endpoint`；结合 host 侧 ClearFeature/重置/重启时间。
6. 与 host 侧第 2 节的时间戳对齐；建议同时记录每次 host adb 命令失败的时间。

## 限制

- 它是用户态日志器，不是内核 trace；如果控制器静默、不打印任何事件，仍不能只凭 dmesg 排除硬件/stall。需要更深的 USB 追踪时，另行评估 host usbmon/ETW 或设备 USB trace，不在本轮最小脚本内。
- 脚本未上机验证；若某个 toybox 命令在设备上不可用，脚本会在局部报错但主循环不应退出（命令都带 2>/dev/null，循环里的 `set --`/`cut` 失败为空）。
- `dmesg -w | grep --line-buffered -v SDE_DIAG` 依赖设备 grep 支持 `--line-buffered`；此前设备上的 `_snap.sh` 已用过同样写法。若日志不实时，仍可用 heartbeat 判定时间。
- `logcat -f` 会从当前日志位置开始，不清空已有缓冲区；旋转文件为 `logcat.log`、`logcat.log.1`...，注意回收全部文件（tar 整个目录即可）。
