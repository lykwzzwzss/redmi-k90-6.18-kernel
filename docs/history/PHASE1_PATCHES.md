# K90 Phase 1 编译适配与专项核查记录

- 日期：2026-12-15
- 工作目录：`/home/kokomi/projects/k90kernel`
- AOSP 6.18 源码树：`/home/kokomi/kernel_work/android17-6.18`
- 6.11 vendor overlay 来源：`/home/kokomi/kernel_work/kernel-byron-w`（复制到 `android17-6.18/soc-repo` 后适配）
- 当前状态：**99 个 `sun_perf` first-stage A 目标已全部构建成功**；尚未打包最终镜像、未连接设备、未执行任何 fastboot/刷机。

## 1. 构建命令与结果

全程遵守低内存约束：

```bash
cd /home/kokomi/kernel_work/android17-6.18
./tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  $(cat /home/kokomi/projects/k90kernel/audit/data/phase1_sun_targets.txt)
```

结果：`BUILD_RC=0`，99 个目标全部成功；最终日志归档在 `audit/data/phase1_sun_build.log`。逐目标结果与产物见 `audit/data/phase1_sun_build.tsv`，目标标签见 `audit/data/phase1_sun_targets.txt`。

其他已完成构建：

```bash
# first-stage C 类 5 个桩 + plat_common 过渡桩
./tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 //k90/stubs:k90_stubs

# 单独验证 6.11->6.18 DDK 链路
./tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  //soc-repo:sun_perf/drivers/xiaomi/boottime
```

注意：`soc-repo/device.bazelrc` 会设置 `startup --host_jvm_args=-XX:MaxRAMPercentage=80.0`，**不要直接加载该 bazelrc**；本轮改用显式 `--host_jvm_args=-Xmx2g` 并通过命令行传 `allow_ddk_unsafe_headers`/`user_ddk_unsafe_headers`。

## 2. soc-repo 接入与 Kleaf 适配

- `soc-repo/BUILD.bazel` 增加 `load("@rules_shell//shell:sh_binary.bzl", "sh_binary")`。
- 新增 `build/BUILD.bazel` 导出 `msm_kernel_extensions.bzl`；浅克隆 `build/bazel_common_rules`，并将其 `dist/dist.bzl` 的 `native.py_binary` 改为 `@rules_python//python:defs.bzl` 的 `py_binary`（Bazel 8.7.0 无 `native.py_binary`）。
- 工作区根创建 `qcom/opensource/devicetree/BUILD.bazel` 与 `qcom/platform_map.bzl`，`get_dtb_list`/`get_dtbo_list` 返回空，仅用于模块编译；**不是最终 DTB/DTBO 来源**。
- `soc-repo/drivers/power/supply/mca`、`soc-repo/drivers/misc/hwid` 改为空注册 + 空 Kconfig（MCA 已放弃；`hwid` 用空桩）。新增 `soc-repo/drivers/misc/hwid/hwid.h` 声明 9 个 `hwid` 导出函数。
- `common/bazel/modules.bzl` 增加 `get_gki_modules_superset`；`soc-repo/kleaf-scripts/consolidate.bzl` 改用该 superset，避免把 `select` 当 list 迭代。
- `soc-repo/kleaf-scripts/android_build.bzl` 在 `define_modules(...)` 后提前 return，跳过 6.11 image/DTB 规则（6.18 Kleaf 已删除 `gki_ramdisk_prebuilt_binary`、`dtbo_image.kernel_build` 等）。**这是 Phase 1 module-only 临时方案**；后续打包 boot/vendor_boot/vendor_dlkm 需要恢复并适配。
- `soc-repo/configs/sun_perf.bzl` 调整：`CONFIG_MI_BOOT_TIME=m`、`CONFIG_MI_UBT=m`、`CONFIG_PRINTK_ENHANCE=m`；`CONFIG_ZRAM=n`、`CONFIG_ZSMALLOC=n`（用 GKI dist 版本，避免 6.11 zsmalloc 依赖已移除的 `<linux/zpool.h>`）；`CONFIG_SCHED_WALT_MIDPOINT=n`。
- Kconfig 修补：`mm/dynamic_readahead/Kconfig`、`drivers/xiaomi/mi_kernel_monitor/Kconfig` 补末尾换行；`drivers/thermal/qcom/Kconfig` 的 `QCOM_LMH` 依赖与 common 6.18 对齐；`drivers/soc/qcom/Kconfig` 删除 watchdog `range` 冲突并补 `endmenu`。
- `soc-repo/kleaf-scripts/modules_register.bzl` 的每个 `ddk_module` `copts` 追加 `-Wno-missing-prototypes`（6.18 默认 `-Werror,-Wmissing-prototypes`，vendor 代码未补原型）。
- 内核内部头访问：`includes` 不能用 `..`，`copts -I$(ROOT_DIR)` 会被单引号阻止展开；采用 `--//build/kernel/kleaf:allow_ddk_unsafe_headers --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group`。

