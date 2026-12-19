# Phase 2C-v12 报告：恢复 stock 的 normal H2F_MSG_START，修复 GMU 的 HWSCHED ring NULL 写入

日期：2026-12-16  
项目目录：`/home/kokomi/projects/k90kernel`  
6.18 构建树：`/home/kokomi/kernel_work/android17-6.18`  
目标：恢复 stock 6.6 的 normal `H2F_MSG_START`，让 GMU 固件重新初始化 HWSCHED ring，解除 CP_INIT 的 NULL 写入和 CM3 MemManage fault。除 `kgsl/adreno_gen8_hwsched_hfi.c` 外不修改其他源码，不修改原厂 DTB、GKI Image 和 vendor_dlkm。

> **范围声明**：本阶段全程离线。没有连接设备，没有运行 `adb`/`fastboot`，没有刷机。所有结论来自 v11 已采集的真机 rawdump/dmesg、stock/6.18 模块二进制分析、离线构建、模块闭包、AVB 校验、镜像解包与 QEMU 仿真。**v12 尚未在真机上验证；本轮结束即停止，等待审查。**

## 1. 结论摘要

- v11 真机数据表明，SDAM/OCP/sync_state 阻塞已经解除：v11 dmesg 中没有 `Failed to register SDAM`，没有 `sync_state() pending due to soc:regulator-ocp-notifier`，也没有 `ResMgrCalibrateDcvsLvl` 错误。但 GPU 仍未启动：`63.261460` 出现 `GMU CM3 fault interrupt received`，`64.286764` 出现 `Ack timeout for id:131 sequence=29`，`64.910543` 生成 GMU snapshot。
- 根因是 v9 错误地删除了 normal `H2F_MSG_START`。GMU 固件依靠这条消息初始化 HWSCHED ring；v9、v10、v11 都只发送 `RECORD|NOP` 版本，ring 对象 `0x3233c0` 的 base/end/size/write 全部为 0。CP_INIT（id 131、seq 29、11 dwords）到达后，固件的 ring copy 路径把 base 0 当成目的地址，`0x41f8` 的 `memcpy` 在 `0x4206` 执行 `stm.w r0!, {r3,r4,r12,lr}` 时写入地址 0，触发 MemManage DACCVIOL。
- 决定性差分证据：v8 有 normal START，ring base 为 `0x6002c000`、end 为 `0x60034000`、size 为 `0x2000`；v9/v10/v11 的对应字段全部为 0。v8 当时因更早的 SDAM/OCP sync_state 阻塞没有走到 CP_INIT，v11 解决这些阻塞后才把该缺陷暴露出来。
- 对 v9 结论的纠正：stock 6.6 `gen8_hwsched_hfi_start` 在 `0x636b8` **无条件**调用 `send_start_msg`（目标 `.text+0x21e04`，符号表确认为 `send_start_msg`），随后才在 `0x636cc` 按 warmboot 条件发送 `RECORD|NOP` START。v9 报告“stock coldboot 从不发送 normal START”是误读；删除 normal START 才是偏离 stock。stock 的 CP_INIT 同样使用 id 131、11 dwords，没有 ABI 或 payload 大小差异。
- v12 的修复只有一处行为变化：在 `gen8_hwsched_hfi_start()` 中、`send_warmboot_start_msg()` 之前恢复 `send_start_msg(adreno_dev)`，并去掉其 `__maybe_unused`。补丁为 `phase2c_v12_fix.patch`，仅修改 `kgsl/adreno_gen8_hwsched_hfi.c`。
- 构建产物 `msm_kgsl.ko`：3398512 字节，SHA256 `7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad`。`.modinfo` 与 v11 逐字节一致，undefined symbols 与 v11 完全一致，没有新依赖。
- 打包结果：normal 187 个模块、capture 188 个模块；相对 v11 仅 `msm_kgsl.ko` 变化，其余 186/187 个模块哈希不变，`modules.load` / `modules.load.recovery` / `modules.dep` / `modules.alias` / `modules.softdep` 逐字节不变。
- 全量离线验证通过：AVB `verify_image` PASS；DTB/fstab/bootconfig 与 stock/v11 一致；standalone 闭包 187/188、merged 闭包 190/191，均为 0 unresolved / 0 CRC mismatch / 0 bad vermagic / 0 undef-without-version / 0 duplicate exports；QEMU 6.18 normal 187 模块 smoke 为 187 PASS、0 FAIL、0 Kernel findings。v11 及更早的 23 个镜像文件哈希全部不变。
- **v12 未连接设备、未刷机、未真机验证。** 目标 QEMU smoke 只证明模块集、依赖、版本与基本加载，不证明 GMU/SPMI/GPU 硬件启动成功。

