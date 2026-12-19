# REDMI K90 (annibale) Android 17 / 6.18 Phase 2 全量交付报告

生成日期：2026-12-15（本地构建环境时间）

## 1. 结论摘要

- **最终镜像**：`out_phase2_boot/vendor_boot_618_allinone_avb.img`
  - 大小：`100663296` 字节（96 MiB）
  - SHA256：`ff8f1a451c9e187f0f60a4156808d6b96a7c7777d167cc3320a8399adba4d7b8`
  - 纯镜像：`out_phase2_boot/vendor_boot_618_allinone.img`，大小 `10674176` 字节，SHA256 `a1f596437f67954756fb6a86957bf469632b9bda110ef29166792e6e959f517a`
- **模块总数**：159 个 `.ko`；全部在 `vendor_boot` ramdisk 中，`modules.load` 为 159 行。
- **模块闭包**：`UNRESOLVED=0`、`CRC_MISMATCH=0`、`BAD_VERMAGIC=0`、`UNDEF_NO_VERSION=0`、`DUPLICATE_EXPORTS=0`。
- **QEMU 烟雾测试**：`159 PASS / 0 FAIL / 0 kernel findings`，`VERDICT: PASS`。
- **AVB**：Algorithm `NONE`，96 MiB hash footer，fingerprint 为原厂 `Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`，`avbtool verify_image` 通过。
- **ramoops / bootconfig**：原厂 bootconfig 保留并追加 `androidboot.selinux=permissive`；vendor_cmdline 完整保留原厂字段并包含全部 ramoops 参数。
- **交付性质**：已完成可构建、可打包、可离线加载的 Phase 2 全量集；**尚未在真机验证**。Display 为最小可用配置，Touch 使用 K90 Ultra（warsaw）Goodix 源码适配，两者均有明确功能边界，见第 6 节。

## 2. 最终交付物

| 交付物 | 路径 |
|---|---|
| 合体 vendor_boot（AVB） | `out_phase2_boot/vendor_boot_618_allinone_avb.img` |
| 合体 vendor_boot（纯镜像） | `out_phase2_boot/vendor_boot_618_allinone.img` |
| 模块清单（含源路径与 SHA256） | `out_phase2_boot/evidence/final_modules.tsv` |
| 模块加载顺序 | `out_phase2_boot/evidence/load_order.txt` |
| 闭包摘要 | `out_phase2_boot/evidence/summary.json` |
| 最终独立校验 | `out_phase2_boot/evidence/final_verification_phase2.txt` |
| QEMU 日志 | `out_phase2_boot/evidence/qemu_allinone_159.log` |
| QEMU 判定结果 | `out_phase2_boot/evidence/qemu_allinone_159_parse.txt` |
| 打包脚本 | `out_phase2_boot/scripts/package_phase2_allinone.sh` |
| 闭包脚本 | `out_phase2_boot/scripts/phase2_module_closure.py` |
| Phase 1 boot（未改动） | `out_phase1_boot/boot_618_avb.img` |

说明：最终策略是**把全部模块放入 vendor_boot ramdisk**；旧的 `out_phase2_boot/vendor_dlkm_618_avb.img` 不再作为本次交付路径。

## 3. arm-smmu probe 顺序修复

- 修改文件：`soc-repo/drivers/iommu/arm/arm-smmu/arm-smmu.c`，函数 `arm_smmu_device_probe()`。
- 将 `arm_smmu_rmr_install_bypass_smr()`、`arm_smmu_device_reset()`、`arm_smmu_test_smr_masks()`、`arm_smmu_interrupt_selftest()` 调整到 `platform_set_drvdata()` 之后、`iommu_device_sysfs_add()` 之前；寄存器访问之后保留 `register_qcom_iommu_ops()`、`iommu_device_register()` 和主线 pm_runtime 使能。
- 目标：`//soc-repo:sun_perf/drivers/iommu/arm/arm-smmu/arm_smmu`。
- 构建：`BUILD_RC=0`（`out_phase2_boot/evidence/build/task0_arm_smmu_build_rc.txt`）。
- 产物：`arm_smmu.ko`，224424 字节，SHA256 `6ffd53e748599a7d00ca45ba79f66ec436a642f71a5851906133ed6012ee9cde`。
- 最终镜像中的 `arm_smmu.ko` 已使用该新模块替换 Phase 1 的旧版本（旧 SHA256 `80a756...`）。

