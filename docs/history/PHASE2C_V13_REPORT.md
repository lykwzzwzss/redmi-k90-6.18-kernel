# Phase 2C-v13 报告：DRM master 根因修复

日期：2026-12-16（离线工作区）

## 1. 结论

实机 `HWInfoDRM::Init: Failed to acquire DRMMaster instance 0` 的根因已定位，判定为**情况 A（`msm_drm.ko` 模块侧可修复）**：

- vendor `msm_drm.ko` 的 `file_operations fops` 缺少 6.18 强制要求的 `.fop_flags = FOP_UNSIGNED_OFFSET`。
- 6.18 `drm_open_helper()` 在 `drivers/gpu/drm/drm_file.c:329` 对打开操作执行 `WARN_ON_ONCE(!(filp->f_op->fop_flags & FOP_UNSIGNED_OFFSET))` 并返回 `-EINVAL`。
- 用户态 libdrm 因而无法打开 `/dev/dri/card0`；`DRMMaster::Init(0)` 重试后将失败硬编码为 `-19`，`HWInfoDRM::Init` 打印该日志。日志里的 `instance 0` 是实例号，不是 `-19` 或 errno。

v11 rawdump 中存在直接的运行时 WARN：

```text
WARNING: CPU: 6 PID: 1254 at drivers/gpu/drm/drm_file.c:329 drm_open_helper+0x13c/0x158
CPU: 6 UID: 1000 PID: 1254 Comm: vendor.qti.hard Tainted: G  W  O
Call trace: drm_open_helper -> drm_open -> drm_stub_open -> chrdev_open -> vfs_open
            -> path_openat -> do_filp_open -> __arm64_sys_openat -> ...
```

该 WARN 未出现在 `out_phase2_boot/phase2c_v11/dmesg_phase2c_v11_95s.log` 的文本提取中，但存在于 v11 采集的 `rawdump_v11.bin`（偏移 13419652）。因此之前“95s dmesg 未见 WARN”的表面矛盾已解释：是 dmesg 文本提取不完整。

rawdump 同时包含 `init: ... started service 'vendor.qti.hardware.display.composer' has pid 1254`（偏移 0xcc801c），证明 PID 1254 就是 composer 服务；95s dmesg 第一段（行 1–2726）缺失 init 服务启动行，却保留了第 2135 行 63.108 s 的 PID 1254 init 记录，第二段（2727–7731）有 72 条服务启动行。rawdump 中 `drm_file.c:329` 只出现 1 次，符合 `WARN_ON_ONCE` 语义；该 WARN 是 composer open 已到达内核 fops 检查的直接证据。

独立复核确认：6.18 的 `drm_minor_acquire`、`drm_stub_open`、`drm_master_open`、`drm_ioctl_permit` 与 6.6 语义一致，除 fops 外未发现该 open/version/unique 路径上的确定性阻断；6.18 已移除 `FMODE_UNSIGNED_OFFSET`，文件偏移语义改为读取 `f_op->fop_flags`，因此补该 flag 同时是语义修复。

完整根因链、反汇编、源码差异、SELinux 与遗留项见 [drm_master_root_cause.txt](/home/kokomi/projects/k90kernel/drm_master_root_cause.txt)。

## 2. 范围与约束

- 全程离线；未连接设备，未执行 adb/fastboot，未刷机。
- 未修改 `msm_kgsl.ko`、GKI 6.18 Image、GPU/GMU 代码或源码。
- 未修改 `vendor_dlkm_618_v7.img`。
- 未覆盖或修改 v12、v12_live、v11 及更早的供应商镜像（30 个顶层 `vendor_boot_618_*_avb.img` 加 `vendor_dlkm_618_v7.img`，共 31 个历史镜像，全部哈希校验 OK）。
- 仅增量编译 display 驱动目标；未全量重编 GKI 或内核模块。
- 只新增 v13 normal（96 MiB vendor_boot）；未生成 capture 变体。

## 3. 修复

### 3.1 源码

