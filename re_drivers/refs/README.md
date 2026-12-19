# MiTEE / MiPPS 重写参考代码与头文件（refs/）

本目录为 MiTEE 与 MiPPS 重写项目收集的开源参考代码、内核头文件与来源记录。
所有文件均为只读来源的拷贝（`cp`）或从 GitHub raw 下载的原始文件，未修改源文件内容。
本次工作只写入了 `/home/kokomi/projects/k90kernel/re_drivers/refs/`，未调用 kernel/ 下的构建工具。

## 0. 目录结构与清单

| 路径 | 内容 | 文件数 |
|---|---|---|
| `local/aosp-android17-6.18-common/` | AOSP 6.18.39 common 树参考（TEE、power_supply/bq27xxx、pmic_glink、Gunyah 主线、qcom_scm） | 77 |
| `local/micode-annibale-w-6.6/` | MiCode `annibale-w-oss`（6.6.57，REDMI K90 / POCO F8 Pro）参考（旧版 OP-TEE、QTI pmic_glink、gunyah、secure_buffer） | 56 |
| `local/qcom-soc-repo-6.11/` | 6.11.0 基础的高通叠加树参考（QTI 电池充电、qti_pmic_glink、gunyah、secure_buffer、被裁剪的 mca） | 63 |
| `online/` | MiCode 小米内核线上参考（sc8551/sc8561、pd_policy_manager、bq27z561、usbpd 头） | 15 |
| `online/` 下的 `COMMIT_SHA` | munch-s-oss 分支 commit 记录文件 | （计入 15） |

- `local/MANIFEST.txt`：每行 `<相对 refs/local 路径>\t<原始绝对路径>\t<字节数>`，用于核对每个本地文件的原始路径。
- `online/MANIFEST.txt`：每行 `<相对 refs/online 路径>\t<分支>\t<commit>\t<raw URL>\t<GitHub blob URL>\t<字节数>\t<sha256>`。
- 上面的文件数不含两个 `MANIFEST.txt` 本身。

## 1. 本地参考（来源树 / 分支 / commit / 许可）

### 1.1 `local/aosp-android17-6.18-common/`

- 来源路径：`/home/kokomi/kernel_work/android17-6.18/common`
- 仓库/remote：`https://android.googlesource.com/kernel/common`
- 分支：`aosp/android17-6.18`（git log 同时显示 `m/common-android17-6.18`）
- commit：`0021d4ae8a30ec37cb8c6387556274a82767ee9f`（浅克隆，git 标记 grafted）
- 版本：Linux 6.18.39（树根 Makefile）
- 许可：Linux 内核 `COPYING` 为 `GPL-2.0 WITH Linux-syscall-note`；各源文件头部 SPDX（如 `GPL-2.0-only`）为准。
- 文件组与用途：
  - TEE 核心/驱动侧：`drivers/tee/{tee_core.c,tee_shm.c,tee_shm_pool.c,tee_heap.c,tee_private.h,Kconfig,Makefile}`、`drivers/tee/optee/*`（含 `protmem.c`、`notif.c`）、`drivers/tee/qcomtee/*`。
    用途：MiTEE 重写的 6.18 现代 TEE 注册/共享内存 API 蓝本；`qcomtee` 为 6.18 主线新增的高通 TEE 客户端框架，`drivers/tee/optee/smc_abi.c`、`ffa_abi.c` 展示 `tee_device_alloc()`/`tee_device_register()` 的现代调用方式。
  - TEE 头：[tee.h（uapi）](local/aosp-android17-6.18-common/include/uapi/linux/tee.h)、[tee_drv.h](local/aosp-android17-6.18-common/include/linux/tee_drv.h)、[tee_core.h](local/aosp-android17-6.18-common/include/linux/tee_core.h)（6.18 新增）。
  - 电池/电源：[power_supply.h](local/aosp-android17-6.18-common/include/linux/power_supply.h)、[bq27xxx_battery.h](local/aosp-android17-6.18-common/include/linux/power/bq27xxx_battery.h)、`drivers/power/supply/bq27xxx_battery{.c,_i2c.c,_hdq.c}`。
    用途：主线 BQ27Z561 电量计支持（`[BQ27Z561]` 条目，BQ27Z561_O_BITS）与 `power_supply_register()`/`devm_power_supply_register()` 接口。
  - pmic_glink（上游版本）：[pmic_glink.h](local/aosp-android17-6.18-common/include/linux/soc/qcom/pmic_glink.h)、[pmic_glink.c](local/aosp-android17-6.18-common/drivers/soc/qcom/pmic_glink.c)、[pmic_glink_altmode.c](local/aosp-android17-6.18-common/drivers/soc/qcom/pmic_glink_altmode.c)、[ucsi_glink.c](local/aosp-android17-6.18-common/drivers/usb/typec/ucsi/ucsi_glink.c)（客户端示例）。
  - 安全/DMA：[qcom_scm.h](local/aosp-android17-6.18-common/include/linux/firmware/qcom/qcom_scm.h)、[qcom_tzmem.h](local/aosp-android17-6.18-common/include/linux/firmware/qcom/qcom_tzmem.h)、`drivers/firmware/qcom/{qcom_scm.c,qcom_scm.h,qcom_tzmem.c,qcom_tzmem.h,qcom_qseecom.c,qcom_qseecom_uefisecapp.c}`、[dma-buf.h](local/aosp-android17-6.18-common/include/linux/dma-buf.h)。
  - Gunyah 主线：[gunyah.h](local/aosp-android17-6.18-common/include/linux/gunyah.h)、[gunyah_qtvm.h](local/aosp-android17-6.18-common/include/linux/gunyah_qtvm.h)、[uapi/linux/gunyah.h](local/aosp-android17-6.18-common/include/uapi/linux/gunyah.h)、`drivers/virt/gunyah/*`。
