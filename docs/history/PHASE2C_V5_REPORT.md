# Phase 2C-v5 CRM 根因修复与极简 vendor_dlkm 报告

> 范围：离线修复、增量构建、重打包、离线校验；**未连接设备、未使用 fastboot、未刷机**。
> 构建参数：`--host_jvm_args=-Xmx2g --lto=none --jobs=2`；仅重编 `crm-v2.ko` 与 `msm_drm.ko`，其余 182/183 个模块未变。

## 1. 结论

- **CRM 根因不是 crm-v2 未 probe，也不是 DT 父节点没有创建子设备。** 真正原因是 display 驱动编译时未启用 `CONFIG_QCOM_CRM_V2`，`soc-repo/include/soc/qcom/crm.h` 因此选用 static inline stub `crm_get_device()`，它固定返回 `ERR_PTR(-ENODEV)`；`msm_drm`（含 `sde_cesta`）调用的就是这个 stub，所以日志一直为 `get crm_dev failed:-19`。
- v4 的 `msm_drm.ko` 没有 `UND crm_get_device`，`modinfo` depends 也没有 `crm-v2`；v5 修复后 `UND crm_get_device=1`，depends 增加 `crm-v2`。这不是运行时探测差异，而是编译期调用被内联成 stub 的直接证据。
- 修复：`targets/sun.bzl` 增加 `CONFIG_QCOM_CRM_V2`；`display_modules.bzl` 增加 `CONFIG_QCOM_CRM_V2 -> //soc-repo:sun_perf/drivers/soc/qcom/crm-v2` 的 config_dep（仅开 config 会导致 modpost 报 `crm_get_device` 等未定义）；`crm-v2.c` 增加 `crm_probe` 入口及各失败点的 `dev_info/dev_err` 日志（成功路径 `return 0` 为等价明确化），未改变实质逻辑。
- 极简 6.18 `vendor_dlkm` 已生成：仅含空模块 `k90_dlkm_ready.ko` 及 4 个模块元数据文件，纯 EROFS 8192 字节（2×4096 块、lz4hc），`fsck.erofs` 通过；用于让 `vendor_modprobe` 成功完成并设置 `vendor.all.modules.ready`，避开 stock 6.6 模块与 6.18 不匹配造成的 init 等待死锁。
- fstab 只删除 vendor_dlkm 两行的 `,avb=vbmeta`（第 75、76 行），其余行逐字节不变；其余分区仍保留 AVB。
- 两份 96 MiB AVB `vendor_boot` 已生成：normal 184 模块、capture 185 模块且 dumper 首行、`delay_sec=95`；闭包 0 错误；AVB `verify_image` PASS；QEMU normal `184 PASS / 0 FAIL / 0 Kernel findings / VERDICT PASS`。
- 本轮未做真机验证。下一次真机启动应以新增的 `crm_probe:` 日志确认 `disp_crm` 是否注册成功。

## 2. CRM 根因与证据

### 2.1 症状与错误码来源

此前真机日志中的关键路径是：

```text
[sde error cesta]get crm_dev failed:-19
sde_cesta ... probe with driver sde_cesta failed with error 6
```

`sde_cesta_probe()` 调用 `crm_get_device("disp_crm")`。-19 是 `-ENODEV`。v4 已在 `sde_cesta` 中把该失败改为 `-EPROBE_DEFER` 并补齐其他失败路径，但如果调用方在编译期就绑定了 stub，则无论 crm-v2 是否 probe 成功，调用都只会返回 `-ENODEV`，deferred probe 也没有可用设备可等待。

`soc-repo/include/soc/qcom/crm.h` 的条件非常直接：

```c
#if IS_ENABLED(CONFIG_QCOM_CRM) || IS_ENABLED(CONFIG_QCOM_CRM_V2)
/* 真实实现，使用 crm_get_device() 导出符号 */
#else
static inline const struct device *crm_get_device(const char *name)
{ return ERR_PTR(-ENODEV); }
#endif
```

