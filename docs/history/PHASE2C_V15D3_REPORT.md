# Phase 2C-v15D3：Cesta mode2 失败瞬间只读快照（纯诊断）

**日期：** 2026-12-16（+08:00）

**状态：** 离线构建与验证完成；等待审查。未连接设备、未运行 adb/fastboot、未刷机。

**性质：** 只在 `sde_cesta.c` 的失败路径增加只读快照；不修改 mode2 失败根因、不修改调用者 `-EBUSY` 处理、不修改 timeout/panic 策略。

## 0. 交付与结论摘要

| 项目 | 结果 |
|---|---|
| 唯一代码变化 | `vendor/qcom/opensource/display-drivers/msm/sde_cesta.c`（1 个文件，3 个 hunk） |
| 唯一 ramdisk 变化 | `lib/modules/msm_drm.ko` |
| 新 `msm_drm.ko` | sha256 `904a2cfe5958c9dfd85ca50565effde85ad26eff2a3ca23caa4b506e082a5c43`；4,182,848 B；Build ID `0bfe3f90ebb0c0549f3e7ad19b93be0f3b0fed62` |
| 旧 `msm_drm.ko`（v15D2） | sha256 `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6` |
| `qcom_va_minidump.ko` | 保持 `a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f`（未重建） |
| AVB 镜像 | `11c90f4261f1224828276472a94ada00f23782e28e196bc04afa0a3e01bd4786`；100,663,296 B |
| 纯镜像 | `7c71645a8cfc657a31de0a3f74d18df963ffbb779cc76713560009b491f66c42`；11,399,168 B |
| 源补丁 | [phase2c_v15d3_delta_from_v15d2.patch](/home/kokomi/projects/k90kernel/phase2c_v15d3_delta_from_v15d2.patch) sha256 `3a8f93e9c010e26df0e6134ecd4c1ec76ebd62349c3b5f8c9ad9f4ebcf4e5bc6` |
| 最终验证 | [final_verification_phase2c_v15d3.txt](/home/kokomi/projects/k90kernel/final_verification_phase2c_v15d3.txt) sha256 `0a0da0d4c97b079a8e3ac6b7947ed0f44c593ec2e91bf3a5b079107f49735e6f` |

**本轮只回答“失败瞬间能读到什么”，不回答“mode2 为什么失败”。** 快照会在下一次审查通过的实机采集中给出以下对照值：

- `pre_clk`：`msm_dss_enable_clk(..., false)` 之前；
- `post_clk`：该调用之后、mode2 检查之前；
- `post_check`：`_sde_cesta_check_mode2_entry_status()` 返回失败之后、`sde_cesta_resource_disable()` 返回之前；
- 同时记录该次 `msm_dss_enable_clk(false)` 的返回值 `clk_ret`。

**未越权/未引入副作用的部分**：新增 helper 只调用 `dss_reg_r`，不调用 `dss_reg_w`；不修改时钟框架、不添加导出、不新增 GDSC/clock 映射。**GDSC 硬件状态和 Cesta 时钟 enable count 本轮都拿不到**，报告中明确标注（见 §2.2、§2.4）。

**严格保留的边界**：`sde_cesta_resource_disable()` 的 10 次 × 50 µs trial、失败返回路径、`msm_dss_enable_clk(false)` 的位置、所有 timeout/panic 策略、`sde_power_handle.c` 的 `-EBUSY` 忽略逻辑均未改动；`sde_cesta_hw.c` 的 mode2 检查也未改动。

## 1. 输入与构建

### 1.1 基线与只读输入

- v15D2 基线：`msm_drm.ko` sha256 `82df...`，`qcom_va_minidump.ko` sha256 `a0d8...`，AVB `6bfd...`，纯镜像 `debb...`。
- 本轮 display target 基线源 `sde_cesta.c` 被保存到 `out_phase2_boot/phase2c_v15d3/evidence/pre_v15d3/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c`，sha256 `825fbccf9e73217cf14e495b4513a528b60a4506b2eb19217786bec6c8039501`。
- 历史 v15D2 最终验证/报告/补丁/分析、v15D2 rawdump/KVA/strings 以及本轮使用的 v15D2 镜像均未修改；最终验证对其逐一校验（§4.3）。

