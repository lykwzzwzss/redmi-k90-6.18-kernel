# PHASE 1 BOOT READY — REDMI K90 (annibale) 6.18 GKI 过渡启动包

- 日期：2026-12-15
- 项目目录：`/home/kokomi/projects/k90kernel`
- 输出目录：`/home/kokomi/projects/k90kernel/out_phase1_boot`
- 状态：**实机 6.18.39 已由用户验证进入 PID 1 /init.real，并通过 minidump 的 last_kmsg 定位到 UFS 挂载唯一阻断：`15000000.apps-smmu Failed to register iommu`。本轮（离线）完成 arm-smmu `pgsize_bitmap` 修复、`arm_smmu.ko` 重编、112 模块闭环重跑，并按实机验证通过的标准格式重打 boot/vendor_boot AVB 镜像。本轮未连接设备、未执行 fastboot、未刷机、未执行 `flash_phase1_b.sh` / `rollback_stock_b.sh`。等待用户上机验证 UFS 挂载和 ADB。**
- 目标槽位：`_b`

## 1. 结论摘要

1. 实机已确认 6.18.39 可启动到 PID 1 /init.real；UFS 挂载唯一阻断是 `15000000.apps-smmu` 注册失败。根因是 6.18 iommu core 在 `->attach_dev()` 之前就需要 `domain->pgsize_bitmap`，而 vendor 5.15/6.6 代码只在 attach 时才设置，导致该域 page size bitmap 为 0。
2. 已按 6.18 主线在 `arm_smmu_domain_alloc_paging()` 中补充 `domain->pgsize_bitmap` 初始化：优先取 `cfg->smmu->pgsize_bitmap`，否则回落 `SZ_4K | SZ_2M | SZ_1G`。`arm_smmu.ko` 已增量重编，`BUILD_RC=0`。
3. 新 `arm_smmu.ko` 已进入最终 112 模块集合并完成全量闭环：`UNRESOLVED=0`、`CRC_MISMATCH=0`、`BAD_VERMAGIC=0`、`UNDEF_NO_VERSION=0`、`DUPLICATE_EXPORTS=0`、`MISSING_GKI_MODULES=0`。
4. 实机验证过的 AVB 格式已固化进打包脚本：`boot` / `vendor_boot` 均输出 96MiB（`100663296` 字节）、`Algorithm=NONE`、sha256 的 AVB footer，并带原厂 build props；**原厂 `vbmeta_b` / `vbmeta_system_b` 保持不改写、不刷写**。
5. 新产物 `boot_618_avb.img`、`vendor_boot_618_avb.img` 已生成，通过 avbtool `verify_image` 与独立解包复验，`FINAL_VERIFY=PASS`。
6. 本轮未连接设备、未执行 fastboot/刷机，也未执行两个设备操作脚本。

## 1.1 本轮增量修复：arm-smmu pgsize_bitmap

- 修改文件：`/home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/iommu/arm/arm-smmu/arm-smmu.c`
- 修改位置：`arm_smmu_domain_alloc_paging()`，在 `kzalloc` 和锁初始化之后、返回前：

```c
cfg = dev ? dev_iommu_priv_get(dev) : NULL;
if (cfg && cfg->smmu)
	smmu_domain->domain.pgsize_bitmap = cfg->smmu->pgsize_bitmap;
else
	smmu_domain->domain.pgsize_bitmap = SZ_4K | SZ_2M | SZ_1G;
```

- `dev == NULL` 时不会调用 `dev_iommu_priv_get()`；`cfg` 或 `cfg->smmu` 为空时走兜底值，避免再次得到 0。
- 实际 Bazel 目标为 `//soc-repo:sun_perf/drivers/iommu/arm/arm-smmu/arm_smmu`（目录名 `arm-smmu`，目标/产物名 `arm_smmu`）。
- 重编命令（严格使用指定 Bazel 参数）：

