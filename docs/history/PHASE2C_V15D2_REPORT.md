# PHASE 2C-v15D2 报告（仅 display 组 VA-minidump 默认 enable）

**日期：** 2026-12-16  
**状态：** 离线诊断构建完成；等待审查，未获批准不得实机刷入。  
**性质：** 纯诊断；不修复 v14 STOP 根因，不改 timeout/panic 策略，不改控制流。

## 0. 结论与交付摘要

- 按审查结论，v15D 的 A 项运行时前提不成立：原厂 6.6 的 `/sys/kernel/va-minidump/display/enable` 为 `enable: 0`（0644 root:root；uid 2000 无读写权限）；v15D 未改 `qcom_va_minidump` 或 userspace，而 `qcom_va_md_register()` 又把该组 `enable` 置为 false，所以 panic 时 display notifier 不会被调用，`KVA_DUMP` 不会产出。
- v15D2 **只**在 `soc-repo/drivers/soc/qcom/qcom_va_minidump.c` 的 group 注册路径中，仅当 `name == "display"` 时，在 `sysfs_create_group()` 成功之后把该组 `enable` 默认设为 true；其他 group 保持 false。
- 新增一条 `pr_info` 打印以在 dmesg/rawdump 中证明 display 组已被置 1；没有依赖 shell 读取 sysfs 做验证。
- 只增量构建 `//soc-repo:sun_perf/drivers/soc/qcom/qcom_va_minidump`；**`msm_drm.ko` 未重建，保持 `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6`**；v15D 的 B 诊断打印全部保留。
- 未修改 `msm_kgsl.ko`、`vendor_dlkm_618_v7.img`、v15D/v14 及更早镜像；未连接设备、未运行 adb/fastboot、未刷机。
- 全部验证（构建、AVB、DTB/fstab/bootconfig、187 standalone / 190 merged closure、QEMU 187 smoke、历史哈希、final verification）通过；`FINAL_VERIFICATION_V15D2=PASS`。

### 交付物

| 交付物 | 路径 | sha256 |
|---|---|---|
| v15d2 AVB 镜像 | `out_phase2_boot/vendor_boot_618_phase2c_v15d2_avb.img` | `6bfd793ad75bf58741086b7de5572b4efcdecc979fdb67a1b10a487e1fc6f5e2` |
| v15d2 纯镜像 | `out_phase2_boot/phase2c_v15d2/vendor_boot_618_phase2c_v15d2.img` | `debbc31dbf1584176cbeca92526e8bdd29632c9144470a7cca95a3f4c99a3146` |
| 新 `qcom_va_minidump.ko` | `out_phase2_boot/phase2c_v15d2/evidence/qcom_va_minidump.ko` | `a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f` |
| 未变化的 `msm_drm.ko` | `out_phase2_boot/phase2c_v15d/evidence/msm_drm.ko` | `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6` |
| 源码增量补丁 | `phase2c_v15d2_delta_from_v15d.patch` | `d6f58df655c29a94680b2c6954f51f7a7a58f1580c88f697e5b8a58d4dc1f63c` |
| 最终验证 | `final_verification_phase2c_v15d2.txt` | `10832d7c8e373cf81479118954d4b0f790b339edf97090bda2b2bad5de603e22` |

- AVB 镜像：100,663,296 bytes；纯镜像：11,399,168 bytes；AVB `Algorithm: NONE`，verify PASS。
- 新 `qcom_va_minidump.ko`：40,520 bytes，Build ID `a4de36356aa7b1826b8985d0e1c6535ec02f0e36`。
- 旧 v15D `qcom_va_minidump.ko`：`8ff28866182d7ca360b5b16a19966491d7e395a91d06e9e1827d0ec904311985`，Build ID `5b8bc35f7f3e32641c2ea61f88a46b4cc1bed01d`。

## 1. 改动位置与依据

依据（用户审查基线）：

- 原厂 6.6 上通过 su 只读得到 `/sys/kernel/va-minidump/display/enable = enable: 0`；属性权限 `0644 root:root`；普通 adb shell（uid 2000）读写均 `Permission denied`。
- 6.18 v14 尚无 su/KernelSU；v15D 未改 `qcom_va_minidump` 或 userspace。
- `qcom_va_md_register()` 创建 group 时将 `va_md_s_data->enable` 置为 false；`qcom_va_md_panic_handler()` 只有在该字段为 true 时才调用 display notifier。
- 因此只补 display 组的默认 enable 门：在 group 注册路径、kobject/sysfs 建立完成后，仅对 `name == "display"` 将其置 1；不触碰 KGSL、Camera 或其他 group，不修改 userspace、其他模块的语义。

