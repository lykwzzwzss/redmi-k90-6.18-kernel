# Phase 2C-v15D2 离线 KVA 根因分析

日期：2026-12-16（+08:00）

范围：仅对 v15D2 实机采集到的 rawdump / KVA 做离线只读分析。本报告不修改代码、不构建、不连接设备、不运行 adb/fastboot、不刷机。报告结论等待审查；没有实施任何修复。

## 0. 结论摘要（审查用）

**结论按置信度分层，避免把“调用者忽略了错误”误写成“mode2 失败已经被解释”。**

| 结论 | 置信度 | 依据 |
|---|---|---|
| 20.0034 进入 `sde_cesta_resource_disable()` 时，`cesta->sw_fs_enabled` 原本为 **true** | 已证实 | KVA event #3457，时间 20.003375529，data `(0,1,0x1111)`；source `sde_cesta.c:916` |
| 该次 disable 的 SW AOSS/BW 更新成功；最终 SW AOSS/BW 均写为 0；mode2 检查确实被调用并返回 `-EBUSY` | 已证实 | event #3458 data `(0,6,0,0,0,0,0)`；随后 event #3459 `_sde_cesta_check_mode2_entry_status` data `(0,10,0,0xebad)`；source `sde_cesta.c:938-952` |
| `mode2` 是本次 Cesta disable 的失败点；RSCC `RSCC_SEQ_PWR_CTRL_STATUS` 的 BIT(12) 在 10 次轮询中均未置位 | 已证实 | KVA event #3459；rawdump 0x619c90 / 0x61a30b；source `sde_cesta.c:204-224` |
| panic 链的直接软件缺陷在 `msm_drm.ko`：`sde_cesta_resource_disable()` 的 `-EBUSY` 被 `sde_power_handle.c` 只打印、不处理，仍继续关 vreg/MMCX；`msm_runtime_suspend()` 无条件返回 0 | 已证实（代码 + 日志 + 事件） | source `sde_power_handle.c:1064-1068`、`msm_drv.c:2008-2021`；rawdump 0x61a368；后续事件 #3487/#3488/#3623 等 |
| 失败后存在重新 enable 路径，但那是下一次 commit 的 runtime resume，不是 Cesta mode2 重试；没有第二次 `sde_cesta_resource_disable()` | 已证实 | 事件计数：resource_disable=1，mode2 check=1；event #3487 在 20.120499800 |
| 重新 enable 后 MDP TE 中断恢复，但 `wr_ptr_irq` 不再出现，随后 wr_ptr timeout、kickoff timeout、panic | 已证实（事件/日志）；与前半段失败的因果关系为高置信推断 | `irq_summary.txt`：20.1205 后 TE 69 次、wr_ptr 0 次；rawdump 0x61aa5a / 0x61ac3f / 0x61b16e |
| **mode2 为什么读回 0（BIT12 未置位）** 仍未证明；不能从现有 KVA 判定是在 msm_drm 的时钟顺序，还是 RSCC/GDSC/固件/其他硬件状态 | **未知** | 失败瞬间没有 Cesta/RSCC/CRM/GDSC 寄存器快照；`sde_reg_dump` 是 panic 后快照，`sde_reglog` 环从 20.120952 开始，未保留 20.004 |
| 当前最具体、可验证的代码级嫌疑是 `sde_cesta_resource_disable()` 在轮询 RSCC 前先执行 `msm_dss_enable_clk(false)`；但这是**嫌疑，不是已证实根因** | 低到中置信（待实验） | source `sde_cesta.c:948-950`；B 的 `cesta_clk` rate=19.2MHz 不能证明时钟仍 enabled |
| `aoss_cp=1` 是 DSI 客户端的软件缓存值，不是最终硬件 AOSS；最终 SW 客户端以相同 resource 写入了 AOSS=0 | 高置信（软件路径）；最终硬件值未直接读回 | event #3452/#3453/#3458；source `dsi_ctrl.c:1198-1201`、`sde_cesta.c:745-757` |
| `genpd status=on` 不能证明有额外 Linux holder；`disp_cc_mdss_core_gdsc` 带 `HW_CTRL|SKIP_DIS` | 已证实（代码）；不构成外部 holder 证据 | source `dispcc-sun.c:2035-2045`、`gdsc.c:345-359`；B 的 device_count=1 |
| KMS 的 `POST_DISABLE` B 行缺失是因为 KMS 没有订阅该事件，不是 POST_DISABLE 没有发生 | 已证实 | source `sde_kms.c:2624-2627`；`sde_crtc_handle_power_event` event #3463 在 20.004266（event_type=2） |

**最小结论**：若目标是止住 panic，最直接的修复点是 `sde_power_handle.c` / `msm_runtime_suspend()` 对 Cesta 失败的错误处理，而不是继续调 timeout 或隐藏 panic。若目标是解释 mode2 失败本身，下一步必须先拿到**失败瞬间**的 Cesta/RSCC/GDSC/时钟状态；目前 KVA 不能回答。

## 1. 输入、完整性、顶层标签异常

### 1.1 输入与哈希

| 输入 | 大小/哈希 | 说明 |
|---|---|---|
| [CAPTURE_REPORT.md](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/CAPTURE_REPORT.md) | — | 刷机、采集、回原厂记录；声明 rawdump 300 MiB 未截断 |
| [rawdump_v15d2.bin](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/rawdump_v15d2.bin) | 314,572,800 B；sha256 `53063bab30daf7d284859ef759643ba141163e503ab257856d093fba1305058c` | 本次所有 dmesg/B 打印和 KVA 原始字节均来自此文件 |
| [kva_dump_v15d2.elf](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/kva_dump_v15d2.elf) | 4,208,628 B；sha256 `6164d891d5114d5dd191aa24b229bab63ecef4e0a4d6efbe0c4a629d284abc34` | rawdump offset `0x1efdb78` 的 4,208,628 B 数据；ELF64 ET_CORE |
| [rawdump_v15d2_strings.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/rawdump_v15d2_strings.txt) | sha256 `c9f70f8b27d5161020d0813cf482ac0c8d6e7c8508b7e7cf82e353b7cb1e63b4` | strings -a -t x |
| [kva_sections_v15d2.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/kva_sections_v15d2.tsv) | — | KVA section 表；本报告已用实际 ELF 逐项复核 |
| `out_phase2_boot/phase2c_v15d/evidence/msm_drm.ko` | 本报告使用副本 sha256 `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6` | 与 v15D2 镜像内 `msm_drm.ko` 相同；用于 name 指针映射 |