## 4. USB PHY 补齐

- 在 `soc-repo/configs/sun_perf.bzl` 中增加 `CONFIG_USB_MSM_EUSB2_PHY=m`；`CONFIG_NOP_USB_XCEIV=m` 原本已存在。
- 编译目标：`phy-generic`、`phy-msm-snps-eusb2`，均 `BUILD_RC=0`（`task1_usb_phy_build_rc.txt`）。
- 最终模块：

| 模块 | 大小 | SHA256 |
|---|---:|---|
| `phy-generic.ko` | 23000 B | `0b8cfc100572ac1b447a55cc14f07ad54f7f0ed2438b4f1b88b02d78389c7a5d` |
| `phy-msm-snps-eusb2.ko` | 51096 B | `b368eaf34f17fab36e4b5007dc34b389121a0bae6114893b04fd617bd2a7d35c` |

- 原厂 USB 节点涉及的 `dwc3-msm`、`phy-msm-m31-eusb2`、`repeater`、`wcd_usbss_i2c`、`ucsi_qti_glink` 等模块已在旧的 Phase 2 34 个模块集合中，并保留在最终镜像。
- 未纳入的旧 Phase 2 USB/GLINK 周边模块按此前决策处理：`charger-ulog-glink.ko`（缺 MCA 日志头）、`mca_adsp_glink.ko`（MCA 栈放弃）、`snd-usb-audio-qmi.ko`（配置未启用）、`qti-glink-adc.ko`（未纳入）；`typec_analog_acc_dlkm.ko` 未找到源码。

## 5. ramoops / bootconfig / AVB 校验（任务 2）

- 最终 vendor_cmdline 保留了完整原厂内容，并在末尾包含：
  `ramoops.mem_address=0xa3500000 ramoops.mem_size=0x400000 ramoops.console_size=0x200000 ramoops.record_size=0x20000 ramoops.pmsg_size=0x100000 ramoops.ecc=0`
- 原厂 bootconfig 内容为 6 行；最终 bootconfig 在其后追加 `androidboot.selinux=permissive`（第 7 行），差异见 `out_phase2_boot/evidence/bootconfig_allinone.diff`。
- 最终镜像的 DTB 与 stock `vendor_boot_b.img` 的 DTB 经 `cmp` 一致；bootconfig 和 vendor ramdisk 解包后与打包前一致。
- AVB 结果见 `out_phase2_boot/evidence/final_avb_info.txt` 与 `final_avb_verify.txt`：Image size 100663296 字节、Algorithm NONE、partition `vendor_boot`、sha256 hash、fingerprint 与原厂一致；`verify_image` 通过。
- 最终 `unpack_bootimg --format=mkbootimg` 的参数和 cmdline 记录在 `out_phase2_boot/evidence/final_mkbootimg_args.txt`。

## 6. 子系统状态与功能边界

### 6.1 GPU / Synx（已构建，真机未验证）

- KGSL 源码：`qualcomm-linux/kgsl`，目标 `//kgsl:sun_perf_msm_kgsl`，`BUILD_RC=0`。
- Synx 源码：Motorola `vendor-qcom-opensource-synx-kernel`，分支 `android-16-release-w1uui36h.110-31`，目标 `//vendor/qcom/opensource/synx-kernel:sun_perf_modules`，`BUILD_RC=0`。
- 主要适配：KGSL 改用 `//soc-repo:sun_perf_base_kernel` 和 `//soc-repo:all_headers`；使用 `qcom_scm_kgsl_set_smmu_aperture()`；`dev_pm_opp_get_required_pstate()` 被 `CONFIG_TRIM_UNUSED_KSYMS` 裁剪后使用 `voltage_level = 0` 回退；`android_rvh_shmem_get_folio` 适配 6.18 参数；删除冲突的本地 SCM 桩；Synx 的 timer API、`-Wno-error`、`sun.bzl` 配置适配。
- 为使 QEMU 无 IPCLite/硬件环境也能完成驱动加载，Synx 增加了两点 bring-up 回退：
  1. IPCLite 全局共享内存不可用时使用 256 KiB 静态本地缓冲（`synx_local_gmem`）；
  2. hwspinlock 请求失败时使用软件自旋锁；SSR notifier 注册失败时记录日志并继续初始化。
  真机若 `qcom,ipclite` 节点正常探测，仍走原始 IPCLite 共享内存路径。该回退可能使无 IPCLite 环境下跨核 fence 语义与真实设备不同，需真机验证。