- 6.18 树中不存在（本次已核对）：`include/linux/soc/qcom/qti_pmic_glink.h`、`include/linux/soc/qcom/battery_charger.h`、`drivers/power/supply/qti_battery_charger.c`、`include/linux/gunyah/` 目录、`include/soc/qcom/secure_buffer.h`、`include/linux/soc/qcom/qcom_scm.h`（qcom_scm 头在 `include/linux/firmware/qcom/qcom_scm.h`）。

### 1.2 `local/micode-annibale-w-6.6/`

- 来源路径：`/home/kokomi/projects/k90kernel/kernel`
- 仓库/remote：`https://github.com/MiCode/Xiaomi_Kernel_OpenSource.git`
- 分支：`annibale-w-oss`；commit：`f66f8c8bcbe38044fab61d44ea7f7c224f82b3ea`（浅克隆，grafted）
- 版本：Linux 6.6.57；commit 标题：`Kernel: Xiaomi kernel changes for REDMI K90 / POCO F8 Pro Android W`
- 许可：Linux 内核 `COPYING`（`GPL-2.0 WITH Linux-syscall-note`）；源文件头部 SPDX/版权为准。
- 文件组与用途：
  - TEE（小米 6.6 树内嵌旧版代码）：`drivers/tee/optee/*`（无 `protmem.c`；含 `notif.c`）、`drivers/tee/{tee_core.c,tee_shm.c,tee_shm_pool.c,tee_private.h,Kconfig,Makefile}`、[uapi/linux/tee.h](local/micode-annibale-w-6.6/include/uapi/linux/tee.h)、[tee_drv.h](local/micode-annibale-w-6.6/include/linux/tee_drv.h)。用途：对照 MiTEE 内嵌旧代码与 6.18 API 差异。
  - 电源/电池：`include/linux/{power_supply.h,power/bq27xxx_battery.h,pmic-voter.h}`、`drivers/power/supply/{qti_battery_charger.c,bq27xxx_battery.c,bq27xxx_battery_i2c.c,bq27xxx_battery_hdq.c}`、`drivers/power/supply/qcom/{step-chg-jeita.h,pmic-voter.c}`、`include/linux/soc/qcom/{pmic_glink.h,qti_pmic_glink.h,battery_charger.h,altmode-glink.h}`、`drivers/soc/qcom/{pmic_glink.c,qti_pmic_glink.c,glink_probe.c,altmode-glink.c,charger-ulog-glink.c,pmic_glink_altmode.c}`。
    用途：MiPPS 的高通 QTI pmic_glink 客户端 API 与 `qti_battery_charger.c` 示例；`pmic-voter.h`/`step-chg-jeita.h` 为 bq27z561/pd 策略代码依赖的高通公共头（从同树补拷）。
  - Gunyah/RM 与安全内存：`include/linux/gunyah/*`（共 11 个头：`gh_common.h`、`gh_msgq.h`、`gh_rm_drv.h`、`gh_vm.h`、`gh_mem_notifier.h` 等）、[secure_buffer.h](local/micode-annibale-w-6.6/include/soc/qcom/secure_buffer.h)、[qcom_scm.h](local/micode-annibale-w-6.6/include/linux/firmware/qcom/qcom_scm.h)。
  - mca 情况：`drivers/power/supply/Makefile:115` 有 `obj-$(CONFIG_XM_POWER_SUPPLY) += mca/`，但 `drivers/power/supply/mca` 是指向 `../../../../../vendor/xiaomi/proprietary/mca/driver/mca` 的符号链接，目标目录在树中不存在（无 mca 源码可拷）。

