# PHASE 2C-v15D 诊断版报告

**日期：** 2026-12-16  
**状态：** 离线诊断构建完成；未获审查/明确批准，不得实机刷入；等待审查。  
**性质：** 诊断版（evidence-capture build），**不是根因修复**。

## 0. 结论与交付摘要

- 本次只在 v14 基线上增加两部分：
  1. **A：** 在 display target 启用 `CONFIG_QCOM_VA_MINIDUMP` 编译/依赖，使 SDE 的 VA-minidump 注册路径真正编入 `msm_drm.ko`（并要求 `qcom_va_minidump.ko` 先于 `msm_drm.ko` 加载）。
  2. **B：** 在 Cesta mode2 失败、power-resource-disable 失败返回、MDP 顶层 IRQ 状态和 VA 注册/通知入口增加只读诊断打印。
- **没有修复根因。** 没有修改 timeout 值、panic 策略、错误处理控制流；Cesta 的 `-EBUSY` 仍按原样被调用者忽略。没有修改 `msm_kgsl.ko`、`vendor_dlkm_618_v7.img` 或任何历史镜像。
- **没有连接设备**，没有运行 adb/fastboot、没有刷机、没有取得新的 rawdump。**不能把本报告或构建产物当作“KVA 已成功转储”或“v14 STOP 根因已解决”的证据。**
- 构建、打包、AVB 校验、187/190 模块闭包、QEMU 187 smoke、DTB/fstab/bootconfig 对比、历史 35 项哈希、最终验证均已完成；最终验证 `FINAL_VERIFICATION_V15D=PASS`。

### 交付物

| 交付物 | 路径 | sha256 |
|---|---|---|
| v15d AVB 镜像 | `out_phase2_boot/vendor_boot_618_phase2c_v15d_avb.img` | `af771aaa430bb4a48b03c353914974b3570213cd88e217de3dbb55d39cc658f9` |
| v15d 纯镜像 | `out_phase2_boot/phase2c_v15d/vendor_boot_618_phase2c_v15d.img` | `ebbfac8fe6291038f5833fc3d8163d8f7d2f2102fcb2a0b056fe5d07ba1f1a02` |
| v15d `msm_drm.ko` | `out_phase2_boot/phase2c_v15d/evidence/msm_drm.ko` | `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6` |
| 源码增量补丁 | `phase2c_v15d_delta_from_v14.patch` | `8cf8c29f77b7c86c0c84032cdbbe4581514e208aca30cb8777b4a224ec3524e3` |
| 最终验证 | `final_verification_phase2c_v15d.txt` | `b47bc8c28a2209ae93fe237c24a39b07b7e20cf225c0523d9dab37edfc593401` |

- AVB 镜像：100,663,296 bytes；纯镜像：11,399,168 bytes；AVB `Algorithm: NONE`，`avbtool verify_image` PASS。
- `msm_drm.ko`：4,182,288 bytes，Build ID `bf440171ec30f5f4d829daf0a68d7a7fcfad82b3`。
- v14 基线未改动：AVB `2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279`；纯镜像 `b1664fe8360e724ff487de05df4f2d8c23b4d9a7a6b7b57bb5a92c4bdd468aab`；v14 `msm_drm.ko` `048f7c02a3e78d6d1c21600484b27dfe2adc40941d2d5d239c26c494bfc365d1`。

## 1. 背景与范围

v14 的直接失败点、已排除项和未证实项见 `sde_wr_ptr_timeout_v14_root_cause.txt` 与 `PHASE2C_V15_REPORT.md`：第二屏首次提交期间，Cesta 的 `_sde_cesta_check_mode2_entry_status()` 轮询 RSCC 10 次未看到 GDSC power-collapse success，返回 `-EBUSY`；调用者仍继续关 MMCX/vreg，随后下一提交出现 `wr_ptr_irq wait failed` 和 `framedone_timeout` 并 panic。**这条链的更深根因仍未 100% 证实，v15D 不试图修复它。**

v14 rawdump 没有 `KVA_DUMP` section，也没有 SDE 寄存器/evtlog 正文；v14 `msm_drm.ko` 的 `sde_mini_dump_add_va_region()` 是 `bti c; ret` 桩。本任务只做两件事：让 SDE 的 VA-minidump 注册路径编入模块（A），以及在被怀疑的 Cesta/power/IRQ 路径上增加诊断打印（B）。

