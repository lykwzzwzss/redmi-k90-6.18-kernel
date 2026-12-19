# Phase 2C-v4 CESTA 延迟重试修复报告

> 范围：离线修复、增量构建、重打包、离线校验；**未连接设备、未使用 fastboot、未刷机**。
> 构建参数：`--host_jvm_args=-Xmx2g --lto=none --jobs=2`；仅增量重编 `msm_drm.ko`，其余 183/184 个模块未变。

## 1. 结论

- v3 75s 真机日志确认：`sde_cesta_probe()` 在 `crm_get_device("disp_crm")` 返回 `-ENODEV` 时，沿用了此前 `of_property_match_string()` 的正数返回值 `6` 作为 `ret`，导致 `sde_cesta` probe 以错误码 6 失败且不再重试。
- v4 在该分支显式设置 `ret = -EPROBE_DEFER`，并修正 `of_icc_get()` 等失败路径以及 `xo` 时钟、电源使能和 `fail:` 兜底路径，确保所有 `goto fail` 均返回负 errno。
- 仅 `sde_cesta.c` 修改；新 `msm_drm.ko` SHA256：`96d42aef7daa3bf7e1aed2594798ff35d9cbdae78a10bc14bedd585efdf9fb0e`。
- 两份 96 MiB AVB 镜像已生成；normal 184 模块、capture 185 模块且 dumper 第 1 行、`delay_sec=95`；闭包 0 错误；AVB verify PASS；QEMU 正常版 `184 PASS / 0 FAIL / 0 Kernel findings / VERDICT PASS`。
- 真机验证未进行（硬约束）；需确认 `crm-v2` 完成 probe 后 `sde_cesta` 能在 deferred probe 重试中成功。

## 2. 根因

v3 75s 日志（`out_phase2_boot/phase2c/dmesg_phase2c_v3_75s.log`）：

```text
1338:[    0.682828] init: Loading module /lib/modules/crm-v2.ko
1350:[    0.686542] init: Loaded kernel module /lib/modules/crm-v2.ko
2012:[    1.117746][sde_cesta:sde_cesta_probe:1253] [sde error cesta]get crm_dev failed:-19
2013:[    1.117922] sde_cesta af20000.qcom,sde_cesta: probe with driver sde_cesta failed with error 6
2055:[    1.123764] msm_drm ... [msm_drm_component_dependency_check] qcom,sde_rscc/qcom,sde_cesta not probed yet
```

`sde_cesta_probe()` 中此前最后一次 `ret` 赋值来自：

```c
ret = of_property_match_string(pdev->dev.of_node, "interconnect-names",
				DATA_BUS_SW_CLIENT_0_NAME);
```

该调用成功时返回匹配索引（本机为 `6`）。随后 `crm_get_device("disp_crm")` 因 `crm-v2` 尚未完成 probe 返回 `-ENODEV`，原分支只打印日志并 `goto fail`，没有给 `ret` 赋值，于是 probe 返回 `6`。核心只对 `-EPROBE_DEFER` 进行延迟重试，正数 6 被当作永久失败，CESTA 不再探测，`msm_drm_component_dependency_check()` 持续阻塞显示和触摸。

## 3. 修复内容

### 3.1 核心 diff

```diff
-		SDE_ERROR_CESTA("of_icc_get failed for %s, ret:%ld\n",
-					bus_name, PTR_ERR(path));
+		ret = IS_ERR(path) ? PTR_ERR(path) : -ENODEV;
+		SDE_ERROR_CESTA("of_icc_get failed for %s, ret:%d\n",
+					bus_name, ret);
```

```diff
 	if (IS_ERR_OR_NULL(cesta->crm_dev)) {
 		SDE_ERROR_CESTA("get crm_dev failed:%ld\n", PTR_ERR(cesta->crm_dev));
 		cesta->crm_dev = NULL;
+		ret = -EPROBE_DEFER;
 		goto fail;
 	}
```

其余同步修正：

- 三个 `of_icc_get()` 失败分支全部先给 `ret` 赋值为 `PTR_ERR(path)`；若返回 `NULL` 则使用 `-ENODEV`，避免 `PTR_ERR(NULL)==0`。
- 在 `pm_runtime_get_sync()`/`regulator_enable()` 分支前显式 `ret = 0`，避免该处沿用先前的正数索引；实际调用失败时仍返回负 errno。
- `devm_clk_get(dev, "xo")` 失败分支设置 `ret = PTR_ERR(xo_clk)`；若为 `-EPROBE_DEFER` 会自然传播。
- `fail:` 增加兜底：`if (ret >= 0) ret = -EINVAL;`，保证任何遗漏路径也不会把 0 或正数当错误码返回。
- 完整补丁：`out_phase2_boot/phase2c_v4/evidence/phase2c_v4_sde_cesta_probe_defer.patch`；SHA256 `c8ba4c277ff7ad26cf6ede1bbc64b67f279343f6278bab3b6a2947af78a7189a`。

### 3.2 `sde_cesta_probe()` 的 `goto fail` 全路径审计

