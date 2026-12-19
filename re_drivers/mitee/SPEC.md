# MiTEE（mitee_dlkm.ko）逆向技术规格书（草稿 v0.1）

> 目标设备：Redmi K90 / annibale（SM8750，Android 17，目标内核 Linux 6.18）
> 分析基线：Linux 6.6.57-android15-8-4k；模块 `mitee_dlkm.ko`（217,888 字节，SHA256 `4fabeb3e88bb5abd272ffccbe22bc8f6ab8acb6f7535ab415617fc3f74d3b564`，与 ROM 中 vendor_dlkm 提取件一致）
> 目标：在 `re_drivers/mitee/src/` 中等价重写本模块的全部对外行为。
> 文档状态：初版（已固化 TEE UAPI、Gunyah/msgq 协议、worker、memlog、TUI 与 6.18 移植点；个别未核对细节均带 UNVERIFIED 标记并汇总于 §10）。

## 0. 范围、证据与地址约定

### 0.1 证据文件（均位于 `re_drivers/mitee/`）

| 路径 | 内容 |
|---|---|
| `orig/mitee_dlkm.ko` | 原始模块（ET_REL，aarch64，带 BTI/PAC） |
| `decompiled/mitee_dlkm.decomp.c` | Ghidra 12.x 伪代码，共 10,350 行；函数头 `/* ==== FUNC name @ 0010xxxx size= */` |
| `decompiled/mitee_dlkm.disasm.txt` | 带重定位的完整反汇编（指令地址为 .text 偏移） |
| `meta/mitee_dlkm.functions.txt` | 182 个 FUNC（`.text 偏移 大小 LOCAL/GLOBAL 名称`） |
| `meta/mitee_dlkm.symbols.txt` 等 | 符号、对象、未定义符号、字符串、重定位、modinfo |
| `../k90_annibale_dump/info/fdt.dts` | 设备树（`mitee`、`mitee-oemvm`、`shm@fc000000` 节点） |
| `kernel/`（项目内） | 6.6.57 参考树：tee、optee、gunyah、secure_buffer、qcom_scm、minidump 头文件 |
| `/home/kokomi/kernel_work/android17-6.18/{common,soc-repo}` | 6.18 目标树（tee 新 API、gunyah、minidump 等） |

### 0.2 地址换算（已用 readelf 节表验证）

Ghidra 导出基址为 **0x100200（等于 ELF 文件偏移）**，并非任务提示里的 0x100000。各节换算：

| 节 | ELF 节文件偏移 / 大小 | Ghidra 基址 | 换算 |
|---|---|---|---|
| `.text` | 0x3f64 / 0xcea8 | 0x104164 | `.text 偏移 = Ghidra − 0x104164`（与 `meta/*.functions.txt` 的地址列一致） |
| `.rodata` | 0xf00 / 0x3064 | 0x101100 | `rodata 相对偏移 = Ghidra − 0x101100`；本文 ops 表地址写作 `rodata+0xNNNN` |
| `.data` | 0x828 / 0x6d1 | 0x100a28 | `data 相对偏移 = Ghidra − 0x100a28` |
| `.bss` | NOBITS / 0x240 | 0x1007e8 | `bss 相对偏移 = Ghidra − 0x1007e8` |

验证示例：`optee_do_call_with_arg` 在 `functions.txt` 为 0x1a60，Ghidra 头地址 0x105bc4，0x105bc4−0x104164=0x1a60。所有反汇编指令地址（如 `10d248`）为 **.text 偏移**。

### 0.3 可信度约定

- 每项结论给出证据类型：`[C]` 伪代码，`[A]` 反汇编，`[R]` 重定位/符号/节表，`[H]` 6.6 或 6.18 内核头文件，`[D]` 设备树，`[U]` 用户态/固件推断。
- 任何无法 100% 证实的常量/位域/偏移/消息语义都写成 `UNVERIFIED [Uxx]`，并在 §10 集中列出；原厂缺陷也一并标注。
- “固件侧语义”（MiTEE VM 如何解释某命令、某回调）不可从本模块证实，一律 UNVERIFIED，即使 Linux 这一侧的打包代码已完全确认。
- 文中的“超时/时序”只有在 jiffies 常量已知时才能换算；`HZ` 未出现在模块内，相关项标 UNVERIFIED。

---

## 1. 总体架构与数据流

### 1.1 模块定位

`mitee_dlkm.ko` 不是内核通用 OP-TEE 驱动，而是小米 MiTEE 方案的 **整套私有 TEE 驱动**：

1. **自带一整套旧版 TEE 子系统（tee_core）**：`struct tee_device`、`struct tee_context`、`struct tee_shm`、gen_pool 共享内存池、`/dev/tee0` 与 `/dev/teepriv0` 的 UAPI 全部由本模块重新实现且全部为 LOCAL 符号，**不复用内核 6.6 已改版后的 `drivers/tee/`**。
2. **执行模型是异步消息队列**：`TEE_IOC_OPEN_SESSION/INVOKE/CLOSE_SESSION` 不直接 `SMC` 进 TEE，而是把 `optee_msg_arg` 放入 3 页（0x3000）共享队列，由模块内 kthread（`mitee_worker/0`）经 Gunyah msgq 与运行在 **OEM VM（peer-name=4）** 的 MiTEE 服务交互。
3. **控制面走 Gunyah**：`mitee_ipc` platform 驱动（匹配 `xiaomi,mitee-hlos-ipc`）初始化 `gh_msgq`（label=5）、注册 RM notifier、与 MiTEE 服务完成握手（vm_state 1→2→3）。
4. **额外暴露三类用户接口**：
   - TEE UAPI：`/dev/tee0`、`/dev/teepriv0`；
   - 日志/密钥：`/proc/mitee_log`、`/proc/mitee_log_key`（0444）；
   - TUI：`/dev/mitee-tui`、`/dev/mitee-tui-supp`（两节点 `tui_fops`），依赖 DT `tui-supported`。
5. **导出 3 个 GPL 符号**给外部（如其他小米模块）用于 SMC notify 通道：`mitee_smc_notify_connect/data/signal`。

### 1.2 角色模块图

```
                 用户态 (vendor tee-supplicant / TUI HAL / xiaomi HAL)
   ┌──────────────┬──────────────────────────┬──────────────────────────┐
   │ /dev/tee0    │ /dev/teepriv0            │ /dev/mitee-tui           │
   │ TEE_IOC_*    │ TEE_IOC_SUPPL_*          │ 0x7401..0x7408           │
   ▼              ▼                          ▼
┌─────────────────────────────────────────────────────────────────────┐
│ 模块 mitee_dlkm（自带 tee_core 副本 + optee 逻辑）                   │
│  tee_ioctl ─┬─ optee_open_session/invoke/close → optee_do_call_with_arg│
│             ├─ optee_supp_*（单例 supp ctx，teedev==optee->supp_dev）  │
│             └─ tee_shm_alloc/register + gen_pool 池（共享区 2MB 起）   │
│  worker(kthread) ── task list/idr ── 3 页共享队列(0x3000)             │
│  TUI ioctl ── send_cmd_to_user ── rpc 回调(0x5a)                      │
│  memlog /proc + atomic notifier（worker 每轮通知）                     │
└──────────────┬──────────────────────────────────────────────────────┘
               │ com_ops（mitee_msgq_com_ops）
               ▼
┌─────────────────────────────────────────────────────────────────────┐
│ mitee_ipc platform 驱动（probe 于 xiaomi,mitee-hlos-ipc）             │
│  gh_msgq_register(5) + gh_rm notifier + kthread(msgq_recv)           │
│  静态共享内存 4MB（DT shm@fc000000）→ 前 2MB tee_shm 池，后 2MB memlog │
└──────────────┬──────────────────────────────────────────────────────┘
               │ Gunyah msgq (label 5) / RM notifier / SCM hyp_assign
               ▼
   MiTEE 服务（OEM VM，vmid 由 DT peer-name=4 解析；闭源，不在本任务范围）
```

### 1.3 对外节点与接口清单

| 接口 | 类型 | 创建者 | 访问方式 | 备注 |
|---|---|---|---|---|
| `/dev/tee0` | char | `tee_device_alloc(&optee_clnt_desc)` → `tee0` | `tee_fops`（`tee_ioctl`） | TEE 客户端，`gen_caps=5` |
| `/dev/teepriv0` | char | `tee_device_alloc(&optee_supp_desc)` → `teepriv0` | 同一 `tee_fops` | supplicant；单例 context |
| `/dev/mitee-tui` | char | `mitee_tui_init` 第一个 chrdev | `tui_fops` | `tui-supported` 时创建 |
| `/dev/mitee-tui-supp` | char | `mitee_tui_init` 第二个 chrdev | 同一 `tui_fops` | 与上一节点共用 `fileopened` 计数 |
| `/proc/mitee_log` | proc 0444 | `mitee_memlog_probe` | `mitee_memlog_fops` | 读共享区日志环 |
| `/proc/mitee_log_key` | proc 0444 | 同上 | `mitee_memlog_key_fops` | 返回固定 0x159 字节 key 区 |
| `/sys/class/tee/*` 等 | sysfs | `tee_core` 自带 | class/bus 属性 | 见 §4.1 |
| SMC notify API（导出） | 函数 | 模块导出 | `mitee_smc_notify_{connect,data,signal}` | GPL-only，见 §6.6 |

### 1.4 关键结论（供实现/评审直接引用）

1. `tee_ioctl` 只接受 9 个旧式命令：VERSION、SHM_ALLOC、OPEN_SESSION、INVOKE、CANCEL、CLOSE_SESSION、SUPPL_RECV、SUPPL_SEND、SHM_REGISTER；**没有** `TEE_IOC_SHM_REGISTER_FD`，也**没有** 6.18 的 UBUF/OBJREF 参数属性（attr>7 一律拒绝）。
2. `TEE_IOC_SHM_ALLOC` 有小米私有后门：`flags` 低 32 位等于 ASCII `"mem"`(0x6d656d) 时走 `vmalloc` + 注册（0x142）+ 逐页映射；否则走 gen_pool 池（私有三段：首 0x1000/8B 粒度，其余 4KB 粒度）。
3. 模块内所有 TEE 调用最终经 `optee_do_call_with_arg()`（`optee_msg_arg` 最大 0xec 字节 → 最多 **6** 个参数）→ 任务队列 → worker → msgq/msgq 主机侧 ring → MiTEE VM。**请求完成依赖 worker 线程与 MiTEE 响应。**
4. 固件交互命令：业务 `optee_rpc_cmd`（标准 3/4/5/6/7/8..0x13 与小米 0x14/0x15/0x5a）；worker 通过 `mitee_msgq_round_trip_call` 的 cmd `0x80000000`/`0x80000002` 轮询异步结果；`0xd` 用于 SMC notify 通道；`0xa`/`0xb`/`0xc` 分别用于取共享池、取 memlog 区、上报消息队列地址。
5. 迁移到 6.18 时不能直接套用 in-tree optee 的 SMC 路径：需要保留/替换 6.18 的 `tee_core` UAPI 语义并新增 msgq 异步后端、MiTEE RPC（0x14/0x15/0x5a）、TUI 与 memlog。
6. 原厂存在多处生命周期缺陷（§2.6、§7.6、§8.6、§10），重写时不应照搬：特别是 `cleanup_module` 在 `kthread_stop()` 前释放任务队列/optee、`tee_shm_pool_free()` 先于未完成请求、memlog 从不 remove，以及 msgq remove 不注销 gh_msgq/notifier/kthread。

---

*（§2 起为详细规格；所有未确认处均带 UNVERIFIED 编号，并集中汇总于 §10。）*
## 2. 模块元信息、设备树与生命周期

### 2.1 模块元信息（`meta/mitee_dlkm.modinfo.txt`）

| 项 | 值 |
|---|---|
| 模块名 | `mitee_dlkm` |
| 文件大小 | 217,888 字节 |
| vermagic | `6.6.57-android15-8-4k SMP preempt mod_unload modversions aarch64` |
| depends | `minidump,gh_rm_drv,secure_buffer,gh_msgq,qcom-scm` |
| modinfo | `author=Linaro; description=OP-TEE driver; version=1.0; license=GPL v2; alias=platform:optee; author=XiaoMi Limited; description=MITEE TUI; built_with=DDK; srcversion=C45EA5B4A83C016538F3766` |
| 入口/出口 | `init_module`（.text+0x11a4，Ghidra 0x105308，1988 B）/ `cleanup_module`（.text+0x196c，Ghidra 0x105ad0，240 B） |
| GPL 导出 | 仅 3 个：`mitee_smc_notify_connect`、`mitee_smc_notify_data`、`mitee_smc_notify_signal`（`__ksymtab_gpl`=0x24=3×12；`__ksymtab_strings`=0x48=3×24）；`data` 在模块内无调用者 |
| 未定义符号 | 187 个（`readelf -s` 统计），全部为内核/同系列模块公开 API，无 `mca_*`、无 `optee_*` 外部符号 |
| 编译特征 | CLANG/LLVM + kCFI（反编译中大量 `SoftwareBreakpoint` 类型哈希检查）、PAC（`paciasp/autiasp`） |

### 2.2 设备树（`k90_annibale_dump/info/fdt.dts`）

| 节点 | 属性/值 | 驱动的使用点 |
|---|---|---|
| `mitee` | `compatible = "xiaomi,mitee"`; `binding-core = <4 5 6>`; `tui-supported`（存在）; phandle 0x74c | `init_module`：`of_find_compatible_node`，缺节点 → -ENODEV；`binding-core` → optee+0x1d0 cpumask（缺省用 `cpu_online_mask`）；`tui-supported` → optee+0x300（bool） |
| `mitee-oemvm` | `compatible = "xiaomi,mitee-hlos-ipc"`; `xiaomi,master`; `gunyah-shm-label = <3>`; `peer-name = <4>`; `shared-buffer = <&shm>` | 匹配 `mitee_msgq_driver`：label→qdev+0x84；`master` 必须存在（否则 -EINVAL）；`peer-name` 经 `ghd_rm_get_vmid` 解析为 peer vmid（4=OEM 枚举上下文，见 §6.1）；`shared-buffer` → resource start/end（qdev+8/+0x10，每处 +0x68/+0x70） |
| `shm@fc000000` | `no-map`; `reg = <0 0xfc000000 0 0x400000>`; `gunyah-label = <3>`; phandle 0x6a3 | 4 MB 静态共享内存（pa 0xfc000000） |

注意：`gunyah-shm-label=3`（DT）用于 `ghd_rm_mem_share()` 的 `label` 参数；`gh_msgq_register(5)` 里的 `5` 是 **同时写死的常量**，两者不是同一个 label（UNVERIFIED [U12]，见 §10）。

### 2.3 对外依赖（按用途）

| 类别 | 符号（节选） | 用途 |
|---|---|---|
| TEE/OP-TEE 内核 API | `depends` 里的 `minidump,gh_rm_drv,secure_buffer,gh_msgq,qcom-scm`；无 in-tree `tee`/`optee` 依赖（模块自带 tee_core/optee） | 自实现 `/dev/tee*`、`tee_shm`、`tee_context` 等 |
| 内存/页 | `alloc_pages_exact`, `free_pages_exact`, `__alloc_pages`, `__free_pages`, `vmalloc`, `vfree`, `vmalloc_user`, `kvmalloc_node`, `gen_pool_*`, `remap_pfn_range`, `remap_vmalloc_range`, `pin_user_pages_fast`, `unpin_user_pages`, `get_page`/`__folio_put`（内联/THUNK） | 共享池、shm、DMA 回退、队列 |
| 字符设备/class | `class_create/destroy`, `alloc_chrdev_region`, `cdev_init/add/del`, `cdev_device_add/del`, `device_create/destroy/unregister`, `class_find_device`, `dev_set_name`, `platform_device_alloc/add/del`, `platform_driver_register/unregister` | `/dev/tee*`、`/dev/mitee-tui*`、memlog pdev、msgq platform driver |
| 同步 | `__mutex_init`, `down/up`（semaphore）, `down_read/write`, `wait_for_completion(_interruptible/_timeout)`, `complete(_all)`, `wait_queue`/`swait` 系列，`rhashtable_*` | task/supp/TUI/msgq |
| Gunyah/SCM | `gh_msgq_register/send/recv`, `gh_rm_register_notifier`, `ghd_rm_get_vmid`, `ghd_rm_mem_share/lend/reclaim`, `hyp_assign_table`, `qcom_scm_assign_mem` | 见 §6 |
| minidump | `msm_minidump_add_region` | memlog probe |
| 日志/用户态 | `proc_create_data`, `proc_remove`, `memremap/memunmap`, `atomic_notifier_chain_*`, `nonseekable_open`, `copy_to_user/from_user`, `anon_inode_getfd`, `poll_wait`, `ktime_get_real_ts64` | memlog、TUI |
| PMU/bench | `on_each_cpu_cond_mask`, `pmuserenr_el0/pmcr_el0/pmcntenset_el0/pmccntr_el0`（内联 SysReg） | §6.7 |
| I2C | `i2c_get_adapter`, `i2c_transfer`, `i2c_put_adapter` | RPC 0x15（`I2C_TRANSFER`） |
| 其他 | `crypto_alloc_shash` 等（SHA-1，UUIDv5）、`d_path`（open_session 鉴权）、`gpio_to_desc/gpiod_*`（TUI dead code）、`of_*` | §4.4、§8.7 |

### 2.4 全局对象（Ghidra/符号表核对）

基础地址：`.bss`=0x1007e8、`.data`=0x100a28、`.rodata`=0x101100、`.text`=0x104164。

| Ghidra 地址 | 节+偏移 | 大小 | 名称/角色 |
|---|---|---|---|
| 0x1007e8 | .bss+0x000 | 8 | `optee_bench_ts_global`（bench 共享缓冲基址；cmd 0x14 down_write 下读写） |
| 0x1007f0 | .bss+0x008 | 8 | `optee_svc`（全局 `struct optee *`；init 中赋值；`get_optee_drv_state()` 返回它；cleanup 直接解引用未判空） |
| 0x1007f8 | .bss+0x010 | 48 | `tee_mutex`（`__mutex_init` 的 lockdep key 对象，非运行时锁） |
| 0x100828 | .bss+0x040 | 1 | `read_b_buf`（memlog 读环选择：0=log、1=key；全局跨 fd） |
| 0x100838 | .bss+0x050 | 8 | `g_msgq_dev`（`struct mitee_msgq_dev *`） |
| 0x100850 | .bss+0x068 | 8 | `tee_class`（`tee` class） |
| 0x100858 | .bss+0x070 | 4 | `tee_devt`（chrdev 基址） |
| 0x100870 | .bss+0x088 | 4 | `g_user_cmd.0`（TUI 当前下发命令） |
| 0x100874 | .bss+0x08c | 4 | `fileopened`（TUI 打开计数） |
| 0x100878 | .bss+0x090 | 4 | `tuisvc_event_active`（poll 事件标志） |
| 0x100880 | .bss+0x098 | 40 | `g_user_rsp`（10×u32 响应缓冲区） |
| 0x1008a8 | .bss+0x0c0 | 8 | `tui_font.0`（当前字体总长） |
| 0x1008b0 | .bss+0x0c8 | 8 | `tui_font.1`（当前字体 shm 内核 VA） |
| 0x1008b8 | .bss+0x0d0 | 8 | `tui_font.2`（当前字体 shm 对象指针） |
| 0x1008c8 | .bss+0x0e0 | 136 | `tui_cdev`（第一个 cdev） |
| 0x100950 | .bss+0x168 | 136 | `tui_supp_cdev`（第二个 cdev） |
| 0x1009d8 | .bss+0x1f0 | 4 | `token`（TUI SMC notify token） |
| 0x1009e0 | .bss+0x1f8 | 24 | `tuiIdr`（TUI shm idr） |
| 0x1009f8 | .bss+0x210 | 48 | `tuiMutex`（TUI 互斥/锁） |
| 0x100a68 | .data+0x040 | 248 | `mitee_msgq_driver`（`struct platform_driver`，probe=0x5e24，remove=0x6198，name `mitee_ipc`） |
| 0x100b70 | .data+0x148 | 200 | `tee_bus_type`（bus `tee`） |
| 0x100c80 | .data+0x258 | 32 | `user_comp`（TUI `struct completion`） |
| 0x100ca0 | .data+0x278 | 176 | `tui_driver`（静态 device_driver，**从未注册**，仅被赋给 tui_dev.driver） |
| 0x100d50 | .data+0x328 | 936 | `tui_dev`（静态 `struct device`，仅用于日志/属性，非真实设备） |
| — | .bss | — | `dev_tlc_tui`、`dev_tui_supp`（两个 dev_t 全局），`optee_bench_ts_rwsem`（.data） |

### 2.5 rodata 中的关键虚表

| 符号 | rodata 偏移 | 大小 | 内容/说明 |
|---|---|---|---|
| `optee_param_ops` | 0x27c0 | 24 | {do_call_with_arg=+0x1a60, to_msg_param=+0x1b70, from_msg_param=+0x1d24} |
| `optee_clnt_desc` | 0x27d8 | 32 | {name="tee", ops=&optee_clnt_ops, owner=__this_module, flags=0} |
| `optee_supp_desc` | 0x27f8 | 32 | {name="tee", ops=&optee_supp_ops, owner=__this_module, flags=1(PRIVILEGED)} |
| `optee_clnt_ops` | 0x2818 | 88 | get_version/open/release/open_session/close_session/invoke_func/cancel_req/supp_recv/supp_send/shm_register/shm_unregister（11 项） |
| `optee_supp_ops` | 0x2870 | 88 | 同上顺序（supp 侧各回调） |
| `mitee_memlog_fops` | 0x28d8 | 96 | `struct proc_ops`：open/read/poll/release |
| `mitee_memlog_key_fops` | 0x2938 | 96 | `struct proc_ops`：open/read/poll/release |
| `mitee_msgq_com_ops` | 0x29a0 | 80 | 10 项（见下） |
| `shm_rhash_params` | 0x29f0 | 40 | rhashtable 参数（key_len=8, obj_size? 等原始字节见 `objdump`；仅用于 shm 句柄表） |
| `tee_fops` | 0x2be8 | 264 | `file_operations`：unlocked_ioctl/compat_ioctl/open/release 等（见 §4.2） |
| `tee_shm_fops` | 0x2d18 | 264 | mmap/release 等（§4.10） |
| `pool_ops_generic` | 0x2e20 | 24 | {alloc, free, destroy_poolmgr} |
| `tui_fops` | 0x2e48 | 264 | poll/unlocked_ioctl/compat_ioctl/open/release（§4.2、§8） |
| `tui_shm_fops` | 0x2f50 | 264 | mmap/release（§8.3） |

`mitee_msgq_com_ops`（80 B，10 个 qword；`com_ops[0]=1` 语义 UNVERIFIED [U01b]）：

| 偏移 | 内容 |
|---|---|
| +0x00 | 常量 1（疑似版本/能力位；UNVERIFIED [U01b]） |
| +0x08 | `mitee_msgq_driver_init`（.text+0x5840）：`__platform_driver_register(&mitee_msgq_driver, THIS_MODULE)` |
| +0x10 | `mitee_msgq_driver_deinit`（.text+0x5870）：`platform_driver_unregister(&mitee_msgq_driver)` |
| +0x18 | `mitee_msgq_get_vm_state`（.text+0x5898）：读取 `g_msgq_dev->vm_state`（qdev+0xf0） |
| +0x20 | `mitee_msgq_round_trip_call`（.text+0x58ac） |
| +0x28 | `mitee_msgq_from_msg_param`（.text+0x4594） |
| +0x30 | `mitee_msgq_to_msg_param`（.text+0x4678） |
| +0x38 | `mitee_msgq_shm_register`（.text+0x46d8） |
| +0x40 | `mitee_msgq_shm_unregister`（.text+0x4eac） |
| +0x48 | `mitee_msgq_shm_unregister_supp`（.text+0x5488） |

### 2.6 init_module / cleanup_module 顺序与缺陷

`init_module`（.text+0x11a4，Ghidra 0x105308）：

| # | 动作 | 证据/失败处理 |
|---|---|---|
| 1 | `mitee_tee_init()`：`class_create("tee")`、`alloc_chrdev_region(0, 0x20, "tee")`、`bus_register(&tee_bus_type)` | 失败 → 返回负值；release/unregister 已回滚 |
| 2 | `kmalloc(0x308, GFP_KERNEL|__GFP_ZERO)` 分配 optee | 失败 -ENOMEM |
| 3 | `of_find_compatible_node(NULL,NULL,"xiaomi,mitee")` | 缺节点/解析失败返回 -ENODEV（0xffffffed） |
| 4 | 解析 `binding-core`（u32 数组）→ optee+0x1d0 位图；`of_property_count_elems_of_size` >0 时 `__kmalloc(n*4, GFP_KERNEL|__GFP_ZERO)`；非法 CPU 号忽略；失败/无属性 → 使用 `cpu_online_mask` | 属性读失败打印 `read dts failed` 并通过 `goto LAB_00105648` 走错误路径 |
| 5 | optee+0x18=`&mitee_msgq_com_ops`；optee+0x300=`of_find_property("tui-supported") != NULL` | 无 |
| 6 | 调用 `com_ops->init()`（注册 `mitee_msgq_driver`，随后 probe `xiaomi,mitee-hlos-ipc` 平台设备） | 非 0 → 错误 |
| 7 | `com_ops->round_trip({10,0,0,0,0})` → 期望 `{pa, 0x200000, 1}`；检查返回值==0 且 args[2]==1；`start=round_up(pa,0x1000)`，`size=round_down(pa+size)-start`；size<0x2000 → 错误；`memremap(start,size,MEMREMAP_WB=1)` | 其中“args[2]==1 表示 normal cached”语义 UNVERIFIED [U13] |
| 8 | 建两个 gen_pool 管理器：private mgr（va=base, pa=start, size=0x1000, min_alloc_order=3 → 8 B）、dma_buf mgr（va=base+0x1000, pa=start+0x1000, size-0x1000, order=0xc → 4 KB）；`tee_shm_pool_mgr_alloc_res_mem` ×2 + `tee_shm_pool_alloc` | 失败逐级 destroy + memunmap；成功 optee+0x20=base |
| 9 | optee+0x10=`&optee_param_ops`；optee+0x178=4（`sec_caps`，含义 [U01]） | |
| 10 | `tee_device_alloc(&optee_clnt_desc, 0, pool, optee)` → optee+0x08；`tee_device_alloc(&optee_supp_desc, 0, pool, optee)` → optee+0x00；`tee_device_register(clnt)` 后 `tee_device_register(supp)` | 失败 → unregister 另一设备、释放 pool、memunmap、com_ops->deinit、kfree(optee) |
| 11 | `call_queue.mutex`（+0x28）初始化、+0x58 list 自指、`optee_wait_queue_init(+0x68)`、`mitee_rpc_callback_queue_init(+0xa8)`、`optee_supp_init(+0xe8)`、`optee_svc=optee`、+0x2a8=0 | |
| 12 | `platform_device_alloc("mitee_memlog",0)` → optee+0x1c8；`platform_device_add(pdev)`；**直接调用** `mitee_memlog_probe(pdev)` | `platform_device_add` 返回值未检查 |
| 13 | 信号量/链表（+0x2c0=1, +0x2c8 自指） | |
| 14 | `mitee_msg_queue_init(optee+0x1d8)`：`alloc_pages_exact(0x3000, GFP_KERNEL|__GFP_ZERO)`；PA 通过 `_memstart_addr`（`virt_to_phys` 等价计算，Gh性：`uVar1 >> 0x26` 检查后选 `_memstart_addr + va` 或 `va - _kimage_voffset`）；+0x1d8=pa，+0x1e0=0x100000003000，+0x1e8/+0x228 mutex，+0x218/+0x220/+0x258/+0x260 指向环形头/数据（pa 偏移 0x800/0x2000/0x0/0x1000），头 +0x10=0x10（16 槽） | 分配失败 -ENOMEM；环形布局见 §5.4 [U10] |
| 15 | `mitee_msg_queue_register()`：`round_trip({0xc, queue.pa, 0x3000, 0, 0})` | 失败 → deinit 并回滚 |
| 16 | `mitee_task_list_init(optee+0x268)`；`init_waitqueue_head(optee+0x2e0)`；`kthread_create_on_node(mitee_worker, optee, NUMA_NO_NODE, "mitee_worker/%d", 0)`；`set_user_nice(-20)`；`wake_up_process`；`on_each_cpu_cond_mask(optee_pmu_setup, NULL, true, &cpu_online_mask)`（对所有在线 CPU 开 PMU）；若 `tui-supported` 则 `mitee_tui_init()`（失败仅打印） | 线程创建失败 → 打印 + `idr_destroy(optee+0x298)` 回滚 |
| 17 | 成功返回 0 | |

`cleanup_module`（.text+0x196c，Ghidra 0x105ad0）：

| # | 动作 | 说明/缺陷 |
|---|---|---|
| 1 | 若 optee+0x300 → `mitee_tui_exit()` | 见 §8.2（不销毁 device/class） |
| 2 | `tee_device_unregister(optee->supp_dev)`；`tee_device_unregister(optee->clnt_dev)` | supp 先关（释放 supp 单例 ctx） |
| 3 | `tee_shm_pool_free(optee+0x20)` | **在 worker 仍运行、任务未清空时释放池**（潜在 UAF） |
| 4 | `idr_destroy(optee+0x138)`（supp idr） | |
| 5 | `com_ops->deinit()` → `platform_driver_unregister(&mitee_msgq_driver)` → 触发 `mitee_msgq_remove` | remove 才销毁 rhashtable、reclaim 共享内存；**不注销 gh_msgq、不注销 RM notifier、不停 recv kthread、不释放 ring/fastcall（有 shared-buffer 时）** |
| 6 | `mitee_msg_queue_deinit(optee+0x1d8)` → `free_pages_exact(pa, 0x3000)` | 在 `kthread_stop` 之前释放队列 |
| 7 | `idr_destroy(optee+0x298)`（task idr） | |
| 8 | `kthread_stop(optee+0x2f8)` | worker 在步骤 6 之后仍可能访问已释放队列/optee |
| 9 | `kfree(optee)` | memlog 的 platform_device、proc 节点、notifier、minidump region 全部泄漏；未 `platform_device_put` |
| 10 | `on_each_cpu_cond_mask(optee_pmu_disable, NULL, true, &cpu_online_mask)` | optee 已释放（函数只用全局/CPU 状态） |

补充缺陷：
- `cleanup_module` 未调用 `mitee_memlog_remove()`，导致 `/proc/mitee_log*` 在模块卸载后仍保留并解引用已释放 `dev`（典型 UAF）；`init_module` 的 memlog pdev 也从不 `platform_device_put`。
- `cleanup_module` 未将 `g_msgq_dev` 清空；在 `com_ops->deinit()` 触发 remove 后 `g_msgq_dev` 指向由 devres 释放的 qdev，若 worker 仍在运行或并发 ioctl 则会 UAF。
- init 中 `com_ops->round_trip(10)` 返回失败时（`iVar5 != 0`），原厂把 `plVar13=0, uVar14=0, puVar7[0x2e]=0` 后**继续**执行 tee_device_alloc（pool 形参为 NULL），而非直接失败返回；标注为原厂错误处理缺陷（是否必然触发未验证，[U02c]）。
- `mitee_msgq_probe` 的 ring/fastcall 分配先于 DT 解析，且任何中途失败均直接返回，不释放已分配 ring/fastcall（失败路径内存泄漏，已从反汇编确认）。
- `mitee_msgq_probe` 中 `rhashtable_init` 失败仅打印仍返回 0；`gh_msgq_register`/kthread 创建失败返回值有部分未检查。

