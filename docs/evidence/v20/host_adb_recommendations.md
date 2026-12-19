# 宿主侧 ADB 稳定化与证据采集建议（REDMI K90 / annibale）

- 适用：Windows 主机 + `adb -P 5038`（当前只有一个 5038 server，无 5037）。
- 状态：本轮仅离线提供建议与命令；**未执行**任何 adb / fastboot 命令，未连接设备。
- 目标：先排除/修复 host-side adb server 生命周期与 USB 接口重置，再判断是否需要设备侧改动。

## 0. 为什么先查宿主侧

设备侧证据（详见主报告第 2 节）：稳态掉线时内核没有 dwc3/ssusb/USB_STATE/cur_role/adbd 服务重启事件；主机 adb server 仍能返回 `no devices/emulators found` / `device not found`；Windows PnP 一直 OK。

一条与现有现象吻合的机制（AOSP adbd 源码注释明确提到）：

1. 工具包装器在命令结束时清理子进程 `adb.exe`，持有 WinUSB 句柄的 adb server 被终止或重启。
2. 下一次打开/复位 USB 接口时，主机可能发送 ClearFeature(HALT)/reset；较新的设备内核对 f_fs 在途读会取消。
3. adbd 只在“尚未读到任何数据”时对 `-EPIPE` 重新提交；一旦 `connection_started_` 为真，同样的错误会触发 `HandleError()`，UsbFfs 连接被拆掉重建。
4. 结果是：adbd PID 不变、init 不重启 adbd、内核 USB_STATE 不变；主机 adb server 却丢失 transport；Windows PnP 仍正常。

参考（AOSP adb main，设备上的 Android 15 实现可能略有差异）：

- `daemon/usb.cpp`：`HandleEvents()` 的 ClearFeature(HALT)/新内核取消读特判（约 505 行）；`HandleError()`/monitor thread 逻辑。
  <https://android.googlesource.com/platform/packages/modules/adb/+/refs/heads/main/daemon/usb.cpp>
- `daemon/usb_ffs.cpp`：ffs 端点与 ZLP 缓冲。
  <https://android.googlesource.com/platform/packages/modules/adb/+/refs/heads/main/daemon/usb_ffs.cpp>
- `client/usb_libusb.cpp` / `usb_libusb_device.cpp`：`LibUsbConnection::Reset()` 调用 `libusb_reset_device()`。
  <https://android.googlesource.com/platform/packages/modules/adb/+/refs/heads/main/client/usb_libusb.cpp>
  <https://android.googlesource.com/platform/packages/modules/adb/+/refs/heads/main/client/usb_libusb_device.cpp>

本机摘录：`evidence/raw/aosp_adbd_usb_excerpt.txt`。

## 1. 推荐的主机侧修复/使用方式

### 1.1 固定一个 adb server，放在工具包装器进程树之外

在普通 PowerShell 窗口（不由 agent/工具包装器托管）执行：

```powershell
$env:ANDROID_ADB_SERVER_PORT = '5038'
adb -P 5038 start-server
adb -P 5038 devices -l
```

- 之后所有命令统一 `adb -P 5038`（或保持 `ANDROID_ADB_SERVER_PORT=5038`）。
- **不要**在命令之间执行 `taskkill /im adb.exe`、`Stop-Process -Name adb`、`adb kill-server`，也不要让包装器清理子进程 `adb.exe`。
- 让 adb server 作为独立进程常驻（例如从独立终端启动，或设置为登录后的计划任务）；不要每条命令自动拉起、退出又杀掉。
- 当前没有 5037 server；不要同时运行 5037/5038 两套 server（两套 server 可能各自持有 WinUSB 句柄，造成 `device not found`/`unauthorized` 竞争）。

### 1.2 不要用宿主侧长流 logcat 压测 USB

改为设备端落盘（需要 root shell）：

```powershell
adb -P 5038 shell 'su -c "nohup logcat -b all -v threadtime -f /data/local/tmp/k90_logcat.log -r 8192 -n 4 >/dev/null 2>&1 &"'
```

需要时再 `adb -P 5038 pull /data/local/tmp/k90_logcat.log`。这样即使 host adb server 重启，设备端日志仍连续；也避免 v17 那种“boot 期 + logcat 长流”的误报。

