# Phase 2C-v15 根因核实与修复报告

- 日期：2026-12-17
- 基线：Phase 2C-v15D4
- 范围：仅离线源码修改、display 目标构建、vendor_boot 打包与离线验证。
- 设备状态：**未连接设备，未运行 adb/fastboot，未刷机，未做真机验收，也未生成新的 rawdump/KVA。**

## 0. 结论摘要

1. **直接根因已由 v15D4 rawdump 与 DT 消费者审计核实**：`disp_cc-sun` 只有 3 条 `sync_state() pending due to ...`，分别是 `af54000.qcom,dp_display`、`soc:qcom,wb-display@1`、`soc:qcom,wb-display@2`；rawdump 中没有任何 `disp_cc-sun ... sync_state` 成功记录。其余活跃消费者已绑定，两个不可用节点（`qcom,mmrm-test` 与 `qcom,dsi-display-secondary`）的 `status` 为禁用。
2. **阻塞链**：只要这些消费者未 probe，`disp_cc-sun` 的 `sync_state` 回调就不会被调用，`qcom_cc_sync_state()` 中的 `clk_sync_state()` 与 `clk_vdd_proxy_unvote()` 也不会执行；v15D4 的 Cesta GDSCR 始终为 `0xfa22f802`、CFG_GDSCR 为 `0x4070000`，GDSC 仍处于 ON 状态，与该解释一致。
3. **原厂 6.6 顺序核实**：原厂 `msm_drm.ko` 的 `sde_cesta_resource_disable()` 先在 `0x136e18` 调用 `msm_dss_enable_clk(false)`，随后才轮询 BIT(12)；因此修改时钟关闭顺序不是修复方向。v15D4 CAPTURE_REPORT 中“延后 `msm_dss_enable_clk(false)`”的下一步实验不采用。
4. **本轮修复**：打开正常 SDE WB 驱动（并做两处 6.18 API 适配）以绑定 WB1/WB2；完整 DP 因 GKI 缺少 15 个 `drm_dp_*` 导出而不可行，改为注册一个只匹配 `qcom,dp-display`、只做绑定、不访问硬件/时钟/regulator/DRM/component/USB-C 的轻量 shim。
5. **未改变 Cesta 控制流**：`sde_cesta.c/.h`、mode2 逻辑、`-EBUSY` 处理、timeout/panic、`msm_dss_enable_clk(false)` 的位置均保持原样。
6. **离线验证通过**：构建成功；新的 `msm_drm.ko` 为 `2bab24c1...`；vendor_boot AVB 与纯镜像通过校验；standalone/merged closure 为 187/190 且无未解析符号；QEMU 6.18 smoke 为 187 PASS / 0 FAIL / 0 Kernel findings。**实机是否恢复 mode2 仍需后续真机验收。**

## 1. 根因核实

### 1.1 v15D4 rawdump 与 capture manifest

`out_phase2_boot/phase2c_v15d4_capture/CAPTURE_MANIFEST.sha256` 校验通过，包含 rawdump、strings、KVA、section 清单、解析脚本与 CAPTURE_REPORT。

rawdump 中 `disp_cc-sun` 的 3 条 pending 原文：

```text
disp_cc-sun af00000.clock-controller: sync_state() pending due to af54000.qcom,dp_display
disp_cc-sun af00000.clock-controller: sync_state() pending due to soc:qcom,wb-display@1
disp_cc-sun af00000.clock-controller: sync_state() pending due to soc:qcom,wb-display@2
```

- `disp_cc-sun ... sync_state() pending due to` 计数：**3**。
- `disp_cc-sun ... sync_state` 成功记录计数：**0**。
- 同一 rawdump 中 `disp_cc_mx-sun` 与 `gpu_cc-sun` 有成功 `sync_state` 记录，说明问题特定于 `disp_cc-sun` 的消费者未齐。
- v15D4 的 Cesta 诊断：

