# Phase 2C-v20 — REDMI K90（annibale）触摸复核与 ADB 掉线离线定位

- 日期：2026-12-18
- 设备：REDMI K90 / annibale / 2510DRK44C / SM8750 / 当前槽位 `_b` / Android 15 用户态
- 目标内核：`6.18.39-android17-6-maybe-dirty-4k`（v18 基线）
- 模式：**纯离线**。本轮未执行 adb / fastboot，未刷机、未重启、未 kill 进程；未连接设备；未修改任何禁改分区或镜像。
- 结论预览：v19 触摸修复复核通过；ADB 未发现可证实的设备侧内核缺陷，本轮**不改内核**；v20 候选镜像是 v18/v18/v8 的字节相同副本（新文件名 + 新校验清单），刷入它们不会改变 ADB 行为。

## 0. 交付物与状态

| 文件 | 说明 |
|---|---|
| `phase2c_v20/PHASE2C_V20_REPORT.md` | 本报告 |
| `phase2c_v20/boot_618_v20_ksu_avb.img` | = `boot_618_v18_ksu_avb.img` 字节相同（KernelSU 3.3.1 内核） |
| `phase2c_v20/vendor_boot_618_phase2c_v20_avb.img` | = `vendor_boot_618_phase2c_v18_avb.img` 字节相同 |
| `phase2c_v20/vendor_dlkm_618_v20.img` | = `vendor_dlkm_618_v8.img` 字节相同（含 v19 goodix_core.ko） |
| `phase2c_v20/evidence/` | 复核、ADB 证据、源码 diff、构建日志、宿主建议、设备端黑盒脚本 |

本轮没有新增编译；没有新的内核 `.config`、DTB、vendor_boot ramdisk 或 init 脚本改动。v20 的三张镜像只改了交付文件名，SHA256 与 v18/v8 完全相同。

## 1. v19 触摸产物复核（未重做、未推翻）

### 1.1 历史基线哈希（全部未变）

| 镜像 | SHA256 | 结果 |
|---|---|---|
| `boot_618_v18_ksu_avb.img` | `5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0` | 与 v18/任务给定一致 |
| `vendor_boot_618_phase2c_v18_avb.img` | `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8` | 一致 |
| `vendor_dlkm_618_v7.img` | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` | 一致 |
| `vendor_boot_618_phase2c_v18_battery_candidate_avb.img` | `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec` | 未触碰；未验证，未纳入本轮候选 |
| `vendor_dlkm_618_v8.img` | `8887ba8bf8d1caa2fce501b61a3c864eb38777ddfe2ec3e3688ceff88387d06f` | v19 触摸候选 |

### 1.2 补丁、源码与模块

补丁仍是 v19 的两处最小改动（`vendor/xiaomi/proprietary/touch/driver/warsaw/goodix_9916k/goodix_ts_core.c`）：

```diff
--- /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v19/evidence/goodix_ts_core.c.orig	2026-12-18 10:32:38.820923963 +0800
+++ /home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/warsaw/goodix_9916k/goodix_ts_core.c	2026-12-18 10:32:43.128139630 +0800
@@ -41,7 +41,7 @@
 #define PINCTRL_STATE_SUSPEND		"pmx_ts_suspend"
 #define PINCTRL_STATE_BOOT			"pmx_ts_boot"
 
-#define HTC_PROJECT_CFG_NAME		"warsaw_gtp_thp_config.ini"
+#define HTC_PROJECT_CFG_NAME		"annibale_gtp_thp_config.ini"
 
 #ifdef CONFIG_TOUCH_BOOST
 #define EVENT_INPUT 0x1
@@ -2039,10 +2039,16 @@
 #endif
 
 	/* set input parameters */