背景参考（既有，未改动）：[PHASE2C_V15D2_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15D2_REPORT.md)、[PHASE2C_V15D_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15D_REPORT.md)、[PHASE2C_V15_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15_REPORT.md)、[sde_wr_ptr_timeout_v14_root_cause.txt](/home/kokomi/projects/k90kernel/sde_wr_ptr_timeout_v14_root_cause.txt)、v14 四份审计（`out_phase2_boot/phase2c_v14/evidence/analysis/`）。这些文件只作背景，本次没有覆盖。

### 1.2 rawdump 顶层解析

- header 的 `0x34` 字段为 150；表内前 149 项是 `md_*`/`MD_*` 数据 section，最后一项是尾部的 `load.cmm`（表 index 149，table base `0x25c0`）。第一个数据 offset 为 `0x25dc`。
- 149 个 md section 的最大声明 end 是 `0x8d42220`（148,120,096 B），小于 300 MiB 文件大小 `0x12c00000`，**未截断**。
- 重新计算：表 index 64 的 offset 为 `0x1efdb78`、size `0x4037f4`，其数据 sha256 与 KVA ELF 完全一致。
- 详细结果：[rawdump_integrity_v15d2.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/rawdump_integrity_v15d2.txt)；完整 section 表：[rawdump_sections.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/rawdump_sections.tsv)。

### 1.3 顶层 KVA section 标签异常（已核实）

| 表 index | 顶层 name | rawdump offset | size | load | 内容/校验 |
|---|---|---|---|---|---|
| 64 | `md_UFS_SHOST_0.BIN` | `0x1efdb78` | `0x4037f4` | `0xe6801140` | 开头 `7f 45 4c 46`；sha256 与 KVA ELF 相同；**真正的 KVA ELF 在这里** |
| 65 | `md_KVA_DUMP.BIN` | `0x230136c` | `0x100` | 0 | 开头 `51 42 45 43`（`QBEC`）；含 `TZ_MINIDUMP` 字样；sha256 `288c1639ab12b6efab4c4e3af345b9155a871889649092ababcf63d31794e838`；**不是 KVA ELF** |

- 因而本报告的实际 KVA 读取 offset 是 **`0x1efdb78`**，不是名为 `md_KVA_DUMP.BIN` 的行；KVA ELF 的 ET_CORE / section 表 / magic 三重校验均通过。
- 第 64 行的 load 地址是 `0xe6801140`；它与常见的 KVA 载荷地址区间一致（`0xe6800000 + 0x1140`），可作旁证，但不作为唯一依据。
- 顶层 md 标签不能单独用于定位数据；至少这一行已经错位。错位原因未证实（rawdump 表项/采集器打包侧的可能性无法在本数据内验证）。本报告所有 rawdump 引用都用 offset 加内容校验，或直接引用 KVA section。

### 1.4 KVA ELF 与关键 section

- ELF header：`e_type=ET_CORE(4)`，`e_machine=183`，`e_phnum=69`，`e_shnum=71`，`e_shstrndx=1`，`e_shoff=0x40`。
- 71 个 section header 包含 index 0（NULL）和 index 1（`STR_TBL`）；其余是数据区域。KVA 中**存在重复的 section 名**（例如多份 `sde_crtc`/`crtc_state`），因此本报告全部同时给 `idx` 和 offset，不能只凭名字唯一定位。

| idx | section | section 内 offset（ELF file） | size | 用途 |
|---|---|---|---|---|
| 3 | `sde_evtlog` | `0x3ad9` | `0x300040` | 4083 条带时间事件 + 64 B header |
| 4 | `sde_reglog` | `0x303b19` | `0x6030` | 1024 条写寄存器环 + header |
| 5 | `sde_reg_dump` | `0x309b49` | `0x2a8a0` | panic 后寄存器快照；含 Cesta blocks |
| 11 | `sde_kms` | `0x3bf059` | `0x1900` | sde_kms 对象快照 |

- 实际 section 表与哈希复核：[kva_elf_sections_verified.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/kva_elf_sections_verified.tsv)。

## 2. 方法与事件名映射

### 2.1 evtlog 结构

- `sde_evtlog` header 位于 section 内 `0x300000`，字段：`first=4083, last=4083, last_dump=4083, curr=4083, next=4083, enable=0xb, dump_mode=2`。
- 每条记录 96 B（source `sde_dbg.h:152-179`）：time@0、name 指针@8、line@16、data[15]@20、data_cnt@80、pid@84、cpu@88。
- 有效记录是 `logs[1..4083]`；`logs[0]` 为空槽。首条 time `1.151525107` s，最后一条 `20.847836209` s，与 panic 20.847842 s 对齐。
- 结果：[evtlog_all.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_all.tsv)、[evtlog_header.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_header.txt)。

### 2.2 name 指针到 `msm_drm.ko` 字符串

- `SDE_EVT32` 把 `__func__` 和 `__LINE__` 写入事件（source `sde_dbg.h:228-230`）；因此 `name` 是函数名字符串的运行时地址，`line` 是宏调用所在源码行。
- 使用已保存的 `msm_drm.ko`（sha256 `82df...`）标定：`runtime_name_pointer - msm_drm_file_offset = C = 0xffffffeb491d3f38`。
- 用两个已知事件校准：
  - event #1，line 981，`name` 对应 `sde_cesta_resource_enable`，file offset `0x2a57f`；
  - event #2，line 728，`name` 对应 `sde_cesta_sw_client_update`，file offset `0x16f64`。
- 所有 4083 条记录均映射到 `msm_drm.ko` 内的可打印 NUL 终止字符串，**181 个唯一 (name,line) 组合**均有效，无越界/不可打印项。映射表：[evtlog_function_map.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_function_map.tsv)；校准记录：[evtlog_name_mapping_calibration.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_name_mapping_calibration.txt)。
- rawdump 中模块基址行位于 offset `0xad4d50`：`name: msm_drm, base: ffffffeb49015000, nplt: 582`。注意 `C = module_base + 0x1bef38`；`C` 是经过实际事件校准的运行时-文件偏移常数，不是从该 base 行单独推导出来的。
- 说明：这里的 `line` 是 `SDE_EVT32` 调用点，不是反汇编地址；`__func__`/`__LINE__` 的组合与源码函数吻合（例如 981 对应 `sde_cesta_resource_enable()` 内的入口事件，728 对应 `sde_cesta_sw_client_update()` 内的入口事件）。

### 2.3 reg_dump / reglog 的布局与时间属性