---

## 3. 核心数据结构（已确认字段）

说明：本模块的 `struct tee_*` 与 6.6 in-tree 同名但为私有副本；字段布局以本模块反汇编为准，不要直接与 6.18 头文件混用。

### 3.1 `struct optee`（0x308 字节，kmalloc 清零）

| 偏移 | 大小 | 字段 | 说明 |
|---|---|---|---|
| 0x000 | 8 | `supp_dev` | `struct tee_device *`（teepriv0） |
| 0x008 | 8 | `clnt_dev` | `struct tee_device *`（tee0） |
| 0x010 | 8 | `param_ops` | `&optee_param_ops`（do_call / to_msg_param / from_msg_param） |
| 0x018 | 8 | `com_ops` | `&mitee_msgq_com_ops` |
| 0x020 | 8 | `shm_base_va` | `memremap` 后的共享池基址（也是 pool 的 va 起点） |
| 0x028 | 0x30 | `call_queue.mutex` | 未在 init 后使用（顺序化调用用信号量） |
| 0x058 | 0x10 | `call_queue.list` | 自指空链表 |
| 0x068 | 0x40 | `optee_wait_queue` | mutex@+0x00（0x30），list@+0x30（0x10）；用于 RPC NOTIFICATION 项 |
| 0x0a8 | 0x40 | `rpc_callback_queue` | mutex@+0x00（0x30），list@+0x30（0x10）；节点见 §6.8 |
| 0x0e8 | 0x90 | `optee_supp` | 见下表 |
| 0x178 | 4 | `sec_caps` | 初始值 4；未在 get_version 中使用 [U01] |
| 0x180 | 8 | `supp_wq` | 仅在 `optee_release_supp` 中 `destroy_workqueue` 并清零；**本模块从未赋值** → 分支不可达 [U41] |
| 0x1b8 | 0x10 | `atomic_notifier_head` | 初始化为 0（`ATOMIC_INIT_NOTIFIER_HEAD` 等价）；memlog probe 注册 + worker 每轮 `atomic_notifier_call_chain(1)` |
| 0x1c8 | 8 | `memlog_pdev` | `struct platform_device *`，`platform_device_alloc("mitee_memlog",0)` |
| 0x1d0 | 8 | `cpumask[1]` | `binding-core` 位图（代码按 `cpu>>6` 索引，隐含 nr_cpu_ids≤64；64+ CPU 会越界写入后面的 msg_queue，风险） |
| 0x1d8 | 0x90 | `msg_queue` | 3 页共享任务队列，见 §3.2 |
| 0x268 | 0x50 | `task_list` | mutex@+0x00（0x30），idr@+0x30（0x18，`%d` 分配 id），u64=0@+0x40，list head@+0x48（0x10） |
| 0x2c0 | 8 | `semaphore` | init 为 `0x100000000`（lock=0,count=1）；`optee_do_call_with_arg` 用 down/up 序列化所有调用 |
| 0x2c8 | 0x10 | `list` | 自指空链表（未见其他引用；用途 UNVERIFIED [U01c]） |
| 0x2d8 | 8 | `atomic u32` | worker 轮询计数/重试计数（每轮递增；与 `optee_bm_timestamp` 相关，具体语义 [U09]） |
| 0x2e0 | 0x18 | `wait_queue_head` | worker 等任务用 |
| 0x2f8 | 8 | `worker_task` | `struct task_struct *` |
| 0x300 | 1 | `tui_supported` | bool |
| 0x301 | 7 | 填充 | |

`optee_supp`（位于 optee+0xe8，大小 0x90）：

| 偏移 | 大小 | 字段 | 说明 |
|---|---|---|---|
| 0x00 | 0x30 | `mutex` | 保护 supp 单例/请求 |
| 0x30 | 8 | `ctx` | 已打开的 supp `tee_context *`（optee+0x118）；非空时第二次 open 返回 -EBUSY |
| 0x38 | 4 | `next_id` | 初始 -1（supp 协议用，见 §6.11） |
| 0x40 | 0x10 | `req_list` | 待 supplicant 处理请求链表 |
| 0x50 | 0x18 | `idr` | 请求 id → item 映射 |
| 0x68 | 4 | `completion.done` | 当前 supp 请求完成标志 |
| 0x70 | 0x18 | `completion.wait` | swait head |

### 3.2 `msg_queue`（optee+0x1d8，0x90 字节）+ 0x3000 共享页

| 偏移 | 字段 | 说明 |
|---|---|---|
| +0x00 | `pa` | `alloc_pages_exact(0x3000)` 的物理地址（通过 `_memstart_addr/_kimage_voffset` 算出） |
| +0x08 | u64 `0x100000003000` | 低 32=0x3000、高 32=0x1000；含义 UNVERIFIED [U32] |
| +0x10 | `tx_buf.lock` | mutex；保护 TX 环 |
| +0x40 | `tx_buf.header` | va+0x800 |
| +0x48 | `tx_buf.data` | va+0x2000 |
| +0x50 | `rx_buf.lock` | mutex |
| +0x80 | `rx_buf.header` | va+0x0000 |
| +0x88 | `rx_buf.data` | va+0x1000 |

共享页布局（0x3000）：
- 0x0000–0x07ff：RX 头：u64 head@+0、u64 tail@+8、u64 size@+0x10（=0x10，即 16 槽）[反汇编 0x40a4/0x40b8/0x40a8 确认 head/tail/size 均按 u64 读写]；0x0800–0x0fff：TX 头，同结构（size 字段在 +0x810）。
- 0x1000–0x1fff：RX 数据区，16 槽 × 0x100；0x2000–0x2fff：TX 数据区，16 槽 × 0x100。
- 每槽 0x100：见 §5.4。
- `mitee_msg_queue_deinit` 以 `free_pages_exact(pa, 0x3000)` 释放（反解虚拟地址 `(pa-_memstart_addr)|0xffffff8000000000`）。

### 3.3 `struct mitee_task`（0x50 字节，kmalloc 清零）

| 偏移 | 大小 | 字段 |
|---|---|---|
| 0x00 | 8 | `ctx`（`struct tee_context *`） |
| 0x08 | 0x10 | `list`（接入 optee+0x2b0） |
| 0x18 | 4 | `completion.done` |
| 0x20 | 0x18 | `completion.wait`（swait） |
| 0x38 | 8 | `msg_arg`（调用方的 `struct optee_msg_arg *`，栈/调用者所有） |
| 0x40 | 4 | `id`（type=1 时 idr_alloc 得到；worker 用它完成/释放） |
| 0x44 | 4 | `type`（1=普通调用 / 其他值保留） |
| 0x48 | 4 | `state`（新建=1 → 处理中=3 → 完成=4；2 未观测） |
| 0x4c | 4 | 填充 |

### 3.4 `tee_device`（0x4d8）、desc 与 ops（模块私有版）

`struct tee_device` 已确认字段：

| 偏移 | 字段/说明 |
|---|---|
| 0x00 | `name[0x20]`（实际为 tee0/teepriv0 的拼接名；见 §4.1） |
| 0x20 | `desc`（`struct tee_desc *`） |
| 0x28 | `id`（u32；注册时分配，priv 设备范围 0x10..0x1f） |
| 0x30 | `dev`（`struct device`） |
| 0x90 | 第二个参数（`tee_device_alloc(desc, 0, pool, priv)` 传 0；语义未确认 [U43]） |
| 0xc8 | `priv`（driver_data，指向 optee） |
| 0x340 | `devt`（dev_t） |
| 0x360 | `cls`（`struct class *`） |
| 0x370 | `release` 回调 |
| 0x3d8 | `cdev` |
| 0x438 | `owner`（`desc->owner`） |
| 0x460 | open 计数（refcount） |
| 0x468 | completion（释放等待） |
| 0x488 | mutex（shm 注销路径使用） |
| 0x4b8 | `idr`（shm id → tee_shm） |
| 0x4d0 | `pool`（`struct tee_shm_pool *`） |

其余字节为 `device` 内部/填充，不逐一列出（未使用字段不影响行为）。

`struct tee_desc`（32 B，rodata 两处）：name(0), ops(8), owner(0x10), flags(0x18)。flags bit0=`PRIVILEGED` → 该设备分配 `teeprivN` 名称（0x10..0x1f）；flags=0 → `teeN`（0..0xf）。`tee_driver_ops` 11 个函数指针顺序（0x00..0x50）：get_version, open, release, open_session, close_session, invoke_func, cancel_req, supp_recv, supp_send, shm_register, shm_unregister。**与 6.18 的 `tee_driver_ops` 不同**（6.18 增加 close_context/system_session/object_invoke_func 等，见 §9）。

### 3.5 `tee_context`（0x18）与 `ctxdata`（0x40）

| 偏移 | 大小 | 字段 |
|---|---|---|
| 0x00 | 8 | `teedev` |
| 0x08 | 8 | `data`（ctxdata 指针） |
| 0x10 | 4 | `refcount` |
| 0x14 | 1 | `releasing` |
| 0x15 | 1 | `supp_nowait`（`tee_client_open_context` 成功打开后置 1，表示内核客户端不得等待 supplicant） |
| 0x16 | 1 | `cap_memref_null`（`optee_open_common` 中置 `cap & 1`；两设备都走 `optee_open` → 1） |

`ctxdata`（open 时 kmalloc 0x40，清零）：mutex@0x00（0x30）；session 链表头@0x30（0x10，节点 0x18：next@0、prev@8、session_id@0x10）。

`optee_open_common(ctx, cap)`：分配 ctxdata；若 `teedev == optee->supp_dev`，在 `optee_supp.mutex` 下检查/设置 `optee_supp.ctx = ctx`（重复 → -EBUSY）；初始化 mutex；链表自指；`ctx+0x16 = cap&1`；`ctx->data = ctxdata`。

### 3.6 `tee_shm`（0x50）、flags 与共享内存池

| 偏移 | 大小 | 字段 |
|---|---|---|
| 0x00 | 8 | `ctx` |
| 0x08 | 8 | `paddr` |
| 0x10 | 8 | `kaddr` |
| 0x18 | 8 | `size` |
| 0x20 | 4 | `offset`（页内偏移） |
| 0x28 | 8 | `pages`（`struct page **`） |
| 0x30 | 8 | `num_pages` |
| 0x38 | 4 | `refcount` |
| 0x3c | 4 | `flags` |
| 0x40 | 4 | `id`（idr 分配；池分配默认 -1，register 后分配） |
| 0x48 | 8 | `sec_world_id`（Gunyah memparcel handle） |

flags（模块使用旧版定义，已用 AOSP 旧 commit `c05d8f66ec347` 的 `include/linux/tee_drv.h` 核对宏名）：

| 位 | 宏（旧内核） | 本模块含义/用法 |
|---|---|---|
| 0x1 | `TEE_SHM_MAPPED` | 所有 alloc shm 必带；`tee_shm_alloc` 入口要求 |
| 0x2 | `TEE_SHM_DMA_BUF` | 使用 dma_buf mgr + idr；`tee_shm_get_fd` 要求 |
| 0x4 | `TEE_SHM_EXT_DMA_BUF` | 本模块仅作合法位保留（alloc 入口不允许） |
| 0x8 | `TEE_SHM_REGISTER` | `tee_shm_register` 置位；注销时调 `ops->shm_unregister` |
| 0x10 | `TEE_SHM_USER_MAPPED` | **拒绝 mmap**（`TEE_SHM_USER_MAPPED` 的 shm 不可再 mmap） |
| 0x20 | `TEE_SHM_POOL` | alloc 时置位；release 时 `pool->ops->free` |
| 0x40 | `TEE_SHM_KERNEL_MAPPED` | register 时 kaddr 为 vmalloc？`tee_shm_put` 时 `vfree(kaddr)` |
| 0x80 | `TEE_SHM_PRIV` | 允许传入 `tee_shm_alloc` |
| 0x100 | （小米私有，无上游对应） | `TEE_IOC_SHM_ALLOC` 的 `"mem"` 路径：`vmalloc` + register(0x142) 后手动置位，用于逐页 remap（UNVERIFIED [U04]） |

`tee_shm_alloc(ctx,size,flags)`：要求 `flags & 0x1`；拒绝 `flags & ~0x83`；`tee_device_get`；分配 0x50；`refcount=1`；`flags |= 0x20`；按 `(flags<<2)&8` 选池（bit1→dma_buf mgr=pool[1]，否则 private_mgr=pool[0]）；bit1 时 `idr_alloc` 并于 +0x40 存 id；成功返回 shm，失败逐级清理。

`tee_shm_register(ctx,addr,length,flags)`：只允许 flags∈{0x12,0x42,0x142}（否则 `ERR_PTR(-ENOTSUPP=-524)`）；要求 desc->ops->shm_register/unregister 存在；`flags|=8`；id=-1；`offset=addr&0xfff`；`num_pages=(round_up(addr+length,0x1000)-round_down(addr,0x1000))>>12`；按 vmalloc/线性映射取页（bit4=USER_MAPPED 则 `pin_user_pages_fast` —— 参数细节 [U05]）；`idr_alloc`；回调 `ops->shm_register(ctx,shm,pages,num_pages,page_start)`；失败释放页/idr/kfree/ctx_put。

`tee_shm_put`：持 `teedev+0x488` mutex 递减 refcount，归零时依次：bit1→`idr_remove`；bit5→pool→`ops->free`；否则 bit3→`ops->shm_unregister` + `release_registered_pages`，且 bit6→`vfree(kaddr)`；最后 ctx_put、kfree、tee_device_put。

`tee_shm_get_fd`：要求 bit1；refcount++；`anon_inode_getfd("tee_shm", &tee_shm_fops, shm, 2)`（FD_CLOEXEC）。

`tee_shm_fop_mmap`：bit4 → -EINVAL（USER_MAPPED 禁止再映射）；bit8(0x100) → 逐页 `remap_pfn_range`（按 `pages[]`）；否则连续 paddr 一次性 `remap_pfn_range`；越界 -EINVAL。release → `tee_shm_put`。

`tee_shm_pool`（0x10）：`private_mgr`（+0）、`dma_buf_mgr`（+8）。mgr（0x10）：`ops`（+0）、`gen_pool*`（+8）。`tee_shm_pool_mgr_alloc_res_mem(vaddr,paddr,size,order)` = `gen_pool_create(order)` + `gen_pool_set_algo(best_fit)` + `gen_pool_add_owner`；pool ops 为 `pool_ops_generic`（gen_pool_alloc/free/destroy）。

`tee_shm_register` 的 gunyah 回调（`mitee_msgq_shm_register`）见 §6.9；其 `sec_world_id=handle`。

### 3.7 `struct mitee_msgq_dev`（0x210，devm_kmalloc 清零）

| 偏移 | 大小 | 字段 | 说明 |
|---|---|---|---|
| 0x000 | 8 | `dev` | `&pdev->dev` |
| 0x008 | 8 | `res_start` | `shared-buffer` resource start（pa） |
| 0x010 | 8 | `res_end` | resource end |
| 0x018..0x067 | — | 资源结构剩余部分 | `of_address_to_resource` 写入的 `struct resource`（依赖字段仅 start/end） |
| 0x068 | 8 | `shm_pa` | 共享区物理基址（= res_start） |
| 0x070 | 8 | `shm_size` | 共享区大小 |
| 0x078 | 8 | `dma_va` | 无 shared-buffer 时 `dma_alloc_attrs(4MB, DMA_ATTR_NO_KERNEL_MAPPING=0x40)` 返回值（未用） |
| 0x080 | 4 | `static_handle` | 静态 4MB 共享区的 gunyah memparcel handle（`share_static_mem` 输出） |
| 0x084 | 4 | `label` | DT `gunyah-shm-label`（=3） |
| 0x088 | 1 | `master` | 仅支持 true；false → -EINVAL |
| 0x08c | 4 | `peer_name` | DT `peer-name`（=4）；`ghd_rm_get_vmid` 的输入枚举 |
| 0x090 | 0x18 | `notifier_block` | callback@+0=rm_cb，priority@+0x10=0x7fffffff |
| 0x0a8 | 2 | `host_vmid` | rm_cb 写入（`ghd_rm_get_vmid(1,...)`） |
| 0x0aa | 2 | `peer_vmid` | rm_cb 写入 |
| 0x0b0 | 8 | `msgq` | `gh_msgq_register(5)` 返回的 desc |
| 0x0b8 | 8 | `recv_task` | `kthread_create_on_node(mitee_recv_task_fn,...)` |
| 0x0c0 | 8 | `ring` | 0x538 字节 recv ring 对象 |
| 0x0c8 | 8 | `fastcall` | 0x88 字节 fastcall 对象 |
| 0x0d0 | 8 | `msgq_pa` | 固件下发的队列物理地址（由握手消息 0x0c 回报，命令 12 之前记录） |
| 0x0d8 | 8 | `msgq_size` | 固件下发的队列大小 |
| 0x0e8 | 4 | `msgq_handle` | 固件下发消息队列区的 gunyah handle（`share_mem_contiguous` 输出） |
| 0x0ec | 4 | `msgq_label` | 该区域的 gunyah label（握手时回送为 4 个 u64 参数之一） |
| 0x0f0 | 4 | `vm_state` | 0=初始，1=收到 vm_status=2，2=收到 msg_id0 并同缓冲回送，3=收到 msg_id2（MiTEE 就绪；见 §6.2） |
| 0x0f8 | 0xa0? | `rhashtable` | shm 句柄表（`rhashtable_init`；`shm_mutex` @+0x1a0） |
| 0x1a0 | 0x30 | `shm_mutex` | shm 表/共享内存锁 |
| 0x1d0 | 0x10 | `secmem_list` | 自指链表头（lend 出去的 secmem） |
| 0x1e0 | 0x30 | `secmem_mutex` | |

0x8c 为 `peer_name`（u32，DT `peer-name`，失败时写 0；`remove`/`rm_cb` 用该值调 `ghd_rm_get_vmid`）；0x88 为 `master`（bool）；0x90 为 notifier 前 4 字节对齐空洞。`host_vmid`/`peer_vmid` 位于 0xa8/0xaa（rm_cb 写入）。

`ring`（0x538）：+0 u32 head、+4 u32 tail（`*ring=0` 清零 8 字节）、+8 u32 size（=0x20，32 槽）、+0x10 entries[32]（每项 5×u64=0x28，共 0x500 → 至 +0x50f）、+0x510 raw_spinlock（probe 中 8 字节清零，反汇编 round_trip 用 `raw_spin_lock(ring+0x510)` 保护）、+0x518 `completion`（done=0），+0x520 swait head；总 0x538 [U10]。
`fastcall`（0x88）：+0 u8 flag；+8..+0x28 5×u64；+0x30 mutex；+0x60 u32；+0x68 completion（done），+0x70 swait head；总 0x88。

### 3.8 `struct mitee_memlog_dev`（0x180，kzalloc 清零）

| 偏移 | 字段 | 说明 |
|---|---|---|
| 0x00 | `dev` | `&pdev->dev` |
| 0x08 | `of_node` | `pdev->dev.of_node` |
| 0x10 | `proc` | `/proc/mitee_log` 的 `proc_dir_entry*` |
| 0x18 | `proc_key` | `/proc/mitee_log_key` |
| 0x20 | — | 未使用/填充 |
| 0x28 | `base_va` | 共享区 memremap VA |
| 0x30 | `key_rd` | key 环已读偏移（读指针） |
| 0x34 | `log_rd` | log 环已读偏移 |
| 0x40 | `waitqueue` | `mitee_log_wq` |
| 0x58 | `count` | 写通知计数（u32，atomic_inc） |
| 0x5c | `flag` | 读互斥/有效标志（init=1；`__xchg(flag,0)` 抢读） |
| 0x60 | `shadow` | 上次读时的 count（poll 用） |
| 0x68 | `notifier_block` | callback `mitee_memlog_call_notify`，priority 0 |
| 0x80 | `line_buf[0x100]` | 逐行输出缓冲 |

### 3.9 TUI 相关结构（详见 §8）

| 对象 | 大小 | 字段（已确认） |
|---|---|---|
| `tui_shm` | 0x30 | +0x00 name[16]；+0x10 fd（s32）；+0x14 id（s32）；+0x18 vaddr；+0x20 size；+0x28 flags（u32；bit0=外部有效、bit1=内部池对象） |
| 用户 ABI 结构 | 0x28 | +0x00 name[16]；+0x10 size u64；+0x18 flags u32；+0x1c id u32；+0x20 fd s32；+0x24 pad |
| `g_user_rsp` | 0x28 | 10×u32： [0]=cmd 回显，[1]=状态索引（0..2），[2]/[3]=cmd 1 返回的两个 u32，[7]=字体 shm id，[8]=字体 total size；[4..6]、[9] 未用 [U18] |

### 3.10 `optee_msg_arg`、内部 `tee_param` 与 UAPI 参数

模块内部 `struct optee_msg_arg`（0x20 头 + 参数数组）：

| 偏移 | 大小 | 字段 |
|---|---|---|
| 0x00 | 4 | `cmd` |
| 0x04 | 4 | `func` |
| 0x08 | 4 | `session` |
| 0x0c | 4 | `cancel_id` |
| 0x10 | 4 | `pad` |
| 0x14 | 4 | `ret` |
| 0x18 | 4 | `ret_origin` |
| 0x1c | 4 | `num_params` |
| 0x20 | 0x20×n | `params[]`：attr u64@0、a u64@8、b u64@0x10、c u64@0x18（与 UAPI 相同） |

内部 `struct tee_param`（0x20）：`attr` u64@0；union@8：value `{a@8, b@0x10, c@0x18}`；memref `{shm_offs@8, size@0x10, shm*@0x18}`。`to_msg_param`/`from_msg_param` 在这两种布局间转换；`msg_arg` 最大 0xec（不含头部 0x20？见 §5.3：worker 拷贝上限 0xec = 6×0x20 + 0x2c? 按实现 `len = num_params*0x20 + 0x20`，必须 ≤0xec → num_params ≤ 6；即最多 6 个参数）。

用户态结构（6.6 `include/uapi/linux/tee.h`，模块完全一致）：`tee_ioctl_version_data`(0xc)、`tee_ioctl_shm_alloc_data`(0x10)、`tee_ioctl_buf_data`(0x10)、`tee_ioctl_param`(0x20)、`tee_ioctl_open_session_arg`(0x38)、`tee_ioctl_invoke_arg`(0x18)、`tee_ioctl_cancel_arg`(8)、`tee_ioctl_close_session_arg`(4)、`tee_ioctl_shm_register_data`(0x18)。逐项偏移见 §4.3。
## 4. TEE 子系统、设备节点与完整 UAPI

### 4.1 tee_core 注册与设备节点