## 2. v11 真机证据与问题演进

v11 真机日志：`out_phase2_boot/phase2c_v11/dmesg_phase2c_v11_95s.log`。关键行：

```text
[   63.261460][    C1] adreno-gen8-gmu 3d37000.qcom,gmu: GMU CM3 fault interrupt received
[   64.286764][ T1426] adreno-gen8-gmu 3d37000.qcom,gmu: Ack timeout for id:131 sequence=29 ticks=0x4f207e39/0x504ce16b
[   64.910543][ T1426] kgsl kgsl-3d0: GMU snapshot created at pa e9900000++0x3e1bbc
[   64.918065][    C1] adreno-gen8-gmu 3d37000.qcom,gmu: GMU CM3 fault interrupt received
[   65.918780][ T1542] adreno-gen8-gmu 3d37000.qcom,gmu: Ack timeout for id:131 sequence=58 ticks=0x5105d3ce/0x522b02c3
```

对这份 dmesg 的检查：

- `Failed to register SDAM`：0 条；
- `sync_state() pending due to soc:regulator-ocp-notifier`：0 条；
- `ResMgrCalibrateDcvsLvl`：0 条；
- 但 `GMU CM3 fault interrupt received` 和 id 131 的 ACK timeout 持续出现，GPU 启动停在 CP_INIT。

因此 v11 已经越过 v8 的 SDAM/OCP 阻塞，暴露出更靠后的 GMU 固件问题；v12 需要定位并修复的是这个 CP_INIT 阶段问题。

## 3. 根因证据

### 3.1 rawdump 中真正的 GMU snapshot

`rawdump_v11.bin` 中有两个不同的 KGSL 快照，不能混淆：

| rawdump 元数据项 | data_off | 记录的地址 | 内容 |
|---|---:|---:|---|
| `md_UFS_SHOST_0.BIN` | `0x1efcd64` | `0xe9900000` | 第一份 GMU snapshot，长度 `0x3e1bbc` |
| `md_GPU_SNAPSHOT.BIN` | `0x26fcd64` | `0x94c800080` | 97.83s 的 Atomic GPU snapshot，长度 `0x2ffff8` |

v11 dmesg 的 `GMU snapshot created at pa e9900000++0x3e1bbc` 对应 `md_UFS_SHOST_0.BIN` 段开头。该段前 `0x3e1bbc` 字节为有效 KGSL snapshot：magic `0x504d0002`，image length `0x3e1bbc`，OS seconds `0x6b2216d4`，section 流恰在 `0x3e1bbc` 结束。`md_GPU_SNAPSHOT.BIN` 是更晚的 atomic snapshot，不用于第一份故障 HFI/ring 状态分析。

提取结果位于 `out_phase2_boot/phase2c_v12/evidence/gmu_fault_v11/`；脚本为 `out_phase2_boot/phase2c_v12/evidence/extract_gmu_fault_v11.py`。完整字段和 HFI 29 条消息表见 `gmu_cm3_fault_v11_disasm.txt`。

### 3.2 CM3 fault 现场

