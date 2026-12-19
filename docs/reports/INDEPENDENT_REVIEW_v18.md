# Phase 2C-v18 独立复核记录

- 复核时间：2026-12-17
- 复核对象：构建 Agent 交付的 v18 基线（boot + 190 模块 vendor_boot）与电池候选（191 模块，DTB 待批）
- 复核结论：**离线复核 PASS**。未发现哈希、AVB、镜像内容、模块清单或 FDT 修改范围上的不符。电池候选仍需用户批准 DTB status 变更及 qti fwnode 编译适配；真机验证未执行。

## 1. 主交付物哈希和 AVB（独立重算）

| 文件 | SHA256 独立重算 | 结果 |
|---|---|---|
| `out_phase2_boot/boot_618_v18_ksu_avb.img` | `5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0` | 与报告一致 |
| `out_phase2_boot/vendor_boot_618_phase2c_v18_avb.img` | `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8` | 与报告一致 |
| `out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img` | `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec` | 与报告一致 |
| `out_phase2_boot/phase2c_v18/PHASE2C_V18_REPORT.md` | `b82d29d09aa32f04a853f7dad3b6b1024fcf091bd31592c7cb6c1097db07ee27` | 与报告一致 |
| `final_verification_phase2c_v18.txt`（根目录与 evidence 副本） | `80d037e89ba8f85c99c85f0204185924bbf374589f40d21c7c3acf262c91c035` | 一致 |

- 三份 AVB 均 100,663,296 B；独立运行 `avbtool verify_image` 全部输出 `Successfully verified footer ...`。
- `Algorithm: NONE`，Hash Algorithm `sha256`，Partition Name 分别为 `boot` / `vendor_boot` / `vendor_boot`，Original image size 与各自纯镜像大小一致。
- boot 原厂 AVB props 保留：`os_version=15`、`security_patch=2026-11-01`、fingerprint `Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`。
- 三份纯镜像均为对应 AVB 镜像的精确前缀（逐字节相等）。

## 2. boot 与内置 KernelSU（独立解包/检查）

- boot 纯镜像 `b6187b934eacf48c979f698eca0fb8db528084e83d700520736b7bbd56b6925d`；`unpack_bootimg` 得到 header v4、kernel 44,075,520 B、ramdisk 0 B，与报告一致。
- kernel sha256 = `1164b6fd0ba31fb363b62af95b41a671f5f7f1be8efc9a4bf55b2172cab6c123`，等于当前 Bazel `//common:kernel_aarch64` 的 Image。
- `kernel_aarch64/.config` 中 `CONFIG_KSU=y`、`CONFIG_KSU_DEBUG=n`、`CONFIG_KSU_DISABLE_MANAGER=n`、`CONFIG_KSU_DISABLE_POLICY=n`；`.config` 对 pre-v18 只增加 KernelSU 配置块。
- 当前 Bazel `System.map` 中含 **199 个 `[tT] ksu_` 符号**，包括 `kernelsu_init`、`ksu_supercall_handle_ioctl`、`ksu_handle_execveat_ksud`。
- `strings` 在 boot kernel 中看到 `KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu`；`modules.builtin` 中为 built-in，vendor_boot ramdisk 中 **没有** `kernelsu.ko`。
- KSU 源码树 `common/drivers/kernelsu` 与上游 tag v3.3.1（commit `0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d`）逐文件比较，唯一差异是 `Kbuild` 的离线 KSU_VERSION=32680 版本 pin；该 pin 与原厂 6.6 kernelsu.ko / stock 日志 `welcome to KernelSU version 32680` 一致。
- 观察：GKI Image 的 `CONFIG_KSU=y` 来自 KernelSU Kconfig 默认值（`gki_defconfig` 未改）；`sun_perf.bzl` 也已加 `CONFIG_KSU: y`。此点与任务书措辞略有差异，但最终 Image 配置和符号证据成立，不是阻塞。

## 3. vendor_boot 模块（独立解包/逐字节对比）

- 从 v17 纯镜像解包：195 文件/188 `.ko`；v18 基线：197 文件/190 `.ko`；候选：198 文件/191 `.ko`。
- 对 v17 的 188 个 `.ko` 逐一 `cmp`：在基线和候选中 **188/188 全部逐字节相同**。
- 新增模块哈希：`reboot-mode.ko` `0b374421...`、`qcom-pon.ko` `1c1b9b58...`、`qti_battery_charger.ko` `8a18bf84...`，与报告一致。
- 基线相对 v17 只新增上述两个 `.ko` 以及 `modules.alias`、`modules.dep`、`modules.load`、`modules.load.recovery` 的必要更新；候选只新增 `qti_battery_charger.ko` 以及 `modules.dep`、`modules.load`、`modules.load.recovery` 的必要更新。其余文件不变。
- `modules.load` 191 行；`reboot-mode.ko` 第 37 行、`qcom-pon.ko` 第 38 行、`pm8941-pwrkey.ko` 第 39 行；候选 `qti_battery_charger.ko` 在末行。`reboot-mode` 先于 `qcom-pon`，qti 在依赖之后。
- 三份 vendor_boot 的 `dtb`、`bootconfig`、fstab 等不变量与报告一致；原厂 DTB 在基线中仍是原哈希 `1117971e...`。