```text
SDE_DIAG cesta_gdsc_snapshot: checkpoint=pre_clk gdscr=0xfa22f802 gdsc_cfg=0x4070000 gdsc_ok=1 checkpoint=post_clk gdscr=0xfa22f802 gdsc_cfg=0x4070000 gdsc_ok=1 checkpoint=post_check gdscr=0xfa22f802 gdsc_cfg=0x4070000 gdsc_ok=1
```

- rawdump 中 `genpd=disp_cc_mdss_core_gdsc status=on`；GDSC 在三次检查点都未进入 power-down/collapse。

### 1.2 DT 消费者审计

审计文件：`out_phase2_boot/phase2c_v15/evidence/analysis/dispcc_consumer_audit.txt`

- DT 中有 15 个节点引用 dispcc phandle（`cesta` 的 clocks 与 power-domains 各一条记录，因此审计表共 16 条引用记录）。
- 2 个节点不可用：`qcom,mmrm-test`（`status=disable`）、`qcom,dsi-display-secondary`（`status=disabled`）。
- 其余 13 个活跃节点中，rawdump 只有上述 3 个仍在 pending；另外 10 个已绑定：rsc、crm、debugcc、mdp、dsi ctrl0、dsi ctrl1、dsi-display-primary、smmu unsec、smmu sec、cesta。
- 审计结果：`pending_count=3`，`disp_cc_sun_success_sync_state_count=0`。
- 审计文件的结论是：所有未禁用的 DT 引用都 probe 后，`disp_cc-sun` 的 `sync_state` 才可能运行；当前恰好只剩 DP 和两个 WB 设备未完成绑定。

### 1.3 CCF 调用链与 GDSC

源码确认：

- `dispcc-sun.c` 的 `disp_cc_sun_sync_state()` 调用 `qcom_cc_sync_state(dev, &disp_cc_sun_desc)`，并作为 `disp_cc_sun_driver.driver.sync_state` 注册。
- `common.c` 的 `qcom_cc_sync_state()` 依次打印 `sync_state`、调用 `clk_sync_state(dev)`、调用 `clk_vdd_proxy_unvote(dev, desc)`。
- 因而在 3 个消费者未 probe 时，`disp_cc-sun` 的 `sync_state` 不会被调用，boot handoff 时钟不会被 `clk_sync_state()` 释放，VDD proxy vote 也不会被 unvote。
- v15D4 的 GDSCR 在 `pre_clk`、`post_clk`、`post_check` 均仍为 `0xfa22f802`（GDSC ON），与上述阻塞链一致。

> 证据强度说明：以上是 v15D4 rawdump 和内核源码的直接匹配；实机上修复后是否一定恢复 mode2，必须在下一轮真机验收中确认，不能以离线结果代替。

### 1.4 原厂 6.6 的时钟关闭顺序

证据来自原厂 6.6 的 `msm_drm.ko`（sha256 `f497b25341f13ada47c905e956ea2eaf53aa8e6672b5809e75b343cf642802bd`）中 `sde_cesta_resource_disable()` 的反汇编：

- 函数符号 `0x136d10`。
- `0x136e18`：`bl d6584 <msm_dss_enable_clk>`，`w2=0`（关闭 Cesta 时钟）。
- `0x136e48`：第一次 `tbnz w0, #12` 状态轮询。
- 共 10 次 BIT(12) 状态检查与 10 次 `__const_udelay`。
- 失败返回 `-16` 在 `0x1372d4`；成功路径的 `usleep_range(500,510)` 在 `0x137204`。

反汇编与关键指令摘要：`out_phase2_boot/phase2c_v15/evidence/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt`、`stock_6.6_sde_cesta_resource_disable_key_instructions.txt`。

**结论：原厂 6.6 本身就是先关时钟、再检查 BIT(12)；v15D4 的时钟关闭顺序并非 6.18 回归。v15D4 capture report 中建议的“延后 `msm_dss_enable_clk(false)` 到轮询之后”的单变量实验因此不采用。**

## 2. 修复方案

### 2.1 WB：打开正常 SDE writeback 驱动