实际改动（`soc-repo/drivers/soc/qcom/qcom_va_minidump.c`，仅此文件）：

```c
 // line 12: 为新使用的 strcmp 增加头文件
 #include <linux/string.h>

 // line 221: 原有默认值保留；所有其他 group 仍为 false
 va_md_s_data->enable = false;
 /* v15d2 diagnostic: only the display group defaults enabled. */
 if (!strcmp(name, "display")) {
     va_md_s_data->enable = true;
     pr_info("display group default enable=1\n");
 }
```

- 设置点位于 `sysfs_create_group()`（当前第 210 行）成功之后；kobject 由 `kobject_init_and_add()` 建立于第 200 行。
- `enable` 先统一置 false，只有 `name == "display"` 时覆盖为 true；其他 group 的默认行为完全不变。
- 行号变化来自新增的 `#include <linux/string.h>`（原第 11 行之后多 1 行）；原 `va_md_s_data->enable = false;` 从 220 行变为 221 行。
- 新模块相对旧模块的 undefined symbol 只增加 `strcmp`（内核导出），没有新增模块依赖：`.modinfo` 仍为 `depends=minidump`，`modules.dep`/`modules.load` 未修改。
- 没有新增 timeout 值、没有修改 panic 策略、没有 Cesta/power/IRQ 控制流变更；B 诊断与 A 的 VA-minidump 编译配置保持不变。

### enable=1 的打印字符串

- 源码字符串：`display group default enable=1`（`pr_info` 带末尾换行）。
- 由于文件使用 `#define pr_fmt(fmt) "va-minidump: %s: " fmt, __func__`，实际 dmesg 预期为：

```text
va-minidump: qcom_va_md_register: display group default enable=1
```

- 该打印在 display group 创建并设置 enable=1 时发出。验证不假设 shell 可读该属性；rawdump 中应检索上述字符串。
- 注意：若后续 userspace 显式写入 `enable` 为 0，sysfs `enable_store()` 仍可覆盖默认值；v15D2 不修改 userspace 语义。实际采集前仍应检查 dmesg 与 `KVA_DUMP` 是否出现。

## 2. 构建结果

命令（必须的 Bazel 参数全部保留）：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //soc-repo:sun_perf/drivers/soc/qcom/qcom_va_minidump
```

- `BUILD_RC=0`；`Build completed successfully`；耗时 23.591s；`3 processes: 22 action cache hit, 1 internal, 2 linux-sandbox`；增量构建，未全量重编。
- 构建目标只有 qcom_va_minidump；display target 未重建。
- 构建产物：`bazel-bin/soc-repo/sun_perf/drivers/soc/qcom/qcom_va_minidump/qcom_va_minidump.ko`，sha256 `a0d8ec...`，Build ID `a4de36...`。
- `msm_drm.ko` 仍为 `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6`（未变）。
- 日志：`out_phase2_boot/phase2c_v15d2_build.log`；命令记录：`out_phase2_boot/phase2c_v15d2/evidence/build_command_v15d2.txt`。

## 3. 打包、AVB 与镜像内容

- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v15d2.sh`；日志：`out_phase2_boot/phase2c_v15d2_package.log`；结果 `PHASE2C_V15D2_PACKAGE=PASS`。
- 从 v15D 的 187-module ramdisk 出发，仅替换 `lib/modules/qcom_va_minidump.ko`；ramdisk 的 194 个文件中仅此 1 个变化。
- `modules.dep`、`modules.load`、`modules.load.recovery`、`modules.alias`、`modules.softdep` 与 v15D 逐字节相同；qcom_va_minidump.ko 仍在 msm_drm.ko 之前（`minidump.ko` < `qcom_va_minidump.ko` < `msm_drm.ko`）。
- 其余 186 个模块（含 `msm_drm.ko`、`msm_kgsl.ko`）与 v15D 完全相同。
- DTB == stock；fstab == v15D；bootconfig == v15D（7 行，末行 `androidboot.selinux=permissive`）；未新增 `delay_sec=95`。
- AVB 镜像：100,663,296 bytes；纯镜像：11,399,168 bytes；前缀等于纯镜像；`Algorithm: NONE`；partition `vendor_boot`；verify PASS。
- 镜像内 `qcom_va_minidump.ko` = `a0d8ec...`；`msm_drm.ko` = `82df...`。

