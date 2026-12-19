# Phase 2C-v16 DP PLL bind-only 增量修复报告

- 日期：2026-12-17
- 基线：Phase 2C-v15（`msm_drm.ko` `2bab24c1...`，AVB `b91d5e75...`）
- 目标：补齐 `qcom,dp-pll-3nm-v1` 的 bind-only 匹配，解除 `fw_devlink` 对 `af54000.qcom,dp_display` 的阻塞，从而让 `disp_cc-sun: sync_state` 有机会执行。
- 范围：仅离线源码修改、display 目标构建、vendor_boot 打包与离线验证。
- 设备状态：**未连接设备，未运行 adb/fastboot，未刷机，未做真机验收，也未生成新的 rawdump/KVA。**

## 0. 结论摘要

1. v15 实机结果：`soc:qcom,wb-display@1`/`@2` 已绑定；`msm_dp_bind_stub` 未对 `af54000.qcom,dp_display` 触发 probe；`disp_cc-sun` 的 `sync_state` 仍未成功；Cesta mode2 仍失败。
2. 根因：`qcom,dp_display@af54000` 的 `clocks` 引用了 `phandle <0x759>`，即 `qcom,dp_pll@88eb000`（`compatible = "qcom,dp-pll-3nm-v1"`）。v15 镜像中没有匹配该 compatible 的驱动，因此在 `fw_devlink.strict=1` 下 DP display 一直 deferred，stub probe 从未执行。
3. 依赖审计：DP PLL 节点没有任何 fw_devlink 标准 supplier 依赖；DP display 的全部标准 supplier 中，只有 DP PLL 没有驱动。其余 supplier 均已有已加载/已注册的驱动或 provider。
4. 本轮修复：仅修改 `msm/dp/dp_bind_stub.c`，在 `msm_dp_bind_stub_match` 增加 `{ .compatible = "qcom,dp-pll-3nm-v1" }`；probe 日志与纯 bind-only 行为不变。功能增量只有 1 行，其余改动是注释同步。
5. 离线验证：构建成功；新 `msm_drm.ko` 为 `b4e7cfa5...`；AVB `verify_image` PASS；standalone/merged closure 为 187/190 且 0 错；QEMU 187 PASS；45 项历史镜像校验通过。
6. **实机验收仍待执行**：离线构建只能证明修复已编入镜像；不能在未刷机验证前声称 `af54000.qcom,dp_display` 已 probe、`disp_cc-sun sync_state` 已执行或 mode2 已恢复。

## 1. v15 实机结果与根因核实

### 1.1 v15 实机与采集证据

v15 采集报告与 manifest 已校验（`out_phase2_boot/phase2c_v15_capture/CAPTURE_MANIFEST.sha256`，8 个文件全部 OK）：

- `rawdump_v15_strings.txt`：sha256 `e3d46a13cb4dce5c6a300a6ac4a111f9033e111a780a5d18d1337ebe9e115d30`。
- `CAPTURE_REPORT.md`：sha256 `dec72555a28f51d031a0f9357997672ed74d4987ad154c90257a4df135bcc2b2`。
- 实机 rawdump 中确认了 `soc:qcom,wb-display@1` 和 `@2` 的 `sde_wb_comp_ops` 绑定，但没有任何 `bound only for dispcc sync_state (full DP disabled)`、`msm_dp_bind_stub` 或 `af54000.qcom,dp_display` 的 probe 记录。
- 实机 rawdump 中 `disp_cc-sun ... sync_state` 成功行数为 0；Cesta 仍出现 `mode2 entry failed ret:-16`、GDSC `0xfa22f802`/`0x4070000` 和后续 panic。
- v15 内核命令行包含 `fw_devlink.strict=1`。

注意：v15 rawdump 中 `sync_state() pending due to` 行总数为 0，且 `disp_cc-sun` 成功行也为 0。这与 v15 CAPTURE_REPORT 的判断一致：**不能把 pending 行消失当作 sync_state 成功**。本轮根因依据是 `fdt.dts` 的时钟依赖、v15 镜像中缺少 `qcom,dp-pll-3nm-v1` 驱动，以及实机没有 DP stub probe 记录。

### 1.2 DP PLL 与 DP display 的 fw_devlink 标准属性审计

审计文件：`out_phase2_boot/phase2c_v16/evidence/analysis/dp_pll_fw_devlink_audit.txt`（脚本同名 `.py`）。