## 3. 6.18 API 兼容补丁（关键项）

- `platform_driver.remove_new` → `.remove`（vendor 源码残留均替换）；`MODULE_IMPORT_NS(DMA_BUF)` 等旧裸参数 → 字符串字面量，dma-buf heap 增加 `MODULE_IMPORT_NS("DMA_BUF_HEAP")`。
- `nth_page(page, n)` → `(page) + (n)`；`del_timer_sync` → `timer_delete_sync`；`from_timer` → `timer_container_of`。
- `PIN_CONFIG_OUTPUT` → `PIN_CONFIG_LEVEL`；`msm_gpio_set` 返回 `int`。
- `blk_crypto_key.raw` → `bytes`；`BLK_CRYPTO_KEY_TYPE_STANDARD` → `RAW`；UFS/ICE 字段做对应调整。
- `minidump_log.c` 的 `nr_running` 调试统计改用 `h_nr_runnable`（近似语义）；IOMMU 页分配改用 `alloc_pages(gfp | __GFP_ZERO, 0)` / `__free_pages(page, 0)`。
- `qcom-pdc` 的 `IRQCHIP_MATCH` 初始化回调签名改为 `(struct platform_device *, struct device_node *)`；`slimbus/core.c` 的 `device_find_child` 回调第二参数改为 `const void *`。
- `arm-smmu` 删除 6.18 已移除的 `iommu_ops.pgsize_bitmap` 全局赋值和 `.pgsize_bitmap` 字段；删除 `.enable_nesting` 和 `arm_smmu_enable_nesting()`（Phase 1 nested 降级）；`iommu_fwspec_free(dev)` 不再导出，probe 错误路径暂不调用（小泄漏）。
- `walt` 适配：`h_nr_running` → `h_nr_runnable`；`pick_task(rq)` → `pick_task(rq, rf)`；`bndrtrans->need_reply` → `!bndrtrans->is_async`；`android_vh_binder_restore_priority` hook 改用 `current`；`set_next_entity` 声明补 `bool first`。
- UFS：`ufs-qcom-trace.h` 增加 `#include "drivers/ufs/core/ufs_trace_types.h"`；生成枚举头改用 6.18 common 定义。
- SDHCI：`sdhci_alloc_host()` 在 6.18 已改为 devm 托管，`sdhci_pltfm_free()` 被移除；`sdhci-msm.c` probe 错误路径与 remove 路径中的两处 `sdhci_pltfm_free(pdev)` 已删除（remove 路径已有 `sdhci_remove_host()`，不重复调用）。

## 4. UFS 专项适配

- 6.18 `struct ufs_hba` 已删除 `res[]`/`enum ufshcd_res`；在 vendor `soc-repo/drivers/ufs/host/ufs-qcom.h` 本地重建 `enum ufshcd_res`（`RES_UFS`、`RES_MCQ`、`RES_MCQ_SQD`、`RES_MCQ_SQIS`、`RES_MCQ_CQD`、`RES_MCQ_CQIS`、`RES_MCQ_VS`、`RES_MAX`）与 `struct ufshcd_res_info { const char *name; struct resource *resource; void __iomem *base; }`。
- 将资源数组放入 vendor 私有 `struct ufs_qcom_host`（`res[RES_MAX]`），`ufs-qcom.c` 中 `hba->res[...]` 改为 `host->res[...]`；相关函数补 `host = ufshcd_get_variant(hba)`。
- `msi_lock_descs()`/`msi_unlock_descs()` 改为 6.18 导出的 `__msi_lock_descs()`/`__msi_unlock_descs()`。
- 删除 `ufs_stats.last_intr_ts`/`last_intr_status` 的调试打印（6.18 `struct ufs_stats` 无这些字段）；`UFS_DEVICE_QUIRK_DELAY_AFTER_LPM` 映射为 `UFS_DEVICE_QUIRK_DELAY_BEFORE_LPM`（6.18 无 AFTER 实现，记录为行为降级）。
- 6.18 `ufs_hba_variant_ops.pwr_change_notify` 改为 3 参数；新增 `ufs_qcom_negotiate_pwr_mode()` 包装 vendor `ufs_qcom_get_pwr_dev_param()`，并在 variant ops 设置 `.negotiate_pwr_mode`；原 PRE_CHANGE 内重复协商移除。
- 6.18 删除 `ufs_hba_variant_ops.program_key`；删除该字段，保留 `ufshcd-crypto-qti.c` 的 `UFSHCD_QUIRK_CUSTOM_CRYPTO_PROFILE`/`blk_crypto_profile.ll_ops` 路径；旧 `ufs_qcom_ice_program_key()` 标为 `__maybe_unused`。
- `PA_HIBER8TIME`：删除 vendor `ufs-qcom.h` 的重复 bit 15 定义，统一使用 common 6.18 的 bit 12；移除 vendor `apply_dev_quirks` 中重复的 `ufs_qcom_override_pa_h8time()` 调用，只保留 common `ufshcd_quirk_override_pa_h8time()` 的 +100us 处理。
- UFS trace 枚举头错误已修复，完整错误链已清空；99 目标在最终修改后再次构建成功。