- `mitee_tee_init()`：`class_create("tee")` → `alloc_chrdev_region(&tee_devt, 0, 0x20, "tee")` → `bus_register(&tee_bus_type)`（失败逐级回滚；`tee_class` 失败路径将 `tee_class` 清 0）。
- `tee_device_alloc(desc, 0, pool, priv)`：kmalloc 0x4d8；按 `desc->flags & TEE_DESC_PRIVILEGED` 选 id 位图区（clnt 0..15，supp 16..31；全局 `dev_mask`），`id = teedev->id`；`snprintf(name,0x20,"tee%s%d", priv?"priv":"", id - (priv?16:0))` → `tee0`/`teepriv0`；`dev_set_name(dev, "%s", name)`；`cdev_init(&cdev, &tee_fops)`；`device_initialize`；初始化 open 计数、completion、mutex、idr；`priv` 存入 `teedev+0xc8`；pool 存入 `+0x4d0`。
  - `desc->name` 在两处都是 `"tee"`（rodata+0x145a / +0x1469）；`desc->flags`：clnt=0、supp=1。
  - `dev_t = (tee_devt & 0xfff00000) | teedev->id`。
  - **`teedev+0x90 = 第二个实参（本模块恒为 0）**，保存但未见使用 [U43]。
- `tee_device_register(teedev)`：设置 `dev.groups = &tee_dev_groups`（包含只读属性 `implementation_id`），`device_add` → `cdev_device_add`；先注册 clnt，再注册 supp。
  - `implementation_id_show`（.text+0xa90c，Ghidra 0x10ea70）：取 `desc->ops->get_version`，`scnprintf(buf,0x1000,"%d\n", vers.impl_id)` → 内容为 `1`。属性权限未显式设置（默认 0444 [U02b]）。
- `/dev/tee0`、`/dev/teepriv0` 的节点创建由 `cdev_device_add` + udev/devtmpfs 完成；模块未设置自定义 devnode/mode [U02]。
- 设备释放 `tee_release_device`（.text+0x8a04）：清 id 位、destroy mutex、idr_destroy、kfree teedev。
- `tee_client_open_context`（.text+0x??，Ghidra 0x10cd48）：`class_find_device(tee_class, parent, data, match_dev)` 遍历 `class`，`teedev_open()`（若 -EPROBE_DEFER 继续）；成功后**额外置 `ctx->supp_nowait = 1`**。匹配回调 (uuid/name) 由调用者传入；本模块内未见调用者（内核客户端 API 为 LOCAL 符号）。
- `tee_client_device_uevent`（.text+0x8f68）：`add_uevent_var("MODALIAS=tee:%pUb", dev.uuid)`；`tee_bus_type` 注册 device 匹配/uevent；但模块内没有客户端设备的注册路径（只有 `optee_enumerate_devices` 死代码会创建）。

### 4.2 设备节点 fops、open/release 与 mmap

本内核配置下观测到的 `struct file_operations` 字段偏移（以重定位表为准）：`+0x00 owner`、`+0x40 poll`、`+0x48 unlocked_ioctl`、`+0x50 compat_ioctl`、`+0x58 mmap`、`+0x68 open`、`+0x78 release`。

| fops 表 | rodata 偏移/大小 | 已确认项 |
|---|---|---|
| `tee_fops` | 0x2be8 / 0x108 | +0 owner=`__this_module`；+0x48 `tee_ioctl`（.text+0x90e4）；+0x50 `compat_ptr_ioctl`；+0x68 `tee_open`（.text+0x9eb8）；+0x78 `tee_release`（.text+0x9f00）；无 mmap/poll |
| `tee_shm_fops` | 0x2d18 / 0x108 | +0 owner；+0x58 `tee_shm_fop_mmap`（.text+0xb4e4）；+0x78 `tee_shm_fop_release`（.text+0xb610） |
| `tui_fops` | 0x2e48 / 0x108 | +0x40 `tui_poll`（.text+0xc2f0）；+0x48 `tui_ioctl`（.text+0xc36c）；+0x50 `tui_ioctl`；+0x68 `tui_open`（.text+0xc5e8）；+0x78 `tui_release`（.text+0xc658） |
| `tui_shm_fops` | 0x2f50 / 0x108 | +0 owner；+0x58 `tui_shm_fop_mmap`（.text+0xcdac）；+0x78 `tui_shm_fop_release`（.text+0xce5c） |

**`tee_open`（.text+0x9eb8）**：从 `inode->i_cdev`（`inode+0x290`）反推 `teedev = i_cdev - 0x3d8`；`teedev_open(teedev)` → `ctx = kmalloc(0x18)` 并调用 `desc->ops->open(ctx)`（`optee_open` → `optee_open_common(ctx,1)`）；成功后置 `ctx->supp_nowait = 0`；`file->private_data = ctx`（本内核 `struct file` 的 +0xd8）。失败返回错误码。

**`tee_release`（.text+0x9f00）**：`teedev_close_context(file->private_data)`（释放 ctx：`ops->release` → `optee_release`/`optee_release_supp`，销毁 ctxdata）。

**`tee_shm_fop_mmap`（.text+0xb4e4）**：
- 若 `shm->flags & TEE_SHM_USER_MAPPED(0x10)` → `-EINVAL`；
- 校验 `vma->vm_pgoff`、`size` 与 `shm->size`（越界 → -EINVAL，具体 pgoff 处理 [U06d]）；
- 若 `flags & 0x100`（小米私有）：`shm->pages` 逐页 `remap_pfn_range`；否则对 `shm->paddr` 连续区域一次性 `remap_pfn_range`；
- `tee_shm_fop_release` → `tee_shm_put(shm)`（关闭 fd 即释放引用）。

**`tee_shm_get_fd`**：仅 `flags & TEE_SHM_DMA_BUF(0x2)` 的 shm 可导出 fd；`refcount++`；`anon_inode_getfd("tee_shm",&tee_shm_fops,shm,2)`。

**无 poll 支持**：`/dev/tee*` 与 `tee_shm` fd 都没有 poll；supp 通过阻塞 ioctl `TEE_IOC_SUPPL_RECV` 等待请求。

### 4.3 UAPI 结构体（6.6 `include/uapi/linux/tee.h`，全部逐字节核对；模块布局一致）

| 结构 | 大小 | 字段偏移 |
|---|---|---|
| `tee_ioctl_version_data` | 0x0c | +0x00 u32 impl_id；+0x04 u32 impl_caps；+0x08 u32 gen_caps |
| `tee_ioctl_shm_alloc_data` | 0x10 | +0x00 u64 size；+0x08 u32 flags；+0x0c s32 id |
| `tee_ioctl_buf_data` | 0x10 | +0x00 u64 buf_ptr；+0x08 u64 buf_len |
| `tee_ioctl_param` | 0x20 | +0x00 u64 attr；+0x08 u64 a；+0x10 u64 b；+0x18 u64 c |
| `tee_ioctl_open_session_arg` | 0x38 | +0x00 uuid[16]；+0x10 clnt_uuid[16]；+0x20 u32 clnt_login；+0x24 u32 cancel_id；+0x28 u32 session(out)；+0x2c u32 ret(out)；+0x30 u32 ret_origin(out)；+0x34 u32 num_params |
| `tee_ioctl_invoke_arg` | 0x18 | +0x00 u32 func；+0x04 u32 session；+0x08 u32 cancel_id；+0x0c u32 ret(out)；+0x10 u32 ret_origin(out)；+0x14 u32 num_params |
| `tee_ioctl_cancel_arg` | 0x08 | +0x00 u32 cancel_id；+0x04 u32 session |
| `tee_ioctl_close_session_arg` | 0x04 | +0x00 u32 session |
| `tee_ioctl_shm_register_data` | 0x18 | +0x00 u64 addr；+0x08 u64 length；+0x10 u32 flags；+0x14 s32 id |
| `tee_iocl_supp_recv_arg` | 0x08+ | +0x00 u32 func；+0x04 u32 num_params(in/out)；+0x08 params[] |
| `tee_iocl_supp_send_arg` | 0x08+ | +0x00 u32 ret；+0x04 u32 num_params；+0x08 params[] |

参数常量（`TEE_IOCTL_PARAM_ATTR_*`，6.6）：NONE=0、VALUE_INPUT=1、VALUE_OUTPUT=2、VALUE_INOUT=3、MEMREF_INPUT=5、MEMREF_OUTPUT=6、MEMREF_INOUT=7；`TEE_IOCTL_PARAM_ATTR_META=0x100`；`TEE_MEMREF_NULL = -1`。6.18 新增的 8..13（UBUF/OBJREF）在本模块中**被 `type > 7` 拒绝（-EINVAL）**。

登录类别（6.6）：PUBLIC=0、USER=1、GROUP=2、APPLICATION=4、USER_APPLICATION=5、GROUP_APPLICATION=6、REE_KERNEL=0x80000000；模块 `tee_session_calc_client_uuid` 仅支持 PUBLIC/REE_KERNEL（判 `(login & 0x7fffffff)==0`）、USER、GROUP；注意 **APPLICATION(4) 等其余值返回 -EINVAL**（与 6.6 in-tree 行为一致；[U06e] 仅作 Android TEE 客户端兼容性提醒）。

### 4.4 ioctl 总表

`TEE_IOC_MAGIC=0xa4`。方向/大小已按 `_IOR/_IOWR` 计算；未知命令（含 0x8010a404/0x8010a405 这类错误编址、0xc010a408）一律返回 **-EINVAL**（`tee_ioctl` 入口 `lVar5=-0x16`，L7363；不打印日志）。

| 编号 | 名称 | 方向/长度 | 用户参数 | 驱动 ops 检查 | 行为摘要 |
|---|---|---|---|---|---|
| 0x800ca400 | TEE_IOC_VERSION | _IOR / 0x0c | `tee_ioctl_version_data` | 直接调 `ops->get_version` | `impl_id=1, impl_caps=1`；`gen_caps`: clnt=5（GP\|REG_MEM），supp=3（GP\|PRIVILEGED，因 desc.flags&1 再 `|=2`）；写回 0xc |
| 0xc010a401 | TEE_IOC_SHM_ALLOC | _IOWR / 0x10 | `tee_ioctl_shm_alloc_data` | 无 | `flags` 低 32 位 == `0x6d656d`（"mem"）→ `vmalloc(size)` + `tee_shm_register(...,0x142)` + 回填 `kaddr`；否则 `tee_shm_alloc(ctx,size,3)`；回写 `size`、`flags|id`（8 字节同时回写）；返回 `tee_shm_get_fd(shm)` 的 fd，随后 `tee_shm_put`；失败 `-ENOMEM/-EFAULT/ERR_PTR` 码 |
| 0x8010a402 | TEE_IOC_OPEN_SESSION | _IOR / 0x10（buf_data） | buf 内：arg 0x38 + params | `ops->open_session` 非空（+0x18） | `buf_len` 必须 ∈[0x38,0x400] 且 == `0x38 + num_params*0x20`；`params_from_user`；调 `optee_open_session`；成功（或失败后）写回 session/ret/ret_origin 并 `params_to_user`；若 open 后任一后续步骤失败且 `ops->close_session` 存在则关闭刚建会话 |
| 0x8010a403 | TEE_IOC_INVOKE | _IOR / 0x10（buf_data） | buf 内：arg 0x18 + params | `ops->invoke_func`（+0x28） | `buf_len` ∈[0x18,0x400] 且 == `0x18 + n*0x20`；调 `optee_invoke_func`；写回 ret/ret_origin；`params_to_user`；失败清理已取 shm 引用 |
| 0x8008a404 | TEE_IOC_CANCEL | _IOR / 0x08 | `tee_ioctl_cancel_arg` | `ops->cancel_req`（+0x30） | 调 `optee_cancel_req(ctx,cancel_id,session)` → **固定返回 -EACCES(-13)** 并打印 `cancel is not support!`（实现见 §4.7） |
| 0x8004a405 | TEE_IOC_CLOSE_SESSION | _IOR / 0x04 | u32 session | `ops->close_session`（+0x20） | 调 `optee_close_session`：在 ctxdata 会话表查找，未找到 **-EINVAL**；找到则摘链/释放节点，经 `do_call` 发 cmd=2；只在不分配 msg_arg 失败时返回 -ENOMEM，否则返回 0（do_call 结果被忽略） |
| 0x8010a406 | TEE_IOC_SUPPL_RECV | _IOR / 0x10（buf_data） | buf 内 `{u32 func; u32 num_params; params[]}` | `ops->supp_recv`（+0x38） | 读 num_params@+4；`buf_len` == `8 + n*0x20`（≤0x400）；`params_from_user`；调 `optee_supp_recv`；写回 func/num_params；输出参数 `params_to_supp`/`params_to_user` |
| 0x8010a407 | TEE_IOC_SUPPL_SEND | _IOR / 0x10（buf_data） | buf 内 `{u32 ret; u32 num_params; params[]}` | `ops->supp_send`（+0x40） | 读 ret/num_params；`buf_len` == `8 + n*0x20`（≤0x400）；`params_from_supp`；调 `optee_supp_send(ctx,ret,n,params)` |
| 0xc018a409 | TEE_IOC_SHM_REGISTER | _IOWR / 0x18 | `tee_ioctl_shm_register_data` | `tee_shm_register` 内部要求 `ops->shm_register/unregister` 非空 | 要求 `flags` 低 32 位 == 0（否则 -EINVAL）；`tee_shm_register(ctx,addr,length,0x12)`；回写 `length=shm->size`、`flags=0x1a`、`id`，addr 原样；返回 `tee_shm_get_fd` 的 fd；随后 `tee_shm_put` |
| 其他 | — | — | — | — | -EINVAL（无日志） |

补充：模块中**不存在** `TEE_IOC_SHM_REGISTER_FD`（6.18 nr8，0xc010a408）的处理器，传入会被当作未知 ioctl 返回 -EINVAL；也不存在 `string "Unknown ioctl"`（该字符串仅出现在 TUI，见 §8.4）。

### 4.5 各 ioctl 的精确行为与证据

**VERSION（decomp `tee_ioctl` L7384-7404、`optee_get_version` L1457-1471）**
- `optee_get_version(teedev, vers)`：写 `u64 0x0000000100000001`（impl_id=1, impl_caps=1）；`gen_caps = (teedev == optee->supp_dev) ? 1 : 5`。
- ioctl 随后若 `teedev->desc->flags & 1`（supp）则 `gen_caps |= 2` → 最终 **clnt=0x5, supp=0x3**；`copy_to_user` 0xc，失败 -EFAULT。

**SHM_ALLOC（decomp L7829-7877）**
- 输入 `size`(u64) 与 `flags`(u32)。判 `(int)flags == 0x6d656d`（只比较低 32 位）。
- "mem" 分支：`p = vmalloc(size)`（**确实为 `vmalloc`，非 `vmalloc_user`**，反汇编 L? 已核）；`tee_shm_register(ctx, p, size, 0x142)`；成功后 `shm->kaddr = p`（+0x10），shm->flags 变为 `0x14a`（0x142|0x8）。
  - 反汇编/伪代码证据：`tee_ioctl` L7835 `vmalloc(local_a0)`、L7841 `tee_shm_register(...,0x142)`、L7847 写 `uVar7+0x10`；`vmalloc` 无 `__GFP_ZERO`，内核为此路径分配的内存**未经清零**就映射给用户（信息泄露风险，原厂行为）。
- 普通分支：`tee_shm_alloc(ctx,size,3)` → 池分配（flags 最终 0x23）。
- 回写：`local_98 = *(u64*)(shm+0x3c)`（flags+id 两个 u32）、`local_a0 = shm->size`；`copy_to_user` 0x10 失败 -EFAULT；`tee_shm_get_fd(shm)`（要求 bit1）返回 fd；无论成功/失败均 `tee_shm_put(shm)`。

**SHM_REGISTER（decomp L7879-7898）**
- 输入 `addr,length,flags,id`；`(int)flags != 0` → -EINVAL；`shm = tee_shm_register(ctx,addr,length,0x12)`（要求 addr/length 覆盖的页可注册，内部会 `optee_check_mem_type` 与 `mitee_msgq_shm_register`）。
- 成功后 `shm->size` 为实际注册长度；`flags=0x1a`（0x12|0x8）；`id` 为 `idr_alloc` 值（从 1 起）；回写 addr（原样）/length/flags/id；返回 fd。

**OPEN_SESSION / INVOKE（decomp `tee_ioctl` L7424-7555、L7556-7643）**
- 严格长度校验（`buf_len ∈ [sizeof(arg), TEE_MAX_ARG_SIZE=0x400]` 且 `buf_len == sizeof(arg) + num_params*0x20`）；否则 -EINVAL。参数分配用 `__kmalloc(n*0x20, GFP_KERNEL|__GFP_ZERO)`；失败 -ENOMEM。
- 对 `ops->open_session`/`ops->invoke_func` 返回非 0 的处理：不写回 ret/session；open_session 失败时会调用 `ops->close_session`（若存在）关闭可能已建立的会话；随后清理已获取的 memref shm 引用并 `kfree(params)`。
- 写回用户 `arg` 的 session/ret/ret_origin 等字段用了带 tagged-address 处理的直接 `put_user` 等价代码（uaccess_ttbr0_enable/disable 内联，L7504-7534、L7584-7604）；这是编译器对 `put_user` 的展开[U06f]。
- 参数数组整体最多 30（open）/31（invoke）个，但**驱动/worker 的 optee_msg_arg 上限 0xec 会把有效参数分别限制到 4（open，+2 个 meta 参数）和 6（invoke）**，超出时行为见 §5.3/§5.4 [U09]。

**CLOSE_SESSION（`optee_close_session` L384-445、`optee_close_session_helper` L448-480）**
- `optee_close_session(ctx, session)`：在 `ctxdata->sess_list`（ctx->data +0x30）查找 session_id==session 的节点；找不到 → `-EINVAL`；找到 → 摘链、`kfree` 节点（0x18）；`kmalloc(0x20)` 组 `optee_msg_arg{cmd=2(+0), session(+8), num_params=0(+0x1c)}`；调 `param_ops->do_call_with_arg(ctx,arg)`；**忽略 do_call 返回值**，kfree(arg)，返回 0；仅 kmalloc 失败返回 -ENOMEM。
- `optee_close_session_helper` 相同但不查找/摘链链表（供 release 路径对已摘除或残留会话发消息）。
- 注意：模块的 `optee_msg_arg` 中 `session` 在 +0x08（与 `optee_msg_arg` 标准布局一致：cmd@0, func@4, session@8, cancel_id@0xc, ret@0x14? 在本模块头是 `pad@0x10, ret@0x14, ret_origin@0x18, num_params@0x1c`）。

**CANCEL（decomp L573-582）**
- `optee_cancel_req(ctx,cancel_id,session)` 直接返回 `-EACCES`（-13 = 0xfffffff3），不调用固件；日志原文：`"mitee_dlkm: %s: %s cancel is not support!\n"`，两个格式参数均为 `"optee_cancel_req"`（decomp L578）。

**SUPPL_RECV/SEND（ioctl 侧 decomp L7647-7770；optee 侧 L6271-6442）**
- 详见 §4.8。

### 4.6 参数转换规则（`params_from_user` L8088-8165、`params_from_user_supp` 等）

`params_from_user(ctx, params, n, uparams)` 逐项：
1. `copy_from_user` 0x20 字节；失败 -EFAULT。
2. `attr > 0x1ff` → -EINVAL；`type = attr & 0xff`；`type > 7` → -EINVAL（因此 6.18 的 UBUF(8..10)/OBJREF(11..13) 均被拒绝）。
3. `type ∈ {5,6,7}`（MEMREF_*）：`c` 为 shm id；
   - `c == (u64)-1`（TEE_MEMREF_NULL）：仅当 `ctx->cap_memref_null`（+0x16）非 0 才接受，内部存 `{shm_offs=a, size=b, shm=NULL}`；否则 -EINVAL。
   - 否则 `shm = tee_shm_get_from_id(ctx,c)`（按 id 取 shm 并加引用；失败 -EINVAL）；校验 `a + b` 不溢出且 `<= shm->size`（不满足 → `tee_shm_put` 后 -EINVAL）；内部存 `{shm_offs=a, size=b, shm}`；
4. `type ∉ {5,6,7}`：
   - `type ∈ {0,2}`（NONE、VALUE_OUTPUT）：**不复制用户 a/b/c**（仅保留 attr；上游语义），不报错；
   - `type ∈ {1,3}`（VALUE_INPUT、VALUE_INOUT）：复制 a/b/c；
   - `type == 4` 或其它 → -EINVAL。

`params_to_user(ctx, uparams? , n, params)`（.text+0xa36c / decomp L8168+）：按类型将内部参数写回用户；MEMREF_* 写回 `{a=shm_offs, b=size, c=shm id}` 后释放 shm 引用（调用 `tee_shm_put`）；类型 0/2 输出 a/b/c（具体按类型分支 [U06h]）；拷贝失败 -EFAULT。

内部参数与 `optee_msg_arg.params[]` 的互换由 `optee_to_msg_param`（L1b70 附近）/`optee_from_msg_param`（L1d24 附近）完成：
- to_msg_param：VALUE 类型 → attr=attr&0x1ff, a/b/c；MEMREF → attr=type, a=shm_offs, b=size, c=shm->sec_world_id? 或 paddr?（模块使用 Gunyah memparcel handle 作为 c，见 §6.9 [U06i]）。
- from_msg_param：反向填充内部参数（对 MEMREF_OUTPUT/INOUT 校验 size 并保持/更新 shm 引用）。

### 4.7 optee 侧：open_session/invoke/cancel/UUID

**`optee_open_session`（decomp L222-381）**
1. **CA 路径鉴权**：`d_path(&current->mm->exe_file->f_path, buf, 0x200)`；`buf` 必须以 `/vendor/bin`、`/odm/bin`、`/apex/com.google.android.widevine/bin/hw` 之一开头，且前缀后必须为 `/` 或字符串结束（长度恰好等于前缀也接受）。不满足 → 打印 `fail to auth ca path: %s` / `auth ca name error`，返回 -EINVAL（-0x16）。
2. 计算 msg_arg 尺寸 `(num_params+2)*0x20 + 0x20`（`__kmalloc(..., GFP_KERNEL|__GFP_ZERO)`；失败 -ENOMEM）。
3. 固定参数：`params[0].attr=0x101`、`params[0].a/b = uuid[0..15]`、`params[0].c=0`；`params[1].attr=0x101`、`params[1].c=clnt_login`、`params[1].a/b = tee_session_calc_client_uuid(clnt_login, clnt_uuid)`。
   - **`tee_session_calc_client_uuid`（decomp L6688-6802）**：`(login & 0x7fffffff)==0`（PUBLIC/REE_KERNEL）→ `uuid_null`（全 0）；`login==USER(1)` → 名称 `"uid=%x"`（当前 euid）；`login==GROUP(2)` → 取 `clnt_uuid` 前 4 字节为 gid，`gid != -1 && in_egroup_p(gid)` 才接受，名称 `"gid=%x"`，否则返回 -1（-EPERM）；其它 login（含 APPLICATION=4）→ -EINVAL；USER/GROUP 用 `crypto_alloc_shash("sha1")` 对 `tee_client_uuid_ns`(16B) + 名称串做 SHA-1，取前 16 字节构造 UUIDv5（字节 6 高半字节置 5，字节 8 高 2 位置 10），失败返回 kerne 错误码。
4. `msg_arg->cmd=0`（OPEN_SESSION）；`cancel_id`（+0xc）来自 arg+0x24；`num_params=arg->num_params+2`；`num_params` 上限由 worker 0xec 限制（[U09]）。
5. 通过 `param_ops->to_msg_param`（+0x10：`optee_to_msg_param`）将用户参数写入 `params[2..]`。
6. 调 `param_ops->do_call_with_arg(ctx,msg_arg)`（+0 → `optee_do_call_with_arg`）；返回非 0 时：置 `msg_arg->ret=0xffff000e`、`msg_arg->ret_origin=2`，打印 `optee_open_session failed, msg_arg->ret: %#x`；返回 0 时：若 `msg_arg->ret != 0` 打印同样日志并释放会话节点；若 `ret==0`：分配会话节点 0x18，`session_id = msg_arg->session(+8)`，加入 `ctxdata->sess_list`（头插）。
7. 调 `param_ops->from_msg_param`（+0x10）回填用户参数；失败 → 置 arg ret=0xffff000e、ret_origin=2，并调用 `optee_close_session` 回滚；成功 → 写回 `arg.session=msg_arg->session`, `arg.ret`, `arg.ret_origin`；最终 kfree(msg_arg)。
   - **返回值语义**：唯一返回非 0 的情形是 CA 鉴权失败（-EINVAL）、msg_arg 分配失败（-ENOMEM）、`tee_session_calc_client_uuid` 失败（其错误码）；do_call 失败、msg_arg->ret 非 0、from_msg_param 失败都会在设置 arg.ret/origin 后归零返回（0）。do_call 成功但会话节点 kmalloc 失败时不会回滚已建立的会话且最终返回 0（[U02d]）。

**`optee_invoke_func`（decomp L483-570）**
- 在 `ctxdata->sess_list` 按 `session`（arg+0x04）查找；未找到 → `-EINVAL`；不检查注销/权限等其他条件。
- `__kmalloc(n*0x20 + 0x20, GFP_KERNEL|__GFP_ZERO)`；失败 -ENOMEM；组 `msg_arg{cmd=1@0, func@4, session@8, cancel_id@0xc, num_params=n@0x1c}`（无 meta 参数）；
- `to_msg_param(ctx, msg_arg.params, n, params)`；若失败 → 直接 kfree 并返回该错误；
- `do_call_with_arg(ctx,msg_arg)`：返回非 0 时不提前退出，只置 `msg_arg->ret=0xffff000e`、`ret_origin=2`，**继续**调用 `from_msg_param`；若 `from_msg_param` 失败 → 再置 `msg_arg->ret=0xffff000e`、`ret_origin=2`；
- 无条件写回 `arg->ret`（invoke_arg+0xc）与 `arg->ret_origin`（+0x10）；**只要 to_msg_param 成功，函数最终返回 0**（do_call/from_msg_param 的失败仅通过 arg->ret 体现）；kfree(msg_arg)。

**`optee_cancel_req`**：返回 -EACCES，打印 `cancel is not support!`。

**死代码 `optee_enumerate_devices`（.text+0x618c，Ghidra 0x10618c，808 B）**
- 构造 PTA UUID `7011a688-ddde-4053-a5a9-7b3c-4ddf-13b8` 的 `tee_client_device`，用于注册/枚举 `tee_client_device`；模块内**无调用者**，且 `tee_client_device` 仅在 `optee_enumerate_devices` 内部出现（`optee_unregister_devices` 亦无调用者）。
 ，对应 `optee_client_ops` 的 `tee_client_*` 内核 API（`tee_client_open_context/close_context/get_version/open_session/close_session/invoke_func/cancel_req` 等）均为 LOCAL 符号、无导出、无调用者。

### 4.8 supplicant 协议（`optee_supp_*`）

**请求项 `optee_supp_req`（0x50）**：+0x00 list；+0x10 u8 in_flight；+0x14 u32 cmd；+0x18 s32 ret；+0x20 u32 num_params；+0x28 params 指针；+0x30 completion（done@0x30，swait@0x38）。

**`optee_supp_thrd_req(ctx, cmd, num_params, params)`（decomp L6193-6268，从 RPC/worker 线程调用）**
- 若 `optee->supp.ctx == NULL && ctx->supp_nowait`（内核客户端不允许等待 supplicant）→ 立即返回 `TEE_ERROR_COMMUNICATION`（0xffff000e）；否则 kmalloc 请求项（失败 0xffff000c），入队 `supp->req_list`（+0x40），`in_flight=1`，唤醒 supp 线程的 completion（supp+0x68），`wait_for_completion_interruptible(item+0x30)`；被信号打断时在 supp.ctx==NULL 时把项从链表摘除并返回通信错误；正常返回 `item->ret`。

**`optee_supp_recv(ctx, &func, &num_params, params)`（decomp L6271-6369，由 `/dev/teepriv0` 的 SUPPL_RECV 调用）**
- `*num_params == 0` → -EINVAL；
- 先释放调用方传入参数中已持有的 MEMREF shm 引用（type 5-7 且 shm!=NULL → `tee_shm_put`）；
- 校验所有传入参数 `(attr | 0x100) == 0x100`（即 attr 只能是 0 或 0x100，否则 -EINVAL）；`bVar3 = (params[0].attr == 0x100)` 表示 supplicant 预留了合成槽；
- 在 supp mutex 下等待 `req_list` 非空，等待 completion(supp+0x68)；`interruptible` 被打断 → -ERESTARTSYS（0xfffffe00）；
- 取到请求后：`num_params - bVar3` 必须 ≥ `item->num_params`，否则 -EINVAL；`idr_alloc(supp.idr, item, 1, 0, GFP_KERNEL)` 分配请求 id（失败 -ENOMEM）；摘链、`in_flight=0`；
  - 若 `bVar3`：**`params[0] = {attr=0x103, a=id, b=0, c=0}`，并把请求参数放到 `params[1..]`、`*num_params = item->num_params + 1`**；
  - 否则：`supp->next_id = id`（+0x120），参数从 `params[0]` 开始，`*num_params = item->num_params`；
- `*func = item->cmd`；`memcpy(params + bVar3, item->params, item->num_params*0x20)`；
- 输出参数由 tee_core 的 `params_to_supp` 写回用户（与 `params_to_user` 类似但处理 supp 场景；[U08]）。

**`optee_supp_send(ctx, ret, num_params, params)`（decomp L6372-6442，由 SUPPL_SEND 调用）**
- `num_params == 0` → -EINVAL；识别本次响应：若 `supp->next_id != -1` → id=next_id，skip=0；否则要求 `params[0].attr == 0x103` → id=`params[0].a`，skip=1；idr_find(id) 找不到 → -ENOENT（0xfffffffe）；
- 要求 `num_params - skip == item->num_params`，否则 -EINVAL；`idr_remove`，`supp->next_id = -1`，解锁；
- 对 item 的每个参数按内部 type 回填：type 6/7（MEMREF_OUTPUT/INOUT）只取用户参数的 `b`（size）；type 2/3（VALUE_OUTPUT/INOUT）取用户 a/b/c；type 0/1/5 忽略（输入类型不回写）；
- 设置 `item->ret = ret`，`complete(item+0x30)`（唤醒 `optee_supp_thrd_req`）；返回 0。若 `item` 指针为错误值（idr 中的异常）也有防御分支。

**`optee_supp_init/release/uninit`**：见 §3.1；`optee_supp_release` 在 supp ctx 释放时把 idr 中所有请求 `ret=0xffff000e` 并 `complete`，清空 req 链表并清 `supp.ctx`、`next_id=-1`；`optee_supp_uninit` 仅 `idr_destroy`。

**`optee_rpc_cmd_alloc_suppl` / `optee_rpc_cmd_free_suppl`**：worker 处理 `SHM_ALLOC(type=0)`/`SHM_FREE(type=0)` 时使用；详见 §6.11。

### 4.9 错误码与返回约定（TEE 侧）

| 值 | 含义（OPTEE 标准） | 出现位置 |
|---|---|---|
| 0x00000000 | TEE_SUCCESS | msg_arg.ret、supp 请求 |
| 0xffff0000 | TEE_ERROR_GENERIC | — |
| 0xffff0006 | TEE_ERROR_BAD_PARAMETERS | RPC 处理错误、worker SHM_ALLOC/FREE 失败等 |
| 0xffff000a | TEE_ERROR_NOT_SUPPORTED | 未见（RPC 未知 cmd 可能走默认 supplicant） |
| 0xffff000c | TEE_ERROR_OUT_OF_MEMORY | worker SHM_ALLOC、supp_thrd_req 分配失败 |
| 0xffff000e | TEE_ERROR_COMMUNICATION | do_call 失败、supp 无处理方、supp release 唤醒 |
| 0xffff000f | TEE_ERROR_BUSY | 未在模块中出现 |
| -1（0xffffffff） | （内核 errno -EPERM 返回） | `tee_session_calc_client_uuid` GROUP 校验失败（与 6.6 in-tree 相同） |
| -EINVAL(-22) | ioctl 参数/不支持命令 | 多数 ioctl 校验 |
| -EFAULT(-14) | copy_from/to_user 失败 | ioctl/params |
| -ENOMEM(-12) | 分配失败 | tee 侧/worker |
| -EACCES(-13) | 权限拒绝 | cancel、supp 设备的 SHM_REGISTER 回调、supp thread req 无 supp（返回 0xffff000e 而非 errno） |
| -ENOTTY | 仅 TUI 未知 ioctl | 见 §8.4 |

### 4.10 shm 注册/分配/映射路径小结

| 入口 | 调用 | 最终 flags | 备注 |
|---|---|---|---|
| `TEE_IOC_SHM_ALLOC` 普通 | `tee_shm_alloc(ctx,size,3)` | 0x23 | 池分配（private mgr 前 0x1000，其余 dma_buf mgr）；id=-1；mmap 连续 paddr |
| `TEE_IOC_SHM_ALLOC` "mem" | `vmalloc` + `tee_shm_register(ctx,va,size,0x142)` | 0x14a | kaddr=vmalloc 区；bit0x100 → mmap 逐页 remap；未清零风险 |
| `TEE_IOC_SHM_REGISTER` | `tee_shm_register(ctx,uaddr,len,0x12)` | 0x1a | 用户页 pin + `mitee_msgq_shm_register`（Gunyah share）；mmap 连续/逐页？bit0x100 未置 → 连续 paddr remap（但用户页未必连续 → [U06d] 需核） |
| 内核 `tee_shm_alloc(ctx,size,0x81)`（worker SHM_ALLOC type=1） | gen_pool 池 | 0x81→|0x20=0xa1 | 供 MiTEE 使用（RPC 见 §6.12）；不导出 fd |
| 内核 `tee_shm_alloc(ctx,size,0x83)`（type=2） | 池 + idr | 0xa3 | 同上，带 id |

| 注销/释放 | 条件 | 动作 |
|---|---|---|
| `tee_shm_put` refcount→0 | 普通池（bit5 且非 register） | `pool->ops->free`（gen_pool_free）→ kfree |
| 同上 | REGISTER（bit3） | `ops->shm_unregister`（`optee_shm_unregister` / `_supp`）+ `release_registered_pages`；若 bit6 → `vfree(kaddr)` |
| 同上 | DMA_BUF（bit1） | `idr_remove`（+0x40 id） |
| `tee_shm_fop_release` | 关闭 shm fd | `tee_shm_put` |

`release_registered_pages`（.text+0xafa0）：对 `pages[]` 中的页（`TEE_SHM_USER_MAPPED` 用 `unpin_user_pages`，否则 `put_page`/`__folio_put`）逐页释放；具体判断位与循环 [U06l]。
## 5. 异步调用引擎：`optee_msg_arg` 线格式、共享队列与 worker

> 本节回答：一次 `open_session`/`invoke`/`close`/RPC 请求如何离开系统调用，被 worker 送到 MiTEE VM，再把结果回填。所有偏移以本模块私有结构为准（见 §3）；与 UAPI 的对应见 §4。证据类型沿用 §0.3。

### 5.1 调用入口 `optee_do_call_with_arg`（.text+0x1a60，Ghidra 0x105bc4）

伪代码还原（反汇编 0x1a60–0x1b6c 逐条核对，[A]+[C]）：

```c
int optee_do_call_with_arg(tee_context *ctx, optee_msg_arg *arg)
{
    optee *o = ctx->teedev->priv;                 // ctx->teedev = *(ctx+0)？反汇编 0x1a74/0x1a80
    if (o->com_ops->get_vm_state() != 3) {        // com_ops+0x18；返回 3 才放行
        pr_err("mitee_dlkm: %s: %s: tee didn't bootup done, try later\n", ...);
        return -EAGAIN;                            // 0xfffffff5
    }
    down(&o->call_sem);                            // o+0x2c0，初值 1
    task = mitee_task_alloc(ctx, 1, arg);          // type 恒为 1
    if (IS_ERR(task)) {
        pr_err("... mitee task alloc failed\n");
        up(&o->call_sem);                          // ← 第 1 次 up（0x1b60）
        return -ENOMEM;                            // 0xfffffff4（0x1b64）
    }
    __wake_up(&o->worker_wq, 3, 1, NULL);          // o+0x2e0
    wait_for_completion(&task->done);              // task+0x18，不可中断、无超时
    mitee_task_free(ctx, task->id);                // 按 task+0x40
    up(&o->call_sem);
    return 0;                                      // 经 0x1b04 再 up 一次并返回
}
```

- **失败路径双重 up（已由反汇编确认）**：`0x1b5c–0x1b68` 先 `bl up`，再 `b 0x1b04`，在 `0x1b08` 又 `bl up`；即 `task_alloc` 失败时信号量计数从 0 被加两次（最多 +2）。此后可有两个调用同时通过 `down()`，原厂“全局串行化”设计被破坏。标注为缺陷，见 §5.7。
- `get_vm_state` 走 `com_ops+0x18`（`mitee_msgq_get_vm_state`，返回 `qdev+0xf0`）；因此**未完成 Gunyah 握手（vm_state<3）时所有 TEE 调用直接 -EAGAIN**，包括 open_session/invoke/close。close_session 忽略该错误（§4.7）。
- 任务对象 `task_alloc` 失败原因：`kmalloc(0x50)` 失败 → -ENOMEM（0xfffffff4）；`type != 1` 或 `idr_alloc` 失败 → -EINVAL（0xffffffea）；task 参数里 `type` 只有 1 被使用。
- 调用语义要点：`do_call_with_arg` 的返回值**不是**固件结果；固件结果在 `msg_arg->ret`/`ret_origin`（+0x14/+0x18）。成功返回仅表示已入队并完成了 worker 的一次往返。
- 调用者等待期间 `msg_arg` 必须保持有效（指向调用者分配的缓冲区）；`wait_for_completion` 不可中断、无超时，进程收到 SIGKILL 也不会提前返回，直到 worker `complete()` 后才由调用者释放栈/堆缓冲。因此正常情况下不存在“调用者提前释放 msg_arg 而 worker 仍在用”的 UAF；但若 worker 因 §5.6 的错误路径 BUG，调用者会永久 D 状态。

### 5.2 任务对象与状态机

`struct mitee_task`（0x50，kmalloc-80，GFP_KERNEL|__GFP_ZERO；字段见 §3.3）：

| 偏移 | 字段 | 说明 |
|---|---|---|
| 0x00 | `ctx` | `tee_context *` |
| 0x08 | `list` | 接入 `optee+0x2b0` 的双向链表节点（节点地址 = task+8） |
| 0x18 | `done` | completion（`.done`） |
| 0x20 | `wait` | swait_queue_head |
| 0x38 | `msg_arg` | 调用者的 `optee_msg_arg *`（不拷贝、仅存指针） |
| 0x40 | `id` | `idr_alloc(optee+0x298, task, 1, 0x7fffffff)` 得到的 id |
| 0x44 | `type` | 恒 1（“普通调用”）；其他值走 `invalid param` |
| 0x48 | `state` | 1=NEW（入队）、3=worker 已取出处理中、4=完成；未见 2/0 的其他值 [U09] |

