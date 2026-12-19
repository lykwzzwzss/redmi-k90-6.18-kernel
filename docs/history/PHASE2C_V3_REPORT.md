# Phase 2C-v3 显示 deferred probe 定点修复报告

> 范围：离线构建、打包、校验；**未连接设备、未使用 fastboot、未刷机**。
> 构建参数：`--host_jvm_args=-Xmx2g --lto=none --jobs=2`；未重建其他已通过模块（最终模块集对比仅 `msm_drm.ko` 变化）。

## 1. 结论

- 已确认 v2 真机阻塞点：`msm_drm` 的 `msm_drm_component_dependency_check()` 因 `qcom,sde_cesta` 未 probe 而返回 `-EPROBE_DEFER`。
- 已在 `targets/sun.bzl` 启用 `CONFIG_DRM_SDE_RSC`、`CONFIG_DRM_SDE_CESTA`；`display_modules.bzl` 原有的源文件映射已自动带入 `sde_rsc.c`、`sde_rsc_hw.c`、`sde_rsc_hw_v3.c`、`sde_cesta.c`、`sde_cesta_hw.c`。
- **额外发现并处理了一个会被“隐藏”的 component 依赖**：K90 DT 的 `connectors` 还包括 DP 和两个 WB 节点；本工程最小配置未编译 `sde_wb`/`dp_display`，即使 CESTA 修好，component master 仍会因缺少这些 component 而无法绑定。v3 在 `msm_drv.c` 中按 `CONFIG_DRM_MSM_DP`/`CONFIG_DRM_SDE_WB` 守卫跳过未启用驱动的 connector 匹配；未启用配置时不再阻塞 DSI/SMMU/CESTA。
- DP 不能在当前 GKI Image 下启用：编译可通过 6.18 API 适配，但 modpost 缺少 `drm_dp_*` 符号（GKI `.config` 无 `DRM_DISPLAY_DP_HELPER`，`Module.symvers` 中 `drm_dp_*` 计数为 0）。启用 DP 需要重建 GKI Image，超出本轮“仅重编 msm_drm.ko”约束。WB 保持关闭以维持最小显示配置；尝试补丁保存在证据中。
- 离线结果：`msm_drm.ko` 构建成功；normal/capture 镜像均打包 PASS；闭包 0/0/0/0/0；AVB verify PASS；QEMU 正常版 184 模块 `PASS 184 / FAIL 0 / Kernel findings 0 / VERDICT PASS`。
- 真机验证尚未进行（本轮硬约束）；`sde_cesta` 的运行时 probe 结果、DP/WB 永久关闭后的显示行为仍需真机确认。

## 2. 真机日志与组件依赖解析

### 2.1 真机 v2 35s 日志证据

`out_phase2_boot/phase2c/dmesg_phase2c_v2_35s.log`：

```text
[    1.127491][   T88] msm_drm ae00000.qcom,mdss_mdp: [msm_drm_component_dependency_check:2362] qcom,sde_rscc/qcom,sde_cesta not probed yet
[   11.232431][  T233] msm_drm ae00000.qcom,mdss_mdp: [msm_drm_component_dependency_check:2362] qcom,sde_rscc/qcom,sde_cesta not probed yet
[   11.232782][  T102] spi spi0.0: deferred probe pending: spi: wait for supplier /soc/qcom,mdss_mdp@ae00000/qcom,mdss_dsi_nt37801_wqhd_plus_vid
```

同日志还出现 `dsi_display_dev_probe: resources required for display probe not present: rc=-517`，以及 `sync_state() pending due to af20000.qcom,sde_cesta`。与显示路径一致的直接阻塞点是 CESTA 未 probe。

### 2.2 `connectors` 与组件提供者

对 `k90_annibale_dump/info/fdt.dts` 与 `images/dtbo_b.img` 做 `fdtoverlay` 合并后，主 `mdss_mdp` 的 `connectors` 仍为：

```text
connectors = <0x74d 0x74e 0x74f 0x750 0x751 0x752 0x753>;
```