## 5. `sched_walt` 核查结论

- `sched-walt.ko` 已成功构建，672 个导出符号。`walt_module_init` 只做 `BUILD_BUG_ON`、注册 `android_vh_update_topology_flags_workfn`、按 `topology_update_done` 调度初始化 work、注册 cycle counter 驱动；该路径不调用 hook 提供的函数指针或数据。
- `walt_disabled` 初始为 `true`，直到 `walt_init` 的 stop-machine 处理末尾才置 `false`；导出辅助函数与抽样 hook 回调有守卫。common 6.18 会调用 `trace_android_vh_update_topology_flags_workfn` 和 `trace_android_vh_scheduler_tick`；所需的 hook tracepoint 在链接阶段均可解析。**静态检查未发现 `module_init` 因缺少 hooks 导致空指针 Panic 的路径。**
- 精确符号依赖（`sched-walt.ko` 导出 ∩ 99 个产物未定义符号）：
  - `cpucp_fast` → `sched_walt_oscillate`
  - `thermal_pause` → `walt_pause_cpus`、`walt_resume_cpus`
  - `ufs-qcom` → `sched_set_boost`、`walt_set_enforce_high_irq_cpus`、`walt_unset_enforce_high_irq_cpus`
- 结论：**不能直接从 first-stage 删除 `sched-walt`**，否则上述 3 个模块会因未知符号加载失败；UFS 的 WALT/boost 调用均位于 `#if IS_ENABLED(CONFIG_SCHED_WALT)` 内，返回值未使用，属于可选 IRQ 亲和性提示。Phase 1 建议保留 `sched-walt`；若要“首启不启用 WALT”，需要再做一个导出这 6 个符号的空桩模块并重新验证 second-stage 依赖，本轮尚未切换该方案。6.18 common 不含 WALT 调度器实现，WALT 实际运行时效果仍需上机验证。

## 6. DTB / DTBO 口径
- Phase 1 打包首次测试镜像时，**直接复用原厂 `dtb` 与 `dtbo_b.img`**，不得使用编译 stub DTB：
  - 原厂 `dtb`：`k90_annibale_dump/images/vendor_boot_b.img` 内；
  - 原厂 `dtbo`：`k90_annibale_dump/images/dtbo_b.img`；
  - 本地参考：`/home/kokomi/projects/k90kernel/devicetree/`；线上参考：MiCode `kernel_devicetree` 的 `annibale-w-oss` 分支。
- 当前 `~/kernel_work/android17-6.18/qcom/opensource/devicetree/` 与 `soc-repo/arch/arm64/boot/dts/vendor` 仅为编译用空 stub，`get_dtb_list`/`get_dtbo_list` 为 `[]`；不得让它进入最终 boot/vendor_boot/dtbo 镜像。
- 本轮尚未打包 boot.img/vendor_boot.img/vbmeta_b，也未生成一键救砖脚本；用户审查后再决定上机。

## 7. 统计与未完成项

- first-stage A 共 120 个：`sun_perf` 真实目标 **99 个，99/99 成功**；未覆盖 21 个，详见 `audit/data/phase1_missing_a.tsv`：
  - 14 个 `tuna`/`kera`/`niobe` SoC 变体：拟从 sun 加载清单排除；
  - 2 个 GKI 模块：`zram`、`zsmalloc`，可复用 6.18 GKI dist；
  - 5 个 6.18 无目标/待评估项：`sched_penalty`、`ntsync`、`qcom_cpufreq_hw`、`lz4asm`、`binder_gki`。
- second-stage A（373 个）尚未在本轮编译；first-stage 加载清单、`modules.dep/alias/softdep`、vendor_boot 重打包、AVB 签名/关闭、救砖脚本均未完成。
- 未连接设备、未执行 fastboot/刷机、未做上机启动验证。

## 8. 参考产物

- 审计与环境报告：`AUDIT_AND_ENV_REPORT.md`
- 99 目标统计：`audit/data/phase1_sun_build.tsv`
- 99 目标标签：`audit/data/phase1_sun_targets.txt`
- 21 个未覆盖 A 模块：`audit/data/phase1_missing_a.tsv`
- 最终构建日志：`audit/data/phase1_sun_build.log`
- 既有审计交付：`audit/1_opensource_or_replaceable.md`、`2_safe_to_drop.md`、`3_stub_only.md`、`4_need_decompile.md`、`audit/to_decompile/`