- 最终模块：

| 模块 | 大小 | SHA256 |
|---|---:|---|
| `msm_kgsl.ko` | 3398296 B | `1dd78ec99062b57ce834a355d64900b5b2f49ca7b9bfcd5e29e94401b72cd7f2` |
| `synx-driver.ko` | 304464 B | `e05f79d113098a2ce049504c5ded7319cb1e7a6cbfeb3b29a57a7a0a5c70905c` |
| `ipclite.ko` | 135688 B | `d448de09c062d7f9a9d4557d85c7a51e356afe0c1513b36115d70558facbbd91` |

- `ipclite_test.ko` 已编译（81936 B，SHA256 `1bda7b1b...`），但**未放入最终镜像**；原厂 `modules.load` 会加载该测试模块，这是本次交付与 stock 的一个明确差异。
- 未在真机加载、未验证 Adreno 830v2 GPU probe、渲染或电源管理；QEMU 仅验证 `finit_module` 成功。

### 6.2 Display（已构建，最小配置）

- 源码：`vendor/qcom/opensource/display-drivers`（`annibale-w-oss`）；`mm-drivers` 仅提供头文件。
- 目标：`//vendor/qcom/opensource/display-drivers:sun_perf_display_drivers`，`BUILD_RC=0`。
- 产物：`msm_drm.ko`，4030336 字节，SHA256 `d2897957d76509428ca785bec74ffa6edc7f3317d9fd700cbfd964c2a67b88c2`。
- 当前启用：`CONFIG_DRM_MSM_SDE`、`CONFIG_SYNC_FILE`、`CONFIG_DRM_MSM_DSI`、`CONFIG_DSI_PARSER`、`CONFIG_QCOM_MDSS_PLL`、`CONFIG_THERMAL_OF`、`MI_DISPLAY_MODIFY`。
- 未编译/未启用：DP、HDCP、SMMU proxy、MMRM、QTI HW fence、SPEC_SYNC、外部显示、WB、VM、CESTA、VIS_DISPLAY；对应的 `hw_fence`、`sync_fence`、`msm_ext_display` 模块也未构建。
- 源码适配包括 6.18 DRM/内核 API：全局 `msm_gem_lock` 替代 `struct_mutex`、`device_iommu_mapped`、`timer_delete_sync`、`noop_llseek`、`drm_format_info` 参数传递、`vmf_insert_mixed`、`MODULE_IMPORT_NS("DMA_BUF")`、bridge attach 签名、hrtimer setup、`of_property_for_each_u32` 等；同时移除了旧的 `.lastclose` 回调。
- 功能边界：由于移除 `.lastclose` 和多个显示子功能，最后一个 DRM 客户端关闭时的完整显示关闭流程、DP/HDCP、安全显示、外部显示、WB 等能力不完整。当前仅可视为最小 SDE/DSI 显示配置，不是完整显示功能交付。

### 6.3 Touch（已构建，跨机型源码适配）