| phandle | 节点 | compatible | 提供者/配置 | v3 处理 |
|---|---|---|---|---|
| 0x74d | `qcom,dsi-display-primary` | `qcom,dsi-display` | `dsi_display` / `CONFIG_DRM_MSM_DSI` 已开 | 保留 component 匹配 |
| 0x74e | `qcom,smmu_sde_unsec_cb` | `qcom,smmu_sde_unsec` | `msm_smmu` / 已编入 | 保留 component 匹配 |
| 0x74f | `qcom,smmu_sde_sec_cb` | `qcom,smmu_sde_sec` | `msm_smmu` / 已编入 | 保留 component 匹配 |
| 0x750 | `qcom,wb-display@1` | `qcom,wb-display` | `sde_wb` / v3 未启用 | 配置关闭时跳过匹配 |
| 0x751 | `qcom,wb-display@2` | `qcom,wb-display` | `sde_wb` / v3 未启用 | 配置关闭时跳过匹配 |
| 0x752 | `qcom,dp_display@af54000` | `qcom,dp-display` | `dp_display` / v3 未启用 | 配置关闭时跳过匹配 |
| 0x753 | `qcom,sde_cesta@0x0af30000` | `qcom,sde-cesta` | `sde_cesta` / v3 已启用 | 保留 component 匹配 |

关键事实：

- 主 DTB 与 overlay 合并结果中**没有独立的 `qcom,sde_rscc` 节点**；只有 `qcom,sde_cesta@0x0af30000`。报错文本中的 `qcom,sde_rscc` 是 `msm_drm_component_dependency_check()` 的通用节点名匹配之一。
- `msm_drm_component_dependency_check()` 只检查名为 `qcom,sde_rscc` 或 `qcom,sde_cesta` 的 connector 的 `platform_get_drvdata()`；K90 实际命中的是 CESTA。
- `add_display_components()` 会把 `connectors` 中**所有** phandle 都 `component_match_add()`。因此只启用 CESTA 而不处理 DP/WB，会出现“CESTA 已 probe，但 component master 仍一直等 DP/WB”的次生阻塞。
- RSC 驱动已按要求编入，但 K90 DT 没有 `qcom,sde-rsc`/`qcom,sde-rsc-rpmh` 节点，因此 RSC 平台驱动虽注册、不会绑定平台设备；CESTA 才是此 DT 的 RSCC/电源控制提供者。

### 2.3 UBWC、SMMU proxy、HW fence 硬依赖核对

| 检查项 | 源码/产物核对结果 | 处置 |
|---|---|---|
| `qcom_ubwc_config_get_data()` / `ubwc_cfg_data` | display-drivers 目录 grep 0 引用；v3 `msm_drm.ko` 无相关 undefined symbol | 无硬依赖，无需处理 |
| `CONFIG_SMMU_PROXY` | 仅 `sde_kms.c` 等少数点用 `IS_ENABLED(CONFIG_SMMU_PROXY)` 守卫；sun 未启用，模块未引用 `smmu_proxy_*` 符号 | 非基本 SDE/DSI 必需；无组件匹配依赖，无需处理 |
| `CONFIG_QTI_HW_FENCE` / `hw_fence` | 由 `CONFIG_QTI_HW_FENCE` 守卫；`sde_power_handle.c` 读取 `qcom,hw-fence-sw-version`，rc 或值为 0 即关闭；v3 无相关 undefined symbol | 无硬依赖，无需处理 |
| `smmu_proxy_dlkm` | 已在 v2 模块集中；与 msm_drm 显示基本路径无未解析符号关系 | 保持现状 |

`nm -u msm_drm.ko` 对 `smmu_proxy|hw_fence|ubwc|drm_dp|dp_display|sde_wb_probe|sde_wb_register` 的计数为 **0**。

## 3. 修复内容与 6.18 适配

### 3.1 `targets/sun.bzl`

```diff
 config_options = [
     "CONFIG_DRM_MSM_SDE",
     "CONFIG_SYNC_FILE",
     "CONFIG_DRM_MSM_DSI",
     "CONFIG_DSI_PARSER",
+    "CONFIG_DRM_SDE_RSC",
+    "CONFIG_DRM_SDE_CESTA",
     "CONFIG_QCOM_MDSS_PLL",
```