### 1.3 `local/qcom-soc-repo-6.11/`

- 来源路径：`/home/kokomi/kernel_work/android17-6.18/soc-repo`
- 仓库/分支/commit：目录中无 `.git`，无法确认。/* UNVERIFIED: qcom-soc-repo-6.11 无 git 元数据，来源仓库/分支/commit 无法确认；仅知树根 Makefile 版本为 6.11.0 */
- 版本：Linux 6.11.0（树根 Makefile）；目录名表明为 android17-6.18 工作区旁的 soc 仓库副本。
- 许可：Linux 内核 `COPYING`；高通文件版权为 The Linux Foundation / Qualcomm Innovation Center，SPDX 多为 `GPL-2.0-only`。
- 文件组与用途：
  - 电池/充电：`drivers/power/supply/qti_battery_charger.c`、`include/linux/soc/qcom/{qti_pmic_glink.h,battery_charger.h,altmode-glink.h}`、`drivers/soc/qcom/qti_pmic_glink.c`、`drivers/soc/qcom/altmode-glink.c`、`drivers/usb/typec/ucsi/ucsi_qti_glink.c`。用途：QTI pmic_glink 实现与客户端示例（6.11 版本）。
  - Gunyah：`include/linux/gunyah/*`、`drivers/virt/gunyah/*`。用途：QTI gunyah/gh_msgq 参考（与 6.6 树同族）。
  - 安全内存/QCOM SCM：[secure_buffer.h](local/qcom-soc-repo-6.11/include/soc/qcom/secure_buffer.h)、`include/linux/firmware/qcom/{qcom_scm.h,qcom_scm_hab.h}`。
  - mca 裁剪证据：`drivers/power/supply/mca/Kconfig` 内容仅为 `# MCA dropped for Phase 1-3; no Kconfig entries.`，`mca/modules.bzl` 为空的 `register_modules` 占位。

## 2. 线上参考（MiCode/Xiaomi_Kernel_OpenSource）

仓库：`MiCode/Xiaomi_Kernel_OpenSource`（GitHub）。所有文件下载自 `raw.githubusercontent.com`，按 commit SHA 固定；仓库根 `COPYING` 在三个分支上均返回 HTTP 200（Linux 内核 `GPL-2.0 WITH Linux-syscall-note`）。
完整文件/commit/URL/sha256 表见 [online/MANIFEST.txt](online/MANIFEST.txt)。

### 2.1 分支 `rubens-s-oss` @ `270b84910b941bf75490fccdb5fb2b3021dd7cbf`（Southchip 电荷泵同族）

| 本地文件 | 用途与要点 | 许可 |
|---|---|---|
| [sc8551.c](online/micode-xiaomi-rubens-s-oss/drivers/power/supply/sc8551.c) | SC8551 电荷泵 I2C 驱动（I2C/regmap/IRQ 工作队列/ADC 多通道/`power_supply` `cp` psy 与 sysfs 属性）；含 `sc8551_set_bus_ovp/ac_ovp/bus_ocp/bat_ovp/bat_ocp`、`sc8551_read_adc`、`sc8551_enable_charge/bypass` 等；使用 MediaTek `charger_class.h`/`mtk_charger.h` 适配框架。 | 文件头为 GPL v2 only 声明文本（无 SPDX）；`MODULE_LICENSE("GPL v2")` |
| [sc8551.h](online/micode-xiaomi-rubens-s-oss/drivers/power/supply/sc8551.h) | SC8551 寄存器/位定义（BAT_OVP、BUS_OVP 等）。 | 无 SPDX/版权头；按仓库 `COPYING` |
| [sc8561.c](online/micode-xiaomi-rubens-s-oss/drivers/power/supply/sc8561.c) | SC8561（与 TI 同源代码风格，TI 2020 版权）电荷泵驱动，包含完整调压/电流/ADC/中断逻辑。 | SPDX `GPL-2.0`；`MODULE_LICENSE("GPL v2")` |
| [sc8561_reg.h](online/micode-xiaomi-rubens-s-oss/drivers/power/supply/sc8561_reg.h) | SC8561 寄存器定义（被 `sc8551.c`/`sc8561.c` include）。 | 无 SPDX/版权头；按仓库 `COPYING` |