v4 display 的配置只有 `CONFIG_DRM_SDE_CESTA`，没有 `CONFIG_QCOM_CRM_V2`，因此整套 display 编译单元都落到了 stub 分支。

### 2.2 编译产物证据（v4 → v5）

| 检查项 | v4 `msm_drm.ko` | v5 `msm_drm.ko` |
|---|---:|---:|
| `UND crm_get_device` | 0 | 1 |
| modinfo depends | `qcom-scm,pinctrl-msm,clk-qcom,qcom_iommu_util,pm8941-pwrkey` | `qcom-scm,pinctrl-msm,clk-qcom,crm-v2,qcom_iommu_util,pm8941-pwrkey` |
| SHA256 | `96d42aef7daa3bf7e1aed2594798ff35d9cbdae78a10bc14bedd585efdf9fb0e` | `a06badf7c22078b15418a4ed233b8c640d7a5768deb5e9bafcf844b2fad09ccf` |
| 大小 | 4,155,264 | 4,167,808 |

`crm-v2.ko`：

| 检查项 | v4 | v5 |
|---|---|---|
| SHA256 | `58f551650093f6046fc2a35437e4dcd394e02b775f79d8af143628d31975c9d5` | `f00e410fc44b072ac31dfc38f4cd7f8bffdaae17dddb313c8254e0ed6b92381a` |
| 大小 | 75,520 | 76,448 |
| of alias | `qcom,disp-crm-v2` | `qcom,disp-crm-v2`（未变） |

完整证据见 `out_phase2_boot/phase2c_v5/evidence/crm_root_cause_evidence.txt`；其中包含 `readelf -sW`/`modinfo`、crm 匹配别名、`crm_probe` 日志字符串以及 `crm.h` 的 stub 条件。

### 2.3 DT 与 of-platform 审计

stock vendor_boot DTB 中：

| 项目 | 值 |
|---|---|
| 节点路径 | `/soc/crm@af21000` |
| label | `disp_crm` |
| compatible | `qcom,disp-crm-v2` |
| 父节点 | `/soc`，compatible = `simple-bus` |
| 父节点/本节点 status | 均未设置为 disabled，节点可用 |
| 是否位于 rpmh-rsc 下 | 否 |
| reg / interrupts | 6 组 reg（base/crm_b/crm_b_pt/crm_c/crm_v/common）、6 个中断（disp_crm_drv0..5） |
| clocks | `<&dispcc 6>`（disp_cc_mdss_ahb_clk） |

`/soc` 是标准 `simple-bus`，其子节点由 of_platform 默认 populate 路径创建；`crm@af21000` 不是 `rpmh-rsc` 的子节点，也没有被父节点 disabled，因此不存在“父节点未调用 `of_platform_populate` 导致设备未创建”的问题。`disp_crm` 这个 label 也正是 `sde_cesta` 查找 `disp_crm` 时使用的名字。

### 2.4 crm-v2 驱动与 probe 审计

- `crm_drv_match[]` 包含 `qcom,disp-crm-v2 -> disp_crm_desc_v2`，并带有 `MODULE_DEVICE_TABLE(of, crm_drv_match)`；v5 `.modinfo` 中仍有 `alias=of:N*T*Cqcom,disp-crm-v2`。
- `crm_driver` 通过 `module_platform_driver(crm_driver)` 注册，`.probe = crm_probe`，`.of_match_table = crm_drv_match`；of-platform 注册本身正确。
- `crm_probe()` 按名称获取 6 组资源、6 个 IRQ、读取 `CRM_ENABLE`，然后执行 `crm_probe_drvs()` / `crm_probe_get_irqs()`；v5 在入口、match data、资源、`CRM_ENABLE`、drvs、irqs 失败以及注册成功处均有日志。
- `crm-v2.c` 没有显式 `clk_get()`/`clk_enable()` 调用，时钟属性保持 stock 6.6/6.18 一致状态；本轮未增加时钟操作，以免在未确认硬件状态前引入新变量。
- 6.6 与 6.18 的 `crm-v2.c` 主要为同一实现；未发现会导致匹配失败或 probe 返回 -ENODEV 的代码差异。

