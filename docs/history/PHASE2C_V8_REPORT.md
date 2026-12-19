# Phase 2C-v8 KGSL GMU/Governor 修复报告

> 范围：离线源码修复、离线增量构建、离线重打包、离线校验。全程未连接设备，未执行 fastboot/adb，未刷机。
> Bazel 参数：`--host_jvm_args=-Xmx2g --lto=none --jobs=2`，并保留 Kleaf unsafe headers 参数。

## 1. 结论

- v7 的 `adreno-gen8-gmu` 在 `ResMgrCalibrateDcvsLvl` 持续报 `115 1232`，随后 `id:30` 超时并打印
  `Failed to set GPU perf idx 2, bw idx 4294902015`。
- 根因是 6.18 的 830v2 GPU core 比原厂 6.6 多出 `ADRENO_GMU_AB` feature，且在
  `gen8_build_rpmh_tables()` **之前**就把 `adreno_dev->gmu_ab` 置为 `true`，导致初始 BW table
  和首次默认 vote 的 AB 输入与原厂 6.6 不同。原厂 6.6 是在首次 HFI start 之后通过
  `HFI_VALUE_GMU_AB_VOTE`(122) 才置位 `gmu_ab`。
- v8 将 `gmu_ab` 置位时机恢复到 HFI start 之后、AB 能力查询之前；初始 BW table 重新在
  `gmu_ab=0` 下构造，与原厂建表时序一致。
- v8 同时补齐 `governor_msm_adreno_tz.ko` 和 `governor_gpubw_mon.ko`，并置于 `msm_kgsl.ko` 之前。
- v8 normal 185 模块、capture 186 模块；合并 vendor_dlkm v7 后闭包分别为 188/189，0 错误。
- 两份 v8 vendor_boot AVB 均为 96 MiB、Algorithm=NONE，`verify_image` PASS；DTB 与原厂逐字节一致，
  fstab 与 bootconfig 与 v7 一致；QEMU 6.18 normal smoke test：`185 PASS / 0 FAIL / 0 Kernel findings / VERDICT PASS`。
- v7 及之前镜像均未修改（哈希已复核）。

## 2. 实机失败证据

`out_phase2_boot/phase2c/dmesg_phase2c_v7_95s.log`：

```text
[62.505084] kgsl kgsl-3d0: HW fences not supported: -22
[62.610341] adreno-gen8-gmu 3d37000.qcom,gmu: HFI Error Received: 115 1232 ResMgrCalibrateD
[63.614729] adreno-gen8-gmu 3d37000.qcom,gmu: Ack timeout for id:30 sequence=41
[63.628502] adreno-gen8-gmu 3d37000.qcom,gmu: Failed to set GPU perf idx 2, bw idx 4294902015
[63.629154] adreno-gen8-gmu 3d37000.qcom,gmu: Suspended GMU
```

`id:30` 对应 `H2F_MSG_GX_BW_PERF_VOTE`。`4294902015 = 0xFFFF00FF` 中 0xFF 为无效 bus level、
0xFFFF 为无效 AB 值；原厂 6.6 同样会发送该无效值，因此该值本身不是错误请求。

早期 probe 日志另见：

```text
[1.217527] kgsl-busmon: devfreq_add_device: Unable to find governor for the device
[1.219705] kgsl kgsl-3d0: Failed to add devfreq device for msm-adreno-tz governor: -19
```

这与 `/sys/class/kgsl/kgsl-3d0/devfreq/available_frequencies` 缺失一致，属于 governor 模块缺失；
与 GMU 的 `ResMgrCalibrateDcvsLvl` 失败分开归因。

## 3. 根因与证据

### 3.1 830v2 core feature 差异

原厂 6.6 与 6.18 的 `adreno_gpu_core_gen8_0_1` 位于 `.rodata`：

| 模块 | 符号地址 | features 字段 |
|---|---:|---|
| 原厂 6.6 `msm_kgsl.ko` | `0xfc20` | `0x003d79c6` |
| 6.18 v7 `msm_kgsl.ko` | `0x8750` | `0x103d79c6` |

