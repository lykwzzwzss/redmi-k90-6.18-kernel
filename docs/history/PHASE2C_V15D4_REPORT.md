# Phase 2C-v15D4：GDSC 硬件状态只读快照（纯诊断）

**日期：** 2026-12-17（+08:00）

**状态：** 离线构建、打包与验证完成；等待审查。未连接设备、未运行 adb/fastboot、未刷机。

**性质：** 在 v15D3 失败快照基础上，只增加 dispcc GDSC 页的只读访问和三个 checkpoint 的 GDSCR/CFG_GDSCR 打印；不修改 mode2 逻辑、控制流、时钟调用位置、`-EBUSY` 处理或 timeout/panic 策略。

## 0. 交付与结论摘要

| 项目 | 结果 |
|---|---|
| 唯一代码变化 | [`sde_cesta.c`](/home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/display-drivers/msm/sde_cesta.c) 和 [`sde_cesta.h`](/home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/display-drivers/msm/sde_cesta.h)（2 个文件、8 个 hunk） |
| 唯一 ramdisk 变化 | `lib/modules/msm_drm.ko` |
| 新 `msm_drm.ko` | sha256 `eed3a9e8aa89b5ee8752215c5a26a663cde26eabefdcbef48602088cb97a9a30`；4,183,016 B；Build ID `638ad56730319c832ab9da73a39748cdd28b5a50` |
| 旧 `msm_drm.ko`（v15D3） | sha256 `904a2cfe5958c9dfd85ca50565effde85ad26eff2a3ca23caa4b506e082a5c43` |
| `qcom_va_minidump.ko` | 保持 `a0d8ec354b178eac982f0c293781a7b6e4e1d7035dc3292ade2cb74fc765571f`（未重建） |
| AVB 镜像 | `295869009fb9670b16d897ae1fa2822cf447efbf1f635d970d5797c3648df81c`；100,663,296 B |
| 纯镜像 | `4c369a20b8b0b17474e92a30e9b12af19588a7f2b0b48efbc551148dce7733dc`；11,399,168 B |
| 源补丁 | [phase2c_v15d4_delta_from_v15d3.patch](/home/kokomi/projects/k90kernel/phase2c_v15d4_delta_from_v15d3.patch) sha256 `d9e5cd95a968267e1202e154e80b98363707ec53a0ce57d2ed11914907cc10f5` |
| 最终验证 | [final_verification_phase2c_v15d4.txt](/home/kokomi/projects/k90kernel/final_verification_phase2c_v15d4.txt) sha256 `d185a8c2e237cc4fa077d5499d8b4edb811ef68a0c264c36ab8bc4d28f9a5c08` |

**本轮新增的是“可读出 GDSC 的观测能力”，不是 GDSC 的实际读数。** 离线构建无法提供 GDSCR/CFG_GDSCR 的实机值；报告中明确列出各 checkpoint 的打印字符串，并把实际值标为“未采集”。

**不声称 root cause 已定。** 本轮只让下一次审查通过的实机采集能够回答：失败窗口内 GDSC 的 SW/HW 控制和 power-up/down complete 位是什么；它不回答也不改变 mode2 失败的根因。

## 1. 输入、构建与代码变化

### 1.1 基线与只读输入

- v15D3 基线：`msm_drm.ko` sha256 `904a...`，`qcom_va_minidump.ko` `a0d8...`，AVB `11c90...`，纯镜像 `7c716...`。
- 本轮先把 v15D3 的 `sde_cesta.c`/`sde_cesta.h` 保存到 `out_phase2_boot/phase2c_v15d4/evidence/pre_v15d4/`，再改动当前源；v15D3 的既有报告、最终验证、补丁、镜像和证据均未修改。
- v13/v14 修复、v15D2 display enable/B 诊断、v15D3 失败快照均保留；未修改 `msm_kgsl.ko`、`vendor_dlkm_618_v7.img` 或任何历史镜像。

### 1.2 构建