因此，`-ENODEV` 的确定性来源是 display 侧编译为 stub；crm-v2 的运行时 probe 结果仍需下一次真机日志确认。新增日志会直接区分 `disp_crm registered` 与 `resources failed`、`disp_crm not enabled`、`drvs failed`、`irqs failed`。

### 2.5 修复内容

1. `vendor/qcom/opensource/display-drivers/targets/sun.bzl`：config 增加 `CONFIG_QCOM_CRM_V2`。
2. `vendor/qcom/opensource/display-drivers/display_modules.bzl`：`msm_drm` 的 `config_deps` 增加：

```python
"CONFIG_QCOM_CRM_V2" : [
    "//soc-repo:sun_perf/drivers/soc/qcom/crm-v2",
],
```

   仅开 config 时，能够编出调用真实 `crm_get_device` 的 `msm_drm.ko`，但 modpost 会因 `crm_get_device` / `crm_write_pwr_states` / `crm_write_perf_ol` 等符号未定义而失败；加入 config_dep 后同时获得头文件和模块依赖，最终构建成功。
3. `soc-repo/drivers/soc/qcom/crm-v2.c`：增加 `dev_info/dev_err` 日志，包括 entry、alloc、match data、resources、`CRM_ENABLE`、drvs、irqs、registered；并将末尾成功路径的 `return ret` 明确为 `return 0`（此前最后一步成功时 `ret` 已为 0，语义等价）。没有改变资源、IRQ、时钟或注册流程。

补丁：`out_phase2_boot/phase2c_v5/evidence/phase2c_v5_crm_display.patch`（SHA256 `55574d3a64ba30959608999e30206b5532c115c9a1aedbd65276a07855ea8a83`）。

### 2.6 构建结果

- 目标：`//soc-repo:sun_perf/drivers/soc/qcom/crm-v2` 与 `//vendor/qcom/opensource/display-drivers:sun_perf_display_drivers`。
- 最终构建成功：`Elapsed time: 26.528s`，`6 total actions`，Bazel 返回 0（日志 `out_phase2_boot/evidence/build/phase2c_v5_crm_display_build.log`）。
- 模块集差异：normal 184→184、capture 185→185，均只有 `crm-v2.ko` 与 `msm_drm.ko` 变化；其余模块哈希一致。
- `modules.load` 顺序未调整：normal 中 `crm-v2.ko` 第 104 行、`msm_drm.ko` 第 114 行；capture 中分别第 105、115 行，crm 仍先于 display 加载。

## 3. 极简 6.18 vendor_dlkm

### 3.1 为什么需要极简镜像

stock 6.6 `vendor_dlkm`（`k90_annibale_dump/images/vendor_dlkm_b.img`，385 个模块）的 `modules.load` 第一行就是 `msm_sysstats.ko`，其 vermagic 为 `6.6.57-android15-8-g285eafa240f9-4k ...`，与 6.18 内核不匹配。`vendor_modprobe.sh` 对每个候选目录先加载第一个模块；首模块失败就会 `continue` 到下一个目录；当所有候选都失败时，`vendor.all.modules.ready` 永远不会被设置，init 在 `wait_for_prop` 上停住。v5 不沿用任何 stock 6.6 模块，只放一个无硬件副作用的 6.18 no-op 模块，使第一个模块即可加载成功，`vendor_modprobe` 随后 `setprop` 并正常退出。证据：`out_phase2_boot/phase2c_v5/evidence/vendor_dlkm_stock_vs_v5.txt`。

### 3.2 `k90_dlkm_ready.ko`

源码 `k90/stubs/k90_dlkm_ready.c`：