```bash
./tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //soc-repo:sun_perf/drivers/iommu/arm/arm-smmu/arm_smmu
```

- 结果：`INFO: Build completed successfully`，`BUILD_RC=0`；日志 `out_phase1_boot/evidence/build/arm_smmu_build_taskA.log`。
- 新 `arm_smmu.ko` SHA256：`80a75664065201ed2985821c877b014c371860473dd2bc7859c0120fc3cc790f`。
- 最终 `boot_618_avb.img` 解包后 `arm_smmu.ko` 与该 Bazel 产物逐字节相同；独立复验输出 `arm_smmu_ko_sha256=80a75664065201ed2985821c877b014c371860473dd2bc7859c0120fc3cc790f`。

本轮未改动其他内核源码。

## 2. 最终模块集合与计数

| 类别 | 数量 | 说明 |
|---|---:|---|
| sun_perf 目标总数 | 104 | 上一轮 99 个 + 补齐 5 个 |
| sun_perf 实际入包 | 103 | 剔除真实 `sched-walt.ko` |
| C/plat_common 桩 | 6 | `hwid.ko`、`miev.ko`、`perf_actuator.ko`、`rtg.ko`、`ipclite.ko`、`plat_common.ko` |
| WALT 过渡桩 | 1 | `sched_walt_stub.ko` |
| GKI 模块 | 2 | `zram.ko`、`zsmalloc.ko`（来自 6.18 GKI dist） |
| **合计** | **112** | 112 `.ko` + 6 个 `modules.*` + `first_stage_ramdisk/fstab.qcom` = 119 个普通文件 |

### 2.1 之前补齐的 5 个 sun_perf 目标

| 目标 | 产物 | 补齐的符号/作用 |
|---|---|---|
| `//soc-repo:sun_perf/drivers/interconnect/icc-clk` | `icc-clk.ko` | `devm_icc_clk_register`，给 `clk-qcom.ko` |
| `//soc-repo:sun_perf/drivers/firmware/qcom/qcom_tzmem` | `qcom_tzmem.ko` | `qcom_tzmem_*`，给 `qcom-scm.ko` |
| `//soc-repo:sun_perf/drivers/dma-buf/heaps/deferred-free-helper` | `deferred-free-helper.ko` | `deferred_free`，给 `qcom_dma_heaps.ko` |
| `//soc-repo:sun_perf/drivers/virt/gunyah/gh_mem_notifier` | `gh_mem_notifier.ko` | `gh_mem_notifier_register`，给 `mem_buf_dev.ko` |
| `//soc-repo:sun_perf/drivers/cpufreq/qcom-cpufreq-hw` | `qcom-cpufreq-hw.ko` | 新增 6.18 CPUfreq HW 驱动入口 |

配置保持：`soc-repo/configs/sun_perf.bzl` 中 `CONFIG_ARM_QCOM_CPUFREQ_HW=m`；`CONFIG_ARM_QCOM_CPUFREQ_NVMEM` 为 `n`。

`qcom-cpufreq-hw.c` 的 6.18 适配（上一轮完成）：删除 `policy_has_boost_freq()` / `cpufreq_enable_boost_support()` 显式 enable 块；删除自定义 `qcom_cpufreq_hw_attr` 表和 `.attr`；增加 `.set_boost = cpufreq_boost_set_sw`，保留 `.boost_enabled = true`。

### 2.2 WALT 桩替换与 CRC

真实 `sched-walt.ko` 已归档到 `out_phase1_boot/archive/sched-walt.ko`，**不进入 vendor_boot ramdisk，不列入 `modules.load`**。

