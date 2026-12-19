# Phase 2C-v9 报告：移除 6.18 coldboot 额外的正常 H2F_MSG_START

日期：2026-12-16  
项目目录：`/home/kokomi/projects/k90kernel`  
6.18 构建树：`/home/kokomi/kernel_work/android17-6.18`  
目标：在保持 v8 已交付内容不回退的前提下，修复 coldboot 阶段 GMU `ResMgrCalibrateDcvsLvl` error 115 / line 1232。

> 范围声明：本阶段全程离线。没有连接设备，没有运行 `adb`/`fastboot`，没有刷机。以下验证均为离线构建、镜像解包、闭包检查、AVB 校验与 QEMU smoke；**v9 尚未实机验证**。

## 1. 结论摘要

- v8 报告中的“AB vote 时序是根因”结论被 v8 实机日志推翻：设置 `gmu_ab=0` 后仍然出现同一 `ResMgrCalibrateDcvsLvl` error 115 / line 1232。AB 不是根因。
- Stock 6.6 `gen8_hwsched_hfi_start` 在 coldboot 没有发送正常 `H2F_MSG_START`；它唯一发送的 `H2F_MSG_START` 是 warmboot replay 使用的 `RECORD | NOP` 版本，header 为 `0x000c000a`。
- 6.18 的 coldboot 路径先执行正常 `H2F_MSG_START`，随后又发送 `RECORD | NOP` 版本。v8 HFI Q0 中同时存在 normal header `0x50e0010a` 和 RECORD_NOP header `0x51ec010a`，直接证实了这条多余消息。
- v9 的源码修复是：在 `gen8_hwsched_hfi_start()` 中不再调用 normal `send_start_msg()`，保留 `send_warmboot_start_msg()`；保留 v8 的 `gmu_ab` 延迟启用和首启诊断日志；保留 v8 的两个 governor 及其加载顺序。
- v9 构建、打包和离线闭包验证完成。QEMU 6.18 normal smoke 结果为 185/185 模块 PASS、0 Kernel findings。

## 2. v8 实机证据和根因修正

v8 在加入 `gmu_ab` 延迟启用后仍失败。v8 实机验证中强制关闭 AB 的实验仍然得到同样的 GMU 固件错误，因此 AB 时序不能解释该失败。v8 产物本身未被修改，但其旧根因结论已在 v9 报告和证据中明确纠正。

v8 实机记录：

- `out_phase2_boot/phase2c/dmesg_phase2c_v8_95s.log`
- `out_phase2_boot/phase2c/v8_live_logcat.log`
- `out_phase2_boot/phase2c/rawdump_v8.bin`

v8 反汇编/固件分析中已排除或不作为主因的候选：AB vote、CLX 表、AHB fence、GMU DCVS request、RSCC wakeup 缺失、GMU clock 设置、`gpu_cc-sun sync_state`、stock 是否发送首次 default perf vote。Stock 6.6 在首次 HFI start 中确实调用 `kgsl_pwrctrl_setup_default_votes`，该点也不再作为差异依据。

## 3. Stock 6.6 与 6.18 的二进制证据

### 3.1 Stock 6.6

Stock `msm_kgsl.ko` 的 `gen8_hwsched_hfi_start` 位于 `0x632b4`。其 `H2F_MSG_START` 路径仅在 `warmboot_enabled` 时执行：

```text
636c4: ldrb  w8, [x21, #817]        ; warmboot_enabled
636c8: cbz   w8, 636f0
636cc: mov   w8, #0xa
636d8: movk  w8, #0xc, lsl #16
636e0: str   w8, [sp, #4]           ; 0x000c000a = RECORD|NOP + H2F_MSG_START
636e4: bl    gen8_hfi_send_generic_req
```

`0xc0000` 对应 `HFI_MSG_RECORD(0x80000) | HFI_MSG_NOP(0x40000)`，消息 id 为 10（`H2F_MSG_START`）。Stock 没有发送 normal `H2F_MSG_START` 的 coldboot 路径。

### 3.2 6.18 与 v8 Q0

6.18 的 `gen8_hwsched_hfi_start()` 在 v9 之前先调用 normal `send_start_msg()`，之后调用 `send_warmboot_start_msg()`；后者的 header 经过 `RECORD_NOP_MSG_HDR()` 处理。

v8 rawdump 恢复出的 HFI Q0 数据中，id=10、size=1 的记录为：

```text
Q0 offset 0x260  header=0x4f5c010a  nop=1 record=1  seq=79
Q0 offset 0x8e0  header=0x50e0010a  nop=0 record=0  seq=80   <- normal H2F_MSG_START
Q0 offset 0xbc0  header=0x51ec010a  nop=1 record=1  seq=81   <- RECORD_NOP H2F_MSG_START
```