## 4. 电池候选的 8 个 FDT 修改（独立拆解）

- 从实际候选 vendor_boot 的 dtb 切出 8 个 FDT；调用 `/usr/bin/dtc -I dtb -O dts` 解码后逐 FDT diff：**每个 FDT 恰好移除 1 行 `status = "disabled";`、增加 1 行 `status = "okay";`，没有其他属性/节点变化**。
- 8 个 FDT 的修改前后哈希与 `dtb_battery_status_verify.txt` 一致；候选 DTB sha256 `1b4eaa5e...`，原厂 DTB sha256 `1117971e...`。
- 检查了原厂 DTBO（`stock_dtbo.dts`）的 `fragment@21`（symbol `battery_charger` 指向它）：overlay 只写 `qcom,thermal-mitigation-step`、`#cooling-cells`、`qcom,wireless-fw-name`、`qcom,ship-mode-immediate`，**没有写 `status`**。因此 base DTB 的 `okay` 不会被 DTBO 改回 `disabled`。
- 仍需用户批准：这是对原厂 DTB 的 8 处单属性修改，候选当前标记正确。

## 5. qti_battery_charger 的 fwnode 编译适配（独立审阅）

- 6.18 `struct power_supply_config` 已无 `of_node`，只有 `fwnode`（`common/include/linux/power_supply.h`）。
- `power_supply_core.c:1827` 的 `__power_supply_register()` 使用 `device_set_node(dev, cfg->fwnode)`；上游多个 6.18 驱动同样使用 `psy_cfg.fwnode = dev_fwnode(dev)`。
- 实际 diff 只有 `- psy_cfg.of_node = bcdev->dev->of_node;` → `+ psy_cfg.fwnode = dev_fwnode(bcdev->dev);`（外加注释）。qti 文件当前 sha256 `0cd50681...`，与报告一致。静态审阅认为这是必要的编译 API 迁移，不改变充电策略、参数或流程；建议接受，但按规则仍需用户确认。

## 6. 未独立重跑/不能离线验证的项

- 构建方 final verification 记录显示 closure 190/193、191/194 五项错误计数全 0，QEMU 190/191 PASS / 0 FAIL，84 个 pre-v18 历史镜像通过；我审阅了相应记录和关键 QEMU 日志，并独立复核了启动镜像/模块/FDT。没有再次重跑完整 final_verification 脚本（避免重写最终记录）。
- QEMU 只验证模块加载和 KSU 初始化，**不验证** stock ksuinit 在真机是否识别内置 KSU、PMIC GLINK/ADSP charger-PD 是否响应 BATT_CHG_CTRL_LIM_MAX、电源键事件、sensorservice/watchdog、boot_completed。
- 未发现的已知限制：fastrpc 未处理；未加入 qcom_hv_haptics；goodix 未修改（源码来源/THP 配置差异待真机 dmesg）；qti 无线固件与充电历史行为未验证。
- 真机当前（2026-12-17 复核时）只读确认仍为原厂 6.6.118、`_b`、`sys.boot_completed=1`、`su -v=3.3.1:KernelSU`。设备在 **5038 的 ADB server** 上在线；清空变量走 5037 的 server 为空。后续刷机前需用 5038 或先统一服务器。

## 7. 待用户批准与建议下一步

1. 先只刷 v18 基线（`boot_618_v18_ksu_avb.img` + `vendor_boot_618_phase2c_v18_avb.img`，并沿既定流程先回刷 `vendor_dlkm_618_v7.img`），不碰电池候选；验证内置 KSU、电源键输入设备、boot_completed、sensors 与 ADB。
2. 基线稳定后再决定是否批准电池候选：DTB 的 8 处 `status` 修改与 qti fwnode 适配。
3. 在用户明确批准前，不执行任何 fastboot flash。若基线失败，按原厂回滚顺序：先在 bootloader 刷回原厂 boot_b + vendor_boot_b，再进入原厂 fastbootd 刷回原厂 vendor_dlkm_b。