GMU 固件把 crash state 写入 GMU 地址 `0x10005964`（capture routine 在 runtime `0x12f40`，一次性 flag `0x1000409c = 1`）。故障线程栈帧位于 PSP `0x10005258`：

| 字段 | 值 | 解读 |
|---|---:|---|
| R0 | `0x00000000` | memcpy 目的地址为 0 |
| R1 | `0x00324220` | 源地址的 post-increment 值；源为 `0x324210` |
| R2 | `0xffffffe8` | 两次连减后的剩余长度；原始长度 `0x28` |
| R3 | `0x70970001` | CP_INIT payload word 1 |
| R12 | `0x70c80007` | CP_INIT payload word 3 |
| LR | `0x0000014b` | CP_INIT payload word 4，**不是返回地址** |
| PC | `0x00004206` | faulting instruction |
| xPSR | `0x81000000` | 线程模式 |
| CFSR | `0x00000082` | `MMARVALID` (bit 7) + `DACCVIOL` (bit 1) |
| HFSR | `0x00000000` | 没有 forced HardFault |
| MMFAR | `0x00000000` | 有效 fault 地址为 0 |
| BFAR | `0x00000000` | - |

CFSR `0x82` 说明这是 **MemManage data access violation**，`MMFAR=0` 说明实际访问地址是 0。异常类型不是 BusFault/HardFault。

crash-state block 的 handler context 还记录了 PC/LR `0x484/0x229`、`xPSR=0x80000004`（IPSR=4，MemManage）、MSP/PSP 等；faulting instruction 必须以被压栈的线程帧 PC `0x4206` 为准，handler 的当前 PC/LR 只作原始现场保留。

faulting instruction 位于固件 main image 的 `0x41f8` memcpy 例程：

```text
041f8: push     {r4, lr}
041fa: subs     r2, #0x20
041fc: blo.w    #0x4216
04200: ldm.w    r1!, {r3, r4, ip, lr}
04204: subs     r2, #0x20
04206: stm.w    r0!, {r3, r4, ip, lr}   <-- fault; bytes a0 e8 18 50
```

故障时 `r0=0`；`0x4206` 是这条例程第一次向目的地址写数据。压栈 LR `0x14b` 已经被 `ldm` 从 payload 覆盖，真实返回链来自栈上的保存值：

```text
memcpy return          0x0001196f
ring-copy caller       0x00007173
HFI handler return     0x00006fcd
```

### 3.3 HFI Q0、seq 29 和 HWSCHED ring

第一份 GMU snapshot 的 HFI Q0（H2F command queue）从 HFI 块内 offset `0x350` 开始，write/read index 为 `0x1bc` dwords，恰好解析出 29 条消息，Q0 offset 结束于 `0x6f0`。关键两条：

| seq | Q0 offset | header | id | name | size | type |
|---:|---:|---:|---:|---|---:|---|
| 23 | `0x640` | `0x017c010a` | 10 | START | 1 | `RECORD+NOP`（type 0xc） |
| 29 | `0x6c0` | `0x01d80b83` | 131 | ISSUE_CMD_RAW | 11 | RECORD（type 8） |

seq 29 的 10 个 payload words：

```text
0x70970001 0x08000000 0x70c80007 0x0000014b 0x00000003
0x20000000 0x00000002 0x00125000 0x0001ff80 0x80000000
```

被压栈的 R3、R12、LR 正好等于这个 payload 的 word 1、word 3、word 4，证明当前正在复制的源数据就是 seq 29 的 CP_INIT 报文；dmesg 的 `Ack timeout for id:131 sequence=29` 也与 Q0 seq 29 完全一致。Q0 中不存在 type 0 的 normal `H2F_MSG_START`；唯一的 START 是 seq 23 的 `RECORD|NOP`。

固件 HFI 处理链为：

```text
0x6fc8 dispatcher
  -> 0x7138 HFI payload handler（raw command）
     -> 0x11918 HWSCHED ring copy writer
        -> 0x41f8 memcpy
           -> 0x4206 stm.w r0!, ... 写入 NULL
```

