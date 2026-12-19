# Phase 2C-v18 前置只读核查报告

- 时间：2026-12-17（CST）
- 设备：REDMI K90 `annibale`，序列号 `14d4136e`，`_b` 槽位
- 性质：全部为只读查询（`getprop`、`uname`、`su -c ls/cat/readlink`），未刷写、未改设置、未改设备文件
- 原始证据目录：`out_phase2_boot/phase2c_v18_readiness/`

## 1. 已确认回到原厂 6.6.118

| 项目 | 实测结果 |
|---|---|
| ADB | `14d4136e device product:annibale model:2510DRK44C device:annibale` |
| `ro.product.device` / `ro.boot.slot_suffix` | `annibale` / `_b` |
| `uname -r` | `6.6.118-android15-8-g0908354dac1b-ab16143355-4k` |
| `sys.boot_completed` | `1` |
| `su -v` | `3.3.1:KernelSU` |
| `su -c id` | `uid=0(root) ... context=u:r:ksu:s0` |
| `ksud --version` | `ksud 3.3.1 (uapi: 5)` |

原始输出：`out_phase2_boot/phase2c_v18_readiness/stock_ksu_modules.txt`。

## 2. `/data/adb/modules` 检查

- 模块目录共 **21 个**：Eclipse、Scene_Config_replace、VibratSet、Yurikey、annibale_myron_stereo_ao、asoul_affinity_opt、hideSceneport、hma_auto_blacklist、hma_oss_zygisk、install_module_ksu、playintegrityfix、scene_resurgence、scene_systemless、tricky_store、universal-gms-doze、wechat_a2dp_k90、ys_quality_xs、yurikey_network_fix、zram_lz4_perfinit、zygisk_lsposed、zygisksu。
- 全目录 `find ... -name "*.ko"`：**0 个**。
- 全目录 `.sh` 中真正包含 `insmod` 或 `modprobe` 的脚本：**0 个**。此前粗匹配见到的 `.ko` 命中来自 `com.koushikdutta` 路径子串，是误报。
- 结论：目前没有发现“6.6 绑定的内核模块”被 `/data/adb/modules` 带入 6.18。仍有 Zygisk/LSPosed/PIF 等用户态模块会在内置 KernelSU 恢复后生效，需在 6.18 首次启动后继续观察，但没有 `.ko`/insmod 层面的 vermagic 风险。

## 3. 原厂 6.6 电源/输入基线（用于 v18 补模块）

### 3.1 power_supply 节点与驱动

- `battery` → `.../soc:mca_business_battery/power_supply/battery`，驱动 `business_battery`；实测 `present=1`、`status=Charging`、`capacity=89`、`voltage_now=4267000`、`current_now=-241000`。
- `usb` / `wireless` → `.../soc:mca_business_charger/power_supply/*`，驱动 `business_charger`。
- `ucsi-source-psy-soc:qcom,pmic_glink:qcom,ucsi1` → 驱动 `ucsi_glink`。
- 原厂 `/proc/modules` 共 606 行；已加载 `qcom_pon`、`pmic_pon_log`、`pm8941_pwrkey`、`qti_pmic_glink`、`ucsi_qti_glink`、大量 `mca_*`、`bq27z561`、`sc8581_sy6541` 等。
- 原始输出：`out_phase2_boot/phase2c_v18_readiness/stock_power_baseline.txt`。

### 3.2 DTS 关键点

- `qcom,pmic_glink/qcom,battery_charger`：`compatible = "qcom,battery-charger"`，但 **`status = "disabled"`**。
- `mca_business_battery`（`compatible = "mca,business_battery"`）和 `mca_business_charger`（`compatible = "mca,business_charger"`）都是 `status = "ok"`，原厂实际电池节点由它们提供。
- 6.18 树里 `soc-repo/drivers/power/supply/mca/modules.bzl` 明确：`MCA is dropped for Phase 1-3 per user decision`，`register_modules` 是空实现（no-op）。6.18 没有可构建的 MCA 电池驱动。
- `pon_hlos@1300` 的 `compatible = "qcom,pm8998-pon"`；`qcom-pon.c` 的 match 表包含它，且 probe 末尾调用 `devm_of_platform_populate()`，由它创建子设备 `pwrkey`、`resin`、`pwrkey-bark`、`pwrkey-resin-bark`。