- `sde_reg_dump`：按 `REG_BASE_NAME_LEN=80`、`RANGE_NAME_LEN=40` 的基址/范围布局解析（source `sde_dbg.c:32-33, 182, 659-665`）；Cesta 注册的 debug base 见 `sde_cesta.c:1134-1152`（`disp_cc`、`sde_rsc_rscc`、`sde_rsc_wrapper`、`scc_0..5`、`sde_crm`）。
- 已定位的 Cesta 块（均相对 `sde_reg_dump` section 起始）：`disp_cc` name@`0x1e360` data@`0x1e3d8`；`sde_rsc_rscc` name@`0x1e3e8` data@`0x1e460` (0x850)；`sde_crm` name@`0x1ecb0` data@`0x1ed28` (0xa000)；`sde_rsc_wrapper` name@`0x28d28` data@`0x28da0` (0x60)；`scc_0..5` data@`0x28e78 + i*0xa8`，每个 0x30。
- `sde_reglog`：1024 条 24 B 记录 + header@`0x6000`（`struct sde_dbg_reglog_log`，source `sde_dbg.h:194-215`）。`first=0 last=8476 last_dump=0 curr=8476 next=0 enable=1`。环内时间范围 `20.120952144..20.847836209`，**不包含 20.003–20.004 的失败瞬间**。
- **时间属性（重要）**：`sde_reg_dump` 是 panic 后的快照；其 `scc_0` 的 `SCC_CTRL=0x110` 与 event #3623（20.124831 的重新 enable 写 0x110）一致，而失败瞬间 20.002882 的写入是 0xf0（event #3430）。因此不能把 `sde_reg_dump` 当作 20.004 的现场。`sde_reglog` 从 20.120952 开始，也看不到失败瞬间。
- 结果：[reg_dump_cesta.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reg_dump_cesta.tsv)、[reg_dump_cesta_blocks.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reg_dump_cesta_blocks.txt)、[reglog_summary.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reglog_summary.txt)、[reglog_entries.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reglog_entries.tsv)。
- 复现脚本：[analyze_v15d2.py](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/analyze_v15d2.py)。

## 3. Q1：19.9–20.9 s 事件序列

下面时间均为 evtlog 的局部单调时钟（秒）；事件编号是 evtlog 逻辑索引。B/dmesg 行引用 rawdump offset。

| 时间 (s) | 事件/证据 | 观察 | 解读 |
|---|---|---|---|
| 1.151525 | #1 `sde_cesta_resource_enable` | `(0,1)` | 首次 enable 前 `sw_fs_enabled=1`；这是后来 mode2 失败时 first-disable 分支成立的前提 |
| 1.151526 | #2 `sde_cesta_sw_client_update` | `(0,6,0,0,0,0,4)` | flag=6（BW+AOSS），AOSS=4；首次 SW 客户端投票 |
| 1.213210 | #174 `sde_cesta_aoss_update` | `(0,0,4,0)` | dsi0 客户端 AOSS=4；显示继续初始化 |
| 19.772897 | #437 首个 `sde_encoder_phys_cmd_wr_ptr_irq` | 成功帧路径已有 MDP wr_ptr 中断 | 后续成功帧的基线 |
| 19.947196 | 最后一个 `sde_encoder_phys_cmd_wr_ptr_irq` | #3368 | 20.1205 之后这个事件再未出现（详见 Q5） |
| 19.997013 | `sde_cesta_get_status` | `(0,0,0,0,0,0)` | 正常帧的 SCC status 也全 0；以后 B 的同类 0 不能单独当作故障证据 |
| 20.002878 | #3427/#3428 `_sde_cesta_clk_bw_vote` / `sde_cesta_clk_bw_update` | vote data 全 0；update data `(0,0,0,1,2,...)` | 硬件客户端投票被清 0；enabled=0、pwr_override=1、vote_state=2（DOWNVOTE） |
| 20.002879 | #3429 `_sde_core_perf_crtc_cesta_update` | `(0xb1,0,0,1,4,1,0,0,0,0)` | commit_state=4（DISABLE_COMMIT）；这是 disable commit 的正常字段组合 |
| 20.002882 | #3430 `_sde_cesta_hw_ctrl_setup` | `(0,0xf0)` | 将 SCC_CTRL 写为 0xf0（disable）；失败瞬间的 SCC_CTRL 是 0xf0 |
| 20.003162 | #3452 `dsi_ctrl_aoss_update` | `(0,1,1)` | esync=0；idle_pc=1；cp_level=1（source `dsi_ctrl.c:1198-1201`） |
| 20.003178 | #3453 `sde_cesta_aoss_update` | `(0,0,1,0)` | dsi0 的 SW AOSS 写为 1；这是暂时值，随后被 SW 客户端 0 覆盖 |
| 20.003200 | `SDE_DIAG kms_irq: tag=PRE_DISABLE`（rawdump `0x6195a3`） | irq_enabled=0，irqd_disabled=1，count=53 | KMS PRE_DISABLE；不表示 Cesta 已经失败 |
| 20.003376 | #3457 `sde_cesta_resource_disable` | `(0,1,0x1111)` | **入口时 sw_fs_enabled=1**；随后 first-disable 分支执行 |
| 20.003377 | #3458 `sde_cesta_sw_client_update` | `(0,6,0,0,0,0,0)` | SW AOSS/BW 最终写 0；返回成功后才会继续到 mode2 检查 |
| 20.004121–137 | B 的 10 次 `diag mode2` | `rscc_status=0x0 mask=0x1000 matched=0` | 10 次轮询全 0；dmesg 0x619c90 区域 |
| 20.004141 | #3459 `_sde_cesta_check_mode2_entry_status` | `(0,10,0,0xebad)` | trial=10，最终 status=0；返回 -EBUSY；dmesg `0x61a30b` |
| 20.004156–192 | B 失败诊断（rawdump `0x619d0d` 起） | SCC/sw_client/pwr/genpd/clk 各行 | 详见 Q3；B 行是失败后的软件缓存和状态读取，不是失败前快照 |
| 20.004182 | `SDE_DIAG power_disable_failure`（rawdump `0x61a368`） | cesta_ret=-16，mmrm_enable=0，rsc_client=null | 调用者知道 -EBUSY 但只打印 |
| 20.004266 | #3463 `sde_crtc_handle_power_event` | event_type=2（POST_DISABLE） | POST_DISABLE 确实触发；KMS 没有 B 行是因为未订阅（Q5） |
| 20.120500 | #3487 `sde_cesta_resource_enable` | `(0,0)` | 重新 enable 时 sw_fs_enabled=0；不重新加 SW AOSS/BW |
| 20.120653 | `SDE_DIAG kms_irq: tag=POST_ENABLE`（rawdump `0x61a6ad`） | irq_enabled=1，count=53 | 下一次 commit 的 runtime resume；count 与 PRE_DISABLE 相同 |
| 20.122367 | #3596 `sde_cesta_aoss_update` | `(0,0,4,0)` | dsi0 AOSS 恢复为 4 |
| 20.124807 | #3618/#3619 `_sde_cesta_clk_bw_vote` / update | 非零 clk/bw；vote_state=1 | 硬件客户端投票恢复 |
| 20.124831 | #3623/#3624 `_sde_cesta_hw_ctrl_setup` / ctrl_setup | `(0,0x110)` | SCC_CTRL 重新 enable 为 0x110；与 panic reg_dump 一致（证明 reg_dump 不是失败瞬间） |
| 20.126805 | #3633 `sde_encoder_phys_cmd_trigger_start` | kickoff 启动 | 随后的 TE 事件可见 MDP INTF/DSI 路径在工作 |
| 20.129743 起 | `sde_hw_intr_dispatch_irq` / `te_rd_ptr_irq` | 后续共 69 次 TE 分发 | MDP 中断并未死亡；但**没有** wr_ptr IRQ |
| 20.390773 | `wr_ptr_irq wait failed`（rawdump `0x61aa5a`） | switch_te:0 | 第一次等待 wr_ptr 超时 |
| 20.654766 | 另一次 `sde_encoder_helper_wait_for_irq` | IRQ 36 等待超时 | 第二次等待；详情见 Q5 |
| 20.694241 | `kickoff timed out`（rawdump `0x61ac3f`） | enc33 intf1 pp0 kickoff timed out | framedone timeout |
| 20.694246 | #4077 `_sde_encoder_phys_cmd_handle_framedone_timeout` | `(0x21,0xbad)` | 进入 timeout/panic 处理 |
| 20.847842 | Kernel panic（rawdump `0x61b16e`） | `_sde_encoder_phys_cmd_handle_framedone_timeout` | 最终 panic |
| 20.854491 | `SDE_DIAG va_md_notify_handler enter` | KVA 导出 | capture report 记录；晚于 panic |