`0x7138` 读取 header `0x01d80b83` 后，把 payload 起点 `0x324210`、对象 `0x3233c0`、长度 `0x28` 传给 `0x11918`。`0x11918` 的 wrap 路径从 ring 对象读取 write pointer 和 end；这两个字段都是 0，因此 `r0` 变成 0，调用 `0x41f8` 时目的地址为 0。栈上 PSP+0x20 保存的 `0x3235e0` 就是 ring 对象加 `0x220`，即 `[0x3233c0+0x220]`，其当前值也是 0。

固件 ring 初始化 helper `0x72ec` 明确会写成 `[obj+0x220]=base`、`[obj+0x224]=end`、`[obj+0x228]=0x2000`、`[obj+0x22c]=write pointer`。v11 中 `0x3233c0` 的所有字段为 0，说明这条初始化路径没有执行。

### 3.4 v8/v9/v10/v11 差分

各版本第一份 GMU snapshot 中的 HWSCHED ring 对象 `0x3233c0`：

| 版本 | Q0 seq 23 header | normal START | ring base | ring end | size | write ptr | obj[0] |
|---|---|---|---:|---:|---:|---:|---:|
| v8 | `0x0170010a`（type 0） | 有 | `0x6002c000` | `0x60034000` | `0x2000` | `0x6002c000` | `0xf` |
| v9 | `0x017c010a`（type c） | 无 | 0 | 0 | 0 | 0 | 0 |
| v10 | `0x017c010a`（type c） | 无 | 0 | 0 | 0 | 0 | 0 |
| v11 | `0x017c010a`（type c） | 无 | 0 | 0 | 0 | 0 | 0 |

v8 与 v11 的 Q0 在 offset `[0x000, 0x640)` 逐字节相同；到 offset `0x640`，v8 是 `0x0170010a`（normal START），v9/v10/v11 是 `0x017c010a`（RECORD_NOP START）。这排除了固件版本、前期消息或 payload 差异，直接指向 v9 删除 normal START 所导致的唯一差异。

v9/v10 没有触发该 fault，是因为它们的 SDAM/OCP sync_state 阻塞尚未解除，系统更早停在 ResMgr 阶段；v11 修复这些阻塞后，HWSCHED ring 未初始化的问题才在 CP_INIT 暴露。

### 3.5 对 v9 结论的纠正：stock 确实发送 normal START

分析对象为 `k90_annibale_dump/modules/vendor_dlkm/msm_kgsl.ko`（stock 6.6），并用 llvm-nm/objdump 核对符号与反汇编。

- `gen8_hwsched_hfi_start` 位于 `0x632b4`；`0x636b8` 处是一条无条件调用 `bl .text+0x21e04`。
- 该 relocation 目标 `0x21e04` 被 llvm-nm 标识为 `send_start_msg`；其 `0x21e3c` 设置消息 id 10（`H2F_MSG_START`），`0x21eb4` 设置 size 1，type 为 0。
- 在调用之后，`0x636cc` 才在 `warmboot_enabled` 条件成立时发送另一条 `RECORD|NOP` START。
- 因此 stock 的 coldboot 顺序是先 normal START、再根据条件发送 record/nop START。v9 报告只看到了 warmboot 分支，遗漏了 `0x636b8` 的无条件调用；其“stock 从不发送 normal START”的结论是错误的。v9 的源码注释也因此错误，v12 一并纠正。
- stock `gen8_hwsched_cp_init` 在 `0x63960` 使用 id 131，提交 44 字节（11 dwords），与 v11 seq 29 的 header `0x01d80b83` 完全匹配。因此 CP_INIT 的 ABI 和 payload 大小没有差异；故障发生在 payload 被解析之前的 ring copy，而不是 id 131 结构体布局。

结论：缺失 normal START 是直接且已证实的根因；恢复它是匹配 stock 的行为修复，不需要修改 CP_INIT payload、HFI 结构体或其它模块。