## 4. 闭包与 QEMU

### 4.1 模块闭包

| 范围 | 结果 |
|---|---|
| standalone | `modules=187 phase1=182 phase2=0 phase1_gki=2`；`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`；final set 等于 v15d2 镜像 payload |
| merged | `modules=190 phase1=182 phase2=0 phase1_gki=2`；同样各项为 0；final set 等于 v15d2 payload + vendor_dlkm v7 的 3 个模块 |
| v15D -> v15D2 | 187 -> 187，新增/删除 0；只有 `qcom_va_minidump.ko` 哈希变化；其余 186 个模块哈希不变 |

- v15d2 closure 中的 `qcom_va_minidump.ko` = `a0d8ec...`；`msm_drm.ko` = `82df...`；`strcmp` 未导致 unresolved。
- 闭包负载顺序：`minidump.ko` 100 < `qcom_va_minidump.ko` 137 < `msm_drm.ko` 138。
- `missing_meta_deps` 仍为 4 项 `sched-walt`（与 v15D 相同的已知基线项）；不属于 unresolved/crc/vermagic/undef/duplicate。
- 证据：`out_phase2_boot/phase2c_v15d2/evidence/standalone_closure_v15d2.log`、`.../merged_closure_v15d2.log`、`.../final_verify/closure_delta_v15d_to_v15d2.txt`。

### 4.2 QEMU 187 smoke

- 使用 v15D2 ramdisk 的 `modules.load` 与新的 `qcom_va_minidump.ko` 运行。
- 结果：`Smoke completed : True`；`Modules PASS : 187`；`Modules FAIL : 0`；`Kernel findings : 0`；`VERDICT: PASS`。
- 日志中 `[SMOKE_MOD] PASS /modules/qcom_va_minidump.ko` 和 `/modules/msm_drm.ko` 均 PASS；`[SMOKE_DONE] pass=187 fail=0`。
- 这是合成内核模块加载 smoke；**不是实机 display/VA/KVA 测试**，也不会观察 display 组注册时的 dmesg（QEMU 无对应设备）。
- 证据：`out_phase2_boot/phase2c_v15d2/evidence/qemu_phase2c_v15d2_187.run.txt`、`...log`、`...modules.load`。

## 5. v15D 未被覆盖的证据

| 项目 | 值 | 核对 |
|---|---|---|
| v15D AVB | `af771aaa430bb4a48b03c353914974b3570213cd88e217de3dbb55d39cc658f9` | 未变；在 v15D2 prior manifest 中，`sha256sum -c` OK |
| v15D 纯镜像 | `ebbfac8fe6291038f5833fc3d8163d8f7d2f2102fcb2a0b056fe5d07ba1f1a02` | 未变；在 prior manifest 中，OK |
| v15D final verification | `b47bc8c28a2209ae93fe237c24a39b07b7e20cf225c0523d9dab37edfc593401` | 未变 |
| v15D 报告 | `49d65d4fd4f83e7665bb3f59194c3d95abc558260b018c01157a5344c26b9f35` | 未变 |
| v15D delta patch | `8cf8c29f77b7c86c0c84032cdbbe4581514e208aca30cb8777b4a224ec3524e3` | 未变 |
| v15D `msm_drm.ko` | `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6` | 未变（v15D2 镜像内相同） |
| v15D `qcom_va_minidump.ko` | `8ff28866182d7ca360b5b16a19966491d7e395a91d06e9e1827d0ec904311985` | 仅 v15D 镜像中保留；v15D2 替换为新哈希 |
| v15D 先前历史 | 35 项（不含 v15D 自身） | 全部 OK |
| v15D2 prior 清单 | 37 项（含 v15D 两个镜像） | 全部 OK；v15D2 本身未列入 |

v15D2 prior manifest 还包含 v14/v13、vendor_dlkm v7、GKI Image、boot_618 等既有项；所有这些哈希均未变化。v14/v13 及其先前产物未被 v15D2 覆盖。

## 6. 全部验证结果