## 2. A：SDE VA-minidump 编译与注册路径

### 2.1 修改内容

- `targets/sun.bzl`：`config_options` 增加 `"CONFIG_QCOM_VA_MINIDUMP"`。
- `display_modules.bzl`：`config_deps` 增加 `"CONFIG_QCOM_VA_MINIDUMP" : ["//soc-repo:sun_perf/drivers/soc/qcom/qcom_va_minidump"]`。
- `sde_dbg.c`：捕获 `qcom_va_md_register("display", &sde_md_notify_blk)` 返回值并打印 `SDE_DIAG va_md_register display: ret=%d`（函数仍返回 0）；`sde_md_notify_handler()` 入口打印 `SDE_DIAG va_md_notify_handler enter`。

### 2.2 实际生效的配置（必须区分两类 `.config`）

内核 `soc-repo/sun_perf_config/out_dir/.config` 的实际行：

```text
9292: CONFIG_QCOM_CRM_V2=m
9345: CONFIG_QCOM_MINIDUMP=m
9349: CONFIG_QCOM_VA_MINIDUMP=m
9367: CONFIG_QCOM_MEM_BUF_DEV=m
```

注意：display target 的 `sun_perf_display_drivers_config/out_dir/.config` 是 GKI 基础配置，**不包含**这些 vendor `CONFIG_QCOM_*` 行；display target 的真实编译选项来自 `targets/sun.bzl` 的 `config_options`（DDK `local_defines`），依赖来自 `display_modules.bzl` 的 `config_deps`。因此“display `.config` 中某一行”这种说法不成立；实际生效证据是：

- `targets/sun.bzl` 中新增的 `CONFIG_QCOM_VA_MINIDUMP`；
- `display_modules.bzl` 中新增的 `qcom_va_minidump` 依赖；
- 构建后 `msm_drm.ko` 的 `.modinfo depends=...qcom_va_minidump...`；
- 模块中的 `qcom_va_md_register` / `qcom_va_md_add_region` 未定义符号，以及 `sde_mini_dump_add_va_region` 对 `qcom_va_md_add_region` 的真实调用重定位。

完整对照见 `out_phase2_boot/phase2c_v15d/evidence/config_evidence_v15d.txt`。

### 2.3 模块摘要与加载顺序

- `.modinfo depends=qcom-scm,qcom_va_minidump,pinctrl-msm,clk-qcom,crm-v2,mem_buf_dev,qcom_iommu_util,pm8941-pwrkey`。
- `nm`：`sde_mini_dump_add_va_region`（0x72390）、`sde_md_notify_handler`（0x77000）、`sde_register_md_panic_notifer`（0x14b108）存在；`qcom_va_md_register`、`qcom_va_md_add_region` 为 `U`。
- 反汇编：`sde_mini_dump_add_va_region` 在 `0x7240c` 有 `R_AARCH64_CALL26 qcom_va_md_add_region`，已不是 `bti c; ret` 桩。
- 相对 v14 的 undefined symbol 变化：**新增 4 个、删除 0 个**：`irq_get_irq_data`、`kstat_irqs_cpu`、`qcom_va_md_add_region`、`qcom_va_md_register`。
- `modules.dep` 只有 `msm_drm.ko` 依赖行发生变化（第 60 行），增加 `qcom_va_minidump.ko`。
- `modules.load` / `modules.load.recovery` 中：`minidump.ko` 在第 99 行，`qcom_va_minidump.ko` 在第 115 行，`msm_drm.ko` 在第 116 行；`qcom_va_minidump` 已移到 `msm_drm` 之前。模块总数仍为 187。

### 2.4 注册路径与预期 KVA_DUMP 区域

注册路径：

```text
sde_dbg_init()
  -> sde_register_md_panic_notifer()
     -> qcom_va_md_register("display", &sde_md_notify_blk)
        [boot; prints SDE_DIAG va_md_register display: ret=...]

panic
  -> qcom_va_md_panic_handler()
     [only if va_md_s_data->enable is true]
     -> sde_md_notify_handler()
        -> sde_mini_dump_add_va_region()
           -> qcom_va_md_add_region()
     -> qcom_va builds ELF and registers the KVA_DUMP minidump entry
```