| 符号 | 真实 `sched-walt` CRC | `sched_walt_stub` CRC | 结果 |
|---|---:|---:|---|
| `sched_walt_oscillate` | `0xfa585d9f` | `0xfa585d9f` | MATCH |
| `walt_pause_cpus` | `0xed372be7` | `0xed372be7` | MATCH |
| `walt_resume_cpus` | `0xed372be7` | `0xed372be7` | MATCH |
| `sched_set_boost` | `0x51330f0e` | `0x51330f0e` | MATCH |
| `walt_set_enforce_high_irq_cpus` | `0x6fac3e23` | `0x6fac3e23` | MATCH |
| `walt_unset_enforce_high_irq_cpus` | `0x51711841` | `0x51711841` | MATCH |

证据：`out_phase1_boot/evidence/walt_crc_check.txt`。

关键处理：6.18 使用 `gendwarfksyms`；定义在 `.c` 文件中的枚举会被视为私有定义，导致 `walt_pause_cpus` / `walt_resume_cpus` CRC 与真实模块不一致。已将 `enum pause_client` 和 6 个原型移到头文件 `k90/stubs/sched_walt_stub.h`，重新构建后 CRC 全部对齐。

`cpucp_fast.ko`、`thermal_pause.ko`、`ufs-qcom.ko` 的 `.modinfo` 中仍带有旧的 `depends=sched-walt` 元数据；`modules.dep` 已按符号解析改为依赖 `sched_walt_stub.ko`，因此不影响实际加载。

## 3. 构建证据

- 本轮 `arm_smmu` 重编日志：`out_phase1_boot/evidence/build/arm_smmu_build_taskA.log`，末尾 `BUILD_RC=0`；参数见 `1.1`。
- 上一轮 5 个新增目标 + WALT 桩构建日志：`out_phase1_boot/evidence/build/new_targets_and_walt_stub.log`。
- 上一轮 99 个目标沿用其成功产物（`audit/data/phase1_sun_build.tsv`、`audit/data/phase1_sun_build.log`），没有重新编译；复制件在 `out_phase1_boot/evidence/build/sun_perf_99_previous.log`。
- 本轮实际重编的是 `arm_smmu.ko`；全量 112 个模块（含新 `arm_smmu.ko`）重新做过符号、CRC、vermagic 闭环与最终逐模块 SHA256 对照。

## 4. 全量符号闭环（硬门禁）

扫描结果（`out_phase1_boot/evidence/summary.json`）：

- 模块总数：112
- `UNRESOLVED=0`：`out_phase1_boot/evidence/unresolved_symbols.txt` 仅含 `# UNRESOLVED=0`
- `CRC_MISMATCH=0`：`out_phase1_boot/evidence/crc_mismatches.txt` 为 `# none`
- `UNDEF_NO_VERSION=0`：`out_phase1_boot/evidence/undef_without_version.txt` 为 `# none`
- `MISSING_GKI_MODULES=0`：`out_phase1_boot/evidence/missing_gki_modules.txt` 为空
- `DUPLICATE_EXPORTS=0`：`out_phase1_boot/evidence/duplicate_exports.txt` 为 `# none`
- `BAD_VERMAGIC=0`：所有 112 个模块 vermagic 完全一致，值为
  `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`

扫描口径说明：
- 对照 `common/kernel_aarch64/Module.symvers`（10401 行）。其中 9871 行为 `vmlinux` 内置导出，530 行为 38 个 GKI 模块导出。
- 只有 module 字段为 `vmlinux` 的符号被视为始终可用；GKI 模块导出的符号必须把对应 `.ko` 纳入最终集合后才计入。
- 最终集合纳入 `zsmalloc.ko`、`zram.ko` 后没有额外 GKI 模块缺口；`zram.ko` 正确依赖 `zsmalloc.ko`。
- 每个模块的 `__versions` 条目均检查了 provider CRC；所有 `__crc_*` 与 `Module.symvers` 一致。
- 独立最终复验对 `final_modules.tsv` 的 112 行逐项比对：ramdisk 内模块 SHA256 与闭环清单一致，且与当前 execroot Bazel 产物一致（`module_sha256_checked=112`）。