只打开 `CONFIG_DRM_SDE_WB` 时，WB 代码有两处 6.18 API 不兼容，无法直接编译：

1. `sde_wb_remove()` 仍返回 `int`，而 6.18 的 `platform_driver.remove` 需要 `void (*)(struct platform_device *)`；改为 `void` 并移除 `return 0`。
2. `drm_get_format_info(dev, &mode_cmd)` 在 6.18 变为 3 参数接口；改为 `drm_get_format_info(dev, mode_cmd.pixel_format, mode_cmd.modifier[0])`。

修复后 WB 正常编译，modpost 无缺失符号；本轮新增的 7 个 `drm_*` 未解析符号均由 GKI/vmlinux 提供，QEMU 可加载。WB 使用真实驱动，可以实际 probe `wb-display@1/2`，从而完成 `disp_cc-sun` 的消费者绑定。

### 2.2 DP：完整 DP 不可行，改用 bind-only shim

曾临时启用 `CONFIG_DRM_MSM_DP` 并修复 3 处编译 API；随后 modpost 仍报告 10 个错误，并有 5 个告警被抑制，共 15 个 `drm_dp_*` 帮助函数未解析：

```text
drm_dp_aux_register
drm_dp_aux_unregister
drm_dp_bw_code_to_link_rate
drm_dp_channel_eq_ok
drm_dp_clock_recovery_ok
drm_dp_dpcd_read
drm_dp_dpcd_read_link_status
drm_dp_dpcd_write
drm_dp_get_adjust_request_pre_emphasis
drm_dp_get_adjust_request_voltage
drm_dp_link_rate_to_bw_code
drm_dp_link_train_channel_eq_delay
drm_dp_link_train_clock_recovery_delay
drm_dp_lttpr_count
drm_dp_read_lttpr_common_caps
```

- GKI 的 `Module.symvers` 对这 15 个 `drm_dp_*` 符号的导出数均为 0。
- 镜像中也没有 `drm_display_helper.ko`。
- 因此保持 `CONFIG_DRM_MSM_DP` 关闭，新增本地 display 目标选项 `CONFIG_DRM_MSM_DP_BIND_STUB`，只编译 `msm/dp/dp_bind_stub.c`。

`dp_bind_stub.c` 的性质：

- 只匹配 `compatible = "qcom,dp-display"`。
- probe 只打印 `bound only for dispcc sync_state (full DP disabled)` 并返回 0。
- 不访问 DP 硬件、时钟、regulator、DRM、component 或 USB-C。
- `suppress_bind_attrs = true`；不提供任何 DP 硬件功能，只让 platform device 完成绑定，满足 `disp_cc-sun` 的消费者同步条件。
- `msm_drv.h` 在 `CONFIG_DRM_MSM_DP` 或 `CONFIG_DRM_MSM_DP_BIND_STUB` 任一开启时声明真实入口；普通未开启目标仍有 inline stub。

满足条件后，`disp_cc_sun_sync_state()` 才可能被调用，进而执行 `clk_sync_state()` 与 `clk_vdd_proxy_unvote()`。

### 2.3 未采用的修复方向

- **不修改时钟关闭顺序**（见 1.4）。
- **不改 Cesta mode2 控制流**，不屏蔽 `-EBUSY`，不改变 timeout/panic。
- **不改 `msm_dss_enable_clk(false)` 的位置**。
- **不修改 `msm_kgsl.ko`、`qcom_va_minidump.ko` 逻辑、`vendor_dlkm_618_v7.img` 或任何历史镜像**。
- 仅通过补齐 DT 消费者绑定来解除 `disp_cc-sun` 的 `sync_state` 阻塞。

## 3. 实际代码变更

基线为 v15D4（Cesta 诊断代码未改）。共 6 个文件、9 个 hunk，补丁：`phase2c_v15_fix.patch`（sha256 `f36c70258836abd70fc52f094f144c1ca5a0cdc8c1701502b93463491e3fdf00`）。