- `qcom,dp_pll@88eb000`（`fdt.dts:41301`，phandle `0x759`）
  - `compatible = "qcom,dp-pll-3nm-v1"`；无 `status` 属性（默认 ok）。
  - `clocks`、`*-supply`、`power-domains`、`interrupt-parent`、`phys`、`iommus`、`interconnects` 及其他已识别的 fw_devlink supplier 属性全部不存在。
  - 因此 DP PLL 自身没有任何 fw_devlink 标准 supplier 依赖。
  - 真实 PLL 驱动源码位于 `msm/dp/dp_pll.c:205`，但 `dp_pll.c` 只在 `CONFIG_DRM_MSM_DP` 开启时编译，完整 DP 仍关闭。
  - v15 的 `msm_drm.ko`、v15 镜像全部模块以及内核 `Image` 中都不存在 `qcom,dp-pll-3nm-v1` 字符串；v15 模块也没有 `dp_pll_driver_probe`。
- `qcom,dp_display@af54000`（`fdt.dts:41307`，phandle `0x752`）
  - `status = "ok"`。
  - `clocks` 共 13 项，supplier 为：`0x43` dispcc（8 项）、`0x36` RPMh clock（1 项）、`0x5d` TCSRCC（1 项）、`0x35` GCC（1 项）、`0x759` DP PLL（`link_parent`、`pixel_parent` 共 2 项）。
  - `*-supply` 共 5 个属性：`dp_phy_gdsc-supply`（`0x66`）、`vdd_mx-supply`（`0x38`）、`vdda_usb-0p9-supply` 与 `vdda-0p9-supply`（均为 `0x349`）、`vdda-1p2-supply`（`0x40`）。
  - `interrupt-parent` 为 `0x756`（`qcom,mdss_mdp@ae00000`，`qcom,sde-kms`）。
  - `power-domains`、`phys`、`iommus`、`interconnects` 及其他已识别的 fw_devlink supplier 属性均不存在。
  - 非 fw_devlink 的自定义引用仅作为背景记录：`qcom,dp-pll`（`0x759`）、`qcom,dp-aux-switch`（`0x516`，disabled）、`qcom,altmode-dev`（`0x456`）、`usb-controller`（`0x541`）、`qcom,ext-disp`（`0x758`）、`usb-phy`（`0x347`，disabled）。这些不是 `of_supplier_bindings` 中的标准 supplier 属性，stub 也不会解引用它们。
  - **唯一未绑定 supplier：`0x759` / `qcom,dp-pll-3nm-v1`。**

其他 supplier 的运行时证据：

| phandle | 节点 | 驱动/运行时证据 |
|---|---|---|
| `0x43` | `disp_cc-sun` | `Registered DISP CC clocks` |
| `0x36` | `qcom,sun-rpmh-clk` | `clk_rpmh` 模块已加载；GCC dispcc 均成功使用 `bi_tcxo` 完成注册 |
| `0x5d` | `qcom,sun-tcsrcc` | `Registered TCSR CC clocks` |
| `0x35` | `qcom,sun-gcc` | `Registered GCC clocks` |
| `0x66` | `qcom,gdsc@150018` | `gdsc_regulator` 模块已加载 |
| `0x38` | `rpmh-regulator-mxlvl/...` | `rpmh_regulator` 已加载；mxlvl 依赖环已由 fw_devlink 修正 |
| `0x349` | `rpmh-regulator-ldod2/...` | `rpmh_regulator` 已加载 |
| `0x40` | `rpmh-regulator-ldog3/...` | `rpmh_regulator` 已加载；ldog3 依赖环已修正 |
| `0x756` | `qcom,sde-kms` | `msm_drm` 已初始化并绑定 WB 组件 |

审计结论标记：`DP_PLL_UNBOUND_COUNT_BEFORE_FIX=1`、`DP_DISPLAY_UNBOUND_SUPPLIER_COUNT=1`、`ONLY_UNBOUND_SUPPLIER=qcom,dp-pll-3nm-v1`、`AUDIT_RESULT=PASS`。

### 1.3 为何这一条依赖会阻塞整条链

`fw_devlink` 在严格模式下要求 consumer 的所有 supplier 都已绑定后才允许 probe。v15 的 DP display 通过 `clocks` 明确引用了 DP PLL；而 DP PLL 没有匹配驱动，因此：