说明：
- `sc8551.c`/`sc8561.c` 均 include `charger_class.h`（`mtk_charger.h` 见于 `sc8551.c`），这两个 MediaTek 框架头未包含在本目录；如需编译，请从 `rubens-s-oss` 树获取。
- /* UNVERIFIED: rubens-s-oss 的 sc8551.c 是 MediaTek charger_class 框架版本；高通平台版 sc8551 驱动在本次查询的 6 个完整 MiCode 分支树中未发现，其是否适合本项目平台/框架未确认 */

### 2.2 分支 `alioth-r-oss` @ `2fdca387269615872d4ff798e8da7d33345c1338`（PD 策略与 BQ27Z561）

| 本地文件 | 用途与要点 | 许可 |
|---|---|---|
| [pd_policy_manager.c](online/micode-xiaomi-alioth-r-oss/drivers/power/supply/ti/pd_policy_manager.c) | PD/PPS 策略状态机（`usbpd_pm`）；含 PPS 能力识别（`pps_supported`、`apdo_max_curr`）、PPS 状态轮询 `usbpd_update_pps_status()`、`POWER_SUPPLY_PPS_VERIFIED`/`POWER_SUPPLY_PPS_NON_VERIFIED` 处理、`POWER_SUPPLY_PD_PPS_ACTIVE` 判定，以及基于电荷泵电流 `cp.ibat_curr` 的 unsupported-PPS 判定（返回 `PM_ALGO_RET_UNSUPPORT_PPSTA`）。 | 无 SPDX/版权头；`MODULE_LICENSE("GPL")`；按仓库 `COPYING` |
| [pd_policy_manager.h](online/micode-xiaomi-alioth-r-oss/drivers/power/supply/ti/pd_policy_manager.h) | `usbpd_pm` 结构体/枚举与对外接口。 | 无 SPDX/版权头；按仓库 `COPYING` |
| [bq27z561_fg.c](online/micode-xiaomi-alioth-r-oss/drivers/power/supply/qcom/bq27z561_fg.c) | BQ27Z561 电量计 I2C 驱动（TI 2017 版权 + XiaoMi 2021 适配）；`power_supply` `fg` psy、regmap、compatible `ti,bq27z561`；依赖 `pmic-voter.h`、`step-chg-jeita.h`（已见 include）。 | 无 SPDX；版权 TI 2017 + XiaoMi 2021；`MODULE_LICENSE("GPL v2")` |
| [include/linux/usb/usbpd.h](online/micode-xiaomi-alioth-r-oss/include/linux/usb/usbpd.h) | 该分支 usbpd 框架公共头（`pd_policy_manager.c` 依赖）。 | SPDX `GPL-2.0-only`；Copyright Linux Foundation 2016-2019 |
| [drivers/usb/pd/usbpd.h](online/micode-xiaomi-alioth-r-oss/drivers/usb/pd/usbpd.h) | 该分支内部 usbpd 头（另一路径副本，`XiaoMi, Inc.` 2021 版权）。 | SPDX `GPL-2.0-only` |

### 2.3 分支 `munch-s-oss` @ `9aba441cf6cd86f1e81ee6a2608e9102b05c52a7`（munch 版本，PPS 蓝本较完整）

| 本地文件 | 用途与要点 | 许可 |
|---|---|---|
| [pd_policy_manager_munch.c](online/micode-xiaomi-munch-s-oss/drivers/power/supply/ti/pd_policy_manager_munch.c) | munch 分支的 PD/PPS 策略管理器；尺寸更大（73 KB），`compatible = "xiaomi,usbpd-pm"`，`platform_driver`；含 `apdo_max_volt`、`request_voltage`、`usbpd_get_pps_status()`、`POWER_SUPPLY_PPS_*` 状态机；`MODULE_DESCRIPTION("Xiaomi usb pd statemachine for bq")`。 | 无 SPDX/版权头；`MODULE_LICENSE("GPL")`；按仓库 `COPYING` |
| [pd_policy_manager_munch.h](online/micode-xiaomi-munch-s-oss/drivers/power/supply/ti/pd_policy_manager_munch.h) | munch 版本头文件；声明 `usbpd_get_pps_status()` 等（line 321）。 | 无 SPDX/版权头；按仓库 `COPYING` |
| [bq27z561_fg_munch.c](online/micode-xiaomi-munch-s-oss/drivers/power/supply/qcom/bq27z561_fg_munch.c) | munch 版本 BQ27Z561 电量计驱动（73 KB，较 alioth 版更新）。 | 无 SPDX；文件头含 GPL v2 声明文本与 TI 2017 版权；`MODULE_LICENSE("GPL v2")` |
| [include/linux/usb/usbpd.h](online/micode-xiaomi-munch-s-oss/include/linux/usb/usbpd.h) | usbpd 公共头。 | SPDX `GPL-2.0-only`；Copyright Linux Foundation 2016-2019 |
| [drivers/usb/pd/usbpd.h](online/micode-xiaomi-munch-s-oss/drivers/usb/pd/usbpd.h) | usbpd 内部头；line 77 声明 `int usbpd_get_pps_status(struct usbpd *pd, u32 *status);`，为 PPS 状态读取依赖。 | SPDX `GPL-2.0-only` |
| [COMMIT_SHA](online/micode-xiaomi-munch-s-oss/COMMIT_SHA) | 记录 munch-s-oss commit `9aba441cf6cd86f1e81ee6a2608e9102b05c52a7`。 | 非代码文件 |