| 文件 | 变更 |
|---|---|
| `vendor/qcom/opensource/display-drivers/targets/sun.bzl` | 打开 `CONFIG_DRM_SDE_WB`；新增本地 `CONFIG_DRM_MSM_DP_BIND_STUB`；`CONFIG_DRM_MSM_DP` 仍关闭 |
| `vendor/qcom/opensource/display-drivers/display_modules.bzl` | 在 `CONFIG_DRM_MSM_DP_BIND_STUB` 下加入 `msm/dp/dp_bind_stub.c` |
| `vendor/qcom/opensource/display-drivers/msm/msm_drv.h` | 在完整 DP 或 bind stub 开启时声明 `dp_display_register/unregister` |
| `vendor/qcom/opensource/display-drivers/msm/dp/dp_bind_stub.c` | 新文件：bind-only `qcom,dp-display` platform driver |
| `vendor/qcom/opensource/display-drivers/msm/sde/sde_wb.c` | `sde_wb_remove()` 改为 `void` 签名并移除 `return 0` |
| `vendor/qcom/opensource/display-drivers/msm/sde/sde_encoder_phys_wb.c` | `drm_get_format_info()` 改为 6.18 的 3 参数调用 |

补丁已验证可干净应用到 v15D4 基线，并逐文件与当前源码 `cmp` 一致。

## 4. 离线验证结果

### 4.1 display 目标构建

使用要求的 Bazel 参数在线下完成构建：

```text
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers
```

- 结果：`BUILD_RC=0`，`Build completed successfully`，Bazel elapsed **26.952 s**，**3 total actions**（34 action cache hit，1 internal，2 linux-sandbox）。
- 新 `msm_drm.ko`：sha256 `2bab24c110bafdf32a28ff4b55676114f5da793a476f17ac7c0b15ae300ff580`，大小 **4,290,296 B**，Build ID `d61683477da881d8771101c06df410bf2f27c1db`。
- `qcom_va_minidump.ko` 未变：`a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f`。
- `msm_drm.cflags` 包含 `CONFIG_DRM_SDE_WB` 与 `CONFIG_DRM_MSM_DP_BIND_STUB`，不包含 `CONFIG_DRM_MSM_DP`。

### 4.2 最终模块内容

- 没有 `drm_dp_*` 未解析符号；没有 `dp_display_probe`（证明完整 DP 未链接）。
- 包含 `msm_dp_bind_stub_probe`、`dp_display_register`、`dp_display_unregister`、`sde_wb_probe`、`sde_wb_remove`、`sde_wb_register`。
- 新增 7 个未解析符号，全部由 GKI/vmlinux 提供：`drm_add_modes_noedid`、`drm_framebuffer_remove`、`drm_framebuffer_unregister_private`、`drm_get_format_info`、`drm_helper_hpd_irq_event`、`drm_mode_convert_umode`、`drm_mode_create`。
- 保留 v15D2 的 display enable/B 诊断字符串和 v15D3/v15D4 的 `SDE_DIAG cesta_fail_snapshot:`、`SDE_DIAG cesta_gdsc_snapshot:`。
- 保留 v13 FOP 的 `unsigned_offset` 位（FOP flags 仍为 `0x20`），保留 v14 的 `has_smmu`/`CONFIG_QCOM_MEM_BUF_DEV` 修复。

### 4.3 vendor_boot 镜像

- AVB 镜像：`out_phase2_boot/vendor_boot_618_phase2c_v15_avb.img`
  - sha256 `b91d5e75edfca1a61e72eb7ee33810b1e13c88650d8ecac0cfefe3e0b499b024`
  - 大小 100,663,296 B（96 MiB），AVB `Algorithm: NONE`，`avbtool verify_image` 通过。
- 纯镜像：`out_phase2_boot/phase2c_v15/vendor_boot_618_phase2c_v15.img`
  - sha256 `103f8bf41d913e4f2b41618d0a2ceed9b69f60bcea2a0c1d26bc1a5cba2fbdb0`
  - 大小 11,452,416 B（AVB 的 Original image size 与之相等）。