补充：为便于表格阅读，event #3428 的 data 只列前几项；完整数据见 [evtlog_cesta_timeline.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_cesta_timeline.tsv)。

**Q1 结论**：Cesta 在 20.0028 已被 disable commit 清零，20.003376 进入 Cesta disable 时仍处于 first-disable 状态（sw_fs_enabled=1），随后 SW AOSS/BW 清零、SCC_CTRL=0xf0、mode2 轮询失败。失败被忽略后，20.1205 的重新 enable 与 20.1248 的 SCC_CTRL=0x110 恢复属于**下一次 commit 的 runtime resume**，不是 mode2 重试。

## 4. Q2：disable 前的 sw_fs_enabled，以及 enable / SW update 是否成功

### 4.1 已证实

1. 20.003375529 的 KVA event #3457 是 `sde_cesta_resource_disable` 入口事件，data `(0,1,0x1111)`：`cesta_index=0`、**`sw_fs_enabled=1`**、`FUNC_ENTRY`。这个事件在 `sde_cesta.c:916`，位于 first-disable 判断（918）之前。
2. 随后 `cesta->sw_fs_enabled` 被置 false（source `sde_cesta.c:933`）。B 在 20.004172 打印 `cesta_sw_fs_enabled=0`，并不与入口事件矛盾：打印发生在置 false 之后。
3. event #3458 data `(0,6,0,0,0,0,0)` 表示：cesta=0、flag=6（BW+AOSS）、BW 与 AOSS 投票均为 0。
4. event #3459 出现在 `sde_cesta_sw_client_update()` 之后，说明 `sde_cesta_resource_disable()` 已经越过 938-942 行的失败返回路径，**该次 SW 客户端更新返回了 0**。
5. 之后 `_sde_cesta_check_mode2_entry_status()` 才返回 -EBUSY；`sde_cesta.c:950-953` 直接 return，没有执行 960 的 usleep。因此 20.004 失败点明确在 mode2 检查，不在 SW 客户端更新。

### 4.2 首次 enable / 首次 SW 投票是否成功

- #1（1.151525）`sde_cesta_resource_enable`：data `(0,1)`，说明调用时 `sw_fs_enabled` 仍为真；#2（1.151526）随后记录 flag=6、AOSS=4。
- 这是代码中 `if (cesta->sw_fs_enabled)` 的首次投票分支（source `sde_cesta.c:995-1006`）；AOSS=4 由 DSI 在 1.213210（#174）也使用，显示后续正常进入工作。
- rawdump 中搜不到以下会造成该路径失败/退出控制的字符串（均为 0 次）：`AOSS/BW sw-client voting failed`、`sw-client-0 AOSS vote failed`、`sw-client voting failed`、`crm_write_pwr_states failed`、`clk active vote failed`、`bw idle vote failed`、`bw active vote failed`、`failed to enable sde cesta`。
- **判定：首次 enable 走到 SW 客户端投票并成功，至少是“高置信”**。没有函数返回值的单点记录，因此不能像 disable 的 mode2 路径那样写成“由后续事件直接证明返回 0”；但结合事件、无错误日志和显示工作，失败可能性很低。
- **边界**：#1/#2 的 `bw_ib` 字段在该事件格式里为 0（AOSS 为 4）；本报告不据此推断 `perf_cfg.max_bw_kbps` 具体值，也不声称第一次 BW 带宽值。AOSS=4 和 flag=6 已能证明首次 SW 投票被发起。

### 4.3 反证与误读

- B 的 `sw_client: aoss_cp=0 bw_ab=0 bw_ib=0 clk_ab=0 clk_ib=0` 是在 20.003377 的 SW update 之后读的，**不能**用来反推“之前从未投票”。
- B 的 `SCC[0] ... aoss_cp=1` 是 DSI 客户端的软件缓存（20.003162 idle_pc=1 导致），同期 SW 客户端以同一个 `CRM_SW_DRV, scc_index=0` 写入 AOSS=0（source `sde_cesta.c:745-757`；event #3458）。因此“投票没有清除”不成立；最终软件投票是 0（高置信）。
- `sde_cesta_clk_bw_update()` 的硬件投票清零发生在 20.002878（event #3427/#3428），早于 `sde_cesta_resource_disable()` 入口；它不是 disable 内部 SW update 失败的结果，而是 CRTC disable commit 的正常 downvote。

## 5. Q3：B 打印和事件字段逐项含义