1. `88eb000.qcom,dp_pll` 无法完成 driver probe；
2. `af54000.qcom,dp_display` 因 supplier 未就绪保持 deferred；
3. `msm_dp_bind_stub_probe()` 不会被调用；
4. `disp_cc-sun` 的 DT 消费者集合中缺少 DP display，`disp_cc_sun_sync_state()` 不会执行；
5. `qcom_cc_sync_state()` 内的 `clk_sync_state()` 与 `clk_vdd_proxy_unvote()` 不会运行，boot handoff 时钟/VDD proxy vote 不能被释放。

这解释了为什么 v15 虽然已经绑定 WB1/WB2，仍未出现 `disp_cc-sun sync_state`；也与实机未出现 DP stub probe 记录一致。

## 2. 本轮修复

### 2.1 代码改动

**只修改 `vendor/qcom/opensource/display-drivers/msm/dp/dp_bind_stub.c`。** 功能改动为在 match 表中新增：

```c
static const struct of_device_id msm_dp_bind_stub_match[] = {
    { .compatible = "qcom,dp-display" },
    { .compatible = "qcom,dp-pll-3nm-v1" },
    { }
};
```

- probe 仍为 `dev_info(&pdev->dev, "bound only for dispcc sync_state (full DP disabled)\n"); return 0;`。
- 注释同步为 `qcom,dp-display` 与 `qcom,dp-pll-3nm-v1`，说明它只 claim DP display/PLL 两个平台设备，不访问 DP 硬件、时钟、regulator、DRM、component 或 USB-C。
- `suppress_bind_attrs = true`、`CONFIG_DRM_MSM_DP` 关闭、真实 `dp_pll.c` 未编译等均保持原样。
- 未新增 `MODULE_DEVICE_TABLE`；`msm_drm.ko` 继续由 `modules.load` 显式加载，platform driver 注册时通过自身的 `of_match_table` 完成 OF 匹配，因此 `modules.alias` 保持不变不影响绑定。

### 2.2 补丁

`phase2c_v16_fix.patch`（sha256 `83b1834ad101073b00e38eb6860f2fea23a348a7c6c840277208a0ba76b46c30`）为基于 v15 的增量补丁：1 个文件、2 个 hunk、1 行功能性新增（第二条 compatible），其余为注释同步。补丁已应用到 v15 基线并逐字节比对当前源码，通过。

## 3. 构建结果

使用要求的低内存参数，在 display 目标上执行增量构建：

```text
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 --//build/kernel/kleaf:allow_ddk_unsafe_headers --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers
```

- 结果：`BUILD_RC=0`；Bazel elapsed **49.631 s**（wall 51.447 s）；**3 total actions**（34 action cache hit，1 internal，2 linux-sandbox）。
- 新 `msm_drm.ko`：sha256 `b4e7cfa525485e6ae1470347ec568e3a517445176da9778fc1beb489c1f992fd`，大小 **4,290,296 B**，Build ID `956f32dd7c5f3dc9619011b563171a214146ec8e`。
- v15 旧 `msm_drm.ko`：sha256 `2bab24c110bafdf32a28ff4b55676114f5da793a476f17ac7c0b15ae300ff580`。
- `qcom_va_minidump.ko` 未变：`a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f`。
- 配置：`CONFIG_DRM_SDE_WB` 与 `CONFIG_DRM_MSM_DP_BIND_STUB` 开启；`CONFIG_DRM_MSM_DP` 保持关闭。`msm_drm.cflags` 与 v15 相同（sha256 `fc19eb...`）。
- 构建日志：`out_phase2_boot/phase2c_v16_build.log`（sha256 `4d4027...`）。

## 4. 模块检查

- 新模块包含 `qcom,dp-pll-3nm-v1`、`qcom,dp-display` 以及 DP stub probe 日志字符串；v15 模块不含 `qcom,dp-pll-3nm-v1`。
- `msm_dp_bind_stub_probe`、`dp_display_register/unregister`、`sde_wb_probe/remove/register`、`sde_cesta_resource_disable` 均在。
- 没有 `dp_display_probe`、`dp_pll_driver_probe`、`dp_aux_*`、`T dp_pll` 等完整 DP 符号；`drm_dp_*` 未解析符号数为 0。
- 新模块的未解析符号集合与 v15 **完全一致**（没有新增或减少）。相对 v15D4 的 7 个新增 `drm_*` 符号均已有 GKI/vmlinux provider：`drm_add_modes_noedid`、`drm_framebuffer_remove`、`drm_framebuffer_unregister_private`、`drm_get_format_info`、`drm_helper_hpd_irq_event`、`drm_mode_convert_umode`、`drm_mode_create`。
- v13 FOP `unsigned_offset` 位保留（FOP flags 仍为 `0x20`）；v14 的 `has_smmu`/`CONFIG_QCOM_MEM_BUF_DEV` 修复保留；`qcom_va_minidump.ko` 中的 `display group default enable=1` 字符串保留。
- v15D2 的 display enable/B 诊断字符串和 v15D3/v15D4 的 `SDE_DIAG cesta_fail_snapshot:`、`SDE_DIAG cesta_gdsc_snapshot:` 均保留。
- `sde_cesta.c/.h`、`msm_drv.c`、`msm_smmu.c`、`qcom_va_minidump.c` 的哈希均与 v15/v14 基线一致。

