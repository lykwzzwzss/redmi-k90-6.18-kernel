# Phase 2C-v19 — REDMI K90 (annibale) 触摸第二阶段根因与 v8 离线修复

- 日期：2026-12-18
- 设备：REDMI K90 / annibale / 2510DRK44C / SM8750 / 当前槽位 _b / 序列号 14d4136e
- 目标内核：6.18.39-android17-6-maybe-dirty-4k
- 模式：**纯离线**。未执行 adb、fastboot、刷机、重启、kill 进程；未修改任何 `init_boot`、`vbmeta*`、`dtbo`、`abl`、`xbl*`、`tz`、`aop*`、`modem`、`dsp`、`persist` 分区或镜像。
- 交付物：`out_phase2_boot/vendor_dlkm_618_v8.img`（等待用户批准后再考虑上机）

## 0. 回归基线核对（全部未变）

| 镜像 | SHA256（本次核对） | 结论 |
|---|---|---|
| `boot_618_v18_ksu_avb.img` | `5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0` | 未变 |
| `vendor_boot_618_phase2c_v18_avb.img` | `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8` | 未变 |
| `vendor_dlkm_618_v7.img` | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` | 未变 |
| `vendor_boot_618_phase2c_v18_battery_candidate_avb.img` | `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec` | 未变 |

`msm_kgsl.ko`、v13 DRM fops、v14 SMMU/mem_buf、v15/v16 WB+DP+DP-PLL stub、v17 `qrtr-smd.ko`、v18 `qcom-pon.ko` + 内置 KernelSU 3.3.1 均未触碰。

## 1. 结论摘要

1. **第二层根因已定位为 off-by-one**：HAL 的 `find_touch_device` 要求输入设备 `EVIOCGABS(ABS_MT_POSITION_X/Y).maximum` 严格等于 `x_resolution * super_resolution_factor - 1`。原厂 6.6 p11 goodix 驱动注册的 ABS 最大值是 `panel_max_x/y - 1`；6.18 warsaw 驱动注册的是 `panel_max_x/y`（未减 1）。在 annibale 上：
   - HAL 期望：`1156 * 100 - 1 = 115599` 与 `2510 * 100 - 1 = 251999`；
   - 6.18 实际注册：`115600` 与 `251000`（`event5` 已抓到）；
   - 因此 `find_touch_device` 每轮都匹配失败，`sleep(1)` 后无限重试，日志停在 `can't get touch device, retry cnt = N`。