- 源码来源：Xiaomi `vendor_xiaomi_proprietary_touch-driver` 仓库的 `warsaw-w-oss` 分支（REDMI K90 Ultra），公开仓库没有 `annibale-w-oss` 分支；K90 标准版对应目录 `p11` 在公开分支中不存在。
- 适配依据：K90 DTB 使用 `xiaomi,touch-spi` / Goodix GT9916，和 `warsaw` 的 Goodix 9916K 驱动匹配；驱动默认固件名已改为 K90 的 `goodix_firmware_annibale.bin` 与 `goodix_cfg_group_annibale.bin`（DT 中本身也给出了这两个名字）。
- 目标：`//vendor/xiaomi/proprietary/touch/driver:sun_perf_xiaomi_touch` 与 `:sun_perf_goodix_core`，均 `BUILD_RC=0`。
- 产物：

| 模块 | 大小 | SHA256 |
|---|---:|---|
| `xiaomi_touch.ko` | 217800 B | `2de73c22e00d7932ca8469a71f22b3d2a4de465746b1ae25ff7e99f30881d49a` |
| `goodix_core.ko` | 559656 B | `2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c` |

- 已适配 6.18 API：`noop_llseek`、`netlink_kernel_cfg.cb_mutex` 移除、platform_driver remove 改为 void、`asm/unaligned.h` 改 `linux/unaligned.h`、`bin_attribute` 写回调增加 const、`strlcpy` 改 `strscpy`、`MODULE_IMPORT_NS` 字符串参数。
- 功能边界：`TOUCH_TRUSTED_SUPPORT` 未定义，未编译 `qts` 源码，因此 K90 DT 中的 QTS/可信触摸（TUI）相关路径未启用；factory build 也未启用。当前仅验证编译和 QEMU `finit_module`，未验证真机 SPI 探测、固件加载、触控中断和面板参数。不能把该模块声称为“annibale 原厂触摸驱动的完整等价替代”。

## 7. 模块闭包与镜像组成

- 最终集合：159 个模块。
  - 原 Phase 1：112 个；其中 3 个被替换：`arm_smmu.ko`、`ipclite.ko`、`sched_walt_stub.ko`，剩余 109 个沿用。
  - 旧 Phase 2：34 个 USB/GLINK/PHY 模块全部保留。
  - 新增净增：13 个：`phy-generic.ko`、`phy-msm-snps-eusb2.ko`、`msm_kgsl.ko`、`synx-driver.ko`、`msm_drm.ko`、`xiaomi_touch.ko`、`goodix_core.ko`、`pm8941-pwrkey.ko`、`panel_event_notifier.ko`、`msm_performance.ko`、`msm_sysstats.ko`、`qcom_va_minidump.ko`、`coresight.ko`。
  - 其中 `msm_performance` 依赖的 `core_ctl_notifier_register/unregister` 由重建后的 `sched_walt_stub.ko` 提供（新增两个 no-op 导出）；该 stub 仍只提供 Phase 1 所需的过渡符号。
- 闭包结果（`out_phase2_boot/evidence/summary.json`）：
  - `module_counts = {phase1: 109, phase1_gki: 2, phase2: 50, total: 159}`
  - `UNRESOLVED=0`、`CRC_MISMATCH=0`、`BAD_VERMAGIC=0`、`UNDEF_NO_VERSION=0`、`DUPLICATE_EXPORTS=0`
  - 替换记录：`arm_smmu.ko`（Phase 1 旧构建 → Phase 2 新构建）、`ipclite.ko`（K90 stub → Motorola 源码实现）、`sched_walt_stub.ko`（增加 core_ctl 通知器符号）。
- 最终镜像中的模块名、哈希和依赖顺序以 `out_phase2_boot/evidence/final_modules.tsv`、`module_inventory.tsv`、`load_order.txt` 为准。

## 8. QEMU 烟雾测试

- 镜像：`/home/kokomi/kernel_work/dist_android17_618/Image`
- 测试环境：`test_env/qemu_618/run_qemu_smoke.sh`，1024 MB，159 个 `.ko`，加载顺序来自 `out_phase2_boot/evidence/load_order.txt`。
- 结果：`[SMOKE_DONE] pass=159 fail=0`；解析器输出 `Smoke completed: True / Modules PASS: 159 / Modules FAIL: 0 / Kernel findings: 0 / VERDICT: PASS`。
- 日志：`out_phase2_boot/evidence/qemu_allinone_159.log`；判定：`out_phase2_boot/evidence/qemu_allinone_159_parse.txt`。
- 说明：QEMU 环境没有 K90 的 IPCLite/hwspinlock 硬件，因此 `synx-driver` 日志会打印本地共享内存/软件锁回退以及 SSR notifier 继续提示；模块初始化最终成功。真机应在 `qcom,ipclite` DT 节点和 hwspinlock 正常的情况下走硬件路径。