预期 `KVA_DUMP` 的物理承载范围是 v14 rawdump/DT 已见的保留区 `0xe6800000..0xe77fffff`（16 MiB）。`qcom_va_minidump.c` 的公式是 `md_entry.phys_addr = mem_phys_addr + sizeof(struct va_md_tree_node) * num_sections`，`md_entry.size` 由 ELF header/section 表/字符串表加各区域数据组成；它们在实际 panic 时才最终确定。rawdump section label 由 minidump 收集器生成，下一份 rawdump 应确认 `KVA_DUMP` 的实际 label。

预期 SDE 区域（大小在运行时确定）：

| 区域名 | 大小来源 |
|---|---|
| `msm_drm_priv` | `sizeof(struct msm_drm_private)` |
| `sde_evtlog` | `sizeof(struct sde_dbg_evtlog)`，含 `logs[SDE_EVTLOG_ENTRY]`；默认 32768 条时约 3,145,792 bytes（以实际 `sizeof` 为准） |
| `sde_reglog` | `sizeof(struct sde_dbg_reglog)` |
| `sde_reg_dump` | `_sde_dbg_get_reg_dump_size()` 的运行时结果 |
| `sde_dbgbus` / `vbif_dbgbus` / `dsi_dbgbus` / `lutdma_dbgbus` / `rsc_dbgbus` / `dp_dbgbus` | 各自 `content_size * sizeof(u32)` |
| `sde_kms` | `sizeof(struct sde_kms)` |
| `sde_crtc` / `crtc_state` | 每个 CRTC 的 `sizeof(struct sde_crtc)` / `sizeof(struct sde_crtc_state)` |
| `sde_plane` / `plane_state` | 每个 plane 的 `sizeof(struct sde_plane)` / `sizeof(struct sde_plane_state)` |
| `sde_enc_phys_cmd` / `sde_enc_phys_vid` | 对应 encoder 的 `sizeof(struct sde_encoder_phys_cmd)` / `sizeof(struct sde_encoder_phys_vid)` |
| `sde_conn` / `conn_state` | 每个 connector 的 `sizeof(struct sde_connector)` / `sizeof(struct sde_connector_state)` |

每个区域的原始内核虚拟地址写入 ELF section 的 `sh_addr`，对象地址只能在运行时得到；这些区域必须整体放进 16 MiB 保留区，否则 qcom_va 会报 overflow 而不完成 KVA。预期清单与限制见 `out_phase2_boot/phase2c_v15d/evidence/kva_expected_regions_v15d.txt`。

### 2.5 运行时 enable 前提（关键，未在离线验证）

`qcom_va_minidump.c` 在注册 group 时把 `va_md_s_data->enable` 置为 `false`（约 line 220），panic handler 只有在该字段为 true 时才调用 SDE notifier（约 line 662）。所以：

- 即使 `CONFIG_QCOM_VA_MINIDUMP` 已编译、SDE 已注册，**如果 `/sys/kernel/va-minidump/display/enable` 仍为 0，panic 时不会产生 SDE KVA_DUMP 内容**。
- v15D 没有修改 `qcom_va_minidump.ko`，也没有修改 stock userspace；stock userspace 是否会在下一份 rawdump 前写 1，**离线无法证明**。
- 下一次获准采集前必须检查该 sysfs 文件；若为 0，需要由获准的 stock/诊断流程将其置 1。
- 预期 dmesg 证据：`SDE_DIAG va_md_register display: ret=...` 与 `SDE_DIAG va_md_notify_handler enter`；即使 register 成功，若 enable=0，第二条不会出现。

**本报告没有实际 KVA_DUMP 捕获。** 不声称 KVA 已成功转储，也不声称从 KVA 读到了任何寄存器值。v14 64 MiB rawdump 已截断，section 表最大到约 130 MiB；下一份 rawdump 需要足够大，或先确认 `KVA_DUMP` 位于截断前。

## 3. B：Cesta / power-down / IRQ 只读诊断打印

### 3.1 修改文件与打印内容