差值为 `0x10000000 = BIT(28) = ADRENO_GMU_AB`。6.18 在 features 后新增 `features_standard` 字段，
因此后续字段整体后移 8 字节，但 `+0x20` 的 features 字段可直接比较。

### 3.2 原厂建表与 AB 查询时序

原厂 `gen8_gmu_probe`（`0x58d00`）在 `0x58fec` 调用 `gen8_build_rpmh_tables`，在此之前没有
写 `adreno_dev->gmu_ab` 的指令。

原厂 `gen8_hwsched_first_open`（`0x5e54c`）在 `gen8_hwsched_hfi_start` 成功之后才执行：

```text
5eaa8: mov w1, #0x7a        // HFI_VALUE_GMU_AB_VOTE = 122
5eab0: bl gen8_hwsched_hfi_get_value
5eab4: cmp w0, #1
5eadc: strb w8, [x22, #2351] // x22 = x19 + 0x30f9 -> adreno_dev + 0x3a28 = gmu_ab
```

即原厂建表时 `gmu_ab=0`，运行时查固件后才变为 1。用户实测原厂运行时 `gmu_ab=1` 与此不矛盾。

### 3.3 6.18 修复前时序

`kgsl/adreno_gen8_gmu.c` 的 `gen8_gmu_probe()` 中：

```c
if (ADRENO_FEATURE(adreno_dev, ADRENO_GMU_AB))
        adreno_dev->gmu_ab = true;

ret = gen8_build_rpmh_tables(adreno_dev);
```

建表前已置 `gmu_ab=1`。首次 boot 的 AB 查询在 `gen8_hwsched_gmu_first_boot()` 与
`gen8_gmu_first_boot()` 中，条件为 `if (adreno_dev->gmu_ab && ... == 1 ...)`。

### 3.4 对初始 BW table 的影响

`kgsl/adreno_rpmh.c` 的 `adreno_rpmh_build_bw_votes()`：

```c
tcs_cmd_data(bcms, bcm_count, gmu_ab ? levels[i] : 0x0, levels[i], ...);
```

6.18 v7 因 `gmu_ab=1`，初始 BW table 的 AB 字段为 `levels[i]`；原厂建表时 `gmu_ab=0`，
初始 AB 字段为 0。

`kgsl/adreno.c` 的 `adreno_gmu_bus_ab_quantize()`：

```c
if (!adreno_dev->gmu_ab || (ab == INVALID_AB_VALUE))
        return FIELD_PREP(GENMASK(31, 16), INVALID_AB_VALUE);
```

因此 v7 在 `gmu_ab=1` 时首次默认 bus vote 也会发送量化后的有效 AB；原厂首次默认 vote 走无效 AB 路径。
`gen8_hwsched_hfi_start()` 默认 vote 顺序为 perf vote（id 30）在前，bus vote 在后；失败日志的第一个
id:30 为 perf vote，建表阶段写入的初始 BW table AB 字段是首次 DCVS/RSCC 校准路径上最直接的差异输入。

### 3.5 固件函数名证据

`gen80000_gmu.bin` 中与失败相关的字符串：

```text
0xef24 ResMgrCalibrateDcvsLvl
0xef3c RsccSetVoltageVoteData
0xef53 RsccComputeAbVote
0xef74 RsccSendVoting
0xee1d PwrClxPrePerfChangecb
```

失败函数与 `RsccComputeAbVote` 相邻，说明 DCVS level 校准路径会使用 RSCC/AB vote，支持上述时序差异。

详细证据见 `out_phase2_boot/phase2c_v8/evidence/gmu_resmgr_root_cause.txt`。

## 4. v8 源码修改

补丁：`out_phase2_boot/phase2c_v8/evidence/phase2c_v8_kgsl_gmu_fix.patch`（SHA256
`26960d5760b2dcf4cc2fa12b6b4d20a1c62959c12b7ae6cb2ee6eb6fe916915d`）。

改动包括：

