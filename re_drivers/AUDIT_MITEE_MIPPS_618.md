# REDMI K90 / Android 17 / Linux 6.18 两套闭源替代驱动只读审计报告

- 审计对象：`re_drivers/mitee/`（MiTEE 重写）与 `re_drivers/mipps/`（MiPPS/SC8581 重写）
- 目标设备：Redmi K90 / annibale（SM8750），目标内核 Linux 6.18.39（android17-6.18）
- 审计日期：2026-12-16
- 工作根：`/home/kokomi/projects/k90kernel`
- 只读声明：本次审计未修改 `re_drivers/`、`soc-repo/`、`kernel/` 下任何源码、DT、配置或构建脚本；未连接手机，未执行 adb、fastboot、Bazel 或真实模块加载。唯一交付写入为本文件。此前用于编译验证的临时目标文件位于 `/tmp/audit_objs/`，不在源码树内。
- 验证边界：本报告基于源码、原厂反编译、SPEC、真实 6.18 头文件、目标 DTB、目标 vendor_boot v7 模块清单与真实符号表；只做了逐文件 clang 编译与 `nm` 符号核对，没有链接出 `.ko`，没有跑 modpost、签名、vermagic/CFI 检查，也没有真机 I2C、PMIC Glink、TEE 调用或充放电实验。

## 1. 总体结论

### 1.1 判定

| 模块 | 判定 | 依据摘要 |
|---|---|---|
| MiTEE | **No-Go** | 消息发送长度截断到 0x28、普通 SHM memref 线格式错误、kernel/RPC SHM 分配与生命周期缺陷、SHM id 跨 context 隔离缺失、SCM 权限方向错误。当前版本连握手和基本 TEE 调用都无法成立，且存在明确本地安全缺陷。 |
| MiPPS / SC8581 | **No-Go** | 按任务原文的“read_only_mode=1 时 100% 不向芯片写”标准，probe 就写 REG_CTRL1、保护寄存器、IRQ mask、0x84 和 NLPM GPIO，直接失败；remove/shutdown 对 I2C 失败无兜底，也无 watchdog 超时处理。按“允许保护/关断写”的宽松标准，可降级讨论台架，但仍不能上线。 |

结论不是“仅需小修即可上线”。两套驱动都需要先修 P0 并完成针对性真机分阶段验证；在此之前不应替换原厂模块，不应在带电池手机上启用充电，也不应让 MiTEE 服务 Keymint、锁屏或指纹。

### 1.2 计数

| 模块 | P0 | P1 | P2 |
|---|---:|---:|---:|
| MiTEE | 9 | 9 | 4 |
| MiPPS / SC8581 | 3 | 12 | 6 |
| 合计 | **12** | **21** | **10** |

另有 **5 项集成阻塞项**（不计入上述缺陷数，见 3.6）。若以 stock Android userspace（batterysecret、init.batterysecret.rc、原 MCA 消费者）为验收条件，这 5 项本身也应按 P0 处理。

### 1.3 最重要的发现

1. **MiTEE 的 IPC 帧发送长度错误**：`gh_msgq_send` 在握手第二帧、round_trip、SMC notify data 三处传 0x28，而结构体是 0x50，参数区从 +0x28 才开始。固件只收到消息头，命令号与参数全部丢失。
2. **MiTEE 普通 SHM 的 MEMREF 格式错误**：原厂未注册/共享池 SHM 用 `attr=type+4`（9/10/11）和物理地址；新代码对所有 type 5/6/7 都发 `attr=type`，把“已注册带 handle”的格式套在普通池 SHM 上。
3. **MiTEE SHM id 缺少 context 归属检查**：新 `mitee_shm_get_from_id` 只按全局 id 查，不接收 ctx，也不比较 `shm->ctx`；上游 6.18 明确检查 `shm->ctx != ctx`。任意打开 `/dev/tee0` 的进程可引用其他进程的 SHM 或 kernel RPC SHM。
4. **SC8581 的 read_only 不是只读**：设计注释自己写明 probe 永远做保护编程与关断，且允许“关断输出”；新代码默认 `read_only_mode=1` 仍写 I2C 和 NLPM。这是与任务要求的正面冲突，不是未触发边界情况。
5. **SC8581 的 remove/probe 失败路径不安全**：`remove` 和 `shutdown` 忽略关断返回值，`remove` 不拉低 NLPM；probe 在 `setup_nlpm` 之后任何失败都不拉低 NLPM；全文件没有 watchdog 超时处理。
6. **stock batterysecret 不能直接工作**：新 `mipps_pd` 只创建 `xm_power` class 与 `typec` 设备及 `strategy_pd_auth` 属性；`init.batterysecret.rc` 还依赖 `/sys/class/qcom-battery/*`、`/sys/class/xm_power/charger`、`/fuelgauge`、`/charge_log`、`/fg_master`、`/hw_monitor` 和 `typec/cc_orientation` 等节点。

## 2. 缺陷清单

严重度定义：**P0** = 阻断基本功能/启动，或直接违反安全/隔离契约，必须先修；**P1** = 明显功能、安全、可靠性或兼容性缺陷，上线前必须修；**P2** = 加固、文档、未验证或低概率问题。标记 **[继承]** 表示原厂同样存在；标记 **[设计改进]** 表示属于有意的 clean-room 安全改动，不计为缺陷。

### 2.1 P0 缺陷