- DP/WB 未加入配置；其组件匹配在 `msm_drv.c` 中按配置守卫跳过。
- 源文件无需手工追加：`display_modules.bzl` 的 `config_srcs` 已包含 RSC/CESTA 对应源文件，配置开启后自动进入 `msm_drm.ko`。

### 3.2 `msm/msm_drv.c`：未启用 connector 的 component 匹配

仅在 `qcom,sde-kms` 的 `connectors` 遍历中增加配置守卫：

- `CONFIG_DRM_MSM_DP` 关闭时，跳过 `qcom,dp-display`/`qcom,edp-display` 节点；
- `CONFIG_DRM_SDE_WB` 关闭时，跳过 `qcom,wb-display` 节点；
- 跳过的节点执行 `of_node_put()`；DSI、SMMU、CESTA 仍全部加入 component 匹配。
- 以后若启用 DP/WB，无需改动这里，匹配会自动恢复。

### 3.3 RSC / CESTA 的 6.18 API 适配

- `msm/sde_rsc.c`：`sde_rsc_remove`、`sde_rsc_rpmh_remove` 返回类型由 `int` 改为 `void`（Linux 6.18 `platform_driver.remove` 签名）；移除对应 `return 0`。
- `msm/sde_cesta.c`：`sde_cesta_remove` 返回类型改为 `void`，移除 `return 0`。
- 为满足 OF modalias 核对，新增 `MODULE_DEVICE_TABLE(of, ...)`：
  - `sde_rsc.c`：`dt_match`（`qcom,sde-rsc`）与 `sde_rsc_rpmh_match`（`qcom,sde-rsc-rpmh`）；
  - `sde_cesta.c`：`dt_match`（`qcom,sde-cesta`）。
- 这些适配不改动 probe/component_add 逻辑；`sde_rsc_probe`、`sde_cesta_probe`、`sde_cesta_register` 等符号均在最终模块中。

### 3.4 尝试启用 DP/WB 的记录（最终回退）

最初按“connectors 全部提供者”思路尝试同时启用 DP、WB、RSC、CESTA，遇到并修复了以下 6.18 API 差异：

- `drm_bridge_funcs.attach` 新签名多 `struct drm_encoder *` 参数；
- `platform_driver.remove` 新签名为 `void (*)(struct platform_device *)`（DP/WB/RSC/CESTA 多处）；
- `drm_get_format_info()` 新签名改为 `(dev, pixel_format, modifier)`，且 `mode_cmd.modifier` 为数组，需传 `mode_cmd.modifier[0]`。

DP 代码编译通过后，modpost 报出 10+ 个 `drm_dp_*` 未定义符号：

```text
ERROR: modpost: "drm_dp_aux_register" [msm_drm.ko] undefined!
ERROR: modpost: "drm_dp_dpcd_read" [msm_drm.ko] undefined!
ERROR: modpost: "drm_dp_channel_eq_ok" [msm_drm.ko] undefined!
```

核对 GKI 6.18 `.config`：`CONFIG_DRM=y`，但没有 `CONFIG_DRM_DISPLAY_HELPER`/`CONFIG_DRM_DISPLAY_DP_HELPER`；`Module.symvers` 中 `drm_dp_*` 计数为 0。**结论：当前 GKI Image 不支持把 DP 编入 msm_drm.ko 后再由内核提供符号；启用 DP 必须重建 GKI Image。**

因此最终方案保持 DP/WB 关闭、恢复其源码（`cmp` 验证与备份逐字节一致），仅保留 RSC/CESTA 必需适配；DP/WB 尝试补丁另存，便于后续内核支持 DP 后复用。

## 4. 构建产物核对

构建目标：`//vendor/qcom/opensource/display-drivers:sun_perf_display_drivers`（仅显示目标）。

```text
tools/bazel --host_jvm_args=-Xmx2g build \
  //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers \
  --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group
```

- 最终构建：`Build completed successfully`，`Elapsed time: 26.095s`，`BUILD_RC=0`。
- 新 `msm_drm.ko`：

