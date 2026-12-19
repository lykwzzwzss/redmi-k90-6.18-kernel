# PHASE 2 BUILD REPORT — REDMI K90 (annibale) 6.18 USB/GLINK 模块

- 日期：2026-12-15
- 项目目录：`/home/kokomi/projects/k90kernel`
- 输出目录：`/home/kokomi/projects/k90kernel/out_phase2_boot`
- 目标槽位：`_b`
- 状态：**离线编译、符号闭环和 vendor_dlkm 打包完成；未连接设备、未执行 fastboot、未刷机。等待审查。**

> 重要：本次 `vendor_dlkm` 只包含 Phase 2 重新编译的 34 个 6.18 模块，不包含尚未重建的 display / GPU / touch 等 stock 模块。它不是完整的日常启动镜像，只用于下一阶段的 USB/GLINK 实机验证。

## 1. 结论摘要

1. 完成 34 个 Phase 2 模块编译，最终全量构建 `BUILD_RC=0`，日志：`out_phase2_boot/evidence/build/phase2_all_rebuild.log`。
2. 将 Phase 1 已有的 112 个模块与 Phase 2 新增 34 个模块合并做全量符号闭环，共 146 个模块：
   - `UNRESOLVED=0`
   - `CRC_MISMATCH=0`
   - `BAD_VERMAGIC=0`
   - `UNDEF_NO_VERSION=0`
   - `DUPLICATE_EXPORTS=0`
3. 生成 `out_phase2_boot/vendor_dlkm_618_avb.img`，大小 `55,922,688` 字节，SHA256 `d72cee5691c3c18473be8772d8bd6e3ba9ed3b9e19bbb6e864d872b865427601`。
4. EROFS `fsck.erofs`、AVB `verify_image`、独立 `extract.erofs` 解包并逐文件 SHA256 比对全部通过（44/44 文件一致）。
5. Task A 的最终 Phase 1 产物和 `PHASE1_BOOT_READY.md` 已同步到当前 `arm_smmu.ko` 与实际镜像哈希。
6. 本轮没有连接设备，也没有执行 `flash_phase1_b.sh`、`rollback_stock_b.sh` 或任何 fastboot 命令。

## 2. 构建约束与命令

每批均严格使用指定的 Bazel 参数：

```bash
cd /home/kokomi/kernel_work/android17-6.18
./tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  <targets...>
```

最终 34 个目标一起重编的日志为 `out_phase2_boot/evidence/build/phase2_all_rebuild.log`，`BUILD_RC=0`。

## 3. 任务 A（Phase 1）最终产物同步

Task A 的 `arm_smmu.ko` 修复本轮未再改动；以下为已打包进 Phase 1 镜像并已固化到 `PHASE1_BOOT_READY.md` 的当前值：

| 产物 | 大小 | SHA256 |
|---|---:|---|
| `out_phase1_boot/boot_618.img` | 43,945,984 | `e8b5edff3dcc2e9a8175f16f6c5e9e75d6d7aa4080f2586bd399ddd8e8626052` |
| `out_phase1_boot/vendor_boot_618.img` | 6,324,224 | `da4dd593080a9f777ba0abec5d06e8040a60d92a2de297ecb13b2342e4e2fa24` |
| `out_phase1_boot/boot_618_avb.img` | 100,663,296 | `72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de` |
| `out_phase1_boot/vendor_boot_618_avb.img` | 100,663,296 | `2ef4c6f6621569eafe898709e00f4ebc730ec3f9905650e00f6b48777e1747af` |

- 当前 `arm_smmu.ko` SHA256：`80a75664065201ed2985821c877b014c371860473dd2bc7859c0120fc3cc790f`。
- `out_phase1_boot/evidence/final_verification.txt` 为 `FINAL_VERIFY=PASS`，`module_sha256_checked=112`。
- Phase 1 的 112 个模块目前与 `out_phase1_boot/evidence/final_modules.tsv` 记录逐字节一致；本轮为 Phase 2 做的配置重建没有改变这些已入包文件。
- 已更新 `PHASE1_BOOT_READY.md` 中的 `arm_smmu.ko`、`boot_618_avb.img`、`vendor_boot_618_avb.img` 哈希及构建日志路径。

