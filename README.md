# REDMI K90 (annibale) — Android 17 / Linux 6.18 内核移植与 MiTEE / MiPPS 重写

本仓库是 REDMI K90（代号 annibale，型号 2510DRK44C，SoC SM8750）的 Android 17 / Linux 6.18 GKI 内核移植**阶段性成果与源码快照**。内容以 2026-12-18 的本地工作区为准，包含修改后的内核源码、构建与验证脚本、报告、证据，以及 MiTEE 与 MiPPS 两个闭源驱动的反编译重写。

> **⚠️ 未验证声明（UNVERIFIED / No-Go）**
>
> - `re_drivers/mitee/` 与 `re_drivers/mipps/` 是从原厂闭源 `.ko` 反编译后重写的代码，**没有在真机上验证**。
> - 2026-12-16 的只读静态审计结论为 **No-Go**：MiTEE **9 P0 / 9 P1 / 4 P2**，MiPPS / SC8581 **3 P0 / 12 P1 / 6 P2**，另有 **5 项集成阻塞项**。
> - 后续源码层修复了 12 个 P0 及部分 P1，但 A1 的最终清零与整体复审仍待完成，A2 两项（TUI、secmem）仍为 BLOCKED；**没有完成目标内核 `.ko` 的最终链接、modpost、签名、vermagic/CFI 检查，也没有真机 TEE / I2C / PMIC Glink / 充放电测试**。
> - **不要** `insmod`、加载、替换原厂模块，或让它们服务 Keymint / 锁屏 / 指纹 / 充电链路。
> - MiPPS 的 `read_only_mode=1` 按修复报告已改为只读路径，但未经真机验证；修复前审计曾确认 probe 仍会写寄存器、拉 NLPM GPIO。把它当作未验证代码，不要当作安全保证。
>
> 完整细节见 [re_drivers/STATUS.md](re_drivers/STATUS.md)、[AUDIT_MITEE_MIPPS_618.md](re_drivers/AUDIT_MITEE_MIPPS_618.md) 和 [FIX_MITEE_MIPPS_P0_REPORT.md](re_drivers/FIX_MITEE_MIPPS_P0_REPORT.md)。

## 当前状态

| 项目 | 状态 |
|---|---|
| 原厂内核 / 系统 | `6.6.118-android15-8-4k`；HyperOS `OS4.0.7.0.XPKCNXM` |
| 目标 GKI | `6.18.39-android17-6-maybe-dirty-4k` |
| 活动槽位 | `_b` |
| v18 基线 | 6.18 已通过显示、GPU（`msm_kgsl`）、USB/ADB 等历史实机链路验证；包含 `qcom-pon.ko` 与内置 KernelSU 3.3.1；仍不是完整 bring-up 或日用状态 |
| v19 触摸 | 两处最小补丁离线通过（`annibale_gtp_thp_config.ini` 与 ABS 最大值 `panel_max_x/y - 1`）；生成 `vendor_dlkm_618_v8.img`；**尚未真机刷入验证** |
| v20 ADB | 未发现可证实的设备侧内核缺陷；证据指向宿主侧 adb server/进程生命周期，但尚未最终证明；本轮不改内核；v20 三张镜像与 v18/v8 字节相同 |
| battery candidate | 未验证，未包含在本仓库二进制中 |
| 其他外设 | Wi-Fi / 蓝牙 / 蜂窝 / 音频 / 相机 / 指纹 / NFC 等仍未完整验证 |
| `msm_kgsl.ko` | 按回归约束**不改动** |

最新结论以 [PHASE2C_V20_REPORT.md](docs/reports/PHASE2C_V20_REPORT.md) 为准；v18 是基线报告，v19 是触摸修复，v20 是触摸复核与 ADB 离线定位。历史实机链路（显示、GPU、USB/ADB）不代表当前所有外设都可用。

## 仓库内容

- `kernel/` — 修改后的 6.18 内核源码与构建材料；详见 [kernel/README.md](kernel/README.md)。
  - `soc-repo/`、`vendor/`、`kgsl/`、`k90/`、`build/`：完整目录级源码快照，约 62M。
  - `common/`：只包含 3 个被修改文件与新增的 `drivers/kernelsu/`（KernelSU 3.3.1 源码）；完整 common 树不在此仓库。
  - `patches/`：common 集成补丁与 v19 触摸补丁。
  - `k90-opt/`：Rust / eBPF / KSU module 源码、配置与 `dist/` 压缩包；已排除 `target/`。
- `re_drivers/` — MiTEE / MiPPS 的反编译产物、SPEC、重写源码、测试、参考、DT 分析与审计报告；**未验证 / No-Go**。
- `docs/` — v18/v19/v20 报告、证据与历史文档；详见 [docs/README.md](docs/README.md)。
- `scripts/` — Phase 2C 的构建、打包与验证脚本（来自原工作区）；详见 [scripts/README.md](scripts/README.md)。
- `artifacts/` — 少量最终产物（`vendor_dlkm_618_v20.img` 与 `goodix_core.ko`）；详见 [artifacts/README.md](artifacts/README.md)。

## 不包含的内容

- 完整的 `common/` Android 17 GKI 树（约 1.7G）；只有补丁、3 个被修改文件和新增的 `drivers/kernelsu/`。
- `prebuilts/`（约 23G）、`out/`、`.repo/` 等工具链、构建输出与 repo 元数据。
- `bootable/`、`u-boot/`、`external/` 等上游目录（请使用对应 Android 17 6.18 工作树中的版本）。
- 原厂 6.6.57 参考内核树（约 1.9G）。
- `rom/` 下的 ROM / OTA / 镜像（约 33G）。
- `re_drivers/tools/`（Ghidra / JDK，约 1.2G）与 `re_drivers/logs/`（测试对象与编译产物）。
- 96 MiB 的 `boot` / `vendor_boot` 镜像；哈希见 `artifacts/README.md` 与 v20 报告。