2. **第一层根因同时修复**：`HTC_PROJECT_CFG_NAME` 由 `warsaw_gtp_thp_config.ini` 改为 `annibale_gtp_thp_config.ini`，不再需要内存 overlayfs 伪装文件，也不再诱发 `vendor.xiaomi.hw.touchfeature-service` 的 SIGSEGV。
3. **最小补丁只有两处**，均在 `goodix_ts_core.c`；未改 `xiaomi_touch.ko`、未改 DTB、未改 HAL `.so`、未改 `msm_kgsl.ko`。
4. 新 `goodix_core.ko` 已重新编译：`BUILD_RC=0`，vermagic/依赖正确，合并闭包 193 模块 `UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
5. 已打包 `vendor_dlkm_618_v8.img`：SHA256 `8887ba8bf8d1caa2fce501b61a3c864eb38777ddfe2ec3e3688ceff88387d06f`，大小 270336 B。与 v7 解包对比**只有 `goodix_core.ko` 一个文件不同**。

## 2. HAL `find_touch_device` 的反汇编证据

对象：`C:\Users\Kokomi\.gemini\antigravity\brain\7cb2c668-2145-4cc0-822b-090ded0b8636\scratch\libtouchreport_hal.so`（238480 B，aarch64，stripped，NDK r22b）。

### 2.1 函数定位

- 导出包装函数 `get_report_point_method_v1`（`0x241f8`）把一个 8 项 vtable 填到 `0x506c8`；vtable 第一项是 `0x24254`。
- `0x24254` 即带 `find_touch_device` tag 的触摸/笔设备扫描函数；其重试日志在 `0x248a0` 引用格式串 `0x7966`：`"%s: can't get touch device, retry cnt = %d"`，tag 为 `0x9a91` = `find_touch_device`。
- 另有一个 `0x132ac` 扫描函数也复用该 tag，但只找音量键事件设备（`KEY_VOLUMEUP/KEY_VOLUMEDOWN`），其日志是 `input_cnt:%d`，**不是本次 retry 日志的来源**。

### 2.2 主触摸设备匹配条件（`0x24454`–`0x24600`，逐条）

| 地址 | 检查 | 含义 | annibale event5 是否满足 |
|---|---|---|---|
| `0x24504` | `ioctl(fd, 0x80084520, buf)`；`tbz w8,#3` | `EVIOCGBIT(0, 8)` 必须含 `EV_ABS`（bit 3） | 满足 |
| `0x2452c` | `ioctl(fd, 0x80084523, buf)`；后续 `tst ~buf, 0x60000000000000` | `EVIOCGBIT(EV_ABS, 8)` 必须同时含 `ABS_MT_POSITION_X(53)` 与 `ABS_MT_POSITION_Y(54)`（bit 53/54） | 满足 |
| `0x24550` | `ioctl(fd, 0x80604521, buf)`；后续 `ldur x9,[x29,#-0x58]`；`tbz w9,#5` | `EVIOCGBIT(EV_KEY, 0x60)` 的 byte 40 bit 5 必须为 1，即 `BTN_TOOL_FINGER(325)` | 满足 |
| `0x24590`–`0x245b4` | `ioctl(fd, 0x80184575, ...)` 与 `0x80184576` | `EVIOCGABS(ABS_MT_POSITION_X)` / `EVIOCGABS(ABS_MT_POSITION_Y)` | 读到 `115600` / `251000` |
| `0x245d0`–`0x245ec` | `abs_x.maximum == x_res*factor - 1` 且 `abs_y.maximum == y_res*factor - 1` | **决定匹配成败的最终数值比较** | **不满足：期望 115599/251999，实际 115600/251000** |

其中 `x_res`/`y_res`/`factor` 来自第一个参数 `x0` 指向的结构：`u16 x_resolution`（+0）、`u16 y_resolution`（+2）、`u8 super_resolution_factor`（+8）。这与内核 `hardware_param_t`（`xiaomi_touch_type_common.h:330-345`）字段布局完全一致。

匹配成功后，函数在 `0x247b0` 执行 `EVIOCSCLOCKID(0x400445a0, CLOCK_MONOTONIC)` 与 `EVIOCGNAME(0x804f4506)`（日志 `find touch name:%s`），随后检查主/笔 fd 是否齐全并返回；若一次目录扫描结束仍未凑齐，则在 `0x2486c` 关闭目录、`w20++`、打印 retry 日志，`0x24458` 处 `sleep(1)` 后重新扫描。**这是无上限循环**，所以日志会一直增长。

### 2.3 可选笔设备分支（`0x245f4`–`0x247a0`）

- 仅当调用方参数 `w5` 的 bit0 为 1 时（`0x24358`），才分配 16 B 的 `x25` 结构并强制要求两个笔设备：`ABS_X/ABS_Y/ABS_PRESSURE` + `BTN_TOOL_PEN`，且 `ABS_X/Y.maximum == x_res/y_res*factor - 1`、`ABS_PRESSURE.maximum == 8191` 或 `16383`。
- 原厂 6.6 笔设备的 ABS_X/Y 最大值是 `panel_max_x/y`（不减 1，见 2.4 的 `0x29b4`/`0x29bc`），如果 annibale 真的让 `w5 bit0=1`，原厂 6.6 也会失败。因此 K90（无笔）上该分支必然为 `x25 == NULL`，只需主触摸设备。

### 2.4 原厂 6.6 vs 6.18 的 ABS 范围对比

原厂 6.6 `goodix_core.ko`（`audit/to_decompile/goodix_core.ko`）反汇编，`goodix_ts_input_dev_config` 内：