### 3.3 原厂 6.6 输入设备（`/proc/bus/input/devices`，事件号会随枚举变化）

- event0 `gpio-keys`；event1 `uinput-xiaomi`；event2 `pmic_pwrkey`；event3 `pmic_resin`；event4 `pmic_pwrkey_bark`；event5 `pmic_pwrkey_resin_bark`；event6 `qcom-hv-haptics`；event7 `goodix_ts`；event8 蓝牙鼠标。
- `goodix_ts` 是正常触摸输入设备（ABS_MT_*、BTN_TOUCH 等）；原厂它恰好在 event7。
- 原始输出：`out_phase2_boot/phase2c_v18_readiness/stock_input_devices.txt`。

## 4. 对 v17 推断的三处校正/补强

1. **电源键根因与 `qcom-pon` 吻合。** v17 有 `pm8941_pwrkey`、`pmic_pon_log`，却没有 `qcom-pon`，也没有 `reboot-mode`（`qcom-pon` 的依赖）。v17 未出现 `pmic_pwrkey` 等输入设备；6.18 源里正是 `qcom-pon` 调用 `devm_of_platform_populate()` 创建这些子设备。v18 需要**同时**补 `qcom-pon.ko` 和 `reboot-mode.ko`，顺序为 `reboot-mode` → `qcom-pon`。
2. **“goodix_core 未注册触摸设备”与日志冲突。** `out_phase2_boot/phase2c_v17_capture/live_adb/v17_logcat.txt:9190`：`TouchMonitorThread ... get /dev/input/event1 name=goodix_ts`。v17 只有 2 个 event，是因为缺少 pmic_pwrkey/haptics 等设备，而不是 touch 没注册。v18 不应盲改 `goodix_core.ko` 或触摸 DTB；静态审计后若有真机 dmesg 再定位“已注册但不上报”的可能性。
3. **`qti_battery_charger` 不是“缺模块就自动工作”。** 它在 6.18 sun_perf 配置中为 `=m`，但原厂对应 DT 节点是 `disabled`；且原厂 6.6 并未加载该驱动（没有 `qti_battery_charger`，用的是 MCA）。必须在获得批准后只做最小 DT 变更（见 v18 任务书），否则 insmod 后不会 probe。其依赖闭包（`qti_pmic_glink`、`panel_event_notifier`、`pdr_interface`、`qmi_helpers`、`rproc_qcom_common`、`qcom_smd`、`qcom_glink*`、`qcom_scm`、`gh_*`、`mem_buf_dev`、`secure_buffer` 等 21 个）在 v17 已全部加载。

## 5. KernelSU GKI 事实核对

- 原厂 userspace 版本 `3.3.1` 对应官方 `tiann/KernelSU` **tag `v3.3.1`**、commit `0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d`；已浅克隆到 `/home/kokomi/kernel_work/KernelSU-v3.3.1-src` 供审计。
- 官方安装文档自 v3.0 起不再提供预制 GKI boot 镜像；v3.3.1 只发布 LKM 资产。因此“内置 GKI”要通过 KernelSU 内核源码编进 6.18 `Image`（`CONFIG_KSU=y`），不是下载现成 GKI boot.img。
- 6.18 生成配置中 `CONFIG_KPROBES=y`、`CONFIG_KPROBE_EVENTS=y`、`CONFIG_EXT4_FS=y`，满足 `Kconfig` 的 `depends on KPROBES && EXT4_FS`。`soc-repo/configs/sun_perf.bzl` 需要新增 `CONFIG_KSU: y`。
- 原厂 `init_boot_b.img` 的 `init` 是 ksuinit 包装器。其 `has_kernelsu()` 会先探测 KernelSU supercall；若已存在则打印 `KernelSU may be already loaded in kernel, skip!` 并跳过 6.6 `kernelsu.ko` 的加载，随后 `exec /init.real`。因此不改 `init_boot_b` 的方案可行。

## 6. 需要用户批准的决策

**是否允许 v18 的 DTB 副本仅把 `qcom,battery_charger` 节点的 `status` 从 `disabled` 改成 `okay`？** 不改该节点则 `qti_battery_charger.ko` 不会 probe，电量/USB 供电问题无法由该驱动解决。该改动不改显示节点/时序，但不再是“逐字节原厂 DTB”；在未获批准前，它只能作为标有 `REQUIRES_USER_APPROVAL` 的候选，不得作为可刷镜像。