`mitee_task_alloc(ctx,type,msg_arg)`（.text+0x3bbc）：
1. `kmalloc(0x50)`；失败返回 -ENOMEM。清零。
2. 写 `ctx`、自指 list、`state=1`、`type`；`msg_arg` 仅在稍后成功入 idr 后写（`task+0x38`）。
3. `type==1`：`mutex_lock(optee+0x268)` → `idr_alloc(optee+0x298, task, 1, 0x7fffffff, GFP_KERNEL)`；id 写入 `task+0x40`；`idr_alloc>0` 时 `task+0x38=msg_arg`，尾插到 `optee+0x2b0` 链表，解锁返回 task。
4. `idr_alloc<=0`（或 `type!=1`）：打印 `mitee_dlkm: %s: invalid param`（`mitee_task_alloc`），返回 -EINVAL。**已分配的 0x50 任务对象未 kfree**（泄漏；`idr_alloc` 失败也可能是内存不足，却返回 -EINVAL）。

`mitee_task_free(ctx,id)`（.text+0x3d0c）：`mutex_lock(optee+0x268)` → `idr_find`；找不到打印 `mitee_dlkm: %s: task id invalid`（`mitee_task_free`）；`idr_remove`→解锁→`kfree(task)`。找不到时 `kfree(NULL)` 安全。

### 5.3 `optee_msg_arg` 线格式与 0xec 上限

本模块私有 `optee_msg_arg` 头部 0x20 字节，与 6.6/6.18 UAPI/固件标准布局一致（`params[]` 逐项与 `tee_ioctl_param` 相同，0x20）。在共享队列槽里它从 **槽+0x14** 开始，因此槽内最大可容纳 0xec 字节的 msg_arg（0x14+0xec=0x100）。

| 偏移（arg 内） | 槽内偏移 | 大小 | 字段 | 说明 |
|---|---|---|---|---|
| 0x00 | 0x14 | 4 | `cmd` | 0=OPEN_SESSION、1=INVOKE、2=CLOSE_SESSION；RPC 请求时是 RPC 命令号（见 §6.13），worker 内联拦截 6/7 |
| 0x04 | 0x18 | 4 | `func` | invoke 的功能号（仅 open=0） |
| 0x08 | 0x1c | 4 | `session` | 会话 id（open 输出/invoke 输入） |
| 0x0c | 0x20 | 4 | `cancel_id` | open/invoke 传入 |
| 0x10 | 0x24 | 4 | `pad` | 0 |
| 0x14 | 0x28 | 4 | `ret` | 结果码（0/0xffff000e 等） |
| 0x18 | 0x2c | 4 | `ret_origin` | 0=未知、1=TA、2=通信/内核侧（本模块失败时写 2） |
| 0x1c | 0x30 | 4 | `num_params` | 参数个数 n |
| 0x20 | 0x34 | 0x20×n | `params[]` | `{attr u64, a u64, b u64, c u64}`；attr 低字节为类型（0..7，本模块拒绝 >7），0x100 为 META |

- **线格式长度公式**：`len = 0x20 + num_params*0x20`。**上限 0xec（236）→ num_params ≤ 6**。
- worker 在三个位置检查该上限（反汇编 `0x3f?`/`0x443?`/`0x451?` 附近，均跳 `fortify_panic("memcpy")`）：取任务组 TX（`len>0xec`）、收到 `0x80000002` 组下一轮 TX（`num_params` 来自 RX）、收到 `0x80000001` 回填任务（`num_params` 来自 RX）。
- **用户可控的超限路径**：`TEE_IOC_OPEN_SESSION` 允许 n≤30、`TEE_IOC_INVOKE` 允许 n≤31（由 `buf_len==sizeof(arg)+n*0x20` 与 0x400 上限决定，§4.5），但 `optee_open_session` 组 msg_arg 时 `num_params=n+2`、`optee_invoke_func` 时 `num_params=n`，**未在 ioctl 层把 n 限制到 4/6**。因此用户以 n=5 调 open_session 或 n=7 调 invoke，worker 在 TX 组包时触发 `memcpy` 的 fortify 检查 → `fortify_panic()`（致命路径）。[U09] 需要在实机上确认该路径是否必然 panic（与 CONFIG_FORTIFY_SOURCE、panic_on_oops 有关），以及是否有更早的拦截；重写实现**必须**把线格式参数上限当作硬边界，返回 -EINVAL 而不是进入致命路径。
- META 参数（attr 0x100 系）在本模块中只用于 open_session 的两个固定参数（attr=0x101），普通 invoke 的 0x100 位是否被 `to_msg_param` 保留见 §4.6。

### 5.4 共享队列（`optee+0x1d8`，0x90）与 TX/RX 槽（0x100）

`mitee_msg_queue_init`（.text+0x?，Ghidra 0x107a28）实现（反汇编/伪代码核对）：

```c
va = alloc_pages_exact(0x3000, GFP_KERNEL|__GFP_ZERO);   // 3 页物理连续
queue->pa = pa;                                           // queue+0x00
queue->field_8 = 0x100000003000;                          // queue+0x08（[U32]）
mutex_init(&queue->tx_lock);                              // queue+0x10（optee+0x1e8）
queue->tx_hdr  = va + 0x800;   queue->tx_data = va + 0x2000;  // queue+0x40/+0x48（optee+0x218/+0x220）
mutex_init(&queue->rx_lock);                              // queue+0x50（optee+0x228）
queue->rx_hdr  = va + 0x000;   queue->rx_data = va + 0x1000;  // queue+0x80/+0x88（optee+0x258/+0x260）
*(u64 *)(va + 0x10)   = 0x10;                              // RX 头 size
*(u64 *)(va + 0x810)  = 0x10;                              // TX 头 size
```

共享 3 页布局（VA 相对 `va`，页内偏移）：

| 区域 | 偏移 | 内容 |
|---|---|---|
| RX 头 | 0x0000–0x07ff（只用前 0x18） | `u64 head@0`、`u64 tail@8`、`u64 size@0x10=16`（其余 0，[U09] 是否固件还用其它字段未确认） |
| TX 头 | 0x0800–0x0fff | 同结构；size 位于 `0x810` |
| RX 数据 | 0x1000–0x1fff | 16 个 0x100 槽 |
| TX 数据 | 0x2000–0x2fff | 16 个 0x100 槽 |

- 头字段宽度经反汇编确认是 **u64**（`ldr x`/`stlr x`；0x40a4 读 head、0x40b8 读 tail、0x40a8 读 size）。§3.2 旧表中“u32 head/tail@+4”描述有误，以本节为准（已同步修订 §3.2）。
- 满/空判定：`new_head=(head+1)%size; if (new_head==tail) 满`；发送后 `head=(head+1)%size`；接收侧 `head` 为生产者位置、`tail` 为消费者位置，`head==tail` 为空（worker TX 满判定与 RX 空判定分别见 5.5）。
- `mitee_msg_queue_deinit`：`free_pages_exact((pa - _memstart_addr)|0xffffff8000000000, size)`；queue+8 低 32=0x3000 作为 size。
- 3 页的物理地址经 `round_trip_call(cmd=10)` 交给 MiTEE（见 §6.4）；`queue+0x08` 的 0x1000/0x3000 组合含义 [U32]（可能与固件共享页描述符有关）。
- **TX/RX 槽线格式（0x100）**：

| 槽内偏移 | 大小 | TX（Linux→MiTEE） | RX（MiTEE→Linux） |
|---|---|---|---|
| 0x00 | 4 | `magic=0x4d49` | `magic=0x4d49`（不匹配 → 打印 `invalid magic`，BUG） |
| 0x04 | 4 | `version=1` | `version=1`（不匹配 → `invalid version`，BUG） |
| 0x08 | 4 | 0（保留；发布时被清零） | 解析时忽略 |
| 0x0c | 4 | `task id` | `task id`（最终响应时用于 `idr_find`） |
| 0x10 | 4 | `task type`：1=首次，2=后续确认（worker 收到服务请求后回发） | `status`：0x80000001=最终结果；0x80000002=中间服务请求；其他值 → BUG |
| 0x14 | 0xec | `optee_msg_arg`（按 `min(len,0xec)` 拷贝；其余保持 0） | `optee_msg_arg`（≥ len 的字节为 0） |

反汇编证据（worker TX）：`0x40c8` 置 `magic/version` 的两个 u32；`0x40e4 stp wzr,w22` 写 `+8=0`、`+0xc=task id`；`0x40e8 str w20,[x8,#16]` 写 task type；`0x40ec memcpy` 写 `+0x14` 0xec 字节。RX 槽被 worker 读入栈后，原槽 0x100 清零（`0x0`-`0xff` 共 32 个 qword 写 0）。
- 槽的 `task type` 在首轮是 `task->type`（恒 1），第二/后续轮由 worker 置 2；同一 `task id` 在整次调用中不变。
- **RX 槽 msg_arg 的字段偏移**即 §5.3：`status` 在槽+0x10，`msg_arg.cmd` 在槽+0x14，`ret` 在槽+0x28，`ret_origin` 在槽+0x2c，`num_params` 在槽+0x30，`params[]` 在槽+0x34。

### 5.5 worker 主循环（`mitee_worker`，.text+0x3da0，2016 B）

线程创建见 §2.6（`kthread_create_on_node(mitee_worker, optee, ...)`，任务指针存 `optee+0x2f8`）。函数无返回路径，也没有任何 `kthread_should_stop()` 检查（反汇编 0x3da0–0x4580 范围内无该调用；见下缺陷）。

伪代码（逐步还原；行号指 `decompiled/mitee_decomp.c` 的 worker 区间 L3052–L3589）：

```c
for (;;) {
    atomic_inc(&optee->loop_counter);                     // optee+0x2d8（L3157；仅用于 abort 日志 iVar7+1）
    if (task_list_empty(&optee->task_list)) {             // optee+0x2b0
        wait_event_interruptible_custom(&optee->worker_wq);  // optee+0x2e0；信号(-4)打印 abort 后重等
    }
    mutex_lock(&optee->task_lock);                        // optee+0x268
    task = first_task(optee->task_list);                  // 链表节点=task+8
    if (task) { list_del(task); mutex_unlock(); }
    else { mutex_unlock(); printk("task list empty"); continue; }

    id = task->id; type = task->type; ctx = task->ctx; arg = task->msg_arg;
    state = 3;                                            // task+0x48
    if (arg) { len = arg->num_params*0x20 + 0x20;
               if (len > 0xec) fortify_panic("memcpy");
               memcpy(stack_arg, arg, len); } else memset(stack_arg, 0, 0xec);
    ktime_get_real_ts64(&stack_ts);                       // 结果未被后续使用（[U09]）

    do {                                                  // 每轮发送/接收
        tx_slot = &tx_data[tx_head];
        tx_slot->magic=0x4d49; version=1; +8=0; id=id; type=cur_type; // cur_type: 首轮=1，后续=2
        memcpy(&tx_slot->arg, stack_arg, 0xec);
        tx_head = (tx_head+1)%16;                         // TX 满 → "tx buf full" → BUG
        // 踢一次轮询：
        do {
            optee_bm_timestamp();
            rc = com_ops->round_trip_call(&round_args);// round_args 初值 {0x80000000,0,0,0,0}
            if (rc) BUG();                             // brk #0x800
            atomic_notifier_call_chain(&optee->notifier, 1, NULL); // memlog 唤醒
            optee_bm_timestamp();
            if (round_args[0] != 2) break;
            round_args = {0x80000002, 0, 0, 0, 0};     // 再问一次，直到 !=2
        } while (1);
        // 取 RX 槽（RX 空 → "rx buf empty" → BUG）
        rx_slot = &rx_data[rx_tail]; copy to stack; memset(slot,0,0x100);
        rx_tail=(rx_tail+1)%16;
        if (rx_slot->magic != 0x4d49 || version != 1) BUG();
        status = rx_slot->status;                          // 槽+0x10
        if (status == 0x80000001) {                        // 最终结果
            task = idr_find(optee+0x298, rx_slot->task_id);
            if (!task) { printk("task id invalid..."); BUG(); }
            len = rx.slot.arg.num_params*0x20 + 0x20;
            if (len > 0xec) fortify_panic("memcpy");
            memcpy(task->msg_arg, &rx_slot->arg, len);
            task->state = 4; complete(&task->done);
            break;                                         // 回到外层等待
        }
        if (status != 0x80000002) { printk("invalid msg type: %#x"); BUG(); }
        // 中间服务请求：先写 ret_origin=2（槽+0x2c），按 arg.cmd 处理
        arg_ret_origin(slot) = 2;
        switch (arg.cmd) {
        case 6: /* SHM_ALLOC：见下 */
        case 7: /* SHM_FREE ：见下 */
        default: optee_rpc_cmd(ctx, optee, &rx_slot->arg);  // 含 0x5a 回调、supp、逐命令处理
        }
        // 把处理过的 RX arg 作为下一轮 TX（type=2）再发；cur_type=2
        memcpy(stack_arg, &rx_slot->arg, rx.arg.num_params*0x20+0x20);
        ktime_get_real_ts64(&stack_ts);                   // 再次，结果未用
        cur_type = 2;
    } while (1);
}
```

**`SHM_ALLOC`（cmd==6，status==0x80000002）的内联实现**（worker L3470–L3499）：

- 校验 `num_params==1`、`params[0].attr==1`，否则 `ret=0xffff0006`。
- `type=params[0].a`；`size=params[0].b`：

| type | 动作 | 得到对象 |
|---|---|---|
| 0 | `optee_rpc_cmd_alloc_suppl(ctx, size)` | supp shm（见 §6.12） |
| 1 | `tee_shm_alloc(ctx, size, 0x81)` | 内核池 shm（flags 含 0x80 + 0x1） |
| 2 | `tee_shm_alloc(ctx, size, 0x83)` | 内核池 shm（带 id；0x80+0x2+0x1） |
| 其它 | — | `ret=0xffff0006` |

- 失败（IS_ERR）→ `ret=0xffff000c`（OUT_OF_MEMORY）。
- 成功 → `params[0].attr=0xa`（写 u32 10，高 32 清 0）、`params[0].a=*(u64*)(shm+0x08)`（物理地址）、`params[0].b=*(u64*)(shm+0x18)`（size）、`params[0].c=(u64)shm`（内核 tee_shm 指针）；`ret=0`。注：反汇编确认 a 取自 `shm+8`、b 取自 `shm+0x18`、c 就是 shm 指针；`attr=0xa` 不是 6.6 UAPI 的 5/6/7，属于与 MiTEE 的私有约定 [U09]。
- 返回值 `ret` 随后被放进下一轮 TX 的 msg_arg 回给固件。

**`SHM_FREE`（cmd==7，status==0x80000002）**（worker L3452–L3463）：

- 校验 `num_params==1`、`params[0].attr==1`、`params[0].b != 0`，否则 `ret=0xffff0006`。
- `type=params[0].a`：`type∈{1,2}` → `tee_shm_put(shm=&params[0].b)`；`type==0` → `optee_rpc_cmd_free_suppl(ctx, shm=&params[0].b)`（反汇编确认传两参；函数从被释放的 supp 请求取 id，见 §6.12）；其它 → `ret=0xffff0006`。
- 成功时 `ret` 清 0，`ret_origin` 保持前面写入的 2。

**其他 cmd（含 0x5a 回调、3/4/5/0x14/0x15、0x6–0x13）**：worker 直接把 RX msg_arg 交给 `optee_rpc_cmd(ctx, optee, arg)`（§6.13），其写入的 `ret`/`ret_origin` 随后随 TX type=2 回给固件。

**本轮循环的停止条件**：只有收到 `status==0x80000001` 才结束该 task 的往返并 `complete`；`0x80000002` 可以无限循环（没有重试次数上限，固件可让内核线程无限循环；`optee+0x2d8` 计数器没有上限判断 [U09]）。

### 5.6 worker 错误路径与日志（静态确认）

| 触发 | 日志原文（%s 实参） | 结果 |
|---|---|---|
| `task_list` 取不到任务（罕见，锁内空链表） | `mitee_dlkm: %s: task list empty`（`mitee_yielding_call`） | 解锁后继续外层循环 |
| 等待期间收到 -ERESTARTSYS | `mitee_dlkm: %s: [%d] task abort`（`mitee_worker`） | 打印后重新进入等待（不退出、不处理任务） |
| TX 环满 | `mitee_dlkm: %s: tx buf full`（`mitee_msg_enqueue`）→ `msg enqueue err: %d` | 跳 `0x108678` 附近 `brk #0x800`（BUG） |
| TX 组包参数非法（num_params 过大/空指针检查） | `mitee_dlkm: %s: invalid param`（`mitee_msg_enqueue`）→ `msg enqueue err` | BUG |
| `len>0xec`（取任务/组下一轮/回填） | — | `fortify_panic("memcpy")` |
| RX 环空 | `mitee_dlkm: %s: rx buf empty`（`mitee_msg_dequeue`）→ `msg recv dequeue err: %d` | BUG |
| RX magic 错 | `mitee_dlkm: %s: invalid magic`（`mitee_msg_unpack`）→ `msg unpack err: %d` | BUG |
| RX version 错 | `mitee_dlkm: %s: invalid version`（`mitee_msg_unpack`）→ `msg unpack err: %d` | BUG |
| RX status 不是 0x80000001/2 | `mitee_dlkm: %s: invalid msg type: %#x`（`mitee_yielding_call`） | BUG |
| 最终响应的 task id 不在 idr | `mitee_dlkm: %s: task id invalid, maybe task aborted`（`mitee_yielding_call`） | BUG |
| `round_trip_call` 返回非 0 | 无（`rc!=0` 直接跳） | BUG |
| kCFI 类型哈希不匹配（com_ops 调用点） | 无 | `brk #0x8228`（kCFI trap） |

- 反汇编确认 worker 范围内存在 `brk #0x800`（如 .text 0x4510、0x454c 及 0x407c 附近）；`brk #0x800` 为内核 `BUG()` 指令（DEBUG_BUGVERBOSE 的 BUG 编码），不是可恢复错误。因此**任何固件/共享内存异常（TX/RX 队列状态、槽头、状态字、task id）都可能直接触发内核 BUG/panic**，而 `round_trip_call` 失败（例如 vm_state 回退）也会 BUG。重写时应改为返回错误并恢复 worker 循环。
- 现象：等待信号的逻辑把 `prepare_to_wait_event()` 返回 -ERESTARTSYS 当作日志事件并重新等待；返回其他非 0 值时反而落入“取任务”路径（此时链表为空 → `task list empty` 循环），因此不会因伪唤醒崩溃。

### 5.7 缺陷、竞态与安全清单（异步链）

1. **失败路径双重 `up()`**（§5.1）：`task_alloc` 失败后 `call_sem` 计数增加两次，破坏串行化；如果反复制造 `task_alloc` 失败（如内存压力、`idr_alloc` 失败），信号量计数可不断累加，后续并发进入 `wait_for_completion` 的调用数不受限 [U09b]（影响面取决于故障可重复性）。
2. **`idr_alloc` 失败泄漏 0x50 对象**并返回 -EINVAL；失败原因不可区分。
3. **用户可控的 0xec 超限致命路径**（§5.3）。
4. **固件驱动状态错误 → 内核 BUG**（§5.6）；worker 无恢复/重启机制；`round_trip_call` 返回 -1 时直接 BUG。
5. **`kthread_stop()` 可能永久阻塞**：`cleanup_module` 在销毁任务 idr/msg_queue 后调用 `kthread_stop(optee+0x2f8)`（源码 `cleanup_module` L1205-1238），但 worker 函数没有任何 `kthread_should_stop()` 检查，也没有退出路径；`kthread_stop()` 只会唤醒它，唤醒后再次因链表空而进入等待（等待只检查信号，不检查 should_stop），kthread_stop 将一直等待线程退出完成 → 模块卸载挂起（且此前的 idr/msg_queue 已销毁，后续 worker 若拿到任务将 UAF）。静态分析如此，[U09c] 需在实机用 `rmmod` 验证（也可能因内核 kthread_stop 的完成机制在信号唤醒路径返回而意外退出，但从代码看不到该出口）。
6. **无超时/不可中断等待**：`wait_for_completion` + `down()`；worker BUG 后所有后续调用者永久 D 状态，无法 kill。
7. **每次轮询都调用 `atomic_notifier_call_chain(memlog,1)`**：在无 memlog 注册时也调用，但 notifier 链为空安全；若 memlog 已注册，每次往返最多两次唤醒来更新计数（无实际数据，只是计数+waitqueue）。
8. **ktime_get_real_ts64 结果未用**（每轮/每次重试调用）：疑为历史遗留（[U09]）；不影响功能但浪费。
9. **TX 槽数据中的未初始化残留**：TX 组包只 memcpy `len` 字节到 `stack_arg`，而 `stack_arg` 只在循环开始时整体清 0；后续轮次若 `len` 比前一轮短，尾部仍是上一轮数据；发送时固定 memcpy 0xec（含残留），固件会看到前一轮的字节。RX 槽在每次取走后清零。重写时应每轮先清零 0xec 缓冲。
10. **`ret_origin` 复用为 2**：中间请求（0x80000002）固定把 `ret_origin` 写 2 后再处理，最终响应会保留 RPC 处理函数写入的值；对于 cmd 6/7 成功路径 `ret_origin` 仍为 2（非 0）。固件如何解释 [U09]。

### 5.8 与 §4 的接口约定（重写时的等价性要求）

- `open_session`/`invoke` 传入的 `msg_arg` 由调用者 kmalloc，`do_call` 成功返回后必须检查 `msg_arg->ret`/`ret_origin` 并回写到用户 arg（§4.7 已给出各自行为）。
- `close_session` 忽略 `do_call` 返回值（仍返回 0，除非 kmalloc 失败），`close_session_helper` 也不查链表；release 路径对未摘链/残留会话发 cmd=2。
- `TEE_IOC_CANCEL` 永不到达固件（直接 -EACCES）；没有取消正在执行的任务的机制（worker 中运行的 task 不可取消）。
- 任务 id 的可见范围：`ctx` 不参与 idr 查找，任何有效的 `task id` 都可被最终响应匹配；由于调用串行化（正常情况下同一时刻只有一个 task），固件拿到的 `task id` 回显即对应唯一任务。但在双重 up 缺陷下可并发两个 task，固件串行响应可能导致结果串号（见 §5.7 第 1 项）。
## 6. mitee_ipc 平台驱动、Gunyah msgq 握手与 round_trip 消息格式

> 本节对应 `mitee-oemvm` 节点（`xiaomi,mitee-hlos-ipc`）与 `mitee_msgq_*` 系列函数，是 MiTEE VM 与 Linux 之间的唯一控制/数据通道。行号指 `decompiled/mitee_dlkm.decomp.c`；关键结构见 §3.7。

### 6.1 DT 解析、probe 与 `struct qdev`

`mitee_msgq_probe`（decomp L4808–4938，Ghidra 0x109f88）按以下顺序执行（[C]+[A]）：

1. `qdev = devm_kmalloc(&pdev->dev, 0x210, GFP_KERNEL|__GFP_ZERO)`；`qdev+0x00=&pdev->dev`；`pdev->dev.driver_data = qdev`（`pdev+0xa8`）。失败返回 -ENOMEM（函数从 kmalloc 失败直接走 `LAB` 返回 -12）。
2. `ring = kmalloc(0x538, GFP_KERNEL|__GFP_ZERO)` → `qdev+0xc0`；初始化：head/tail=0、`size=0x20`（32 项）、entries[32] 清零（+0x10..+0x50f）、spinlock@+0x510=0、`completion.done@+0x518=0`、swait@+0x520。失败 → -ENOMEM。
3. `fastcall = kmalloc(0x88, GFP_KERNEL|__GFP_ZERO)` → `qdev+0xc8`；`flag@+0=0`、5×u64@+8..+0x28=0、mutex@+0x30、spinlock@+0x60=0、`completion.done@+0x68=0`、swait@+0x70。失败 → -ENOMEM。
   - **失败路径不释放已分配的 ring/fastcall**（kmalloc 失败时直接返回；反汇编未见 kfree），内存泄漏。
4. `of_property_read_u32(node, "gunyah-shm-label", &qdev->label@0x84)`；失败打印 `failed to read label info %d` 并返回负错误。
5. `of_find_property(node, "xiaomi,master", NULL)` 存在与否写入 `qdev+0x88`（bool）；**不存在则 -EINVAL**（这是 probe 的硬性条件）。
6. 解析 `shared-buffer` phandle：`__of_parse_phandle_with_args(node, "shared-buffer", 0, 0, 0, args)`；成功且 args.node 非 0：
   - `of_address_to_resource(args.node, 0, &res)` → `qdev+0x08=res.start`、`qdev+0x10=res.end`；失败打印 `of_address_to_resource failed!` 返回 -EINVAL；
   - `qdev+0x68 = res.start`（shared_pa），`qdev+0x70 = res.end-res.start+1`（shared_size）；`qdev+0x78` 保持 0（未做 dma 映射）。
   - 否则（未提供 shared-buffer）：`qdev+0x78 = dma_alloc_attrs(&pdev->dev, 0x400000, &qdev->shared_pa@0x68, GFP_KERNEL, 0x40)`；失败返回 -ENOMEM（LAB_0010a278）；成功：`qdev+0x10 = pa+0x3fffff`（end）、`qdev+0x70=0x400000`。
     - 4MB 是硬件默认缓冲区大小；**attrs=0x40** 需在 6.18 核对（见 §9）。
7. 若 `master`：读 `peer-name` u32 到 `qdev+0x8c`（失败写 0）；设置 rm notifier：`notifier_block` 在 `qdev+0x90`，回调 `mitee_msgq_rm_cb`，优先级 `0x7fffffff`（`qdev+0xa0`）；调用 `gh_rm_register_notifier(&qdev->notifier)`（Ghidra 未显示实参，按结构推断 [U]）。
8. `qdev+0xb0 = gh_msgq_register(5)`（Ghidra 中的 5 为 label 参数；返回值未检查）。
9. 创建接收线程：`qdev+0xb8 = kthread_create_on_node(mitee_recv_task_fn, qdev, NUMA_NO_NODE, "mitee_msgq_recv_task")`；仅当返回有效指针时 `wake_up_process()`；创建失败不检查、不清理（kthread_create 返回 ERR_PTR 时也会被存下并在后续无处理）。
10. `g_msgq_dev = qdev`。
11. `mutex_init(qdev+0x1a0, "&qdev->shm_mutex")`；`rhashtable_init(qdev+0xf8, &shm_rhash_params)`；**失败只打印 `mitee msgq: rhashtable_init error %d`，仍返回 0**（后续表操作会崩溃）。
12. `qdev+0x1d0` 自指链表头（secmem）；`mutex_init(qdev+0x1e0, "&qdev->secmem_mut")`。返回 0。

**`struct qdev`（0x210，devm 分配）关键偏移**（与 §3.7 一致；+0x00 = `&pdev->dev`）：

| 偏移 | 字段 | 说明 |
|---|---|---|
| 0x08 | `res.start` | shared-buffer 资源起点 |
| 0x10 | `res.end` | 资源终点（含） |
| 0x68 | `shared_pa` | 共享区物理基址（cmd 10 返回） |
| 0x70 | `shared_size` | 共享区大小（cmd 11 用） |
| 0x78 | `dma_va` | 默认 dma_alloc_attrs 的 VA（仅无 shared-buffer 时） |
| 0x80 | `static_handle` | share_static_mem 得到的 Gunyah memparcel handle |
| 0x84 | `label` | DT `gunyah-shm-label` |
| 0x88 | `master` | DT `xiaomi,master` 是否存在 |
| 0x8c | `peer_name` | DT `peer-name` |
| 0x90 | `rm_notifier` | notifier_block：回调+0、next+8、priority+0x10（=+0xa0） |
| 0xa8/0xaa | `host_vmid`/`peer_vmid` | rm_cb 写入的 u16 |
| 0xb0 | `gh_msgq_handle` | `gh_msgq_register(5)` 返回值 |
| 0xb8 | `recv_kthread` | 接收线程 task |
| 0xc0 | `ring` | 0x538 异步响应环 |
| 0xc8 | `fastcall` | 0x88 同步响应对象 |
| 0xd0/0xd8 | `msgq_pa`/`msgq_size` | round_trip(12) 记录（Linux 3 页队列） |
| 0xe8/0xec | `msgq_handle`/`msgq_label` | 握手时 share_mem_contiguous 的输出/标签 |
| 0xf0 | `vm_state` | 0/1/2/3（见 6.2） |
| 0xf8 | `rhashtable` | shm handle → 节点（key=handle） |
| 0x1a0 | `shm_mutex` | 保护 rhashtable |
| 0x1d0 | `secmem_list` | lend 出的 secmem 节点链表 |
| 0x1e0 | `secmem_mutex` | 保护 secmem_list |

**`mitee_msgq_remove`（decomp L4941–5011，Ghidra 0x10a2fc）**：
1. `rhashtable_free_and_destroy(qdev+0xf8, rh_free_fn=NULL(kfree), NULL)`（回调只是 `kfree`）。
2. 若 `ghd_rm_get_vmid(qdev->peer_name, &peer)` 与 `ghd_rm_get_vmid(1, &host)` 都成功：
   - `mask = (1<<peer)|(1<<host)`；`ghd_rm_mem_reclaim(qdev->static_handle@0x80, 0)`（失败打印 `%s: mitee msgq Gunyah reclaim failed`）；
   - `qcom_scm_assign_mem(qdev->res.start, qdev->res.end - res.start + 1, &mask, {host,7}, 1)`。
3. 重新解析 `shared-buffer`：若**没有**该属性（即默认 dma 分配分支）：`complete(fastcall+0x68)`、`complete(ring+0x518)`、`kfree(ring)`、`kfree(fastcall)`；若有该属性：不释放 ring/fastcall（泄漏）。
4. **未做**：`gh_msgq_unregister(handle)`、`gh_rm_register_notifier` 注销、`kthread_stop(recv_kthread)`、`dma_free_attrs`、`ghd_rm_mem_unshare` 返回值检查、把 qdev 置 NULL（`g_msgq_dev` 仍指向 devm 内存，卸载后悬空）。
   因此卸载/重新 probe 后存在 kthread 使用已释放 ring/fastcall、notifier 悬空、`g_msgq_dev` UAF 等缺陷。
5. 返回 0。

### 6.2 vm_state 状态机、rm notifier 与握手流程

`vm_state`（qdev+0xf0）是模块内全部“是否可通信”判断的唯一依据：

| 值 | 何时进入 | 含义/校验 |
|---|---|---|
| 0 | 初始（kzalloc） | 未开始 |
| 1 | rm_cb 收到 peer VM `vm_status==2`（VM 启动） | 已开始共享静态内存；do_call 仍拒绝（要求 3）；round_trip 要求 ≥2 也拒绝 |
| 2 | 收到 MiTEE type 0 / msg_id 0 且 `len==0`，回送确认后；或 msg_id 1 处理期间 | 握手进行中；round_trip 允许，任务不可下发 |
| 3 | 收到 MiTEE type 0 / msg_id 2 | 就绪：`optee_do_call_with_arg` 要求 `get_vm_state()==3`；round_trip 要求 ≥2 |
| — | rm_cb 的 `vm_status==0xb`（VM 停止） | 释放共享内存，但**代码不重置 vm_state**（仍保留原值；风险 [U12]） |