```text
0x2854: ldr w8, [x22, #0x90]      ; panel_max_x
0x2858: sub w3, w8, #0x1          ; max = panel_max_x - 1
0x285c: bl  input_set_abs_params  ; nr = 0x35 (53, ABS_MT_POSITION_X)
0x2860: ldr w8, [x22, #0x94]      ; panel_max_y
0x2878: sub w3, w8, #0x1          ; max = panel_max_y - 1
0x287c: bl  input_set_abs_params  ; nr = 0x36 (54, ABS_MT_POSITION_Y)
```

6.18 warsaw 驱动（补丁前）源码：`input_set_abs_params(..., 0, ts_bdata->panel_max_x, 0, 0)` / `panel_max_y`，未减 1。

补丁后新 `goodix_core.ko` 反汇编（`0xedf4`、`0xee18`）恢复为：

```text
0xedf4: ldr w8, [x22, #0x90]
0xedf8: sub w3, w8, #0x1
0xedfc: bl  input_set_abs_params   ; 53
0xee00: ldr w8, [x22, #0x94]
0xee18: sub w3, w8, #0x1
0xee1c: bl  input_set_abs_params   ; 54
```

### 2.5 v18 实机运行时数值（证据链闭环）

来自 `v18_dmesg_raw.txt`（UTF-16LE）：

```text
[DT]x:115600, y:251000, w:255, p:4096
print_ic_info: panel_max_x: 1156
register_touch_panel: x_resolution=1156, y_resolution=2510, rx_num=18, tx_num=38, super_resolution_factor=100, ... config_file_name=warsaw_gtp_thp_config.ini
```

来自 `k90_thp3.txt` 的 `getevent -lp event5`：

```text
KEY: KEY_POWER KEY_WAKEUP BTN_TOOL_FINGER BTN_TOUCH 0152 KEY_GOTO
ABS_MT_POSITION_X: value 0, min 0, max 115600
ABS_MT_POSITION_Y: value 0, min 0, max 251000
INPUT_PROP_DIRECT
```

即：HAL 期望 115599/251999，内核注册 115600/251000，逐项能力位全部满足，只有 off-by-one 不满足。

## 3. 最小补丁 diff

文件：`/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/warsaw/goodix_9916k/goodix_ts_core.c`

```diff
@@ -41,7 +41,7 @@
 #define PINCTRL_STATE_SUSPEND		"pmx_ts_suspend"
 #define PINCTRL_STATE_BOOT			"pmx_ts_boot"
 
-#define HTC_PROJECT_CFG_NAME		"warsaw_gtp_thp_config.ini"
+#define HTC_PROJECT_CFG_NAME		"annibale_gtp_thp_config.ini"
 
 #ifdef CONFIG_TOUCH_BOOST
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
```

源文件哈希：改前 `d0049fae7947b188fff8a3b69a1a72a7970965718c7b586f5563bff32c9e25ec`，改后 `725d389aad8dfd7ac4870f28c447a83823d5158f1696f2f81101023115cce581`。
完整 diff 与原始文件备份：`out_phase2_boot/phase2c_v19/evidence/goodix_ts_core_v8_minimal.diff`、`goodix_ts_core.c.orig`。

## 4. 离线编译与验证结果

### 4.1 编译

使用规定的 WSL2 低内存参数（`Debian-13`，~9.7 GiB，无 swap）：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/xiaomi/proprietary/touch/driver:sun_perf_goodix_core
```

- `BUILD_RC=0`，Elapsed 76.876 s；仅告警（既有 `-Wmissing-prototypes` 等），无错误。日志：`evidence/goodix_core_v8_build.log`。
- 新 `goodix_core.ko`：559656 B，SHA256 `c6a0f149a853e23b2cb715804f407d2a69dee0d55159f8ede0b2eb23732a34fb`。
- `modinfo`：`name=goodix_core`，`depends=xiaomi_touch`，`vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`。
- `strings`：只包含 `annibale_gtp_thp_config.ini`（`warsaw` 仅作为源文件名路径残留，不是 HAL 配置名）。
- 反汇编已确认 `sub w3, w8, #1` 恢复（见 2.4）。