清单一致性：`out_phase1_boot/evidence/manifest_validation.txt` 为 `MANIFEST_VALIDATION=PASS`，`errors=0`。

- `modules.load`：112 行，拓扑依赖顺序；
- `modules.dep`：112 行；
- `modules.alias`：411 条 alias + 1 行注释；
- `modules.softdep`：5 条 softdep + 1 行注释；
- `modules.load.recovery`：与 `modules.load` 相同（112 行）；
- `modules.blocklist`：保留原厂 stock 文件。
- 关键顺序：`sched_walt_stub.ko` 第 58 行；`cpucp_fast.ko` 第 59 行；`thermal_pause.ko` 第 107 行；`ufs-qcom.ko` 第 109 行；`zsmalloc.ko` 第 111 行；`zram.ko` 第 112 行。
- 最终清单副本在 `out_phase1_boot/evidence/manifests/`（每次打包自动刷新并生成 `sha256.txt`）。

## 5. 镜像打包结果

| 文件 | 大小 (bytes) | SHA256 | 说明 |
|---|---:|---|---|
| `out_phase1_boot/boot_618.img` | 43,945,984 | `e8b5edff3dcc2e9a8175f16f6c5e9e75d6d7aa4080f2586bd399ddd8e8626052` | mkbootimg 原始 payload；kernel 43,940,352 字节；ramdisk 0；cmdline 空 |
| `out_phase1_boot/vendor_boot_618.img` | 6,324,224 | `da4dd593080a9f777ba0abec5d06e8040a60d92a2de297ecb13b2342e4e2fa24` | 原始 vendor_boot payload；原厂真实 DTB；vendor ramdisk 2,192,210 字节；bootconfig 235 字节 |
| `out_phase1_boot/boot_618_avb.img` | 100,663,296 | `72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de` | **可刷写产物**；96MiB AVB footer，`Algorithm=NONE`，sha256，原厂 boot props |
| `out_phase1_boot/vendor_boot_618_avb.img` | 100,663,296 | `2ef4c6f6621569eafe898709e00f4ebc730ec3f9905650e00f6b48777e1747af` | **可刷写产物**；96MiB AVB footer，`Algorithm=NONE`，sha256，原厂 vendor_boot prop |

6.18 GKI Image：`/home/kokomi/kernel_work/dist_android17_618/Image`，43,940,352 字节。

说明：
- `boot_618.img` / `vendor_boot_618.img` 保留为未加 footer 的 payload；最终刷机使用两个 `*_avb.img`。
- AVB 镜像的 payload 前缀与对应原始 payload 逐字节一致（`avb_payload_prefix_cmp=PASS`），footer 的 sha256 hash 经 avbtool 校验通过。
- `vendor_boot` 的 SHA256 和 vendor ramdisk 字节数会随 `cpio` 时间戳在重新打包时变化；此外 avbtool 默认使用随机 salt，两个 `*_avb.img` 的 SHA256 每次重打包也会变化。这些变化不影响模块/清单/DTB/bootconfig 内容与校验结果；本表是本次最终打包结果。
- 旧版 `vbmeta_disabled.img` / `vbmeta_system_disabled.img` 仍保留在目录中，但已不再由打包脚本生成，也不再被刷机脚本引用。

### 5.1 vendor_boot 头部/内容校验

| 字段 | 原厂 `vendor_boot_b.img` | 新 `vendor_boot_618_avb.img` |
|---|---:|---:|
| header_version | 4 | 4 |
| pagesize | 0x1000 | 0x1000 |
| kernel load address | 0x8000 | 0x8000 |
| ramdisk load address | 0x01000000 | 0x01000000 |
| tags load address | 0x100 | 0x100 |
| dtb address | 0x1f00000 | 0x1f00000 |
| dtb size | 4,113,008 | 4,113,008 |
| header size | 2128 | 2128 |
| ramdisk table size / type | 108 / 0x1 | 108 / 0x1 |
| vendor ramdisk size | 36,265,947 | 2,192,210 |
| bootconfig size | 204 | 235 |
| vendor_cmdline | 原厂完整字符串 | 与左列相同 |