## 9. 关键构建与工具命令

所有 Bazel 构建均使用低内存限制：
`--host_jvm_args=-Xmx2g --lto=none --jobs=2 --//build/kernel/kleaf:allow_ddk_unsafe_headers --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group`

最终打包命令：
`bash out_phase2_boot/scripts/package_phase2_allinone.sh`

最终 QEMU 命令：
`test_env/qemu_618/run_qemu_smoke.sh --ko-dir out_phase2_boot/work/allinone/modules --load-order out_phase2_boot/evidence/load_order.txt --mem 1024 --timeout 180 --log out_phase2_boot/evidence/qemu_allinone_159.log`

最终独立校验：`out_phase2_boot/evidence/final_verification_phase2.txt`。

## 10. 未完成/未验证项与明确限制

1. **未连接设备、未执行 fastboot/刷机**；所有结论来自构建产物、离线镜像和 QEMU，不代表真机启动成功。
2. **Display 非完整功能**：DP、HDCP、MMRM、HW fence、SMMU proxy、sync fence、外部显示、WB、VM 等未编译；`lastclose` 已移除。
3. **Touch 非 annibale 原生源码**：公开 MiCode 仓库无 annibale 分支；当前使用 warsaw Goodix 9916K 源码并改固件默认名。QTS/可信触摸、factory 模式未启用。
4. **GPU/Synx 未经真机验证**：QEMU 通过依赖加载，但 QEMU 无 Adreno 830v2、无 IPCLite 真实共享内存；Synx 增加了本地回退和 SSR 非致命处理，真机行为需验证。
5. **`ipclite_test.ko` 未打包**：虽然已编译，但最终镜像不包含；原厂 modules.load 会加载它。
6. **其他旧 Phase 2 未纳入模块**：`charger-ulog-glink.ko`、`mca_adsp_glink.ko`、`snd-usb-audio-qmi.ko`、`qti-glink-adc.ko`、`typec_analog_acc_dlkm.ko` 等按此前决策未纳入，详见 USB/GLINK 证据。
7. **AVB 仅添加 NONE hash footer**：未生成/修改 vbmeta 分区，未对 boot 镜像做新的改动；最终镜像应配合现有 `out_phase1_boot/boot_618_avb.img` 使用。

## 11. 证据索引

- 构建日志与 RC：`out_phase2_boot/evidence/build/`
- arm_smmu：`out_phase2_boot/evidence/build/task0_arm_smmu_build.log`、`task0_arm_smmu_build_rc.txt`
- USB PHY：`out_phase2_boot/evidence/build/task1_usb_phy_build.log`、`task1_usb_phy_build_rc.txt`、`task1_usb_phy_modules.txt`
- GPU/Synx：`out_phase2_boot/evidence/build/task3_gpu_kgsl_build.log`、`task3_synx_build.log`、`task3_gpu_synx_modules.txt`
- Display：`out_phase2_boot/evidence/build/task3_display_build.log`、`task3_display_module.txt`
- Touch：`out_phase2_boot/evidence/build/task3_touch_xiaomi_build.log`、`task3_touch_goodix_build.log`、`task3_touch_modules.txt`
- 闭包：`out_phase2_boot/evidence/summary.json`、`final_modules.tsv`、`load_order.txt`、`unresolved_symbols.txt`
- 镜像与 AVB：`out_phase2_boot/evidence/final_verification_phase2.txt`、`final_avb_info.txt`、`final_avb_verify.txt`
- QEMU：`out_phase2_boot/evidence/qemu_allinone_159.log`、`qemu_allinone_159_parse.txt`