### 4.2 闭包/CRC 验证

使用 `phase2_module_closure.py`，合并集合 193 模块（v18 190 + vendor_dlkm 3）：

```text
modules=193 phase1=182 phase2=0 phase1_gki=2
UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0
```

新 `goodix_core.ko` 在 `final_modules.tsv` 中记录的 SHA256 为 `c6a0f149...`，依赖边仍为 `goodix_core.ko -> xiaomi_touch.ko`，加载顺序在 `xiaomi_touch.ko` 之后。日志：`evidence/closure_merged_193.log`。

### 4.3 `vendor_dlkm_618_v8.img`

- 打包内容与 v7 相同：`k90_dlkm_ready.ko`、`qcom_q6v5_pas.ko`、`goodix_core.ko`，`modules.load` 顺序 `k90_dlkm_ready.ko -> qcom_q6v5_pas.ko -> goodix_core.ko`。
- 打包方式与 v7 一致：EROFS `-zlz4hc -b 4096`、Uuid `dcb3819c-a714-58d0-b489-c9bffff30c3f`、timestamp `1230768000`、沿用 stock `vendor_dlkm_fs_config` / `vendor_dlkm_file_contexts`；无 AVB footer（v7 起 fstab 已去掉 `avb=vbmeta`）。
- 产物：`out_phase2_boot/vendor_dlkm_618_v8.img`，270336 B，SHA256 `8887ba8bf8d1caa2fce501b61a3c864eb38777ddfe2ec3e3688ceff88387d06f`。
- `fsck.erofs` 0 错误；解包 7 个文件哈希全部一致；`dump.erofs` 显示 7 个文件均 `Xattr size: 16`、`Uid 0 Gid 0 Access 0644`。
- 与 v7 解包逐文件比较：**只有 `lib/modules/goodix_core.ko` 不同**；`k90_dlkm_ready.ko`、`qcom_q6v5_pas.ko`、`modules.*` 全部字节相同。
- 未修改也不重新打包 `boot_b` / `vendor_boot_b`；触摸修复不需要 DTB 变更，也不涉及 `xiaomi_touch.ko`。

## 5. 电池 / 供电节点离线核查

### 5.1 `qti_battery_charger` 的 `BATT_CHG_CTRL_LIM_MAX` 路径

- `soc-repo/drivers/power/supply/qti_battery_charger.c:2264-2269`：`battery_chg_parse_dt()` 在解析完可选 DT 属性后，**无条件**调用 `read_property_id(bcdev, pst, BATT_CHG_CTRL_LIM_MAX)`（opcode 0x30）。
- `read_property_id()` -> `battery_chg_write()` 走 PMIC Glink，等待 `BC_WAIT_TIME_MS`（约 1 s）；超时返回 `-ETIMEDOUT`（即 `-110`），随后 `battery_chg_parse_dt()` 返回错误，probe 失败并注销 client，**不会创建 `battery`/`usb`/`wireless` power_supply**。
- 如果读成功，还会校验 `qcom,thermal-mitigation-step`（DTBO 中为 500000 uA）必须 `< BATT_CHG_CTRL_LIM_MAX`，否则 `-EINVAL`；annibale DT 中没有 `qcom,thermal-mitigation` 数组，因此只有 `thermal-mitigation-step` 这一条路径。
- 需要区分两种情况：
  1. **ADSP 没有响应（-110）**：当前报告只能证明“未留档的历史说法”，最新 v18 基线日志中并没有 `Failed to read prop BATT_CHG_CTRL_LIM_MAX`；相反，`scratch/k90_drop_tail.txt` 在 t≈172 s 连续记录 `PMIC_GLINK: pmic_glink_rx_callback: No client present for 32778`（32778 = 0x800A = `MSG_OWNER_BC`）。这说明 **ADSP 侧仍在向 0x800A 电池 client 发送消息**，只是当前 190 模块基线与禁用 DT 节点下没有 client 注册。至少在 v18 基线上，“ADSP 完全不响应”与现有日志相矛盾。
  2. **模块 client 注册顺序/时机问题**：probe 在 `pmic_glink_register_client()` 后立刻发起 RPC，如果 ADSP PD 服务尚未就绪，可能首次 read 超时；这类问题应通过探测时序/重试或模块加载时机解决，不应直接跳过。