| 项目 | v2 | v3 |
|---|---|---|
| SHA256 | `d2897957d76509428ca785bec74ffa6edc7f3317d9fd700cbfd964c2a67b88c2` | `5fceaca390f7360beeadd9c6c66e37164eb327a54b3afca7b0856bde63f688b3` |
| 大小 | 4,030,336 | 4,155,312 |
| modinfo depends | `qcom-scm,pinctrl-msm,clk-qcom,qcom_iommu_util,pm8941-pwrkey` | 相同 |

### 4.1 OF modalias / 符号

最终打包的 `msm_drm.ko` `.modinfo`：

```text
alias=of:N*T*Cqcom,sde-rsc
alias=of:N*T*Cqcom,sde-rscC*
alias=of:N*T*Cqcom,sde-rsc-rpmh
alias=of:N*T*Cqcom,sde-rsc-rpmhC*
alias=of:N*T*Cqcom,sde-cesta
alias=of:N*T*Cqcom,sde-cestaC*
```

符号（`nm`）：

```text
t sde_cesta_probe
T sde_cesta_register
t sde_rsc_probe
T sde_rsc_register
T sde_rsc_rpmh_register
```

节点名字符串仍在模块中：

```text
qcom,sde_cesta
qcom,sde_rscc
qcom,sde-cesta
qcom,sde-rsc
qcom,sde-rsc-rpmh
```

说明：OF modalias 来自 compatible 字符串（`qcom,sde-cesta`、`qcom,sde-rsc`、`qcom,sde-rsc-rpmh`），不是 DT 节点名。K90 没有 `qcom,sde_rscc` 节点；`msm_drm_component_dependency_check()` 使用的节点名字符串 `qcom,sde_rscc`/`qcom,sde_cesta` 确实在最终模块中，但不存在也不应伪造一个 `qcom,sde_rscc` 的 compatible modalias。

### 4.2 模块集变化

```text
variant=normal v2_modules=184 v3_modules=184 changed=1 added=0 removed=0
  CHANGED msm_drm.ko
variant=capture v2_modules=185 v3_modules=185 changed=1 added=0 removed=0
  CHANGED msm_drm.ko
v3 normal_vs_capture: only_in_capture=['k90_boot_dumper.ko']; changed_common=[]
```

即仅 `msm_drm.ko` 发生变化；其他模块与 v2 一致。

## 5. 打包与镜像 SHA256

| 变体 | 纯 vendor_boot | 96 MiB AVB | 大小 |
|---|---|---|---|
| normal | `out_phase2_boot/vendor_boot_618_phase2c_v3.img` | `out_phase2_boot/vendor_boot_618_phase2c_v3_avb.img` | 100,663,296 |
| capture | `out_phase2_boot/vendor_boot_618_phase2c_v3_capture.img` | `out_phase2_boot/vendor_boot_618_phase2c_v3_capture_avb.img` | 100,663,296 |

**AVB 镜像 SHA256：**

```text
0b1b436db3dfe3efb9b8e13461929f0390f575b5522978dad20366a7392d9089  out_phase2_boot/vendor_boot_618_phase2c_v3_avb.img
88a1a0909d46cd8b3f81482e2c4ffc8e26bd43645ab60a811ab1381f5103f4e4  out_phase2_boot/vendor_boot_618_phase2c_v3_capture_avb.img
```

**纯镜像 SHA256：**

```text
f758e5bb2455f6dc9175461d2b75cbc253ec5762bca3e0565ed2305783c6650d  out_phase2_boot/vendor_boot_618_phase2c_v3.img
e341d71f334419ac52b09fed34cc999781d2fdcbf48f4191d0f6becb94ada30e  out_phase2_boot/vendor_boot_618_phase2c_v3_capture.img
```

- normal：184 模块，无 dumper，`modules.load` 首行 `boottime.ko`；
- capture：185 模块，`modules.load` 首行 `k90_boot_dumper.ko`，`k90_boot_dumper` 恰 1 次；
- capture vendor cmdline：`k90_boot_dumper.delay_sec=75`；
- bootconfig 7 行，末行 `androidboot.selinux=permissive`；
- dtb / bootconfig / vendor ramdisk 均与 stock 或 staging 比对 PASS。

**旧镜像保留（未覆盖）：**