| 编号 | 模块 | 位置 | 证据 | 影响 | 最小修复建议 |
|---|---|---|---|---|---|
| M-P0-01 | MiTEE IPC | `mitee_ipc.c:233`（第二握手）、`:469`（round_trip）、`:496`（smc_data）；结构体 `:32-40` | `struct mitee_ipc_msg` 为 0x50 字节，`arg[5]` 位于 +0x28；原厂 `mitee_dlkm.decomp.c:4614,5176,5193` 对握手/round_trip 发 0x50，SPEC §6.2 也写明 round_trip 与握手用 0x50、仅 msg_id 0 echo 用 0x28。新代码三处都传 0x28，等于只发头。 | firmware 收到的 cmd 5/0xc、fastcall poll、SMC notify 参数为空；握手失败、vm_state 永远到不了 3，TEE 无法初始化；这是当前第一致命项。 | 三处改为 `sizeof(struct mitee_ipc_msg)`（0x50）；保留 `:291` 的 0x28 echo；加 `static_assert` 验证 0x50 与 arg 偏移。 |
| M-P0-02 | MiTEE SHM memref | `mitee_core.c:569-604`，关键 `:591-596`；`mitee_shm_sec_handle` `:570-583` | 原厂 `mitee_dlkm.decomp.c:1310-1324`：未注册/池 SHM 的 MEMREF 发送 `attr=type+4`（9/10/11）、`a=物理地址`（`tee_shm_get_pa`）；只有已注册/共享 SHM 才用 `attr=type` 和 handle。新代码对所有 type 5/6/7 一律 `attr=type`，`a` 仍是用户 offset，`c` 是 sec_handle 或 paddr。 | 普通 `TEE_IOC_SHM_ALLOC` 池 SHM 的 memref 全部不符合 firmware ABI；锁屏、Keymint、指纹等所有用普通 SHM 的 TA 调用失败，表现为参数错误。 | 按 `shm->sec_handle`/注册状态分支：未注册用 `attr=type+4`、`a=paddr+offset`、`b=size`；已注册用 `attr=type`、`a=offset`、`b=size`、`c=handle`；NULL SHM 也走未注册分支；补对应 ABI 测试。 |
| M-P0-03 | MiTEE RPC SHM | `mitee_core.c:352-397`（`mitee_shm_alloc_kernel`）、`:260-266`（`mitee_shm_alloc`） | 原厂 worker `mitee_dlkm.decomp.c:3473-3484` 与 SPEC §4.10/§5.5：cmd 6 type 1/2 调 `tee_shm_alloc(ctx,size,0x81/0x83)`，来自 cmd10 共享池；新代码用 `alloc_pages_exact`，且 `mitee_shm_alloc` 只对 flags==0x23 走 pool。 | 返回给固件的 paddr 是私有页，不在 MiTEE 已映射的 4MB 共享池内；固件不可访问，RPC SHM_ALLOC 失败或读错，依赖 RPC 的 TA 无法工作。 | 改为从 `mitee_global->pool` 分配（或复用 `mitee_shm_alloc_common(..., from_pool=true)`），设置 `from_pool`，`mitee_shm_free` 用 `gen_pool_free`；扩展 flags 识别 0x81/0x83。 |
| M-P0-04 | MiTEE RPC SHM_FREE | `mitee_core.c:760-766`、`:803-826`、`:352-395` | 原厂 `mitee_dlkm.decomp.c:3452-3463` 直接对 firmware 给的 shm 指针 `tee_shm_put` 一次；新代码 lookup 先 `refcount_inc`，handler 再 `mitee_shm_put` 一次。初始 ref=1，lookup 后 2，put 后 1，永不释放。 | 每次 SHM_FREE 必漏一个 kernel shm、页和 type2 的 idr 项；长时间使用必然耗尽内存，并暂时掩盖 M-P0-05 的 UAF。 | 去掉 lookup 的多余引用，或成对 put 两次；在 refcount 归零时从 idr 移除；加 alloc/free 循环观察 refcount 与内存。 |
| M-P0-05 | MiTEE kernel SHM 生命周期 | `mitee_core.c:371,392`、`:442-455`、`:397-432` | 新代码给 kernel shm 设 `shm->ctx=ctx`，却只挂 `dev->kshm_list`；`mitee_shm_release_ctx` 只遍历 `ctx->shm_list`，ctx 释放后 `shm->ctx` 悬空。`mitee_shm_free` 的 `if (shm->ctx)` 分支用 `ctx->lock` 删除 `shm->node`，而 kernel shm 的 node 实际在 `dev->kshm_list`，应由 `dev->shm_lock` 保护，并与 `mitee_kshm_lookup` 并发。 | 修完 M-P0-04 后，ctx 关闭后再 SHM_FREE 会锁已释放 ctx，触发 UAF；即使不关闭，删除 kshm node 用错锁也会与 lookup 竞争，造成链表损坏。 | kernel shm 同时挂入 ctx 列表并正确加锁，或让 `release_ctx` 遍历 `kshm_list` 清 ctx；node 删除必须在所属列表的锁下；用一个 node 服务两个列表时必须显式类型区分。 |
| M-P0-06 | MiTEE SHM id 隔离 | `mitee_core.c:340-349`（`mitee_shm_get_from_id`）、`:522`（params_from_user）；`mitee.h:229` | 6.18 上游 `common/drivers/tee/tee_shm.c:664-684` 的 `tee_shm_get_from_id(ctx,id)` 在 idr 命中后明确检查 `shm->ctx != ctx`；SPEC §4.6 也写 `tee_shm_get_from_id(ctx,c)`。新函数只收 `dev,id`，没有 ctx 检查，且 idr 含所有 client 的 SHM 与 type2 kernel SHM。 | 任意能打开 `/dev/tee0` 的进程可引用其他进程的 SHM 或 kernel RPC SHM；通过 TEE 输出 memref 可写他人内存/破坏跨进程数据完整性，是明确的本地隔离漏洞。 | 改签名 `mitee_shm_get_from_id(struct mitee_ctx *ctx,int id)`，在 `dev->shm_lock` 下检查 `shm->ctx == ctx`；用户 memref 额外拒绝 `shm->kernel`；补多进程 id 越权测试。 |
| M-P0-07 | MiTEE SCM 共享方向 | `mitee_ipc.c:122-166`，关键 `:134` | 原厂 `mitee_msgq_share_mem_contiguous`（`mitee_dlkm.decomp.c:5489-5494`）的 `src` 是 host-only（`BIT(host)`），`dst` 才是 host+peer；原厂 `mitee_msgq_unshare_static_mem` 才用 host+peer 作为 src 恢复到 host。新代码初始 share 也用 host+peer。 | 初始共享时 peer 尚非 owner，src 含 peer 可能导致 `qcom_scm_assign_mem` 失败或错误撤权；静态 4MB 与任务队列共享失败，handshake/TEE boot 失败，也可能留下错误权限。 | 初始 share 的 src 改为 host-only，dst 保持 host+peer perm6；失败回滚与恢复用 src host+peer、dst host perm7。 |
| M-P0-08 | MiTEE 权限回收 | `mitee_ipc.c:173-182`，调用 `:401-409`、`:676`、`:705` | 原厂 `mitee_msgq_unshare_static_mem`（`mitee_dlkm.decomp.c:5440-5452`）在 `ghd_rm_mem_reclaim` 后调用 `qcom_scm_assign_mem(pa,size,host+peer,host-perm7,1)`。新 `mitee_ipc_unshare_static` 只 reclaim，不恢复 SCM。 | VM down、模块 remove 或 probe 失败后，peer 对 4MB 静态共享区仍可能保留读/写权限；下次 VM 启动可能带着旧权限，存在安全风险。 | 在 reclaim 后按 VMID 做 SCM 恢复；VMID 获取失败则拒绝探测/记录并强制隔离；覆盖 rm_notify down、remove、probe err 三条路径。 |
| M-P0-09 | MiTEE 队列 memparcel | `mitee_ipc.c:217-221`、`:689-715`；队列分配 `mitee_core.c:37-57` | 新代码保存 `msgq_handle_id` 但无人使用；remove/down 不 reclaim 队列 memparcel。原厂 `mitee_msgq_remove`（`mitee_dlkm.decomp.c:4941-5011`）也只 reclaim static 0x80、未 reclaim 0xe8，因此这是 **[继承]** 缺陷；但重写仍未修。 | 模块卸载或 VM down 后，队列 3 页可能仍被 peer 以旧 handle 访问；`mitee_queue_deinit` 可能随后释放这些页，形成 peer UAF；重复启动还会泄漏 handle。 | rm_notify down/remove 时先 reclaim `msgq_handle_id`，并按 host+peer 到 host 做 SCM 恢复；记录队列 label/VMID；不要只依赖 static unshare。 |
| S-P0-01 | SC8581 read_only 契约 | `sc8581_sy6541.c:7-17, 565-570, 2240-2284, 394-410, 815-835, 572-812` | 头注释明确：probe 永远运行 mandatory protection，即使 `read_only_mode=1`；只允许 protection、read-back 和 output disable。probe 在 `:2264` 拉高 NLPM、`:2271` 写 REG_CTRL1 关输出、`:2275` 调用 `sc8581_program_protections_locked`（写 REG_MODE、IRQ_MASK、0x84 key 等），与默认 read_only 无关。目标 DT `sc8585_master@6e` 还带 `support_reverse_quick_charge`（`fdt_from_dtb.dts:24961-24980`），会进入 0x84 写分支。 | 默认 `read_only_mode=1` 时仍发生大量 I2C 写与 NLPM GPIO 动作；若芯片原在充电，探测会先关输出，中断充电；不能称为严格只读。直接违反任务的 100% 不写要求，按 P0 处理。 | 增加真正的 `probe_no_write`（仅 detect/读取，不拉 NLPM、不关输出、不写保护）；若保护/关断必须做，改名 `protect_only_mode` 并文档化；严格台架只读阶段改用 I2C read-only 工具。 |
| S-P0-02 | SC8581 runtime read_only 写 API | `sc8581_sy6541.c:1881-1899`（enable_busucp）、`:1938-1949`（set_revchg）、`:2001-2009`（reprogram_protections）、`:1540`/`:997`（enable_charge）、`:1675`（enable_adc）、`:198-209`（write_allowed） | 设计允许“turning any output off is always allowed”和 `enable_busucp(true)` 的保护使能；`reprogram_protections` 无 `write_allowed` 检查；`set_revchg(false)` 会调用 `program_protections_locked(1)`。这些均可在 `read_only_mode=1` 下写入。 | 即使 probe 修好跳过写，调用这些 API 仍会写；read_only 不能作为安全互锁；可能改动保护、模式或关闭已使能输出，干扰现场充电状态。 | 所有写 API 统一加 `if (read_only) return -EPERM`；把安全关断拆成显式 `force_safe_off()` 并单独授权；`reprogram_protections` 必须检查；对“关断”例外单独做白名单。 |
| S-P0-03 | SC8581 remove/shutdown/watchdog | `sc8581_sy6541.c:2347-2373, 2375-2390, 815-835, 2261-2295, 2317-2341` | `remove` 对 `sc8581_disable_outputs_locked` 返回值只记录不重试、不拉低 NLPM；`shutdown` 忽略返回值，只在 role0 且 GPIO 可用时拉低 NLPM；probe 在 `setup_nlpm` 之后的任何失败（IRQ、g_cp 冲突）都不拉低；`disable_outputs` 只验证 CTRL1 bit7，未验证 bit6:3（QB/ACDRV/WPC/OVPGATE）；全文件无 watchdog 超时处理。 | I2C 失败、IRQ 失败或模块卸载时，charge/QB/ACDRV/WPC/OVPGATE 可能未清，NLPM 仍高；watchdog 超时无软件兜底；不能保证安全关闭。 | disable 做重试与多点 readback（bit7/6/5/4/3）；remove 与 probe 所有错误路径拉低 NLPM（若硬件语义确认）；实现 watchdog 事件/超时强制关断或 PMIC reset；失败必须上报并阻止 enable。 |

### 2.2 P1 缺陷