### 1.3 长采集/自动化前等待开机完成

```powershell
adb -P 5038 wait-for-device
adb -P 5038 shell 'while [ "$(getprop sys.boot_completed)" != "1" ]; do sleep 1; done; while [ "$(getprop init.svc.bootanim)" != "stopped" ]; do sleep 1; done'
Start-Sleep -Seconds 10
```

不要在 `adb devices` 刚出现时（boot+20s 左右）开始长连接；6.18 在 boot 期会做一次 USB 组合切换（见主报告 2.2）。

### 1.4 Windows USB 电源管理（缓解，不是根因）

- 设备管理器 → USB 根集线器 / ADB 设备 → 电源管理 → 取消“允许计算机关闭此设备以节约电源”。
- 控制面板 → 电源选项 → 更改计划设置 → 更改高级电源设置 → USB 设置 → USB 选择性暂停 → 禁用。
- 只有在确认掉线与 Windows PnP/USB 电源事件对应时，才把它当作修复；不要把它当作首选解释。

### 1.5 不要在“no devices”时直接重插

重插会掩盖 transport 层证据。先按第 2 节抓 host 证据；确实需要恢复时，也先保存日志再重插。

## 2. 掉线时采集宿主侧证据（只读命令）

```powershell
# 时间戳
Get-Date -Format o

# server 是否还在、设备列表
netstat -ano | findstr ":5037 :5038"
Get-CimInstance Win32_Process -Filter "Name='adb.exe'" | Select-Object ProcessId,CreationDate,CommandLine | Format-List
adb -P 5038 devices -l
adb -P 5038 get-state

# 设备侧即时状态（如果还能执行）
adb -P 5038 shell 'cat /proc/uptime; echo ---; getprop sys.usb.state; getprop sys.usb.config; getprop sys.usb.ffs.ready; getprop init.svc.adbd; pidof adbd; ls -la /sys/class/udc/*/state 2>/dev/null | head'

# Windows PnP/USB 事件
Get-WinEvent -FilterHashtable @{LogName='System'; StartTime=(Get-Date).AddMinutes(-10)} |
  Where-Object {$_.ProviderName -match 'USB|Kernel-PnP'} |
  Format-Table TimeCreated,ProviderName,Id,Message -AutoSize
```

server 日志（诊断模式，独立窗口；不要日常使用）：

```powershell
$env:ADB_TRACE = 'usb,transport,server'
adb -P 5038 nodaemon server 2>&1 | Tee-Object -FilePath "$env:TEMP\k90_adb_server.log"
```

注意：`nodaemon` server 随窗口关闭而退出；它只用于诊断。正常使用请用 1.1 的常驻 server。

## 3. 判读

| 现象 | 倾向 |
|---|---|
| `adb devices -l` 为空；`netstat` 显示 5038 server 仍在；`Get-CimInstance` 中 adb.exe 的 PID/启动时间在掉线前后变化 | host server 生命周期（重启/被杀） |
| `adb devices -l` 显示 `offline` / `unauthorized`，而非空 | 设备仍被 host 看到；不是 USB 断开 |
| server 日志在掉线附近出现 reset/error/ClearFeature/transport removed；设备黑盒 `heartbeat` 连续，logcat 有 adbd `UsbFfs`/`failed with error` | host 触发 + adbd 对取消读的处理；不是控制器掉线 |
| 设备黑盒 `heartbeat` 中断、adbd PID 变化、`sys.usb.state` 变化、dmesg 出现 USB_STATE/cur_role | 设备侧问题，转设备侧分析 |
| 设备黑盒连续、adbd 不变、无 USB 事件，server 日志也没有错误 | 更像 host 侧 WinUSB/server 状态或 PnP；检查 Windows 事件与 server 列表 |

## 4. 与设备侧黑盒的配合

设备端脚本：`evidence/k90_adb_blackbox.sh`（说明：`k90_adb_blackbox_README.md`）。上机后从 1.1 的 server 推送并启动；掉线期间它继续记录，恢复后回收 `k90_adbb.tar`，与本节 host 侧时间戳对齐。