其中 normal start 的 NOP/RECORD 位未置位，且出现在默认 perf vote 之前。完整固件和 Q0 证据见：

- `out_phase2_boot/phase2c_v9/evidence/gmu_resmgr_115_1232_disasm.txt`
- `/tmp/hfi_mem_v8.bin`（由 `rawdump_v8.bin` 提取）

### 3.3 固件错误路径

`gen80000_gmu.bin` 的 `ResMgrCalibrateDcvsLvl` 位于 runtime `0xf720`，错误日志路径位于 `0xf784..0xf79a`：在 GX 频率/状态字段未通过有效位检查时，以 `r2=0x4d0`（1232 行）、`r1=0x73`（115）调用日志函数。`GmuPwrGxBwVote`（`0x521c`）、`GmuPwrQueryGxPowerState`（`0x5304`）和读取 GX 状态的 `0xe580` 已随证据文件保存。

6.18 额外执行的 normal start 会在 default perf vote 之前再次进入固件的 GX power-on / HFI start 路径。结合固件错误路径和 v8 Q0 的时序，v9 的修复假设是：这条额外消息使 RSCC GX frequency 仍为 0，随后在 `ResMgrCalibrateDcvsLvl` 报 error 115 / line 1232。该因果链尚待 v9 实机日志验证。v9 因此移除 normal start，只保留 stock 对应的记录型消息。

## 4. v9 源码修改

修改文件：`/home/kokomi/kernel_work/android17-6.18/kgsl/adreno_gen8_hwsched_hfi.c`

1. `send_start_msg()` 标记为 `static int __maybe_unused send_start_msg(...)`，保留函数实现但不再从 coldboot 路径调用。
2. 在 `gen8_hwsched_hfi_start()` 中移除 `send_start_msg(adreno_dev)` 调用，并加入说明 stock 只发送 RECORD_NOP start 的注释。
3. 保留 `send_warmboot_start_msg(adreno_dev)`，即 stock 的 `RECORD | NOP` `H2F_MSG_START`。
4. 保留 v8 的 `gmu_ab` 延迟启用、首启 `dev_info` 诊断和两个 governor 的加载顺序。
5. 未修改 `adreno_gen8_gmu.c`、`adreno_gen8_hwsched.c` 或 v8 的其他改动。

累计补丁（相对 v8 之前的原始源码，包含 v8 + v9 全部 KGSL 修改）：

- `out_phase2_boot/phase2c_v9/evidence/phase2c_v9_fix.patch`
- 根目录副本：`phase2c_v9_fix.patch`

## 5. 构建

构建使用 Bazel，保持 v9 约束参数：

```bash
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //kgsl:sun_perf_msm_kgsl \
  //soc-repo:sun_perf/drivers/devfreq/governor_msm_adreno_tz \
  //soc-repo:sun_perf/drivers/devfreq/governor_gpubw_mon
```

构建日志：`out_phase2_boot/phase2c_v9_build.log`，结果为 `Build completed successfully`，EXIT=0。仅有已有的无关 warning（例如 `kgsl_regulator_disable_wait` unused），没有新增的错误；`send_start_msg` 使用了 `__maybe_unused`。

新模块：

```text
c04dcfc4f0a624761fdc3949bbe225ad52c2895f6c34f78f30b658fb8b596055  msm_kgsl.ko
90b89d271b93cf101c139e300c28cd72f9af15d1607809e54bef2a9048124e7f  governor_msm_adreno_tz.ko
cab48326cac668cca3b97b8855576bf1238f561cbf081b1bd9a8277452976a8d  governor_gpubw_mon.ko
```

两个 governor 与 v8 **逐字节相同**，未重新引入新版本。

## 6. 镜像、打包和哈希

v9 打包脚本：`out_phase2_boot/scripts/package_phase2c_v9.sh`；日志：`out_phase2_boot/phase2c_v9_package.log`。