- 解包核对：DTB 与原厂一致；fstab 与 bootconfig 与 v15D4/v14 一致；bootconfig 7 行，末行为 `androidboot.selinux=permissive`；未携带 `delay_sec=95`。
- ramdisk 共 194 个文件、187 个 `.ko`；只有 `msm_drm.ko` 变化，其余 186 个模块不变；`qcom_va_minidump.ko` 不变；`modules.load`、`modules.load.recovery`、`modules.dep`、`modules.alias`、`modules.softdep` 与 v15D4 逐字节一致。

### 4.4 closure 与 QEMU

- standalone closure：187 个模块；merged closure：190 个模块。
- `UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
- 最终 closure 集合等于镜像 payload（standalone）或镜像 payload + vendor_dlkm（merged）；v15D4 到 v15 仅 `msm_drm.ko` 变化。
- QEMU 6.18 normal smoke：**187 PASS / 0 FAIL / 0 Kernel findings**，VERDICT PASS；initramfs 中 `msm_drm.ko`/`qcom_va_minidump.ko` 与镜像哈希一致。
- QEMU 仅验证模块加载；没有显示 DT/Cesta 硬件执行，不能验证 probe、sync_state、GDSC 或 mode2。

### 4.5 历史证据与最终验证

- 历史镜像清单 43 项全部通过；v15D4、v15D3、v15D2 及更早镜像/报告/补丁/分析证据保留。
- 43 项中包含 v15D4 的 AVB `295869...`、纯镜像 `4c369...`、报告 `310c...`、最终验证 `d185a8...`、补丁 `d9e5...`、分析 `24468...`。
- v15 旧 stopped 报告已归档为 `out_phase2_boot/phase2c_v15/evidence/prior_phase2c_v15_report_stopped_20261216.md`（sha256 `5f28dab7f5e4149b1e6c739dbdb0535d68f4d3e4166010bf861d7e6d62fd3efa`）；本报告覆盖 `PHASE2C_V15_REPORT.md`。
- 最终验证脚本：`out_phase2_boot/scripts/final_verification_phase2c_v15.sh`。
- 最终验证结果：`out_phase2_boot/phase2c_v15/evidence/final_verification_phase2c_v15.txt`，sha256 `f571253d02743a1df19eb99511830759c82d1fbd28ecf27d13cafd46439a810e`；末尾标记 `FINAL_VERIFICATION_V15=PASS`。

## 5. 限制与真机验收点

### 5.1 当前限制

- 未连接设备、未运行 adb/fastboot、未刷机；未做任何实机测试。
- 不能据此声称 mode2 已恢复、显示问题已解决，或“根因已在实机 100% 确认”。
- QEMU 仅验证 187 个模块的加载，不覆盖 display DT、sync_state 或 Cesta 硬件流程。
- 构建是显式的增量构建记录（3 total actions，34 cache hit），并非全量 clean build；但使用的 target、cflags 与构建成功状态均已核对。

### 5.2 下一轮真机验收点

1. `dmesg` 中出现 `disp_cc-sun af00000.clock-controller: sync_state`（即 `qcom_cc_sync_state()` 已运行），且不再出现 `af54000.qcom,dp_display`、`soc:qcom,wb-display@1`、`soc:qcom,wb-display@2` 的 3 条 pending 行。
2. `/sys/bus/platform/drivers/sde_wb/` 下能看到两个 WB 设备已绑定；`/sys/bus/platform/drivers/msm_dp_bind_stub/` 下能看到 DP 设备已绑定；dmesg 中有 `bound only for dispcc sync_state (full DP disabled)`。
3. Cesta mode2 成功，GDSC 能按设计进入 collapse，RSCC BIT(12) 成功置位；不再出现 `SDE_DIAG cesta_gdsc_snapshot` 中 GDSC 始终 ON 或 `SDE_DIAG cesta_fail_snapshot`。
4. 不出现 `-16` 失败、timeout 或 panic。
5. 若仍失败，保留新的 rawdump/KVA 与本次记录对比，重点检查 3 个消费者是否都已 probe，以及 `qcom_cc_sync_state()` 是否真正执行。

## 6. 交付物与哈希

| 交付物 | sha256 |
|---|---|
| `out_phase2_boot/vendor_boot_618_phase2c_v15_avb.img` | `b91d5e75edfca1a61e72eb7ee33810b1e13c88650d8ecac0cfefe3e0b499b024` |
| `out_phase2_boot/phase2c_v15/vendor_boot_618_phase2c_v15.img` | `103f8bf41d913e4f2b41618d0a2ceed9b69f60bcea2a0c1d26bc1a5cba2fbdb0` |
| `out_phase2_boot/phase2c_v15/evidence/msm_drm.ko` | `2bab24c110bafdf32a28ff4b55676114f5da793a476f17ac7c0b15ae300ff580` |
| `out_phase2_boot/phase2c_v15/evidence/qcom_va_minidump.ko` | `a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f` |
| `phase2c_v15_fix.patch` | `f36c70258836abd70fc52f094f144c1ca5a0cdc8c1701502b93463491e3fdf00` |
| `out_phase2_boot/phase2c_v15/evidence/final_verification_phase2c_v15.txt` | `f571253d02743a1df19eb99511830759c82d1fbd28ecf27d13cafd46439a810e` |
| `out_phase2_boot/scripts/final_verification_phase2c_v15.sh` | `ac81cbec876a512e4408d8d5bc61dc1a96d2a52bbe0ac774ae62b57aef6fd357` |
| `out_phase2_boot/scripts/package_phase2c_v15.sh` | `4554f35d51a7215c0bba6eefa7dad33d6ad98f4206236dcc70eb8a44a13715ca` |
| `out_phase2_boot/phase2c_v15/evidence/prior_phase2c_v15_report_stopped_20261216.md` | `5f28dab7f5e4149b1e6c739dbdb0535d68f4d3e4166010bf861d7e6d62fd3efa` |

关键日志与证据：

- `out_phase2_boot/phase2c_v15_build.log`
- `out_phase2_boot/phase2c_v15_package.log`
- `out_phase2_boot/phase2c_v15/evidence/build_command_v15.txt`
- `out_phase2_boot/phase2c_v15/evidence/phase2c_v15_validation.txt`
- `out_phase2_boot/phase2c_v15/evidence/analysis/dispcc_consumer_audit.txt`
- `out_phase2_boot/phase2c_v15/evidence/analysis/dp_missing_symbols.txt`
- `out_phase2_boot/phase2c_v15/evidence/analysis/sde_cesta_resource_disable_stock_6.6.disasm.txt`
- `out_phase2_boot/phase2c_v15/evidence/qemu_phase2c_v15_187.log`
- `out_phase2_boot/phase2c_v15d4_capture/rawdump_v15d4_strings.txt`

## 7. 明确保留/未修改

- v13、v14、v15D、v15D2、v15D3、v15D4 的报告、补丁、最终验证、镜像和关键采集证据均保留；历史镜像 43 项校验通过。
- 未修改 `sde_cesta.c`、`sde_cesta.h`、`msm_drv.c`、`sde_power_handle.c`。
- 未修改 Cesta mode2 逻辑、`-EBUSY` 处理、timeout/panic，也未改变 `msm_dss_enable_clk(false)` 的位置。
- 未修改 DTB、fstab、bootconfig、`vendor_dlkm_618_v7.img`、`qcom_va_minidump.ko`、`msm_kgsl.ko` 或任何历史镜像。
- 未修改/重新生成 v15D2 的 rawdump/KVA 或 v15D4 的 rawdump/KVA。

---

最终离线判定：**FINAL_VERIFICATION_V15=PASS**。
本报告的结论仅覆盖离线构建、镜像和验证；**真机验收仍待执行**。