说明：`pd_policy_manager.c`/`pd_policy_manager_munch.c` 在本次核对中未见“20 mV 步进”常量名的直接证据（未逐行确认具体步进实现）；PPS 状态机蓝本请以文件内 `PPS_VOL_*`、`apdo_max_volt`、`request_voltage`、`usbpd_get_pps_status()` 等符号为准。/* UNVERIFIED: pd_policy_manager 内 PPS 20mV 步进的具体实现细节未逐行核对 */

### 2.4 依赖头（从 6.6 树补拷到本地参考）

- `local/micode-annibale-w-6.6/include/linux/pmic-voter.h`、`local/micode-annibale-w-6.6/drivers/power/supply/qcom/{step-chg-jeita.h,pmic-voter.c}`：`bq27z561_fg.c` 的 `pmic-voter.h`/`step-chg-jeita.h` 依赖参考（同族高通头，非 MiCode 线上文件）。

## 3. 未找到 / 未开源项（含搜索记录）

### 3.1 `usbpd_pm.c`

- 未找到。已通过 GitHub API `git/trees/<branch>?recursive=1` 搜索 7 个 MiCode 分支（`alioth-r-oss`、`fuxi-t-oss`、`lmi-q-oss`、`star-r-oss`、`zeus-s-oss`、`rubens-s-oss`、`munch-s-oss`），文件名模式包含 `usbpd_pm`，无命中（仅有 `cros_usbpd-charger.c` 等）；并对 `usbpd_pm.c` 的 5 个常见路径（`drivers/usb/typec/pd/usbpd_pm.c`、`drivers/power/supply/qcom/usbpd_pm.c`、`drivers/usb/typec/usbpd_pm.c`、`drivers/power/supply/usbpd_pm.c`、`drivers/usb/typec/pd/usbpd_pm.h`）在 `alioth-r-oss`/`lmi-q-oss`/`rubens-s-oss`/`zeus-s-oss`/`fuxi-t-oss` 上做 raw HTTP 探测，均非 200。
- 替代蓝本：`pd_policy_manager*.c`（`drivers/power/supply/ti/`）。

### 3.2 mca 框架 / mitee_dlkm

- 在 6 个完整 MiCode 分支树（`alioth-r-oss`、`fuxi-t-oss`、`lmi-q-oss`、`star-r-oss`、`zeus-s-oss`、`munch-s-oss`，`truncated=false`）中未发现 `mca_`、`mitee` 命名的源码路径（仅误匹配 `arch/ia64/*mca*`、`drivers/gpu/drm/amd/amdgpu/mca_v3_0.c` 等）。
- 本地 6.6 树 `drivers/power/supply/mca` 为指向 `vendor/xiaomi/proprietary/mca/driver/mca` 的符号链接（目标不存在）；`/home/kokomi/projects/k90kernel/kernel` 文件系统中未发现 `*mitee*` 或 `*mipps*` 文件。
- soc-repo 的 `drivers/power/supply/mca/Kconfig` 明确写 `# MCA dropped for Phase 1-3; no Kconfig entries.`，`modules.bzl` 为空实现。
- 结论（就本次范围）：MiCode 仓库中未开源 mca 框架或 mitee_dlkm 源码。/* UNVERIFIED: 仅检查了上述文件树/本地树；其他分支、其他仓库或历史提交是否开源 mca_*/mitee 未确认 */
- 另注：`rubens-s-oss` 的 GitHub tree API 返回 `truncated=true`（73027 条），未完整检查该分支。/* UNVERIFIED: rubens-s-oss 树被 API 截断，未完整排查 mca_*/mitee */

### 3.3 高通平台版 sc8551 驱动

- 已查询的 6 个完整分支中未发现 `sc8551`/`sc8561` 文件；仅 `rubens-s-oss`（MediaTek 平台，tree 截断）找到。

## 4. 关键 API 摘要（供写驱动时查用）

### 4.1 6.18 TEE（现代写法；MiTEE 参考）