```c
// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>

static int __init k90_dlkm_ready_init(void) { return 0; }
module_init(k90_dlkm_ready_init);
MODULE_DESCRIPTION("K90 vendor_dlkm load-ready marker");
MODULE_LICENSE("GPL");
```

- 目标：`//k90/stubs:k90_dlkm_ready`；构建成功（`out_phase2_boot/evidence/build/phase2c_v5_dlkm_ready_build.log`）。
- 无硬件访问、无符号依赖；modinfo：`name=k90_dlkm_ready`、`depends=`、`vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`。
- 大小 10,520 字节，SHA256 `dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab`。
- 与 vendor_boot 中模块不重名。

### 3.3 EROFS 镜像结构

- 输出：`out_phase2_boot/vendor_dlkm_618_min.img`，8192 字节，纯 EROFS，无 AVB footer。
- 参数：lz4hc、4096 字节块、2 个块、8 个 inode；`file` 显示 `EROFS filesystem`。
- 文件清单（仅 5 个）：

```text
lib/modules/k90_dlkm_ready.ko
lib/modules/modules.load
lib/modules/modules.dep
lib/modules/modules.alias
lib/modules/modules.softdep
```

- `modules.load` 只有一行：`k90_dlkm_ready.ko`；`.ko` 数量为 1。
- 复用 stock vendor_dlkm 的 fs_config（401 条）与 file_contexts（405 行，含追加的 5 个新文件标签）；5 个文件均为 `Uid 0 / Gid 0 / 0644`，每项 `Xattr size: 16`。
- 追加的 SELinux 标签均为 `u:object_r:vendor_file:s0`；`fsck.erofs --xattrs` 在宿主机上无法写入 `security.*`（tmpfs 限制），但错误明确指向 `security.selinux @ nid 51`（`k90_dlkm_ready.ko` 的 NID），证明镜像内 xattr 名称存在。
- `fsck.erofs` 返回 0；独立 `--extract` 后再与 staging 源文件逐字节比较一致。
- SHA256：`36cdfe2b56f92eb352cb9e456857776f9b700eb213b2704f655e094d4a457529`。

## 4. fstab 修改

仅修改 stock `first_stage_ramdisk/fstab.qcom` 中 vendor_dlkm 的两行：

```diff
 vendor                                                  /vendor                ext4    ro,barrier=1,discard                                 wait,slotselect,avb=vbmeta,logical,first_stage_mount
 vendor                                                  /vendor                erofs   ro                                                   wait,slotselect,avb=vbmeta,logical,first_stage_mount
-vendor_dlkm                                             /vendor_dlkm           ext4    ro,barrier=1,discard                                 wait,slotselect,avb=vbmeta,logical,first_stage_mount
-vendor_dlkm                                             /vendor_dlkm           erofs   ro                                                   wait,slotselect,avb=vbmeta,logical,first_stage_mount
+vendor_dlkm                                             /vendor_dlkm           ext4    ro,barrier=1,discard                                 wait,slotselect,logical,first_stage_mount
+vendor_dlkm                                             /vendor_dlkm           erofs   ro                                                   wait,slotselect,logical,first_stage_mount
```

- normal 与 capture 均为第 75、76 行被修改，其余行逐字节一致；`vendor`、`system_dlkm`、`odm` 等分区的 `avb=vbmeta` 未动。
- 原因：v5 的 vendor_dlkm 是纯 EROFS、没有 AVB footer；如果 fstab 仍使用 `avb=vbmeta`，挂载阶段会去验证不存在的 vbmeta。只对 vendor_dlkm 去掉该标志，既能挂载极简镜像，又保留其他分区的 AVB。
- 证据：`out_phase2_boot/phase2c_v5/{normal,capture}/evidence/fstab_v5_patch.diff`，以及最终校验中的 fstab 逐字节断言。

## 5. 交付镜像与 SHA256