只构建 display target，使用指定 flags：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/qcom/opensource/display-drivers:sun_perf_display_drivers
```

- 结果：`BUILD_RC=0`，`Build completed successfully`，耗时 93.829 s，3 total actions（1299 action cache hit，1 internal，2 linux-sandbox）。
- 构建日志：`out_phase2_boot/phase2c_v15d4_build.log`；命令记录：`out_phase2_boot/phase2c_v15d4/evidence/build_command_v15d4.txt`。
- 输出：`bazel-bin/vendor/qcom/opensource/display-drivers/sun_perf_display_drivers/msm_drm.ko`。
- 未重建 `qcom_va_minidump.ko`、`msm_kgsl.ko` 或 `vendor_dlkm`。

### 1.3 代码变化范围

- 只改 `sde_cesta.c` 和 `sde_cesta.h`，共 2 个文件、8 个 hunk。
- 新 `msm_drm.ko` 相对 v15D3 增加 168 B；新增 undefined symbol 数为 0（`devm_ioremap` 在 v15D3 的 `msm_drm.ko` 中已经是未定义导入）。
- 没有修改 `sde_power_handle.c`、`msm_drv.c`、`sde_cesta_hw.c`、`sde/sde_kms.c`、caller、clock framework 或任何导出符号。

## 2. 新增 GDSC 映射（范围与生命周期）

### 2.1 地址与范围

| 项目 | 值 |
|---|---|
| dispcc 控制器基址 | `0xaf00000`（DT `clock-controller@af00000`，`reg = <0xaf00000 0x20000>`） |
| core GDSC 基址 | `0xaf09000`（`gdscr = 0x9000`，DT `qcom,gdsc@af09000`） |
| GDSCR | `0xaf09000`（`disp_cc + 0x9000`） |
| CFG_GDSCR | `0xaf09004`（`disp_cc + 0x9004`，`gdsc.c` 的 `CFG_GDSCR_OFFSET = 0x4`） |
| 新增映射 | `devm_ioremap(dev, 0xaf09000, 0x1000)`；覆盖 `0xaf09000..0xaf09fff` 的 4 KiB 页 |
| 既有 Cesta `disp_cc_io` | `0xaf0f000`，长度 `0x10`；本轮未改变，也不覆盖 GDSC |

DT 的 `qcom,gdsc@af09000` 节点自身 `reg` 只声明了 4 B（`<0xaf09000 0x04>`）；CFG_GDSCR 位于同一 dispcc 块的下一个字，按 `gdsc.c` 的 `CFG_GDSCR_OFFSET` 读取。新增 4 KiB 映射同时覆盖这两个寄存器，且不依赖 GDSC 节点的 regulator/genpd 是否绑定。

### 2.2 生命周期与释放

- 映射在 `sde_cesta_probe()` 中、既有 `disp_cc` 映射之后建立；基址/长度保存在 `struct sde_cesta::gdsc_io`（`dss_io_data`，`sde_cesta.h` 新增字段）。
- 使用 `devm_ioremap()`，由 devres 管理：probe 后续失败、driver unbind 或 `sde_cesta_remove()` 时由设备资源框架自动 `iounmap`。因此没有在 `sde_cesta_deinit()` 中再调用 `msm_dss_iounmap(&cesta->gdsc_io)`，避免重复释放。
- 映射失败时只打印 `dispcc gdsc io mapping failed; diagnostic disabled`，不 `goto fail`，不改变 Cesta probe 结果或原有电源/时钟路径。
- 若映射不可用，快照里的 `gdscr`/`gdsc_cfg` 保持零初始化值，`gdsc_ok=0`；此时不能把 0 当作硬件读数。

### 2.3 “只读”的准确含义

`devm_ioremap()` 在该内核中没有单独的只读页保护标志，它建立的是普通 MMIO 映射。本轮的“只读”是指访问语义：新增 helper 只调用 `dss_reg_r()`（内部 `readl_relaxed()`），没有任何 `dss_reg_w`、`writel` 或 `regmap_write`；新增映射本身没有写操作。既有 B 诊断原有的调试写未修改。

本轮未读取可选的 `disp_cc_mdss_core_int2_gdsc`（`0xaf0b000`）；为保持映射最小化，只覆盖 core GDSC 页面。

## 3. 快照实现与打印格式

### 3.1 读取点

源文件当前行号（`sde_cesta.c`）：

| 位置 | 行 | 动作 |
|---|---|---|
| GDSC 宏 | 47–51 | 基址 `0xAF09000`、长度 `0x1000`、GDSCR `0x0`、CFG_GDSCR `0x4` |
| 快照结构 | 53–65 | 在 v15D3 的 8 个字段后新增 `gdscr`、`gdsc_cfg`、`gdsc_valid` |
| 读取 helper | 934–963 | 原有寄存器读取 + 在 `gdsc_io.base` 有效时读取 GDSCR/CFG_GDSCR |
| 快照局部变量 | 971 | `snap_pre`、`snap_post`、`snap_fail` 零初始化 |
| pre_clk | 1013 | `msm_dss_enable_clk(..., false)` 之前 |
| 时钟调用 | 1014 | v15D3 的 `clk_ret = ...` 原样保留，位置未变 |
| post_clk | 1015 | 时钟调用之后、mode2 检查之前 |
| mode2 检查 | 1017 | `_sde_cesta_check_mode2_entry_status()` 原样保留 |
| post_check | 1020 | 仅在 mode2 检查返回失败后读取 |
| GDSC 打印 | 1031 | 仅在失败分支，第二个 `SDE_DIAG` 行 |
| 返回 | 1041 | 原失败返回路径不变 |
| probe 映射 | 1363–1375 | `devm_ioremap` + 非致命失败日志 |

所有三个 checkpoint 都走同一个 `_sde_cesta_read_fail_snapshot()`；该 helper 自身不写寄存器。`snap_pre`/`snap_post` 在成功路径只存在于栈上，不打印；只有 `ret` 非 0 的失败分支才打印并写既有 `SDE_EVT32`。

### 3.2 精确打印字符串

失败时，在 v15D3 的原有 `SDE_DIAG cesta_fail_snapshot:` 行之后，再输出：

```text
SDE_DIAG cesta_gdsc_snapshot: checkpoint=pre_clk gdscr=0x%x gdsc_cfg=0x%x gdsc_ok=%d checkpoint=post_clk gdscr=0x%x gdsc_cfg=0x%x gdsc_ok=%d checkpoint=post_check gdscr=0x%x gdsc_cfg=0x%x gdsc_ok=%d
```

实际日志中该行前面仍会带 `pr_fmt` 的 `[sde_cesta:%s:%d]:` 和 `[sde error cesta]` 前缀；可直接 grep 的前缀是 `SDE_DIAG cesta_gdsc_snapshot:`。

- `gdscr`：`0xaf09000` 的整字。
- `gdsc_cfg`：`0xaf09004` 的整字。
- `gdsc_ok`：1 表示映射存在且两个读操作已执行；0 表示映射不可用（此时两个值不是硬件读数）。
- 不改变 v15D3 原有的失败快照行、其 12 值 `SDE_EVT32` 或成功路径行为。

## 4. GDSC 位解释（依据 `gdsc.c`）

依据 [`soc-repo/drivers/clk/qcom/gdsc.c`](/home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/clk/qcom/gdsc.c) 第 22–36 行、62–85 行：

| 寄存器 | 位 | 定义 | 判读 |
|---|---|---|---|
| GDSCR | BIT(0) | `SW_COLLAPSE_MASK` | 软件模式下 1 请求 collapse/power-down，0 请求 power-up；`HW_CONTROL=1` 时由硬件控制 |
| GDSCR | BIT(1) | `HW_CONTROL_MASK` | 1 表示 GDSC 处于 HW control 模式；此时 `gdsc_toggle_logic()` 不再用寄存器写去切换 |
| GDSCR | BIT(2) | `SW_OVERRIDE_MASK` | SW override 控制位 |
| GDSCR | GENMASK(15,12) | `CLK_DIS_WAIT_MASK` | 时钟关闭等待配置 |
| GDSCR | GENMASK(19,16) | `EN_FEW_WAIT_MASK` | enable few 等待配置 |
| GDSCR | GENMASK(23,20) | `EN_REST_WAIT_MASK` | enable rest 等待配置 |
| GDSCR | BIT(31) | `PWR_ON_MASK` | 一般路径下的 power-on 状态；本 DT 有 `qcom,support-cfg-gdscr`，驱动的状态检查改用 CFG_GDSCR |
| CFG_GDSCR | BIT(15) | `GDSC_POWER_DOWN_COMPLETE` | power-down 完成 |
| CFG_GDSCR | BIT(16) | `GDSC_POWER_UP_COMPLETE` | power-up 完成 |
| CFG_GDSCR | BIT(11) | `GDSC_RETAIN_FF_ENABLE` | retain FF enable |

DT 的 core GDSC 节点包含 `qcom,support-cfg-gdscr` 和 `qcom,support-hw-trigger`。因此在 Linux `gdsc_check_status()` 中，ON/OFF 判定来自 CFG_GDSCR 的 bit16/bit15；`gdsc_init()` 默认会清除 `HW_CONTROL`/`SW_OVERRIDE` 并配置等待字段，但运行时的真实 `HW_CONTROL`/`SW_COLLAPSE` 仍以本次快照读到的原始值为准，报告不预设它们的值。

这些是直接 MMIO 的原始 GDSC 位，不是 `regulator_is_enabled()`、genpd 状态或 clock enable count。

## 5. GDSC 实际值、失败瞬间与判读限制

### 5.1 离线阶段能报告的内容

本轮没有连接设备或运行 Cesta，因此**没有任何 GDSCR/CFG_GDSCR 实测值**。下表列出下一次实机失败快照会打印的字段；实际值列保持未采集，不把格式字符串当成读数：

| checkpoint | 读取时机 | 打印字段 | 实际 GDSCR | 实际 CFG_GDSCR |
|---|---|---|---|---|
| `pre_clk` | `msm_dss_enable_clk(..., false)` 之前 | `gdscr=0x%x gdsc_cfg=0x%x gdsc_ok=%d` | 未采集（离线） | 未采集（离线） |
| `post_clk` | 该时钟调用之后、mode2 检查之前 | 同上 | 未采集（离线） | 未采集（离线） |
| `post_check` | mode2 检查返回失败之后 | 同上 | 未采集（离线） | 未采集（离线） |

### 5.2 是否来自“真正的失败瞬间”

**不是精确的硬件首次失败瞬间。** 三个 checkpoint 是同一次失败 `sde_cesta_resource_disable()` 调用内的三个时间点：

- `pre_clk`：在 `sde_power_mmrm_reserve()` 之后、时钟 disable 调用之前；此时失败尚未由 mode2 检查判定。
- `post_clk`：时钟 disable 调用之后、进入 10×50 µs mode2 轮询之前。
- `post_check`：`_sde_cesta_check_mode2_entry_status()` 已走完最多 10 次、每次 50 µs 的轮询并返回 `-EBUSY` 之后；该函数在失败路径上还会执行既有的 `_sde_cesta_log_status()` 诊断，因此 `post_check` 位于这些既有诊断之后、返回之前。

本轮没有使用中断、硬件触发或 DMA 抓取。因此快照能显示失败窗口内前后的 GDSC 原始状态，但不能锁定 GDSC 位第一次翻转的精确时刻，也不能排除既有 B 诊断的调试写在 `post_check` 之前间接影响时序或状态。`post_check` 的 SCC flush 字段也仍可能被既有 mode2 失败诊断清零（v15D3 已记录的既有行为）。

### 5.3 判读建议

- 先比较三个 checkpoint 的 `gdscr` 与 `gdsc_cfg` 是否变化。
- 结合 `gdscr` 的 bit0/bit1 判断当时是 SW collapse/restore 还是 HW control；结合 `gdsc_cfg` 的 bit15/bit16 判断 power-down/up complete。
- 再对照 v15D3 的 `rscc` bit12、`scc_flush`、`clk_ret`，但不要把 `clk_ret=0`、`SCC_CLK_GATE_SEL`、`DISP_CC_MISC_CMD` 或 `clk_get_rate` 当作 Cesta 三路时钟的 enable count。
- 若 `gdsc_ok=0`，说明映射不可用，不能把打印出的 0 解读为 GDSC 寄存器值。

## 6. 离线验证结果

### 6.1 镜像与打包

- 新 AVB：`out_phase2_boot/vendor_boot_618_phase2c_v15d4_avb.img`，`Algorithm: NONE`，`Image size: 100663296 bytes`，`Original image size: 11399168 bytes`，`avbtool verify_image` 通过。
- 新纯镜像：`out_phase2_boot/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img`，大小 11,399,168 B；AVB 前缀与纯镜像逐字节一致。
- 从新 AVB 解包后：DTB == stock；fstab == v15D3；bootconfig == v15D3（7 行，末行 `androidboot.selinux=permissive`）；无 `delay_sec=95`；ramdisk 实际解包 194 个文件、187 个 `.ko`。
- 新镜像中的 `msm_drm.ko` = `eed3a9...`；`qcom_va_minidump.ko` = `a0d8...`。

### 6.2 模块增量与保留项

- 以 v15D3 ramdisk 为基线：194 个文件，仅 `lib/modules/msm_drm.ko` 变化；其他 186 个模块逐字节不变，`qcom_va_minidump.ko` 不变。
- `modules.load`/`modules.load.recovery`/`modules.dep`/`modules.alias`/`modules.softdep` 与 v15D3 逐字节一致。
- 新增 undefined symbol：0；新模块含 `SDE_DIAG cesta_gdsc_snapshot:`、`gdscr=0x%x`、`gdsc_cfg=0x%x`、`gdsc_ok=%d` 以及映射失败字符串；v15D3 的 `SDE_DIAG cesta_fail_snapshot:` 和既有 B 诊断字符串均保留。
- v13 `FOP_UNSIGNED_OFFSET`：`msm_drv.c` 未改，fops flags 仍为 `0x20`（fops 偏移由 v15D3 的 `0x59c48` 变为 `0x59d90`）。
- v14 `has_smmu`/`CONFIG_QCOM_MEM_BUF_DEV`：源哈希未变，检查通过。
- v15D2 display group default enable=1：`qcom_va_minidump.ko` 仍为 `a0d8...`，字符串保留。
- v15D3 报告、最终验证、补丁、镜像、源基线和 `msm_drm.ko` 证据均通过保留校验。

### 6.3 closure、QEMU 与历史哈希

| 检查 | 结果 |
|---|---|
| standalone closure | 187 modules；UNRESOLVED=0，CRC=0，BAD_VERMAGIC=0，UNDEF_NO_VERSION=0，DUPLICATE_EXPORTS=0 |
| merged closure | 190 modules；同上；最终集合与镜像 payload + vendor_dlkm payload 一致 |
| closure delta v15D3→v15D4 | 187→187；仅 `msm_drm.ko` 变化，其余 186 个不变 |
| QEMU 6.18 187-module smoke | 187 PASS / 0 FAIL / 0 Kernel findings；`msm_drm.ko`、`qcom_va_minidump.ko` 均 PASS |
| QEMU initramfs | `modules.load` 与镜像一致；initramfs 中 msm/qcom 哈希匹配新镜像 |
| 历史镜像 | 41 项 sha256 全部 OK |
| v15D2 rawdump/KVA/strings | 均保留；v15D3 报告/最终验证/补丁/镜像等关键证据保留 |

已知残留与 v15D 相同：closure 的 `missing_meta_deps` 仍包含已知的 sched-walt 条目；unresolved/CRC/vermagic/undef/duplicate 为 0。

最终验证文件：[final_verification_phase2c_v15d4.txt](/home/kokomi/projects/k90kernel/final_verification_phase2c_v15d4.txt)，sha256 `d185a8c2e237cc4fa077d5499d8b4edb811ef68a0c264c36ab8bc4d28f9a5c08`。

## 7. 明确未改变/未越权的部分

- 不改 `sde_cesta_resource_disable()` 的 10×50 µs trial、失败返回路径、`usleep_range(500, 510)`、`msm_dss_enable_clk(false)` 的位置（v15D3 的 `clk_ret = ...` 保留且不参与控制流）。
- 不改 `_sde_cesta_check_mode2_entry_status()`、`sde_cesta_hw.c`、`sde_power_handle.c` 的 `-EBUSY` 忽略逻辑。
- 不改 timeout/panic/retry 策略，不改 clock framework，不导出 `__clk_get_enable_count` 或任何内部符号。
- 不改 `msm_kgsl.ko`、`vendor_dlkm_618_v7.img` 或历史镜像。
- 未读取 `disp_cc_mdss_core_int2_gdsc`（可选项）；未新增除 GDSC 页之外的任何映射。
- Cesta 三路时钟的 enable count 仍**不可得**；本轮没有用 `clk_get_rate()`、SCC 寄存器、`DISP_CC_MISC_CMD` 或 `clk_ret` 冒充 enable count。
- 未做真实 probe/remove/unbind 运行测试；`devm_ioremap` 的释放依赖 devres，已做静态核对，但不能替代实机模块卸载测试。

## 8. 限制与审查关注点

1. **没有实机 GDSC 值**：本轮只有离线构建、镜像验证和 QEMU 模块加载 smoke；不能声称已观测到任何 GDSCR/CFG_GDSCR 值。
2. **不是精确首次失败瞬间**：post_check 在 mode2 轮询（最多 10×50 µs）和既有诊断之后；若需要精确硬件触发，需另立任务并审查更深的观测机制。
3. **只读是访问语义**：`devm_ioremap` 的页表映射没有写保护标志；新增代码不含写操作，但无法阻止其它已有代码写同一硬件页。
4. **映射失败处理是非致命的**：若 GDSC 页映射失败，`gdsc_ok=0`，不会阻塞 probe；判读时不能把零值当成硬件值。
5. **既有 B 诊断有写副作用**：v15D3 已记录的 `_sde_cesta_log_status`/`_sde_cesta_hw_get_status` 调试写仍存在；新增 helper 只读。
6. **QEMU 范围**：只验证 6.18 下模块可加载；没有设备 display/Cesta 硬件，不能验证 GDSC 读取、mode2 路径或实际快照输出。
7. **不声称 root cause 已定**：本任务是纯诊断；即使下一次实机读到 GDSC 位异常，也只能作为进一步定位证据，不能据此直接宣称根因。

## 9. 工件索引

- [PHASE2C_V15D4_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15D4_REPORT.md)（本文件）
- [phase2c_v15d4_delta_from_v15d3.patch](/home/kokomi/projects/k90kernel/phase2c_v15d4_delta_from_v15d3.patch)
- [final_verification_phase2c_v15d4.txt](/home/kokomi/projects/k90kernel/final_verification_phase2c_v15d4.txt)
- [vendor_boot_618_phase2c_v15d4_avb.img](/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v15d4_avb.img)
- [vendor_boot_618_phase2c_v15d4.img](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d4/vendor_boot_618_phase2c_v15d4.img)
- `out_phase2_boot/phase2c_v15d4/evidence/build_command_v15d4.txt`
- `out_phase2_boot/phase2c_v15d4/evidence/phase2c_v15d4_validation.txt`
- `out_phase2_boot/phase2c_v15d4/evidence/final_verify/`
- `out_phase2_boot/phase2c_v15d4/evidence/standalone_closure_v15d4/`、`merged_closure_v15d4/`
- `out_phase2_boot/phase2c_v15d4/evidence/qemu_phase2c_v15d4_187.log`、`qemu_phase2c_v15d4_187.run.txt`

**报告结束；等待审查。**