| 编号 | 模块 | 位置 | 证据 | 影响 | 最小修复建议 |
|---|---|---|---|---|---|
| M-P1-01 | MiTEE SMC data | `mitee_ipc.c:540-572`，关键 `:559-560` | 原厂 `mitee_smc_notify_data`（`mitee_dlkm.decomp.c:2747-2820`）：首块传 total 长度，后续块传当前 chunk 长度 `__n`，flags 为 3<<40。新代码所有块都用 `total<<48`。 | 超过 24 字节的 SMC notify data 在第二块起长度字段错误，固件会截断/拒绝，TUI 或安全提示类 SMC 数据失败。 | 首块用 total，后续块用 `n`；补 25/48/49 字节边界测试。 |
| M-P1-02 | MiTEE 轮询/应答 | `mitee_core.c:836, 872-887, 889-912`；`mitee_ipc.c:424-511` | `MITEE_RT_MAX_RETRY=1000000`，每轮 `mitee_ipc_round_trip` 可能等待完整超时；无墙钟截止；`mitee_rx_dequeue` 返回 task_id 但 `mitee_do_call_with_arg` 不比较；round_trip 的 completion 也无 sequence。 | 固件异常时 call_lock 可被长时间占用，TEE 全部阻塞；超时后的旧响应可被下一次请求消费，造成错误结果或状态污染。 | 加墙钟超时（例如按调用总时长），限制重试；发送/接收带 generation/task_id 并在消费前校验；丢弃迟到应答。 |
| M-P1-03 | MiTEE TUI | `mitee_core.c:945-949`；`mitee_tui.c:9, 341` | RPC 0x5a 直接返回 `TEE_ERROR_NOT_SUPPORTED`；TUI ioctl/poll 未接入固件回调；设备节点存在但核心路径为空。 | 指纹、安全 UI、TUI 相关调用不可用；若用户态或 HAL 依赖 TUI，功能失败。 | 实现 0x5a 回调注册/派发、TUI ioctl SHM/REG_CB/FREE、poll 事件；否则在 Kconfig/文档中明确禁用并移除节点。 |
| M-P1-04 | MiTEE supp | `mitee_supp.c:35, 61-86`；`mitee_core.c:951` | 只支持一个 outstanding `supp_pending`，第二个并发请求直接失败或互斥；`wait_for_completion_interruptible` 后还会无超时 `wait_for_completion`。 | 多线程 TEE 客户端在 supplicant 请求上串行/失败；supplicant 不响应时永久占用调用路径。 | 支持多 outstanding（idr/list）或明确单请求限制；加超时、取消与 release 唤醒；补并发测试。 |
| M-P1-05 | MiTEE VM 状态 | `mitee_ipc.c:640-645, 371-409` | probe 注册 GH RM notifier，但失败只 dev_warn 并继续；不查询当前 VM 状态，也不重试注册；若模块晚于 VM 启动加载，等不到 vm_status=2，vm_state 永不为 1/3。 | miTEE IPC 永不 ready；TEE 调用返回 -EAGAIN；启动顺序敏感。 | 注册 notifier 后查询当前 VM 状态（6.18 提供 `gh_rm_vm_get_status` 等），必要时重试；明确加载顺序依赖。 |
| M-P1-06 | MiTEE SHM unregister | `mitee_shm_rm.c:11-13, 220-233` | 原厂 `mitee_msgq_shm_unregister`（`mitee_dlkm.decomp.c:4008-4090`）在 reclaim 前先向 MiTEE 发 RPC cmd 5；新代码注释承认“不发送，因为 ctx 可能已释放”。 | TEE 侧可能保留旧 handle；随后 Linux 释放/pin 页面，形成 TEE stale mapping、泄漏或 UAF 风险。 | 在 unregister/reclaim 前发送 cmd 5；若 ctx 生命周期不允许，保留最小引用或延迟释放，并验证固件释放语义。 |
| M-P1-07 | MiTEE SHM id 引用计数 | `mitee_core.c:340-349, 397-440` | `mitee_shm_put` 在 refcount 变 0 后才进入 `mitee_shm_free`，而 idr 移除也在其中；窗口内 `mitee_shm_get_from_id` 可对 0 引用做 `refcount_inc`。6.18 上游在同一 teedev 锁内先移除 idr 再释放。 | 并发 close 与 invoke 可触发 refcount 警告、UAF 或访问已释放对象。 | refcount 归零时在 `dev->shm_lock` 下先 `idr_remove`，再释放；lookup 使用锁与 refcount 保护；加并发压力测试。 |
| M-P1-08 | MiTEE SCM 分配失败回滚 | `mitee_ipc.c:136-160` | `qcom_scm_assign_mem` 成功后，若 `acl`/`sgl` 分配失败，代码直接返回 -ENOMEM，没有恢复 host 权限。 | 失败后源页仍处于 host+peer 权限，后续重试或释放可能留下权限泄漏。 | 分配失败先执行权限回滚，再 kfree 并返回；与 M-P0-07 的初始方向修复一起做。 |
| M-P1-09 | MiTEE secmem RPC | `mitee_core.c:787-790`；原厂 `mitee_dlkm.decomp.c:5046-5047, 5336-5420` | cmd 6 type 0 直接返回 BAD_PARAMETERS；未实现原厂 cmd 0/1 的 secmem lend/unregister 回调和 `ghd_rm_mem_lend`。 | MiTEE 通过 RPC 请求 supp/TUI 安全内存时失败；相关 TUI/安全路径不可用。 | 实现 type0 的 alloc_suppl/free_suppl、rm_cb 注册 cmd0/1、lend/unlend；否则明确标记不支持并保证固件降级。 |
| S-P1-01 | SC8581 保护生命周期 | `sc8581_sy6541.c:997-1024, 897-976, 2278` | `sc8581_enable_charge_locked` 只检查 write_allowed，不检查 `prot_ok`；`base_init` 返回 void，每步失败只 warn；probe 在 base_init 后仍成功。 | 运行时 protection reprogram 失败后，后续 enable_charge 仍可打开 charge；base_init 的 0x42/FSW 等失败后仍允许充电，安全互锁不完整。 | `prot_ok` 为 false 时拒绝 enable；base_init 返回 int，任何关键失败阻止 probe 或标记不可充电；失败路径重试并上报。 |
| S-P1-02 | SC8581 ADC/只读第一阶段 | `sc8581_sy6541.c:1675-1686, 1075-1095` | `mipps_cp_enable_adc(true)` 在 read_only 下返回 -EPERM；probe 在 read_only 下跳过 base_init，ADC 是否已使能取决于 bootloader。target 第一阶段需要读传感器/ID。 | 若 bootloader 未使能 ADC，read_only 下无法主动打开 ADC，传感器读数为 0/陈旧；与“先 read_only 读传感器”的计划冲突。 | 将 ADC 使能视为只读测量许可（或提供单独的 `sensor_enable` 布尔参数），并验证芯片默认 ADC 状态；在严格零写下先用 I2C 工具确认。 |
| S-P1-03 | SC8581/PD max_ibat | `sc8581_sy6541.c:143, 1505`；`mipps_pd_core.c:454-459, 516-528` | SC8581 侧 `max_ibat_ma` 仅打印和导出，无硬件限流；PD 侧只在 `select_pps_pdo` clamp，`put_pps_max_power` 不 clamp；没有 in-tree 消费者调用 `select_pps_pdo`。 | 2000mA 只是软件声明，不保证实际充电/PPS 路径受限；stock 或 direct sysfs 路径可绕过。 | 在真正会下发电流的路径 clamp；给 SC8581 配置硬件 IBAT/IBUS 限值或明确由 charger 侧强制；补可观测审计。 |
| S-P1-04 | SC8581 故障消费者 | `sc8581_sy6541.c:2049-2125, 2140-2215` | IRQ work 只 `mipps_cp_notifier_call_chain` 上报事件；6.18 没有注册消费者的模块；无自动 disable，无初始延迟 work；fault notifier 注册 API 存在但无人使用。 | OVP/OCP/TSHUT 只依赖硬件自保护；若硬件未自锁，软件不兜底；probe 后首次 USB/fault 状态可能漏报。 | 至少提供一个 in-tree 消费者，遇到严重 fault 自动关断；在 probe 成功后排队初始状态读取；文档化硬件自保护假设。 |
| S-P1-05 | MiPPS 参数重复 | `mipps_pd_core.c:38-50`；`sc8581_sy6541.c:135-145` | 两个模块各自定义同名 `read_only_mode`、`enable_charge_pump`、`max_ibat_ma`；互相不读取。 | 只设置一个模块的参数会造成“PD 只读、CP 可写”或反向的不一致；启动参数容易漏写。 | 统一为一个安全参数提供者（或编译期依赖），启动时交叉校验并拒绝不一致；文档列出两个模块名。 |
| S-P1-06 | MiPPS MCA/充电集成 | `mipps_pd_sysfs.c:377-430`；`mipps_cp.h`；`mipps_pd.h` | 新代码不注册 `platform_class_cp_ops`、`mca_event`、`mca_charge_mievent`、`mca_sysfs`；只导出 `mipps_cp_*`/`mipps_pd_*`，6.18 无消费者；`mipps_pd` 自建 `xm_power`/`typec` 但缺少 charger/fuelgauge/charge_log 等节点。 | stock 充电框架不会调用新 API；batterysecret/init 依赖的节点缺失；只能作为独立 API 库，不能算 drop-in 替代。 | 明确集成边界：要么移植 MCA 兼容层/消费者，要么改造 HAL、init 与 qcom-battery 依赖；在任何“完整充电系统”验收前不得宣称替代成功。 |
| S-P1-07 | MiPPS Glink 响应校验 | `mipps_glink.c:188-205` | 成功分支只在 `len==280` 且 retcode==0 时校验 seq 并复制数据；`len!=280` 且 retcode==0 走 else，写入 retcode=0 并 complete，返回成功但 rx_data 是旧数据；错误响应完全不校验 seq。 | 短/畸形响应可被当成成功并返回陈旧数据；迟到的错误响应会完成下一次请求，造成假失败或请求配对错乱。 | 对所有响应校验 len、seq、opcode、owner；不匹配时不 complete 或返回协议错误；把 seq 校验移到错误分支；记录可恢复的 late response。 |
| S-P1-08 | MiPPS Glink ops UAF | `mipps_glink.c:70-86, 138-180, 209-222` | `sync_work` 与 state/notify 回调在锁内只复制 ops 指针，解锁后再调用；`mipps_pd_remove` 注销 ops 并释放 pd，无同步。 | PD 移除与 Glink 状态通知/工作并发时，回调使用已释放 pd；属于 UAF。 | 用引用计数/SRCU 或让回调持锁执行（避免死锁）；unregister_ops 时同步等待正在执行的回调/工作。 |
| S-P1-09 | MiPPS Glink remove/qbg | `mipps_glink.c:138-180, 230-295, 321-405` | 回调只路由 owner 0x800a；owner 0x8009 的 notify 被丢弃；`mipps_glink_remove` 先清全局指针，再等 rw_lock、cancel work、注销 client，已在途 xfer 可能持旧 g；probe 在注册后无条件 `state=1`。 | 依赖 qbg 通知的原厂消费者失效；remove/rebind 期间 xfer 或 state_cb 与释放竞争，存在 UAF；PMIC Glink down 时仍宣称 up。 | 保留 qbg ops/通知；为 g/xfer 加引用或同步屏障；state 由回调/当前状态决定，不无条件置 1；remove 与 probe 做完整生命周期同步。 |
| S-P1-10 | MiPPS get_pd_type 空指针 | `mipps_pd_core.c:258-277` | 先读 prop，再 `mutex_lock(&pd->lock)`，没有 `if (!pd)` 检查；其他导出函数大多检查。 | mipps_pd 未 probe/已 remove 但 mipps_glink 仍可读时，调用该导出 API 会空指针崩溃。 | 在函数入口检查 `pd`，返回 -ENODEV；所有导出 API 统一检查与生命周期保护。 |
| S-P1-11 | MiPPS PD read_only 语义 | `mipps_pd_core.c:15-19, 546-550`；`mipps_pd_sysfs.c:294-326` | 文档明确 read_only 仅阻止 port/power/charge-pump 属性写；认证/VDM 握手（request_vdm_cmd、verify_process、pd_verified、data_role）在 read_only 下仍可写。 | 若“严格只读”是全局验收条件，MiPPS 也不满足；若只限制功率路径，则需在文档和验证计划中明确区分。 | 将 `read_only` 与 `protocol_read_only` 分开；或在全局只读模式下拒绝所有 store，同时保留只读属性；验证计划明确使用哪一档。 |
| S-P1-12 | SC8581 reverse 关断 | `sc8581_sy6541.c:1349-1430` | `set_revchg(false)` 清 charge/QB/OVPGATE，对 SY 清 0x40/0x20，但不清 ACDRV/WPC 位；之后 program_protections(1) 会再写保护/模式；不验证这些位为 0。原厂同样未清 ACDRV/WPC。 | 反向充电若使用了 ACDRV/WPC，禁用后可能仍留下路径；保护重编程失败时更大。 | 禁用路径统一调用 `sc8581_disable_outputs_locked` 或显式清 bit6:3并 readback；失败重试；与 S-P0-03 合并验证。 |