| 用途 | 文件 | 大小 | SHA256 |
|---|---|---:|---|
| vendor_boot normal（184 模块） | `out_phase2_boot/vendor_boot_618_phase2c_v5_avb.img` | 100,663,296 | `056045e94465ea129f7558384b86b58ad397f618c0c29d04b84a0d099653cc0f` |
| vendor_boot capture（185 模块，dumper 首行） | `out_phase2_boot/vendor_boot_618_phase2c_v5_capture_avb.img` | 100,663,296 | `49483f98201e1e12e95da47e520fd546cb0f56e8ea03c07c0d1062d11868ae04` |
| 极简 vendor_dlkm（1 个 no-op 模块） | `out_phase2_boot/vendor_dlkm_618_min.img` | 8,192 | `36cdfe2b56f92eb352cb9e456857776f9b700eb213b2704f655e094d4a457529` |

辅助原始镜像（未加 AVB footer）：

- `out_phase2_boot/vendor_boot_618_phase2c_v5.img`：SHA256 `fcede705238c5069d1a0dea57834a63d12153d54bf6fa0368f023681a9aec1f4`，11,624,448 字节。
- `out_phase2_boot/vendor_boot_618_phase2c_v5_capture.img`：SHA256 `049354d7323063bc94abd01489937245850d0570cf39f813b196c1e419e9d400`，11,628,544 字节。

v4 镜像未被覆盖：

```text
40537acaae667ceefcac4a4f34cdeb062e5a631edc2a3efd4802644b0348ac65  out_phase2_boot/vendor_boot_618_phase2c_v4_avb.img
1af1802fa0b7ac174b09d2818490a0b22354c6c4a5659c1bbe9df5711476ac77  out_phase2_boot/vendor_boot_618_phase2c_v4_capture_avb.img
```

## 6. 离线校验

最终校验入口：`out_phase2_boot/scripts/final_verification_phase2c_v5.sh`；结果文件：`final_verification_phase2c_v5.txt` 与 `out_phase2_boot/phase2c_v5/evidence/final_verification_phase2c_v5.txt`；结论 `PHASE2C_FINAL_VERIFICATION=PASS`。

- **vendor_dlkm**：`fsck.erofs` rc=0；8192 字节、2 个 4096 块；仅 1 个 `.ko`；`modules.load` 1 行；xattr/权限校验通过；modinfo vermagic 为 6.18。
- **vendor_boot AVB**：normal/capture 均 `vbmeta: Successfully verified footer and NONE vbmeta struct`，并验证 `vendor_boot` 内嵌 sha256。
- **闭包**：normal 184 / capture 185，`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`；模块数为 184/185，load order 长度一致。
- **fstab**：两份镜像均只有第 75、76 行变化，且变化严格等于删除 `,avb=vbmeta`；其他字节一致。
- **capture**：`modules.load` 首行 `k90_boot_dumper.ko`，`dumper_present=yes`，`cmdline_dumper_delay=k90_boot_dumper.delay_sec=95`；bootconfig 7 行，末行 `androidboot.selinux=permissive`。
- **模块差异**：normal/capture 均只有 `crm-v2.ko`、`msm_drm.ko` 变化。
- **QEMU**：normal 184 模块，`Smoke completed: True / Modules PASS: 184 / Modules FAIL: 0 / Kernel findings: 0 / VERDICT: PASS`。

说明：QEMU 只验证模块加载、依赖和内核日志，没有 `crm@af21000` 设备树节点，不能替代真机 CRM probe 验证。

## 7. 残余风险与下次真机检查

1. **未做真机验证**（硬约束）。下一次启动重点看：
   - `crm_probe: enter`；
   - 成功时为 `crm_probe: disp_crm registered`；失败时对应 `resources failed`、`disp_crm not enabled`、`drvs failed`、`irqs failed` 等日志；
   - `sde_cesta` 不再出现 `get crm_dev failed:-19` / `probe ... failed with error 6`；显示与触摸能继续完成依赖检查。