**头文件分工（6.18 与 6.6 的重大变化）**：6.18 把驱动侧（分配/注册 TEE device）的核心 API 移到了新头 [include/linux/tee_core.h](local/aosp-android17-6.18-common/include/linux/tee_core.h)；[include/linux/tee_drv.h](local/aosp-android17-6.18-common/include/linux/tee_drv.h) 面向 TEE 客户端驱动。6.6 树中 `tee_device_alloc()`/`tee_device_register()` 仍在 `tee_drv.h` 内（[6.6 tee_drv.h](local/micode-annibale-w-6.6/include/linux/tee_drv.h)）。

- `struct tee_driver_ops`（tee_core.h:98-124）：`get_version`、`open`、`close_context`（6.18 新增）、`release`、`open_session`、`close_session`、`system_session`（6.18 新增）、`invoke_func`、`object_invoke_func`（6.18 新增）、`cancel_req`、`supp_recv`、`supp_send`、`shm_register`、`shm_unregister`。
- `struct tee_desc`（tee_core.h:134-139）：`const char *name; const struct tee_driver_ops *ops; struct module *owner; u32 flags;`，`TEE_DESC_PRIVILEGED = 0x1`。
- `struct tee_device *tee_device_alloc(const struct tee_desc *teedesc, struct device *dev, struct tee_shm_pool *pool, void *driver_data);`（tee_core.h:183-186）
- `int tee_device_register(struct tee_device *teedev);`（tee_core.h:197）
- `void tee_device_unregister(struct tee_device *teedev);`（tee_core.h:207）
- `int tee_device_register_dma_heap(struct tee_device *teedev, enum tee_dma_heap_id id, struct tee_protmem_pool *pool);` 与 `void tee_device_put_all_dma_heaps(struct tee_device *teedev);`（tee_core.h:209-212）
- `struct tee_shm_pool *tee_shm_pool_alloc_res_mem(unsigned long vaddr, phys_addr_t paddr, size_t size, int min_alloc_order);`（tee_core.h:291-293）；`tee_shm_pool_free(pool)`（static inline，tee_core.h:302）
- `struct tee_shm *tee_shm_alloc_priv_buf(struct tee_context *ctx, size_t size);`、`struct tee_shm *tee_shm_alloc_dma_mem(struct tee_context *ctx, size_t page_count);`（tee_core.h:330-333）
- `struct tee_protmem_pool *tee_protmem_static_pool_alloc(phys_addr_t paddr, size_t size);`（tee_core.h:314-315）
- 客户端/共享内存 API（tee_drv.h）：`tee_shm_alloc_kernel_buf(ctx,size)`（:118）、`tee_shm_register_kernel_buf(ctx,addr,length)`（:128）、`tee_shm_register_fd(ctx,fd)`（6.18 新增，:139）、`tee_shm_free()`（:145）、`tee_shm_get_va()`（:154）、`tee_shm_get_pa()`（:164）；`tee_client_open_context/close_context/open_session/close_session/system_session/invoke_func/cancel_req`（:225-295）。
- 6.18 uapi（[tee.h](local/aosp-android17-6.18-common/include/uapi/linux/tee.h)）新增 `TEE_IOC_SHM_REGISTER_FD`（BASE+8，:433）与 `TEE_IOC_OBJECT_INVOKE`（BASE+10，:478）；6.6 uapi 只有 BASE+0..7 与 `TEE_IOC_SHM_REGISTER`（BASE+9），无 OBJECT_INVOKE/SHM_REGISTER_FD。
- 需要 `struct tee_shm_pool`/`tee_driver_ops`/`struct tee_device` 完整定义时用 `tee_core.h`；只写 TEE 客户端（open context、session、invoke、shm）时用 `tee_drv.h`。
- 6.18 参考驱动：`drivers/tee/optee/smc_abi.c:1827` `tee_device_alloc(&optee_clnt_desc, NULL, pool, optee)`；`drivers/tee/qcomtee/call.c:721` 同样调用；`drivers/tee/tee_core.c:1040` 为 `tee_device_alloc` 实现。

### 4.2 pmic_glink（两套 API 并存，注意选型）

**(A) 上游/主线 `include/linux/soc/qcom/pmic_glink.h`**（6.18 common 与 6.6 树内容一致；SPDX GPL-2.0-only）：