### 2.3 P2 缺陷

| 编号 | 模块 | 位置 | 证据 | 影响 | 最小修复建议 |
|---|---|---|---|---|---|
| M-P2-01 | MiTEE memlog | `mitee_memlog.c:225-236, 13-15` | `proc_ops` 没有 owner；读指针/缓冲跨 fd 共享；minidump 明确未实现。 | 模块卸载时已打开 proc 文件有 UAF 风险；多读者可能竞争；崩溃转储不含 MiTEE 环。 | 在 release 时 pin module 或改为 debugfs/seq_file；每 fd 独立读偏移；按 6.18 原型补 minidump 或文档禁用。 |
| M-P2-02 | MiTEE SHM RM 竞争 | `mitee_shm_rm.c:93-217` | 两次检查同一 shm 的 parcel，中间无锁；并发 register 可创建两个 handle，后一个回滚会撤掉共同页的 peer 权限；`mitee_rm_reclaim_parcel` 先清 sec_handle 再 reclaim，失败后 handle 丢失。 | 低概率并发错误或权限丢失，难以复现。 | 用每 shm 互斥/状态机串行化；reclaim 成功后再清 sec_handle；失败保留 handle 供重试。 |
| M-P2-03 | MiTEE RPC 命令覆盖 | `mitee_core.c:914-966` | 只显式处理 3、5、6、7、0x5a，其余走 supp；原厂 `optee_rpc_cmd` 支持 4、0x14、0x15 等。 | TUI benchmark、I2C transfer 等未支持；非法/未知命令全部落到 supp，可能阻塞。 | 按原厂命令表补齐或明确拒绝；不要在无 supp 时无限等待。 |
| M-P2-04 | MiTEE memref 高位 | `mitee_core.c:585-596` | `type=params[i].attr & 0xff` 后 `mp[i].attr=type`，丢弃 attr 高位；原厂未注册分支用 attr+4，保留高位。 | 若 UAPI 传高位（保留/方向位），firmware 看到的 attr 不同。 | 已注册/未注册都从原始 attr 派生，使用 `params[i].attr` 而不是截断后的 type。 |
| S-P2-01 | MiPPS 值域校验 | `mipps_pd_sysfs.c:272-326` | verify_process/verified 只 sscanf 一个 int，不限制 0/1；原厂同样不限制，SPEC 写 0/1（这是加固项，不是相对原厂回退）。 | 写 2 等值会进入缓存并可能被 `get_pd_type` 当成 verified；用户态行为与规范不一致。 | 只接受 0/1，其余返回 -EINVAL；保持原厂错误码/格式兼容文档。 |
| S-P2-02 | MiPPS current_pr 推导 | `mipps_pd_core.c:415-439` | 原厂 provider 不在五个模块内；新代码从 state 0x2100e 的 0/1/2 推导 source/sink，未知 state 返回 unknown。 | 瞬态或 SRC_Disabled 等状态可能显示错误/空；未经验证。 | 在实机上对照 PD 协议 trace；若不可靠，改为查询原 provider 或隐藏该属性。 |
| S-P2-03 | SC8581 SY6541 | `sc8581_sy6541.c:1349-1430, 200-260` | 支持 SY6541 的 0x46 分支，但目标 DTB 只有 SC8585；SY 的 0xF6/0x28/0xF3 等未逐项对齐原厂。 | 换 SY 机型时可能失败；当前目标无影响。 | 用 SY6541 台架做独立验证；或在该 SoC 目标禁用 SY 分支。 |
| S-P2-04 | SC8581 dead code | `sc8581_sy6541.c:211-219` | `sc8581_yield_permission` 定义后无调用。 | 维护/编译警告噪音，无运行时影响。 | 删除或接入实际权限判断。 |
| S-P2-05 | SC8581 suspend API | `sc8581_sy6541.c:2392-2416`；各导出 API | suspend 只设 `i2c_is_working=false`，但 `mipps_cp_*` 写 API 不检查该标志；IRQ work 检查。 | 系统 suspend 期间若有消费者调用 API，I2C 可能失败或唤醒总线；当前无消费者。 | 所有 I2C 访问前检查 `i2c_is_working`，suspend 时拒绝写；resume 后重新校验状态。 |
| S-P2-06 | SC8581 shutdown 清理 | `sc8581_sy6541.c:2375-2390` | shutdown 不 cancel delayed work、不 free IRQ、不清 mark；依赖设备后续不再响应。 | 关机/重启极短窗口内可能仍有 IRQ work 访问芯片；通常由内核顺序兜底。 | shutdown 内取消 work/IRQ，至少设置不可访问标志；与 remove 共用安全关闭函数。 |

## 3. Linux 6.18 真实接入核对表

### 3.1 编译与符号验证结果

本次用 6.18.39 common 头文件、目标生成的 headers 与预置 clang 22.0.2 逐文件编译；MiTEE 以 `CONFIG_GH_MSGQ=1, CONFIG_GH_RM_DRV=1, CONFIG_QCOM_SECURE_BUFFER=1`，MiPPS 以 `CONFIG_QTI_PMIC_GLINK=1, CONFIG_GH_MSGQ=1` 条件编译。结果：MiTEE 7/7 文件 OK，MiPPS 4/4 文件 OK；MiPPS 日志中的警告全部来自 6.18 头文件（如 objpool 警告），没有源码编译错误。没有做 -Werror、CFI 或 modpost。

| 模块 | 源文件 | 外部符号总数 | vmlinux 内建 | 由 .ko 提供的模块符号 | 编译 |
|---|---|---:|---:|---:|---|
| MiTEE (`mitee_dlkm.ko`) | `mitee_core.c`, `mitee_supp.c`, `mitee_ipc.c`, `mitee_tui.c`, `mitee_memlog.c`, `mitee_smc.c`, `mitee_shm_rm.c` | 122 | 111 | 11 | OK |
| `mipps_pd.ko` | `mipps_glink.c`, `mipps_pd_core.c`, `mipps_pd_sysfs.c` | 38 | 35 | 3 | OK |
| `sc8581_sy6541.ko` | `sc8581_sy6541.c` | 47 | 47 | 0 | OK |