## 4. v12 改动

源码基线：`out_phase2_boot/phase2c_v12/evidence/baseline/kgsl_adreno_gen8_hwsched_hfi.c.v11`。

改动文件：`kgsl/adreno_gen8_hwsched_hfi.c`。

```c
-static int __maybe_unused send_start_msg(struct adreno_device *adreno_dev)
+static int send_start_msg(struct adreno_device *adreno_dev)

+/*
+ * Stock 6.6 sends the normal H2F_MSG_START here, before the recorded
+ * NOP start. The GMU firmware initializes the HWSCHED queues on this
+ * path; it is required before H2F_MSG_ISSUE_CMD_RAW / CP initialization.
+ * ...
+ */
+ret = send_start_msg(adreno_dev);
+if (ret)
+    goto err;
```

调用位置在 `gen8_hwsched_hfi_start()` 中、`send_warmboot_start_msg()` 之前，恢复 stock 顺序。没有修改其他源码、DTB、GKI Image、CLX/AB、governor 加载顺序或 SDAM 模块。

- 补丁：`phase2c_v12_fix.patch`，36 行，1598 字节，SHA256 `16e5978c79a4a8ff3e118dddef42c1eeab64661d8d0c66731f94d58ffa096f35`。
- 增量补丁基于 v11 源码状态；在干净副本上 `patch -p1` dry-run 并实际应用，结果与构建源码逐字节一致：`PATCH_APPLY=PASS`。证据：`out_phase2_boot/phase2c_v12/evidence/patch_apply_check.txt`。

## 5. 构建结果

实际成功命令（用户指定的 `--host_jvm_args=-Xmx2g`、`--lto=none`、`--jobs=2` 均保留）：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //kgsl:sun_perf_msm_kgsl
```

构建说明：

- 首次命令未包含两个 DDK unsafe-header 配置参数，构建失败在 `//soc-repo:sun_perf/drivers/regulator/debug-regulator`：`fatal error: 'drivers/regulator/internal.h' file not found`。失败日志保留在 `out_phase2_boot/phase2c_v12_build_attempt1_missing_ddk_flags.log`。
- 加入 `--//build/kernel/kleaf:allow_ddk_unsafe_headers` 和 `--//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group` 后成功；这两个参数也是 v9 成功构建该模块时使用的 Kleaf 配置。失败属于 DDK header 暴露问题，不是本次源码改动引起。
- 成功日志：`out_phase2_boot/phase2c_v12_build.log`，`Build completed successfully, 65 total actions`。
- 产物 `msm_kgsl.ko`：3398512 字节，SHA256 `7abd539df3b9c9dd013827cf3b1c79dfcc0bc001d1ef9a05406255a3aa53b9ad`（v11 为 3397552 字节，SHA256 `c04dcfc4f0a624761fdc3949bbe225ad52c2895f6c34f78f30b658fb8b596055`）。
- 编译产物中 `gen8_hwsched_hfi_start` 在 `0x62658` 调用 `0x62db8 <send_start_msg>`，确认源码改动生效。
- `.modinfo` 与 v11 逐字节一致；undefined symbols 与 v11 完全一致；没有新增模块依赖。证据：`out_phase2_boot/phase2c_v12/evidence/modinfo_v12.txt`、`kgsl_v12_call_verify.txt`。

## 6. 打包与离线验证

打包脚本 `out_phase2_boot/scripts/package_phase2c_v12.sh` 以 v11 normal/capture 工作目录为基础，只替换 `msm_kgsl.ko`；日志 `out_phase2_boot/phase2c_v12_package.log` 最后一行 `PHASE2C_V12_PACKAGE=PASS`。

### 6.1 v12 镜像