1. `kgsl/adreno_gen8_gmu.c`
   - 删除 `gen8_gmu_probe()` 中 `gen8_build_rpmh_tables()` 之前的 `gmu_ab=true`。
   - 在非 hwsched 的 `gen8_gmu_first_boot()` 中，于 `gen8_hfi_start()` 成功后、AB 查询前按
     `ADRENO_GMU_AB` feature 置 `gmu_ab=true`。
2. `kgsl/adreno_gen8_hwsched.c`
   - 在 `gen8_hwsched_gmu_first_boot()` 中，于 `gen8_hwsched_hfi_start()` 成功后、AB 查询前按
     feature 置 `gmu_ab=true`。
3. `kgsl/adreno_gen8_hwsched_hfi.c`
   - 在 `gen8_hwsched_hfi_start()` 的首次启动路径增加 2 行 `dev_info` 诊断：
     - GMU core/pwr/hfi 版本；
     - `gpu_level_num`、`gmu_level_num`、`ddr_table_count`、`gmu_ab`、`gx_votes[1]` 与 `gx_votes[2]`。
   - 诊断由 `!test_bit(GMU_PRIV_FIRST_BOOT_DONE, &gmu->flags)` 限定为首次启动；格式串为：

```text
GMU version core=%u.%u.%u pwr=%u.%u.%u hfi=%u.%u.%u
DCVS table gpu_level_num=%u gmu_level_num=%u ddr_table_count=%d gmu_ab=%d gx1[vote=%#x dep=%#x freq=%u] gx2[vote=%#x dep=%#x freq=%u]
```

### 4.1 次要观察项（v8 未修改）

原厂 6.6 使用 CLX v1 table（version=1，GFX data0=0x31370002），6.18 使用
`hfi_clx_table_v2_cmd`（version=(2<<16)|1，GFX data0=0x31370000）。当前没有证据表明固件明确拒绝 v2，
且失败函数名为 `ResMgrCalibrateDcvsLvl` 而非 CLX 处理函数，因此 v8 未盲目修改 CLX table；
该差异保留为后续实机日志的次要核对项。若 AB 时序修复后仍失败，再评估恢复 v1 table。

### 4.2 governor softdep 说明

6.18 `msm_kgsl.ko` 的 `MODULE_SOFTDEP` 还包含 `governor_msm_adreno_ro`。v8 按本轮要求只补齐
`governor_msm_adreno_tz.ko` 与 `governor_gpubw_mon.ko`，未新增 `governor_msm_adreno_ro.ko`；
该名称在 `modules.softdep` 中仍是可选 softdep，不影响本轮两个 governor 的加载顺序。

## 5. 构建与产物

构建日志：`out_phase2_boot/phase2c_v8/evidence/build_phase2c_v8.log`。

| 模块 | 目标 | 大小 (B) | SHA256 |
|---|---|---:|---|
| `msm_kgsl.ko` | `//kgsl:sun_perf_msm_kgsl` | 3398512 | `de4e7ad9a6f9e19bc6972f14c195fc953f9845868599c64627fe39b3f00d0b3a` |
| `governor_msm_adreno_tz.ko` | `//soc-repo:sun_perf/drivers/devfreq/governor_msm_adreno_tz` | 27560 | `90b89d271b93cf101c139e300c28cd72f9af15d1607809e54bef2a9048124e7f` |
| `governor_gpubw_mon.ko` | `//soc-repo:sun_perf/drivers/devfreq/governor_gpubw_mon` | 16408 | `cab48326cac668cca3b97b8855576bf1238f561cbf081b1bd9a8277452976a8d` |

模块依赖：

- `msm_kgsl.ko`: `softdep=pre: arm_smmu nvmem_qfprom socinfo governor_msm_adreno_tz governor_gpubw_mon governor_msm_adreno_ro`
- `governor_msm_adreno_tz.ko`: `depends=qcom-scm`
- `governor_gpubw_mon.ko`: `depends=`（无模块依赖）

## 6. v8 镜像与模块布局

打包日志：`out_phase2_boot/phase2c_v8/evidence/package_phase2c_v8.log`。