**rm_cb（`mitee_msgq_rm_cb`，decomp L5014–5064，Ghidra 0x10a474）**：(nb, event, data)，`nb=qdev+0x90`，故 `qdev = nb-0x90`。
- 只处理 `event==0x56100008`（事件枚举名待核 [U12]）。`data` 指向 payload：`{u16 vmid@0, u16 rsvd@2, u8 vm_status@4, u8 os_status@5, u16 app_status@6}`。
- `vm_status` 只处理 0x02 / 0x0b；用 `ghd_rm_get_vmid(qdev->peer_name)` 得到 peer vmid，用 `ghd_rm_get_vmid(1)` 得到 host vmid；仅当 payload.vmid == peer vmid 才生效：
  - `vm_status==2`：`vm_state=1`；`qdev+0xa8=host_vmid`、`qdev+0xaa=peer_vmid`；`share_static_mem(qdev)`（失败打印 `%s: mitee msgq failed to share memory`，直接返回）；成功后 `mitee_rpc_register_callback(0,0,mitee_msgq_rpc_callback)` 与 `(0,1,mitee_msgq_rpc_callback)`。
  - `vm_status==0x0b`：`unshare_static_mem(qdev, host_vmid, peer_vmid)`。
- 返回 `NOTIFY_OK`(0)。

**消息头（0x50，Linux↔MiTEE 统一格式）**（[C]+[A]，recv L5146–5193，round_trip L4524–4534/4604–4614）：

| 偏移 | 大小 | 字段 | Linux 发出的值 | 接收侧检查 |
|---|---|---|---|---|
| 0x00 | 8 | magic | `"XIAOMSGQ"` → u64 `0x5147534d4f414958` | 必须相等，否则打印 `msgq data magic num is wrong!` |
| 0x08 | 4 | type | 2=fastcall 请求、3=异步请求（round_trip）；握手响应也用 2 | 0=VM 请求、1=保留、4=异步应答、5=fastcall 应答；其他打印 `unknown msg type from mitee %x` |
| 0x0c | 4 | len | 0x28（round_trip/握手响应）、0x28（msg_id 0 的 echo） | 接收时 `len`（头字段）>0xf0 → `msgq data length is too long!`；type 0 对 `len` 的期望见下 |
| 0x10 | 4 | flags/server-id | `0x8000`（round_trip 与握手响应） | type 0 请求：`(flags>>16)==0x8000`，否则 `unknown server id` |
| 0x14 | 4 | msg_id | 0（round_trip） | type 0 请求：0/1/2；其他 `unknown msg_id 0x%x` |
| 0x18 | 8 | 保留 | 0 | 忽略 |
| 0x20 | 8 | 保留 | 0 | 忽略 |
| 0x28 | 8 | cmd | 请求命令号（round_trip：args[0]） | type 4/5 应答：`args[0]` 首个 u64 |
| 0x30…0x48 | 4×8 | arg[0..3] | args[1..4] | type 4/5 应答的其余 4 个 u64 |

- `gh_msgq_send(handle=qdev+0xb0, msg, len, 0)` 的 `len` 参数：round_trip/握手 cmd 5 & 0xc 用 0x50；msg_id 0 的 echo 用 0x28。
- 结构体各字段按小端放置；`type`/`len` 是相邻的两个 u32（合起来是 u64 `0x00000028_0000000X`）。

**recv_task_fn 对 type 0（MiTEE 请求）的处理**（decomp L5149–5217、5219–5226）：

| msg_id | 期望 len | 动作 | 结果状态 |
|---|---|---|---|
| 0 | 0（否则打印 `incorrect msg length` 但仍继续） | 若 `vm_state>1` 打印 `mitee msgq: msgq state error`；`flags \|= 0x8000`；用**同一块 0x50 缓冲**再 `gh_msgq_send(qdev+0xb0, buf, 0x28, 0)`；`vm_state=2` | 等待后续 msg_id 1/2 |
| 1 | 0（否则打印 `incorrect msg length` 后继续） | `flags \|= 0x8000`；填 type=2、len=0x28、cmd=5、arg0=`qdev+0x68`(shared_pa)、arg1=0x200000、arg2=`qdev+0x80`(static handle)、arg3=`qdev+0x84`(label)，`gh_msgq_send(...,0x50)`；`__const_udelay(0x147aeb8)`；`share_mem_contiguous(qdev, qdev+0xd0, qdev+0xd8, label=qdev+0xec, &handle=qdev+0xe8)`；再发 type=2/len=0x28/cmd=0xc，arg0=`qdev+0xd0`、arg1=`qdev+0xd8`、arg2=`qdev+0xe8`、arg3=`qdev+0xec`，`gh_msgq_send(...,0x50)` | 仍为 2（未改）|
| 2 | 0（否则打印 `incorrect msg length`） | `vm_state=3`；不回送 | 就绪 |
| 其他 | — | 打印 `mitee msgq: unknown msg_id 0x%x` | — |

注意（[U]，固件协议语义待核）：msg_id 0 的确认是把同一缓冲按 0x28 字节回送，其 type 保持 0，仅 flags 增加 0x8000；msg_id 1 的应答 cmd=5 携带共享缓冲区和静态 handle，随后 cmd=0xc 携带 3 页任务队列的 pa/size/handle/label；msg_id 2 是 MiTEE 宣告就绪。`vm_state` 置 3 后 `optee_do_call_with_arg` 才开始工作。

### 6.3 接收线程 `mitee_recv_task_fn` 与应答分发

`mitee_recv_task_fn(qdev)`（decomp L5067–5321，Ghidra 0x10a5bc，1252 B）流程：

```c
buf = kmalloc(0xf0, GFP_KERNEL|__GFP_ZERO);            // 若失败 dev_err + 返回 -1
while (!kthread_should_stop()) {
    memset(buf, 0, 0xf0);                             // 逐字段清零，等价整体清零
    rc = gh_msgq_recv(qdev->gh_msgq_handle, buf, 0xf0, &size, 0);
    if (rc<0 || size>0xf0) { dev_err("Failed to receive the msg with status %d", rc); }
    else if (*(u64*)buf != 0x5147534d4f414958) printk("msgq data magic num is wrong!");
    else if (len_field > 0xf0) printk("msgq data length is too long!");
    else switch (type) {
        case 0: ...;   // 握手/VM 请求（见 6.2）
        case 1: 打印 process data state error / "warining, should not reach here";
        case 4: 异步应答；见下；
        case 5: fastcall 应答；见下；
        default: printk("unknown msg type from mitee %x", type);
    }
}
kfree(buf); return rc;
```

- **type 4（异步应答）**：若 `vm_state!=3` 打印 `mitee msgq process reply state error` 但仍继续；仅当 `len==0x28`：取 `ring=qdev+0xc0`，`raw_spin_lock(ring+0x510)`；`new_head=(head+1)%size`；若 `new_head==tail` → 打印 `mitee msgq: recv_queue is full` 并放弃本条；若 `head>0x20` → 陷阱（`brk #0x5512`，`SoftwareBreakpoint(0x5512)`）；否则将 `msg[0x28..0x48]` 的 5 个 u64 写入 `ring->entries[head]`（每项 0x28，起始 `ring+0x10`），`head=new_head`，解锁并 `complete(ring+0x518)`。长度不是 0x28 → 打印 `incorrect data size for reply`。
- **type 5（fastcall 应答）**：若 `vm_state<2` 打印 `process fastcall state error` 但仍继续；仅当 `len==0x28`：取 `fastcall=qdev+0xc8`，`raw_spin_lock(fastcall+0x60)`；若 `flag!=0` → 跳转打印 `mitee msgq: recv_queue is full`（复用同一字符串）；否则将 5 个 u64 拷到 `fastcall+8..+0x28`，`flag=1`，解锁并 `complete(fastcall+0x68)`。长度不是 0x28 → 打印 `incorrect data size for fastcall reply`。
- **type 1**：先（若 `vm_state<2`）打印 `mitee msgq process data state error`，随后无条件打印 `mitee msgq: warining, should not reach here `（原文有拼写错误与尾随空格）→ 该类型无实际功能。
- **停止条件**：`kthread_should_stop()` 在循环开始与每次结尾检查；线程可被 `kthread_stop()` 正常停止（与 worker 不同）。
- 接收缓冲为 0xf0，但消息头 0x50 之外允许最多 0xf0；代码只对 type 0/4/5 关心 len，type 1/其他不校验内容。
- **`gh_msgq_recv` 阻塞**在 gunyah 驱动上；`remove` 不停止该线程，卸载后线程可能继续访问已释放的 ring/fastcall（见 §6.1 缺陷）。

### 6.4 `mitee_msgq_round_trip_call` 命令表与阻塞语义

`mitee_msgq_round_trip_call(args[5])`（decomp L4473–4690，Ghidra 0x109a10）是 `com_ops` 的 `round_trip` 回调（+0x20），同时被以下路径调用：

| 调用者 | args[0] | 行为 |
|---|---|---|
| `init_module`（L~1010） | 10 | 取共享区前 2MB：`args[0]=qdev+0x68`（pa）、`args[1]=0x200000`、`args[2]=1`；用于 optee 共享内存池/共享区映射 |
| `mitee_memlog_probe`（L~2009） | 11 | 取后半区：`args[0]=qdev+0x68+0x200000`、`args[1]=qdev+0x70-0x200000`（若 size 为 0x400000 则 2MB）；用于 memlog 共享 buffer |
| `mitee_msg_queue_register`（L~2905） | 12 | **不发消息**：`qdev+0xd0=args[1]`（queue pa）、`qdev+0xd8=args[2]`（queue size=0x3000）、`qdev+0xec=0`；args 由模块构造 `{0xc, optee+0x1d8(pa), 0x3000, 0, 0}` |
| `optee_worker`（L3364、L3542） | 负数（0x80000000 / 0x80000002） | 异步轮询（见 §5.5）：type=3 发出、等待 ring 应答；返回 0 时将应答 5 个 u64 写回 args |
| `mitee_smc_notify_{connect,signal,data}`（§6.6） | 0xd | type=3 异步请求，携带 SMC 通知打包参数；返回值 = args[0] 或 rc |

**命令分支**（args[0] 按 `(int)` 解释）：

| 条件 | 需要 vm_state | 动作 | 返回值 |
|---|---|---|---|
| `g_msgq_dev==NULL` | — | 打印 `mitee msgq: driver didn't initialized, try later` | -1 |
| `(int)args[0] < 0`（异步轮询） | ≥2，否则打印 `mitee msgq: msgq didn't set up, try later` 并 -1 | 发 type=3/len=0x28/flags=0x8000/cmd=args[0]/args[1..4]；等 `ring+0x518` completion；`raw_spin_lock(ring+0x510)`；若 `head==tail` 循环等待；`tail>0x20` → 陷阱；从 `ring->entries[tail]` 读 5 个 u64 写回 args；清该项并 `tail=(tail+1)%size`；解锁 | 0 |
| `args[0]==0xc` | — | 记录 `qdev+0xd0=args[1]`、`qdev+0xd8=args[2]`、`qdev+0xec=0`，**不发送** | 0 |
| `args[0]==0xb` | — | `args[0]=qdev+0x68+0x200000`、`args[1]=qdev+0x70-0x200000`，不发送 | 0 |
| `args[0]==0xa` | — | `args[0]=qdev+0x68`、`args[1]=0x200000`、`args[2]=1`，不发送 | 0 |
| 其余（正数命令） | ≥2，否则同上 -1 | 锁 `fastcall+0x30`；发 type=2/len=0x28/flags=0x8000/cmd=args[0]/args[1..4]；`wait_for_completion(fastcall+0x68)`；`raw_spin_lock(fastcall+0x60)`；若 `flag==0` → 打印 `failed to get fastcall reply` 与 `read msg from mitee vm failed with 0x%x`，返回 -1；否则读 `fastcall+8..+0x28` 的 5 个 u64 写回 args，清零 flag 与 5 个值，解锁 | 0 |

- **同步与异步的实现**：正数命令走 `fastcall`（type=2 发、type=5 收），负数命令走 `ring`（type=3 发、type=4 收）。接收由 `recv_task_fn` 完成（§6.3）。
- **无超时、不可中断**：`wait_for_completion()` 等待；若 MiTEE 不回，调用者（含 worker 线程）永久阻塞。`round_trip_call` 的 -1 只有两种：驱动未初始化或 vm_state<2（fastcall 应答 flag 未置位时也会返回 -1，但它只会在 completion 被触发后才检查，所以等价于固件设置了应答但 flag 异常）。
- **worker 场景**：`round_trip_call` 非 0 → worker 走 `BUG()`（`brk #0x800`）；因此 vm_state 在 worker 运行期间回退（如 VM 重启）会直接让内核进入 BUG 路径，而不是优雅返回 [U09]。
- **`ring`/`fastcall` 应答来源**：MiTEE 的 type 4/5 消息必须带 `len==0x28` 且 5 个 u64 放在 msg+0x28..+0x48。type 5 的 5 个值被 `recv_task` 写到 `fastcall+8..+0x28`（顺序一致）；type 4 的 5 个值写入 `ring->entries[head]`（顺序一致）。
- **异步应答队列项结构**：`u64 v[5]`（0x28）；ring 头 `size=0x20`（32 项），`head` 为生产者（recv 线程）索引、`tail` 为消费者（round_trip 调用者）索引；**head==tail 判空**；满判定在 recv 侧 `(head+1)%size == tail`。
- **`fastcall` 标志语义**：`flag=1` 表示有未被读取的应答；`round_trip` 读取时会清零 flag 和 5 个槽；recv 侧若 flag 已为 1 则打印 `recv_queue is full`（实为重复应答/丢包提示，字符串沿用错误）。
### 6.5 共享缓冲区的分配、共享与释放

qdev 有两类共享内存：

1. **静态共享区**（DT `shared-buffer` 或默认 4MB DMA）：用于 optee shm 池、memlog 和（握手 cmd=5）交给 MiTEE 的前 2MB。`qdev+0x68/0x70` 是 pa/size，`qdev+0x80` 是 Gunyah 共享 handle，`qdev+0x84` 是 label。
2. **任务队列**（3 页 `alloc_pages_exact(0x3000)`，§5.4）：握手 cmd=0xc 时通过 `share_mem_contiguous` 共享给 MiTEE，handle/label 在 `qdev+0xe8/0xec`。

**`mitee_msgq_share_mem_contiguous(qdev, pa, size, label, &handle)`（decomp L5462–5536）**：

```c
u16 host = qdev->host_vmid, peer = qdev->peer_vmid;
mask = 1ULL << host;                                   // 当前属主：host
dest[2] = {{host,6},{peer,6}};                         // qcom_scm_assign_mem 的 vmperm（u16 vmid,u16 perm? 实际 4 字节/项封装）
rc = qcom_scm_assign_mem(pa, size, &mask, dest, 2);    // 把内存共享给 host+peer（perm 6）
if (rc) { printk("%s: mitee msgq qcom_scm_assign_mem failed addr=%llx size=%llx err=%d"); return rc; }
acl = kmalloc(0xc);                                    // {n=2, {host,6,0}, {peer,6,0}}
sgl = kmalloc(0x16);                                   // {u32 n=1, u16 rsvd, u64 ipa=pa, u64 size}
rc = ghd_rm_mem_share(0, 0, label, acl, sgl, NULL, &handle);
if (rc) {
    printk("%s: mitee msgq gh_rm_mem_share failed addr=%llx size=%llu err=%d");
    qcom_scm_assign_mem(pa, size, &(1<<host|1<<peer), {host,7}, 1);  // 回滚给 host
}
kfree(acl); kfree(sgl); return rc;
```

- ACL 布局（0xc）：`u32 n=2@0`；项 0 `u16 vmid=host@4, u8 perm=6@6, u8 rsvd@7`；项 1 `u16 vmid=peer@8, u8 perm=6@10, u8 rsvd@11`。
- SGL 描述符（0x16）：`u32 n=1@0`、`u16@4`、`u64 ipa@6`、`u64 size@0xe`（非对齐打包，需 `__attribute__((packed))` 等价物）。
- `ghd_rm_mem_share(0,0,label,acl,sgl,0,&handle)`：前两参为 0（vm?），第 6 参 0（flags?），handle 输出 32 位（`local_80` 是 u32）。
- 若两个 kmalloc 失败（ACL/SGL）→ 返回 -ENOMEM，**未回滚 qcom_scm_assign_mem**（内存已给 peer 但无 handle），bug。
- 返回值为负错误码；成功时 `handle` 为 u32。

**`mitee_msgq_share_static_mem(qdev)`（decomp L5324–5333）**：`share_mem_contiguous(qdev, qdev->res.start, qdev->res.end-qdev->res.start+1, qdev->label, &qdev->static_handle@0x80)`。Ghidra 标为 void，但 rm_cb 使用其返回值（非 0 打印 `%s: mitee msgq failed to share memory`）——实际返回共享结果。

**`mitee_msgq_unshare_static_mem(qdev, host, peer)`（decomp L5429–5459）**：`ghd_rm_mem_reclaim(qdev->static_handle@0x80, 0)`（失败打印 `%s: mitee msgq Gunyah reclaim failed`）；`qcom_scm_assign_mem(res.start, res.end-res.start+1, &((1<<host)|(1<<peer)), {host,7}, 1)`。无返回值。

**`mitee_msgq_remove`**：见 §6.1 第 2 步，用 `ghd_rm_mem_reclaim(qdev+0x80)` + `qcom_scm_assign_mem(..., {host,7})` 释放静态共享区。注意这里 `qdev->host_vmid/peer_vmid` 重新由 vmid 查询得到，而不是用 rm_cb 记录值。

**与共享区相关的握手命令（recv_task type 0/msg_id 1）**：
- 先回复 type=2/len=0x28/cmd=5，4 个参数 `{shared_pa@qdev+0x68, 0x200000, static_handle@qdev+0x80, label@qdev+0x84}`；
- 然后（`__const_udelay` 后）共享 3 页任务队列并回复 type=2/len=0x28/cmd=0xc，参数 `{queue_pa@qdev+0xd0, queue_size@qdev+0xd8, queue_handle@qdev+0xe8, queue_label@qdev+0xec}`。
- 第 2 条中的 queue_pa/queue_size 来自 `mitee_msg_queue_register` 的 round_trip(12)（`{0xc, optee_queue.pa, 0x3000,0,0}`），handle 是 `share_mem_contiguous` 的输出，label 传 0（round_trip(12) 把 qdev+0xec 置 0）。

### 6.6 SMC notify 导出 API（`mitee_smc_notify_{connect,signal,data}`）

三个函数是模块的 GPL 导出符号（`ksymtab_gpl`；`.data` 中无模块内调用者）。它们**并非直接发 SMC**，而是通过 `round_trip_call`（cmd=0xd，正数 → fastcall 路径）与 MiTEE 交互。参数为 u32 打包（[C]+[A]，Ghidra 地址 0x107718/0x1077dc/0x1078a0）：

| 函数 | 原型（推断） | args[0] | args[1]（packed） | args[2] | 返回 |
|---|---|---|---|---|---|
| `connect(a,b)` | `int connect(u32 a, u32 b)` | 0xd | `(b & 0xffffffff) \| ((a & 0xff) << 32) \| (1ULL << 40)` | 0 | 若 round_trip rc==0 返回 `(int)args_reply[0]`，否则 rc；结果==-1 时打印错误 |
| `signal(a,b,c)` | `int signal(u32 a, u32 b, u64 c)` | 0xd | `(b & 0xffffffff) \| ((a & 0xff) << 32) \| (1ULL<<41) \| (1ULL<<48)` | `c & 0xff` | round_trip 的 rc；非 0 打印 |
| `data(a,b,buf,len)` | `int data(u32 a, u32 b, void *buf, u32 len)` | 0xd | 见下（分块，含 `len<<48` 与 bit42/bit40） | — | 恒 0 |

- `connect` 的 args[1] 实际为 `CONCAT44(a,b) & 0xffffffffff | (1<<40)`：只保留 a 的低 8 位；`connect(0, 0xa0b0c0d)` 得 `0x000001000a0b0c0d`。
- `signal` 对应 `CONCAT44(a,b) & 0xffffffffff | 0x1020000000000`（bit41 与 bit48 置位）；`signal(0, token, 0xc)` 得 args[1]=`0x0001020000000000 | token`、args[2]=0xc。
- **`data`**：把 `buf` 按最多 0x18 字节分块发送；第一块 args[1] 的 `len<<48` 中 `len` 是**传输总长度**，并与 bit42（`0x40000000000`）一起置位；后续块用 `(0x3<<40)|(chunk_len<<48)`（decomp L2780–2820；`uVar5` 看起来是上一轮返回的“剩余长度”，但来源未逐行核对 [U22]）。每个块的负载放在 `args[2..4]`（消息 +0x38/+0x40/+0x48），返回值恒 0。
- **TUI 依赖**：TUI init 调 `connect(0, 0xa0b0c0d)` 并把返回值保存为 `token`；`tui_ioctl(0x7405)` 调 `signal(0, token, 0xc)`。详见 §8.5。

### 6.7 PMU / bench（`optee_bench_ts_*`）

- 全局：`optee_bench_ts_rwsem`（读写信号量）、`optee_bench_ts_global`（bench buffer 的内核映射，0 表示未开启）。
- 开启/关闭：`optee_bm_enable()` / `optee_bm_disable()` 通过 `on_each_cpu_cond_mask(..., &__cpu_online_mask)` 对所有在线 CPU 执行：
  - 开启：`PMUSERENR_EL0 = 5`；`PMCR_EL0 = 0xe`；`PMCNTENSET_EL0 = 0xffffffff80000000`；`PMCR_EL0 = (PMCR_EL0 & 0x3e) | 1`。
  - 关闭：`PMUSERENR_EL0 = 0`；`PMCR_EL0 = (PMCR_EL0 & 1) | 0x3e`。
  - `optee_bm_enable/disable` 在本模块中**无调用者**（死代码；init 是否直接调 `optee_pmu_setup` 见 §2.6）。
- **`optee_bm_timestamp()`（decomp L51–100）**：`down_read(&rwsem)`；若 `global==0` 直接返回；否则 `preempt_disable`；`cpu=smp_processor_id()`；若 `cpu < global[0]`：
  - `seq = atomic_fetch_inc(&global[cpu*0x62 + 1])`（即每 CPU 块 +0x08 的 u64 原子计数器）；`slot = seq & 0x1f`；
  - 写 `global[cpu*0x62 + slot*3 + 3] = PMCCNTR_EL0 << 6`；`+4 = x30`（调用点 LR）；`+5 = 0x20000000`；
  - `up_read`；`preempt_enable`。
  - 即每 CPU 块 0x310 字节：`+0x08` 原子计数器，30 个槽（从 +0x18 起，每槽 0x18 = `{pmccntr<<6, lr, 0x20000000}`）。`global[0]` 同时是 CPU 数量上限。
  - **越界风险**：`slot & 0x1f` 允许 slot=31，槽写入位置 `+0x18+31*0x18 = +0x300..0x317`，而每 CPU 块仅 0x310 字节 → 最后 8 字节越界到下一 CPU 块（最后一个 CPU 越出整个 buffer）；[U29]。
- RPC cmd 0x14（见 §6.13）：`num_params==1 && attr==1`；`params[0].a==0` → `memremap(params[0].b, params[0].c, MEMREMAP_WB=1)` 写入全局（失败 → ret=0xffff0006）；`params[0].a==1` → `memunmap(global); global=0; ret=0`。`down_write`/`up_write` 保护全局指针与 memremap。
- 共享内存中的 bench buffer 格式（`global[0]=nr_cpus`、每 CPU 0x310 块）属于**固件侧消费**的布局；[U29]。

### 6.8 RPC 回调注册与分发（optee+0xa8/+0xd8）

- 数据结构：`optee+0xa8` = mutex（0x30）；`optee+0xd8` = 回调链表头；节点 0x20：`{list@0, fn@0x10, id0@0x18(u32), id1@0x1c(u32)}`。
- `mitee_rpc_register_callback(id0, id1, fn)`（decomp L5661–5720）：`kmalloc(0x20)`（**未检查 NULL**）；`node->id0=id0; node->id1=id1; node->fn=fn`；锁 mutex 后遍历链表，若已有同 `(id0,id1)` 的旧节点则摘链（**不 kfree，泄漏**）；把新节点尾插（`__list_add` 到 head 前）；解锁。**没有注销 API**。
- 调用登记（模块内）：
  - `mitee_msgq_rm_cb`：`(0,0)` 与 `(0,1)` → `mitee_msgq_rpc_callback`（VM 启动时；重复事件会重复注册并泄漏旧节点）；
  - `tui_ioctl(0x7406)`：`(1,3)` → `tui_process_tuisvc_callback`（每次 ioctl 都会调用注册；同一 key 被覆盖但旧节点泄漏）。
- **分发（RPC cmd 0x5a，optee_rpc_cmd default 分支 L5932–5996）**：
  - `id1 = (u32)params[0].a`、`id0 = (u32)params[0].b`；锁 `optee+0xa8`；遍历 `optee+0xd8`，匹配节点 `id0/id1`（`params[0]` 是 arg+0x20，id1@+0x28、id0@+0x30）。
  - **id1 != 3**：`arg->ret = fn(&params[0].a, 0, 0, 0)`（`args` 指向 `params[0].a`；fn 的 4 个参数为 args, va, size, out32）。
  - **id1 == 3（TUI 约定）**：`args = (params[1].attr & 0xff) ? &params[1].a : NULL`；`params[2]` 为 memref：
    - 若 `(params[2].attr & 0xff)==0`：`va=0,size=0`；
    - 否则 `shm=params[2].c`（由 `from_msg_param` 转好的内核 tee_shm 指针）；为 NULL → 打印 `mitee: callback invalid shm`，`arg->ret=0xffff0006`；`tee_shm_get_pa(shm,0,&pa)` 失败打印 `callback invalid shm pa, rc %d`；成功则 `va=tee_shm_get_va(shm, params[2].a - pa)`、`size=params[2].b`；
    - 调 `arg->ret = fn(args, va, size, &out32)`；`params[2].b = (u64)out32`（写回 8 字节）；
  - 找到并执行后 `break`；未找到则循环结束，**解锁并返回**（`arg->ret` 不写，[U23]）。
  - 若 `arg==NULL` → 设计上返回 -EINVAL（实际路径会先 `param_3[5]` 解引用，[U23]）。
  - 错误：`param[2].c==NULL` / `tee_shm_get_pa` 失败等 → `arg->ret=0xffff0006`。

### 6.9 `optee_shm_register/unregister` 回调：Gunyah memparcel 共享

`tee_shm_register(ctx, addr, len, flags)` 成功后由 tee core 调 `optee_clnt_ops->shm_register` 或 `optee_supp_ops->shm_register`（两者都指向 `mitee_msgq_shm_register`）；`tee_shm_put` 最后一个引用时调对应 unregister。

**`mitee_msgq_shm_register(ctx, shm, pages, num_pages, start)`（decomp L3673–4005，Ghidra 0x10883c）**：
1. 拒绝 supp 设备：若 `ctx->teedev == optee->supp_dev` → 打印 `%s mitee msgq: do not support supp !`，返回 -EACCES（-0xd）。
2. `optee_check_mem_type(start, num_pages)`；非 0 → 直接返回其错误（[U06]）。
3. `sgt = kmalloc(0x10, GFP_KERNEL|__GFP_ZERO)`；`sg_alloc_table_from_pages_segment(sgt, pages, num_pages, offset=0, size=num_pages<<12, max_segment=0xffffffff, GFP_KERNEL)`；失败返回错误（先 kfree sgt）。注意 size 用 `num_pages<<12`，**未用 shm->size**。
4. ACL `kmalloc(0xc)`：`{n=2, {host,6}, {peer,6}}`；`hyp_assign_table(sgt, {host}, 1, {host,peer}, {6,6}, 2)`；失败打印 `%s: hyp_assign_table mem failed with err=%d`（`assign_sgt_perm`）但**继续执行**（用已返回的 iVar14，不提前退出）。
5. `sgl = sgt_to_gh_sgl_desc(sgt, sgt->nents)`；失败 → 返回 -ENOMEM（清理 ACL/sgt）。
6. `ghd_rm_mem_share(0, 0, 0, acl, sgl, 0, &handle)`；失败打印 `%s mitee msgq shared memory failed with rc (0x%d)` 并置 handle=0。
7. `kfree(acl); kfree(sgl)`。若 share 失败 → 走错误清理（见 10）。
8. 成功：`node = kmalloc(0x20, GFP_KERNEL)`；`node->shm=shm`、`node->sgt=sgt`、`node->handle=handle`（u32）；在 `qdev+0x1a0` 锁下 `rhashtable_insert_fast(qdev+0xf8, key=handle)`；插入失败（已存在/ENOMEM）→ 打印 `%s mitee msgq: add handle failed: %d!` 并走错误清理。
9. 成功：**`*(u64*)(shm+0x48) = handle`**（tee_shm 的私有字段，见 §3.4），返回 0。
10. 错误清理：若 handle 非 0 → `ghd_rm_mem_reclaim(handle,0)`；`hyp_assign_table(sgt, {host,peer}, 2, {host}, {7}, 1)`；`sg_free_table(sgt)`；`kfree(sgt)`；打印（若第 8 步失败）后返回错误（插入失败被映射为 -EEXIST 之类 [U25]）。

**`mitee_msgq_shm_unregister(ctx, shm)`（decomp L4008–4086）**：
1. 取 `handle = *(u64*)(shm+0x48)`；kmalloc 0x40 组 RPC arg：`cmd=5@0`、`num_params=1@0x1c`、`params[0].attr=5@0x20`、`params[0].c=handle@0x38`；失败 → -ENOMEM。
2. 在 `qdev+0x1a0` 锁下 `rhashtable_lookup_fast(qdev+0xf8, &handle)` 取 node → `sgt=node->sgt`（未找到 → sgt=0）。
3. `mitee_shm_rem_mem_handle(qdev, handle)`（从表中删除并释放节点；细节 [U25]）；`*(u64*)(shm+0x48)=0`。
4. 向 MiTEE 发送：`param_ops->do_call(ctx, arg)`（cmd=5，可能触发 worker 的 0x80000001/2 流程）；非 0 打印 `mitee msgq: Unregister SHM id 0x%llx rc %d`。
5. `ghd_rm_mem_reclaim(handle,0)`（失败打印 `mitee msgq mem_reclaim: failed with 0x%llx %d`）；`hyp_assign_table(sgt, {host,peer}, 2, {host}, {7}, 1)`；`sg_free_table(sgt)`；`kfree(sgt)`；`kfree(arg)`。
6. 返回 **`ghd_rm_mem_reclaim` 的返回值**（不是 do_call 的）。
7. 风险：若第 2 步未找到 sgt（表不一致、重复 unregister），`sgt=0` 仍会传入 `hyp_assign_table`/`sg_free_table` → 空指针解引用；`mitee_shm_rem_mem_handle` 先删除节点，do_call 失败后无法恢复；[U25]。

**`mitee_msgq_shm_unregister_supp(ctx, shm)`（decomp L4280–4332）**：与上相同，但**不发 do_call/cmd=5**、不分配 arg；取 handle→查 sgt→`mitee_shm_rem_mem_handle`→`ghd_rm_mem_reclaim`→`hyp_assign_table(sgt,{host,peer},2,{host},{7})`→`sg_free_table`/`kfree`→返回 reclaim rc。