### 1.2 构建记录

只构建 display target：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers
```

- 结果：`BUILD_RC=0`，`Build completed successfully`；耗时 79.038 s；3 total actions（1299 action cache hit，1 internal，2 linux-sandbox）。
- 构建日志：`out_phase2_boot/phase2c_v15d3_build.log`；完整命令记录：`out_phase2_boot/phase2c_v15d3/evidence/build_command_v15d3.txt`（sha256 `01f2a2be1959bc613ad8a627a53485c1293e5d77fdd75de7a72dd7975368bdea`）。
- 输出：`bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko`。没有重建 `qcom_va_minidump.ko`、`msm_kgsl.ko` 或 `vendor_dlkm`。
- 构建只分析/构建 display target；`build_command_v15d3.txt` 和日志均记录了目标。

### 1.3 代码变化

- 文件：`/home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c`。
- 当前 sha256：`edac684fcbfa872648bdebbf78ab1ec6dffdffa8104c9093f7ca63b5f2b523b5`。
- 变化：3 个 hunk；只增加 read-only 寄存器偏移宏、快照结构、`_sde_cesta_read_fail_snapshot()`、局部变量以及失败分支中的打印/事件。
- 没有修改 `sde_power_handle.c`、`msm_drv.c`、`sde/sde_kms.c`、`sde_cesta_hw.c`、`sde_cesta.h` 或任何 caller。

## 2. 新增快照（本轮核心）

### 2.1 读取点与局部存储

源文件行号（当前 `sde_cesta.c`）：

| 位置 | 行 | 动作 |
|---|---|---|
| 宏定义 | 36–44 | `SDE_CESTA_SNAP_*` 只读寄存器偏移 |
| 快照结构 | 46–55 | `sde_cesta_fail_snapshot`（8 个 u32） |
| 读 helper | 923–945 | `_sde_cesta_read_fail_snapshot()`，仅 `dss_reg_r` |
| 局部变量 | 953、955 | `snap_pre/snap_post/snap_fail` 与 `clk_ret` |
| pre_clk | 995 | 在 `msm_dss_enable_clk(false)` 前读取并存入 `snap_pre` |
| 调用 | 996 | `clk_ret = msm_dss_enable_clk(mp->clk_config, mp->num_clk, false);` |
| post_clk | 997 | 在调用后、mode2 检查前读取并存入 `snap_post` |
| mode2 | 999 | 原 `_sde_cesta_check_mode2_entry_status(cesta_index)` 调用不变 |
| post_check | 1002 | 仅在 `ret` 非 0 时读取 `snap_fail` |
| 输出 | 1003 | `SDE_DIAG cesta_fail_snapshot:` 一行 |
| evtlog | 1013–1017 | 仅在失败时写 1 个 12 值 `SDE_EVT32` |
| 返回 | 1018 | 原 `return ret;` 不变 |

新增 helper 的读取点使用 `cesta->rscc_io`、`cesta->wrapper_io`、`cesta->scc_io[0]`、`cesta->disp_cc_io`，调用 `dss_reg_r()`（声明见 `include/linux/sde_io_util.h:31`）。`snap_pre`/`snap_post` 是普通局部变量，不在成功路径输出；只有 mode2 失败分支打印并写 evtlog。

### 2.2 寄存器清单与绝对地址

Cesta DT 地址来自 `k90_annibale_dump/info/fdt.dts:41435-41449`（`reg` 行在 41446）；偏移与 `sde_cesta_hw.c:15-29` 的既有定义一致。

| 基址（DT） | 偏移 | 寄存器/字段 | 读取点 | 属性 |
|---|---|---|---|---|
| `0xaf20000` (`sde_rsc_rscc`) | `+0x2d0` | `RSCC_SEQ_PWR_CTRL_STATUS` | pre_clk/post_clk/post_check | 20.004 失败瞬间及紧邻前后；本次新增的是这三个时点的读回，既有 mode2 检查已有最终读取 |
| `0xaf30000` (`sde_rsc_wrapper`) | `+0x24` | `RSCC_PWR_CTRL`（`pwr_event`） | pre_clk/post_clk/post_check | 同上 |
| `0xaf31000` (`scc_0`) | `+0x0` | `SCC_CTRL` | pre_clk/post_clk/post_check | 同上 |
| `0xaf31000` (`scc_0`) | `+0x4` | `SCC_OVERRIDE_CTRL` | pre_clk/post_clk/post_check | 同上 |
| `0xaf31000` (`scc_0`) | `+0x8` | `SCC_CLK_GATE_SEL` | pre_clk/post_clk/post_check | 这是 SCC 时钟门控选择，不是 Cesta branch/core/xo 的 enable count |
| `0xaf31000` (`scc_0`) | `+0x10` | `SCC_HW_STATE_READBACK` | pre_clk/post_clk/post_check | 同上 |
| `0xaf31000` (`scc_0`) | `+0x20` | `SCC_DEBUG_FLUSH_MISSED` | pre_clk/post_clk/post_check | 只读；clear 寄存器 `+0x24` 未读写 |
| `0xaf0f000` (`disp_cc`) | `+0x0` | `DISP_CC_MISC_CMD` | pre_clk/post_clk/post_check | 这是 Cesta 映射的 0x10 字节 misc 区；**不是 GDSC 寄存器** |

`RSCC_SEQ_PWR_CTRL_STATUS` 的 BIT(12) 是既有 mode2 成功指示（`sde_cesta.c:207`）；本快照读取并打印整字，后续审查可同时看 BIT(12) 与 `clk_ret`、前后 `rscc` 的变化。

**没有读取/没有能力读取**：

- `disp_cc_mdss_core_gdsc` 的 GDSC 状态寄存器：`dispcc` 基址 `0xaf00000`（DT `clock-controller@af00000`，`fdt.dts:9978-9980`），GDSC `gdscr=0x9000`，即 `0xaf09000`；Cesta 的 `disp_cc_io` 只映射 `0xaf0f000` 长度 `0x10`（DT `reg` 行 41446），不覆盖 `0xaf09000`。没有安全且只读的既有访问器；本轮没有新增 ioremap/regmap/时钟/consumer 映射，因此**未读 GDSC 硬件状态**。Cesta 里已有的 B 打印只显示 Linux genpd/设备状态，不等于 GDSC 零寄存器。
- Cesta `branch_clk/core_clk/xo` 的 enable count 或内部 enabled 状态：`__clk_get_enable_count` 未导出；未修改 clock framework、未添加导出、未改共享内核。**enable count 不可得**。本快照记录 `SCC_CLK_GATE_SEL`、`SCC_CTRL`、`DISP_CC_MISC_CMD` 和 `clk_ret`，但它们均**不能**当作 Cesta 三路时钟的 enable count；现有 B 仅打印 `clk_get_rate` 的 19.2 MHz，也不作为 enabled 证据。
- `SCC_DEBUG_FLUSH_MISSED_CLEAR`：写-only 清除寄存器；本 helper 不读不写，避免副作用。

### 2.3 准确的打印字符串

失败时输出（前面的 `pr_fmt` 函数/行号前缀和 `[sde error cesta]` 由已有的打印宏生成；以下消息主体部分按下述格式输出）：

```text
SDE_DIAG cesta_fail_snapshot: checkpoint=pre_clk rscc=0x%x pwr=0x%x scc_ctrl=0x%x scc_ovr=0x%x scc_clk_gate=0x%x scc_hw=0x%x scc_flush=0x%x disp_cc_misc=0x%x checkpoint=post_clk rscc=0x%x pwr=0x%x scc_ctrl=0x%x scc_ovr=0x%x scc_clk_gate=0x%x scc_hw=0x%x scc_flush=0x%x disp_cc_misc=0x%x checkpoint=post_check rscc=0x%x pwr=0x%x scc_ctrl=0x%x scc_ovr=0x%x scc_clk_gate=0x%x scc_hw=0x%x scc_flush=0x%x disp_cc_misc=0x%x clk_ret=%d
```

可直接 grep 的前缀是 `SDE_DIAG cesta_fail_snapshot:`。字段顺序与 §2.2 表格一致：`rscc`=`RSCC_SEQ_PWR_CTRL_STATUS+0x2d0`，`pwr`=`RSCC_PWR_CTRL+0x24`，`scc_ctrl`/`scc_ovr`/`scc_clk_gate`/`scc_hw`/`scc_flush` 均为 `scc_0`，`disp_cc_misc`=`DISP_CC_MISC_CMD`，`clk_ret` 为 `msm_dss_enable_clk(false)` 返回值。每个 checkpoint 的 8 个字段按上述顺序出现。

失败分支还写入一个 12 值 `SDE_EVT32`（source 1013–1017），顺序为：

`pre.rscc, post.rscc, fail.rscc, pre.pwr, post.pwr, fail.pwr, pre.scc_ctrl, post.scc_ctrl, fail.scc_ctrl, fail.scc_hw, fail.scc_flush, clk_ret`。

成功路径不打印、不写该事件。

### 2.4 时间属性与已知副作用边界

- `pre_clk`：20.004 失败的这次 disable 调用中、`msm_dss_enable_clk(false)` 之前；不是 re-enable 后。
- `post_clk`：同一次调用中、时钟调用之后、mode2 检查之前。
- `post_check`：同一次调用中、`_sde_cesta_check_mode2_entry_status()` 已返回 -EBUSY 之后；**位于既有 `_sde_cesta_log_status()` 诊断之后**，因为 mode2 失败函数内部会先调用该既有诊断。
- `clk_ret`：来自第 996 行调用；该函数 disable 分支可能始终返回 0，因此 `clk_ret==0` 不能单独证明时钟已关。
- `snap_fail.scc_flush`：既有 mode2 失败诊断 `_sde_cesta_hw_get_status()` 会写 `DEBUG_FLUSH_MISSED_CLEAR`，所以失败后读取的 flush 值可能已经被既有诊断清零；`pre_clk`/`post_clk` 的 flush 值才是在 mode2 诊断前的读数。这个副作用不是本轮新增的，但必须作为判读限制。
- 新增 helper 自身没有写寄存器；既有 B 诊断（`_sde_cesta_log_status` / `_sde_cesta_hw_get_status`）原本就包含调试选择/清零写，未修改。
- 所有上述读值在此轮**还没有实机数据**；本轮不声称已经观测到任何数值，只构建了获取它们的镜像。

### 2.5 控制流、时序和返回值未改变

- `sde_cesta_resource_disable()` 的 first-disable 分支、SW 客户端投票、`sde_power_mmrm_reserve`、`msm_dss_enable_clk(false)`、10×50 µs mode2 trial、`usleep_range(500, 510)`、失败返回和成功返回均未改动。
- 唯一对时钟调用的文本变化是把原忽略返回值改为 `clk_ret = ...`；返回值仍不参与控制流，也没有新增 `if (clk_ret)`。
- 没有修改 `sde_cesta_hw.c` 的 `_sde_cesta_check_mode2_entry_status()`，没有改变 trial 数/间隔。
- 没有修改 `sde_power_handle.c` 对 `cesta_ret` 的忽略，也没有修改 `msm_runtime_suspend()` 的 `return 0`；没有新增 retry、timeout 或 panic 策略。
- 没有修改 `sde_cesta.c` 之外的文件；源 patch 仅 1 个文件、3 个 hunk（`phase2c_v15d3_delta_from_v15d2.patch`）。

## 3. 镜像、模块与打包验证

### 3.1 交付镜像

| 交付物 | 路径 | sha256 | 大小 |
|---|---|---|---|
| v15D3 AVB | `out_phase2_boot/vendor_boot_618_phase2c_v15d3_avb.img` | `11c90f4261f1224828276472a94ada00f23782e28e196bc04afa0a3e01bd4786` | 100,663,296 B |
| v15D3 纯镜像 | `out_phase2_boot/phase2c_v15d3/vendor_boot_618_phase2c_v15d3.img` | `7c71645a8cfc657a31de0a3f74d18df963ffbb779cc76713560009b491f66c42` | 11,399,168 B |
| v15D3 msm_drm.ko | `out_phase2_boot/phase2c_v15d3/evidence/msm_drm.ko` | `904a2cfe5958c9dfd85ca50565effde85ad26eff2a3ca23caa4b506e082a5c43` | 4,182,848 B |
| qcom_va_minidump.ko | `out_phase2_boot/phase2c_v15d3/evidence/qcom_va_minidump.ko` | `a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f` | 40,520 B |

- AVB：`Algorithm: NONE`，`Image size: 100663296 bytes`，`Original image size: 11399168 bytes`；`avbtool verify_image` 通过。
- AVB 前缀等于纯镜像；AVB 内嵌 fingerprint 保留 `Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`。
- 纯镜像与原 v15D2 相比尺寸不变（11,399,168 B），但哈希改变（由 `msm_drm.ko` 变化导致）。

### 3.2 模块增量

- 以 v15D2 ramdisk 为基线，194 个文件、187 个 `.ko`。
- **唯一变化**：`lib/modules/msm_drm.ko`（`82df...` → `904a...`）。
- `qcom_va_minidump.ko` 保持不变（`a0d8...`）；其他 186 个模块全部不变。
- `modules.load`/`modules.load.recovery`/`modules.dep`/`modules.alias`/`modules.softdep` 与 v15D2 逐字节一致；`minidump.ko < qcom_va_minidump.ko < msm_drm.ko` 顺序保留。
- `msm_drm.ko` 新增 undefined symbol 数：0；仅新增内部 helper 符号 `_sde_cesta_read_fail_snapshot`。
- 新模块包含快照打印字符串；原有 B 诊断字符串（`SDE_DIAG power_disable_failure`、`SDE_DIAG kms_irq`、`diag mode2:`、`diag SCC[` 等）全部保留；`SDE_DIAG va_md_register`/`va_md_notify_handler` 也保留。
- 模块证据：`out_phase2_boot/phase2c_v15d3/evidence/module_hash_verify.txt`、`phase2c_v15d3_validation.txt`；打包脚本：`out_phase2_boot/scripts/package_phase2c_v15d3.sh`。

### 3.3 镜像内容一致性

- 从新 AVB 解包后：DTB == stock；fstab == v15D2；bootconfig == v15D2（7 行，末行 `androidboot.selinux=permissive`）；187 个 `.ko`；无 `delay_sec=95`。
- 解包后的 `msm_drm.ko` = 新哈希；`qcom_va_minidump.ko` = a0d8；ramdisk 194 个文件哈希与 staging 全部一致。
- `vendor_boot` 的 bootconfig/fstab/DTB 未修改。

## 4. 保留项与验证结果

### 4.1 保留边界

- v13 `FOP_UNSIGNED_OFFSET`：`msm_drv.c` 未改（sha256 `f0bb...`），v15D3 `msm_drm.ko` 的 fops flags 仍为 `0x20`（fops 偏移因新增代码由 `0x59a70` 变为 `0x59c48`，flags 不变）。
- v14 `has_smmu` 与 `CONFIG_QCOM_MEM_BUF_DEV`：`msm_smmu.c`（sha256 `1438...`）及 `targets/sun.bzl` 未改，最终检查通过。
- v15D2 display group default enable=1：`qcom_va_minidump.ko` 仍为 `a0d8...`，其 `display group default enable=1` 字符串仍在；源仍与 v15D2 一致。
- B 诊断打印：保留（源码/字符串/符号检查通过）。
- `msm_kgsl.ko`、`vendor_dlkm_618_v7.img`、全部历史镜像：未修改。
- `sde_power_handle.c`、`msm_drv.c`、`sde/sde_kms.c`、`sde_cesta_hw.c` 未改。

### 4.2 验证汇总

| 检查 | 结果 |
|---|---|
| display target 增量构建（指定 flags） | PASS；79.038 s；只构建 display target |
| 源 delta 应用与文件范围 | PASS；1 文件、3 hunk；只含 `sde_cesta.c` |
| 新增 helper 只读 / 无 `dss_reg_w` | PASS（静态检查 + 源 diff） |
| 10×50 µs / 返回路径 / timeout/panic 策略 | PASS（未改变） |
| 新模块字符串/符号 | PASS；`SDE_DIAG cesta_fail_snapshot` 存在；新增 undefined=0 |
| 镜像 AVB NONE + verify | PASS；100663296 B；原始镜像 11399168 B |
| DTB/fstab/bootconfig | PASS；DTB==stock，fstab/bootconfig==v15D2 |
| 模块增量 | PASS；194 文件仅 `msm_drm.ko` 变化；187 ko；qcom_va 不变 |
| 历史镜像重验 | PASS；39 项 sha256 OK |
| v15D2 报告/最终验证/补丁/分析/rawdump/KVA/strings | PASS；未改变 |
| v13 FOP + v14 has_smmu/MEM_BUF + v15D2 qcom_va/B 诊断保留 | PASS |
| standalone closure 187 | PASS；UNRESOLVED=0，CRC=0，VERMAGIC=0，UNDEF=0，DUP=0 |
| merged closure 190 | PASS；同上 |
| closure delta v15D2→v15D3 | PASS；187→187，仅 `msm_drm.ko` 改变，其余 186 个不变 |
| QEMU 6.18 187-module smoke | PASS；187 PASS / 0 FAIL / 0 Kernel findings；`msm_drm.ko`、`qcom_va_minidump.ko` PASS |
| QEMU modules.load 与镜像一致 | PASS |

最终验证文件：`final_verification_phase2c_v15d3.txt`，sha256 `0a0da0d4c97b079a8e3ac6b7947ed0f44c593ec2e91bf3a5b079107f49735e6f`；证据目录 `out_phase2_boot/phase2c_v15d3/evidence/final_verify/`。

### 4.3 历史镜像/v15D2 保留哈希

以下值已由最终验证核对；39 项历史镜像清单为 `out_phase2_boot/phase2c_v15d3/evidence/prior_images.sha256`：

| 对象 | sha256 |
|---|---|
| v15D2 AVB | `6bfd793ad75bf58741086b7de5572b4efcdecc979fdb67a1b10a487e1fc6f5e2` |
| v15D2 纯镜像 | `debbc31dbf1584176cbeca92526e8bdd29632c9144470a7cca95a3f4c99a3146` |
| v15D2 最终验证 | `10832d7c8e373cf81479118954d4b0f790b339edf97090bda2b2bad5de603e22` |
| v15D2 报告 | `2ed4fe42abbd4d1a7eeb57dba590ce79ae2ea458a95c8ab8abcaabf2468972a1` |
| v15D2 源补丁 | `d6f58df655c29a94680b2c6954f51f7a7a58f1580c88f697e5b8a58d4dc1f63c` |
| v15D2 分析报告 | `6573d7d817bde314674bf4359e17d19ba97bc73063422d6ad83c097a2835789c` |
| v15D2 rawdump | `53063bab30daf7d284859ef759643ba141163e503ab257856d093fba1305058c` |
| v15D2 KVA ELF | `6164d891d5114d5dd191aa24b229bab63ecef4e0a4d6efbe0c4a629d284abc34` |
| v15D2 strings | `c9f70f8b27d5161020d0813cf482ac0c8d6e7c8508b7e7cf82e353b7cb1e63b4` |
| qcom_va_minidump.ko | `a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f` |

## 5. 限制与审查关注点

1. **GDSC 未读**：没有 `0xaf09000` 的映射/安全访问器；未新增映射。要回答 GDSC 真实状态，需要另一次审查是否允许只读映射或通过已有 dispcc provider 暴露状态；本轮不越权。
2. **Cesta 时钟 enable count 不可得**：未使用未导出的 `__clk_get_enable_count`，未改 clock framework。快照中的 `SCC_CLK_GATE_SEL`、`SCC_CTRL`、`DISP_CC_MISC_CMD` 与 `clk_ret` 都不是三路 Cesta 时钟的 enable count；报告不把它们冒充成 enabled 证据。
3. **`snap_fail` 的 flush 字段受既有 B 诊断影响**：既有 mode2 失败诊断会清 `SCC_DEBUG_FLUSH_MISSED`；判读时应主要使用 `pre_clk`/`post_clk` 的 flush 值，并将 `post_check` 的 flush 视为可能已清零。
4. **`clk_ret` 的局限**：disable 分支可能始终返回 0；是否真正关时钟仍由 mode2 前后 `rscc`/`scc` 寄存器对照以及后续硬件读回判断。
5. **没有实机验证/没有新 rawdump/KVA**：本轮只完成离线构建和合成 QEMU 模块加载 smoke；不声称已在设备上观测到快照。需要审查后才能进行下一步实机采集。
6. **现有 B 诊断的写副作用**：既有 `_sde_cesta_log_status`/`_sde_cesta_hw_get_status` 会写调试寄存器/清除 flush counter；本轮新增 helper 本身只读，未修改既有行为。
7. **QEMU 范围**：合成 6.18 内核模块加载；没有设备 display/Cesta 硬件，不能验证 mode2 路径或新快照输出。

## 6. 工件索引

- [PHASE2C_V15D3_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15D3_REPORT.md)（本文件）
- [phase2c_v15d3_delta_from_v15d2.patch](/home/kokomi/projects/k90kernel/phase2c_v15d3_delta_from_v15d2.patch)
- [final_verification_phase2c_v15d3.txt](/home/kokomi/projects/k90kernel/final_verification_phase2c_v15d3.txt)
- `out_phase2_boot/vendor_boot_618_phase2c_v15d3_avb.img`
- `out_phase2_boot/phase2c_v15d3/vendor_boot_618_phase2c_v15d3.img`
- `out_phase2_boot/phase2c_v15d3/evidence/build_command_v15d3.txt`
- `out_phase2_boot/phase2c_v15d3/evidence/msm_drm.ko`
- `out_phase2_boot/phase2c_v15d3/evidence/qcom_va_minidump.ko`
- `out_phase2_boot/phase2c_v15d3/evidence/phase2c_v15d3_validation.txt`
- `out_phase2_boot/phase2c_v15d3/evidence/standalone_closure_v15d3/`、`merged_closure_v15d3/`
- `out_phase2_boot/phase2c_v15d3/evidence/qemu_phase2c_v15d3_187.log`、`qemu_phase2c_v15d3_187.run.txt`
- `out_phase2_boot/phase2c_v15d3/evidence/final_verify/`
- 构建/打包日志：`out_phase2_boot/phase2c_v15d3_build.log`、`out_phase2_boot/phase2c_v15d3_package.log`

**报告结束；等待审查。**