| 文件 | 新增函数/行为 | 打印内容（失败路径） |
|---|---|---|
| `msm/sde_cesta.c` | `SDE_CESTA_LOG` 宏；`_sde_cesta_log_dev_power()`；`_sde_cesta_log_power_state()`；`_sde_cesta_log_status(cesta, bool error)`；mode2 trial 原始 status 记录 | 每个失败 trial 的 `cesta/trial/rscc_status/mask/matched`；Cesta 索引；每个 client 的 `AOSS CP/vote_state/enabled/pwr_override`、硬件 `bw_ab/bw_ib/clk_ab/clk_ib`、SCC `frame_region/sch_handshake/fsm/miss`；`sw_client` 的 AOSS CP/带宽/时钟；`pwr_event` 与 `pwr_ctrl_status`；`cesta_dev`/`cesta_pd_fs` 的 `dev/pm_domain/genpd/status/device_count/suspended/prepared/runtime_active/runtime_suspended/usage_count`；Cesta 时钟 `name/rate` |
| `msm/sde_power_handle.c` | 新增 `<linux/pm_runtime.h>`/`<linux/pm_domain.h>`；`_sde_power_diag_disable_failure(phandle, cesta_ret)`；把 `sde_cesta_resource_disable()` 返回值捕获到 `cesta_ret`，**仍按原逻辑忽略** | 仅当 `cesta_ret != 0`：`cesta_ret/mmrm_enable/rsc_client`；`phandle->dev` 的 `pm_domain/genpd/status/device_count/suspended/prepared/runtime_*`；display 时钟 `name/rate` |
| `msm/sde/sde_kms.c` | 新增 IRQ 头文件；`_sde_kms_diag_irq_state()`；在 `POST_ENABLE`、`PRE_DISABLE` 和新增的 `POST_DISABLE` 分支调用 | MDP 顶层 IRQ：`tag/irq/irq_enabled/irqd_disabled/count`（`kstat_irqs_cpu` 累计计数） |
| `msm/sde_dbg.c` | VA 注册返回值打印；`sde_md_notify_handler` 入口打印 | `SDE_DIAG va_md_register display: ret=%d`、`SDE_DIAG va_md_notify_handler enter` |

### 3.2 只读性、范围与已知限制

- 新增的都是读取 + `pr_err`/`pr_debug`/`pr_info`；没有新增硬件写、没有新增 `udelay`/sleep、没有改变 Cesta 10 次 trial 和 50 us 间隔、没有改变 timeout 或 panic 策略。
- Cesta 返回值仍是“捕获后忽略”；`sde_cesta_resource_disable()` 的调用结果不会改变后续关闭 MMCX/vreg 的既有控制流。`sde_register_md_panic_notifer()` 仍返回 0。
- 失败路径打印按既有对象数量（trial=10、CRTC/plane/encoder/connector、时钟表）输出，不引入轮询。成功路径的 Cesta 日志保持 `pr_debug` 级别。
- **时钟计数限制：** 打印的是 `clk_get_rate()` 的 rate，不是 enable count；`clk_get_enable_count` 未导出，无法从模块直接读取。如需 enable count，应使用 `clk_summary`/debugfs 或获准的在线采集。
- 这些都是编译期证据；**没有在实机上触发这些打印**，因此下一份 rawdump 的 dmesg 才能确认实际输出与现场值。

## 4. 构建与产物

### 4.1 增量构建

执行命令（与任务要求完全一致）：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers
```

- `BUILD_RC=0`；`Build completed successfully`；耗时 65.184s。
- `6 processes: 57 action cache hit, 2 internal, 4 linux-sandbox`；是增量目标构建，**没有全量重编**。
- 构建日志：`out_phase2_boot/phase2c_v15d_build.log`。

### 4.2 打包、AVB 与内容

- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v15d.sh`；打包日志：`out_phase2_boot/phase2c_v15d_package.log`；结果 `PHASE2C_V15D_PACKAGE=PASS`。
- AVB：纯镜像 11,399,168 bytes，AVB 镜像 100,663,296 bytes，前缀与纯镜像一致；`Algorithm: NONE`；`avbtool verify_image` PASS；partition `vendor_boot`。
- 相对 v14 的 ramdisk 变化恰好 4 个文件：`lib/modules/msm_drm.ko`、`lib/modules/modules.dep`、`lib/modules/modules.load`、`lib/modules/modules.load.recovery`；其余 186 个 `.ko` 哈希不变。
- 模块数仍 187；`msm_kgsl.ko` 未修改；`vendor_dlkm_618_v7.img` 未修改。
- DTB == stock；fstab == v14；bootconfig == v14（7 行，末行 `androidboot.selinux=permissive`）。
- fops 检查：v15d/v14 的 fops flags 均为 `0x20`（`FOP_UNSIGNED_OFFSET` bit 5）；v15d fops offset `0x59a70`、v14 `0x59328`（代码增长导致偏移变化，flags 语义不变）。
- v13 `FOP_UNSIGNED_OFFSET`、v14 `has_smmu`（`msm_smmu.c`/`msm_drv.c` 源码哈希与 v14 一致）、`CONFIG_QCOM_MEM_BUF_DEV` 与 `mem_buf_dev` 依赖均保留。
- **v15D 没有重跑 v14 的 targeted DRM fops QEMU 回归**；QEMU 只做了 187 模块 smoke；fops 的源码/二进制检查和既有 v14 证据保留，但没有新的实机或 targeted 运行证据。

