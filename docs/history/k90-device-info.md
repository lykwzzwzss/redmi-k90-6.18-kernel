# REDMI K90 (annibale) 设备信息快照

采集时间：2026-12-15，通过 adb（已连接，序列号 14d4136e）读取，root 命令经 KernelSU。

## 设备与系统

| 项 | 值 |
|---|---|
| 型号 | 2510DRK44C（REDMI K90 / POCO F8 Pro），代号 annibale |
| SoC | Qualcomm SM8750（8 核，arm64-v8a） |
| 系统 | HyperOS OS4.0.7.0.XPKCNXM，Android 17（SDK 37） |
| 构建 | CP2A.260605.016，2026-11-18；安全补丁 2026-11-01 |
| 内核 | `6.6.118-android15-8-g0908354dac1b-ab16143355-4k` |
| 内核编译 | 2026-08-20，clang 18.0.0（r510928），KMI 代次 8，GKI（android15-8） |
| 启动槽位 | `_b` |
| BL / AVB | **已解锁**：`/proc/bootconfig` 里 `androidboot.verifiedbootstate="orange"`、`androidboot.vbmeta.device_state="unlocked"`；`getprop` 显示的 green/locked 是 Yurikey、playintegrityfix、install_module_ksu 等模块用 resetprop 做的伪装 |

## Root 状态

- KernelSU **3.3.1**（uapi 5），**LKM 模式**：`kernelsu` 作为内核模块加载（180224 字节，`lsmod` 可见）
- `/data/adb/ksu` 存在，`ksud` 3.3.1；`/data/adb/modules` 下约 20 个模块（LSPosed、TrickyStore、scene 等）
- 内核关键配置：`CONFIG_MODULES=y`、`CONFIG_MODULE_SIG_ALL=y`、`CONFIG_MODULE_SIG_PROTECT=y`、无 `MODULE_SIG_FORCE`、`TRIM_UNUSED_KSYMS=y`、`CFI_CLANG=y`、`LTO_NONE=y`；`kptr_restrict=2`，`modules_disabled=0`
- 已运行约 9 天（uptime 781463s）

## 分区（当前槽位）

| 分区 | 大小 |
|---|---|
| boot_b | 96 MiB |
| vendor_boot_b | 96 MiB |
| dtbo_b | 24 MiB |
| init_boot_b | 8 MiB |
| recovery_b | 100 MiB |

系统分区以 dm-verity + erofs 只读挂载（/、/vendor、/odm）。另有 A/B 双份 boot/vendor_boot/dtbo/init_boot。

## 存储 / 内存 / 电池

- 存储：477 GB，已用 232 GB（49%）
- 内存：MemTotal 11.4 GB，MemAvailable 约 3.0 GB，loadavg 11.6（8 核）
- 电池：86%，29.7°C，充电电压 5V

## 源码对应关系（关键）

- 手机上运行的内核是 **6.6.118**（2026-08 编译）
- MiCode `Xiaomi_Kernel_OpenSource` / `kernel_devicetree` 的 `annibale-w-oss` 分支 tip 仍为 **6.6.57**（2026-03-13，f66f8c8 / 32fd4dd）
- 即：**官方公开源码落后手机内核约 61 个 stable 版本**，目前拿不到与 6.6.118 完全对应的公开源码
- 6.6 LTS 官方最新为 6.6.165（手机落后 47 个 stable）

## 升级结论（BL 解锁版）

1. BL 已解锁（真实状态 orange/unlocked），可刷自编 boot，前置条件满足。
2. 真实缺口：公开源码只有 6.6.57，手机是 6.6.118；要么找到 6.6.118 源码，要么基于 6.6.57 树做 LTS/ACK 升级（KMI gen8 不变，vendor_dlkm 理论兼容，需实测）。
3. 6.6.118 距 ACK android15-6.6 最新 6.6.144 差 26 个 stable，距 6.6 LTS 6.6.165 差 47 个。
4. 本机尚未安装 fastboot；刷机前须备份当前槽位 boot/vendor_boot/dtbo/init_boot。