## 4. Phase 2 模块覆盖

### 4.1 已成功入包的 34 个模块

| 类别 | 模块 |
|---|---|
| GLINK / RPMSG / remoteproc / PD / QMI | `qcom_pil_info.ko`, `qcom_q6v5.ko`, `qcom_q6v5_pas.ko`, `qcom_sysmon.ko`, `rproc_qcom_common.ko`, `glink_pkt.ko`, `qcom_glink.ko`, `qcom_glink_smem.ko`, `qcom_glink_spss.ko`, `qcom_smd.ko`, `altmode-glink.ko`, `glink_probe.ko`, `pdr_interface.ko`, `pmic-glink-debug.ko`, `qcom_pd_mapper.ko`, `qcom_pdr_msg.ko`, `qcom_ramdump.ko`, `qmi_helpers.ko`, `qti_pmic_glink.ko` |
| USB PHY / repeater / redriver | `phy-msm-m31-eusb2.ko`, `phy-msm-ssusb-qmp.ko`, `phy-qcom-emu.ko`, `nb7vpq904m.ko`, `redriver.ko`, `repeater.ko`, `repeater-qti-pmic-eusb2.ko` |
| Type-C / UCSI / 角色切换 | `wcd_usbss_i2c.ko`, `ucsi_qti_glink.ko` |
| DWC3 / gadget function | `dwc3-msm.ko`, `f_fs_ipc_log.ko`, `usb_f_ccid.ko`, `usb_f_cdev.ko`, `usb_f_gsi.ko`, `usb_f_qdss.ko` |

完整目标—产物映射见 `out_phase2_boot/evidence/p2_new_modules.tsv`。

### 4.2 本轮 6.18 源码/构建适配

| 文件 | 适配内容 |
|---|---|
| `soc-repo/drivers/rpmsg/glink_pkt.c` | `ida_simple_get/remove` 改为 `ida_alloc_range/ida_free`；修正错误路径 minor 变量。 |
| `soc-repo/drivers/usb/typec/ucsi/ucsi_qti_glink.c` | 适配 6.18 `ucsi->ops->sync_control` 签名；notify 路径改用 `ucsi_notify_common()` 完成命令/ACK 等待和 connector work 调度。 |
| `soc-repo/drivers/misc/hwid/hwid.h` | 补充 `enum hw_country_version` 供 `wcd939x-i2c.c` 编译；K90 stub 返回 CountryCN=0。 |
| `soc-repo/drivers/misc/hwid/hwid.c`、`drivers/misc/hwid/modules.bzl` | 增加仅用于 `wcd_usbss_i2c` modpost 的 hwid 构建期 provider，绑定 `CONFIG_QCOM_WCD_USBSS_I2C`；**该 `hwid.ko` 不进入 vendor_dlkm，运行时符号由 Phase 1 的 `//k90/stubs:hwid` 提供。** |
| `soc-repo/drivers/soc/qcom/qcom_ramdump.c` | `ida_simple_get/remove` 改为 `ida_alloc_range/ida_free`。 |
| `soc-repo/drivers/remoteproc/qcom_q6v5_pas.c` | `del_timer()` 改为 6.18 `timer_delete()`。 |
| `soc-repo/drivers/usb/dwc3/dwc3-msm-core.c` | 适配 6.18 DWC3：`DWC3_LLUCTL(n)`、`DWC3_DEPCMD(n)`、`DWC3_DEPCMDPAR*(n)`；`struct dwc3_ep` 不再有 `regs` 成员，改用 `dwc->regs` 和本地 `dwc3_msm_ep_{read,write}l()`，避免引入未导出的 DWC3 tracepoint。 |
| `soc-repo/include/linux/mca/common/mca_sysfs.h` | 原来的 `include/linux/mca` 是指向不存在的 vendor 路径的符号链接；替换为最小 MCA sysfs 兼容头，仅提供 `dwc3-msm` 使用的 `mca_sysfs_lookup_attr()` / `mca_sysfs_create_files()`，**sysfs 属性创建为 no-op**。 |
| `soc-repo/drivers/usb/gadget/function/f_cdev.c`、`f_ccid.c`、`f_gsi.c` | 适配 `ida_simple_*` 已移除的 6.18 API。 |
| `soc-repo/configs/sun_perf.bzl` | 增加 `CONFIG_QCOM_GLINK=m`，使 `glink_probe` 能实际产出；其余相关配置保持原状。 |