| 字段/值（20.004 失败时） | 含义与来源 | 判定 |
|---|---|---|
| `SCC[0] name=dsi0 enabled=0` | `_sde_core_perf_crtc_cesta_update()` 在 DISABLE commit 把 `params.enable=false` 下发（source `sde_core_perf.c:121`）；event #3429 commit_state=4 | disable 的正常结果，不是独立故障 |
| `pwr_override=1` | 同一函数对 `SDE_PERF_DISABLE_COMMIT` 置 `params.pwr_st_override=true`（source `sde_core_perf.c:123-126`）；event #3429、data[3]=1 | 正常 |
| `vote_state=2` | 枚举 `SDE_CESTA_BW_CLK_DOWNVOTE`；20.002878 从 UP/NO 状态进入 downvote（source `sde_cesta.c:663-666`） | disable commit 的正常状态 |
| `aoss_cp=1` | DSI 客户端 `client->aoss_cp_level` 的软件缓存；20.003162 `idle_pc=1` 按 `dsi_ctrl.c:1198` 取 LEVEL_1；event #3453 写 1 | **不是最终硬件 AOSS**；随后 SW 客户端写入 0 |
| `hw:bw_ab=0 bw_ib=0 clk_ab=0 clk_ib=0` | 20.002878 `_sde_cesta_clk_bw_vote()` 将 active/idle clk/bw 硬件客户端投票清 0；event #3427 data 全 0 | 已清零；这是 Cesta SW/FW 进入 mode2 的条件之一 |
| `status frame_region=0 scc_hs=0 fsm=0 miss=0` | `sde_cesta_get_status()` 读取 SCC_HW_STATE_READBACK/SCC_DEBUG_FLUSH_MISSED（source `sde_cesta_hw.c:180-187`） | **不是故障证据**：19.997013 正常帧的 event #3425 也全 0；该组读取在成功路径本来就可能是 0 |
| `sw_client: aoss_cp=0 ...` | 20.003377 的 SW 客户端更新之后的软件缓存（source `sde_cesta.c:757`） | 预期值，证明最终 SW AOSS/BW=0 |
| `pwr_event=0x0` | `_sde_cesta_hw_get_pwr_event()` 读取 wrapper `RSCC_PWR_CTRL` 0x24（source `sde_cesta_hw.c:211-214`） | 失败时读到 0；含义受读取时序/时钟影响，未知；不能单独断言“没有 mode2 尝试” |
| `pwr_ctrl_status=0x0` | `_sde_get_rscc_pwr_ctrl_status()` 读取 RSCC `0x2d0`（source `sde_cesta_hw.c:216-218`） | **mode2 状态位 12 未置位**；这是直接失败证据；含义是否受 clock/power 影响见 Q4 |
| `cesta_sw_fs_enabled=0 mmrm_enable=0` | B 在 20.004172；`sw_fs_enabled` 已在 933 行被置 false；`mmrm_enable` 来自 power handle | 正常状态；不表示 disable 前是 false；MMRM 为 0，非根因 |
| `cesta_dev` / `cesta_pd_fs`: genpd=`disp_cc_mdss_core_gdsc`, status=on, device_count=1, runtime_suspended=1, usage_count=0 | `pm_runtime_put_sync(pd_fs)`（source `sde_cesta.c:929-931`）后的运行时状态；genpd 设备统计 | `runtime_suspended=1` 是 first-disable 的预期；**genpd status=on 不能证明额外 Linux holder**，见下 |
| `cesta_clk[0..2]` branch/core/xo rate=19,200,000 | `_sde_cesta_log_power_state`（source `sde_cesta.c:142`）打印 `clk_get_rate` | **rate 不是 enable count**；不能据此证明 Cesta 时钟处于打开/关闭状态 |
| `SCC_CTRL=0xf0`（事件 #3430） | `_sde_cesta_hw_ctrl_setup()` disable 分支（source `sde_cesta_hw.c:132-133`） | 失败瞬间的控制寄存器配置；正常 disable 值 |
| `SCC_CTRL=0x110`（panic reg_dump） | 20.124831 重新 enable 后的值（event #3623） | 证明 reg_dump 是失败之后快照，不是失败瞬间 |

### 5.1 关于 `genpd status=on` 和 `device_count=1`

- `disp_cc_mdss_core_gdsc` 的 flags 含 `POLL_CFG_GDSCR | RETAIN_FF_ENABLE | HW_CTRL | SKIP_DIS`（`dispcc-sun.c:2035-2045`）。`gdsc_disable()` 遇到 `SKIP_DIS` 时直接跳过硬件 GDSC 关闭（`gdsc.c:345-359`），只可能关 supply。
- 因此 Linux genpd 的 `status=on` 是该 GDSC 的既定行为，不是“有额外 Linux 客户端持有”的证据。`device_count=1` 只表示挂在 `disp_cc_mdss_core_gdsc` 上的设备数量（Cesta 自身）；MDP 的 `power_dev` 显示 `pm_domain=none`。
- 不能据此否定 mode2 失败，也不能据此证明存在外部硬件 holder；它只是说明用 genpd/device_count 作为 holder 证据不可靠。

### 5.2 关于 `pwr_event` / `pwr_ctrl_status`

- `pwr_event`（wrapper 0x24）和 `pwr_ctrl_status`（RSCC 0x2d0）是失败时真正读出的寄存器值；前者为 0 可能只是该寄存器语义/时序，后者为 0 正是 mode2 检查的失败点。
- 现有 KVA 没有失败瞬间对同一寄存器的第二次独立读取，也没有读回 0/1 的对照；因此只能证明“读到 0”，不能证明“寄存器值本身必为 0”还是“读取时硬件/时钟不可用”。
- panic 后 `sde_reg_dump` 中 `sde_rsc_rscc+0x2d0=0` 和 wrapper+0x24=0 不能补这个缺口：它们是重新 enable 后采到的，不能代表 20.004 失败瞬间。

## 6. Q4：为什么 10 次 rscc_status 都是 0

### 6.1 已证实的软件事实

- mode2 检查函数 `_sde_cesta_check_mode2_entry_status()` 最多试 10 次、每次 50 µs（source `sde_cesta.c:195-224`）；要求 `RSCC_SEQ_PWR_CTRL_STATUS` 的 BIT(12) 置位（`sde_cesta_hw.c:15, 216-218`）。
- 10 次读到 0，`trial=10`，最终 `-EBUSY`；dmesg 20.004139 的 `mode2 entry failed` 和 20.004180 的 `ret:-16` 与此一致。
- 软件路径在该调用之前有效：入口 `sw_fs_enabled=1`，SW update 返回 0，SW AOSS/BW 与硬件客户端投票均清零，DSI AOSS 1 随后被 SW 0 覆盖；无热路径 `AOSS/BW` 投票错误。

**因此以下解释已被证据排除或强烈削弱**：