说明：之前的SUMMARY曾笼统给出 MiPPS 74 个符号；本次按模块用 `nm` 重新统计为 `mipps_pd` 38 + `sc8581` 47 = 85 个外部符号（其中 3 个由 `qti_pmic_glink` 提供）。MiTEE 的 122 与之前一致。`__this_module` 已排除，模块内跨文件符号已在链接时内部解析。

本轮把 161 个 vmlinux 内建符号（111+35+47 的并集，共 161）逐一与以下两个真实 symvers 对比：

- `/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/k90/k90_aarch64/Module.symvers`（10597 行）
- `/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64/Module.symvers`（10401 行）

结果：**161 个全部在两个 symvers 中都存在，无缺失、无 `nvmem_add_one_cell` 类被裁切现象**。逐模块列表见附录 A。

### 3.2 外部 .ko 符号提供者与目标加载位置

| 提供者 .ko | 符号 | CRC / 导出类型（来自 per-module symvers） | 目标 vendor_boot v7 路径 | modules.load 行 |
|---|---|---|---|---:
| `gh_msgq.ko` | `gh_msgq_register`, `gh_msgq_send`, `gh_msgq_recv`, `gh_msgq_unregister` | 0x7cf556c5 / 0x5e4deb10 / 0x15cc1466 / 0x7e9f6ebf，均 EXPORT_SYMBOL_GPL | `lib/modules/gh_msgq.ko` | 12 |
| `gh_rm_drv.ko` | `gh_rm_register_notifier`, `gh_rm_unregister_notifier`, `ghd_rm_get_vmid`, `ghd_rm_mem_share`, `ghd_rm_mem_reclaim` | 0x0a227d4d（register/unregister 同 CRC）, 0x7d5243e3, 0xa94c6b48, 0xf745ea32，均 EXPORT_SYMBOL_GPL | `lib/modules/gh_rm_drv.ko` | 13 |
| `qcom-scm.ko` | `qcom_scm_assign_mem` | 0xad9b4ffa，EXPORT_SYMBOL_GPL | `lib/modules/qcom-scm.ko` | 57 |
| `secure_buffer.ko` | `hyp_assign_table` | 0xfe9d0369，EXPORT_SYMBOL（非 GPL-only） | `lib/modules/secure_buffer.ko` | 86 |
| `qti_pmic_glink.ko` | `pmic_glink_write`, `pmic_glink_register_client`, `pmic_glink_unregister_client` | 0x0dec7cc3, 0x00824700, 0xd1634642，均 EXPORT_SYMBOL | `lib/modules/qti_pmic_glink.ko` | 148 |

per-module symvers 路径示例：`.../soc-repo/sun_perf/drivers/virt/gunyah/gh_msgq/sun_perf/drivers/virt/gunyah/gh_msgq_Module.symvers`；`gh_rm_drv`、`qcom-scm`、`secure_buffer`、`qti_pmic_glink` 同构。目标 183 个 .ko 中确实包含以上 5 个 provider；`modules.load` 中它们的位置见上表。

### 3.3 关键内核配置

| 配置 | sun_perf 目标配置 | 对审计的影响 |
|---|---|---|
| `CONFIG_GH_MSGQ` | `=m`（行 9503） | MiTEE 依赖的 gh_msgq 模块会构建 |
| `CONFIG_GH_RM_DRV` | `=m`（行 9504） | MiTEE 依赖的 RM 模块会构建 |
| `CONFIG_QCOM_SCM` | `=m`（行 2109） | SCM assign 可用 |
| `CONFIG_QCOM_SECURE_BUFFER` | `=m`（行 9362） | hyp_assign_table 可用 |
| `CONFIG_QTI_PMIC_GLINK` | `=m`（行 9377） | MiPPS 的 QTI PMIC-Glink API 可用 |
| `CONFIG_QCOM_PMIC_GLINK` | 未设置 | **不要**误用主线 PMIC-Glink API；新代码用的是 QTI 头 |
| `CONFIG_TEE` | `# CONFIG_TEE is not set`（行 7814） | 当前 MiTEE 可与内核 TEE 子系统隔离；若未来打开，会与 class `tee` 和 `/dev/tee0` 冲突 |
| `CONFIG_QTI_BATTERY_CHARGER` | `=m`（行 9234） | 配置为模块，但当前 out 未发现对应 .ko，v7 未加载，DT 节点 disabled；若日后加载会与 0x800a 冲突 |
| `CONFIG_TRIM_UNUSED_KSYMS` | `common` 与 `sun_perf` =y；`k90` 未设置 | 两个真实 symvers 都包含全部 161 个内建符号；配置本身不统一，但当前不导致审计符号缺失 |

**配置矛盾说明**：`k90/k90_aarch64_config/out_dir/.config:949` 是 `# CONFIG_TRIM_UNUSED_KSYMS is not set`；`common/kernel_aarch64_config/out_dir/.config:950` 与 `soc-repo/sun_perf_config/out_dir/.config:951` 是 `CONFIG_TRIM_UNUSED_KSYMS=y`。目标 `qti_pmic_glink` 等 provider 位于 sun_perf 目录，因此实际目标更接近 `sun_perf` 配置。无论采用哪套，本审计涉及的 161 个内建符号都已确认存在；但两套配置不一致不应长期保留，否则未来新增符号可能在另一套被裁掉。

### 3.4 头文件与 API 迁移点

| 本地兼容头 | 6.18 真实头 | 差异 | 结论/迁移动作 |
|---|---|---|---|
| `mitee/include_compat/linux/gunyah/gh_msgq.h` | `soc-repo/include/linux/gunyah/gh_msgq.h` | 字节一致 | 删除本地副本，构建时用真实头 |
| `mitee/include_compat/linux/gunyah/gh_rm_drv.h` | `soc-repo/include/linux/gunyah/gh_rm_drv.h` | 字节一致 | 同上 |
| `mitee/include_compat/linux/gunyah/gh_common.h` | `soc-repo/include/linux/gunyah/gh_common.h` | 字节一致 | 同上 |
| `mipps/include_compat/linux/soc/qcom/qti_pmic_glink.h` | `soc-repo/include/linux/soc/qcom/qti_pmic_glink.h` | 字节一致 | 删除本地副本，移除 Kbuild 的 `-I../include_compat`，用真实头 |
| `mitee/include_compat/soc/qcom/secure_buffer.h` | `soc-repo/include/soc/qcom/secure_buffer.h` | 本地版缺少 `enum vmid` 与 `#if IS_ENABLED(CONFIG_QCOM_SECURE_BUFFER)` 的 else 分支；真实头有完整枚举和配置门控 | 与真实头同步，或删除本地副本；目标 `=m` 可用真实头；若 `CONFIG_QCOM_SECURE_BUFFER=n`，真实头会变成返回 -EINVAL 的 static inline，本地版会让链接/行为不同 |

**Kbuild 现状**：`mitee/src/Kbuild` 只加 `-I$(src)`，没有本地兼容 include；生产构建会解析真实头。`mipps/src/Kbuild` 加了 `-I$(src)/../include_compat`，会优先用 qti 的本地副本；两者当前字节一致，但应删除以免将来漂移。`re_drivers/scripts/check_module.sh` 对两套都加了 compat include，这只能用于离线编译，不能替代真实 Kbuild。

**真实 API 使用正确性**：`pmic_glink_register_client`、`pmic_glink_unregister_client`、`pmic_glink_write` 的函数签名、`struct pmic_glink_client_data`、`enum pmic_glink_state` 与 6.18 `soc-repo/include/linux/soc/qcom/qti_pmic_glink.h` 一致；`gh_msgq_*`、`gh_rm_*`、`ghd_rm_*`、`gh_vm_names`、`GH_PRIMARY_VM`、`gh_memparcel_handle_t`、`qcom_scm_assign_mem`、`hyp_assign_table` 的原型也与 6.18 真实头一致。MiTEE 的 UAPI 测试（`tests/check_mitee_abi.c`，11 个结构、9 个 ioctl）在 clang 22.0.2 下通过；`CONFIG_TEE` 当前未设置，避免了与内核 TEE class 的直接符号/节点冲突。

### 3.5 设备树与驱动绑定