## 5. 镜像与内容

- AVB 镜像：`out_phase2_boot/vendor_boot_618_phase2c_v16_avb.img`，sha256 `e183294eaf35354e599d6e76eb13a5fe50363257fc4ebd5f246a7ee460c62ddd`，大小 100,663,296 B（96 MiB）；AVB `Algorithm: NONE`，`avbtool verify_image` PASS。
- 纯镜像：`out_phase2_boot/phase2c_v16/vendor_boot_618_phase2c_v16.img`，sha256 `310281bc997344442fb8823b6fd7ce7639e03ec7875d2aa0cbf1aa055c26c959`，大小 11,452,416 B；与 AVB 的 Original image size 一致。
- DTB 与原厂一致；fstab、bootconfig 与 v15/v14 一致；bootconfig 7 行，末行为 `androidboot.selinux=permissive`；未携带 `delay_sec=95`。
- ramdisk 194 个文件、187 个 `.ko`；相对 v15 只有 `lib/modules/msm_drm.ko` 变化；`qcom_va_minidump.ko` 不变；`modules.load`、`modules.load.recovery`、`modules.dep`、`modules.alias`、`modules.softdep` 与 v15 逐字节一致。

## 6. 闭包与 QEMU

- standalone closure：187 个模块；merged closure：190 个模块。
- `UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
- standalone 最终集合等于镜像 payload；merged 等于镜像 payload + `vendor_dlkm`；v15 → v16 仅 `msm_drm.ko` 变化。
- QEMU 6.18 normal smoke：**187 PASS / 0 FAIL / 0 Kernel findings**，VERDICT PASS；initramfs 中 `msm_drm.ko`/`qcom_va_minidump.ko` 与镜像哈希一致。
- QEMU 只验证模块加载，不覆盖 display DT、DP PLL/DP display probe、sync_state 或 Cesta 硬件流程。

## 7. 历史保留

- 45 项历史镜像校验全部通过；包含 v15、v15D4、v15D3、v15D2、v14、v13 的 AVB、纯镜像、`vendor_dlkm_618_v7.img` 等。
- v15 AVB `b91d5e75...`、纯镜像 `103f8bf4...`、报告 `53167483...`、最终验证 `f571253d...`、补丁 `f36c7025...` 均保留。
- v15D4 报告/分析/最终验证/补丁/镜像，以及 v15D3、v15D2 报告/验证/补丁和 v15D2 rawdump/KVA 均保留；校验通过。
- v15 旧 stopped 报告仍归档为 `out_phase2_boot/phase2c_v15/evidence/prior_phase2c_v15_report_stopped_20261216.md`（sha256 `5f28dab7...`）。
- 未修改 `sde_cesta.c/.h`、`msm_drv.c`、`sde_power_handle.c`、Cesta mode2 逻辑、`-EBUSY` 处理、timeout/panic、`msm_dss_enable_clk(false)` 的位置、`msm_kgsl.ko`、`vendor_dlkm_618_v7.img` 或历史镜像。

## 8. 限制与真机验收点

### 8.1 当前限制

- 未连接设备、未运行 adb/fastboot、未刷机；未做任何实机测试。
- 不能据此声称 `af54000.qcom,dp_display` 已在实机 probe、`disp_cc-sun sync_state` 已执行或 mode2 已恢复。
- QEMU 仅验证模块加载，不覆盖 DP PLL、DP display、fw_devlink 或 Cesta 硬件。
- 构建是带明确目标的增量构建（3 total actions，34 cache hit），不是全量 clean build；但 target、flags、构建成功状态和最终模块均已核对。

### 8.2 下一轮真机验收点

1. `dmesg` 中同时出现 `88eb000.qcom,dp_pll` 和 `af54000.qcom,dp_display` 的 `bound only for dispcc sync_state (full DP disabled)`；`/sys/bus/platform/drivers/msm_dp_bind_stub/` 下两个设备均已绑定。
2. `dmesg` 中出现 `disp_cc-sun af00000.clock-controller: sync_state` 成功行；不再有 `disp_cc-sun ... sync_state() pending due to`。
3. WB1/WB2 继续绑定成功；`disp_cc-sun` 的消费者集合完整。
4. Cesta mode2 成功，RSCC BIT(12) 成功、GDSC 按预期 collapse；不再出现 `cesta_fail_snapshot` 或 `cesta_gdsc_snapshot` 中的 GDSC 常驻 ON。
5. 不出现 `-16`、timeout 或 panic。若仍失败，保留新的 rawdump/KVA，重点确认 DP PLL/DP display 是否都已 probe、`disp_cc-sun sync_state` 是否真正执行。

## 9. 交付物与哈希

| 交付物 | sha256 |
|---|---|
| `out_phase2_boot/vendor_boot_618_phase2c_v16_avb.img` | `e183294eaf35354e599d6e76eb13a5fe50363257fc4ebd5f246a7ee460c62ddd` |
| `out_phase2_boot/phase2c_v16/vendor_boot_618_phase2c_v16.img` | `310281bc997344442fb8823b6fd7ce7639e03ec7875d2aa0cbf1aa055c26c959` |
| `out_phase2_boot/phase2c_v16/evidence/msm_drm.ko` | `b4e7cfa525485e6ae1470347ec568e3a517445176da9778fc1beb489c1f992fd` |
| `out_phase2_boot/phase2c_v16/evidence/qcom_va_minidump.ko` | `a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f` |
| `phase2c_v16_fix.patch` | `83b1834ad101073b00e38eb6860f2fea23a348a7c6c840277208a0ba76b46c30` |
| `final_verification_phase2c_v16.txt` | `6e807c7a4846675dc34a7228da30d954184d35ab2a7fe2405471ed8da9f35953` |
| `out_phase2_boot/phase2c_v16/evidence/final_verification_phase2c_v16.txt` | `6e807c7a4846675dc34a7228da30d954184d35ab2a7fe2405471ed8da9f35953` |
| `out_phase2_boot/phase2c_v16/evidence/analysis/dp_pll_fw_devlink_audit.txt` | `8b833c706e936474a8644b2327132aa6ae0492ff0439f749e63539108816a6c5` |
| `out_phase2_boot/phase2c_v16/evidence/analysis/dp_pll_fw_devlink_audit.py` | `579c165b2f849575c82ccfc88f7d5b054890ef18ecd78154730c8053eb7515b7` |
| `out_phase2_boot/phase2c_v16/evidence/build_command_v16.txt` | `050ea70751214bd0767d8c4c073bdc0b41697dbcd01548f236ff2f9f635bdc31` |
| `out_phase2_boot/phase2c_v16_build.log` | `4d40272778329adb00a3cb25f8e87e8db4e8c3040530048b39a9eec4bc3187cc` |
| `out_phase2_boot/phase2c_v16/evidence/msm_drm.cflags` | `fc19eb58662a2c0c766d466d78aec2d0e965d117447c1f22429370ff8f297659` |
| `out_phase2_boot/scripts/final_verification_phase2c_v16.sh` | `64d66d4781d15dbe9012b35d6a75ca2be5fb4acd7872a0d1ae1b05113796f2c2` |
| `out_phase2_boot/scripts/package_phase2c_v16.sh` | `982c0c7bdb24f03b148b51c8b0ff9cd8cb00fd1aa3f7e475a8ac3fc34449c579` |

关键日志：

- `out_phase2_boot/phase2c_v16_build.log`
- `out_phase2_boot/phase2c_v16_package.log`
- `out_phase2_boot/phase2c_v16/evidence/phase2c_v16_validation.txt`
- `out_phase2_boot/phase2c_v16/evidence/analysis/dp_pll_fw_devlink_audit.txt`
- `out_phase2_boot/phase2c_v16/evidence/qemu_phase2c_v16_187.log`
- `out_phase2_boot/phase2c_v15_capture/rawdump_v15_strings.txt`

---

最终离线判定：**FINAL_VERIFICATION_V16=PASS**。
本报告仅覆盖离线构建、镜像与验证；**真机验收仍待执行**。