1. “SW 客户端从未投票/没有 downvote” — 排除；event #2 有 AOSS=4 投票，event #3458 有 0 投票且返回成功。
2. “旧 AOSS/BW 残留导致无法进 mode2” — 排除 SW 残留；最终软件 AOSS/BW=0，且 mode2 检查确实进行。
3. “`sw_fs_enabled` 在 disable 前已经是 false，导致 first-disable 分支未执行” — 排除；event #3457 data 为 1。
4. “SW 客户端更新失败导致提前返回” — 排除；mode2 的 event #3459 出现，说明已越过 938-942。
5. “`aoss_cp=1` 是残留的硬件 AOSS 1” — 现有软件路径显示最终 SW 0 写入同一 resource（`sde_cesta.c:747, 751`）；高置信最终软件/硬件客户端投票为 0。若 CRM 内部另有 per-client 缓存，现有 KVA 未提供证据，不能作为已证事实。

### 6.2 仍然未知的部分

**未知一：时钟关闭顺序是否使 RSCC 读回 0。** `sde_cesta_resource_disable()` 在 mode2 检查**之前**调用 `msm_dss_enable_clk(mp->clk_config, mp->num_clk, false)`（source `sde_cesta.c:948`），且不检查该返回值；随后才在 950 行读 RSCC。B 的 `cesta_clk` 只有 `clk_get_rate`（19.2 MHz），不是 enable count；因此“Cesta 时钟已经关闭”只有软件调用顺序，缺硬件状态证据。这是目前最具体、也最值得用一次实验排除的嫌疑；但它仍只是**嫌疑**，不是已证实根因。

**未知二：RSCC/GDSC 是否真正进入/被拒绝进入 mode2。** 软件投票清理了，但硬件可能因以下原因未进入：GDSC 的 `HW_CTRL|SKIP_DIS` 状态、其他硬件/固件/AOSS 消费者、RSCC 自身的 power/clock 依赖、或读取时序。`genpd status=on` 不能证明或否定，原因见 5.1；`device_count=1` 也不足以证明没有更底层 consumer。

**未知三：地址/寄存器/provider 行为差异。** Cesta DT 给出的 `reg` 范围是 `rscc 0xaf20000 (0x850)`、`wrapper 0xaf30000 (0x60)`、`scc_0..5`、`disp_cc 0xaf0f000 (0x10)`（`k90_annibale_dump/info/fdt.dts:41435-41449`）；`RSCC_SEQ_PWR_CTRL_STATUS` 宏为 0x2d0。现有数据没有失败瞬间的 Cesta/SCC 寄存器，也没有证据支持地址错；不能把“0”归因于错误地址。

**未知四：mode2 失败本身的更深根因是否在 msm_drm。** 目前证明的是：msm_drm 的 Cesta disable 路径到达 mode2 并在失败后错误处理；未证明 mode2 为什么失败，也未证明一定归因于 msm_drm 的时钟顺序。v15D2 未重建 `msm_drm.ko`，当前看到的 Cesta/RSCC 调用路径属于既有模块；本报告没有对 stock 源做逐行对比；6.18 的 clock/RSCC/GDSC provider 或硬件状态差异都未排除。

### 6.3 为什么现有 KVA 不能再往下判

- **没有失败瞬间的 Cesta 寄存器**：`sde_evtlog` 只记录事件，不记录 `pwr_ctrl_status` 的每次读取值（只有最终 event #3459）；B 打印只给最终 0 和 10 次 status=0，没有 PWR_CTRL/RSCC 的额外寄存器。
- **`sde_reg_dump` 是 panic 后快照**：`scc_0` 的 `SCC_CTRL=0x110` 与 20.124831 写入一致；失败瞬间 20.002882 是 0xf0（event #3430）。所以不能用 panic 的 `sde_rsc_rscc+0x2d0=0` 反推失败瞬间。
- **`sde_reglog` 不覆盖失败瞬间**：环内最早 20.120952144，失败 20.003–20.004 已被覆盖。它只记录写寄存器（`SDE_REG_LOG`），不记录 RSCC 读；且 `sde_reglog` 中 `blk_id=33` 的 354 条 RSCC/Cesta 写，20.1248 的 SCC_CTRL 0x220/0x1f0/0x110 只能证明重新 enable 的写序列。
- `sde_reg_dump` 中 Cesta `sde_crm` 块（0xa000）已原样保存，但本次没有用 CRM 内部语义解码；不能从它推导失败瞬间的 AOSS 聚合。

### 6.4 下一次最小诊断（按优先级）

1. **在失败点直接加读回**：在 `sde_cesta_resource_disable()` 的 948 行前后、950 行前后分别读 `rscc+0x2d0`、`wrapper+0x24`、`scc_0` 的 CTRL/OVERRIDE/HW_STATE、`disp_cc` 的 GDSC 状态；同一失败路径打印实际值。
2. **验证“先关时钟再读”假说**：捕获 Cesta `branch_clk/core_clk/xo` 的实际 enable count（例如 `clk_summary`/clock debugfs，而不是 `clk_get_rate`）；做一次仅诊断目的的保持时钟打开版本，若 rscc BIT(12) 立即出现，则支持该假说；若仍 0，则转向 RSCC/GDSC/固件/其他 holder。
3. **检查共享 GDSC 硬件状态与其他 consumer**：读 `disp_cc+0x9000` 的 GDSCR/状态，检查 `disp_cc_mdss_core_gdsc` 的硬件状态及此时是否被其他子系统/固件保持；仅看 Linux genpd status 不够。
4. **先保存失败瞬间的 Cesta block**：下一次采集若需要 KVA，应在失败发生前/发生时触发一次 dump，而不是只依赖 panic 后 `sde_reg_dump`；至少要能区分“读到 0”与“寄存器真实 0”。
5. **再决定归属**：若失败瞬间时钟开着且 GDSC/RSCC 状态仍拒绝 mode2，则问题更偏 RSCC/GDSC/固件/其他硬件；若时钟关后读 0、开着读 1，则属于 Cesta 时钟顺序/6.18 provider 适配。现在不应预先选定任何一侧。

**Q4 当前判定**：已证实“软件投票清空且 mode2 校验失败”；未证实“mode2 失败由 msm_drm 内哪一行或外部哪一资源造成”。最具体的代码级嫌疑仍是 948 行先关 Cesta clocks；必须用失败瞬间/前后对照数据来判定。

## 7. Q5：POST_ENABLE、IRQ count、重试与 wr_ptr 超时

### 7.1 没有 KMS 的 POST_DISABLE B 行是预期行为