文件：`vendor/qcom/opensource/display-drivers/msm/msm_drv.c`

```diff
 static const struct file_operations fops = {
 	.owner              = THIS_MODULE,
+	.fop_flags          = FOP_UNSIGNED_OFFSET,
 	.open               = drm_open,
 	.release            = msm_release,
```

补丁：[phase2c_v13_fix.patch](/home/kokomi/projects/k90kernel/phase2c_v13_fix.patch)（sha256 `8f99f173f8e2723204058b45ffb0824dec1fe3789c320c427fa42440cacbe165`，1 个 hunk，1 行新增）。

补丁在 pristine 原文件上 `patch -p1` 应用并 `cmp` 与当前源文件一致，见 `patch_apply_check.txt`。

### 3.2 构建

仅增量构建：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers
```

- 日志：[phase2c_v13_build.log](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v13_build.log)
- Bazel `Elapsed time: 36.957s`；构建输出 `Build completed successfully`；整个过程约 38 秒。
- 构建运行时带用户要求的 `--host_jvm_args=-Xmx2g`、`--lto=none`、`--jobs=2` 以及两项 DDK unsafe-header flags。

### 3.3 生成模块

| 项目 | v12/v11 旧模块 | v13 新模块 |
|---|---|---|
| sha256 | `a06badf7c22078b15418a4ed233b8c640d7a5768deb5e9bafcf844b2fad09ccf` | `c22abaf8bafdd8a7e6e5425426321e9f6915e48c33e6432861c6a09192b9e0ce` |
| Build ID | `915a51fb7adb5d98c6c70fae3177be9233095783` | `a9501d2294c7f1a3655f2adbbdecff58de682c3d` |
| 大小 | 4,167,808 字节 | 4,167,808 字节 |
| `fops` 符号偏移 | 0x59290 | 0x59290 |
| `fops+8`(`fop_flags`) | **0x00** | **0x20** |

独立静态检查结果：`MSM_DRM_FOP_UNSIGNED_OFFSET=PASS`。

## 4. v13 镜像

以 `v12 normal` 的 187 模块 ramdisk 为底，**只替换 `lib/modules/msm_drm.ko`**，其余 186 个模块和所有 ramdisk 文件逐字节保持一致；`modules.load`、`modules.load.recovery`、`modules.dep`、`modules.alias`、`modules.softdep` 与 v12 normal 逐字节一致。

| 项目 | 值 |
|---|---|
| 交付镜像 | `out_phase2_boot/vendor_boot_618_phase2c_v13_avb.img` |
| sha256 | `c53d72f72cd94883c97e3826eb191639c1523132ccc11e14e136e9384be9ac81` |
| 大小 | 100,663,296 字节（96 MiB） |
| 纯 vendor_boot | `out_phase2_boot/phase2c_v13/vendor_boot_618_phase2c_v13.img` |
| 纯镜像 sha256 | `21506c524dfd3f97512617adb6310f78769cef4ad95dc5f97ef95a6526c878e1` |
| 纯镜像大小 | 11,390,976 字节 |
| AVB | Algorithm NONE；partition_name vendor_boot；`verify_image` **PASS** |
| bootconfig | 7 行，最后一行 `androidboot.selinux=permissive` |
| DTB | 与 stock `k90_annibale_dump/images/vendor_boot_b.img` 的 DTB 逐字节一致 |
| fstab | 与 v12 normal 逐字节一致 |
| 模块 | 187；仅 `msm_drm.ko` 变化；无 `k90_kmsg_ro.ko`、`k90_boot_dumper.ko`、`drm_fop_test.ko` |

验证记录：

- AVB 信息：`out_phase2_boot/phase2c_v13/evidence/avb.info.final.txt`
- AVB 校验：`out_phase2_boot/phase2c_v13/evidence/avb.verify.final.txt`
- 模块差异：`out_phase2_boot/phase2c_v13/evidence/final_module_delta.txt`
- 镜像信息：`out_phase2_boot/phase2c_v13/evidence/image_v13.txt`

## 5. 离线验证

### 5.1 模块闭包

| 场景 | 总数 | 结果 |
|---|---:|---|
| standalone（vendor_boot） | 187 | UNRESOLVED=0 / CRC_MISMATCH=0 / BAD_VERMAGIC=0 / UNDEF_NO_VERSION=0 / DUPLICATE_EXPORTS=0 |
| merged（vendor_boot 187 + vendor_dlkm 3） | 190 | 同上，全部 0 |

闭包的 `final_modules.tsv` 与从 v13 镜像解包出的 payload 集合完全一致（含 `msm_drm.ko` = `c22abaf8...`）。

### 5.2 QEMU

- 最终 v13 解包模块的 187 模块 smoke：`Smoke completed : True`、`Modules PASS : 187`、`Modules FAIL : 0`、`Kernel findings : 0`、`VERDICT: PASS`。
- 新增目标回归：`out_phase2_boot/scripts/run_qemu_drm_fop_test.sh`。
  - 合成的 DRM good/bad 设备，`.name = "msm_drm"`；good 带 `FOP_UNSIGNED_OFFSET`，bad 故意不设。
  - 测试 init 模拟 libdrm：扫描 cardN、open、`DRM_IOCTL_VERSION` 取名字、`DRM_IOCTL_GET_UNIQUE` 判空。
  - 结果：good `card0` open + VERSION + GET_UNIQUE 成功；bad `card1` open 返回 `-EINVAL`；故意触发 `drm_file.c:329` WARN，`expected_warn_count=1`；187 个正常模块全部加载。
  - 日志/摘要：`out_phase2_boot/phase2c_v13/evidence/qemu_drm_fop/`。

说明：QEMU 无 MDP/显示硬件，真实 `msm_drm` 无法绑定，因此使用合成 DRM 测试模块验证 6.18 内核检查机理；真实模块本身通过静态 fops 字节与反汇编确认修复。

### 5.3 历史镜像与未修改项

`out_phase2_boot/phase2c_v13/evidence/prior_images.sha256` 列出 31 个历史镜像（30 个 `vendor_boot_618_*_avb.img`，排除 v13，加 `vendor_dlkm_618_v7.img`），全部 `sha256sum -c` OK。

关键历史哈希：

| 镜像 | sha256 |
|---|---|
| v12 normal | `521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0` |
| v12 capture | `3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5` |
| v12_live | `365f59e95d7278d5825bb2d0a55f35a2a012c936245e4e9248ace4303244d308` |
| v11 normal | `9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a` |
| v11 capture | `329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090` |
| vendor_dlkm_618_v7.img | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` |