| DT 节点/属性 | 目标 DTB 证据 | 重写匹配情况 |
| --- | --- | --- |
| `mca,adsp_glink` | `re_drivers/dt/raw/fdt_from_dtb.dts:13767-13770`，`status = "ok"`，位于 `qcom,pmic_glink` 子节点 | `mipps_glink_driver` 的 of_match 为 `mca,adsp_glink`；`qti_pmic_glink` 在 probe 中 `of_platform_populate` 创建子 platform device，因此可以绑定 |
| `mca,adsp_pd_protocol` | `re_drivers/dt/raw/fdt_from_dtb.dts:33669-33672`，`status = "ok"` | `mipps_pd_driver` 的 of_match 为 `mca,adsp_pd_protocol`，匹配 |
| `sc8585_master@6e` | `re_drivers/dt/raw/fdt_from_dtb.dts:24961-24980`，`compatible = "sc8585_master"`，`reg = <0x6e>`，`ic_role = 0`，`support_reverse_quick_charge` | `sc8581_driver` 的 of/i2c id 表包含 `sc8585_master`；检测 0x85 对应 vendor 3；目标没有 `sc8585_slave` |
| `sc8585_slave` | 目标 DTB 未发现 | 驱动虽支持，但本目标不会实例化；双泵/主从场景未验证 |
| `qcom,battery_charger` | `re_drivers/dt/raw/fdt_from_dtb.dts:13757-13766`，`status = "disabled"` | 当前 QTI battery 节点 disabled；新 `mipps_pd` 用 0x800a，不受其影响；不要轻易改回 ok |
| `mca_protocol_pd_class` / `mca_protocol_qc_class` | `fdt_from_dtb.dts:33655-33667` 等，`status = "ok"` | 6.18 MCA 树按设计为 no-op（`soc-repo/drivers/power/supply/mca/modules.bzl`），这些节点无驱动绑定；新代码未提供这些 class |

**结论**：重写的 DT compatible 与目标节点匹配，`sc8585_master` 的地址/角色/阈值均在代码允许范围内，未发现 DT 编译或阈值越界。`mipps_pd`/`sc8581` 的 probe 可由 DT 触发。目标 v7 的 `modules.load` 当前没有 `mipps_pd.ko`、`sc8581_sy6541.ko`、`mitee_dlkm.ko`，必须在 provider 之后补充。

### 3.6 集成阻塞项（不计入 2.x 缺陷数，但按 stock userspace 验收时等效 P0）

| 编号 | 阻塞项 | 证据 | 影响 | 建议 |
|---|---|---|---|---|
| I-01 | stock batterysecret 节点不足 | `rom/.../init.batterysecret.rc:3-8, 34-39, 67-75` 与 `batterysecret` 字符串显示需要 `/sys/class/qcom-battery/{pd_verifed,request_vdm_cmd,verify_process}` 及 `/sys/class/xm_power/{charger,fuelgauge,charge_log,fg_master,hw_monitor}`；`mipps_pd` 只创建 `xm_power/typec/strategy_pd_auth`，没有 `typec/cc_orientation`、`has_dp`、`typec_mode` | 直接启动 stock batterysecret/init 会 chmod/读写失败；充电与认证 HAL 不完整 | 要么补兼容节点/驱动，要么改造 HAL 与 init；在 6.18 上先不要同时运行 stock batterysecret |
| I-02 | xm_power class 归属冲突 | `mipps_pd_sysfs.c:377-430` 自己 `class_create("xm_power")`；stock `mca_sysfs.ko` 通过 `class_create`/`device_create` 创建同名 class 和 `typec` 设备（`mca_sysfs` 字符串与未定义符号证实） | 如果将来加载/恢复任何 mca_sysfs 或其它 `xm_power` 提供者，`class_create` 返回 -EEXIST，`mipps_pd` probe 失败；新驱动不能与 MCA class 提供者共存 | 明确二选一：保持 MCA 全量 dropped 且由 `mipps_pd` 独占 class；或保留 mca_sysfs 并改为向现有 class 添加 group |
| I-03 | 0x800a Glink 客户端冲突 | 新 `mipps_internal.h:24` 用 0x800a/0x8009；`qti_battery_charger.c:26` 的 `MSG_OWNER_BC` 也是 32778（0x800a）；`qti_pmic_glink.c:346` 用 `idr_alloc` 保证唯一；`charger-ulog-glink`/`pmic_pdcharger_ulog` 也使用 32778 | 若加载 qti_battery_charger、charger-ulog-glink 或 pmic_pdcharger_ulog，`mipps_glink` 的主客户端注册失败；目标当前 DT battery 节点 disabled、v7 未加载这些模块，因此当前不冲突 | 在配置/init 中明确禁止这些 0x800a 客户端与 `mipps_pd` 同时加载；保留 DT disabled 或删除模块 |
| I-04 | 原 MCA 消费者/符号闭包 | 目标 6.18 的 `soc-repo/drivers/power/supply/mca/modules.bzl` 明确 `MCA is dropped`；stock 6.6 的 `mca_adsp_glink` 9 个依赖模块（camera、haptics 等）不在 v7；新 `mipps_pd`/`mipps_glink` 不导出 `mca_adsp_glink_*` 符号，也无 `mca_protocol_pd_class`/`mca_event` | 当前最小 target 不加载这些模块，所以不是运行时问题；但无法作为原厂 MCA 的“可增量恢复”替代，一旦恢复任何 MCA 消费者就会缺符号或不兼容 | 选择整栈替换并接受 stock 模块全部不兼容；或实现 MCA API 兼容层；不要做半替换 |
| I-05 | 新模块未加入目标加载链 | target `lib/modules/modules.load` 只有 5 个 provider（行 12/13/57/86/148），没有 3 个新模块；目标 183 个 .ko 也不含新 .ko；当前未生成 `.ko`、未签名、未做 modpost/vermagic | 新模块无法被当前 vendor_boot 加载；仅源码编译通过不等于可启动 | 用目标 Bazel/内核构建规则编译、签名、生成 modules.dep；放到 provider 之后，至少 gh_msgq/gh_rm_drv/qcom-scm/secure_buffer/qti_pmic_glink 之后 |

### 3.7 已验证通过或基本一致的项

- **MiTEE UAPI**：11 个结构体与 9 个 ioctl 的 sizeof/offsetof/ioctl 常量与 6.18 `tee.h`/原厂 ABI 一致；`tests/check_mitee_abi.c` 由 clang 22.0.2 编译通过。
- **MiTEE open_session 元参数**：0x101 UUID、client UUID、clnt_login 与原厂反编译一致。
- **MiTEE CA 路径前缀、版本 caps、队列结构/偏移、TEE 节点名 `/dev/tee0` 与 `/dev/teepriv0`**：与厂商一致。
- **MiTEE 当前不与内核 TEE class 冲突**：`CONFIG_TEE` 未设置；若未来打开需要重新评估。
- **MiTEE 设备节点/SELinux**：`/dev/tee0`、`/dev/teepriv0`、`/dev/mitee-tui*` 的 file_contexts 存在；`/proc/mitee_log` 及前缀覆盖 `/proc/mitee_log_key`；仅 `tee` 域有 read/open。仍需实机 `ls -Z` 验证。
- **MiPPS Glink 协议**：客户端 id 0x800a/0x8009、请求 0x114/响应 0x118、owner/type/opcode、seq、250 jiffies 超时与原厂反编译一致；`pmic_glink_register_client` 用的真实头/API 正确。
- **PD auth sysfs 路径和 11 个属性**：`/sys/class/xm_power/typec/strategy_pd_auth/*` 的属性名、模式、绝大多数格式化与原厂一致；`current_pr` 的未知值返回空也符合原厂观察（其 provider 缺失，见 S-P2-02）。
- **SC8581 ADC/OVP/OCP/UVP/FSW/mode 编码**：按原厂反编译核对，实际 DT 阈值均在允许范围；未发现 10x/1000x 单位错误；`sc8585_master` 为 vendor 3、device id 0x85。
- **SC8581 默认路径不 enable**：默认 `enable_charge_pump=0`，`mipps_cp_enable_charge(true)` 会被拒绝；probe 不会置 REG_CTRL1 bit7。**但仍会写保护/关断寄存器，见 S-P0-01。**
- **符号闭包**：MiTEE 122 个外部符号、mipps_pd 38 个、sc8581 47 个全部可解析；提供者 .ko 与目标 modules.load 均在；161 个 vmlinux 符号在 k90 与 common 两个 symvers 中均存在。

### 3.8 有意设计与原厂差异（不应误报为普通 bug）

- **移除 MCA 依赖**：6.18 树按用户决定 dropped MCA；新模块使用标准内核 API、自己的 `mipps_cp_*`/`mipps_pd_*` API、dev_* 日志和 notifier。它不是“偷懒少写 MCA”，而是 SPEC 明示的 clean-room 设计。但 stock userspace 兼容性因此不成立，见 3.6。
- **`mipps_pd` 自建 xm_power class/typec 设备**：原厂由 mca_sysfs 创建；在 MCA dropped 的目标上必须有人创建。该设计本身合理，但与 stock MCA class 不能共存，且缺少其它 xm_power 设备。
- **MiPPS 拒绝未知/短 VDM 命令、验证 hex、不原地改写调用者缓冲**：比原厂更严格，属于安全改进；需要承认它改变了原厂对非法输入的宽容行为。
- **`mipps_cp_set_mode` 在 charge enabled 时返回 -EBUSY**：原厂允许，重写改为拒绝，属于安全改进。
- **`mipps_pd_set_fixed_pd_volt` 在 verify_process 非 0 时返回 -EBUSY**：原厂静默跳过，重写显式报错，属于改进。
- **MiPPS Glink 清 retcode、校验长度、注销客户端、`mipps_pd` 自建 sysfs**：比原厂更安全/可维护；不能因为与反编译不同就判错。
- **MiTEE 使用返回错误而不是 BUG**：原厂在 TX/RX 异常时大量 BUG；重写返回 -EIO 等，属于改进。
- **MiTEE 不依赖 CONFIG_TEE**：在 `CONFIG_TEE=n` 的目标上必要；若打开内核 TEE 需重新设计。