- KMS 注册的事件掩码只有 `SDE_POWER_EVENT_POST_ENABLE | SDE_POWER_EVENT_PRE_DISABLE`（source `sde_kms.c:2624-2627`）。
- 因此 20.004266 触发 POST_DISABLE 时，KMS 的 `sde_kms_handle_power_event()` 不会被调用；其中 `SDE_POWER_EVENT_POST_DISABLE` 分支（`sde_kms.c:5010-5012`）虽然存在，但在这条路径是 dead code，不会打印 `SDE_DIAG kms_irq: tag=POST_DISABLE`。
- `sde_crtc` 订阅了 POST_DISABLE；event #3463（20.004266）data `(0xb1,2)` 明确记录。故不是“POST_DISABLE 没发生”，而是“KMS 没收到”。rawdump 中 `tag=POST_DISABLE` 字符串计数为 0，与此一致。

### 7.2 count=53 与后续 IRQ 的真实含义

- `PRE_DISABLE`（20.003200）：`irq_enabled=0`、`irqd_disabled=1`、`count=53`。
- `POST_ENABLE`（20.120653）：`irq_enabled=1`、`irqd_disabled=0`、`count=53`。两次 count 相同，只是说明在 SDE/MDP IRQ 被禁用的约 117.45 ms 期间没有新的计数；POST_ENABLE 的打印发生在解禁后、新的中断到来之前。它**不能**证明重新 enable 后 IRQ 永远不来。
- KVA evtlog 实际记录：20.1205 之后 `sde_hw_intr_dispatch_irq` 69 次、`sde_encoder_phys_cmd_te_rd_ptr_irq` 69 次；说明 MDP INTF/TE 中断路径在工作、MDP IRQ controller 没有死。
- 但同一时间窗内 `sde_encoder_phys_cmd_wr_ptr_irq` 为 **0 次**；最后一次是 19.947196（#3368）。这条“缺少 wr_ptr，而不是缺少全部 IRQ”的证据，把问题从“IRQ 被屏蔽/控制器损坏”收窄到“MDP WR_PTR/kickoff 路径未产生中断”。
- IRQ 回调本身并没有漏注册：20.124609–20.124624 的 `sde_encoder_helper_register_irq` 事件重新注册了 IRQ 0x5e/0x5d/0x5c/0x24（包括 wr_ptr 所用的 ID 0x11/IRQ 0x5d）。所以不是“回调未注册”；至少从软件看，等待所需的 IRQ 已注册并启用。

### 7.3 失败后的重新 enable 与“重试”

- `sde_power_resource_enable()` 的 disable 分支没有把 `cesta_ret` 赋给 `rc`（source `sde_power_handle.c:1064-1068`）；`msm_runtime_suspend()` 不检查该函数返回值、直接 `return 0`（source `msm_drv.c:2008-2021`）。这使 runtime PM 认为 suspend 成功。
- 下一次 commit 走 runtime_resume：event #3487（20.120500）`sde_cesta_resource_enable`，data `(0,0)`，`sw_fs_enabled` 此时为 false，因此 995-1006 的 SW AOSS/BW 投票**不会重新加**。随后 DSI AOSS 恢复为 4（#3596）、硬件客户端票恢复（#3618/#3619）、SCC_CTRL 写 0x110（#3623/#3624）、IRQ 回调重新注册（#3600-#3611）。
- 这是**下一次 commit 的 runtime resume**，不是 Cesta mode2 重试：全程只有 1 次 `sde_cesta_resource_disable`、1 次 mode2 check，没有第二次 disable/mode2。也没有在失败路径内部重试。
- `sw_fs_enabled=0` 导致重新 enable 不恢复 SW 客户端 AOSS/BW 票；这是“首次 enable/首次 disable”设计的直接结果（source `sde_cesta.c:989-1006`）。它对后续是否有因果贡献，现有证据不能证明；它至少是失败后恢复状态与首次 enable 状态不完全对称的一个事实。

### 7.4 与 wr_ptr 超时的关系

- 20.126805 `sde_encoder_phys_cmd_trigger_start` 后，TE 中断持续（直到 20.694），但 wr_ptr IRQ 从未出现；20.390773 触发 `wr_ptr_irq wait failed, switch_te:0`；20.654766 再次等待（IRQ 36）；20.694241 `kickoff timed out`；20.694246 framedone timeout；20.847842 panic。
- **高置信因果链**：Cesta mode2 失败 → 调用者继续关电源（MDP vreg/MMCX）且 `msm_runtime_suspend` 返回成功 → 下一次 commit 的 resume 没有让 MDP WR_PTR 路径正常恢复（TE 路径恢复，WR_PTR 不恢复）→ wr_ptr wait 超时 → framedone timeout → panic。
- **未完全定位的部分**：为什么 WR_PTR 恰好缺失、TE 仍工作。可能与该 GDSC 因 `SKIP_DIS` 从未真正 power-collapse、而电源/时钟又曾被关闭有关；也可能是失败的 mode2 让 MDP 内部状态处于半恢复状态。现有 KVA 只有 panic 后寄存器，没有 MDP 在 20.004 的现场，因此这是**高置信推断而非已证实硬件根因**。
- `sde_kms` 的 POST_ENABLE 处理会调用 `sde_irq_update(true)` 和 `sde_kms_reset_cesta_resource()`（source `sde_kms.c:4977-4995`），但这不是完整的 MDP 重新初始化；GDSC 也没有发生真正的 power-collapse。

## 8. Q6：根因判定、最小修复方向与下一步

### 8.1 分层根因

1. **已证实的 panic 链直接根因（软件错误处理缺陷，位于 `msm_drm.ko`）**：
   - `sde_cesta_resource_disable()` 的 `-EBUSY` 只用于诊断，调用者不改变控制流。
   - `sde_power_handle.c:1064-1068`：`cesta_ret = sde_cesta_resource_disable()` → `if (cesta_ret) _sde_power_diag_disable_failure()` → 仍然 `msm_dss_enable_vreg(..., false)`。
   - `msm_drv.c:2008-2021`：`msm_runtime_suspend()` 丢弃返回值，无条件 `return 0`。
   - 之后下一次 commit 重新 resume；TE 恢复而 WR_PTR 不恢复；wr_ptr/kickoff timeout → panic。
2. **高置信但尚未证明的中间层**：失败 disable 后，`sw_fs_enabled` 保持 false，重新 enable 不会恢复 SW AOSS/BW；GDSC 因 `SKIP_DIS` 从未真正 power-collapse，而 MDP/MMCX 电源路径又被关闭；这会造成恢复状态不完整。
3. **未证明的更深根因**：mode2 为什么读回 0。候选包括 Cesta 先关 clocks 再读 RSCC（具体、可验证）、RSCC/GDSC/其他硬件/固件 consumer、6.18 clock provider、或读取时序。当前 KVA 没有失败瞬间的 Cesta/RSCC/GDSC 寄存器，不能选定一侧。