这样处理的目的是保持仓库以源码与可审计的文本证据为主，避免把几十 GB 的上游树或工具链提交到 GitHub。

## 构建与复现

本仓库不是可以独立 `repo sync` 或直接编译的完整 Android 内核树；它是源码与结果的冻结快照。重建需要 Android 17 6.18 GKI 工作树及 prebuilts。

1. 取得对应的 `android17-6.18` 工作树，使用其中的 `soc-repo`、`vendor`、`kgsl`、`k90`、`build` 作为基础。
2. 用本仓库同名目录替换或合并 `soc-repo/`、`vendor/`、`kgsl/`、`k90/`、`build/`。
3. `common/` 改动：以 commit `0021d4ae8a30ec37cb8c6387556274a82767ee9f` 为基线，应用 `kernel/patches/common-kernelsu.patch`，并把 `kernel/common/drivers/kernelsu/` 放到 `common/drivers/kernelsu/`；也可以直接使用本仓库 `kernel/common/` 下的修改文件。
4. 按 [v18 报告](docs/reports/PHASE2C_V18_REPORT.md)、[v19 报告](docs/reports/PHASE2C_V19_REPORT.md) 与 `scripts/` 中的脚本构建。触摸模块示例构建命令：

```bash
cd <android17-6.18>
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/xiaomi/proprietary/touch/driver:sun_perf_goodix_core
```

上述低内存参数来自 WSL2 无 swap 环境的构建约束；`common` 与新增 KernelSU 源码的详细说明见 [kernel/common/README.md](kernel/common/README.md)。

## 镜像与哈希

| 产物 | SHA256 | 大小 | 是否在本仓库 |
|---|---|---:|---|
| `boot_618_v18_ksu_avb.img` | `5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0` | 96 MiB | 否 |
| `vendor_boot_618_phase2c_v18_avb.img` | `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8` | 96 MiB | 否 |
| `vendor_dlkm_618_v7.img` | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` | 270336 B | 否 |
| `vendor_dlkm_618_v8.img` = `vendor_dlkm_618_v20.img` | `8887ba8bf8d1caa2fce501b61a3c864eb38777ddfe2ec3e3688ceff88387d06f` | 270336 B | 是（`artifacts/`） |
| `goodix_core.ko`（v19/v20） | `c6a0f149a853e23b2cb715804f407d2a69dee0d55159f8ede0b2eb23732a34fb` | 559656 B | 是（`artifacts/`） |
| `vendor_boot_618_phase2c_v18_battery_candidate_avb.img` | `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec` | 96 MiB | 否（未验证） |

v20 的 `boot` 与 `vendor_boot` 是 v18 的字节相同副本，`vendor_dlkm` 是 v8 的字节相同副本；本轮没有新编译。详见 [PHASE2C_V20_REPORT.md](docs/reports/PHASE2C_V20_REPORT.md)。

## 刷机安全（重要）

- 仅操作当前槽位 `_b` 的高层分区；本仓库不包含 `boot` / `vendor_boot` 镜像，不能直接当作刷机包。
- 严禁刷写或擦除 `init_boot`、`vbmeta*`、`dtbo`、`abl`、`xbl*`、`tz`、`aop*`、`modem`、`dsp`、`devcfg`、`persist`、`gpt` 等底层分区；严禁回锁 Bootloader。
- **6.18 回滚铁律**：不要在 6.18 内核下执行 `fastboot reboot fastboot`。必须先在 bootloader 刷回原厂 `boot_b` 与 `vendor_boot_b`，再进入原厂 6.6 fastbootd 刷回 `vendor_dlkm_b`。
- 任何刷机前先确认真实槽位与分区，备份原厂镜像；没有明确批准不要刷机。具体流程与风险以 [K90_618_HANDOFF.md](docs/history/K90_618_HANDOFF.md) 和报告为准。

## 报告导航

- [v18 报告](docs/reports/PHASE2C_V18_REPORT.md) — 6.18 基线，qcom-pon 与 KernelSU 3.3.1。
- [v19 报告](docs/reports/PHASE2C_V19_REPORT.md) — 触摸第二层根因与 v8 离线修复。
- [v20 报告](docs/reports/PHASE2C_V20_REPORT.md) — 触摸复核与 ADB 掉线离线定位（当前最新）。
- [独立评审 v18](docs/reports/INDEPENDENT_REVIEW_v18.md)、[v18 readiness](docs/reports/READINESS_REPORT_v18.md)。
- [审计](re_drivers/AUDIT_MITEE_MIPPS_618.md)、[P0 修复报告](re_drivers/FIX_MITEE_MIPPS_P0_REPORT.md)、[状态声明](re_drivers/STATUS.md)。
- 历史报告、root-cause 分析、历史补丁与日志在 [docs/history/](docs/history/)；目录说明见 [docs/README.md](docs/README.md)。

## 许可与声明

内核源码保留各文件原有许可证；MiTEE / MiPPS 的原厂 `.ko`、反编译产物与研究性重写不构成对第三方代码的再许可，详见 [NOTICE.md](NOTICE.md)。本仓库与 Xiaomi、Qualcomm、Google、Android 无隶属关系。