GKI `dist_android17_618/Image` sha256 `563ce1109fbd7814dcba0361637168a13a3fa56450feae5eaaf01df5805916d2` 未变；`out_phase1_boot/boot_618_avb.img` sha256 `72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de` 未变；boot 镜像中的 kernel payload 与 GKI Image 相等。

### 5.4 SELinux 与 bridge

- SELinux：`/dev/dri/card0` 标签为 `graphics_device`；composer 的 `hal_graphics_composer_default` 对该类型有 open/read/write/ioctl 等 allow；未发现 `/dev/dri/card0` AVC 或 composer -> graphics_device dontaudit。`ueventd.rc` 创建 `/dev/dri` 并设 `0666 root graphics`。SELinux 不是根因。
- 6.18 `drm_bridge` refcount：v11 dmesg 的 `refcount_warn_saturate` 来自 vendor `dsi_drm_bridge_init()` 的 `kzalloc` bridge 未 `kref_init`，而 6.18 `drm_bridge_attach()` 会 `drm_bridge_get()`。该警告不返回错误、不阻止 card0 open/DRM master；`msm_drm_bind` 继续完成。本 v13 为最小修复未纳入 bridge lifecycle 改动，登记为已知遗留项。
- 另一独立观察：v11 存在 init 执行 `/product/bin/init.qti.display.sh` 的 SELinux 拒绝；该脚本只设置属性，位于 composer -> card0 链之外，本次未改 SELinux。