- 原厂 DTB SHA256：`1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924`
- 新镜像内 DTB SHA256：`1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924`（`dtb_cmp=PASS`）
- 非模块文件只有 `first_stage_ramdisk/fstab.qcom`，与原厂一致（`fstab_cmp=PASS`）。
- 证据：`out_phase1_boot/evidence/header_fields_compare.txt`、`dtb_sha256.txt`、`disk_validation.txt`、`vendor_boot_618_unpack.txt`。

### 5.2 bootconfig diff

```diff
--- stock bootconfig
+++ new bootconfig
@@ -4,3 +4,4 @@
 androidboot.load_modules_parallel=true
 androidboot.hypervisor.protected_vm.supported=true
 androidboot.vendor.qspa=true
+androidboot.selinux=permissive
```

完整副本：`out_phase1_boot/evidence/bootconfig_stock.txt`、`bootconfig_618.txt`、`bootconfig.diff`。

### 5.3 vendor_boot ramdisk 与最终复验

- 从最终 `boot_618_avb.img` / `vendor_boot_618_avb.img` 独立解包复验：`FINAL_VERIFY=PASS`，记录在 `out_phase1_boot/evidence/final_verification.txt`。
- `.ko` 数量 112；`modules.*` 数量 6；总普通文件 119。
- 真实 `sched-walt.ko` 不在 ramdisk；`sched_walt_stub.ko` 在 ramdisk 且 `modules.load` 第 58 行。
- 最终镜像内 `arm_smmu.ko` SHA256 为 `80a75664065201ed2985821c877b014c371860473dd2bc7859c0120fc3cc790f`，与当前 Bazel 产物一致。
- 证据：`out_phase1_boot/evidence/disk_validation.txt`、`new_ramdisk_filelist.txt`、`final_verification.txt`。

## 6. 实机验证的 AVB footer 格式（已固化）

实机验证确认的 K90 ABL 放行标准格式：

- 原厂 `vbmeta_b` / `vbmeta_system_b` 保持未修改，打包和刷机流程均不改写、不刷写它们。
- `boot_618_avb.img`：`partition_name=boot`，分区大小 96MiB（`100663296` 字节），`Algorithm=NONE`，`sha256`，并保留原厂 props：
  - `com.android.build.boot.os_version:15`
  - `com.android.build.boot.fingerprint:Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`
  - `com.android.build.boot.security_patch:2026-11-01`
- `vendor_boot_618_avb.img`：`partition_name=vendor_boot`，分区大小 96MiB，`Algorithm=NONE`，`sha256`，并保留原厂 prop：
  - `com.android.build.vendor_boot.fingerprint:Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`

该格式由 `out_phase1_boot/scripts/package_phase1_boot.sh` 第 7 步通过 `avbtool add_hash_footer` 永久固化；每次打包都会重新生成并校验：

- `Image size: 100663296 bytes`、`Algorithm: NONE`、`Hash Algorithm: sha256`、`Authentication Block: 0 bytes`；
- `boot` / `vendor_boot` 分区名及全部 props 均经 `grep` 精确断言；
- `avbtool verify_image` 同时验证 footer 和 sha256 hash；由于 avbtool 按 `<partition_name>.img` 查找 hash 描述符对象，验证时使用名为 `boot.img` / `vendor_boot.img` 的副本，退出码为 0；
- 证据：`out_phase1_boot/evidence/boot_618_avb.info.txt`、`vendor_boot_618_avb.info.txt`、`boot_618_avb.verify.txt`、`vendor_boot_618_avb.verify.txt`。

## 7. 仅供审阅的刷机/回滚脚本