**`optee_check_mem_type`（`param_1=start`, `param_2=num_pages`，[U06]）**：
- 若 `virt_addr_valid(start)`（或等价“线性映射”）且 `pfn_is_map_memory(virt_to_phys?)` → 返回 0；
- 否则用 `find_vma`/VMA 遍历，找到覆盖 `[start, start+len)` 的 VMA 时检查 `vma->vm_flags & 0x1c`（0x1c 对应 VM_IO/VM_PFNMAP/VM_DONTEXPAND 等之一组）非 0 → 返回 -EINVAL；否则 0。
- 具体位域与 6.6/6.18 对应关系、以及 `pfn_is_map_memory` 的索引均为 [U06]；实现重写时必须改为更稳妥的 `pin_user_pages`+页属性检查。

**`sgt_to_gh_sgl_desc(sgt, nents)`（decomp L4753–4805）**：
- 需 `sgt->nents >= nents`；`kmalloc(nents*0x10 + 6)`；输出 `{u32 n=nents; {u16 rsvd, u64 ipa, u64 size}×nents}`（每项 0x10，起始 +6 与 +0xe）；
- IPA 计算用 `page_to_phys`: `(page & ~0x3) + ...` 形式（Ghidra 表达式），size = `page->...`（`sg` 的 length 字段，来自页面 4K<<order）；
- 项数超过预期时 `SoftwareBreakpoint(1)`；分配失败打印 `mitee msgq: generate sgl_desc failed, no memory`；[U27]。
### 6.10 secmem lend/alloc（RPC 回调 id0=0）与内存 SGT 辅助

**`mitee_alloc_memory_sgt(size, &sgt)`（decomp L1807–1958）**：按 `order=9..0` 循环 `__alloc_pages(GFP_KERNEL, order)` 直到成功；把 `{page, order, list}` 记录在 `kvmalloc(0x20)` 的节点里；`sg_alloc_table` 并按 `page, offset=0, length=PAGE_SIZE<<order` 填充；失败时释放已分配页。返回 0/负错误。具体布局与错误清理 [U26]。

**`mitee_free_memory_sgt(size, sgt)`（decomp L1769–1806）**：逐项按 `order = fls((len - 1) >> 12)` 反推阶数并 `__free_pages`；`sg_free_table`；释放记录节点。size 参数用作循环边界（`size` 可能被视为字节数或页数，[U26]）。

**`mitee_msgq_secmem_lend(out_handle, sgt, size)`（decomp L4335–4441）**：
```c
acl = kmalloc(8);                                      // {n=1, {vmid=peer, perm=7}}
rc = hyp_assign_table(sgt, {host}, 1, {peer}, {7}, 1); // host→peer，perm 7
if (rc) { printk("%s: mitee msgq hyp_assign_table mem failed with err=%d", "assign_sgt_perm_lend"); goto fail; }
sgl = sgt_to_gh_sgl_desc(sgt, sgt->nents);
rc = ghd_rm_mem_lend(0, 0, 0, acl, sgl, NULL, &handle); // LEND（不是 share）
kfree(sgl); kfree(acl);
if (rc) { if (handle) ghd_rm_mem_reclaim(handle,0); goto fail; }
node = kmalloc(0x28, GFP_KERNEL);                      // {sgt@0, handle@8, size@0x10, list@0x18}
if (!node) { ghd_rm_mem_reclaim(handle,0); goto fail; }
node->sgt=sgt; node->handle=handle; node->size=size;
lock(qdev+0x1e0); list_add_tail(node+0x18, qdev+0x1d0); unlock;
*out_handle = handle; return 0;
fail:
hyp_assign_table(sgt, {peer}, 1, {host}, {7}, 1);      // 回滚给 host
mitee_free_memory_sgt(size, sgt); return rc;
```
- ACL 布局 8 字节：`u32 n=1@0`、`u16 vmid=peer@4`、`u8 perm=7@6`、`u8 rsvd@7`。
- 失败时打印 `mitee msgq lend memory failed with rc (%d)` 或 `mitee msgq %s: hyp_assign_table mem failed with err=%d`。
- `ghd_rm_mem_lend(0,0,0,acl,sgl,0,&handle)`：第三参 0（label 未用），第六参 0（flags），handle 为 u32。

**`mitee_msgq_rpc_callback(param_1)`（decomp L5336–5426，Ghidra 0x10aad4）**：作为 RPC `(id0=0,id1=0)` 与 `(0,1)` 回调（§6.8 通用路径，args 指向 `&params[0].a`）：`op=args[0]`，要求 `args[1]==0`，`arg=args[2]`。

| op | 条件 | 动作 | 回写/返回 |
|---|---|---|---|
| 0 | `args[1]==0` | `size=args[2] & 0xffffffff`；`alloc_memory_sgt(round_up(size,0x1000), &sgt)`；`secmem_lend(&handle, sgt, size)` | 成功：`args[0]=handle`、`args[1]=size`，ret=0；失败：ret=0xffff0006（alloc 失败或 lend 失败；lend 失败时 sgt 已被释放） |
| 1 | `args[1]==0` | `handle=args[2]`；锁 `qdev+0x1e0`，在 `qdev+0x1d0` 链表找 `node->handle==handle`；摘链；`ghd_rm_mem_reclaim(handle,0)`；`hyp_assign_table(sgt, {peer}, 1, {host}, {7}, 1)`；`kfree(node)`；`free_memory_sgt(node->size, sgt)` | ret=0；未找到 handle 时走同一路径并以**链表头当作节点**（Ghidra：`plVar5=head` 后直接 `lVar6=plVar5[-3]`、`kfree(plVar5-3)`）→ 非法 kfree/垃圾 sgt，属严重缺陷 [U26] |
| 其它 | — | 打印 `mitee msgq: unknown cmd` | ret=0xffff0006 |

- 注意 args[0] 被当作 op，同时该位置也是回写字段（成功时改为 handle）；args[1] 被要求为 0，成功时回写 size。
- 回调本身在 RPC 0x5a 的 `arg->ret` 上返回 0/0xffff0006（见 §6.8）；对 (0,1) 也走同一函数。

### 6.11 supplicant 生命周期（`optee_supp_*`）

`struct optee_supp` 位于 `optee+0xe8`（0x90，见 §3.1）：mutex@+0x00、ctx@+0x30（optee+0x118）、next_id@+0x38（初始 -1）、req_list@+0x40（optee+0x128）、idr@+0x50（optee+0x138）、completion@+0x68（done@+0x68、swait@+0x70，即 optee+0x150/+0x158）。

**打开/释放**：
- `optee_open(ctx)`（clnt/supp 两个设备共用）→ `optee_open_common(ctx, 1)`：`ctxdata=kmalloc(0x40)`；若 `ctx->teedev == optee->supp_dev`：锁 supp.mutex，若 `optee+0x118 != 0` → 解锁、kfree ctxdata、返回 -EBUSY（错误码 `0xfffffff0` = -16）；否则 `optee+0x118 = ctx`；解锁。然后 `mutex_init(ctxdata)`、`ctxdata->sess_list` 自指（+0x30）；`*(u8*)(ctx+0x16) = 1`（`cap_memref_null=1`）；`ctx->data = ctxdata`。
- `tee_open` 在 `ops->open` 成功后置 `ctx+0x15=0`（`supp_nowait=0`）；内核 API `tee_client_open_context` 会把它置 1。
- `tee_release` → `optee_release_supp(ctx)`：释放 ctxdata 中的会话（逐个 `close_session_helper`）；若 `optee+0x180`（supp_wq）非 0 → `destroy_workqueue`（**模块内从未赋值，分支不可达 [U41]**）；最后 `optee_supp_release(optee+0xe8)`。
- `optee_supp_release`（decomp L6133–6190）：加锁（supp.mutex）；遍历 idr 中每个项：`idr_remove`、`item->ret=0xffff000e`、`complete(item+0x30)`；遍历 req_list：摘链、`in_flight=0`、毒化指针、`ret=0xffff000e`、`complete`；最后 `supp.ctx=0`、`next_id=-1`；解锁。**不 kfree 请求项**（由等待者 thrd_req 在 kfree；若没有等待者则泄漏）。
- `optee_supp_uninit`（L6123–6130）：仅 `idr_destroy(supp.idr)`。
- 请求项 `optee_supp_req`（0x50）：list@0；`in_flight`(u8)@0x10；`cmd`(u32)@0x14；`ret`(s32)@0x18；`num_params`(u32)@0x20；`params*`@0x28；completion@0x30（done@0x30、swait@0x38）。

**`optee_supp_thrd_req(ctx, cmd, n, params)`（decomp L6193–6268）**：
- 若 `optee->supp.ctx==NULL` 且 `ctx->supp_nowait != 0` → 返回 `0xffff000e`（不排队）。
- `item=kmalloc(0x50, GFP_KERNEL|__GFP_ZERO)`；失败 → `0xffff000c`（注意返回的是 TEE 错误码，不是 -ENOMEM）。初始化 completion@0x30、swait@0x38、`cmd@0x14`、`num_params@0x20`、`params@0x28`。
- 锁 supp.mutex；把 item 插入 `req_list` 尾（`optée+0x128`）；`in_flight=1`；解锁；`complete(optee+0x150)` 唤醒 recv。
- `wait_for_completion_interruptible(item+0x30)` 循环：被信号打断后加锁；若 `supp.ctx==NULL` → 若 in_flight 则摘链、清标志、毒化；解锁；`item->ret=0xffff000e` 并结束；否则继续等待。
- 返回 `item->ret`，kfree item。

**`optee_supp_recv(ctx, &func, &num_params, params)`（decomp L6271–6369）**：
1. `*num_params==0` → -EINVAL（`0xffffffea`）。
2. 对调用方参数数组 `params[0..n-1]`（内部 `tee_param` 0x20）：先释放残留 memref 引用（`type=attr&0xff ∈ {5,6,7}` 且 `shm@+0x18 != 0` → `tee_shm_put`）。
3. 校验所有参数 `(attr | 0x100) == 0x100`（即 attr 只允许 0 或 0x100），否则 -EINVAL。`skip = (params[0].attr == 0x100)`。
4. 循环：锁 supp.mutex；若 `next_id != -1` → -EINVAL（上一个请求未发送）；若 `req_list` 为空 → 解锁并 `wait_for_completion_interruptible(optee+0x150)`（被信号打断 → 返回 `-ERESTARTSYS`，低 32 位 0xfffffe00）；有请求则：检查 `n - skip >= item->num_params`（否则 -EINVAL）；`idr_alloc(supp.idr, item, 1, 0, GFP_KERNEL)`（失败 -ENOMEM）；摘链；`in_flight=0`；毒化；解锁。
5. 若 `skip`：`params[0] = {attr=0x103, a=id, b=0, c=0}`，请求参数拷贝到 `params[1..]`，`*num_params = item->num_params + 1`；否则 `next_id=id`，请求参数拷贝到 `params[0..]`，`*num_params = item->num_params`。
6. `*func = item->cmd`；返回 0。

**`optee_supp_send(ctx, ret, n, params)`（decomp L6372–6442）**：
- `n==0` → -EINVAL；锁 supp.mutex。
- 若 `next_id == -1`：要求 `params[0].attr == 0x103`，`id=params[0].a`，`skip=1`；否则 `id=next_id`，`skip=0`。
- `item = idr_find(supp.idr, id)`；找不到 → `-ENOENT`（`0xfffffffe`，return 低 32 位）。
- 要求 `n - skip == item->num_params`，否则 -EINVAL。`idr_remove`；`next_id=-1`；解锁（后续不再持锁）。
- 对每个 `item->params[i]`：type 6/7（MEMREF_OUTPUT/INOUT）→ 仅复制用户参数的 `b`（size，+0x10）；type 2/3（VALUE_OUTPUT/INOUT）→ 复制 a/b/c（+8/+0x10/+0x18）；其他类型不回写。
- `item->ret = ret`；`complete(item+0x30)`；返回 0。
- 注意：从 ioctl 到这两个函数的参数转换（`params_from_user_supp`/`params_to_supp`/`params_to_user` 等）见 §4.6/§4.8；这两个函数拿到的是内部 0x20 布局数组。

### 6.12 `optee_rpc_cmd_alloc_suppl` / `free_suppl`

`optee_rpc_cmd_alloc_suppl(ctx, size)`（decomp L5591–5629）：
- 组 `param={attr=3, a=0, b=size, c=0}`；`optee_supp_thrd_req(ctx, 6, 1, &param)`。
- 若返回 0：锁 `optee+0xe8`（supp.mutex），`shm = tee_shm_get_from_id(*(optee+0x118), (u32)param.c)`，解锁，返回 shm 指针；否则返回 `-ENOMEM`（`0xfffffffffffffff4`，ERR_PTR）。
- 注意 supp 将 id 放在 `param.c`（内存布局 +0x18）；`tee_shm_get_from_id` 返回 NULL 时调用方（worker）不检查（只做 IS_ERR 判断）→ 后续解引用 NULL（[U30]）。

`optee_rpc_cmd_free_suppl(ctx, shm)`（decomp L5632–5658）：
- 组 `param={attr=3, a=0, b=shm->id(shm+0x40), c=0}`；先 `tee_shm_put(shm)`；再 `optee_supp_thrd_req(ctx, 7, 1, &param)`；忽略返回值。
- **注意**：worker 的 `SHM_FREE type=0` 分支传的是 `(ctx, shm)` 两个参数（反汇编 0x4328 处 x1 仍是 `params[0].b` 的 shm 指针；Ghidra 的调用显示丢了 x1），不是“从最后一个请求取 id”。

### 6.13 `optee_rpc_cmd` 命令表（worker 的 RX 0x80000002 服务处理）

`optee_rpc_cmd(ctx, optee, msg_arg)`（decomp L5723–6041，Ghidra 0x10b29c）被 worker 在 `status==0x80000002` 且 `cmd∉{6,7}` 时调用（cmd=6/7 已在 worker 内联处理，§5.5）。参数偏移：`cmd=arg+0`、`num_params=arg+0x1c`、`params[0].attr=arg+0x20`（仅看低字节）、`params[0].a/b/c=arg+0x28/+0x30/+0x38`。所有写入 `arg->ret`（+0x14）；错误值为 `0xffff0006`（除非特别注明）。

| cmd | 条件 | 行为 | ret |
|---|---|---|---|
| 3 GET_TIME | n==1 且 `attr&0xff==2` | `ktime_get_real_ts64`：`params[0].a=tv_sec`、`params[0].b=tv_nsec` | 0 |
| 4 NOTIFICATION | n==1 且 `attr&0xff==1` | `a=op`、`b=id`；`entry=wq_entry_get(optee+0x68, id)`（不存在则 kmalloc 0x38 新建并加入队列：`list@0, completion.done@0x10, swait@0x18, id@0x30`）；`a==1` → `complete(entry+0x10)`；`a==0` → `wait_for_completion(entry+0x10)` 后加锁摘链并 `kfree(entry)`；其他 a → 失败 | 0/0xffff0006 |
| 5 SUSPEND | n==1 且 `attr&0xff==1` | `msleep_interruptible((u32)params[0].a)`（毫秒） | 0 |
| 6..0x13 | （注意：6/7 已被 worker 拦截；这里 8..0x13 主要由固件发起，6/7 走不到） | **supp 路径**：`ret_origin=2`；`tmp=kmalloc(n*0x20)`；`from_msg_param(optee, tmp, n, &arg->params[0])`；失败 → ret=0xffff0006；否则 `arg->ret = optee_supp_thrd_req(ctx, cmd, n, tmp)`，再 `to_msg_param(optee, &arg->params[0], n, tmp)`（失败 → ret=0xffff0006）；kfree(tmp) | supp 返回值/0xffff0006 |
| 0x14 BENCH | n==1 且 `attr&0xff==1` | `a==0` → `global=memremap(b,c,MEMREMAP_WB=1)`（写 `up_write`）；`a==1` → `memunmap(global); global=0`；其他 → 失败（memremap 返回 0 也算失败） | 0/0xffff0006 |
| 0x15 I2C | n==4，`attr&0xff` 依次必须为 1,1,7,2 | 见下 | 0/0xffff000e/0xffff0006 |
| 0x5a CALLBACK | 任意 n | 见 §6.8：按 `params[0].a` 低32=id1、`params[0].b` 低32=id0 查回调表并调用 | 回调返回值/0xffff0006；未找到不写 |
| default（0,1,2,>0x15,0x5b.. 及所有未列出的命令） | — | 同 supp 路径（**所有未知命令都会转发 supplicant**；0x0/0x1/0x2 也不例外） | supp 返回值/0xffff0006 |

**0x15（I2C）细节**（decomp L5841–5931）：
- 分配 `tmp=kmalloc(0x80)`（即 4×0x20）；`from_msg_param(optee, tmp, 4, &arg->params[0])`；失败 → 0xffff0006。
- 校验 `tmp[0].attr==1`、`tmp[1].attr==1`、`tmp[2].attr==7`、`tmp[3].attr==2`；否则 0xffff0006。
- `adapter=i2c_get_adapter((int)tmp[0].b)`（NULL → 0xffff0006）；`chip=tmp[0].c`；`mode=tmp[0].a`（0=读、1=写，其他 → 0xffff0006）；`flag=tmp[1].a`。
- 若 `flag & 1`（10 位地址）：要求 `adapter->algo->functionality(adapter)` 的 bit1（`I2C_FUNC_10BIT_ADDR`）置位，否则失败；随后 `i2c_msg.flags = 0x11`（`I2C_M_RD|I2C_M_TEN`）。非 10 位时 `i2c_msg.flags=0x1`（读）或 0（写）。
- `i2c_msg = {addr=(u16)chip, flags=同上, len=(u16)tmp[2].b, buf=*(u64*)(tmp[2].c + 0x10)}`；即 buf 取 `tee_shm+0x10`（kva [U06i]），**未加 `tmp[2].a`（shm_offs）**。
- `i2c_transfer(adapter, &msg, 1)`；返回 <0 → ret=`0xffff000e`（`-0xfff2`）；否则 `tmp[3].a = msg.len`，调 `to_msg_param(optee, &arg->params[0], 4, tmp)`；成功 ret=0，失败 0xffff0006。
- 始终 `i2c_put_adapter(adapter)`；`kfree(tmp)`。

**wq_entry 队列（optee+0x68）**：mutex@+0x00（0x30）；list@+0x30（optee+0x98）。`wq_entry_get(wq,id)`：加锁遍历；找到同 id 即返回；否则 `kmalloc(0x38, GFP_KERNEL)`（失败返回 NULL），初始化 `done@0x10=0`、swait@+0x18、`id@0x30`，插入队列尾，解锁返回。**没有删除接口**，只能由 cmd 4 的 a==0 路径摘除并释放；其余项在模块卸载时泄漏。

### 6.14 Gunyah/msgq 层缺陷与安全清单

1. **probe 失败泄漏** ring/fastcall；`rhashtable_init` 失败仍返回成功；`gh_msgq_register`/`kthread_create` 返回值不检查（kthread 失败时 qdev->recv_kthread 为 ERR_PTR 但仍保存）。
2. **remove 不注销** `gh_msgq`、rm notifier、recv kthread；`g_msgq_dev` 未清空（UAF）；在无 DT shared-buffer 的分支中 kfree ring/fastcall，而 recv 线程仍在运行（UAF）；无 `dma_free_attrs`；共享 handle 清理只在 vmid 查询成功时执行。
3. **rm_cb 重复注册** `(0,0)/(0,1)` 回调（每次 VM 启动）→ 每次泄漏旧节点；VM 停止时不重置 vm_state。
4. **recv_task 头部越界陷阱**（head>0x20 → brk）与大量错误仅打印继续运行；buffer 0xf0 与 `len>0xf0` 检查之间未核对 `len<=size`（可能使用缓冲区外的数据）。
5. **round_trip 的不可中断/无超时等待**；`worker` 调用失败直接 BUG。
6. **shm_register**：`num_pages<<12` 未用 shm 实际 size；`hyp_assign_table` 失败仍继续；rhashtable 插入失败路径与错误码；无 `shm_unregister` 的 supp do_call 与之不同；`optee_check_mem_type` 仅粗略检查 VMA 标志（[U06]）。
7. **shm_unregister** 表项缺失时 `sgt=NULL` 传入 `hyp_assign_table`/`sg_free_table`；节点先删除后发 cmd=5，失败不可恢复。
8. **secmem 回调 op=1 未找到 handle 时按链表头当节点** → 非法 kfree/垃圾 sgt（[U26]）。
9. **alloc_suppl** 失败映射为 -ENOMEM；`tee_shm_get_from_id` 返回 NULL 未检查。
10. **RPC 未知命令一律走 supp**；supp 队列在无 supplicant 时会阻塞 worker；RPC 0x5a 回调 `id0/id1` 由固件控制是否触发（0x15 I2C 也可被固件调用）。
11. **SMC notify data 分块**未完全核对（[U22]）；SMC 接口基于 msgq，不是真正的 SMC 调用。
## 7. memlog：共享日志环、`/proc/mitee_log` 与 `/proc/mitee_log_key`

> 对应 `mitee_memlog_*`（decomp L1959–2650）与 `mitee_task` 无关的独立探测/字符接口；数据源是 MiTEE 固件写入的共享内存。

### 7.1 生命周期（不是 platform_driver）

`init_module`（decomp L1105–1109）直接：
```c
pdev = platform_device_alloc("mitee_memlog", 0);
optee->memlog_pdev = pdev;                     // optee+0x1c8
if (pdev && !IS_ERR(pdev)) {
    platform_device_add(pdev);                  // 无 driver 绑定，仅占位
    rc = mitee_memlog_probe(pdev);              // 直接调用探测函数
    ...
}
```
- **没有**为 memlog 注册 platform_driver；`mitee_memlog_probe/remove` 是普通函数，probe 在 init 中直接调用。
- init 后续步骤（msg_queue_init/register、task_list_init、创建 worker）任一失败时，走 `mitee_memlog_remove(pdev)` + `platform_device_del(pdev)`；成功路径**不调用 remove**。
- `cleanup_module`（decomp L1205–1238）**从不调用** `mitee_memlog_remove` → 模块卸载后 `/proc/mitee_log*` 仍存在、notifier 仍在 optee+0x1b8 链上、mmio 未解除映射、`struct memlog_dev` 未被释放但 optee 已 `kfree` → **proc 读写/worker notifier 触发 UAF**；minidump region 永久保留（指向已卸载模块/释放内存）。
- 重复加载/卸载后 `mitee_log` proc 可能创建失败（`mitee_log proc_create failed!`），因为旧节点仍在。

### 7.2 `mitee_memlog_probe(pdev)` 步骤（decomp L1959–2088，Ghidra 0x106970）

```c
dev = kmalloc(0x180, GFP_KERNEL|__GFP_ZERO);         // 失败 -ENOMEM
dev->dev = &pdev->dev;      // dev+0x00 = pdev+0x10
dev->of_node = pdev->of_node; // dev+0x08 = pdev+0x70
read_b_buf = 0;                                       // 全局（.bss 0x100828）清零
args = {11,0,0,0,0};
rc = com_ops->round_trip(&args);                      // cmd 11：共享区后半区
if (rc) { printk("miteelog service not available %d"); return -EIO(-5); }
pa = round_up(args[0], 0x1000);
size = round_down(args[0]+args[1], 0x1000) - pa;
va = memremap(pa, size, MEMREMAP_WB=1);
if (!va) { printk("miteelog ioremap failed"); return -EFAULT(-14); }
memset(va, 0, size);                                   // 清零固件区
dev->base_va = va;                                     // dev+0x28
dev->notifier.call = mitee_memlog_call_notify;         // dev+0x68（priority=0 由 kzalloc）
if (!optee_svc) { printk("mitee_driver_state is NULL"); return -EFAULT; }
rc = atomic_notifier_chain_register(optee+0x1b8, &dev->notifier);
if (rc < 0) { dev_err("failed to register mitee call notifier"); unregister; return rc; }
init_waitqueue_head(&dev->wq);                        // dev+0x40
dev->count = 0; dev->flag = 1;                        // dev+0x58/+0x5c
pdev->dev.driver_data = dev;                           // pdev+0xa8
dev->proc = proc_create_data("mitee_log", 0444, NULL, &mitee_memlog_fops, dev);      // dev+0x10
if (!dev->proc) { printk("mitee_log proc_create failed!"); goto fail; }
dev->proc_key = proc_create_data("mitee_log_key", 0444, NULL, &mitee_memlog_key_fops, dev); // dev+0x18
if (!dev->proc_key) { printk("mitee_log proc_key_create failed!"); goto fail; }
rc = msm_minidump_add_region(&(struct md_region){name="MITEELOG", id=0, virt=va, phys=pa, size=size});
if (rc < 0) printk("add_log_memory_to_dump_region: Failed to add MITEELOG data in Minidump, add region failed!");
return 0;
fail: kfree(dev); return -ENOMEM/-ENODEV;   // notifier/remap/proc 不完整回滚
```

- 具体错误码：`kmalloc` 失败 -ENOMEM；round_trip 失败 -EIO(-5)；memremap 失败 -EFAULT(-14)；notifier 注册失败返回该 rc；proc 失败统一走 `-ENOMEM`(LAB_001069d0 的 iVar2=-0xc)。
- 失败路径：**不回滚**已注册的 notifier（notifier 注册失败除外）、不 memunmap、不删已创建的 `mitee_log` proc、不清理 `pdev->dev.driver_data`（已赋值）→ 失败后 driver_data 仍指向被 kfree 的 dev。
- `memremap` 的 pa/size 来自 round_trip(cmd 11)：`args[0]=qdev+0x68+0x200000`、`args[1]=qdev+0x70-0x200000`（共享区后半）；若 shared_size ≤ 2MB，args[1] 为负/零，会异常。打印 `miteelog paddr=%#llx, size=%zu`。
- minidump 结构（6.6 `struct md_region` 推测）：name[16]、id、virt_addr、phys_addr、size；[U31] 需在 6.18 核对 `msm_minidump_add_region` 的原型与布局。
- `dev->notifier` 位于 dev+0x68（priority 0、next 由注册填充）；`optee+0x1b8` 是全局 `atomic_notifier_head`。

### 7.3 共享缓冲区布局（固件写入，[U14]）

`dev->base_va` 指向前述 `memremap` 的共享区（至少覆盖后半共享区）。偏移由反汇编立即数确认：

| 偏移 | 大小 | 字段 | 说明 |
|---|---|---|---|
| +0x00 | 4 | `key_head` | key 环写指针（固件写） |
| +0x04 | 4 | `key_tail` | key 环读指针（固件写） |
| +0x08 | 4 | `key_mask` | key 环大小掩码；**popcount 必须==1**（2 的幂），否则 `brk #0x800`（BUG） |
| +0x0c | 4 | `log_head` | 日志环写指针 |
| +0x10 | 4 | `log_tail` | 日志环读指针 |
| +0x14 | 4 | `log_mask` | 日志环大小掩码（2 的幂） |
| +0x171 | 0x159 | key 材料 | `/proc/mitee_log_key` 原样返回的 345 字节 |
| +0x3cb | — | 数据区起点 | key 环数据：`[0, key_mask)`；日志环数据：`[key_mask, key_mask+log_mask)`（有效数据长度由 head/tail 限定） |

- 数据访问公式（反汇编 L2275/L2367）：日志环字节 `base[0x3cb + key_mask + ((log_rd+i) & (log_mask-1))]`；key 环字节 `base[0x3cb + ((key_rd+i) & (key_mask-1))]`。
- 「key 材料」的内容、固件如何写 head/tail/mask、0x171/0x3cb 等布局来源均 UNVERIFIED [U14]；[U16] 该 345 字节对任意用户可读（proc 0444）的敏感性未知。
- 注意 `read()` 对 `base+8`（key_mask）做 popcount 检查（L2216–2223），在**两个分支**都会执行：若固件给的值不是 2 的幂，任何被唤醒后的 read 都会 `BUG()`；这是固件/共享内存异常导致内核崩溃的路径 [U14]。

### 7.4 `/proc/mitee_log` 的 read/poll/open/release

`mitee_memlog_fops`（rodata+0x28d8，96 字节）：open=0x2c2c、read=0x2c6c、release=0x3168、poll=0x3174（偏移见 §4.2 的 fops 布局；proc 文件无 ioctl/mmap）。

**open（decomp L2160–2174）**：`nonseekable_open(inode,file)`；若成功：`dev->shadow (+0x60) = dev->count (+0x58)`（把当前通知计数记为已读基准）。返回 0。
**release（L2421–2427）**：返回 0。
**poll（L2430–2459）**：取 dev；
- 若 `dev->key_rd (+0x30) != *(u32*)(base+4)`（key 环非空）→ **直接返回 0x41（EPOLLIN|EPOLLRDNORM）**，不注册等待队列；
- 否则（key 环空）：若提供了 poll_table 且 `wait->_qproc` 非空 → 调用 `poll_wait(file, &dev->wq, wait)`（x86 Ghidra 内联；本内核 wait 结构体与调用 ABI 见 §4.2/6.18 适配）；然后比较 `dev->shadow (+0x60) != dev->count (+0x58)`：不等 → 0x41；相等 → 0。
- 即 poll 只在「key 环有数据」或「收到新通知计数」时报告可读；**日志环（log）自身没有独立可读性判断**（和 key 环共享同一个通知计数）。

**read（decomp L2177–2418，Ghidra 0x106dd0）**：
1. 取 dev；对 `dev->flag (+0x5c)` 做原子 `xchg(..., 0)`（反汇编 ExclusiveMonitor CAS 循环）。旧值为 0 → 直接返回 0（自上次 epoll/poll 后无新通知或已有读者）。
2. 取 `base=dev->base_va`；验证 `popcount(base[8])==1`，否则 `brk #0x800`（BUG）。
3. 选择环：`read_b_buf & 1 == 0` → **log 环**（`dev+0x34` 为 rd）；否则 → **key 环**（`dev+0x30` 为 rd）。`read_b_buf` 是模块全局（.bss 0x100828），跨设备/跨打开共享。
4. 两分支流程相同（字段偏移不同）：
   - 读 `head`、`tail`；若 `head-rd > mask`（落后超过一圈）→ 打印 `mitee_dlkm: %s: mitee: log overflow, lose some msg.`（`do_mitee_memlog_read`），并把 rd 跳到 `head-mask`；
   - 若 `tail < rd` 且 `(tail-rd) < ~rd` → 置 rd=tail，返回 -EFAULT（0xfffffff2）；
   - 若 `rd == tail` → 返回 0（log 分支额外置 `read_b_buf=1`，此后 read 转向 key 环）；
   - 否则 `n = min(count, tail-rd)`；按行拷贝：每次从环里逐字节读到 `dev->line_buf`（dev+0x80，0x100），遇到换行符或读满 0xff 字节为止；超过 0xff 且无换行 → 陷阱（`brk #0x5512`）；NUL 结尾；按行追加到临时的 kmalloc（`round_up(n,0x100)`）输出缓冲；
   - `memcpy` 到输出缓冲、若一行超出本次 n 则截断（`fortify_panic("memcpy")` 保护）；
   - 成功后 `copy_to_user(buf, out, n_actual)`；成功则推进 `rd` 到 `tail`（log：`dev+0x34=tail`；key：`dev+0x30=tail`），释放临时缓冲并跳到收尾；copy 失败 → -EFAULT、rd 不变。