```text
v2 normal : 3364524f54212c7e53315d1c267ec4deac29cb956f8a5fa7f7b0a3ea41711c7d
v2 capture: 515fd553bb5a2ddba3b30b853d0a6dbf2ceb0efa9789d79b6c36dbaa5b98be52
v1 normal : 466638d43acd1ecff1660fe6d50a44efc22b0877aa4c76366bd15fa256202af0
v1 capture: 7f282badc5b7ed0b67ff912c71d64dd46f44bf024019c1152ffdee1abb16f94d
```

## 6. 离线验证

- 闭包（normal 184 / capture 185）：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
- AVB：两份均 `verify_image` PASS（NONE vbmeta + sha256）；AVB info：96 MiB、NONE、sha256、Partition Name vendor_boot、fingerprint 正确。
- QEMU 正常版 184 模块：

```text
Smoke completed : True
Modules PASS    : 184
Modules FAIL    : 0
Kernel findings : 0
VERDICT: PASS
```

  QEMU 无显示设备节点，只能验证模块加载/依赖/符号和基础内核一致性；**不能替代真机 display probe**。

## 7. 残余风险与真机确认点

1. 未做真机启动验证（硬约束）。上机后应首先确认：
   - `sde cesta index:... probed successfully`；
   - 不再出现 `msm_drm_component_dependency_check ... not probed yet`；
   - `dsi_display_dev_probe` 的 `rc=-517` 消失，DSI/panel 成功绑定；
   - `spi0.0`（Goodix）不再因 `qcom,mdss_mdp`/`qcom,mdss_dsi_*` supplier 缺失而 deferred。
2. `sde_cesta_probe()` 依赖 `qcom,disp-crm` 设备、`rscc`/`wrapper`/`disp_cc`/`scc_*` 寄存器、电源域/regulator、`xo` 时钟、interconnect。DT 中这些资源存在，但本次仅离线核对；若其中任一资源在真机不可用，CESTA probe 仍可能失败并继续阻塞显示。
3. RSC 驱动虽已编入并有 OF modalias，但 K90 DT 没有对应 RSC 节点；其平台驱动不会绑定设备。这是 DT 决定的预期行为，不是本次构建遗漏。
4. DP 与 WB 仍未启用：DP 需要 GKI Image 提供 DRM DP helper（当前没有 `drm_dp_*` 导出）；WB 为保持最小配置未编入。`msm_drv.c` 的配置守卫会跳过其 connector 匹配，因此不影响 DSI/SMMU/CESTA 的 master 绑定，但 DP/WB 功能本身不可用。
5. 若后续需要 DP，处理顺序应为：先在 GKI Image 中启用 DRM display/DP helper（或提供等价导出）并重建内核；再在 `sun.bzl` 打开 `CONFIG_DRM_MSM_DP`（以及需要时的 `CONFIG_DRM_MSM_DP_MST`），复用证据中的 DP 尝试补丁；WB 同理打开 `CONFIG_DRM_SDE_WB`。

## 8. 证据路径

- 源码补丁：`out_phase2_boot/phase2c_v3/evidence/phase2c_v3_display_fix.patch`
- DP/WB 尝试补丁（已回退）：`out_phase2_boot/phase2c_v3/evidence/phase2c_v3_dp_wb_enable_attempt.patch`
- 组件解析证据：`out_phase2_boot/phase2c_v3/evidence/component_dependency_analysis.txt`、`connector_analysis.txt`
- 构建适配记录：`out_phase2_boot/phase2c_v3/evidence/build_adaptation_notes.txt`
- 最终构建日志：`out_phase2_boot/evidence/build/phase2c_v3_display_build.log`
- 打包日志：`out_phase2_boot/phase2c_v3_package_normal.log`、`out_phase2_boot/phase2c_v3_package_capture.log`
- 最终校验：`final_verification_phase2c_v3.txt`、`out_phase2_boot/phase2c_v3/evidence/final_verification_phase2c_v3.txt`
- QEMU 日志：`out_phase2_boot/phase2c_v3/normal/evidence/qemu_phase2c_v3_184.log`
- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v3.sh`
- 校验脚本：`out_phase2_boot/scripts/final_verification_phase2c_v3.sh`