2. 如果日志显示 `disp_crm not enabled`，说明 `CRM_ENABLE` 位或时钟/电源状态仍需排查。crm-v2 驱动本身未显式做 clk enable（stock 行为），本轮没有额外改动；应基于新日志再决定是否补时钟处理，而不是盲改。
3. 最小 `vendor_dlkm` 移除了全部 stock 6.6 模块（包括 `msm_sysstats.ko`）。如果后续功能依赖某个 vendor_dlkm 驱动，需按 6.18 单独适配后再加入，不能直接恢复 stock 6.6 包。
4. `msm_drm` 现在在模块级依赖 `crm-v2`；若 `crm-v2.ko` 加载失败，`msm_drm` 也会受影响。`modules.load` 顺序已保持 `crm-v2` 先于 `msm_drm`，且 `modules.dep` 记录了依赖。
5. 为了验证极简 vendor_dlkm，vendor_dlkm 分区不再启用 AVB 校验（仅该分区的 fstab 两行去掉 `avb=vbmeta`）；这是本轮离线验证方案的有意取舍，其他分区 AVB 未改变。

## 8. 交付物与证据

- 交付镜像：
  - `out_phase2_boot/vendor_boot_618_phase2c_v5_avb.img`
  - `out_phase2_boot/vendor_boot_618_phase2c_v5_capture_avb.img`
  - `out_phase2_boot/vendor_dlkm_618_min.img`
  - 哈希清单：`out_phase2_boot/phase2c_v5/evidence/images.sha256`（已用 `sha256sum -c` 复核）
- 源码补丁：
  - `out_phase2_boot/phase2c_v5/evidence/phase2c_v5_crm_display.patch`
  - `out_phase2_boot/phase2c_v5/evidence/phase2c_v5_dlkm_ready.patch`
  - `out_phase2_boot/phase2c_v5/evidence/patch_hashes.txt`
- 构建日志：
  - `out_phase2_boot/evidence/build/phase2c_v5_crm_display_build.log`
  - `out_phase2_boot/evidence/build/phase2c_v5_dlkm_ready_build.log`
- 打包脚本：
  - `out_phase2_boot/scripts/package_phase2c_v5.sh`
  - `out_phase2_boot/scripts/package_phase2c_v5_vendor_dlkm.sh`
- 最终校验：
  - `final_verification_phase2c_v5.txt`
  - `out_phase2_boot/phase2c_v5/evidence/final_verification_phase2c_v5.txt`
- 根因与模块证据：
  - `out_phase2_boot/phase2c_v5/evidence/crm_root_cause_evidence.txt`
  - `out_phase2_boot/phase2c_v5/evidence/module_diff_vs_v4_normal.txt`
  - `out_phase2_boot/phase2c_v5/evidence/module_diff_vs_v4_capture.txt`
  - `out_phase2_boot/phase2c_v5/evidence/module_hashes_v5.txt`
  - `out_phase2_boot/phase2c_v5/evidence/vendor_dlkm_stock_vs_v5.txt`
- QEMU 日志：`out_phase2_boot/phase2c_v5/normal/evidence/qemu_phase2c_v5_184.log`（摘要 `.../qemu_phase2c_v5_184.run.txt`）
- 极简 vendor_dlkm 证据：`out_phase2_boot/phase2c_v5/vendor_dlkm/evidence/`
  - `mkfs.log`、`superblock.txt`、`inodes.txt`、`xattr_perms_check.txt`、`selinux_xattr_probe.txt`、`v5_vermagic.txt`
- 源码修改位置：
  - `vendor/qcom/opensource/display-drivers/targets/sun.bzl`
  - `vendor/qcom/opensource/display-drivers/display_modules.bzl`
  - `soc-repo/drivers/soc/qcom/crm-v2.c`
  - `k90/stubs/k90_dlkm_ready.c`
  - `k90/stubs/BUILD.bazel`