```c
#define PMIC_GLINK_OWNER_BATTMGR 32778
#define PMIC_GLINK_OWNER_USBC    32779
#define PMIC_GLINK_OWNER_USBC_PAN 32780
#define PMIC_GLINK_REQ_RESP 1
#define PMIC_GLINK_NOTIFY   2
struct pmic_glink_hdr { __le32 owner; __le32 type; __le32 opcode; };
int pmic_glink_send(struct pmic_glink_client *client, void *data, size_t len);
struct pmic_glink_client *devm_pmic_glink_client_alloc(struct device *dev,
        unsigned int id,
        void (*cb)(const void *, size_t, void *),
        void (*pdr)(void *, int),
        void *priv);
void pmic_glink_client_register(struct pmic_glink_client *client);
```

- 客户端示例：6.18 [ucsi_glink.c](local/aosp-android17-6.18-common/drivers/usb/typec/ucsi/ucsi_glink.c)（`pmic_glink_send` 调用见 :94、:145）与 [pmic_glink_altmode.c](local/aosp-android17-6.18-common/drivers/soc/qcom/pmic_glink_altmode.c)。6.18 common 无电池充电客户端（无 `qti_battery_charger.c`）。

**(B) 高通 QTI 变体 `include/linux/soc/qcom/qti_pmic_glink.h`**（6.6 树与 soc-repo 6.11 有；6.18 common 无）：

```c
enum pmic_glink_state { PMIC_GLINK_STATE_DOWN, PMIC_GLINK_STATE_UP };
struct pmic_glink_client_data {
    const char *name; u32 id; void *priv;
    int  (*msg_cb)(void *priv, void *data, size_t len);
    void (*state_cb)(void *priv, enum pmic_glink_state state);
};
struct pmic_glink_client *pmic_glink_register_client(struct device *dev,
        const struct pmic_glink_client_data *client_data);
int pmic_glink_unregister_client(struct pmic_glink_client *client);
int pmic_glink_write(struct pmic_glink_client *client, void *data, size_t len);
```
- 头文件原文见 [qti_pmic_glink.h](local/micode-annibale-w-6.6/include/linux/soc/qcom/qti_pmic_glink.h)。
- 示例：6.6 [qti_battery_charger.c](local/micode-annibale-w-6.6/drivers/power/supply/qti_battery_charger.c)（`struct pmic_glink_client_data client_data = { };` :2522；`pmic_glink_register_client(dev, &client_data)` :2577；`pmic_glink_write()` :379/:419；`battery_chg_state_cb()` :540；注销 :2650/:2677）；实现见 [qti_pmic_glink.c](local/micode-annibale-w-6.6/drivers/soc/qcom/qti_pmic_glink.c)；`state_cb` 中处理 `PMIC_GLINK_STATE_UP` 重新初始化、`DOWN` 保护关断。
- /* UNVERIFIED: 6.18 common 仅有上游 pmic_glink API；QTI 版 qti_pmic_glink 在 6.18 common 中不存在，两套 API 与目标固件协议的兼容性未验证 */

### 4.3 Gunyah / gh_msgq

**QTI 旧式（6.6 树与 soc-repo 6.11；[gh_msgq.h](local/micode-annibale-w-6.6/include/linux/gunyah/gh_msgq.h)）**：
```c
#define GH_MSGQ_MAX_MSG_SIZE_BYTES 240
#define GH_MSGQ_DIRECTION_TX 0
#define GH_MSGQ_DIRECTION_RX 1
#define GH_MSGQ_TX_PUSH  BIT(0)
#define GH_MSGQ_NONBLOCK BIT(32)
void *gh_msgq_register(int label);
int gh_msgq_unregister(void *msgq_client_desc);
int gh_msgq_send(void *msgq_client_desc, void *buff, size_t size, unsigned long flags);
int gh_msgq_recv(void *msgq_client_desc, void *buff, size_t buff_size,
                 size_t *recv_size, unsigned long flags);
int gh_msgq_populate_cap_info(int label, u64 cap_id, int direction, int irq);
int gh_msgq_probe(struct platform_device *pdev, int label);
int gh_msgq_reset_cap_info(enum gh_msgq_label label, int direction, int *irq);
```
`enum gh_msgq_label` 见头文件 :16-33（`GH_MSGQ_LABEL_RM=0`、`MEMBUF`、`DISPLAY`、`VSOCK`、...、`GH_MSGQ_LABEL_MAX`）。
Gunyah RM：`include/linux/gunyah/gh_rm_drv.h`（`gh_rm_register_notifier`、`gh_rm_get_this_vmid`、`gh_rm_vm_*` 等，:337-388）；内存账本/共享接口与 `gh_mem_notifier.h` 等一并已拷。