| 产物 | SHA256 | 大小 |
|---|---|---:|
| `vendor_boot_618_phase2c_v9_avb.img` | `cee19ccc9dc5064e3444fc67faf11ba6b1a397d39097a287164542b0a40daa39` | 100663296 |
| `vendor_boot_618_phase2c_v9_capture_avb.img` | `2464cc701a74b0e3cf5466a7df73f84c868065c837e7f36b6f9806201b658feb` | 100663296 |
| `vendor_dlkm_618_v7.img`（复用，未改） | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` | 270336 |

未签名镜像（打包目录内）：

- normal pure SHA256 `04479e95f9f2c2d51d0b3e6406e94b4c8a25a508f08bcf1a21666bf16b165f71`，大小 11366400。
- capture pure SHA256 `5616786feb2170f98dcc70db8c39910eafd7284a2bc0b7035189c58a280f2643`，大小 11370496。

打包结果：

```text
normal: expected=185, load=185, dep=185; governors inserted before msm_kgsl
capture: expected=186, load=186, dep=186; governors inserted before msm_kgsl
normal staged=192 extracted=192 missing=0 extra=0 diff=0; RAMDISK_HASH_VERIFY=PASS
capture staged=193 extracted=193 missing=0 extra=0 diff=0; RAMDISK_HASH_VERIFY=PASS
PHASE2C_V9_PACKAGE=PASS
```

## 7. 离线最终验证

验证脚本：`out_phase2_boot/scripts/final_verification_phase2c_v9.sh`  
完整输出：`out_phase2_boot/phase2c_v9/evidence/final_verification_phase2c_v9.txt`

| 检查项 | 结果 |
|---|---|
| normal / capture AVB `verify_image` | PASS / PASS |
| DTB 与原厂 `stock` 逐字节比较 | PASS（两份均一致） |
| fstab.qcom、7 行 bootconfig 与 v7 比较 | PASS |
| normal 模块集合 / `modules.load` / `modules.dep` | 185 / 185 / 185 PASS |
| capture 模块集合 / `modules.load` / `modules.dep` | 186 / 186 / 186 PASS |
| capture 首行及延迟参数 | `k90_boot_dumper.ko`，`k90_boot_dumper.delay_sec=95` PASS |
| 两个 governor 位于 `msm_kgsl.ko` 之前 | PASS |
| `eud.ko` 位于 `dwc3-msm.ko` 之前 | PASS |
| 合并 `vendor_dlkm_618_v7.img` 后闭包 | normal 188 / capture 189，0 unresolved、0 CRC mismatch、0 bad vermagic、0 duplicate exports PASS |
| 独立 vendor_boot 闭包 | normal 185 / capture 186，0 unresolved、0 CRC mismatch、0 bad vermagic、0 duplicate exports PASS |
| QEMU 6.18 normal smoke | 185 modules PASS、0 FAIL、0 Kernel findings、VERDICT PASS |

最终输出尾部：

```text
PHASE2C_V9_PACKAGE=PASS
PHASE2C_FINAL_VERIFICATION_V9=PASS
EXIT=0
```

## 8. v8 及更早产物未被修改

已重新核验：

- v8 normal AVB：`29604578318593940db95fd99656c53dd43467a80179dfb9ffc9683a72bc4aa7`
- v8 capture AVB：`fefd840e00cef9fbd3d6f9d374cd0f09944c40d772b4b0e1ac674ae382db100a`
- v8 `msm_kgsl.ko`：`de4e7ad9a6f9e19bc6972f14c195fc953f9845868599c64627fe39b3f00d0b3a`
- v8 两个 governor：`90b89d271b93cf101c139e300c28cd72f9af15d1607809e54bef2a9048124e7f`、`cab48326cac668cca3b97b8855576bf1238f561cbf081b1bd9a8277452976a8d`
- `vendor_dlkm_618_v7.img`：`a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`

v8 的脚本、镜像、源码备份和报告均未被覆盖；v9 只新增了 v9 脚本、证据、镜像、补丁和本报告。

## 9. 限制与后续

- v9 是离线验证结果，不包含实机验证。需要后续在人工审查后进行实机测试，确认 `ResMgrCalibrateDcvsLvl` error 115 / line 1232 是否消失。
- 如果 v9 实机仍失败，下一轮应优先采集 v9 HFI Q0 和 GMU 日志/rawdump，确认 normal start 已消失，并重新评估固件 `GmuPwrGxBwVote`/GX 状态路径；不应继续沿用已被否定的 AB 根因。
- v9 保留了 v8 的 `gmu_ab` 延迟启用和诊断输出，便于下一轮日志对照。

## 10. 交付物

- 镜像：`out_phase2_boot/vendor_boot_618_phase2c_v9_avb.img`、`out_phase2_boot/vendor_boot_618_phase2c_v9_capture_avb.img`
- 打包目录：`out_phase2_boot/phase2c_v9/`
- 验证脚本和输出：`out_phase2_boot/scripts/final_verification_phase2c_v9.sh`、`out_phase2_boot/phase2c_v9/evidence/final_verification_phase2c_v9.txt`
- 固件/反汇编证据：`out_phase2_boot/phase2c_v9/evidence/gmu_resmgr_115_1232_disasm.txt`
- 累计源码补丁：`out_phase2_boot/phase2c_v9/evidence/phase2c_v9_fix.patch`
- 报告：`PHASE2C_V9_REPORT.md`