| 镜像 | 大小 | SHA256 |
|---|---:|---|
| `out_phase2_boot/vendor_boot_618_phase2c_v12_avb.img` | 100663296 | `521689908d6cb3d47ca4a518fcf58b153f71ac956f9e42bd73e609a8cdcd24a0` |
| `out_phase2_boot/vendor_boot_618_phase2c_v12_capture_avb.img` | 100663296 | `3a96c74239a9f7cff43125d0b2738e2a17e38d0f2b5a3d582f8c2b23d051e9f5` |
| `out_phase2_boot/vendor_dlkm_618_v7.img` | 270336 | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`（未修改） |

v11 镜像哈希保持不变：normal `9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a`，capture `329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090`。`prior_images.sha256` 中 23 个历史镜像全部 `OK`。

### 6.2 检查结果

| 检查项 | 结果 |
|---|---|
| AVB `verify_image` normal/capture | PASS（embedded public key、NONE vbmeta、sha256 hash） |
| normal / capture 模块数 | 187 / 188 |
| 相对 v11 的模块变化 | 仅 `msm_kgsl.ko`；其余 186/187 个哈希不变 |
| 关键模块哈希 | sdam `d7607130...`、debugcc `7e42c14f...`、qti-ocp `a86c2289...`、`governor_msm_adreno_tz` `90b89d27...`、`governor_gpubw_mon` `cab48326...` 均不变 |
| `modules.load.recovery`、`modules.dep`、`modules.alias`、`modules.softdep` | 与 v11 逐字节一致 |
| capture `modules.load` | 首行 `k90_boot_dumper.ko`；延迟 `delay_sec=95`；normal 不带该延迟 |
| DTB | v12 normal/capture 均与 stock 逐字节一致 |
| fstab / bootconfig | 与 v11 逐字节一致；bootconfig 7 行，末行 `androidboot.selinux=permissive` |
| standalone 闭包 | 187/188；0 unresolved、0 CRC mismatch、0 bad vermagic、0 undef-without-version、0 duplicate exports |
| merged 闭包 | 190/191；同上全 0 错误 |
| QEMU 6.18 normal smoke | 187 modules PASS、0 FAIL、0 Kernel findings、`VERDICT: PASS` |
| `vendor_dlkm_618_v7.img` | 哈希未变，内容检查与 SELinux xattr 检查 PASS |
| v11 及更早镜像 | `prior_images.sha256` 全部 `OK` |

完整输出：`final_verification_phase2c_v12.txt`（镜像内证据副本：`out_phase2_boot/phase2c_v12/evidence/final_verification_phase2c_v12.txt`），最终标记 `PHASE2C_FINAL_VERIFICATION_V12=PASS`。

说明：

- QEMU smoke 只针对 normal 187 模块集，验证模块加载顺序、vermagic、依赖和基本 init；capture 镜像通过 AVB、解包、模块集、manifest、dumper 延迟及 bootconfig 检查，但没有单独做 QEMU smoke。
- v11 的 SDAM 目标 QEMU 合成 DT 回归**没有在 v12 重跑**。本次只验证 `nvmem_qcom-spmi-sdam.ko` 哈希仍为 `d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817`，并保留 v11 的 `final_rerun.log`、`QEMU_SDAM_SYNTHETIC_REGRESSION=PASS` 证据；不应把该结果表述为 v12 重跑结果。

## 7. 限制与真机验收点

1. **v12 尚未真机验证。** 本阶段没有连接设备，也没有进行任何 `adb`/`fastboot`/刷机操作。
2. QEMU 6.18 smoke 只覆盖模块加载与基本依赖，不模拟 GMU 固件、HWSCHED ring、CP_INIT 或 SPMI/GPU 硬件；不能据此宣称 GPU 启动成功。
3. v11 的 SDAM 目标回归未在 v12 重跑，仅确认相关模块哈希未变并保留 v11 证据。
4. 真机验收建议重点检查：
   - GMU 不再出现 `GMU CM3 fault interrupt received`，特别是 v11 在 63.26s 附近的首次 fault；
   - id 131 CP_INIT 得到 ACK，不再出现 id 131 的持续 ACK timeout（v11 首次为 sequence=29）；
   - 下一份 HFI/GMU snapshot 的 Q0 中出现 id 10、type 0 的 normal `H2F_MSG_START`，并且 HWSCHED ring base/end 不再为 0；
   - 注意：恢复 normal START 后后续消息序号可能整体顺延（例如 CP_INIT 可能从 sequence 29 变为 30，具体以现场为准），不要用固定序号作为唯一验收条件；
   - 若 CP_INIT 已 ACK，继续检查 GMU/GX 是否继续启动；如果出现新的 CM3 fault 或其它 GMU 错误，需要新的 dmesg/rawdump 再迭代。
5. 可回退路径：v11 的 normal/capture 镜像及其哈希均保留，且未被 v12 打包覆盖；如 v12 真机异常，可直接使用 v11 镜像或恢复 v11 源码状态。
6. 本轮没有修改 v11 的其它行为（SDAM、debugcc、qti-ocp-notifier、AB、GX vote、governor）。若真机仍失败，应基于新现场定位，不要继续假设 normal START 的修复已经覆盖全部问题。

## 8. 交付物

- 报告：`/home/kokomi/projects/k90kernel/PHASE2C_V12_REPORT.md`（证据副本 `out_phase2_boot/phase2c_v12/evidence/PHASE2C_V12_REPORT.md`）
- 源码补丁：`/home/kokomi/projects/k90kernel/phase2c_v12_fix.patch`（证据副本同上目录）
- GMU CM3 fault 与固件反汇编证据：`/home/kokomi/projects/k90kernel/gmu_cm3_fault_v11_disasm.txt`（证据副本同上目录）
- 全量验证输出：`/home/kokomi/projects/k90kernel/final_verification_phase2c_v12.txt`（证据副本同上目录）
- normal 镜像：`/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v12_avb.img`
- capture 镜像：`/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v12_capture_avb.img`
- 证据目录：`/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v12/evidence/`
- 打包脚本：`/home/kokomi/projects/k90kernel/out_phase2_boot/scripts/package_phase2c_v12.sh`
- 验证脚本：`/home/kokomi/projects/k90kernel/out_phase2_boot/scripts/final_verification_phase2c_v12.sh`
- GMU 现场提取：`out_phase2_boot/phase2c_v12/evidence/gmu_fault_v11/`（含 `gmu_fault_summary.json`、`gmu_snapshot_v11.bin`、`gmu_hfi_v11.bin`、`hfi_q0_v11.bin`、`gmu_log_v11.bin`、`cm3_context_v11.bin` 等）与 `extract_gmu_fault_v11.py`
- v11 源码基线：`out_phase2_boot/phase2c_v12/evidence/baseline/kgsl_adreno_gen8_hwsched_hfi.c.v11`
- 历史镜像清单：`out_phase2_boot/phase2c_v12/evidence/prior_images.sha256`
- v11 真机原始数据：`out_phase2_boot/phase2c_v11/rawdump_v11.bin`、`out_phase2_boot/phase2c_v11/dmesg_phase2c_v11_95s.log`、`out_phase2_boot/phase2c_v11/v11_live_logcat.log`

## 9. 复现命令

```bash
# 1) 构建 v12 msm_kgsl（保留用户参数，并带 DDK unsafe-header 配置）
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //kgsl:sun_perf_msm_kgsl

# 2) 打包 v12 normal/capture（不覆盖 v11 及更早镜像）
cd /home/kokomi/projects/k90kernel
bash out_phase2_boot/scripts/package_phase2c_v12.sh

# 3) 全量离线验证（含闭包、AVB、QEMU 187 smoke；不含真机测试）
bash out_phase2_boot/scripts/final_verification_phase2c_v12.sh

# 4) 在 v11 干净源码树上检查补丁（从源码根执行）
cd /home/kokomi/kernel_work/android17-6.18
patch -p1 --dry-run < /home/kokomi/projects/k90kernel/phase2c_v12_fix.patch
```