**6.18 主线（[gunyah.h](local/aosp-android17-6.18-common/include/linux/gunyah.h)）**：没有 `gh_msgq_*` API；提供 hypercall 级接口：
```c
enum gunyah_error gunyah_hypercall_msgq_send(u64 capid, size_t size, void *buff,
                                             u64 tx_flags, bool *ready);
enum gunyah_error gunyah_hypercall_msgq_recv(u64 capid, void *buff, size_t size,
                                             size_t *recv_size, bool *ready);
#define GUNYAH_HYPERCALL_MSGQ_TX_FLAGS_PUSH BIT(0)
```
资源通过 `GUNYAH_RESOURCE_TYPE_MSGQ_TX/RX`（gunyah.h:154-164）与 `gunyah_vm_resource_ticket`/`populate()`（:193-209）获取。
- /* UNVERIFIED: 6.18 主线 gunyah 与 soc-repo/6.6 QTI gunyah 的 ABI/行为兼容性未验证；gh_msgq 仅存在于 QTI 版本 */

### 4.4 secure_buffer（高通 6.6 / 6.11 树有，6.18 common 无）

```c
int hyp_assign_table(struct sg_table *table, u32 *source_vm_list, int source_nelems,
                     int *dest_vmids, int *dest_perms, int dest_nelems);
const char *msm_secure_vmid_to_string(int secure_vmid);
u32 msm_secure_get_vmid_perms(u32 vmid);
int page_accessible(unsigned long pfn);
```
`enum vmid`：`VMID_TZ=0x1`、`VMID_HLOS=0x3`、`VMID_TVM=0x2D`、`VMID_OEMVM=0x31` 等；`PERM_READ=0x4`、`PERM_WRITE=0x2`、`PERM_EXEC=0x1`（[secure_buffer.h](local/micode-annibale-w-6.6/include/soc/qcom/secure_buffer.h)）。

### 4.5 power_supply / bq27xxx（6.18）

- 注册：`struct power_supply *power_supply_register(struct device *parent, const struct power_supply_desc *desc, const struct power_supply_config *cfg);` 与 `devm_power_supply_register()`；`power_supply_get_property(psy, psp, val)`；`power_supply_register_extension()`（[power_supply.h](local/aosp-android17-6.18-common/include/linux/power_supply.h):940-958）。
- 主线 BQ27Z561：`drivers/power/supply/bq27xxx_battery.c` 中 `[BQ27Z561] = BQ27XXX_DATA(bq27z561, 0, BQ27Z561_O_BITS)`（6.18 :1054；6.6 :1011）、`BQ27Z561_O_BITS`（6.18 :1006）；I2C glue 调用 `bq27xxx_battery_setup()`/`bq27xxx_battery_teardown()`（[bq27xxx_battery_i2c.c](local/aosp-android17-6.18-common/drivers/power/supply/bq27xxx_battery_i2c.c):191/:224）。
- /* UNVERIFIED: 6.18 主线 bq27xxx 与小米 bq27z561_fg.c 的功能等同性（校准、电量算法、私有属性）未逐项对比 */

## 5. UNVERIFIED 汇总（README 内）

1. soc-repo 来源/commit 未知（无 `.git`）。
2. rubens-s-oss 树 API 返回 `truncated=true`，该分支排查不完整。
3. rubens-s-oss 的 sc8551 为 MediaTek 框架版，高通版未找到；适用性未确认。
4. pd_policy_manager 的 PPS 20mV 步进实现细节未逐行核对。
5. 6.18 主线 gunyah 与 QTI gunyah 的 ABI/行为兼容性未验证。
6. 6.18 common 无 QTI pmic_glink；两套 API/固件协议兼容性未验证。
7. 主线 bq27xxx 与小米 bq27z561_fg.c 功能等同性未逐项对比。
8. mca_*/mitee 搜索范围有限（6 个完整分支树 + 本地树），范围外未确认。

## 6. 方法备注（可复现）

- MiCode 分支列表：`git ls-remote --heads https://github.com/MiCode/Xiaomi_Kernel_OpenSource.git`。
- 文件树检索：`GET https://api.github.com/repos/MiCode/Xiaomi_Kernel_OpenSource/git/trees/<branch>?recursive=1`（未认证 API 配额 60 次/小时，本次使用时只剩 9 次；分支树条目数：alioth-r-oss 70323、fuxi-t-oss 75278、lmi-q-oss 64911、star-r-oss 73569、zeus-s-oss 73890、munch-s-oss 65501、rubens-s-oss 73027（truncated））。
- 文件下载：`https://raw.githubusercontent.com/MiCode/Xiaomi_Kernel_OpenSource/<commit>/<path>`；不使用 API 配额。
- 本次未使用 `git clone`（MiCode 为超大仓库），未调用 kernel/ 下 Bazel；未修改 orig/meta/decompiled。