| 脚本 | 权限 | 说明 |
|---|---|---|
| `out_phase1_boot/flash_phase1_b.sh` | 755 | 两步：先从 bootloader 进入 fastbootd，刷 `vendor_b`（`rom/out_bringup/vendor_bringup.img`）和 `system_b`（`rom/out_bringup/system_bringup.img`）；再回 bootloader 刷 `boot_b`（`boot_618_avb.img`）和 `vendor_boot_b`（`vendor_boot_618_avb.img`）。**全程不刷 vbmeta_b / vbmeta_system_b。** |
| `out_phase1_boot/rollback_stock_b.sh` | 755 | 强制检查 slot b；bootloader 刷回原厂 `boot_b`/`vendor_boot_b`/`vbmeta_b`/`vbmeta_system_b`；再进 fastbootd 刷回 `rom/extracted_imgs/vendor.img` / `system.img`。回滚时恢复原厂 vbmeta 属预期行为。 |

安全约束：
- 刷机脚本只包含上述允许的分区命令，不包含 `abl`、`modem`、`firmware`、`dtbo`、`init_boot`、`vendor_dlkm`、`system_dlkm` 等固件/其他分区操作。
- 打包脚本、刷机脚本、回滚脚本和独立复验脚本的 `bash -n` 结果均为 PASS，记录在 `out_phase1_boot/evidence/scripts_syntax.txt`。
- **本轮未执行 `flash_phase1_b.sh` / `rollback_stock_b.sh`。**

## 8. 文件清单与等待上机验证

主要交付：
- `out_phase1_boot/boot_618_avb.img`（刷机使用）
- `out_phase1_boot/vendor_boot_618_avb.img`（刷机使用）
- `out_phase1_boot/boot_618.img`
- `out_phase1_boot/vendor_boot_618.img`
- `out_phase1_boot/flash_phase1_b.sh`
- `out_phase1_boot/rollback_stock_b.sh`
- `PHASE1_BOOT_READY.md`（本文件，项目根目录）

旧版保留、本轮不再使用：
- `out_phase1_boot/vbmeta_disabled.img`
- `out_phase1_boot/vbmeta_system_disabled.img`

证据与脚本：
- `out_phase1_boot/evidence/`
- `out_phase1_boot/evidence/build/arm_smmu_build_taskA.log`
- `out_phase1_boot/evidence/final_verification.txt`
- `out_phase1_boot/evidence/manifests/`
- `out_phase1_boot/archive/sched-walt.ko`
- `out_phase1_boot/archive/sched-walt_Module.symvers`
- `out_phase1_boot/scripts/phase1_module_closure.py`
- `out_phase1_boot/scripts/package_phase1_boot.sh`
- `out_phase1_boot/scripts/final_verify_phase1.sh`

**下一步：等待用户上机验证 UFS 挂载和 ADB。本轮没有连接设备或执行任何 fastboot/刷机操作。**

## 9. 已知限制/风险

- 本轮 `arm_smmu.ko` 修复和 `*_avb.img` 尚未在本轮上机验证；UFS 挂载、ADB 需用户上机确认。
- `sched_walt_stub.ko` 只提供 6 个导入符号的安全 no-op，真实 WALT 调度功能不启用。
- `qcom-cpufreq-hw.ko` 是 6.18 适配版本，尚未做运行时验证。
- `vendor_boot` 的 SHA256/ramdisk 字节数因 `cpio` 时间戳可能变化，且 AVB footer 使用随机 salt，两个 `*_avb.img` 的 SHA256 每次重打包也会变化；若重新运行打包脚本，应以新的 `evidence/images.sha256` 和 `final_verification.txt` 为准。
- 旧版 `vbmeta_disabled.img` / `vbmeta_system_disabled.img` 仅为历史产物，不应再用于刷机；原厂 `vbmeta_b` 必须保持原样。
- 本阶段 ramdisk 只包含约定的 112 个 first-stage 模块，不包含 stock 432 个旧模块。

---

生成日期：2026-12-15；本轮未执行任何设备操作。