- 构建：成功；23.591s；3 processes / 22 action cache hit；仅 qcom_va target。
- 源补丁：1 文件、2 hunks；可对 v15D 源应用；源哈希一致；新模块 undefined 仅增加 `strcmp`；`depends=minidump` 不变。
- 模块增量：194 个文件仅 `qcom_va_minidump.ko` 变化；其他 186 个模块、`modules.dep/load/recovery/alias/softdep` 与 v15D 一致。
- AVB：新 AVB/纯镜像哈希如 §0；AVB verify PASS；前缀一致；fingerprint 与 v15D 相同；`Algorithm: NONE`。
- 镜像内容：187 模块；DTB stock；fstab/bootconfig 同 v15D；`qcom_va` 新哈希；`msm_drm` 未变；qcom_va 在 msm_drm 之前。
- 闭包：standalone 187 / merged 190；五项检查均为 0；final set 与镜像 payload（standalone）及加 vendor_dlkm（merged）一致；v15D->v15D2 仅 `qcom_va_minidump.ko` 变化。
- QEMU：187 PASS / 0 FAIL / 0 Kernel findings；新 qcom_va 加载 PASS。
- 保留项：v13 `FOP_UNSIGNED_OFFSET`（fops flags `0x20`）、v14 `has_smmu`、`CONFIG_QCOM_MEM_BUF_DEV`、B 诊断字符串/符号、`msm_kgsl.ko`、`vendor_dlkm_618_v7.img`、所有历史镜像。
- 最终验证：`FINAL_VERIFICATION_V15D2=PASS`，sha256 `10832d7c8e373cf81479118954d4b0f790b339edf97090bda2b2bad5de603e22`。
- 证据：`out_phase2_boot/phase2c_v15d2/evidence/final_verify/`、`out_phase2_boot/phase2c_v15d2/evidence/phase2c_v15d2_validation.txt`。

## 7. 限制与下一步（等待审查）

1. **没有实机验证**：没有新 rawdump，没有实际触发 panic/registration；不能在离线报告里证明 `KVA_DUMP` 已产出。
2. **enable 语义**：v15D2 只保证新建 display group 的默认 `enable=true` 并打印 dmesg；userspace 之后若显式写 0 仍可覆盖。没有修改 userspace、KGSL、Camera 或其他 group。
3. **dmesg 证据**：下一次获准采集时，预期看到 `va-minidump: qcom_va_md_register: display group default enable=1`，并检查 `KVA_DUMP`；不能仅凭 v15D2 构建产物声称已看到该行。
4. **rawdump 大小**：v14 的 64 MiB rawdump 已截断；下一次仍需 rawdump 足够大或确认 `KVA_DUMP` 位于截断前。
5. **根因未修**：v14 STOP 的 Cesta mode2 失败与调用者忽略返回值路径未改；v15D2 只解决 display 组默认 enable 门，不修复根因，也不改 timeout/panic 策略。
6. **B 打印**：保留 v15D 诊断，`msm_drm.ko` 未重建；v15D2 QEMU 只做模块加载 smoke，不验证 B 的实机打印。
7. **不声称 KVA 已成功**；等待审查后决定是否进行下一次实机采集。

## 8. 证据索引

- `out_phase2_boot/phase2c_v15d2/evidence/build_command_v15d2.txt` — 构建命令与结果。
- `out_phase2_boot/phase2c_v15d2/evidence/qcom_va_module_verify_v15d2.txt` — 新模块哈希/Build ID/依赖/字符串/undefined 变化。
- `out_phase2_boot/phase2c_v15d2/evidence/qcom_va.enable_string.txt` — 新 `pr_info` 字符串。
- `out_phase2_boot/phase2c_v15d2/evidence/module_hash_verify.txt` — ramdisk 仅 qcom_va 变化的证据。
- `out_phase2_boot/phase2c_v15d2/evidence/prior_images.sha256` / `prior_images.check.txt` / `prior_images.recheck.txt` — 37 项历史哈希。
- `out_phase2_boot/phase2c_v15d2/evidence/avb.info.final.txt` / `avb.verify.final.txt` — 新 AVB 验证。
- `out_phase2_boot/phase2c_v15d2/evidence/standalone_closure_v15d2/` / `merged_closure_v15d2/` — 187/190 closure。
- `out_phase2_boot/phase2c_v15d2/evidence/qemu_phase2c_v15d2_187.*` — QEMU 187 smoke。
- `out_phase2_boot/phase2c_v15d2/evidence/final_verify/` — 最终验证原始检查。
- `phase2c_v15d2_delta_from_v15d.patch` — 1 文件 2 hunks 源增量补丁。

报告结束。等待审查。