5. 收尾（L2408–2411）：`dev->shadow = dev->count`；`dev->flag = 1`；返回读到的字节数。
- 关键点：一次 read 只返回一帧输出（可能多行，按 n 截断）；返回字节数可能小于 `count`；单行超过 0x100-1 字节（不含换行）即触发 BUG（`brk #0x5512`），固件可构造该情况。
- `read_b_buf` 只在 probe 清零、在 log 分支「读到空」（rd==tail）时置 1；之后**永远为 1** → 从此 read 只读 key 环（日志环不再可读），除非重新 probe 模块；赋值点：L2008、L2241。
- 未发现内核对共享区 head/tail 的写入（内核只读）；内核用 `dev->log_rd/key_rd` 跟踪自己的读位置，固件只更新 head/tail。

### 7.5 `/proc/mitee_log_key` 的 read/poll/open/release

`mitee_memlog_key_fops`（rodata+0x2938）：open=0x34c0、read=0x34e0、release=0x358c、poll=0x3598。
- open：`nonseekable_open`；release：返回 0；poll：返回 0（永不就绪）。
- read（decomp L2604–2631）：`kmalloc(0x159)`；`memcpy(buf, base+0x171, 0x159)`；`copy_to_user(user, buf, 0x159)`；kfree；成功返回 **0x159**（345），失败打印 `mitee_dlkm: %s: error miteelog mitee_memlog_key_read` 并返回 -EFAULT。**忽略 count/ppos**，每次固定 345 字节；调用方给更小的缓冲区会 copy_to_user 失败。
- 该 proc 文件没有等待/通知逻辑，可在无新数据时重复读。

### 7.6 通知链与 worker 的交互

- `mitee_memlog_call_notify(nb, val)`（decomp L2091–2119）：`nb=&dev->notifier (+0x68)`，故 dev = nb-0x68；仅当 `val==1`：`dev->count (+0x58)` 原子自增，`__wake_up(&dev->wq (+0x40), TASK_NORMAL, 1, NULL)`，返回 `NOTIFY_OK(1)`；其它 val 返回 0（NOTIFY_DONE）。
- 注册位置 `optee+0x1b8`（atomic_notifier_head）；worker 在每一轮 kick/重试中调用 `atomic_notifier_call_chain(optee+0x1b8, 1, NULL)`（见 §5.5，每次 round_trip 之后）。因此：**只要 TEE 调用在跑，memlog 的 count 就会增加并唤醒 poll/read 等待者**；即使共享区没有新日志也会通知（读时可能返回 0）。
- 通知触发后 read 的 `dev->flag`（open 时为 1）决定是否真正读共享区；poll 的 `shadow!=count` 判断依赖调用者已经读过一次（open 设 shadow=count）。
- 未注册 notifier 时（memlog probe 失败）链为空安全；`atomic_notifier_call_chain` 返回 NOTIFY_DONE。

### 7.7 缺陷与安全清单（memlog）

1. **cleanup 不调用 remove**：proc/notifier/mmio/内存多重 UAF；卸载后 `/proc/mitee_log` 仍存在。
2. **probe 失败回滚不完整**：已 memremap 未 unmap、已注册 notifier 未注销（除 notifier 自身失败）、已建 proc 未删、driver_data 悬空。
3. **proc 0444 对任意用户可读**：`mitee_log_key` 固定 345 字节内容未知（[U16]），日志环可泄露固件数据；权限与 6.6 上游不同（自行 proc_create_data 0444）。
4. **BUG/陷阱路径**：key_mask 非 2 的幂（popcount!=1）→ `brk #0x800`；单行 >0xff → `brk #0x5512`；`fortify_panic("memcpy")`。固件/共享内存数据异常可使内核崩溃。
5. **read_b_buf 全局单比特状态**：跨文件/跨进程共享；一旦置 1 永远只读 key 环，日志环被饿死（功能缺陷）。
6. **无锁**：dev->count/shadow/flag/rd 与固件 head/tail 并发无同步（只有原子操作与 DSB），可能读到不一致环状态（仅 overflow/wrap 防御）。
7. **minidump region 不删除**，且 probe 失败也可能已添加；指向释放后内存。
8. **平台设备泄漏**：成功路径 `platform_device_add` 后没有对应的 `platform_device_del/put`（仅失败路径有 del）；pdev 无 driver 绑定，属于纯占位。

### 7.8 6.18 移植注意（详见 §9）

- `memremap(pa,size,MEMREMAP_WB)`、`msm_minidump_add_region`（soc-repo 6.18 存在，`struct md_region` 布局需核对 [U31]）、`proc_create_data`（0444 等价 0x124）、`atomic_notifier_chain_*`、`nonseekable_open`、`poll_wait` 内联 ABI 均需按 6.18 头文件重写。
- 6.18 建议改为 debugfs/受限权限并修正 UAF、状态机；保留 345 字节格式若固件依赖（需与 TUI/固件确认）。
## 8. TUI（`/dev/mitee-tui`、`/dev/mitee-tui-supp`）与 0x7401–0x7408

> 对应 `mitee_tui_*` 与 `tui_*`（decomp L9397–10182）；对象地址见 `meta/mitee_dlkm.symbols.txt`。

### 8.0 使能与生命周期

- 使能：`init_module` 对 `xiaomi,mitee` 节点执行 `of_find_property(np, "tui-supported", NULL)`，结果存入 `optee+0x300`（decomp L992–993）；为 0 时只打印 `tui is not supported on this platform, init` 并跳过。
- `mitee_tui_init()`（L9581–9660）：
  - `dev_set_name(&tui_dev, "TUI")`：**tui_dev 是 936 字节静态 device，仅用于日志，从未 device_register**；`fileopened=0`。
  - `alloc_chrdev_region(dev,0,1,"mitee-tui")` → `cdev_init(&tui_cdev,&tui_fops)`（`tui_cdev.owner=&__this_module`）→ `cdev_add` → `class_create("tui_cls")` → `device_create(class,NULL,dev,NULL,"mitee-tui")`（存 `dev_tlc_tui`）。
  - 第二组：`alloc_chrdev_region(...,"mitee-tui-supp")` → `tui_supp_cdev`（**同样用 `tui_fops`**）→ `class_create("tui_supp_cls")` → `device_create(...,"mitee-tui-supp")`（存 `dev_tui_supp`）。第二次 `class_create` 覆盖函数静态变量 `mitee_tui_init.tui_class`（首个 class 指针丢失）。
  - 两个 device_create 都成功后才：`token = mitee_smc_notify_connect(0, 0xa0b0c0d)`（int，打印 `get mitee_tui connect token: %x`）；初始化 `tuiIdr`（`idr_init_base` 系列：0x1009c0 = 常量 0x800000400000000、idr_base/idr_next=0，等价 idr 初始态）；`mutex_init(&tuiMutex)`；`tuisvc_event_active=0`；返回 0。
  - 任一失败：大多直接返回负值，已创建的 cdev/class/device 不清理；device_create 失败返回该错误低 32 位。
- `mitee_tui_exit()`（L9663–9674）：若 `optee+0x300` 非 0 则由 `cleanup_module` 调用（L1219）：`unregister_chrdev_region` ×2、`cdev_del` ×2、`idr_destroy`；**不 device_destroy/class_destroy、不注销 token 或 RPC 回调、不释放所有 shm、不重置 fileopened**。若 init 部分失败（flag 仍=1），cleanup 仍会执行这些操作。
- 两个设备节点使用同一 `tui_fops`（rodata+0x2e48，264B；仅 open/poll/unlocked_ioctl/release），**supp 设备没有独立状态/回调**，行为完全一致。
- `tui_driver`（.data 0x278，176B）存在但从未注册（死对象）。
- 相关全局：`g_user_cmd_0`(4B)、`g_user_rsp`(0x28B，40 字节响应缓冲)、`user_comp`(completion+swait 32B)、`tuisvc_event_queue`(waitqueue 24B)、`tuisvc_event_active`、`token`、`tuiIdr`、`tuiMutex`、`tui_font_0/1/2`、`fileopened`、`tui_dev`。

### 8.1 用户态 UAPI（ioctl）

入口 `tui_ioctl(file, cmd, arg)`（L9704–9789）：
- 前置检查：`(cmd & 0xff00) != 0x7400` → 直接返回 `-EINVAL`（-22），无日志。
- 通过前置检查后按 `cmd` 完整 32 位 switch：0x7401–0x7408；其它（含 0x7400）→ 打印 `Unknown ioctl (%u)!`，返回 `-ENOTTY`(-25)。
- 函数退出打印 `mitee-tui module: ioctl 0x%x ret=%d +++`。

| cmd | 入参 | 出参 | 行为 | 返回值 |
|---|---|---|---|---|
| 0x7401 | — | — | 空操作 | 0 |
| 0x7402 | — | `u32`（4B） | `copy_to_user(arg,&g_user_cmd_0,4)` | 0 / -EFAULT |
| 0x7403 | `struct { void __user *buf; u64 len; }`（16B） | — | `tui_send_response`：`len<=0x28` 时 `copy_from_user(g_user_rsp,buf,len)` → `complete(&user_comp)`；`len>0x28` 调 `__copy_overflow(0x28,len)` 并失败 | 0 / -EFAULT(-14) |
| 0x7404 | — | — | 仅打印 `tui-free tui buffer` | 0 |
| 0x7405 | — | — | 若 `token==0` 或 `token==-1` 则重新 `mitee_smc_notify_connect(0,0xa0b0c0d)`；打印 token；`mitee_smc_notify_signal(0,token,0xc)`；失败只打印日志 | **恒 0**（含 signal 失败） |
| 0x7406 | — | — | `mitee_rpc_register_callback(1,3,tui_process_tuisvc_callback)`（每次调用都注册，不去重/不注销） | 0 |
| 0x7407 | `struct tui_shm`(0x28) | 同结构 | 见 8.2 | 0/-EFAULT/-EINVAL(内部错误被折算成 -ENOMEM) 等 |
| 0x7408 | `struct tui_shm`(0x28) | — | 见 8.2 | 0/-EINVAL |

- 0x7402 的实现只把 4 字节 `g_user_cmd_0` 拷给用户（局部 8 字节变量的高 32 位无意义）。
- 0x7403 的 16 字节入参布局 `{buf, len}`；`buf` 是用户态响应数据地址，`len` 最大 0x28；成功时数据写入全局 `g_user_rsp`（不是按调用者缓存）。
- 0x7405 的 token 是 32 位 `int`；`token+1U < 2` 等价于 token∈{0,-1}。

**`struct tui_shm`（0x28 字节，TUI 用户 ABI）**：
```c
struct tui_shm {
    char name[16];      // +0x00
    u64  size;          // +0x10
    u32  flags;         // +0x18
    u32  id;            // +0x1c
    s32  fd;            // +0x20
};
```
- 0x7407 输入要求：`flags==0`，`size` 为要分配的字节数，`name` 非空且应 ≤15 字节（否则见 8.6）；输出：`flags=1`、`id`（idr 分配，≥1）、`fd`（anon inode fd）。
- 0x7408 输入要求：`flags==0`、`id` 为目标 id；`buf` 其余字段忽略。

### 8.2 TUI 共享内存（tui_shm_*）

- **tui_shm_alloc(size, flags=1)**（L9983–10031）：flags 的 bit0 必须为 1，否则 -EINVAL；`kmalloc_trace(0xdc0,0x30)`（**kzalloc** 语义，0xdc0=GFP_KERNEL|__GFP_ZERO）分配节点；若 kmalloc 失败返回 -ENOMEM；`size'=round_up(size,0x1000)`；`vmalloc_user(size')`；节点字段：`name[16]@0`、`fd@0x10`、`id@0x14`、`vaddr@0x18`、`size'@0x20`、`flags@0x28`；`node->flags=flags|2`（0x3）；加 `tuiMutex`，`idr_alloc(idr,node,1,0,GFP_KERNEL)`（id 从 1 起）；id<0 → 记录错误、vfree、kfree、**返回 NULL(0)**；失败路径返回 NULL；标志非法返回 -EINVAL。
- **tui_ioctl_tui_shm_alloc**（L9837–9900）：`copy_from_user(0x28)` 失败 → -EFAULT；`flags!=0` → -EINVAL；`tui_shm_alloc(size,1)` 返回 non-error-pointer 时：把输出 flags 置 1、填 id；调 `tui_shm_create_fd(&struct, node)` 并把返回 fd 写入结构 +0x20；再 `copy_to_user(0x28)`；成功返回 0。**若 tui_shm_alloc 返回 NULL，条件 `ptr < 0xfffffffffffff001` 为真，立即解引用 `*(node+0x14)` → 空指针崩溃**（见 8.6）。
- **tui_shm_create_fd(name, node)**（L10055–10095）：加 mutex；要求 name 非空、`node->flags` bit1 置位、`name[0]!='\0'`，否则记 -EINVAL；`anon_inode_getfd(name, &tui_shm_fops, node, O_RDWR=2)`，失败记 -ENOMEM；成功：`strlen(name)`；若 >16 首次触发 `__warn_printk("memcpy: detected field-spanning write ...")`（`WARN_ONCE` 风格，`brk #0x800`，默认继续执行）；**随后 `memcpy(node, name, strlen)`（目标为 `node->name`）**；`node->fd=fd`；解锁。**所有错误分支都没有 mutex_unlock**。
- **tui_shm_free(node)**（L10034–10052）：加 `tuiMutex`；仅当 `(flags>>1)&1` 且 `id>0`：`idr_remove(id)`、`vfree(vaddr)`、`kfree(node)`；解锁。忽略 node 是否已被释放/仍被 fd 引用。
- **tui_shm_delete_fd(node, fd)**（L10098–10114）：只打印 `not release fd, and close fd in userspace, name=...`（加锁/解锁），不关闭 fd、不清理。
- **tui_shm_get_data_byid(id)**（L10117–10134）：加锁 `idr_find`；NULL → 记日志返回 `-0x16`（即 (long)-22，调用者以此判断），解锁；注意不是 NULL 返回。
- **tui_shm_fop_mmap**（L10136–10165，anon inode 的 mmap）：`file->private_data = node`；`flags` bit1 必须为 1；检查 `(vma->vm_pgoff + ((vm_end-vm_start)>>12)) <= (node->size>>12)`，否则 -EINVAL（`vma size is over shm_size`）；`remap_vmalloc_range(vma, node->vaddr, vma->vm_pgoff)`（反汇编确认 x2=vma->vm_pgoff）；失败 → -ENOMEM；成功返回 0。**无 flags 的 VM_* 检查、无 offset 外检查之外的保护；node 释放后旧 fd 仍可 mmap → UAF**。
- **tui_shm_fop_release**（L10168–10181）：只打印 `release fd, and not free shm`；返回 0。
- **fd 生命周期**：fd 由 anon_inode_getfd 创建，用户态 close 只触发 release 日志，不释放 shm；shm 只能由 0x7408 或 TUI 回调 cmd 4 末块释放；两种方式都不撤销已有 fd 的 private_data。

### 8.3 请求/响应（send_cmd_to_user）与用户态协议

`send_cmd_to_user(cmd)`（L9397–9436，全局函数，被回调调用）：
```c
g_user_cmd_0 = cmd;
if (fileopened == 0) { dev_err(..."waiting for userland answer for err!!"); return 3; }
complete_all(&user_comp);      // 唤醒上一轮等待者（若有）
user_comp = 0;                 // 清 done，准备本次等待
tuisvc_event_active = 1;
wake_up(&tuisvc_event_queue);
timeout = wait_for_completion_timeout(&user_comp, 0x4e2);  // 1250 jiffies
ret = 0;
if (!timeout) { dev_info("No acknowledge from client, timeout!"); ret = 8; }
user_comp = 0;
if (g_user_rsp[0] == cmd) {
    if (g_user_rsp[1] < 3) ret = table_rodata_0x3058[g_user_rsp[1]];  // {3,1,1}
} else {
    ret = 3; dev_err("Wrong response id(%d,%d)", g_user_rsp[0], cmd);
}
g_user_cmd_0 = 0;
return ret;
```
- 响应处理：`g_user_rsp[0]`（+0x00）必须等于 cmd；`g_user_rsp[1]`（+0x04）为状态：0→3、1→1、2→1（表 `{3,1,1}`），≥3→0（无错误）；首项不等→3；超时→8。**超时后仍会检查旧的 `g_user_rsp`**：若残留首项==cmd，状态<3 时会把 8 覆盖为 1/3；首项不等则覆盖为 3；只有首项==cmd 且状态≥3 才保留 8。
- 用户流程：poll(/dev/mitee-tui)（回调方在 send_cmd 中唤醒，`tui_poll` 返回 0x41 并清 active）→ ioctl 0x7402 读 4 字节命令 → 准备响应 → ioctl 0x7403 提交 `{buf,len}`（len≤0x28）→ 唤醒 send_cmd。
- 响应缓冲布局（按命令复用）：+0x00 cmd、+0x04 status、+0x08 word2、+0x0c word3、…、+0x1c word7、+0x20 word8；cmd 1 使用 word2/word3（回写共享缓冲），cmd 4 使用 word7（字体 shm id）与 word8（字体总大小）。
- 全局单例：g_user_cmd_0/g_user_rsp/user_comp 无锁；多进程/多线程同时触发固件回调会互相覆盖；**若一个调用在等待（最长 0x4e2 jiffies）时另一个回调又调用 send_cmd_to_user，complete_all 会提前唤醒前一个并用当前命令/响应判定**。
- HZ 未知（0x4e2=1250 jiffies；100Hz→12.5s、250Hz→5s、300Hz→约4.17s）[U19]。

### 8.4 固件 RPC 0x5a 回调（id0=1, id1=3）

回调函数 `tui_process_tuisvc_callback(args, va, size, &out)`（L9452–9540）。注册信息：`id0=1`、`id1=3`（由 `mitee_rpc_register_callback(1,3,...)`）。

**RPC 0x5a 分派（§6.8）对 id1=3 的参数映射**：
- `params[0].a` 低 32 位 = id1 (3)，`params[0].b` 低 32 位 = id0 (1)；匹配 `(id0,id1)` 的节点后：
- `args = (params[1].attr&0xff) ? &params[1].a : NULL`；即 `args[0]=params[1].a`、`args[1]=params[1].b`、`args[2]=params[1].c`、`args[3]=params[2].a` …
- 输出缓冲：若 `params[2].attr&0xff==0` → `va=0,size=0`；否则 `shm=params[2].c`（必须非空）、`pa=params[2].a`、`size=params[2].b`，`va=tee_shm_get_va(shm, pa - tee_shm_get_pa(shm,0))`；失败返回 -0x16 并置 ret=-0xfffa。
- 调用 `fn(args, va, size, &out32)`；返回后 `params[2].b = (u64)out32`、`arg->ret = fn 返回值`。所以 **params[1] 的 attr 低字节必须非 0、params[2] 必须是带有效 shm 的 memref**，否则 TUI 回调解引用 NULL/错误。

回调内的 `args` 可理解为固件命令字：`cmd=(u32)args[0]`、`args[1]`、`args[2]` 为命令参数；`va` 为可写输出缓冲（大小 `size`）；`out` 返回写入字节数。

| cmd | 行为 | 返回/写回 |
|---|---|---|
| 0 | 打印 `Notified without command` | 返回 -1，无写入 |
| 1 | `send_cmd_to_user(1)`；非 0 → 打日志并返回该值；成功：`va[0]=g_user_rsp[2]`、`va[1]=g_user_rsp[3]`（各写 8 字节，值来自 u32 全局），`*out=0x20` | 0 |
| 2 | `send_cmd_to_user(2)`；非 0 返回该值 | 0 |
| 3 | `send_cmd_to_user(3)`；非 0 返回；成功：`args[0]=0`（即 params[1].a 清零） | 0 |
| 4 | 字体分块，见下 | 0 / -0x16 |
| 其它 | 打印 `Unknown command` | 1 |

**cmd 4（字体分块）细节**（L9496–9532）：
```c
len = args[1]; off = args[2];
if (off == 0) {
    rc = send_cmd_to_user(4); if (rc) return rc;
    shm = tui_shm_get_data_byid(g_user_rsp[7]);   // +0x1c，id
    if (shm == -0x16) { dev_err(..."failed to get shm byid, name=%s", &g_user_rsp[2]); return -0x16; }
    tui_font_2 = shm;
    tui_font_1 = *(u64*)(shm+0x18);               // vaddr
    tui_font_0 = g_user_rsp[8];                   // +0x20，总大小
}
if (tui_font_0 <= len + off) len = tui_font_0 - off;   // off>total 时下溢
memcpy(va, (void*)(tui_font_1 + off), len);
args[1] = (off != 0) ? len : tui_font_0;              // off==0 时回写总大小
*out = len;
if (len + off < tui_font_0) return 0;                 // 还有后续分块
// 最后一块：
tui_font_1 = 0; tui_font_0 = 0;
tui_shm_delete_fd(tui_font_2, *(u32*)(tui_font_2+0x10));  // 仅打印
tui_shm_free(tui_font_2);
tui_font_2 = 0; return 0;
```
- 首次（off==0）必须经用户响应提供字体 shm 的 id 与总大小；此后（off!=0）直接使用缓存的 `tui_font_1/0/2`。最后一块后自动释放 shm（清 idr、vfree），但用户态 fd 仍可能打开（仅打印不关 fd）。
- 若固件在 off!=0 时发送且缓存为空（首次或刚释放），`tui_font_0=0`：`0 <= len+off` 成立 → `len = 0 - off` 下溢为巨大无符号数，`memcpy(va, (void*)off, len)` → 内核崩溃/越界读 [U18]。
- `tui_font_1` 即 `tee_shm->kva`/vmalloc 地址（shm+0x18）；`va` 由 params[2] 共享内存给出；越界由固件参数 `off/len` 控制，内核**没有**检查 `off+len <= tui_font_0`（只做上限钳制，没有下溢/负值保护）。
- 回调在调用期间持有 RPC 回调锁 `optee+0xa8`（§6.8）：等待用户响应（最长 1250 jiffies）期间，其它 RPC 0x5a 回调及 `mitee_rpc_register_callback`（0x7406）都被阻塞；固件 RPC worker 也被阻塞。

### 8.5 死代码/未使用的 TUI 对象
- `tui_driver`（platform_driver 结构，.data 176B）从未 platform_driver_register。
- `tui_shm_init`/`tui_shm_deinit` 无调用者（init/exit 内联了相同操作）。
- `tui_receive_request`（写 `*param=g_user_cmd_0`）、`reset_global_command_id`、`tui_get_panel_vendor`（`gpio_to_desc(0x152=338)`→`gpiod_direction_input`→`gpiod_get_raw_value`，结果被丢弃）无调用者。
- `tuisvc_event_active`/`tuisvc_event_queue` 全局；TUI supp 节点无独立逻辑。
- `tui_shm_create_fd` 的 `already_done`（.data 0x6d0）只用于只警告一次。

### 8.6 缺陷与安全清单（TUI）

1. **0x7407 空指针解引用**：`tui_shm_alloc` 在 kmalloc/vmalloc/idr_alloc 失败时返回 NULL，而 ioctl 用 `addr < 0xfffffffffffff001` 判错（NULL 通过）→ 立即读 `*(NULL+0x14)` 崩溃 [U20]。
2. **TUI shm 创建失败泄漏 tuiMutex**：`tui_shm_create_fd` 的非法参数/`anon_inode_getfd` 失败分支都不解锁；之后所有 TUI shm 操作（0x7407/0x7408/回调 shm 查找等）永久阻塞。
3. **name 溢出堆破坏**：name 无 NUL 或 >15 字节时 `strlen` 越过用户结构（40 字节栈拷贝）读取栈，且 `memcpy(node,name,len)` 越过 `name[16]` 覆盖 `fd/id/vaddr/size/flags`；首次仅 `WARN_ONCE`（`brk #0x800`，若 panic_on_warn 则 panic），后续调用静默执行。
4. **anon_inode_getfd 失败仍返回成功**：fd 失败时仅打印并返回 -ENOMEM 给 `tui_shm_create_fd`，但 `tui_ioctl_tui_shm_alloc` 不检查，返回 0 并把负 fd 写回用户；同时 mutex 泄漏。
5. **send_cmd 用过期响应/超时语义错误**：超时后仍以旧 `g_user_rsp` 判定；响应缓冲不复位，`len<0x28` 时残留字段参与 cmd4 id/size；无锁并发覆盖。
6. **回调持锁阻塞用户**：RPC 回调锁在等待用户响应期间持有（最长约数秒），恶意/无响应用户态可拖死固件 RPC 与其它 0x5a 回调。
7. **0x7406 重复注册**不可注销的 RPC 回调节点（每调一次泄漏 0x20 节点）。
8. **0x7405 信号失败仍返回 0**；token 为 0/-1 时每次重连；`token` 无锁读写。
9. **shm 生命周期与 fd 解耦**：0x7408 或 cmd4 自动释放后，已打开的 anon fd 的 private_data/vaddr 悬空；mmap 可 UAF；`tui_shm_delete_fd` 只打印，用户可继续用旧 fd。
10. **cmd4 计算无边界/下溢**：`off>total` 或缓存为空（上条所述）→ 巨大 memcpy；`off+len` 无上限；font shm 总大小由用户响应 `g_user_rsp[8]` 控制，可与实际 shm 大小不一致 → 越界读（读其它内核内存到共享缓冲，信息泄露）[U18]。
11. **两个设备共用状态**：/dev/mitee-tui 与 /dev/mitee-tui-supp 共用 `tui_fops`、`fileopened`、`g_user_*`；supp 侧没有任何隔离。
12. **资源泄漏**：class1 指针被覆盖且从不 class_destroy；device_destroy 不调用；tui_dev 仅日志；tui_driver 未注册；init 失败不清理；tui_shm_init/deinit 死代码。
13. **初始化失败后 exit 仍执行**：init 失败只打印，flag 仍 1；cleanup 对未成功创建的 cdev/dev 调用 unregister/cdev_del（可能触发警告）。
14. **权限依赖 devtmpfs 默认**：device_create 未设置 mode，节点默认权限由 udev 决定；若为 0600 则仅 root 可用；无 capability 校验，TUI 依赖设备节点权限隔离（[U20] 需确认 6.18 下节点权限）。

### 8.7 6.18 移植注意

- `class_create("tui_cls")` 在 6.18.39 目标树为**单参数** `class_create(const char *name)`（已实测；不是早期 6.11/6.6 的 `class_create(name, owner)`）；`device_create` 需要 class/parent/dev/fmt；`device_destroy`、`class_destroy` 应成对调用。`tui_dev` 若只做日志，可换 `pr_info` 或真实注册 platform_device。
- `anon_inode_getfd(name, fops, priv, flags)` 在 6.18 仍存在（flags=O_RDWR）；需要引入 `linux/anon_inodes.h`；`vmalloc_user`、`remap_vmalloc_range`、`remap_vmalloc_range_partial` 仍可用。`file_operations` 布局随内核变化，`tui_fops` 不能照搬二进制布局（6.18 新增 `fop_flags` 等字段，见 §9）。
- ioctl 编号 0x7401–0x7408 是自定义 `_IO` 编号（`_IO` 类型/序号无方向/大小编码；模块只检查 `cmd&0xff00==0x7400` 后精确 switch），必须原样保留；`struct tui_shm`(0x28) 与响应布局是用户态 ABI，需精确复刻（含 flags/id/fd 语义与错误码）。
- 固件侧 RPC 约定（0x5a，id0=1/id1=3，params[1].attr 非 0、params[2] memref）与 0x7405 的 token 流程（SMC notify connect/signal）必须保留；6.18 的 SMC/FFA 接口需要按 §9 重写。
- 建议修复：0x7407 NULL 判空；create_fd 所有路径解锁；限制名称长度并 NUL 终止；校验 `off/len` 与 font shm 大小；超时检查响应是否在本次等待中产生；0x7406 去重/注销回调；释放 shm 时清 fd private_data 或拒绝释放仍被引用的 shm；0x7405 传播错误；device_destroy/class_destroy。

## 9. 6.18（android17-6.18 / 6.18.39）移植与实现对照

> 对应源码：mitee/src/；构建脚本：scripts/check_module.sh；日志：logs/check_mitee.log。

### 9.1 目标基线与已确认的 6.18 API

- 目标树：/home/kokomi/kernel_work/android17-6.18/common，Makefile 为 **6.18.39**；生成头来自该树 Bazel 输出（kernel_aarch64_headers_unpacked），未调用 Bazel。
- 工具链：prebuilt clang **22.0.2**（r596125），--target=aarch64-linux-gnu，-O2 -fno-PIC -fno-stack-protector -D__KERNEL__ -DMODULE，-nostdinc + 6.18 头。
- **class_create() 在本树是单参数**（include/linux/device/class.h：struct class *class_create(const char *name)），不是早期 6.11/6.6 的两参数形式；mitee_core.c 与 mitee_tui.c 均按单参数实现并通过编译。
- 其余已在本树头文件核对：device_create/device_destroy、cdev_device_add、anon_inode_getfd/anon_inode_getfile、get_unused_fd_flags/fd_install、remap_vmalloc_range、vmalloc_user、proc_create/proc_ops、pin_user_pages_fast、memremap、gen_pool_*、crypto/sha1.h、ktime_get_real_ts64、msleep_interruptible。
- Gunyah/RM 侧：gh_msgq_register/unregister/send/recv、gh_rm_register_notifier、ghd_rm_get_vmid(enum gh_vm_names)、ghd_rm_mem_share/lend/reclaim、qcom_scm_assign_mem（5 参）可用；ghd_rm_mem_share 的参数类型在本树为 struct gh_acl_desc / struct gh_sgl_desc / gh_memparcel_handle_t，与旧反编译中的 0xc/0x16 字节私有 ACL/SGL 布局**不同**，实现按 6.18 结构体重写（mitee_ipc.c）。
- 6.18 tee.h 新增 MEMREF_NULL、OBJREF、attr 8–13、TEE_IOC_SHM_REGISTER_FD(nr 8)、TEE_IOC_OBJECT_INVOKE(nr 10)；本驱动为保持与 Redmi K90 原厂 UAPI 100% 兼容，**不启用**这些新 ioctl/新 attr（原厂只有 9 个 legacy ioctl，见 §4）。
- CONFIG_QTVM_WITH_AVF 等配置下 enum gh_msgq_label 的最小值可能不同（GH_MSGQ_LABEL_TEST_OEMVM=5 是否合法依赖配置）；本实现保持硬编码 label 5，见 §10 U51。

### 9.2 源码文件与职责