| fail 路径 | `ret` 处理 | 结果 |
|---|---|---|
| `sde_power_resource_init()` 失败 | 使用其返回值 | 负 errno |
| `msm_dss_ioremap_byname()` 失败（rscc/wrapper/disp_cc） | 使用其返回值 | 负 errno |
| `scc_*` ioremap 失败 | 容忍并显式 `ret = 0`，不跳转 fail | 不返回错误 |
| `of_property_match_string()` 失败（数据/空闲/sw client） | 已在 `ret < 0` 时跳转 | 负 errno |
| 三个 `of_icc_get()` 失败 | 新增 `ret = PTR_ERR(path)` 或 `-ENODEV` | 负 errno，可传播 `-EPROBE_DEFER` |
| `crm_get_device("disp_crm")` 失败 | 新增 `ret = -EPROBE_DEFER` | 触发 deferred probe 自动重试 |
| `pm_runtime_get_sync()`/`regulator_enable()` 失败 | 进入前 `ret = 0`，调用失败为负 | 不会沿用正数 |
| `devm_clk_get("xo")` 失败 | 新增 `ret = PTR_ERR(xo_clk)` | 负 errno |
| `component_add()` 失败 | 使用其返回值 | 负 errno |
| `fail:` 标签 | `ret >= 0` 时强制改为 `-EINVAL` | 最终保证负 errno |

## 4. 构建结果

构建命令：

```text
tools/bazel --host_jvm_args=-Xmx2g build \
  //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers \
  --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group
```

- 增量构建成功：`Elapsed time: 40.334s`，`3 total actions`，`BUILD_RC=0`。
- 仅 `msm_drm.ko` 发生变化：

| 项目 | v3 | v4 |
|---|---|---|
| SHA256 | `5fceaca390f7360beeadd9c6c66e37164eb327a54b3afca7b0856bde63f688b3` | `96d42aef7daa3bf7e1aed2594798ff35d9cbdae78a10bc14bedd585efdf9fb0e` |
| 大小 | 4,155,312 | 4,155,264 |

- 模块集对比：normal 184→184、capture 185→185，均仅 `msm_drm.ko` 变化；`msm_drm.ko` 的 modinfo depends 仍为 `qcom-scm,pinctrl-msm,clk-qcom,qcom_iommu_util,pm8941-pwrkey`。

## 5. 镜像与 SHA256

| 变体 | 纯镜像 | 96 MiB AVB |
|---|---|---|
| normal | `out_phase2_boot/vendor_boot_618_phase2c_v4.img` | `out_phase2_boot/vendor_boot_618_phase2c_v4_avb.img` |
| capture | `out_phase2_boot/vendor_boot_618_phase2c_v4_capture.img` | `out_phase2_boot/vendor_boot_618_phase2c_v4_capture_avb.img` |

**AVB 镜像 SHA256：**

```text
40537acaae667ceefcac4a4f34cdeb062e5a631edc2a3efd4802644b0348ac65  out_phase2_boot/vendor_boot_618_phase2c_v4_avb.img
1af1802fa0b7ac174b09d2818490a0b22354c6c4a5659c1bbe9df5711476ac77  out_phase2_boot/vendor_boot_618_phase2c_v4_capture_avb.img
```

**纯镜像 SHA256：**

```text
dddd715a696fec1997c55906f9fe3111d7f24abec14f5ffc9705f9f5db4b61f2  out_phase2_boot/vendor_boot_618_phase2c_v4.img
6a7da290bf4a4459b03b22b0c7fadfc47c0e4267487f881b276be020709a2942  out_phase2_boot/vendor_boot_618_phase2c_v4_capture.img
```

- normal：184 模块，无 dumper；
- capture：185 模块，`modules.load` 首行 `k90_boot_dumper.ko`，`k90_boot_dumper.delay_sec=95`；
- 两份 AVB 均为 100,663,296 字节，Algorithm NONE，sha256，fingerprint 正确；
- v3、v2 镜像均未覆盖，哈希复核一致。

## 6. 离线校验

- 闭包：normal 184 / capture 185，`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
- AVB `verify_image`：normal/capture 均 PASS（NONE vbmeta + sha256）。
- QEMU 正常版：`Smoke completed: True / Modules PASS: 184 / Modules FAIL: 0 / Kernel findings: 0 / VERDICT: PASS`。
- QEMU 无显示设备节点，不能验证 CESTA probe 的运行时延迟重试。

## 7. 残余风险

1. 未做真机验证（硬约束）。上机后应确认：`sde_cesta` 不再打印 `probe ... failed with error 6`；`crm-v2` 完成 probe 后出现 `sde cesta index:... probed successfully`；`msm_drm_component_dependency_check` 不再阻塞；DSI/panel 与 `spi0.0` 触摸解除 deferred。
2. v4 只负责“等待 disp_crm 并重试”。若 `crm-v2` 本身永久无法完成 probe（或 `disp_crm` 设备始终不注册），`sde_cesta` 会持续返回 `-EPROBE_DEFER`，显示仍不亮；这需要在真机日志中确认 `crm-v2`/`disp_crm` 的 probe 结果。
3. DP/WB 的启用状态与 v3 相同（仍未启用，component 匹配由配置守卫跳过）；本轮未改变。

## 8. 交付物与证据

- 补丁：`out_phase2_boot/phase2c_v4/evidence/phase2c_v4_sde_cesta_probe_defer.patch`
- ret 审计：`out_phase2_boot/phase2c_v4/evidence/cesta_probe_ret_audit.txt`
- 构建日志：`out_phase2_boot/evidence/build/phase2c_v4_display_build.log`
- 最终校验：`final_verification_phase2c_v4.txt`、`out_phase2_boot/phase2c_v4/evidence/final_verification_phase2c_v4.txt`
- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v4.sh`
- 校验脚本：`out_phase2_boot/scripts/final_verification_phase2c_v4.sh`
- QEMU 日志：`out_phase2_boot/phase2c_v4/normal/evidence/qemu_phase2c_v4_184.log`