**因此，如果审查要求一个“根因”而不是“下一层问题”**：`msm_drm.ko` 对 Cesta -EBUSY 的错误处理是 panic 的直接根因；`RSCC mode2 check` 为什么失败仍是一个**尚未定根的硬件/时钟/驱动边界问题**。不应把两者混为一句“Cesta mode2 失败导致 panic”就结束，也不应在没有失败瞬间寄存器的情况下宣称“时钟顺序已经证实”。

### 8.2 最小修复方向（仅建议，未实施）

- 在 `sde_power_handle.c:1064-1068`：Cesta 失败时不要继续关 vreg/MMCX；至少把 `cesta_ret` 作为错误处理，保留/恢复 Cesta 时钟（以及必要时的 SW 投票），并返回错误。
- 在 `msm_runtime_suspend()`：不能无条件返回 0；应把错误传给 runtime PM，避免 suspend 成功而硬件处于半关状态。
- 如果 948 行先关时钟再读 mode2 被实验证实，则把 mode2 检查移到关 Cesta clocks 之前，或在检查期间保持必要时钟；但这属于**待验证的修复路径**，现在不能宣称是既成根因。
- **不建议**：只增大 timeout、只隐藏 panic、只删掉 B 打印或用“返回 0 不处理”绕过；这些不会消除半电源状态，也不会解释 mode2。

### 8.3 下一步最小实验

优先顺序见 Q4 的 6.4：先失败瞬间寄存器/时钟 enable count，再决定是 Cesta 时钟顺序修复，还是转向 RSCC/GDSC/固件/其他 consumer。至少在获得“20.004 失败瞬间”的 Cesta/SCC/RSCC/GDSC 现场之前，不应把更深根因归到某一侧。

## 9. 证据索引与交付物

### 9.1 本报告新增的分析产物（analysis 目录）

| 文件 | 内容 |
|---|---|
| [analyze_v15d2.py](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/analyze_v15d2.py) | 可复现的离线解析脚本（rawdump/KVA/evtlog/reg_dump/reglog） |
| [rawdump_integrity_v15d2.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/rawdump_integrity_v15d2.txt) | 300 MiB 完整性、149 个 md、最大 end、KVA 行、标签异常 |
| [rawdump_sections.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/rawdump_sections.tsv) | 顶层 150 项表 |
| [kva_elf_sections_verified.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/kva_elf_sections_verified.tsv) | KVA ELF 71 sections + 每个 section 的 SHA256，已与输入 TSV 逐项核对 |
| [evtlog_all.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_all.tsv) | 4083 条事件全量 |
| [evtlog_function_map.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_function_map.tsv) | 181 个唯一 (function,line,file offset) |
| [evtlog_name_mapping_calibration.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_name_mapping_calibration.txt) | name 指针映射常数与验证 |
| [evtlog_header.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_header.txt) | evtlog header 与时间范围 |
| [evtlog_cesta_timeline.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/evtlog_cesta_timeline.tsv) | Cesta/DSI/power 相关事件 |
| [irq_summary.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/irq_summary.txt) | IRQ/TE/wr_ptr 计数与末段时间 |
| [reg_dump_cesta.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reg_dump_cesta.tsv) | sde_reg_dump 的 Cesta blocks 原值 |
| [reg_dump_cesta_blocks.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reg_dump_cesta_blocks.txt) | Cesta blocks 偏移与关键值 |
| [reglog_summary.txt](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reglog_summary.txt) | reglog header、时间窗、Cesta 写入 |
| [reglog_entries.tsv](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/analysis/reglog_entries.tsv) | 1024 条写寄存器环 |

已有文件（未改动）：[CAPTURE_REPORT.md](/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v15d2_capture/CAPTURE_REPORT.md)、[PHASE2C_V15D2_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15D2_REPORT.md)、[PHASE2C_V15D_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15D_REPORT.md)、[PHASE2C_V15_REPORT.md](/home/kokomi/projects/k90kernel/PHASE2C_V15_REPORT.md)、`sde_wr_ptr_timeout_v14_root_cause.txt`、v14 审计目录。

### 9.2 关键 rawdump 偏移（B/dmesg 行）

| 内容 | rawdump offset |
|---|---|
| `SDE_DIAG kms_irq: tag=PRE_DISABLE` | `0x6195a3` |
| `mode2 entry failed`（check 函数） | `0x619c90` |
| `SCC[0] name=dsi0 ...` | `0x619d0d` |
| `sw_client: aoss_cp=0 ...` | `0x619df4` |
| `pwr_event:0x0 ...` | `0x619e7a` |
| `cesta_dev` / `cesta_pd_fs` | `0x619ef4` / `0x61a05c` |
| `cesta_sw_fs_enabled=0` | `0x61a10e` |
| `cesta_clk[0..2]` | `0x61a18b` / `0x61a210` / `0x61a293` |
| `mode2 entry failed ret:-16` | `0x61a30b` |
| `SDE_DIAG power_disable_failure` | `0x61a368` |
| `SDE_DIAG kms_irq: tag=POST_ENABLE` | `0x61a6ad` |
| `wr_ptr_irq wait failed` | `0x61aa5a` |
| `kickoff timed out` | `0x61ac3f` |
| `Kernel panic - not syncing: _sde_encoder_phys_cmd_handle_framedone_timeout` | `0x61b16e` |
| `name: msm_drm, base: ...` | `0xad4d50` |

## 10. 限制与声明

- 这是离线分析；没有连接设备、没有运行 adb/fastboot、没有读取新的寄存器、没有构建/刷机。
- 没有修改任何代码；`msm_drm.ko` 仍是既有 v15D/v15D2 的 sha256 `82df64389c3d05831e98110f36ffc432193de0ed0454d9d0f50fb76e44906ee6`。
- `sde_reg_dump`、`sde_reglog` 只能作为 panic 后/重新 enable 后的证据；本报告没有把它们冒充成 20.004 的失败现场。
- 本报告没有解码 `sde_dbgbus` / `vbif_dbgbus`，也没有对 `sde_crm` 做 CRM 内部语义解码；这些不影响 Q2–Q5 的已证实结论，但在需要证明“硬件聚合 AOSS/BW”时应补做。
- 事件名映射使用保存的 `msm_drm.ko`（sha256 与镜像内一致）；如果使用其他构建的模块，`C` 常数需重新校准。
- 所有时间来自 evtlog 的 local_clock；panic/dmesg 时间来自 rawdump 的 printk 时间戳，两者在最后几毫秒内对齐（evtlog 最后 20.847836，panic 20.847842）。

**报告结束；等待审查。**