## 4. 真机分阶段验证建议

> 以下只给验证顺序与安全边界，不构成“当前版本可以上机”的许可。严格只读阶段请先用 I2C read-only 工具、串口与断电手段；任何会写芯片或写 ADSP 的代码都应在修复对应 P0 后，在台架/外部限流电源上验证。

### 4.0 所有阶段的前置条件

1. **先修 P0，不直接烧录当前静态版本**。MiTEE 至少修 M-P0-01/02/03/04/05/06/07/08；MiPPS/SC8581 至少修 S-P0-01/02/03。
2. **构建与签名**：用目标 6.18 Bazel/内核构建规则编译 `mitee_dlkm.ko`、`mipps_pd.ko`、`sc8581_sy6541.ko`，检查 `modinfo` 的 vermagic、depends、alias、`__versions` CRC，签名后生成 modules.dep；不要只依赖逐文件 clang。
3. **加载顺序**：确保 `gh_msgq.ko`、`gh_rm_drv.ko`、`qcom-scm.ko`、`secure_buffer.ko`、`qti_pmic_glink.ko` 已加载；把新模块放在 `modules.load` 的 provider 之后（至少第 148 行之后更安全）。
4. **关闭冲突者**：不加载 `qti_battery_charger.ko`、`charger-ulog-glink.ko`、`pmic_pdcharger_ulog.ko`、原 `mca_*`；保持 DT `qcom,battery_charger` disabled；不启动 stock `batterysecret` 与 `vendor.xiaomi.hardware.micharge-service`。
5. **保持 `CONFIG_TEE=n`**；不要同时加载内核 TEE class/OP-TEE。
6. **设备与权限**：只在 root/串口可控的工程机上测试；`/dev/tee0`、`/dev/teepriv0` 暂时只给 tee 域/root；不要暴露给普通应用。
7. **恢复方案**：保留可启动的旧 boot/vendor_boot；准备串口/按键恢复；MiPPS 阶段使用外部限流电源与开关，不要接手机电池做高电流测试。

### 4.1 MiPPS / SC8581 阶段

#### 阶段 A：PD 只读（先于 SC8581）

- 只加载 `qti_pmic_glink.ko` 与 `mipps_pd.ko`。设置 `mipps_pd.read_only_mode=1 mipps_pd.enable_charge_pump=0`；**不加载** `sc8581_sy6541.ko`。
- 检查 `dmesg`：`MiPPS PMIC-GLink transport ready`、`PD protocol ready`；检查 `ls -l /sys/class/xm_power/typec/strategy_pd_auth` 与 `ls -Z`。
- 只读取以下属性，不写入：`current_state`、`adapter_id`、`adapter_svid`、`product_vdo`、`is_pd_adapter`、`data_role`、`current_pr`、`verified`、`verify_process`。这些 show 路径都是读 ADSP 属性，不改变功率路径。
- 不写 `request_vdm_cmd`、`verify_process`、`verified`、`data_role`；在严格只读阶段，任何 store 都不执行。
- 检查 `qti_battery_charger` 未加载、`/sys/class/qcom-battery` 不存在；确认没有其它 0x800a 客户端导致 `mipps_glink` 主客户端注册失败。
- **验收目标**：PD 状态可读、sysfs 格式正确、无 UAF/无 oops、无意外写入；不验证充电。

#### 阶段 B：SC8581 纯 ID/状态（当前代码必须先改）

- **当前 `sc8581_sy6541.ko` 在 probe 就写芯片，不能作为严格只读阶段加载。** 若必须在当前代码上做第一阶段，先用 root 的 I2C 工具（例如 `i2cdetect`、`i2cget`，仅读）在设备地址 0x6e、寄存器 0x6e 读取 device id，并读 0x0a/0x0b 状态；确认 0x85 后再讨论驱动。
- 如果目标是验证新驱动本身，需要先实现真正的 `probe_no_write`（S-P0-01）。在此之前只允许在台架 CP 板、外部供电、无电池条件下，接受“probe 会写保护/关断”这一已文档化的例外，并记录这是非严格只读。
- 加载 `sc8581_sy6541.ko` 时设置 `sc8581_sy6541.read_only_mode=1 enable_charge_pump=0`；不要设置 `buck_project`；不要调用 `mipps_cp_enable_charge`、`mipps_cp_enable_busucp`、`mipps_cp_set_revchg`、`mipps_cp_reprogram_protections`。
- 通过 `debugfs` 读取 `/sys/kernel/debug/sc8581_sy6541/registers` 与 `status`，确认：vendor=3、device_id=0x85、REG_CTRL1 bit7=0、NLPM 状态符合预期；如有示波器/电流表，确认没有 charge 电流。
- 记录 probe 前后 REG_CTRL1、REG_MODE、保护寄存器；若需要 ADC，验证默认 ADC 是否使能；当前 read_only 下 `mipps_cp_enable_adc(true)` 会被拒绝（S-P1-02），不要用调试模块强行打开。

#### 阶段 C：安全关断与异常路径（必须先修 S-P0-03）

- 在台架上制造 I2C 失败（隔离/断开 SDA/SCL 或使用可编程电源/夹具），然后执行 module remove、probe 失败、shutdown；用示波器确认 REG_CTRL1 bit7/6/5/4/3 归零、NLPM 拉低。
- 读取 fault notifier 订阅；在没有 in-tree 消费者前，fault 事件只记录，不要把它当作软件自动关断。
- 检查 watchdog/REG_TIMEOUT 行为；若硬件不自行关断，禁止 enable charge。

#### 阶段 D：低功率充电（仅在 A-C 通过且 P0 修复后）

- 使用 CP 台架/外部限流电源，初始电流限制很低（例如 100-500mA），不要直接接手机大电池。
- 同时设置 `mipps_pd.read_only_mode=0 mipps_pd.enable_charge_pump=1` 与 `sc8581_sy6541.read_only_mode=0 enable_charge_pump=1`，确认两边参数一致；这是唯一允许写保护/模式的路径。
- 先验证 `prot_ok`、base_init、SC8585 的 0x42/FSW（以及 SY 的 F6，本目标不涉及）与模式；再允许 `mipps_cp_enable_charge(true)`；每步读回并限制时间。
- 监测 VBAT/VBUS/IBAT/温度/故障事件；一旦异常，断开外部电源并拉低 NLPM。

### 4.2 MiTEE 阶段

#### 阶段 A：UAPI-only（不调用固件）

- 在修完或至少确认 probe 不崩溃后加载 `mitee_dlkm.ko`；检查 `/dev/tee0`、`/dev/teepriv0`、`/proc/mitee_log` 与 SELinux 标签。
- 用最小测试程序做 `TEE_IOC_VERSION`（以及 `TEE_IOC_SHM_ALLOC` 的 fd/mmap/refcount 测试）；不调用 `TEE_IOC_OPEN_SESSION`、`TEE_IOC_INVOKE`、`TEE_IOC_SUPPL_*`、TUI ioctl。
- 在 `dmesg` 中检查 IPC 握手失败、SCM 失败、`vm_state` 未 ready 的日志；当前 M-P0-01/07 预计会导致失败，这本身是验证证据。
- **验收目标**：设备节点/UAPI/内存映射可用，无 oops；不要求 TA。

#### 阶段 B：IPC 握手与普通 TEE 调用（修 M-P0-01 及 03/04 后）

- 先用一个最小测试 TA，不用 Keymint、锁屏、指纹。打开 session、invoke 简单命令，确认无超时、无 `call_lock` 永久占用。
- 检查 task_id/sequence 是否匹配，观察 stale response；通过人为延迟/丢包测试 M-P1-02。
- 仍不要启用 TUI/0x5a、secmem、supp 多并发。

#### 阶段 C：SHM 与安全边界（修 M-P0-02/03/04/05/06 后）

- 普通 `TEE_IOC_SHM_ALLOC`（pool）与 `TEE_IOC_SHM_REGISTER` 各做 memref 输入/输出；验证 firmware 端能读写、Kernel refcount 不泄漏。
- 多进程隔离测试：进程 A 分配 SHM，进程 B 尝试用 A 的 id 做 memref；修复前应失败/被拒绝，修复后必须拒绝。
- 关闭 ctx 后确认 kernel shm 释放；反复 alloc/free 做内存与 idr 泄漏检查。

#### 阶段 D：Keymint/锁屏/指纹/TUI（最后）

- 只有在 A-C 全部通过、无 UAF、无泄漏、TUI 0x5a 实现（若需要）后，才在工程机上测试 Keymint、锁屏、指纹与 TUI。
- TUI/指纹测试前先确认 0x5a、TUI ioctl、poll、secmem RPC；当前均不支持。
- 任何一次 TEE 调用超时或 oops 都应立即停止并回收模块，不能继续锁屏测试。

## 5. 对 SPEC/SUMMARY 的修正与未验证项