| 镜像 | 大小 (B) | SHA256 |
|---|---:|---|
| `vendor_boot_618_phase2c_v8_avb.img` | 100663296 | `29604578318593940db95fd99656c53dd43467a80179dfb9ffc9683a72bc4aa7` |
| `vendor_boot_618_phase2c_v8_capture_avb.img` | 100663296 | `fefd840e00cef9fbd3d6f9d374cd0f09944c40d772b4b0e1ac674ae382db100a` |
| `vendor_dlkm_618_v7.img`（复用，未改） | 270336 | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` |

- normal：185 模块；capture：186 模块。
- 相对 v7：仅替换 `msm_kgsl.ko`，新增 `governor_msm_adreno_tz.ko`、`governor_gpubw_mon.ko`；
  其余 182/183 个模块哈希完全不变。
- `modules.load` / `modules.load.recovery` 中顺序为：
  `governor_msm_adreno_tz.ko` → `governor_gpubw_mon.ko` → `msm_kgsl.ko`；
  `eud.ko` 仍位于 `dwc3-msm.ko` 之前。
- capture 首行仍为 `k90_boot_dumper.ko`，cmdline 仍含 `k90_boot_dumper.delay_sec=95`。
- 继续复用 v7 `fstab.qcom`、7 行 bootconfig（末行 `androidboot.selinux=permissive`）、原厂 DTB、
  96 MiB AVB Algorithm=NONE footer。
- v7 两个 vendor_boot 镜像和 `vendor_dlkm_618_v7.img` 哈希全部复核未变。

## 7. 离线校验结果

完整日志：`final_verification_phase2c_v8.txt`。

| 检查 | 结果 |
|---|---|
| v8 normal/capture AVB `verify_image` | PASS（footer NONE、sha256 hash 校验成功） |
| 两份 v8 DTB 与原厂 DTB | 逐字节一致 |
| fstab 与 v7 | 逐字节一致 |
| bootconfig 与 v7 | 逐字节一致；7 行；末行 permissive |
| v8 normal 模块数 | 185 |
| v8 capture 模块数 | 186 |
| 相对 v7 模块增量 | 仅新增两个 governor，替换 `msm_kgsl.ko` |
| normal 独立闭包 | 185，0 未解析 / 0 CRC mismatch / 0 bad vermagic / 0 duplicate exports |
| capture 独立闭包 | 186，同上 |
| normal 合并闭包（vendor_dlkm v7 +3） | 188，0 错误 |
| capture 合并闭包（vendor_dlkm v7 +3） | 189，0 错误 |
| vendor_dlkm v7 内容/SELinux | 未变，提取哈希与 SELinux xattr 检查 PASS |
| QEMU 6.18 normal smoke | `185 PASS / 0 FAIL / 0 Kernel findings / VERDICT PASS` |

## 8. 文件清单

- 根因证据：`out_phase2_boot/phase2c_v8/evidence/gmu_resmgr_root_cause.txt`
- 源码补丁：`out_phase2_boot/phase2c_v8/evidence/phase2c_v8_kgsl_gmu_fix.patch`
- 构建日志：`out_phase2_boot/phase2c_v8/evidence/build_phase2c_v8.log`
- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v8.sh`
- 校验脚本：`out_phase2_boot/scripts/final_verification_phase2c_v8.sh`
- 最终校验：`final_verification_phase2c_v8.txt`
- 本报告：`PHASE2C_V8_REPORT.md`

## 9. 后续实机验证要点

v8 首次启动应出现新增的 2 行日志，直接核对：

```text
GMU version core=... pwr=... hfi=...
DCVS table gpu_level_num=... gmu_level_num=... ddr_table_count=... gmu_ab=0 gx1[...] gx2[...]
```

- 日志中首次启动时 `gmu_ab=0` 是预期值；HFI 查询成功后运行时应变为 1。
- 若 `gx_votes[1]/[2]` 与原厂一致且 `ddr_table_count` 正常，但仍出现 HFI error，则优先检查 CLX v2 兼容性。
- 若 governor 相关 `devfreq_add_device` 错误消失，则 `/sys/class/kgsl/kgsl-3d0/devfreq/available_frequencies` 应恢复。