| 文件 | 职责 | 关键点 |
|---|---|---|
| mitee.h | 内部类型、UAPI 结构/原型、IPC 原型 | mitee_msg_arg 0x20 头/0xec 上限；队列、共享内存、ctx/session/supp、设备结构 |
| mitee_core.c | 设备与 TEE legacy UAPI、共享内存、同步调用引擎 | 3 页队列、UUIDv5+CA 鉴权、9 个 ioctl、cmd10 池、cmd11 memlog 区域、RPC 3/5/6/7、设备节点/sysfs/模块生命周期 |
| mitee_shm_rm.c | SHM_REGISTER 与 vmalloc “mem” 的 Gunyah memparcel 共享/回收 | 多页 SGT→gh_sgl_desc、host/peer ACL、hyp_assign_table、ghd_rm_mem_share；handle→SGT 链表；释放/错误路径 reclaim + 权限回滚；未发原厂 reclaim 前 cmd5 |
| mitee_supp.c | supplicant 请求队列与 SUPPL_RECV/SEND | 单 pending 请求、supp_current、等待中断修复、用户缓冲 attr 校验 |
| mitee_ipc.c | xiaomi,mitee-hlos-ipc 平台驱动、Gunyah msgq、RM notifier、recv kthread、round_trip | 握手 type 0/2/5、msg_id 0/1/2；cmd 0xa/0xb/0xc 本地应答；正命令 fastcall、负命令 ring；SMC notify 0xd；共享队列/静态内存的 ghd_rm_mem_share；teardown |
| mitee_tui.c | /dev/mitee-tui、/dev/mitee-tui-supp | 0x7401–0x7408、tui_shm 的 idr/refcount/anon fd/mmap、poll 唤醒 |
| mitee_memlog.c | /proc/mitee_log、/proc/mitee_log_key | cmd11 区域 memremap、共享环读取、poll 计数、proc 生命周期 |
| mitee_smc.c | mitee_smc_notify_{connect,signal,data} 的 GPL 导出包装 | 转发到 IPC round_trip 0xd |
| Kbuild | 模块 mitee_dlkm.ko 的对象列表 | obj-m += mitee_dlkm.o；7 个 .o；ccflags-y += -I$(src) |

### 9.3 构建验证结果与边界

- 命令：cd /home/kokomi/projects/k90kernel/re_drivers && bash scripts/check_module.sh mitee
- 结果：mitee_core.c、mitee_supp.c、mitee_ipc.c、mitee_tui.c、mitee_memlog.c、mitee_shm_rm.c、mitee_smc.c 均 OK；日志最后一行 ALL OK (mitee)（logs/check_mitee.log，对象在 logs/obj_mitee/）。mitee 编译日志无 warning。
- 脚本因内核头 wait_event_interruptible 的 jump_label/alternative 内联汇编在 -O0 下触发 'i' 约束失败，已改为 -O2 编译；这是编译验证方式，不是驱动行为。
- **只做了逐文件 clang -c**：未做 Kbuild/modpost、未链接成 mitee_dlkm.ko、未生成/校验 Module.symvers、CRC、vermagic、未签名、未在 6.18 内核加载或运行；因此“可编译”不等于“可装载/可运行”。Kbuild 已写好但本环境禁止调用 Bazel/内核构建，见 §10 U44。
- 自动检查只确认语法/类型；未对 6.18 实际运行时 API 副作用、锁序、固件协议做动态验证。
- SIL 校验（本轮新增，合成/规格数据）：tests/mitee_uapi_spec.json 生成 tests/check_mitee_abi.c（11 个结构体/9 个 ioctl）并由预置 clang 22.0.2 编译通过；tests/sc8581_golden_spec.json 与 tests/sc8581_sim_trace.txt 经 test_env/re_sil/i2c_mock/verify_i2c_trace.py 得 VERDICT: PASS（不属 MiTEE，但同批 SIL 证据）。详见 SUMMARY §6.3。

### 9.4 架构与功能对照（原厂 → 重写）

| 维度 | 原厂 | 本实现 | 兼容性/偏差 |
|---|---|---|---|
| TEE 设备 | 自建 class tee，/dev/tee0、/dev/teepriv0，tee_device_alloc | 自建 class tee + 两个 cdev，mitee_tee_fops；不依赖 in-tree tee_core/tee_device | 设备节点与 ioctl 编号一致；与 in-tree optee 的 class 名冲突风险见 U51 |
| legacy UAPI | 11 结构体、9 ioctl（VERSION/SHM_ALLOC/OPEN_SESSION/INVOKE/CANCEL/CLOSE_SESSION/SUPPL_RECV/SUPPL_SEND/SHM_REGISTER） | 同 11 结构体、同 9 ioctl、同编号/同参数编码；未知 ioctl -EINVAL；SHM_REGISTER_FD/OBJECT_INVOKE 不支持 | 结构体/编号逐项按 §4 实现；CANCEL 仍返回 -EACCES |
| gen_caps | client=5（GP 或 REG_MEM），supp=3（GP 或 PRIVILEGED）；impl_id=1/impl_caps=1 | 相同 | 未扩展 6.18 新 caps/ioctl |
| 鉴权 | CA 路径前缀 + UUIDv5（USER/GROUP）+ GROUP in_egroup_p；APPLICATION 等 -EINVAL | 相同；SHM_REGISTER 无 CA 限制 | open_session n>4 / invoke n>6 直接 -EINVAL（原厂会 fortify_panic） |
| 调用引擎 | worker kthread + TX/RX 16 槽 + msg_arg 0xec 上限；错误路径 BUG() | call_lock 串行 + 同步轮询/收发，10 s 超时，错误返回负 errno；保留线协议/任务 ID/type 状态 | 去掉了 worker、BUG 路径和原厂自旋等待；多线程并发由 call_lock 串行化；无 kthread_stop 挂起问题 |
| RPC 服务 | cmd 3/4/5、6/7、0x14/0x15、0x5a 回调、其余转发 supp | cmd 3（GET_TIME）、5（SUSPEND）、6/7（SHM_ALLOC/FREE type1/2）内联；**cmd 4、0x14、0x15 未实现，和未知命令一样走 supp**；0x5a 返回 0xffff000a + ratelimited 警告，未派发 | 影响 TUI 回调/I2C/bench/通知；见 U45/U49 |
| SHM_ALLOC “mem” | vmalloc（未清零）+ register 0x142 + flags 0x14a | vmalloc_user（清零）+ flags 0x14a（由调用路径给出）；经 mitee_shm_rm_register 构造多页 SGT/gh_sgl_desc 并 ghd_rm_mem_share，memref c=handle | 信息泄露已修；运行时共享未验证，reclaim 前 cmd5 未实现（U52） |
| SHM_REGISTER | pin_user_pages + mitee_msgq_shm_register（Gunyah memparcel，c=handle） | pin_user_pages_fast + idr + 0x1a flags；经 mitee_shm_rm_register 构造多页 SGT/gh_sgl_desc 并 ghd_rm_mem_share，c=handle；释放时 ghd_rm_mem_reclaim + 权限回滚 | 已补 U52 共享路径；真机/多页/失败回滚未验证；未发 cmd5；mmap 连续/逐页语义待真机 |
| supp | optee_supp_thrd_req、idr/队列、supp_nowait、多请求 | 单 pending + supp_current；无 supp_nowait；SUPPL_RECV/SEND 头/容量/attr/reserved/输出回填按 §4/§6 实现；中断等待修复 | 多请求/重连/信号并发未测；见 U50 |
| IPC | platform driver xiaomi,mitee-hlos-ipc，label 5，握手 msg_id 0/1/2，round_trip fastcall/ring，rm notifier | 同名 platform driver；gh_msgq_register(5)；GH_MSGQ_NONBLOCK 轮询 + 2 ms；rm notifier 事件 0x56100008，vm_status 0xb 清 vm_state（修正原厂）；静态/队列共享；cmd 0xa/0xb/0xc 本地应答 | 事件枚举/VM 名称/多 VM 语义；label 5 与测试节点冲突风险见 U51；见 §6 |
| memlog | platform_device 占位 + 直接 probe；notifier 链；BUG 路径；全局 read_b_buf；minidump | mitee_memlog_init 建 proc；cmd11 区域查询延迟到首次 ioctl/读取（mitee_late_init）；note_activity 由 do_call 轮询触发；cap 校验/只读环/去除 BUG；exit 清理 | 未注册 minidump、不 memset 共享区、不切 key 环、read 不按行；见 U47；惰性初始化见 U53 |
| TUI | 两 chrdev/class/device；0x7401–0x7408；RPC 0x5a 回调；0x7403 响应表 | 两 chrdev/class/device；8 个 ioctl；0x7403 接收响应；shm refcount+anon fd+mmap；**0x7406 返回 -EOPNOTSUPP，0x5a 未派发**；user_cmd/rsp/event_active 无驱动源 | TUI 端到端不可用；见 U45/U46；shm 释放不再 UAF |
| 初始化时序 | init 时做 cmd10/cmd11；VM 未就绪则共享池/memlog 缺失 | pool/cmd10 与 memlog/cmd11 在 init、首次 ioctl/读取时经 mitee_late_init 尝试（mutex + 1 s 节流，要求 ipc_ready）；TUI token 仍仅 init 一次 | pool/memlog 已补（U53）；VM 晚就绪/并发时序未验证；TUI token 尚未延迟重试 |
| SMC 导出 | 3 个 GPL 符号，经 round_trip 0xd | 3 个 EXPORT_SYMBOL_GPL；connect/signal/data 按 §6.6 修正（data 首块总长度、后续 3<<40、负载 args[2..4]） | data 的 uVar5 剩余长度/外部消费方未验证，见 U48 |

### 9.5 本实现的安全修正（相对原厂）

1. 去除 worker 的 BUG()/fortify_panic 路径；num_params>6、open n>4、invoke n>6 返回错误；调用超时返回 -ETIMEDOUT/-EIO 而非无限等待或崩溃。
2. SHM_ALLOC “mem” 改用 vmalloc_user，避免原厂未清零导致的内核信息泄露。
3. supp 请求等待被信号打断时：若请求仍在 pending，则清 pending 并释放请求，返回 TEE_ERROR_COMMUNICATION；若已被 supp 取走，则改为不可中断等待其完成，避免原厂“无条件再等 completion”的永久挂起/竞态（mitee_supp.c）。另：SUPPL_RECV 缓冲小于待取请求参数时不再把已取出的请求重排队（会让被中断的 TEE 线程永久等待），而是以 TEE_ERROR_COMMUNICATION 失败并释放该请求。
4. TUI shm：名称要求 NUL 结尾并截断；输出 flags=1；get_unused_fd_flags+anon_inode_getfile+fd_install 延迟安装；失败路径 put_unused_fd/fput、解锁；shm 引用计数使 0x7408 后旧 fd 不再 UAF；exit 完整 device_destroy/class_destroy。
5. TUI 0x7405 将 token<0（任意负值）也视为需重连，避免把负错误码当 token 发送；连接失败只打印。
6. memlog：key_cap/log_cap 必须为 2 的幂且不超映射；非法环返回 EOF，不再 brk；去掉全局 read_b_buf 切换；key_read 遵守 count（≤0x159）；poll 仅在 log 有新数据或计数变化时返回；exit 移除 proc 并 memunmap；read 单次上限 1 MiB。
7. IPC：vm_status=0xb 时清 vm_state=0（原厂保留旧值）；probe 失败/teardown 释放共享、注销 notifier、停止 kthread、dma_free；队列/静态内存共享使用 6.18 gh_acl_desc/gh_sgl_desc；rhashtable/锁路径按本实现简化。
8. 其余：open_session/invoke 的 do_call 失败设置 ret=0xffff000e、ret_origin=2 并写回用户；close_session 忽略 do_call 结果；msg_arg 失败清理路径无泄漏（见 §5）。
9. SHM 共享：SHM_REGISTER 与 vmalloc “mem” 构造多页 gh_sgl_desc，ACL 仅含 host/peer（perm 6），hyp_assign_table 失败仅告警并继续（仿原厂），ghd_rm_mem_share 失败完整回滚；释放时先 ghd_rm_mem_reclaim 再回滚权限；ACL/SGL/SGT 分配失败不泄漏。
10. 惰性初始化：pool/cmd10 与 memlog/cmd11 在 VM 未就绪时延迟到首次 ioctl/读取重试，受 mutex 保护并 1 s 节流，失败用 ratelimited 日志；未实现的 TUI 0x7406 返回 -EOPNOTSUPP，不再伪成功。

### 9.6 6.18 兼容实现要点

- class_create(name) 单参数；cdev_device_add 或 cdev_add+device_create；file_operations 用指定初始化器，不复制二进制布局。
- TUI shm 使用 anon_inode_getfile 而非旧的 anon_inode_getfd 路径：先取 fd、创建 file、填充/拷贝用户结构、最后 fd_install，从而在 copy_to_user 失败时能完整回收（tui_shm_fops 只需 .mmap/.release）。
- procfs 使用 struct proc_ops（.proc_open/.proc_read/.proc_poll/.proc_release）；nonseekable_open；poll_wait 使用 struct poll_table_struct *。
- 共享内存：用户页用 pin_user_pages_fast(..., FOLL_WRITE, ...)，vmalloc 页用 vmalloc_user+vmalloc_to_page；mmap 用 remap_vmalloc_range（“mem”路径）或首 paddr 物理映射（池/注册路径）；页释放用 unpin_user_pages/vfree/gen_pool_free。SHM_REGISTER 与 “mem” 的共享在 mitee_shm_rm.c 中按 6.18 struct gh_acl_desc/gh_sgl_desc 与 gh_memparcel_handle_t 重写。
- IPC：Gunyah msgq 的 GH_MSGQ_NONBLOCK 用于 recv 线程，睡眠 2 ms 后重试，便于 kthread_stop()；消息头 0x50 字节、magic XIAOMSGQ、type/len/flags/msg_id/args 均按 §6；握手 msg_id 0/1/2、round_trip 命令 0xa/0xb/0xc 本地应答，其余走 fastcall/ring。
- 共享区域：shared-buffer 平台资源优先；无资源时 dma_alloc_coherent 4 MiB 回退；ghd_rm_mem_share 失败时用 qcom_scm_assign_mem 回滚（尽量）。DT/VMID 事实见 dt/mitee_nodes.md。
- CPU/内存：模块 init 依赖 xiaomi,mitee 节点；tui-supported 决定是否创建设备；无 optee DT 节点不是失败条件（原厂靠 compatible/alias 进入）。
- 构建：Kbuild 用 mitee_dlkm-y := mitee_core.o mitee_supp.o mitee_ipc.o mitee_tui.o mitee_memlog.o mitee_shm_rm.o mitee_smc.o；当前 scripts/check_module.sh 不走 Kbuild（只逐文件 -c），所以 Kbuild 的模块名/对象组合尚未经 Kbuild 链接验证。

### 9.7 未完成项与风险（与 §10 对应）

- **U52（运行时未验证）**：SHM_REGISTER 及 vmalloc “mem” 已通过 mitee_shm_rm.c 构造多页 SGT/gh_sgl_desc、调用 ghd_rm_mem_share 并维护 handle→SGT 表，释放/错误路径执行 reclaim 与权限回滚；但未连接真实 Gunyah/MiTEE 固件，TUI 字体、多页/非连续页、失败回滚与并发释放均未验证；原厂 reclaim 前发送的 RPC cmd5 通知未实现。普通池/未注册 SHM 的 memref 仍用 paddr，需与固件确认（U06i）。
- **U45/U46（严重）**：TUI 的 0x5a 回调未派发；0x7406 返回 -EOPNOTSUPP（不再伪注册）；user_cmd/polls/event_active/rsp_valid 没有固件事件驱动；0x7403 仅完成“写 rsp+complete”，没有原厂的 cmdid 比对、状态表 {3,1,1}、超时/残留响应语义。需在 core 的 RPC 0x5a 接入 tui_process_tuisvc_callback，并补字体 shm/响应协议。
- **U49**：RPC cmd 4（notification）、0x14（bench）、0x15（I2C）未实现（当前和未知命令一样转 supp）；若固件在没有 supplicant 时发这些命令会阻塞/超时。
- **U47**：memlog 去掉了 notifier 链改由 do_call 轮询触发 note_activity；没有注册 minidump region、不 memset 共享区；read 返回原始字节（未按行/NUL）、无行缓冲；/proc 在无 cmd11 区域时也会创建（返回 EOF）；key_read 按 count 截断（原厂固定 345，忽略 count）。语义差异需与固件/用户态确认。
- **U48**：SMC data 已按反汇编修正首块总长度、后续 3<<40、负载 args[2..4]；但 uVar5“剩余长度”未逐行确认，且 mitee_smc_notify_data 的外部调用方/固件消费未验证。
- **U50**：supp 只支持单 pending、未实现 supp_nowait/多请求/重连接口；请求已被 supp 取走后信号中断会不可中断等待，可能影响重连。
- **U53**：pool/cmd10 与 memlog/cmd11 已通过 mitee_late_init 在 init、首次 ioctl/读取时惰性初始化（mutex + 1 s 节流），但 MiTEE VM 晚就绪/并发 ioctl 时序未验证；TUI token connect 仍只在模块 init 尝试一次，尚未在 RM vm_state=3 回调或首次 ioctl 重试。
- **U51**：自建 class_create("tee") 与 in-tree optee/tee class 冲突风险；peer-name 必须落在目标 enum gh_vm_names（0..4）；gh_msgq label 5 在 CONFIG_QTVM_WITH_AVF 等配置下可能非法；xiaomi,mitee-hlos-ipc 与测试节点 qcom,test-msgq-oemvm（同为 label 5）的冲突未做运行态验证。
- **U54**：/dev/tee0、/dev/teepriv0、/dev/mitee-tui* 的 mode/owner 仍依赖 udev/devtmpfs（原厂 rc 只给 tee0/teepriv0 0660 system:system）；未设置自定义 devnode/权限。

### 9.8 与原厂行为差异的显式列表（给 SUMMARY/测试对照用）

| 场景 | 原厂 | 重写 |
|---|---|---|
| 未知 ioctl | TEE 设备返回 -EINVAL；TUI 非 0x74xx 返回 -EINVAL、未知 0x74xx 返回 -ENOTTY | 相同 |
| TEE num_params 超限 | worker fortify_panic/BUG | 返回错误并清理 |
| TEE_IOC_SHM_ALLOC “mem” | vmalloc 未清零 | vmalloc_user 清零 |
| SHM “mem”/SHM_REGISTER 共享 | Gunyah memparcel share，c=handle | 多页 SGL/ghd_rm_mem_share，c=handle；真机未验证；原厂 reclaim 前 cmd5 未发（U52） |
| TUI 0x7406 | 注册回调（由 RPC 0x5a 派发） | 返回 -EOPNOTSUPP（未接线，不伪注册） |
| pool/cmd10、memlog/cmd11、TUI token 初始化 | init 尝试一次；VM 未就绪则缺失 | pool/cmd10 与 memlog/cmd11 在首次 ioctl/读取惰性初始化（mutex+1 s 节流）；TUI token 仍仅 init 一次 |
| TUI 0x7405 token | 仅 token==0/-1 重连 | 任意负 token 也重连 |
| TUI 0x7408 后旧 fd | 原厂释放 shm，可能 UAF | 引用计数保证旧 fd 安全到 close |
| TUI exit | 不 device_destroy/class_destroy、不释放 shm | 全量清理 |
| memlog 非法 mask | BUG | EOF |
| memlog 日志→key 切换 | read_b_buf 永久切换 | 各自独立读环 |
| memlog 共享区 | probe 清零 | 不清零 |
| IPC VM stop | vm_state 保留 | 清 0 |
| supp 中断等待 | 无条件等完成 | 未到 supp 清 pending 并返回错误；已到 supp 不可中断等 |

## 10. UNVERIFIED 汇总（MiTEE）

说明：编号沿用正文中已使用的 ID（含 b/c/d/e/f/h/i/l 变体；**编号不连续**，未出现的 U03/U07/U11/U15/U17/U21/U24/U28 等已并入相邻条目）；U44 起为本版移植/实现新增。

| 编号 | 未确认内容 | 依据 / 影响 / 复核建议 |
|---|---|---|
| U01 | optee+0x178 的 sec_caps 初值 4 的含义；com_ops[0]=1（com_ops 版本/能力位） | 仅见初始化常量，get_version 未使用；查 MiTEE 固件/厂商源码确认能力协商 |
| U01b | mitee_msgq_com_ops 第 0 个 qword=1 的含义 | 见 §3；可能为版本/能力；需固件接口文档 |
| U01c | optee+0x2c8 的自指空链表用途 | 未见引用；可能为未使用字段；重写已删除 |
| U02 | /dev/tee0、/dev/teepriv0 的 devnode 权限/owner 由 devtmpfs/udev 决定 | 原厂未设自定义 devnode；rc 设 0660 system:system；U54 与本项相关 |
| U02b | implementation_id sysfs 属性默认权限 0444 | 仅由 scnprintf 写入；6.18 sysfs 权限默认行为需在运行态核对 |
| U02c | init 中 cmd10 round_trip 失败后原厂仍继续 tee_device_alloc（pool=NULL） | 重写不因 cmd10 失败中止模块加载，而是记录并在首次 ioctl/读取时延迟重试（mitee_late_init）；pool 未就绪时 SHM_ALLOC 返回错误，真实时序需确认 |
| U02d | open/invoke 除鉴权/分配/UUID 外的失败均归零返回 0 的语义 | 原厂细节已按 §4 复刻；是否与用户态 TEEC 预期一致需运行态验证 |
| U04 | SHM_ALLOC “mem” 路径 flags 0x142/最终 0x14a 与逐页 remap 的私有语义 | 反汇编/6.6 tee.h 无 0x100 定义；重写保留 flags，mmap 语义需真机 |
| U05 | tee_shm_register 的 pin_user_pages_fast 参数细节（FOLL_WRITE/只读、起始页/偏移） | 只读用户页与未对齐地址行为未逐条验证；重写固定 FOLL_WRITE 并要求页对齐 |
| U06 | optee_check_mem_type 的 VMA 标志位与 pfn_is_map_memory 判断 | 6.6/6.18 位域不同；重写用 pin_user_pages_fast + 页属性，行为可能更严格 |
| U06d | TEE_IOC_SHM_REGISTER 的 mmap pgoff/连续 paddr 处理 | 用户页未必连续；原厂 bit0x100 未置；重写“mem”用逐页、注册用首 paddr，需验证 |
| U06e | 登录类别仅实现 PUBLIC/REE_KERNEL/USER/GROUP，APPLICATION 等返回 -EINVAL | 与 6.6 in-tree 行为一致；Android 客户端是否使用 APPLICATION 需确认 |
| U06f | 参数写回使用 put_user/tagged-address 展开 | 编译器内联；重写用 copy_to_user；需确认 ARM64 TBI 兼容 |
| U06h | params_to_user 对各 attr 类型的写回分支 | 已按 UAPI 表实现；MEMREF 回填 shm id + 释放引用逻辑需真机验证 |
| U06i | to_msg_param 的 memref.c 语义（sec_world_id/物理地址/句柄） | SHM_REGISTER 与 vmalloc “mem” 已改为 memparcel handle；普通池/未注册 SHM 仍回退 paddr，需与固件约定核对（U52） |
| U06l | release_registered_pages 对 USER_MAPPED/非用户页的释放分支 | 重写用 unpin_user_pages/vfree/gen_pool_free；引用计数路径需压力测试 |
| U08 | SUPP_SEND/RECV 输出参数由 tee_core params_to_supp 写回 | 重写按 §4.8 实现；与 supplicant 的缓冲布局/回填需联调 |
| U09 | worker 轮询计数/重试计数、参数上限 0xec 的边界行为 | 重写拒绝超限并清理；最后一个可用槽/恰好 0xec 字节的语义需对照固件 |
| U09b | 原厂 task_alloc 失败路径 call_sem 双重 up 的安全影响 | 重写用 mutex，不存在此问题；仅作历史缺陷记录 |
| U09c | 原厂 kthread_stop 可能永久阻塞/卸载挂起 | 重写无 worker 线程；仅作历史缺陷记录 |
| U10 | 3 页队列 head/tail/16 槽布局、worker 轮询 0x80000000 的边界 | 已按反汇编实现；槽索引/满/空并发语义需真机压力 |
| U12 | RM 事件 0x56100008 枚举名；msgq label 5 与 gunyah-shm-label=3 的命名空间；vm_status=0xb 处理 | 仅按数值处理；重复事件/多 VM 行为未知；U51 与 label 5 冲突相关 |
| U13 | cmd10 返回 args[2]==1 表示 normal cached 的语义 | 重写要求 a[2]==1 才建立池；固件是否恒返回 1 需验证 |
| U14 | memlog 共享头 key_cap/log_cap/head/tail 的准确定义与写入者 | 按反汇编偏移 0x00/0x04/0x08/0x0c/0x10/0x14 与 0x171/0x3cb 假设；固件更新时序未知 |
| U16 | 345 字节 key 材料的内容/敏感性；proc 0444 泄露面 | 重写保留 0444 与固定内容；建议改为 0400 或加 SELinux 限制前需确认用户态 |
| U18 | TUI 响应布局 g_user_rsp[0..9] 与字体 shm id/total size 语义 | 0x5a 回调未实现（U45）；cmd1–4/字体分块无实现，无法验证 |
| U19 | jiffies/HZ 与 0x4e2 jiffies 超时换算；TUI 响应等待超时 | 原厂超时值；重写未实现 0x7403 等待表，需确认用户态超时预期 |
| U20 | 0x7407 原厂 NULL 解引用、TUI 节点权限 | 重写已判空并完整清理；节点权限见 U54 |
| U22 | SMC data 分块中 uVar5“剩余长度”来源与返回值语义 | 首块/后续 flags 已按反汇编修正；剩余长度与外部固件消费未逐行确认（U48） |
| U23 | RPC 0x5a 未找到回调时 arg->ret 不写；arg==NULL 路径 | 重写对 0x5a 返回 0xffff000a；不派发回调（U45），行为不同需确认固件容错 |
| U25 | shm_unregister 的 rhashtable 删除与错误清理细节 | 重写已补多页 SGT/handle 链表、reclaim 与权限回滚（mitee_shm_rm.c）；未逐项复刻原厂 rhashtable 删除的竞态/错误语义，需压力与并发验证（U52） |
| U26 | secmem alloc/free sgt 的布局、size 单位、错误清理与链表头误用 | 重写未实现 secmem RPC（走 supp/不支持）；如需 secmem 需先实现 |
| U27 | sgt_to_gh_sgl_desc 的项数/字段越界断言 | 重写共享静态区用 6.18 gh_sgl_desc；多页路径直接在 mitee_shm_rm.c 遍历 SGT 构造 gh_sgl_desc，不调用旧转换，项数上限/结构字段仍需固件验证（U52） |
| U29 | bench buffer 每 CPU 0x310 块、slot 31 越界 8 字节 | 重写未实现 0x14 bench（U49）；固件侧消费布局未知 |
| U30 | supp 请求 id 放在 param.c，worker 未检查 tee_shm_get_from_id NULL | 重写 supp 结构不同；统一检查 NULL/错误；需与真实 supplicant 兼容性测试 |
| U31 | minidump struct md_region 在 6.18 的原型/布局；add_region 失败处理 | 重写未注册 minidump（U47）；若需要需按 6.18 头补齐并验证 |
| U32 | queue+0x08 = 0x100000003000（低 0x3000/高 0x1000）含义 | 重写未复刻该字段；可能影响 MiTEE 对队列页描述的理解，需固件确认 |
| U41 | supp_wq 仅 destroy、从未创建（原厂不可达分支） | 重写无 supp_wq；仅作历史记录 |
| U43 | tee_device_alloc 第二参数（本模块恒 0）语义 | 重写自建设备，不使用该参数；节点/引用计数语义不同，需运行态校验 |
| **U44** | **构建仅逐文件 clang -c，未 modpost/链接/签名/加载；Kbuild 未经实际构建** | check_module.sh 与 logs/check_mitee.log；需用允许的 6.18 构建环境生成 .ko 并做 vermagic/CRC/加载测试 |
| **U45** | **TUI RPC 0x5a 未派发；0x7406 返回 -EOPNOTSUPP；user_cmd/rsp/event_active 无固件源** | core RPC 0x5a 返回 0xffff000a；tui_ioctl 0x7406 明确报不支持，不再伪注册；TUI 端到端不可用，需按 §6.8/§8.3–8.5 补回调与 0x5a 分支 |
| **U46** | **TUI 0x7403 缺少原厂 cmdid 比对/状态表 {3,1,1}/超时/残留响应；0x7402/0x7403/poll 未端到端** | 当前仅写 rsp+complete；需与 mitrustedui 用户态协议（HAL 缺失，HAL_CROSSCHECK #3）联调 |
| **U47** | **memlog 实现差异：无 notifier 链（改 do_call 轮询 note_activity）、未注册 minidump、不 memset 区域、不按行/NUL、无 read_b_buf 切换、key_read 按 count 截断、无区域也建 proc** | 见 9.4/9.5；需与固件写入时序/用户态读取格式确认，并决定是否恢复 minidump 与按行语义 |
| **U48** | **SMC data 修正后的外部固件消费/幂等性；uVar5 剩余长度未逐行确认** | 已改 total length、3<<40、args[2..4]；导出 API 无模块内调用者，需外部调用测试 |
| **U49** | **RPC cmd 4（notification）、0x14（bench）、0x15（I2C）未实现；当前走 supp，可能阻塞** | 原厂内联实现见 §6.13；固件在无 supplicant 时依赖这些命令会失败；需补 wq_entry/bench/I2C 路径 |
| **U50** | **supp 仅单 pending，无 supp_nowait/多请求队列；信号中断后不可中断等待** | 与原厂 idr/等待队列语义不同；与 tee-supplicant 多线程/重连的兼容性需真机测试 |
| **U51** | **自建 class tee 与 in-tree optee 冲突；peer-name 枚举范围；gh_msgq label 5 在 QTVM_WITH_AVF 下可能非法；与 qcom,test-msgq-oemvm 同 label 5** | DT 事实见 dt/mitee_nodes.md §1/§6；需确认目标内核配置与 optee 驱动是否加载，并验证 msgq 注册 |
| **U52** | **已实现 SHM_REGISTER 与 vmalloc “mem” 的多页 SGL/ghd_rm_mem_share/handle 表/unregister reclaim；运行时 Gunyah 行为、TUI 字体、多页/非连续页/失败回滚未验证；原厂 reclaim 前 RPC cmd5 通知未实现** | 代码在 mitee_shm_rm.c；MiTEE 是否接受该 memparcel/权限与 memref handle 仍需真机验证；cmd5 通知与未共享池路径的 paddr 语义需固件确认 |
| **U53** | **pool/cmd10、memlog/cmd11 已惰性初始化（mutex+1 s 节流）；TUI token 仍只在 init 尝试一次；VM 晚就绪/并发时序未验证** | 若模块加载早于 MiTEE 就绪，pool/memlog 会在首次使用重试；TUI token 仍需在 RM vm_state=3 或首次 ioctl 补重试 |
| **U54** | **/dev/tee0、/dev/teepriv0、/dev/mitee-tui* 权限/owner 依赖 udev/devtmpfs；未实现自定义 devnode** | 原厂 rc 仅设 tee0/teepriv0 0660 system:system；TUI 节点权限未知（HAL_CROSSCHECK #4）；需运行态确认 |
| **U55** | **未做模块签名/SELinux 策略/init rc 适配/真机启动时序验证** | 部署前需与 ROM 的 modules.load、SELinux、tee-supplicant.rc 联调 |

> 编号的不连续性说明：正文还引用了 U02b/U02c/U02d/U06d/U06e/U06f/U06h/U06i/U06l/U09b/U09c 等变体，已逐条列在本表中；正文没有使用的编号（如 U03/U07/U11/U15/U17/U21/U24/U28）不在本表单独定义。§10 的 U44–U55 为本版新增，需与 SUMMARY 的“全部 UNVERIFIED”列表一起阅读。