## 5. 模块闭包与 QEMU

### 5.1 闭包

| 范围 | 结果 |
|---|---|
| standalone | `modules=187 phase1=182 phase2=0 phase1_gki=2`；`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`；final set 等于 v15d 镜像 payload |
| merged | `modules=190 phase1=182 phase2=0 phase1_gki=2`；同样各项为 0；final set 等于 v15d payload + vendor_dlkm v7 的 3 个模块 |
| v14 -> v15d | 187 -> 187，新增/删除 0；只有 `msm_drm.ko` 哈希变化；最终 `msm_drm.ko` = `82df...` |

- 闭包负载顺序：`minidump.ko` 100 < `qcom_va_minidump.ko` 137 < `msm_drm.ko` 138。
- closure summary 中的 `missing_meta_deps` 仍有 4 项 `sched-walt`（`cpucp_fast.ko`、`thermal_pause.ko`、`ufs-qcom.ko`、`msm_performance.ko`），与 v14 同基线；这不是 unresolved symbol，不计入上面的 5 项零值。
- 证据：`out_phase2_boot/phase2c_v15d/evidence/standalone_closure_v15d.log`、`.../standalone_closure_v15d/evidence/final_modules.tsv`、`.../merged_closure_v15d/evidence/summary.json`、`.../final_verify/closure_delta_v14_to_v15d.txt`。

### 5.2 QEMU 6.18 smoke

- 使用打包后镜像的 `modules.load`（`qcom_va_minidump.ko` 在 `msm_drm.ko` 前）运行 187 模块 smoke。
- 最终结果：`Smoke completed : True`；`Modules PASS : 187`；`Modules FAIL : 0`；`Kernel findings : 0`；`VERDICT: PASS`。
- 日志中 `[SMOKE_DONE] pass=187 fail=0`，`/modules/msm_drm.ko` 和 `/modules/qcom_va_minidump.ko` 均为 PASS。
- QEMU initramfs 的 `modules.load` 与 v15d 镜像的 `modules.load` 一致。
- 说明：这是合成内核的模块加载/符号 smoke，**不是设备显示/VA-minidump 测试**；QEMU 不会触发 Cesta 失败路径或 KVA 采集。早期一次手工 staging 排序错误（把 `minidump.ko` 提前、64 个依赖失败）保存为 attempt1，已排除，不是本镜像问题；最终证据使用镜像 `modules.load` 的 PASS。
- 证据：`out_phase2_boot/phase2c_v15d/evidence/qemu_phase2c_v15d_187.run.txt`、`.../qemu_phase2c_v15d_187.log`、`.../qemu_phase2c_v15d_187.modules.load`。

## 6. 最终验证、历史基线与保留项

- `final_verification_phase2c_v15d.txt`（证据副本 `out_phase2_boot/phase2c_v15d/evidence/final_verification_phase2c_v15d.txt`）执行了：构建/补丁/源哈希、A 配置与符号/反汇编、B 字符串与符号、AVB、历史哈希、DTB/fstab/bootconfig、模块 delta、closure、QEMU、历史基线等检查；结果 `FINAL_VERIFICATION_V15D=PASS`。
- 历史 35 项镜像/产物哈希全部 `OK`，包括 v14 AVB/PURE、v13 AVB/PURE、`vendor_dlkm_618_v7.img`、GKI `Image`、`boot_618_avb.img` 等；v14 及更早产物未被覆盖。
- v15d 不在 prior manifest 中（作为新增交付），manifest 中 v14 项仍在。
- `msm_kgsl.ko` 与 v14 完全相同；186 个非 `msm_drm` 模块与 v14 完全相同；`vendor_dlkm` 未改。
- 增量补丁：19 hunks、6 个文件；对 `pre_v15d` v14 源码应用后与当前源码逐字节一致；补丁没有新增 timeout/panic 代码行（只有一条说明“panic rawdump”的注释）。