### 4.3 编译日志

- GLINK/RPMSG 批次：`out_phase2_boot/evidence/build/usb_batch1_glink.log`（`BUILD_RC=0`）
- USB PHY/repeater/redriver 批次：`out_phase2_boot/evidence/build/usb_batch2_phy.log`（`BUILD_RC=0`；其中未启用的 3 个 PHY 目标没有产物）
- Type-C/PD/GLINK 批次：`out_phase2_boot/evidence/build/usb_batch3_typec.log`（`BUILD_RC=0`）
- remoteproc/PAS 批次：`out_phase2_boot/evidence/build/usb_batch4_remoteproc.log`（`BUILD_RC=0`）
- `dwc3-msm` 批次：`out_phase2_boot/evidence/build/usb_batch5_dwc3.log`（`BUILD_RC=0`）
- USB gadget function 批次：`out_phase2_boot/evidence/build/usb_batch6_gadget.log`（`BUILD_RC=0`）
- 最终 34 目标统一重编：`out_phase2_boot/evidence/build/phase2_all_rebuild.log`（`BUILD_RC=0`）

## 5. 符号闭环

- 脚本：`out_phase2_boot/scripts/phase2_module_closure.py`
- 输入：Phase 1 `final_modules.tsv`（112 个）+ Phase 2 `p2_new_modules.tsv`（34 个）
- 结果：`modules=146 phase1=112 phase2=34 phase1_gki=2`
- 门禁：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`
- 证据：`out_phase2_boot/evidence/closure_run.txt`、`summary.json`、`unresolved_symbols.txt`、`crc_mismatches.txt`、`undef_without_version.txt`、`vermagic.txt`、`duplicate_exports.txt`。
- 说明：`modules.dep` 仅列出 Phase 2 镜像内部依赖；对 Phase 1 vendor_boot 模块的依赖由启动时先加载的 vendor_boot 模块满足。

## 6. vendor_dlkm 打包结果

### 6.1 内容选择

- 保留 stock `vendor_dlkm/etc/`（含 `build.prop`、NOTICE 等）。
- 放入 Phase 2 的 34 个 6.18 `.ko`，以及本镜像的 `modules.load`、`modules.dep`、`modules.alias`、`modules.softdep` 和 stock `modules.blocklist`。
- **未放入 stock 的 385 个旧模块**，包括 6.6 的 display / GPU / touch / audio / camera 等模块；它们与 6.18 内核 vermagic 不兼容，保留会带来误加载风险。
- 因此本镜像只适合做 Phase 2 的 USB/GLINK 验证，不能当作完整日常系统镜像。

### 6.2 产物与哈希

| 产物 | 大小 | SHA256 |
|---|---:|---|
| `out_phase2_boot/vendor_dlkm_618.img`（纯 EROFS） | 737,280 | `25a3c0f62f70f103d2405d694320b105d104ab0f314bede1f39e051692e39d51` |
| `out_phase2_boot/vendor_dlkm_618_avb.img`（AVB 可刷写格式） | 55,922,688 | `d72cee5691c3c18473be8772d8bd6e3ba9ed3b9e19bbb6e864d872b865427601` |

### 6.3 AVB 格式

- 分区大小：`55,922,688` 字节（与 stock vendor_dlkm 一致）
- Footer：`add_hashtree_footer`，`Algorithm=NONE`，`sha256`，无签名
- Hashtree：`Data Block Size=4096`，`Hash Block Size=4096`，`FEC num roots=2`
- Salt：沿用 stock `1c76278a856869ba00a95ee808a6ea424692c712276428ab29b2b2de05cad311`
- Props：
  - `com.android.build.vendor_dlkm.os_version=15`
  - `com.android.build.vendor_dlkm.fingerprint=Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`
- 新镜像 root digest：`d8345b1bdf102e5622d1dcfce4d4aee3908c6edb0f20867b232fdfe87c5d8521`（与 stock 的 `496d9388df0c6b38aac7942881d41b9cdc7f611e584671796225d18139e90d59` 不同，因为内容已变化）。

### 6.4 校验结果

- `fsck.erofs`：纯镜像和 AVB 镜像均 `RC=0`。
- `avbtool verify_image`：`Successfully verified footer and NONE vbmeta struct`，且 `Successfully verified sha256 hashtree for image of 737280 bytes`。
- `avbtool info_image` 与 `out_phase2_boot/evidence/vendor_dlkm_avb_info.txt` 一致。
- 独立 `extract.erofs` 解包最终 AVB 镜像：`src_files=44 extracted_files=44 missing=0 extra=0 diff=0`，`EXTRACT_HASH_VERIFY=PASS`。
- AVB 镜像数据前缀与纯 EROFS 镜像逐字节一致（前 737,280 字节）。
- 汇总：`out_phase2_boot/evidence/final_verification.txt`、`images.sha256`、`vendor_dlkm_sizes.txt`、`build/vendor_dlkm_extract_verify.txt`。

可复现打包脚本：`out_phase2_boot/scripts/package_phase2_vendor_dlkm.sh`（不包含任何设备操作）。重跑后两个镜像的哈希应保持上述值。

## 7. 未覆盖 / 卡点清单

### 7.1 Display / GPU

- **未覆盖**。当前 `soc-repo` 中没有 `msm_drm`、`msm_kgsl`、`msm_ext_display` 等核心源码；stock `vendor_dlkm` 中的 `msm_drm.ko`、`msm_kgsl.ko`、`msm_ext_display.ko` 是 6.6 模块，不能加载到 6.18。
- `soc-repo` 中可见 `dump_display`、`panel_event_notifier`、`governor_gpubw_mon`、`governor_msm_adreno_tz` 等目标，但它们不属于 USB 依赖闭包，本轮未构建；缺少 display/GPU 核心模块时单独构建这些辅助模块也无法形成可用的显示/图形链路。
- 结论：本轮没有可交付的 Display / GPU 模块。

### 7.2 Touch

- **未覆盖**。K90 DTS 的触摸节点为 `compatible = "xiaomi,touch-spi"`，对应 Goodix GT9916 系列（`goodix,firmware-name = "goodix_firmware_annibale"`），并有 `xiaomi-touch` 节点。
- 本地 `touch-warsaw`（MiCode `vendor_xiaomi_proprietary_touch-driver` 的 `warsaw-w-oss` 分支）有 `xiaomi/` 通用框架和 `warsaw/goodix_9916k/` 驱动，但该分支的 `Android.mk` 将 `annibale` 指向不存在的 `p11/` 目录；本地分支未提供 annibale 专用触摸源码。
- 未将 `warsaw` 源码冒充 annibale 支持进行编译或入包；K90 触摸若需覆盖，应在后续取得 annibale/p11 对应源码并完成 6.18 API 适配。
- `touch-full` 本地工作区只有 README 和 git 元数据，没有可编译的源码。

### 7.3 USB / GLINK 未入包的 stock 模块

| 模块 | 状态/原因 |
|---|---|
| `phy-msm-snps-eusb2.ko` | `CONFIG_USB_MSM_EUSB2_PHY` 在 `sun_perf.bzl` 中未启用；K90 DTS 当前 `hsphy` 使用 `qcom,usb-m31-eusb2-phy`，未引用 `qcom,usb-snps-eusb2-phy`。stock vendor_dlkm 有该模块。 |
| `phy-generic.ko` | `CONFIG_NOP_USB_XCEIV` 未启用；未在 USB 依赖闭包中出现。 |
| `typec_analog_acc_dlkm.ko` | 本轮未在 `soc-repo` 找到对应 target/源码，未构建。 |
| `snd-usb-audio-qmi.ko` | `CONFIG_SND_USB_AUDIO_QMI=n`，不参与 USB 枚举；未构建。 |
| `charger-ulog-glink.ko` | `CONFIG_QTI_CHARGER_ULOG_GLINK=m`，但源码缺少 `linux/mca/common/mca_log.h`，本轮未继续伪造 MCA log ABI，记为卡点。 |
| `mca_hwid.ko` 及 MCA 栈 | 按此前决定 Phase 1-3 不启用 MCA；`dwc3-msm` 的 MCA sysfs 已用最小兼容头绕开；MCA 相关模块不在本包。 |

`usb_f_fs.ko` 在 stock vendor_dlkm 中本来就不存在；其是否由 GKI/内核内置提供以及 ADB 所需的 FunctionFS/configfs 配置需在实机上确认。本轮只编译了 stock vendor_dlkm 中的 gadget function 模块（含 `f_fs_ipc_log`），ADB 链路需实机验证。

## 8. 风险与限制

1. **未连接设备、未刷机、未运行 fastboot**；上述模块只经过离线编译、符号闭环和镜像格式校验，没有运行时验证。
2. **vbmeta 未修改**：stock `vbmeta.img` 内嵌了旧 vendor_dlkm 的 hashtree descriptor（root digest 与旧 salt 对应）。本镜像的 root digest 已变化；若设备处于强制 AVB/dm-verity 校验状态，只刷本 vendor_dlkm 会导致校验失败。后续若需刷入，需确认设备解锁状态，或按既定方案同时处理 vbmeta/verity；本轮按用户要求没有触碰 vbmeta。
3. **vendor_dlkm 不完整**：只含 34 个 USB/GLINK 相关模块，缺少 display/GPU/touch/audio/camera 等 stock 模块；不能作为日常启动镜像。
4. **MCA 降级**：`dwc3-msm` 的 MCA sysfs 属性创建为 no-op（`super_speed`、`audio_multi_chann_support` 等 debug 属性不可用）；`charger-ulog-glink` 缺失。
5. **构建期 hwid provider**：`soc-repo/drivers/misc/hwid/hwid.c` 生成的 `hwid.ko` 未入包；运行时必须确保 Phase 1 的 `hwid.ko` 先加载。若后续调整 vendor_boot 加载顺序，需要重新检查 `wcd_usbss_i2c.ko` 的符号解析。
6. **配置副作用**：新增 `CONFIG_QCOM_GLINK=m` 后完成了 34 目标统一重编；已核对 Phase 1 的 112 个模块文件与记录哈希一致。后续若再改 sun_perf 配置，应重跑 Phase 1 哈希核对和 Phase 2 闭环。
7. **模块层叠/依赖顺序**：`modules.load` 为拓扑序，但未做设备端 `insmod` 顺序验证；`qcom_q6v5_pas` 还依赖 modem 固件和 GLINK 初始时序。

## 9. 交付物

- 可审查的 Phase 2 产物：`out_phase2_boot/vendor_dlkm_618_avb.img`（AVB）
- 纯 EROFS 对照：`out_phase2_boot/vendor_dlkm_618.img`
- 可复现脚本：`out_phase2_boot/scripts/package_phase2_vendor_dlkm.sh`、`out_phase2_boot/scripts/phase2_module_closure.py`
- 构建与闭环证据：`out_phase2_boot/evidence/`、`out_phase2_boot/evidence/build/`
- Phase 2 最终校验摘要：`out_phase2_boot/evidence/final_verification.txt`
- 更新后的 Phase 1 文档：`PHASE1_BOOT_READY.md`

**当前停在等待审查状态；本轮没有连接设备、执行 fastboot 或刷机。**