## 6. 最终验证

- 根目录文件：[final_verification_phase2c_v13.txt](/home/kokomi/projects/k90kernel/final_verification_phase2c_v13.txt)
- 证据副本：`out_phase2_boot/phase2c_v13/evidence/final_verification_phase2c_v13.txt`
- 最终标志：`PHASE2C_FINAL_VERIFICATION_V13=PASS`。
- 覆盖：构建/补丁前置条件、交付镜像哈希与 AVB、31 个历史镜像、DTB/fstab/bootconfig、模块精确差异、fops/BuildID、vmlinux 反汇编、vendor_dlkm、merged/standalone 闭包、QEMU 187 smoke、QEMU DRM fops 目标回归。

## 7. 尚未完成 / 边界

- **v13 尚未在真机验证**；本次为离线工作。需要实机确认：不再出现 `HWInfoDRM::Init: Failed to acquire DRMMaster instance 0`、card0 open 成功、DRM master 获取正常。
- 没有运行时 `/proc/<pid>/maps` 直接证明 composer 加载的是 `/vendor/lib64/libdrm.so` 还是 `/system/lib64/libdrm.so`；静态证据指向 vendor，且两份库对 card0 的扫描/打开逻辑一致。
- QEMU 无法绑定真实 `msm_drm`；机理由合成 DRM 回归验证。
- 6.18 DRM bridge refcount 警告仍在，属于后续需要处理的 6.18 生命周期适配项。
- 旧模块在 `drm_file.c:329` 即返回，vendor `msm_open()` 及其 `kms->funcs->postopen()` 在真机尚未执行；v13 实机验证需要继续观察该路径是否还有后续 6.18 适配问题。
- v12 没有 kernel dmesg 文本，logcat 中读取 `/proc/k90_kmsg` 也被 SELinux 拒绝；v12 “未见 WARN”不具排他性，rawdump v11 已给出直接 WARN。
- 如果 composer open 之前已有其他进程成功打开 card0 并持有 master，后续 master-only ioctl 可能受影响；本次 rawdump 的失败发生在 master 建立前，未观察到这种前置 master。

## 8. 产物与证据

| 产物 | 说明 |
|---|---|
| [vendor_boot_618_phase2c_v13_avb.img](/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v13_avb.img) | 最终 v13 normal，96 MiB，AVB verify PASS |
| [phase2c_v13_fix.patch](/home/kokomi/projects/k90kernel/phase2c_v13_fix.patch) | 一行源码补丁 |
| [drm_master_root_cause.txt](/home/kokomi/projects/k90kernel/drm_master_root_cause.txt) | 根因分析与证据 |
| [final_verification_phase2c_v13.txt](/home/kokomi/projects/k90kernel/final_verification_phase2c_v13.txt) | 完整离线验证输出 |
| [PHASE2C_V13_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V13_REPORT.md) | 本报告 |
| `out_phase2_boot/phase2c_v13/evidence/` | 源码/反汇编/rawdump/SELinux/bridge/QEMU/闭包证据 |

v13 证据目录中的 QEMU 测试模块 `drm_fop_test.ko` 和测试 init 只用于回归，不在 v13 镜像内；临时 `k90/stubs/BUILD.bazel` 目标已恢复，`k90/stubs/drm_fop_test.c` 已移除。

## 9. 约束核对

- 离线：是。
- 未连接设备/未 adb/fastboot/未刷机：是。
- 未改 GKI Image / GPU / GMU / msm_kgsl：是。
- 未改 vendor_dlkm_618_v7.img：是（哈希与内容校验通过）。
- 未覆盖 v12/v12_live/v11 及更早镜像：是（31 项历史镜像校验通过）。
- 基于 v12 normal 187 模块重打：是。
- 只增量编模块：是。
- 最小源码修复：是（1 行）。
- 新增 QEMU 回归：是。
- 完整离线校验：是（`PHASE2C_FINAL_VERIFICATION_V13=PASS`）。
- 等待审查：是。