- **是否可安全容错跳过？结论：不建议作为正式修复。** 如果强行把 `BATT_CHG_CTRL_LIM_MAX` 失败改为非致命并继续 probe，会出现：
  - `battery_chg_init_psy()` 及所有 `get_property` 仍会走同一 Glink RPC；ADSP 不响应时每个属性读取都可能 1 s 超时，healthd/系统服务会被拖慢，`battery` 节点实际不可用；
  - `thermal_fcc_ua` 与 `thermal_levels[0]` 将被迫用臆造值（DT 中也没有 `qcom,thermal-mitigation` 数组可回落），存在误报/错误限流风险；
  - 掩盖真正的 ADSP/RPMSG/ADSP PD 服务问题。
- 可接受的折中（仅作诊断，不作为默认）：给驱动加一个默认关闭的 module param 或仅在 debug 版本中允许该 read 失败后以保守 FCC 占位，让我们能观察到后续 RPC 是否其实可用；但 `-110` 若真实存在，电池供电链本身仍未工作，应该先定位 ADSP 服务。

### 5.2 与 `re_drivers/mipps` 的关系

- `re_drivers/AUDIT_MITEE_MIPPS_618.md` 对 MiPPS/SC8581 的结论仍是 **No-Go**：3 项 P0（`read_only_mode=1` 下 probe 仍写 REG_CTRL1、保护寄存器、IRQ mask、0x84、NLPM；remove/shutdown 失败路径不安全；无 watchdog 兜底），且未注册 battery/usb power_supply，只创建 `xm_power` 类与 `typec` 设备/属性。它**不能**替代 `qti_battery_charger` 来恢复 `battery`/`usb` 节点。
- `mipps_glink.c` 注册 PMIC Glink client id `0x800A`（main，`MIPPS_GLINK_OWNER_MAIN`）与 `0x8009`（QBG）。`qti_battery_charger` 注册的正是 `MSG_OWNER_BC=32778=0x800A`；`pmic_glink` 的 idr 分配保证同一 pgdev 下 **同一 client id 只能有一个**，两者同时加载必然有一个 probe 失败。
- 因此 `read_only_mode=1` 与 0x800A 的冲突目前无解：mipps 即使只读也会占住 0x800A，把唯一能提供 battery/usb 的 `qti_battery_charger` 挡在门外，而 mipps 自身又不提供 battery/usb，也无法在只读策略下完成充电控制。
- **建议排期**：本阶段不要接入 mipps，也不要与 `qti_battery_charger` 同时加载；保留 v18 battery candidate（DT `battery_charger` status okay + 191 模块）作为下一步唯一电池候选，先上机拿 probe 日志。等 mipps 的 P0 修复完成且确定由它接管 0x800A/0x8009 之后，再把 `qti_battery_charger` 移除，并单独安排只读台架验证。

## 6. 下一步建议（等待明确批准，不自动执行）

### 6.1 推荐 A：先热加载验证触摸（不刷分区，最低风险）

在保留 v7 分区的前提下，利用 KernelSU root 临时替换运行中的模块，重启即可回退：

1. `adb -P 5038 push vendor_dlkm_618_v8 中解出的 goodix_core.ko /data/local/tmp/goodix_v8.ko`（实际可用 `fsck.erofs --extract` 当前镜像或直接 push 新 `.ko`）。
2. `stop vendor.xiaomi.hw.touchfeature-service`；`rmmod goodix_core`（若 refcount 非 0，立即中止并 `reboot` 回到 v7 基线，不继续）；`insmod /data/local/tmp/goodix_v8.ko`；`start vendor.xiaomi.hw.touchfeature-service`。
3. 检查：`getevent -lp` 的 `ABS_MT_POSITION_X/Y` 最大值应变为 `115599/251999`；logcat 中 `THP0` 不再出现 `can't get touch device, retry cnt`；`touchfeature-service` 不再 SIGSEGV；`dmesg` 中 `config_file_name=annibale_gtp_thp_config.ini`；实际触摸可用。
4. 若失败，直接 `reboot` 即回到 v7 基线。注意热加载不能替代最终镜像验证；它只是最短闭环的验证手段。