## 7. 未解决 / 必须审查后才能继续

1. **根因仍未修复**：v14 STOP 的 Cesta mode2 失败及“调用者忽略返回值”路径未改；v15D 只是采集证据。
2. **VA 运行时 enable 是外部前提**：`qcom_va_minidump.ko` 的 display group 默认 `enable=false`；若 stock userspace 没有在 panic 前将其置 1，SDE notifier 不会执行，`KVA_DUMP` 不会出现。下一份采集前检查 `/sys/kernel/va-minidump/display/enable`。
3. **rawdump 大小**：v14 64 MiB 文件截断，section 表最大到约 130 MiB；下一份采集需要覆盖完整范围，或确认 `KVA_DUMP` 在截断前。
4. **没有实机证据**：没有新的 panic、没有 KVA_DUMP 捕获、没有 Cesta/power/IRQ 诊断打印的实机值；QEMU 只证明 187 模块加载 smoke。
5. **时钟 enable count**：当前只能打印 rate；`clk_get_enable_count` 未导出。若审查要求 enable count，需要 `clk_summary`/debugfs 或额外获准的诊断方案。
6. **没有新的 targeted DRM fops QEMU 回归**：v13 fops 仅做源码/二进制 flag 核对（v14 的 targeted 证据保留）；这不影响“未修改 fops”的判断，但不是新运行验证。
7. **v15D 不是 v15 根因修复版**；不应把诊断构建当作修复或最终解决方案。

## 8. 建议的获准后续动作

- **先审查本报告和最终验证，不要直接刷机。**
- 若获准做下一次诊断采集：
  1. 确认 dmesg 有 `SDE_DIAG va_md_register display: ret=0`；
  2. 检查 `/sys/kernel/va-minidump/display/enable`，必要时由获准流程置 1；
  3. 使用足够大的 rawdump，确保 `KVA_DUMP` 与 16 MiB 保留区可解析；
  4. 确认出现 `SDE_DIAG va_md_notify_handler enter`、`SDE_DIAG power_disable_failure`、`SDE_DIAG power_dev`、`SDE_DIAG power_clk`、`SDE_DIAG kms_irq`、`diag mode2:` 等现场输出；
  5. 在上述证据出现前，仍不宣称 KVA 或根因已证实。

## 9. 证据索引

- `out_phase2_boot/phase2c_v15d/evidence/va_minidump_symbols_v15d.txt` — VA 符号、模块身份、反汇编调用重定位。
- `out_phase2_boot/phase2c_v15d/evidence/diag_strings_v15d.txt` — B 的字符串和诊断符号。
- `out_phase2_boot/phase2c_v15d/evidence/config_evidence_v15d.txt` — 内核 `.config` 行、target 选项/依赖、display `.config` 机制与 enable 前提。
- `out_phase2_boot/phase2c_v15d/evidence/kva_expected_regions_v15d.txt` — KVA 路径、区域清单、大小公式、保留区与未捕获声明。
- `out_phase2_boot/phase2c_v15d/evidence/undefined_symbols_diff.txt` — v14 -> v15d undefined symbol 变化。
- `out_phase2_boot/phase2c_v15d/evidence/fops_check_v15d.txt`、`.../final_verify/fops_check_v15d.txt`、`.../final_verify/fops_source_v15d.txt` — fops 与源项保留证据。
- `out_phase2_boot/phase2c_v15d/evidence/standalone_closure_v15d.log`、`.../merged_closure_v15d.log` — 187/190 closure 日志。
- `out_phase2_boot/phase2c_v15d/evidence/qemu_phase2c_v15d_187.*` — 最终 QEMU smoke。
- `out_phase2_boot/phase2c_v15d/evidence/final_verify/` — 最终验证的原始检查文件。
- `phase2c_v15d_delta_from_v14.patch` — 源码增量补丁。

报告结束。等待审查。