1. **目标 6.18 的 MCA 栈已按用户决定 dropped**：`soc-repo/drivers/power/supply/mca/modules.bzl` 明确写 MCA dropped。因此 stock 6.6 的 9 个 `mca_adsp_glink` 依赖模块在当前 target 不加载；之前把它作为当前运行时 P0 的表述不准确。它仍然是 stock userspace/完整 MCA 替换的集成阻塞项（I-04）。
2. **目标 DTB 确实存在 `mca,adsp_glink` 与 `mca,adsp_pd_protocol`**，且 status ok；SPEC 早期“DT 中无同名节点”的 UNVERIFIED 在目标 DTB 中已解决。`qti_pmic_glink` 会 `of_platform_populate` 子节点，重写驱动可绑定。
3. **目标实际是 SC8585（0x85），不是 SC8581**；没有 `sc8585_slave`。新驱动的 `sc8585_master`/0x85 分支匹配；默认阈值均在允许范围。
4. **0x800a 与 qti_battery_charger 的冲突是条件性的**：目标 DT `qcom,battery_charger` disabled、v7 不加载 qti_battery/charger-ulog/pmic_pdcharger_ulog，所以当前没有 0x800a 运行时冲突；若加载这些模块则必冲突（I-03）。
5. **`mitee_msgq_remove` 不回收 queue memparcel 是原厂继承**：原厂同样只 reclaim static 0x80；重写仍未修。按安全 UAF 风险列 P0，但不应称为相对原厂回退。
6. **`mipps_pd` 的 verify_process/verified 0/1 校验是加固项**：原厂也接受任意 int；因此从“相对原厂回归”降为 P2（S-P2-01），不是 P1。
7. **`mitee_shm_get_from_id` 缺 ctx 检查是本次新发现**，不在原 SUMMARY 的清单中；按 P0 安全隔离缺陷处理。
8. **MiPPS 外部符号数按模块重新统计为 85（38+47），不是 74**；MiTEE 122 与之前一致；161 个内建符号在 k90/common 两个 symvers 中全部存在。
9. **`mipps_glink` 对短 notify 的行为不是原厂缺陷**：原厂把固定 0x100 传给 ops，新代码按实际 len 传 `payload_len`，更安全；不能因为与原厂不同就判错。
10. **仍未验证**：真实 I2C 时序、真实 PMIC Glink SSR/重启、SC8581 物理保护、TEE 固件握手、TUI/Keymint/指纹、modpost/CFI/模块签名、SELinux 实机 `ls -Z`、stock batterysecret 运行、watchdog 硬件行为。

## 6. 关键证据路径

- MiTEE 源码：`re_drivers/mitee/src/`；反编译：`re_drivers/mitee/decompiled/mitee_dlkm.decomp.c`；SPEC：`re_drivers/mitee/SPEC.md`；UAPI 测试：`re_drivers/tests/check_mitee_abi.c`。
- MiPPS 源码：`re_drivers/mipps/src/`；反编译：`re_drivers/mipps/decompiled/sc8581_sy6541.decomp.c`、`mca_adsp_glink.decomp.c`、`qcom_adsp_pd_protocol.decomp.c`、`mca_pd_auth.decomp.c`；SPEC：`re_drivers/mipps/SPEC.md`。
- 目标 DTB：`re_drivers/dt/raw/fdt_from_dtb.dts`（13757, 13767, 24961, 33669 行附近）。
- HAL/用户态交叉：`re_drivers/HAL_CROSSCHECK.md`；stock `batterysecret` 与 `init.batterysecret.rc` 位于 `rom/out/roundtrip/vendor/extract/vendor/`。
- 目标 vendor_boot v7 cpio：`out_phase2_boot/phase2c_v7/normal/work/vendor_ramdisk_phase2c_v7.cpio`（183 个 .ko；`lib/modules/modules.load` 12/13/57/86/148 行）。
- 真实 6.18 头文件与 symvers：`/home/kokomi/kernel_work/android17-6.18/common/include/`、`.../soc-repo/include/`、`.../bazel-out/k8-fastbuild/bin/k90/k90_aarch64/Module.symvers`、`.../common/kernel_aarch64/Module.symvers`。
- 逐文件编译日志：`re_drivers/logs/check_mitee.log`（ALL OK）、`re_drivers/logs/check_mipps.log`（ALL OK）；临时 .o 位于 `/tmp/audit_objs/`。

## 附录 A：逐模块内建符号清单

以下为 `nm` 得到的 vmlinux 导出符号，均已与 `k90` 和 `common` 两个 Module.symvers 核对存在。模块 .ko 提供者符号见 3.2；内部跨文件符号已在各自 .ko 内解析。

### A.1 MiTEE（111 个 vmlinux 符号）

```text
___ratelimit __arch_copy_from_user __arch_copy_to_user __check_object_size __init_swait_queue_head __init_waitqueue_head __kmalloc_cache_noprof __kmalloc_noprof __list_add_valid_or_report __list_del_entry_valid_or_report __mutex_init __of_parse_phandle_with_args __platform_driver_register __wake_up _dev_err _dev_info _dev_warn _printk _raw_spin_lock_irqsave _raw_spin_unlock_irqrestore alloc_chrdev_region alloc_pages_exact_noprof alt_cb_patch_nops anon_inode_getfd anon_inode_getfile cdev_add cdev_del cdev_init class_create class_destroy compat_ptr_ioctl complete d_path device_create device_create_with_groups device_destroy dma_alloc_attrs dma_free_attrs fd_install finish_wait fput free_pages_exact gen_pool_add_owner gen_pool_alloc_algo_owner gen_pool_create gen_pool_destroy gen_pool_free_owner get_task_exe_file get_unused_fd_flags idr_alloc idr_destroy idr_find idr_get_next idr_remove in_egroup_p init_wait_entry jiffies kfree kimage_voffset kmalloc_caches kthread_create_on_node kthread_should_stop kthread_stop ktime_get_real_ts64 mem_alloc_profiling_key memchr memcpy memremap memset memstart_addr memunmap msleep msleep_interruptible mutex_lock mutex_unlock nonseekable_open of_address_to_resource of_find_compatible_node of_find_property of_property_read_bool of_property_read_variable_u32_array pin_user_pages_fast platform_driver_unregister prepare_to_wait_event proc_create proc_remove put_unused_fd refcount_warn_saturate remap_pfn_range remap_vmalloc_range schedule sg_alloc_table_from_pages_segment sg_free_table sha1_final sha1_init sha1_update snprintf strncmp sysfs_emit unpin_user_pages unregister_chrdev_region usleep_range_state uuid_null validate_usercopy_range vfree vmalloc_to_page vmalloc_user_noprof wait_for_completion wait_for_completion_interruptible wait_for_completion_timeout wake_up_process
```

### A.2 mipps_pd（35 个 vmlinux 符号）

```text
___ratelimit __fortify_panic __init_swait_queue_head __mutex_init __platform_driver_register _dev_err _dev_info _dev_warn _printk cancel_work_sync class_create class_destroy complete device_create device_unregister devm_kmalloc kobj_sysfs_ops kobject_del kobject_init_and_add kobject_put memcpy mutex_lock mutex_unlock param_ops_bool param_ops_int platform_driver_unregister queue_work_on sized_strscpy sscanf strnlen sysfs_create_group sysfs_emit sysfs_remove_group system_wq wait_for_completion_timeout
```

### A.3 sc8581_sy6541（47 个 vmlinux 符号）

```text
___ratelimit __mutex_init _dev_err _dev_info _dev_warn _printk blocking_notifier_call_chain blocking_notifier_chain_register blocking_notifier_chain_unregister cancel_delayed_work_sync debugfs_create_dir debugfs_create_file_full debugfs_remove delayed_work_timer_fn device_set_wakeup_capable device_wakeup_enable devm_gpio_request_one devm_kmalloc free_irq gpio_to_desc gpiod_direction_output_raw gpiod_to_irq i2c_del_driver i2c_register_driver i2c_smbus_read_byte_data i2c_smbus_read_word_data i2c_smbus_write_byte_data irq_set_irq_wake msleep mutex_lock mutex_unlock of_get_named_gpio of_property_read_bool of_property_read_variable_u32_array param_ops_bool param_ops_int pm_wakeup_dev_event queue_delayed_work_on request_threaded_irq seq_lseek seq_printf seq_putc seq_read single_open single_release system_percpu_wq timer_init_key
```

## 附录 B：符号提供者与目标 .ko 核对命令摘要

- 统计对象：`/tmp/audit_objs/{mitee_*.o,mipps_glink.o,mipps_pd_core.o,mipps_pd_sysfs.o,sc8581_sy6541.o}` 的 `nm -u` 与 `nm` 定义集合相减，排除 `__this_module`。
- 提供者导出：`nm -g --defined-only` 对目标 provider .ko，或用 per-module symvers 的更准确条目。
- 目标 .ko 存在于 cpio 的 `lib/modules/`；目标 183 个 .ko 中，本审计涉及 5 个 provider，其余（包括 QTI battery、charger-ulog、pmic_pdcharger_ulog、mca_*）均未加载。
- 目标配置与 symvers 的精确路径见 3.1 与 3.3。

---

本报告为只读审计结论；未修改任何源码、DT、配置或构建脚本。