+	/*
+	 * Match the stock p11/annibale driver: the MT ranges are inclusive and
+	 * must be panel_max_x/y - 1.  The touchfeature HAL validates
+	 * EVIOCGABS(ABS_MT_POSITION_X/Y).maximum ==
+	 * x_resolution * super_resolution_factor - 1.
+	 */
 	input_set_abs_params(input_dev, ABS_MT_POSITION_X,
-				0, ts_bdata->panel_max_x, 0, 0);
+				0, ts_bdata->panel_max_x - 1, 0, 0);
 	input_set_abs_params(input_dev, ABS_MT_POSITION_Y,
-				0, ts_bdata->panel_max_y, 0, 0);
+				0, ts_bdata->panel_max_y - 1, 0, 0);
 	input_set_abs_params(input_dev, ABS_MT_TOUCH_MAJOR,
 				0, ts_bdata->panel_max_w, 0, 0);
 	input_set_abs_params(input_dev, ABS_MT_WIDTH_MAJOR,
```

完整 diff 见 `evidence/source/goodix_ts_core_v8_minimal.diff`。

- 源码改前 SHA256 `d0049fae7947b188fff8a3b69a1a72a7970965718c7b586f5563bff32c9e25ec`，改后 `725d389aad8dfd7ac4870f28c447a83823d5158f1696f2f81101023115cce581`（本次复核一致）。
- `goodix_core.ko`：559656 B，SHA256 `c6a0f149a853e23b2cb715804f407d2a69dee0d55159f8ede0b2eb23732a34fb`。
- `modinfo`：`depends=xiaomi_touch`，`vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`。
- v19 构建：`BUILD_RC=0`，Elapsed 76.876 s，使用规定的低内存 Bazel 参数：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/xiaomi/proprietary/touch/driver:sun_perf_goodix_core
```

日志：`evidence/review/v19_goodix_core_v8_build.log`。本轮未重新编译（避免重复大规模工作），只做离线核对。

### 1.3 闭包、CRC、解包与 v7→v8 差异

```text
modules=193 phase1=182 phase2=0 phase1_gki=2
UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0
```

- 使用 `phase2_module_closure.py`，合并集合 193 模块（v18 ramdisk 190 + vendor_dlkm 3），结果与 v19 一致。
- 本次用 `fsck.erofs --extract` 分别解包 `vendor_dlkm_618_v7.img` 与 `vendor_dlkm_618_v8.img`：两边都是 7 个普通文件；**只有 `lib/modules/goodix_core.ko` 不同**（v7 `2f3cfd89...` → v8 `c6a0f149...`），其余 `k90_dlkm_ready.ko`、`qcom_q6v5_pas.ko`、`modules.alias/.dep/.load/.softdep` 字节相同。
- v8 为 EROFS（块大小 4096、LZ4_0PADDING、UUID `dcb3819c-a714-58d0-b489-c9bffff30c3f`），270336 B；v19 证据记录 `fsck.erofs` 0 错误、7 个文件 xattr size 16、uid/gid 0、mode 0644、`EXTRACT_HASH_VERIFY=PASS`。
- `/sys/class/touch/touch_dev` 与 `event5` 证据、HAL 反汇编证据均保持 v19 原样；未改 `xiaomi_touch.ko`、DTB、HAL `.so`、`msm_kgsl.ko`。

**复核结论：v19 产物自洽，无缺陷，不需要修正或重做；触摸修复原样带入 v20。**

## 2. ADB 掉线：证据、分级与结论

### 2.1 先澄清证据文件的实际覆盖范围（重要）

任务说明里把 170.57s 的 USB 事件归到 `v18_logs/v18_dmesg_raw.txt`。实际核对：

- `v18_logs/v18_dmesg_raw.txt`（UTF-16LE）从 0s 开始，但**只到 44.654292s**，不是到 170s；它来自 22:24 左右的一次 v18 启动（下称 Boot A）。
- 19.943s `USB_STATE=CONFIGURED` 之后一直到 170.575s 的角色切换，来自 `scratch/k90_thp3.txt` 的 `=== USB EVENTS FROM k90_kmsg.log ===`（设备 `/data/local/tmp/k90_kmsg.log`，09:29 左右另一次 v18 启动，下称 Boot B）；`scratch/k90_drop_tail.txt` 是 Boot B 的 172.188s 起 dmesg 尾部。
- `k90_thp3.txt` 的 USB 段是设备上 `grep -E 'dwc3|ssusb|USB_STATE|cur_role|adbd|eusb2|suspend|wake|f_fs|gadget' ... | tail -n 80` 的结果，共 80 行（19.606s → 175.667s）。因为 `tail -n 80` 正好填满，**175.667s 之后到 10:19 采集时没有任何匹配行**。

两轮启动的结论一致，但时间窗不同；下文的结论按每份日志实际覆盖范围表述，不混用。

| 启动/证据 | 覆盖时间 | 关键文件 |
|---|---|---|
| Boot A（v18，约 22:24） | 内核日志 0–44.654s；主机 22:24:30（uptime 20.49s）、22:28:36（up 4 min）及之后 round2 失败 | `v18_logs/v18_dmesg_raw.txt`、`v18_fast.txt`、`v18_early_snapshot.txt`、`usb_drop_round2_*` |
| Boot B（v18，约 09:29） | 设备 `k90_kmsg.log` 19.6–175.667s + 之后到 10:19 的静默；主机 10:14:11（_diag）/ 随后（_diag2）/ 10:16:40（snap） | `k90_thp3.txt`、`k90_drop_tail.txt`、`_diag_out.txt`、`_diag2_out.txt`、`k90_snap.txt` |
| Boot C（v17，约 15:27:01 启动） | 主机 15:27:07–15:27:31；设备仅 logcat 到 15:27:19 | `phase2c_v17_capture/live_adb/*` |
| Boot D（v16，约 14:26:xx 启动） | 设备 logcat 到 14:27:04（BootAnimation 仍在运行） | `v16_logs/v16_logcat.txt` |

因此：**任务里说的“125s 掉线时刻”如果属于 Boot A，则现有 `v18_dmesg_raw.txt` 只到 44.65s，无法覆盖该时刻；如果属于 Boot B，则它位于 19.943–170.575s 的静默区间内。** 报告下文只对有日志覆盖的时刻下结论。

### 2.2 已证实：Boot 期 USB 组合被重复设置（仅 boot 期，非稳态）

**Boot D（v16）logcat**（`evidence/raw/adb_boot_v16_usbd_adbd.txt`）：

```text
14:26:49.877  2132  usbd : persistent prop is adb
14:26:49.897  1173  libusbconfigfs: setCurrentUsbFunctions None
14:26:49.918  2255  usbd : persistent prop is adb
14:26:49.936  2234  adbd : adbd started
14:26:49.936  2234  adbd : opening control endpoint /dev/usb-ffs/adb/ep0
14:26:49.998  1173  libusbconfigfs: setCurrentUsbFunctions Adb
14:26:50.523  1173  libusbconfigfs: GADGET pulled up
14:26:50.523  1173  libusbconfigfs: setCurrentUsbFunctions None
14:26:50.525  2234  adbd : UsbFfs: connection terminated: monitor thread finished
14:26:50.624  2234  adbd : opening control endpoint /dev/usb-ffs/adb/ep0
14:26:50.625  1173  libusbconfigfs: setCurrentUsbFunctions Adb
14:26:51.150  1173  libusbconfigfs: GADGET pulled up
```

- 两个 `usbd` 进程（2132、2255）在 41 ms 内先后启动，各执行一次 `setCurrentUsbFunctions None → Adb`；第一次 Adb 在 50.523s 被拆掉，50.625s 再建一次。
- `adbd` 只有一个 PID 2234；它没有重启，只是 ffs 控制端点被拆/重开后重新 `opening control endpoint`。`UsbFfs: connection terminated: monitor thread finished` 是 AOSP adbd 对 FUNCTIONFS_DISABLE/UNBIND 的正常反应（`usb.cpp` 的 monitor thread 逻辑），不是 adbd 崩溃。
- 此时 `BootAnimation` 仍在播放（v16），`sys.boot_completed` 为空（v17），属于开机初始化阶段；主机 adb 在这 ~1s 内看到设备出现/消失是预期现象。

**Boot A（v18，22:24）dmesg**（`evidence/raw/adb_boot_v18_dmesg_usb.txt`）：

```text
18.237796 init: starting service 'usbd' ...  (pid 2251)
18.274357 init: starting service 'adbd' ...  (pid 2319)
18.276683 init: Processed ctl.start for 'adbd' from pid 2251 (/system/bin/usbd)
18.370049 init: starting service 'usbd' ...  (pid 2572)
18.390018 init: Processed ctl.start for 'adbd' from pid 2572 (already running)
18.880852 msm-dwc3: DWC3_CONTROLLER_PULLUP_ENTER received
18.904021 msm-dwc3: DWC3_CONTROLLER_PULLUP_EXIT received
18.904491 msm-dwc3: DWC3_CONTROLLER_PULLUP_ENTER received
18.905953 msm-dwc3: DWC3_CONTROLLER_PULLUP_EXIT received
18.905969 dwc3: request ... was not queued to ep0out
18.998044 read descriptors
19.506733 msm-dwc3: DWC3_CONTROLLER_PULLUP_ENTER received
19.718106 USB_STATE=CONNECTED
19.844242 USB_STATE=CONFIGURED
```

- v18 同样有两个 usbd 进程（2251、2572），adbd 只有一个 PID 2319；没有 adbd 重启记录。第二次 usbd 由 `init.qcom.usb.rc:201` 的 `sys.usb.configfs=2 && vendor.usb.config=*` 触发（dmesg 18.367626），属于 stock 用户态 init 的启动顺序，**不是我们 vendor_boot 新增的触发器**（v18 打包只替换模块、DTB、bootconfig、fstab；没有改 system/vendor 的 usb init 脚本）。
- 18.88–19.94s 的 PULLUP/配置切换就是第一次枚举被拆、再枚举一次的过程；19.844s 之后到 44.654s 没有任何 dwc3/ssusb/USB_STATE/cur_role/adbd/ffs 行。
- 同一轮 19.019s 的 SDE WARN、19.540/19.844s 的 `msm_m31_eusb2_phy ... Could not get usb psy` 与 USB 数据通路无关（见 2.5）。

### 2.3 已证实：稳态静默区间与 45 分钟掉线时无设备内核 USB/adbd 事件

**Boot B（v18，09:29）**：`evidence/raw/adb_timeline_v18_20260929.txt`（来源 `k90_thp3.txt`，设备 `k90_kmsg.log`，`tail -n 80`）。

- 19.606–19.943s：`USB_STATE=CONNECTED` → `CONFIGURED`。
- 19.943s → 170.575s：没有任何真正的 USB 控制器/角色/USB_STATE/adbd/init-adbd/ffs/gadget 事件行。中间出现的 34.603/62.679/62.694s `Modules linked in` 是非 USB WARN 的模块转储（被 `gadget|usb_f` 等词匹配），55.0–57.6s 的 `android.system.suspend` 是 servicemanager 的普通服务查询；它们都不是 USB 事件。
- 170.575s：`cur_role:DEVICE new_role:NONE`、`dwc3_otg_start_peripheral: turn off gadget`、`USB_STATE=DISCONNECTED`；170.614s `DWC3 in low power mode`；这对应**用户拔线/角色切换**，不是控制器自行掉线。
- 172.965s：`cur_role:NONE new_role:DEVICE`、`turn on gadget`；173.205s `USB_STATE=CONNECTED`；173.359s `USB_STATE=CONFIGURED`（重插后恢复）。
- 175.667s 之后到 10:19 采集：没有新的匹配行。因此 **_diag.sh（10:14:11 开始，up 45 min）输出在 `=== TOUCH MOUNT & FW ===` 中途截断、随后紧接的 _diag2.sh 报 `no devices/emulators found` 这次掉线，在设备内核里没有任何 USB 断开、角色切换、USB_STATE、adbd 服务重启或 ffs 事件。**
- 需要说明：`k90_kmsg.log` 里有 19.6s/170.5s 的启动期行。无论该 `dmesg -w` 日志器是从启动早期持续运行，还是启动时读取了当时的 dmesg 环形缓冲区，文件都包含 19.6–175.667s 的匹配行；环形缓冲区没有丢失 170.5s 之后的行，因此 175.667s 之后到采集时没有新的匹配行这一结论成立。

**Boot A（v18，22:24）**：`v18_dmesg_raw.txt` 覆盖到 44.654s；`v18_fast` 在 22:28:36 仍能成功（up 4 min），之后的 `usb_drop_round2_dmesg.txt`/`usb_drop_round2_logcat.txt` 都报 `adb.exe: device '14d4136e' not found`。这一轮的掉线时刻没有设备内核日志覆盖。

### 2.4 高概率：v17 的“高吞吐 logcat 掉线”是 boot 期瞬态，不是稳态 f_fs 高吞吐回归

**Boot C（v17）证据**（`evidence/raw/adb_host_failures.txt`）：

- `v17_fast.txt` 在 15:41:15 记录 `up 14 min` → 启动约在 15:27:01。
- `v17_monitor.log`：15:27:25.541 `ADB_ONLINE`；15:27:25.586 启动 logcat；15:27:25.800 取到 boot_id；15:27:31.443 `logcat exited code=255 at step 1`；15:27:31.458 结束。
- `v17_state_snapshots.txt`：step 0（15:27:26.047）`boot_completed=`（空）、`bootanim=running`；step 1（15:27:31.426）两个 `getprop` 都返回 `adb.exe: device '14d4136e' not found`。
- 即：掉线发生在启动后约 30s、ADB 首次在线仅 6s 后，且系统仍在开机动画阶段。它不满足“稳态 + 高吞吐”两个条件。
- `capture_phase2c_v17_live.ps1` 只等待 `adb devices` 出现，**没有等待 `sys.boot_completed=1` 或 `bootanim=stopped`**，所以抓到了 boot 期 USB 重新组合的窗口。
- v17 这一轮没有设备 dmesg（`v17_dmesg_su_000.txt` 只有 38 B 错误），无法直接看到 PULLUP；但 Boot A 的 v18 dmesg 显示 boot 期有 PULLUP/枚举切换（18.88–19.94s），Boot B 显示 19.606–19.943s 的 `CONNECTED→CONFIGURED`，v16 logcat 更直接显示两次 `Adb→None→Adb`。因此 v17 的掉线**高概率**就是同一类 boot 期瞬态。

结论：**没有证据支持“6.18 f_fs 在 logcat 高吞吐下发生真实回归”**。v17 的 logcat 结束是 USB 组合切换导致 transport 消失的结果，而不是高通量把 f_fs 冲垮。

### 2.5 已证实：`Could not get usb psy` 只影响充电 ICL，不影响数据通路

- 日志来自 `soc-repo/drivers/usb/phy/phy-msm-m31-eusb2.c` 的 `msm_m31_eusb2_phy_vbus_draw_work()`。该工作项的唯一动作是：取名为 `usb` 的 power_supply，然后设置 `POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT`（充电输入限流）。取不到就 `dev_err` 后 `return`。
- 当前 qti_battery_charger 未启用，系统只有 `ucsi-source-psy`，所以 `power_supply_get_by_name("usb")` 为 NULL。它不会改 gadget、端点、UDC 状态、角色切换或 USB_STATE。
- 这条日志在每次 USB 事件时出现，属于充电/供电信息缺失；**不是 ADB 掉线原因**。
- 类似地，`msm-dwc3 ... error -ENXIO: IRQ hs_phy_irq not found`、`extcon` 读值等是 6.18 DT 与 6.6 的既有差异，未与任何掉线时刻对应。

### 2.6 已证实：`f_fs_ipc_log` 的 kretprobe 失败只是日志探针失效，建议保留

- `soc-repo/drivers/usb/gadget/function/f_fs_ipc_log.c` 通过 kretprobe 在 f_fs 函数入口/返回处读参数并写 `ipc_log_string()`，不修改 f_fs 数据通路。
- 6.18 启动日志：`register_kretprobe failed at ffs_epfile_io/ffs_data_opened/functionfs_bind/ffs_closed, returned -2`（-ENOENT）。
- 本次用 6.18 `System.map` 核对：`ffs_epfile_io`、`ffs_data_opened`、`functionfs_bind`、`ffs_closed` **全部不在符号表中**；同一份 System.map 里 `ffs_ep0_read/write/open`、`ffs_aio_cancel`、`ffs_user_copy_worker`、`ffs_epfile_read_iter/write_iter`、`ffs_func_bind/set_alt` 都在。这是 LTO 内联导致探针找不到符号，不是 f_fs 功能缺失（源码里这四个函数仍然存在，只是被内联）。
- stock 6.6 也加载本模块并同样在 `functionfs_bind/ffs_closed` 报 -2：本机 `k90_annibale_dump/dmesg_early_boot.log`（运行内核为 6.6.118，见 `system_dlkm` 路径）第 1231/1245 行可直接看到这两条失败，`k90_annibale_dump/info/lsmod.txt:249` 显示 `f_fs_ipc_log` 已加载；6.18 多出的两条是 6.18 代码变化后这两个函数也被内联，**不代表新的功能故障**。
- 建议：**保留**。它只损失 USB ffs 的 IPC 诊断日志；删除它不会改善 ADB，反而改变 190 模块闭包与启动日志基线。作为可选清理可另排期。

### 2.7 f_fs 6.6 → 6.18 差异审查：没有找到与掉线相关的回归

完整 diff 见 `evidence/source/ffs_6_18_vs_6_6.diff`（1201 行）；重点结论：

1. **`ffs_aio_cancel()`/`ffs_user_copy_worker()` 去掉 `eps_lock` 是上游 6.17 的有意改动**，不是 6.18 局部回归。上游 commit 说明：`ki_complete()` 已经把 `kiocb` 从 `aio.c` 的 `active_reqs` 移除，`ffs_aio_cancel()` 与 `ffs_user_copy_worker()` 的 `usb_ep_free_request()` 之间不再有竞态，`aio.c` 的 `ctx_lock` 已经覆盖 `ki_complete` 与 cancel 的竞态。证据：Linux 6.17 ChangeLog，commit `usb: gadget: f_fs: Remove unnecessary spinlocks`（2025-07-01，Ingo Rohloff）。
2. **6.18 新增的 rw_proxy/zlp/dmabuf**：adbd 不打开 rw_proxy epfile，`zlp_enabled` 默认 0（只有显式 `FUNCTIONFS_ENDPOINT_ENABLE_ZLP` ioctl 才置位）；dmabuf 是给 `FUNCTIONFS_DMABUF_TRANSFER` 用的可选路径。adbd 走常规 `read`/`write`/AIO 的 ep1/ep2 与 ep0，默认路径没有行为变化。
3. **adbd 的 AIO 行为**：AOSP adbd 用 `io_submit` 向 ffs 端点提交读写，并在 `CancelWrites()` 里调用 `io_cancel`；主机 adb server 被杀/重开时，AOSP adbd 的 `usb.cpp` 明确注释“较新的设备内核会取消已经派发的读”，并在首次读前对 `-EPIPE` 重提交；一旦已经读过数据（`connection_started_`），同样的 `-EPIPE` 会被当成错误并拆掉 UsbFfs 连接。**这给出了一条“host 侧 adb server 重开/ClearFeature(HALT) → 设备侧 adbd 主动拆链”的链路**；它不需要内核 USB_STATE 变化，adbd PID 也不变，与现有日志完全吻合，但需要 drop 时刻的 logcat 才能确认。（AOSP adbd 源码：<https://android.googlesource.com/platform/packages/modules/adb/+/refs/heads/main/daemon/usb.cpp>；本机摘录 `evidence/raw/aosp_adbd_usb_excerpt.txt`。）
4. **CVE-2026-90044（f_fs AIO error path UAF）**：6.18.39 代码的 `ffs_epfile_write_iter()/read_iter()` 在 `ffs_epfile_io()` 返回非 `-EIOCBQUEUED` 错误时仍直接 `kfree(p)`，而 cancel fn 已 `kiocb_set_cancel_fn()` 注册，确实缺少上游 2026-09 的修复。但 **stock 6.6 的同一路径也有同样写法**（属于长期上游问题，不是 6.18 特有）；本次日志没有任何 oops/UAF 痕迹；症状应是内核 crash 而不是“安静掉线”。列入后续加固，不在本轮改内核。

**结论：没有找到可由本机证据支撑的 6.18 f_fs 回归；不修改 f_fs。**

### 2.8 高概率：稳态“no devices/not found”来自宿主侧 adb server/进程生命周期

已确认的主机侧事实：

- 错误文本是 `adb.exe: no devices/emulators found` 或 `adb.exe: device '14d4136e' not found`；这说明 **adb server 本身还活着并能应答**，只是 transport 列表为空；不是 `cannot connect to daemon`。
- `_diag.sh`（10:14:11，up 45 min）在输出完 POWER SUPPLY 后、执行 TOUCH MOUNT 段时被截断；紧接着 `_diag2.sh` 就报 no devices。`_diag.sh` 结束前还没执行到启动 `k90_kmsg` 日志器的那一段，说明这次连接是在一条普通命令中途消失的。
- 同一轮 Boot B 的设备 `k90_kmsg` 在这个时间点没有任何 USB/adbd 事件（见 2.3）。
- Boot A 在 22:28:36 还能取到 `up 4 min` 的 fast 信息，之后 round2 的 dmesg/logcat 都报 `device not found`。
- Windows PnP 一直 OK（任务给定）；没有 re-enumeration 的 USB_STATE 变化。
- 已有历史事实：工具包装器每次命令退出会清理子进程 `adb.exe`；当前宿主机只看到一个监听 5038 的 adb.exe、没有 5037。

高概率机制（需要 drop 时刻的 host server log/logcat 最终确认）：

1. 包装器在命令退出时杀掉 adb.exe（或命令超时清理子进程），持有 WinUSB 句柄的 adb server 被终止；下一条命令要么连到已死的 server，要么重新拉起一个新 server。
2. 新 server 重新打开/复位 USB 接口时，主机可能发送 ClearFeature(HALT)/reset；AOSP adbd 对“新内核取消在途读”的处理只在连接尚未读到数据时重提交，读到过数据后会把 `-EPIPE` 当错误，主动拆掉 UsbFfs（`monitor thread finished`/`failed with error`），adbd PID 不变、init 不重启它、内核 USB_STATE 不变。
3. 主机看到的正是 `no devices`/`device not found`，Windows PnP 仍 OK；重新插拔会触发主机重新枚举，或等待下一次命令重新起 server 后恢复；等待期间有时几十秒到几分钟，取决于下一次重试的时机。

这解释力比“内核 USB 控制器挂了”更强：如果控制器在 125s/45min 真的掉线，dwc3/角色/USB_STATE 至少应有断开或低功耗事件（已证实没有），而设备又能在不重启的情况下自行恢复。

### 2.9 未验证/不能排除的设备侧备选

- **adbd 用户态卡死/连接线程卡住（不重启）**：同样不会留下内核 USB 事件；需要 drop 时刻的 logcat（`UsbFfs` 错误、`failed with error`、线程栈）才能排除。
- **USB 数据通路静默 stall（控制器不报中断）**：可能表现为 host 超时、收不到数据但没有 disconnect；需要 host usbmon/ETW 与设备端 ffs trace 才能区分。
- **工具包装器在 drop 时刻的具体行为**：本轮没有 host 侧 adb server 日志、Windows 事件日志或进程树记录；上述机制是“高概率”，不是已证实。
- **v18 触摸服务每 5s SIGSEGV 的影响**：v18 基线确实有 touchfeature-service 崩溃循环（v19 已修）；但它是 userspace 服务重启，不会产生 USB_STATE/控制器事件，而且 10:14 的掉线发生在普通 shell 命令中。没有证据把它当 ADB 根因；v20 修掉它后可提供更干净的复测基线。
- **CVE-2026-90044 的实际命中**：代码缺陷存在，但没有 oops 证据；即使命中，症状也更像 kernel crash/UB，而不是安静掉线。

### 2.10 分级结论表

| 结论 | 等级 | 依据 |
|---|---|---|
| 6.18 boot 期 USB 组合会被两个 usbd 进程重复设置（Adb→None→Adb），adbd 重开 ep0；只发生在开机阶段 | **已证实（6.18）**；stock 6.6 缺 logcat 对照 | v16 logcat、Boot A dmesg、v18 init 触发 |
| v17 的“高吞吐 logcat 掉线”是 boot 期瞬态（boot+30s、bootanim 仍 running、仅 online 6s） | **高概率**（时间线强支持；无设备 dmesg） | v17 monitor/state/uptime、v16/Boot A boot 序列 |
| 稳态掉线（Boot B 45min）时刻设备内核无 dwc3/ssusb/cur_role/USB_STATE/adbd 服务重启事件；控制器未 runtime suspend | **已证实**（在 k90_kmsg 过滤器覆盖范围内） | k90_thp3 80 行 tail、_diag/_diag2 |
| 稳态掉线时主机 adb server 仍在、transport 为空，USB PnP 正常；掉线常出现在上一命令成功后的下一命令 | **已证实**（错误文本/PNP）；**高概率**归因于 host 侧 adb server 生命周期 | _diag2、round2、v17、已知包装器清理行为 |
| `Could not get usb psy` 只影响充电 ICL | **已证实** | phy-msm-m31-eusb2.c |
| `f_fs_ipc_log` 的 4 条 kretprobe 失败只是 LTO 内联导致日志探针失效，建议保留 | **已证实** | System.map + 源码 |
| `ffs_aio_cancel` 去 `eps_lock` 是上游 6.17 有意改动，不是回退 | **已证实** | Linux 6.17 ChangeLog |
| 6.18 存在 f_fs AIO error path UAF（CVE-2026-90044）未修，stock 6.6 同样存在；未观察到 oops | **已证实存在/未验证关联** | 6.18/6.6 源码对比 |
| 稳态掉线是 host-side adb server 生命周期（包装器杀 adb.exe、ClearFeature/HALT、新 server 重开） | **高概率但未最终证明** | 2.8；缺 host server 日志与 drop 时 logcat |
| 稳态掉线是设备侧 adbd 用户态卡死或 USB 静默 stall | **未验证**（不能排除） | 无 drop 时刻设备态证据 |

### 2.11 为什么本轮不改内核

- 没有任何一条设备侧缺陷被证明与掉线时刻对应；日志显示掉线时控制器/角色/adbd 服务都没有事件。
- 修改 f_fs 或 dwc3-msm 只能基于猜测；任务规则要求“不确定时宁可不改内核，先做可逆诊断”。
- 与本轮 ADB/ffs 路径最相关的已知设备侧代码缺陷是 CVE-2026-90044（AIO error path UAF），但它不是 6.18 独有、与“安静掉线”症状不符、无 oops 证据；另有 DMABUF 路径的 CVE-2026-146001 等与 adbd 路径无关。重建 boot 内核还要重新验证 KernelSU/AVB/全部回归项，风险与收益不匹配。建议放到后续独立加固批次。

## 3. 源码改动

- **本轮无新增内核/模块/DTB/init 源码改动。**
- 携带的源码补丁仍是 v19 的 `goodix_ts_core.c` 两处；文件哈希、diff、构建日志见第 1 节与 `evidence/source/`、`evidence/review/`。
- 未触碰：`msm_kgsl.ko`、v13 DRM fops、v14 SMMU/mem_buf、v15/v16 WB+DP+DP-PLL stub、v17 `qrtr-smd.ko`、v18 `qcom-pon.ko`、内置 KernelSU 3.3.1、`init_boot`、`vbmeta*`、`dtbo`、`abl`、`xbl*`、`tz`、`aop*`、`modem`、`dsp`、`persist`。

## 4. 构建与验证记录

- 本轮没有新编译，因此没有新的 Bazel 日志；v19 的构建命令/日志/闭包/CRC/解包/AVB 记录原样保留，并已复核（第 1 节）。
- v20 三张镜像的生成方式是 `cp -p`（只改文件名），随后做 `sha256sum`、`cmp`、`avbtool verify_image`、`file`：

```text
boot_v20 == boot_v18: IDENTICAL
vendor_boot_v20 == vendor_boot_v18: IDENTICAL
vendor_dlkm_v20 == vendor_dlkm_v8: IDENTICAL
avbtool: vbmeta Successfully verified footer and NONE vbmeta struct (boot, vendor_boot)
avbtool: boot: Successfully verified sha256 hash for image of 44081152 bytes
avbtool: vendor_boot: Successfully verified sha256 hash for image of 11460608 bytes
vendor_dlkm_618_v20.img: EROFS filesystem, LZ4_0PADDING
```

### 4.1 最终候选镜像清单

| 分区 | v20 文件（相对 `out_phase2_boot/`） | SHA256 | 字节相同的历史来源 | 大小 |
|---|---|---|---|---|
| `boot_b` | `phase2c_v20/boot_618_v20_ksu_avb.img` | `5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0` | `boot_618_v18_ksu_avb.img` | 100663296 |
| `vendor_boot_b` | `phase2c_v20/vendor_boot_618_phase2c_v20_avb.img` | `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8` | `vendor_boot_618_phase2c_v18_avb.img` | 100663296 |
| `vendor_dlkm_b` | `phase2c_v20/vendor_dlkm_618_v20.img` | `8887ba8bf8d1caa2fce501b61a3c864eb38777ddfe2ec3e3688ceff88387d06f` | `vendor_dlkm_618_v8.img` | 270336 |

说明：三张 v20 镜像与历史来源**字节相同**，因此 SHA256 与 v18/v18/v8 相同；它们不是新编译产物。最终候选仍只涉及 `boot_b`、`vendor_boot_b`、`vendor_dlkm_b`。

### 4.2 与禁改分区的关系

- 本轮没有打包、修改或建议刷写 `init_boot`、`vbmeta`/`vbmeta_b`、`dtbo`、`abl`、`xbl*`、`tz`、`aop*`、`modem`、`dsp`、`persist`。
- 未执行 `fastboot flashing lock`，也不建议回锁 BL。

## 5. 给用户的上机建议（本轮均未执行）

### 5.1 先修宿主侧 ADB（优先于刷机，也优先于任何内核改动）

1. **固定一个 adb server，放在工具包装器的进程树之外。** 在普通 PowerShell 窗口（不由 agent/包装器管理）执行：

```powershell
$env:ANDROID_ADB_SERVER_PORT = '5038'
adb -P 5038 start-server
adb -P 5038 devices -l
```

   之后所有命令统一用 `adb -P 5038`（或导出的 `ANDROID_ADB_SERVER_PORT`）。不要在命令之间执行 `taskkill /im adb.exe`、`adb kill-server`，也不要用会清理子进程 `adb.exe` 的包装器。当前没有 5037 server；不要混用 5037 和 5038 两套 server。

2. **确认 server 唯一且监听正确**：

```powershell
netstat -ano | findstr ":5037 :5038"
Get-CimInstance Win32_Process -Filter "Name='adb.exe'" | Format-List ProcessId,CommandLine
```

3. **不要用宿主侧长流 logcat 来“压测” USB**。改为在设备上落盘：

```powershell
adb -P 5038 shell 'su -c "nohup logcat -b all -v threadtime -f /data/local/tmp/k90_logcat.log -r 8192 -n 4 >/dev/null 2>&1 &"'
```

   需要时再 `adb pull`。这样即使 host adb server 被重启，设备端日志仍连续。

4. **任何长时间采集都等开机完成再开始**：`getprop sys.boot_completed` 为 `1`、`getprop init.svc.bootanim` 为 `stopped`，再等约 10s；不要在 boot+24s 启动长连接（v17 的误报就来自这里）。

5. **掉线时先抓证据，不要立刻重插**：

```powershell
adb -P 5038 devices -l
adb -P 5038 get-state
adb -P 5038 shell 'cat /proc/uptime; getprop sys.usb.state; getprop sys.usb.ffs.ready; pidof adbd'
Get-WinEvent -FilterHashtable @{LogName='System'; StartTime=(Get-Date).AddMinutes(-10)} | Where-Object {$_.ProviderName -match 'USB|Kernel-PnP'} | Format-Table TimeCreated,ProviderName,Id,Message -AutoSize
```

   如果要做 server 日志诊断，用独立窗口启动：`$env:ADB_TRACE='usb,transport,server'; adb -P 5038 nodaemon server 2>&1 | Tee-Object "$env:TEMP\k90_adb_server.log"`；这是诊断模式，不要用它做日常刷机/长跑。

6. **Windows 电源管理（缓解，不是根因）**：设备管理器 → USB 根集线器/ADB 设备 → 电源管理 → 取消“允许计算机关闭此设备以节约电源”；电源计划中关闭“USB 选择性暂停”。只有在确认掉线与 host 侧 USB 电源事件对应时才把它当修复。

7. 如果修好 host 侧后仍复现，再按 5.3 采集设备黑盒；不要在“no devices”时直接重插，因为重插会掩盖 transport 层证据。

### 5.2 刷机命令（v20 候选，仅列命令与分区；未执行）

> 注意：v20 与 v19 镜像字节相同。如果设备当前已经是 v18 boot + v18 vendor_boot + v7 vendor_dlkm，刷 v20 只会把 vendor_dlkm 换成含触摸修复的 v8 内容；它**不会**改变 ADB 掉线行为。

最稳妥的固化路径（沿用 v19 的 fastbootd 流程；需要 stock 6.6 的 `boot_b`/`vendor_boot_b` 镜像作为进入 fastbootd 的临时条件；stock 镜像在 `scratch/stock/`，是用户自备的 stock 6.6 镜像，不是本项目的候选产物）：

```bash
# 1) bootloader 下，先用 stock 6.6 boot/vendor_boot 进入原厂 fastbootd（仅 boot_b/vendor_boot_b）
fastboot flash boot_b <stock-6.6-boot_b.img>
fastboot flash vendor_boot_b <stock-6.6-vendor_boot_b.img>
fastboot reboot fastboot

# 2) 在 fastbootd 中只刷 vendor_dlkm_b
fastboot flash vendor_dlkm_b /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v20/vendor_dlkm_618_v20.img

# 3) 回 bootloader，刷回 v20 的 6.18 boot/vendor_boot
fastboot reboot bootloader
fastboot flash boot_b /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v20/boot_618_v20_ksu_avb.img
fastboot flash vendor_boot_b /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v20/vendor_boot_618_phase2c_v20_avb.img
fastboot reboot
```

- 不要刷 `init_boot_b`、`vbmeta*`、`dtbo`、`abl`、`xbl*`、`tz`、`aop*`、`modem`、`dsp`、`persist`；不要 `fastboot flashing lock`。
- 若只想以最低风险验证触摸，优先按 v19 报告 6.1 的 KernelSU 热加载路径（`stop` 服务 → `rmmod goodix_core` → `insmod /data/local/tmp/goodix_v8.ko` → `start`），失败直接 `reboot` 回基线；热加载不能替代最终镜像验证。
- 本轮未执行以上任何命令；未连接设备。

### 5.3 设备端最小诊断采集（脚本已提供，未执行）

文件：`evidence/k90_adb_blackbox.sh`（已通过 `sh -n`/`dash -n` 语法检查；未上机执行）。它只写 `/data/local/tmp/k90_adbb/`，不写 sysfs、不复位 USB、不 reboot，且不依赖 adb，所以 host 侧掉线后仍能继续记录。

上机后（用户/root agent 执行）：

```bash
adb -P 5038 push /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v20/evidence/k90_adb_blackbox.sh /data/local/tmp/
adb -P 5038 shell 'su -c "chmod 755 /data/local/tmp/k90_adb_blackbox.sh; nohup sh /data/local/tmp/k90_adb_blackbox.sh >/dev/null 2>&1 &"'
adb -P 5038 shell 'su -c "tail -n 3 /data/local/tmp/k90_adbb/heartbeat.log"'
```

掉线恢复后回收：

```bash
adb -P 5038 shell 'su -c "tar -cf /data/local/tmp/k90_adbb.tar -C /data/local/tmp k90_adbb"'
adb -P 5038 pull /data/local/tmp/k90_adbb.tar .
```

它采集：`heartbeat.log`（每 2s：uptime、`sys.boot_completed`、`init.svc.adbd`、adbd PID/状态、`sys.usb.state/config`、`sys.usb.ffs.ready`、UDC state）、`dmesg.log`（`dmesg -w` 过滤 SDE_DIAG）、`logcat.log`（设备端旋转落盘，包含 adbd/usbd/UsbFfs）、`context.log`（启动时 props/UDC/modules/dumpsys usb）。

判读：

- `heartbeat.log` 在掉线期间是否连续；不连续 → 设备挂起/卡死或脚本被杀。
- adbd PID 是否变化/消失；`init.svc.adbd` 是否重启；变化 → adbd 进程级问题。
- UDC state / `sys.usb.state` / `sys.usb.ffs.ready` 是否变化；变化 → USB 组合/UDC 级问题。
- `dmesg.log` 中掉线时刻是否有 `USB_STATE`、`cur_role`、`PULLUP`、`dwc3`、`adbd`；有 → 内核/控制器级；没有 → 更偏 host 侧或 adbd 用户态。
- `logcat.log` 中 adbd 的 `UsbFfs`/`failed with error`/`monitor thread finished`/`opening control endpoint` 行；若有 `read ... failed with error` 等，结合主机 ClearFeature/重启时间判断。
- 同时用 5.1 的 host 命令记录失败时间戳，与 heartbeat 对齐。

## 6. 未验证项与风险

1. **v19/v20 触摸修复没有真机验证**；本报告只确认了 v19 的离线产物与证据链，HAL 后续 THP 初始化仍可能有下一层问题。
2. **ADB 根因没有被最终证明是 host-side**：现有证据强力指向 host adb server 生命周期 + boot 期瞬态，但缺少 drop 时刻的 host server 日志、Windows PnP 事件和 device logcat。设备侧 adbd 用户态卡死、USB 静默 stall 仍不能排除。
3. **v20 镜像不是新的内核/模块构建**，刷入它不会改变 ADB 行为；不要把它当成 ADB 修复。
4. **battery candidate 仍未验证**，本轮未纳入候选；`vendor_boot_618_phase2c_v18_battery_candidate_avb.img` 保持原样。
5. **CVE-2026-90044** 在 6.18.39 与 stock 6.6 的 f_fs AIO error path 都存在；本轮未修。若后续要修，应单独做内核构建批次，并重新验证 KernelSU/AVB/闭包/全部历史回归项。
6. **f_fs_ipc_log 的 4 条失败日志**会继续出现在 dmesg；它不影响功能，若强求干净日志可在后续批次从 ramdisk 移除（需重跑闭包/QEMU/启动验证）。
7. **USB psy 缺失**会继续产生 `Could not get usb psy`，影响充电 ICL 上报；不影响 ADB 数据。等 battery 方案确定后再处理。
8. 本轮只做离线检查，未执行 adb/fastboot/刷机/重启；用户上机时请按 5.1→5.2/5.3 的顺序，先修 host 侧，再决定是否刷机。

## 7. 证据文件索引

- `evidence/review/v19_review.txt`：v19 复核汇总（哈希、源码、构建、闭包、v7→v8 差异）
- `evidence/review/baseline_images.sha256` / `v20_images.sha256`：基线/v20 哈希
- `evidence/review/v20_verification.txt` / `v20_manifest.txt`：v20 最终校验输出与候选清单
- `evidence/review/closure_merged_193.log`、`v19_goodix_core_v8_build.log`、`v19_build_modinfo.txt`：构建与闭包
- `evidence/source/goodix_ts_core_v8_minimal.diff`、`goodix_ts_core.c.orig`：触摸补丁与原始文件
- `evidence/raw/adb_timeline_v18_20260929.txt`：Boot B 的 USB 事件（k90_thp3 / k90_kmsg.log）
- `evidence/raw/adb_boot_v18_dmesg_usb.txt`：Boot A 的 USB 事件（v18_dmesg_raw，0–44.65s）
- `evidence/raw/adb_boot_v16_usbd_adbd.txt`：Boot D 的 usbd/adbd 时序（v16 logcat）
- `evidence/raw/adb_host_failures.txt`：v17 monitor/state、_diag/_diag2、round2 失败
- `evidence/raw/ffs_kprobe_systemmap.txt`：kretprobe 失败与 System.map 符号核对
- `evidence/raw/usb_psy_m31_eusb2.txt`：usb psy 源码摘录
- `evidence/raw/aosp_adbd_usb_excerpt.txt`：AOSP adbd 的 AIO/ClearFeature(HALT)/UsbFfs 源码摘录（参考，非设备上的精确版本）
- `evidence/host_adb_recommendations.md`：宿主侧命令/判读清单
- `evidence/k90_adb_blackbox.sh`、`k90_adb_blackbox_README.md`：设备端黑盒脚本与说明
- `evidence/ffs_6_18_vs_6_6_review.md`、`evidence/source/ffs_6_18_vs_6_6.diff`、`evidence/cve_review.txt`：f_fs 差异与 CVE 复核

**当前状态：离线工作完成；未执行任何设备命令；等待 root agent 审查并向用户申请下一步。**