### 6.2 推荐 B：通过 stock 6.6 fastbootd 刷 `vendor_dlkm_b` v8（需要批准）

因 6.18 内核下 `fastboot reboot fastboot` 无法进入 fastbootd，必须遵守回滚铁律：

1. 在 bootloader 下只刷原厂 `boot_b` + `vendor_boot_b`（两分区），使设备具备进入原厂 6.6 fastbootd 的条件。
2. `fastboot reboot fastboot` 进入原厂 6.6 fastbootd，执行 `fastboot flash vendor_dlkm_b vendor_dlkm_618_v8.img`。
3. 回 bootloader，刷回 6.18 的 `boot_618_v18_ksu_avb.img` 到 `boot_b`、`vendor_boot_618_phase2c_v18_avb.img` 到 `vendor_boot_b`。
4. 重启验证触摸；保持 `init_boot_b` 不动，不回锁 BL。

（是否在后续单独验证 battery candidate 另行决定；不要和本次触摸修复混在同一次刷机里，方便定位。）

### 6.3 上机后验收点

- `sys.boot_completed=1`、`bootanim=stopped`；
- 触摸可点、`getevent` 坐标正常；`THP0` 无 retry；touchfeature 不崩溃；
- `su` 仍为 KernelSU 3.3.1；`getenforce=Enforcing`；无新增 AVC；
- `dmesg` 无 goodix/THP 新报错。

## 7. 未验证项 / 风险

- 本次没有真机验证；修复 `find_touch_device` 后，HAL 后续的 THP 初始化（上报、IC buffer、算法等）仍可能出现下一层问题。本轮只保证越过 `find_touch_device`，不保证触摸全链路一次通过。
- 没有为 v8 重新跑 QEMU 模块加载 smoke（v17/v18 已证明同名模块与依赖可加载；本次只跑了闭包/CRC 验证）。
- battery candidate 的 `BATT_CHG_CTRL_LIM_MAX` 真机行为仍未验证；-110 的说法没有对应日志证据。

## 8. 证据文件清单

- HAL 反汇编片段：`out_phase2_boot/phase2c_v19/evidence/hal_find_touch_device_24254_248b4.disasm.txt`
- 原厂 6.6 ABS 注册反汇编：`.../stock_6_6_goodix_input_set_abs_params.disasm.txt`
- 新 6.18 ABS 注册反汇编：`.../new_6_18_goodix_input_set_abs_params.disasm.txt`
- v18 dmesg 触摸参数：`.../v18_dmesg_touch_params.txt`；event5 能力：`.../event5_caps_excerpt.txt`
- 补丁与源码备份：`.../goodix_ts_core_v8_minimal.diff`、`goodix_ts_core.c.orig`
- 编译日志/哈希/modinfo：`.../goodix_core_v8_build.log`、`goodix_core_v8.sha256`、`goodix_core_v8_modinfo.txt`
- 闭包日志：`.../closure_merged_193.log`
- v7/v8 解包差异：`.../v7_v8_payload_diff.txt`；v8 打包验证：`out_phase2_boot/phase2c_v19/vendor_dlkm/evidence/`
- 基线镜像哈希核对：`.../baseline_images.sha256` 与 `.../baseline_images.expected`
- 本文：`out_phase2_boot/phase2c_v19/PHASE2C_V19_REPORT.md`

**当前状态：离线工作到此为止，未刷机、未重启、未触碰任何设备；等待用户对 6.1（热加载）或 6.2（fastbootd 刷 v8）的明确批准。**
