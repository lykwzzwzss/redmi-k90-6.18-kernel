# REDMI K90 MiTEE / MiPPS（SC8581）P0/P1 修复与离线验证报告（第五轮 R-P1-06 补修版，含第四轮 R-P1-04/R-P1-05）

- 日期：2026-12-17（初版 + 五轮复审/整改）
- 审计基线：`re_drivers/AUDIT_MITEE_MIPPS_618.md`（本轮未修改，留作复审基线）
- 工作根：`/home/kokomi/projects/k90kernel`
- 红线执行：全程离线；未执行 `adb`/`fastboot`/刷机；未调用内核 Bazel/Kbuild；未修改 `soc-repo/`、`kernel/`、`out_phase2_boot/`、任何镜像、`modules.load`、原厂 DTB 或内核树；未修改 `test_env/re_sil/` 工具代码。
- 复审状态：首轮复审 No-Go（阻断项 R-P0-01，跟进 R-P1-01/R-P1-02）；第二轮复审指出 R-P0-02 后，本版继续以 ctx 引用计数 + fd 持有初始 SHM 引用的模型关闭 R-P0-01/R-P0-02；第三轮复审结论为 **No-Go、A1 未清零**，并指出两个阻断项 **R-P1-04（M-P1-05 把 RUNNING 直接当作握手完成）** 与 **R-P1-05（S-P1-10 的 PD remove/sysfs 锁序死锁）**；第四轮修复这两个阻断项并补充回归；第四轮复审进一步发现 **R-P1-06**（down reclaim 失败保留 handle 后，up 的 state 0 早退跳过了 stale queue/static cleanup），**第五轮已补修并新增回归**。A1 是否整体清零、整体验收是否通过仍待 Lead 复审；本报告不自行宣布通过或可上机。A2 两项继续保持 fail-closed 安全降级，完整功能标记 BLOCKED。
- 验证边界：本轮只做了 6.18 头文件逐文件 clang 编译、宿主态单元测试/I2C SiL 模拟、ABI 静态断言编译、对象级符号核对与既有合成 trace 校验；**没有调用 Bazel/Kbuild，没有链接 `.ko`、没有 modpost/签名/vermagic/CFI 检查，也没有真机 I2C、PMIC Glink、TEE 握手、充电或 watchdog 实验**。本报告明确区分：默认 stub 配置编译（无 `CONFIG_GH_MSGQ`/`CONFIG_GH_RM_DRV`/`CONFIG_QTI_PMIC_GLINK`）与带目标配置宏的头文件编译；两者都不是目标内核的最终链接。
- 本轮日志位置：所有第五轮编译对象、测试二进制、单测/ASAN/ABI/trace/符号/补丁校验日志均在 `/tmp/k90_round5/`；第四轮历史临时日志与 `re_drivers/logs/` 下第三轮日志仍保留在原位置。文中的源码行号为最终源码位置；个别旧段落的历史行号可能随本轮修改偏移，以函数名、测试名为准。

## 1. 结论摘要

此前已接受的 **12 个 P0（MiTEE 9 个 + SC8581 3 个）、2 个紧耦合 P1（M-P1-08、S-P1-12）以及复审 4 项（R-P0-01、R-P0-02、R-P1-01、R-P1-02）保持不变、不重开**。第三轮复审的结论是 **A1 未清零**，两个阻断项为 **R-P1-04** 与 **R-P1-05**；第四轮修复这两个阻断项并补齐回归。第四轮复审发现 **R-P1-06**，第五轮修复该恢复路径回退。A1 其余项目沿用第三轮离线证据，**A1 整体是否清零仍待 Lead 复审**；**A2 2 项（M-P1-03 TUI、M-P1-09 secmem）继续保持安全降级，完整功能未启用并标记 BLOCKED**。本轮（第五轮）离线门禁与口径如下：

| 门禁 | 结果 | 证据 |
|---|---|---|
| `mitee` 源码编译（stub 配置，真实 6.18 头） | **7/7 OK，0 warning** | `/tmp/k90_round5/check_mitee_stub.log` |
| `mipps` 源码编译（stub 配置，真实 6.18 头） | **4/4 OK，0 warning** | `/tmp/k90_round5/check_mipps_stub.log` |
| 目标头文件配置编译（`-DCONFIG_GH_MSGQ=1 -DCONFIG_GH_RM_DRV=1 -DCONFIG_QTI_PMIC_GLINK=1`） | **mitee 7/7、mipps 4/4 OK，0 warning；只是编译，不是链接** | `/tmp/k90_round5/check_mitee_target.log`、`/tmp/k90_round5/check_mipps_target.log` |
| 宿主态单测 + SiL（9 个测试可执行文件） | **3995 checks，0 failures** | `/tmp/k90_round5/ut.log` |
| 同一套测试 AddressSanitizer | **3995 checks，0 failures，无 UAF** | `/tmp/k90_round5/ut_asan.log` |
| MiTEE legacy TEE UAPI ABI | **PASS**（生成 103 行断言，clang 22.0.2 编译通过） | `/tmp/k90_round5/check_mitee_abi.log` |
| SC8581 golden trace（显式 `read_only_mode=0` 保护编程路径） | **VERDICT: PASS**（50 个合成事件） | `/tmp/k90_round5/check_sc8581_i2c_sil.log` |
| stub 配置对象符号核对 | mitee/mipps_pd 对象中**没有** `gh_msgq_*`、`gh_rm_*`、`ghd_rm_*`、`pmic_glink_*` 未定义符号；这些头文件展开为 static inline stub，**不能作为真实链接/符号闭包证据** | `/tmp/k90_round5/symbol_check_stub.log` |
| 目标配置对象符号核对 | 目标未定义符号见 6.5；其中一组符号不在两个 6.18 `Module.symvers` 中，目标内核链接仍未验证，归入 I-04/UNVERIFIED | `/tmp/k90_round5/symbol_check_target.log` |
| 复审 R-P0-01/R-P0-02：用户态 SHM fd/ctx/mmap 生命周期 | **PASS**（fd 关闭后 id/pool/链表节点立即可释放；ctx 先关后 fd 仍安全；64 次循环不耗尽池；真实 tee open/release；ASAN 无 UAF） | `test_user_shm_*` / `test_tee_file_ctx_lifecycle` |
| 复审 R-P1-01：reclaim/SCM 失败重试状态 | **PASS**（静态区/队列 reclaim 失败保留 handle；SCM 失败保留 pending；state 0 的 up 会重试 stale queue/static cleanup 后再共享静态区） | `test_scm_restore_retry_state`、`test_up_retries_failed_reclaim_handles` |
| R-P1-06（第四轮复审发现，第五轮补修） | **PASS（离线）**：down reclaim 失败保留两个 handle 后，READY 会重试 queue/static reclaim、清理旧 handle、重新共享静态区并进入 state 1 | `test_up_retries_failed_reclaim_handles` |
| 复审 R-P1-02：只读紧急关断 NLPM | **PASS**（`force_safe_off` 按需请求并拉低 NLPM；probe/普通 remove 仍为 0 写/0 GPIO） | `test_read_only_zero_write` |
| R-P1-04（第三轮阻断，M-P1-05） | **PASS（离线）**：RUNNING 只能共享静态区并进入 state 1，不能伪造 state 3/ready；state 3 仅由完整 msg_id 0/1/2 且两个 memparcel handle 非 0 设置；probe 在 receiver 就绪后注册 notifier/query；晚 RUNNING fail-closed | `test_probe_late_running_vm`、`test_notify_running_does_not_complete_handshake`、`test_handshake_msg2_requires_queue_handle`、`test_handshake_normal_msg0_msg1_msg2`、`test_probe_receiver_ready_before_rm_events` |
| R-P1-05（第三轮阻断，S-P1-10） | **PASS（离线）**：remove 先移除 sysfs（不持写锁），再取写锁等待在途导出 API；probe 重复实例清理不持写锁 | `test_pd_remove_sysfs_callback_lock_order`、`test_pd_duplicate_probe_sysfs_cleanup_lock_order` |
| 第三轮 A1 其余项 | 仍以第三轮离线证据为准；第五轮未重开前两轮已接受项；A1 整体清零待复审 | 见 6.6 |
| 第三轮 A2：TUI/secmem 安全降级 | **PASS（仅降级路径）**；完整 TUI/secmem **BLOCKED**，未实现 | `test_mitee_tui` / `test_rpc_unsupported_families` |
| 第五轮累计补丁 | **PASS**（从第四轮源码反向重建基线，正向应用后与当前 `mitee/`、`mipps/` 无差异；当前源码反向 dry-run 通过） | `/tmp/k90_round5/patch_validation.log` |

**定向修复判定：此前已接受的前两轮 18 项保持不变；第三轮的 R-P1-04、R-P1-05 与第四轮复审的 R-P1-06 已在本轮（第五轮）完成离线回归；A1 整体是否清零、整体验收是否通过仍待 Lead 复审。A2 的 TUI/secmem 只完成了安全降级，完整功能未启用（BLOCKED）。** 不自行宣布整体通过或可上机。目标内核配置的真实链接、目标符号闭包、A2 完整功能、审计报告中的其它 P1/P2 和 5 项集成阻塞仍见第 8 节；运行时行为仍属 UNVERIFIED。SC8581 的 `remove`/`shutdown` 执行 `safe_off` **只在 `read_only_mode=0` 时发生**；默认 `read_only_mode=1` 下按只读设计要求不写 I2C、不拉 NLPM。

- **R-P0-01/R-P0-02（阻断项，已修复并替换既有方案）**：`ctx->shm_list` 改为非持有索引；ioctl 返回的初始 SHM 引用由 fd 持有；每个用户 SHM 持有 1 个 ctx 引用，`ctx` 另有打开文件引用。关闭 SHM fd（或最后一个 VMA）立即释放 SHM、idr、ctx 节点、池内存与 memparcel；先关 `/dev/tee0` 时只摘链，fd/VMA 仍可存活至关闭，最后由 `mitee_shm_free()` 释放 ctx。
- **R-P1-01（已修复；第五轮补齐 R-P1-06 回归）**：静态区与队列分别增加 SCM restore pending 位。reclaim 失败保留 handle；reclaim 成功后置 pending，SCM 失败时保留 pending 供后续重试；`rm_notify` down 会尝试回收，state 0 的 up 会先重试陈旧 queue 与 static handle/pending，成功清理后重新共享静态区并进入 state 1；state≥1 的重复事件幂等返回；握手仍保留队列兜底，probe 错误路径与 remove 也会重试。
- **R-P1-06（第四轮复审发现，第五轮修复）**：`mitee_ipc_vm_up_locked()` 之前存在“state 0 且 static_handle 非 0 就置 state 1 返回”的早退，导致 down reclaim 失败后保留的 stale handles 跳过了 queue/static cleanup。已删除该早退，state 0 一律先清理再重新共享；新增 `test_up_retries_failed_reclaim_handles` 覆盖两个 reclaim 都失败后再 READY 的场景；详见 6.9。
- **R-P1-02（已修复）**：`mipps_cp_force_safe_off()` 是只读模式下唯一的显式写入例外；若 probe 因只读跳过 NLPM 请求，紧急路径会按需请求 `cp-nlpm-gpio` 并拉低。普通只读 probe、普通运行时写 API、只读 remove/shutdown 的 0 写/0 GPIO 语义不变。
- **R-P1-04（第三轮阻断，第四轮修复/离线验证）**：`mitee_ipc_vm_up_locked()` 不再接受 target_state=3；RUNNING/READY 都只允许把状态从 0 带到静态共享后的 state 1。`vm_state=3` 只能由接收线程在 state 2、`static_handle` 与 `msgq_handle_id` 均非 0、收到合法 `msg_id=2` 时设置；`mitee_ipc_ready()` 同时要求 present、state 3 和两个 handle。probe 改为先注册 msgq 并启动接收线程，再注册 RM notifier 和执行状态查询；晚 RUNNING 没有握手时保持 ready=false，TEE 调用由 core 返回 EAGAIN。新增回归见 6.6。
- **R-P1-05（第三轮阻断，第四轮修复/离线验证）**：`mipps_pd_remove()` 改为不持 `mipps_pd_life_lock` 执行 `mipps_pd_sysfs_exit()`，sysfs 回调全部退出后再取写锁等待在途导出 API、注销 Glink ops 并清全局；probe 的重复实例清理路径同样不在写锁内移除 sysfs。回归模拟 sysfs 回调已持有 active 引用后等待读锁，并检查 sysfs_exit 入口不能持写锁。
- **A1 MiTEE 其余项**：R-P1-03（up 队列清理失败后仍继续静态区 cleanup/share）、M-P1-01（SMC data 分块长度/flags）、M-P1-02（空闲时丢弃迟到回复、轮询检查点受 30 s 墙钟 deadline 约束、task_id 过滤、调用者 buffer 上限；单次 `round_trip` 10 s 与 cmd5 `msleep_interruptible` 不受该 30 s 约束）、M-P1-04（supp 单 outstanding、10 s 可中断等待、release/超时唤醒与迟到 send/release 生命周期）、M-P1-05（含上述 R-P1-04：peer-name/notifier/查询/down/up 幂等，不再把 RUNNING 当握手完成；R-P1-06 补齐 down reclaim 失败后的 up cleanup 重试）、M-P1-06（reclaim 前发送 RPC cmd5，失败不阻塞 reclaim）、M-P1-07（SHM id/refcount 并发压力测试）。
- **A1 MiPPS/SC8581 其余项**：S-P1-01（base_init fail-fast、失败不发布 g_cp、统一输出使能门）、S-P1-07（Glink 响应严格校验）、S-P1-08（ops 回调引用计数/unregister 等待与 sync_work state/gen 校验）、S-P1-09（Glink remove 生命周期、down 投递、QBG ops 注册与 owner 路由）、S-P1-10（含上述 R-P1-05：PD API 生命周期锁、remove 顺序、sysfs 失败不发布全局）。
- **A2（安全降级，完整功能 BLOCKED）**：M-P1-03 TUI 的 `mitee_tui_init()` 改为返回 `-EOPNOTSUPP`，不创建 `/dev/mitee-tui*`，不调用 SMC connect/signal；M-P1-09 secmem 的 supp SHM type0（cmd6/cmd7）与 0x5a 路径不再分配/借出内存。完整 TUI 与 secmem 因离线缺少已验证的固件协议/句柄生命周期/VM down 清理语义，未实现，风险与后续项见第 8 节。

## 2. 交付物

| 路径 | 内容 |
|---|---|
| `re_drivers/mitee_p0_fix.patch` | MiTEE 累计源码补丁（含前几轮修复、第三轮 A1/A2、第四轮 R-P1-04/M-P1-02 口径修正与第五轮 R-P1-06；`patch -p1` 可用；含删除 4 个重复兼容头） |
| `re_drivers/mipps_p0_fix.patch` | MiPPS/SC8581 累计源码补丁（含前几轮修复、第三轮 A1、第四轮 R-P1-05；第五轮重新生成并校验；含删除 1 个重复兼容头与 Kbuild 调整） |
| `re_drivers/FIX_MITEE_MIPPS_P0_REPORT.md` | 本报告 |
| `re_drivers/tests/ut/` | 宿主态内核 shim、mock、九套自动化测试与 `run_ut.sh` |
| `re_drivers/logs/` | 第三轮历史编译/单测/ASAN/ABI/trace/符号/补丁日志；**本轮未覆盖** |
| `/tmp/k90_round5/` | 第五轮临时对象、测试二进制与编译/单测/ASAN/ABI/trace/符号/补丁校验日志（本报告引用） |

补丁只覆盖两个驱动目录；`tests/`、`scripts/check_module.sh` 与 `tests/ut/run_ut.sh` 的回归设施变更保留在工作区。第五轮补丁已按当前源码重建并完成正反向校验：正向应用到重建基线后与当前工作树 `diff -rq` 无差异，对当前源码反向 dry-run 通过；详见 6.7 与 `/tmp/k90_round5/patch_validation.log`。重建基线仍来自旧补丁反推，并非独立原始快照，此点在 6.7 明示。

## 3. MiTEE 修复逐条对照

### M-P0-01（IPC 帧截断到 0x28）— 已修复

- 位置：`mitee/src/mitee_ipc.c:43-46`（static_assert）、`:343`（第二握手）、`:597`/`:624`（round_trip 异步/fastcall）、`:401`（保留的 msg_id 0 echo）。
- 修复前：握手第二帧、round_trip、SMC notify data 发送长度均为 `0x28`，固件只收到 0x50 头部，命令号和参数全部丢失。
- 修复后：三处改为 `sizeof(struct mitee_ipc_msg)`；新增 `static_assert(sizeof(struct mitee_ipc_msg) == 0x50)` 与 `offsetof(..., arg) == 0x28`；msg_id 0 echo 仍为 `0x28`。
- 验证：`test_mitee_ipc` 的 `test_frame_lengths()` 检查握手两帧、fastcall/async round_trip、25 字节 smc_data 分块及空数据分块均为 0x50，echo 为 0x28；驱动自身 static_assert 在编译期执行。

### M-P0-02（普通 SHM memref ABI 错误）— 已修复

- 位置：`mitee/src/mitee_core.c:568-607`（`mitee_to_msg_params`）及 `mitee_shm_paddr()`。
- 修复前：所有 type 5/6/7 都发 `attr=type`、`a=用户 offset`、`c=sec_handle/paddr`，池 SHM 与已注册 SHM 混用同一线格式。
- 修复后：按 `sec_handle`/注册状态分支——未注册池 SHM（含 NULL）发 `attr=type+4`（9/10/11）、`a=paddr+offset`、`b=size`、`c=shm`（NULL 时 0）；已注册/共享 SHM 发 `attr=type`、`a=offset`、`b=size`、`c=handle`。已注册判断与保留 attr 高位按原厂 `shm->flags & 0x8`/`sec_handle` 语义处理。
- 验证：`test_memref_abi()` 分别检查池 SHM、vmalloc “mem” SHM、用户 `TEE_IOC_SHM_REGISTER` SHM、NULL SHM 四条路径的 attr/a/b/c；`test_mitee_ipc` 同套编译通过。

### M-P0-03（RPC kernel SHM 未走 cmd10 共享池）— 已修复

- 位置：`mitee/src/mitee_core.c:272-285`（flags 识别）、`:375-386`（`mitee_shm_alloc_kernel`）、`:388`（`mitee_shm_free`）。
- 修复前：`mitee_shm_alloc_kernel()` 用 `alloc_pages_exact()` 私有页；`mitee_shm_alloc()` 只认 flags 0x23。
- 修复后：kernel type 1/2 分别以最终 flags `0xa1`/`0xa3` 从 `ctx->dev->pool`（cmd10 共享池）分配，设置 `from_pool`/`kernel`；`mitee_shm_alloc()` 额外识别 `0x81`/`0x83`；释放统一走 `gen_pool_free()`，并在 idr/kshm 链表移除后释放。
- 验证：`test_kernel_shm_pool_and_lifecycle()` 做 100 轮 type1/type2 `alloc → free`，检查 `from_pool`、flags `0xa1/0xa3`、idr 项、池分配计数、kshm 链表均归零。

### M-P0-04（RPC SHM_FREE 引用计数泄漏）— 已修复

- 位置：`mitee/src/mitee_core.c:765`（`mitee_kshm_lookup`）、`mitee_handle_rpc_shm_free()`、`:388`（`mitee_shm_free`）。
- 修复前：lookup 先 `refcount_inc()`，handler 再 `mitee_shm_put()`；初始 ref=1，lookup 后 2，put 后 1，永不释放。
- 修复后：lookup 不再额外取引用；handler 的单次 `mitee_shm_put()` 正好释放固件对象持有的初始引用，归零时在 `dev->shm_lock` 下移除 idr 与 kshm 节点并释放页/池对象。
- 验证：100 轮 alloc/free 后池计数为 0、idr 无残留、kshm 链表为空；ASAN 运行无 UAF。

### M-P0-05（kernel SHM 生命周期悬空与链表锁错误）— 已修复

- 位置：`mitee/src/mitee.h`（`mitee_shm` 字段语义）、`mitee_core.c:165-262`（`mitee_shm_alloc_common` 的 kernel 分支）、`:388-432`（`mitee_shm_free`）、`mitee_shm_release_ctx()`。
- 修复前：kernel shm 设 `shm->ctx=ctx` 却只挂 `dev->kshm_list`；释放时用 `ctx->lock` 删除实际属于 `kshm_list` 的 node；ctx 关闭后留下悬空 `shm->ctx`。
- 修复后：kernel shm 明确为设备/固件所有，`shm->ctx=NULL`，只挂 `dev->kshm_list` 并由 `dev->shm_lock` 保护；用户 SHM 只挂 `ctx->shm_list` 并由 `ctx->lock` 保护。`mitee_shm_free()` 按 `shm->kernel` 选择正确锁与归属删除，用户 SHM 的 ctx 指针在持锁时清空。
- 验证：`test_ctx_close_then_shm_free_no_uaf()` 分配 ctx A 的 kernel SHM → 关闭并释放 ctx A（`mitee_ctx_put`） → 用 ctx B 执行 SHM_FREE，成功释放且不触碰已释放 ctx；`test_kernel_shm_pool_and_lifecycle()` 检查 kernel SHM 只出现在 kshm_list；ASAN 无 UAF。

### M-P0-06（跨进程 SHM id 越权）— 已修复

- 位置：`mitee/src/mitee.h:230`（签名）、`mitee_core.c:360-372`（`mitee_shm_get_from_id`）、`:511-521`（用户 memref 路径显式拒绝 `shm->kernel`）。
- 修复前：lookup 只按全局 id 查找，不校验 `shm->ctx`；任意 `/dev/tee0` 进程可引用他人 SHM 或 kernel RPC SHM。
- 修复后：签名改为 `mitee_shm_get_from_id(struct mitee_ctx *ctx, int id)`；在 `dev->shm_lock` 下检查 `shm->ctx == ctx` 并用 `refcount_inc_not_zero()`；用户 memref 路径再显式拒绝 `shm->kernel`。
- 验证：`test_cross_ctx_isolation()` 构造 ctx A/B，验证 B 查 A 的 id 返回 NULL、B 的 MEMREF 参数被拒；kernel SHM 的 id 对用户 lookup 与 MEMREF 均被拒；A 自身路径正常。

### M-P0-07（SCM 初始源掩码错误）+ M-P1-08（分配失败回滚）— 已修复

- 位置：`mitee/src/mitee_ipc.c:128-215`（`mitee_ipc_restore_scm`/`mitee_ipc_share_mem`）。
- 修复前：初始 share 用 `src=host|peer`；`qcom_scm_assign_mem()` 成功后若 acl/sgl 分配失败直接返回 -ENOMEM，无权限回滚。
- 修复后：初始 share 改为 `src=BIT(host)`、`dst={host,peer}` perm 6；acl/sgl 分配失败与 `ghd_rm_mem_share()` 失败都走 `host+peer → host perm 7` 的 SCM 回滚；保留原始错误码，回滚失败只记录。
- 验证：`test_share_direction_and_rollbacks()` 检查成功路径 src/dst/ACL/SGL；通过 `ut_scm_fail_alloc_after_call` 触发 acl 分配失败、通过 `ut_share_fail` 触发 share 失败，均观察第二次 SCM 调用为 `src=host+peer`、`dst=host perm 7`，且返回码正确。

### M-P0-08（静态共享区回收不恢复 SCM 权限）— 已修复

- 位置：`mitee/src/mitee_ipc.c:219-255`（`mitee_ipc_unshare_static`）；调用路径 `:558-569`（rm_notify down）、`:840-841`（probe err_cleanup）、`:879-880`（remove）。
- 修复前：只 `ghd_rm_mem_reclaim()`，不恢复 SCM；VMID 获取失败也没有拒绝逻辑。
- 修复后：`ghd_rm_mem_reclaim()` 后以 `src=BIT(host)|BIT(peer)`、`dst={host,7}` 调 `qcom_scm_assign_mem()`；VMID 获取失败时记录错误并返回 `-EINVAL`，不回收也不恢复；rm_notify down、remove、probe 错误清理三条路径均调用并记录错误。reclaim 失败时保留 handle 供重试；reclaim 成功后若 SCM 恢复失败，则保留 R-P1-01 的 pending 位供后续重试。
- 验证：`test_static_unshare_paths()` 验证顺序与 VMID 失败拒绝；`test_remove_path()`、`test_probe_error_path()` 分别覆盖 remove 与 probe 错误路径的回调序列；`test_scm_restore_retry_state()` 覆盖 reclaim 失败与 SCM 失败两个分支。

### M-P0-09（队列 memparcel 未 reclaim / 未恢复 SCM）— 已修复

- 位置：`mitee/src/mitee_ipc.c:257-298`（`mitee_ipc_unshare_queue`）、`:318-329`（握手前清理陈旧队列 handle）、`:558-569`（rm_notify down）、`:879-880`（remove）。
- 修复前：`msgq_handle_id` 只记录不使用；down/remove 不 reclaim 队列 memparcel。
- 修复后：down 与 remove 先 `ghd_rm_mem_reclaim(msgq_handle_id)`，再对队列范围做 `host+peer → host perm 7` 的 SCM 恢复；`mitee_exit()` 在队列 unshare 失败时通过 `queue_release_blocked` 跳过队列页释放；握手若发现陈旧 `msgq_handle_id` 或队列 SCM restore pending，先重试清理，失败则不覆盖/继续共享。队列 reclaim 失败保留队列 handle，SCM 失败保留队列 pending 位（R-P1-01）。
- 验证：`test_static_unshare_paths()` 的 down 分支检查 reclaim 顺序为 queue(0x90) 后 static(0x80)、两次 SCM 恢复范围分别匹配 queue/shared；`test_remove_path()` 检查 remove 同样序列；`test_scm_restore_retry_state()` 覆盖队列 reclaim/SCM 失败与握手重试。

### R-P0-01（首轮复审阻断：用户态 SHM 的 ctx 释放与 fd 引用不一致）— 已修复

- 位置：`mitee/src/mitee_core.c:165-179`（ctx 引用计数辅助）、`:256-281`（分配/注册时取 ctx 引用）、`:420-467`（`mitee_shm_free` 清链并释放 ctx 引用）、`:473-487`（`mitee_shm_release_ctx`）、`:489-501`（`mitee_shm_get_fd`）、`:1273-1328`（两个 SHM ioctl）、`:1440-1512`（ctx 打开/释放）、`mitee/src/mitee.h:119-140`。
- 首轮问题：旧实现中 `ctx->shm_list` 不持有引用，`release_ctx()` 却对节点执行 `mitee_shm_put()`；先关 `/dev/tee0` 再关 SHM fd（或 VMA 持有 file 引用）会在 fd/VMA 仍打开时释放 SHM，随后 fd release 对已释放对象执行 `mitee_shm_put()`，触发 heap-use-after-free。
- 最终模型：**SHM 的初始引用归 fd 所有，ctx 列表是“非持有”索引**；每个用户 SHM 在创建时额外持有 1 个 `ctx` 引用，`mitee_ctx` 另有 1 个打开文件引用。因此：
  - fd 打开期间，SHM refs=1（fd）；关闭 fd 时 `mitee_shm_release()` 立即把 SHM refs 降到 0，`mitee_shm_free()` 立即移除 idr、ctx 链表节点、释放池/vmalloc/pinned pages/memparcel，并释放该 SHM 持有的 ctx 引用。
  - 若 `/dev/tee0` 先关闭：`mitee_shm_release_ctx()` 只在 `ctx->lock` 下把 SHM 从索引链表摘除（不释放 SHM），ctx 仍被 SHM 引用保持存活；fd/VMA 仍可 mmap/使用；最后一个 fd/VMA 关闭时 SHM 再释放并最终 `kfree(ctx)`。
  - `mitee_tee_release()` 只在函数末尾 `mitee_ctx_put()` 释放文件引用；`mitee_shm_get_from_id()` 仍要求 `shm->ctx == ctx` 且 `refcount_inc_not_zero()`；ioctl 失败或 `get_fd()` 失败时由 ioctl 释放初始引用，避免泄漏。
- 验证：`test_user_shm_fd_then_ctx_close()`（先关 tee0 后关 fd）、`test_user_shm_fd_close_before_ctx()`（先关 fd 后关 tee0，fd 一关 id/池/链表节点立即释放）、`test_user_shm_mmap_survives_ctx_close()`（ctx 关闭后 VMA 仍可 map，最后 file 关闭才释放；含 `TEE_IOC_SHM_REGISTER` 路径）、`test_user_shm_fd_close_releases_pool()`（同一 ctx 下 64 次 4KiB 分配/关闭 fd，64KiB mock 池不耗尽）。普通与 ASAN 构建均通过，ASAN 下未报 UAF/泄漏。

### R-P0-02（第二轮复审阻断：关闭 SHM fd 后不释放，SHM 池耗尽）— 已修复

- 位置：`mitee/src/mitee_core.c:165-179`、`:256-281`、`:372-382`、`:420-467`、`:473-487`、`:1273-1328`、`:1440-1512`；`mitee/src/mitee.h:119-140`。
- 第二轮复审问题：上一版改为“ctx 链表持有分配引用”后，ioctl 返回时 SHM refs=2（列表引用 + fd 引用）；关闭 SHM fd 只把 refs 从 2 降到 1，对象、idr 项、池内存、pinned pages 和 memparcel 都要等到关闭 `/dev/tee0` 才释放。对 64KiB mock 池，16 次 4KiB 分配后第 17 次即 `-ENOMEM`；生产 cmd10 约 2MiB 池约 512 次后耗尽，并会连带影响固件 RPC SHM。
- 修复后：移除“ctx 列表持有 SHM 分配引用”的模型，改为 **fd/VMA 引用决定 SHM 生命周期**：
  - `mitee_shm_alloc_common()` / `mitee_shm_register()` 返回的初始 SHM 引用由调用方（两个 SHM ioctl）转交给新 fd；`ctx->shm_list` 不再持有 SHM 引用。
  - 每个用户 SHM 持有 1 个 `ctx->refs`；`mitee_shm_free()` 在清链、释放资源后 `mitee_ctx_put()`；`mitee_tee_open()` 设 `ctx->refs=1`（打开文件），`mitee_tee_release()` 在末尾 `mitee_ctx_put()`。
  - 关闭 SHM fd（含最后一个 VMA 释放）立即释放 SHM；`mitee_shm_release_ctx()` 只摘链，不再 put SHM，也不再要求 fd 先关；两种关闭顺序均安全。
- 验证：`test_user_shm_fd_close_before_ctx()` 断言 fd 关闭后 `idr_find()==NULL`、`pool->alloc_count==0`、`list_empty(&ctx->shm_list)`、ctx 仅剩文件引用；`test_user_shm_fd_close_releases_pool()` 在 ctx 保持打开时循环 64 次 4KiB 分配 + 关闭 fd，断言每次 pool 归零、无 -ENOMEM、无 id/链表残留；同时保留 R-P0-01 的“先关 tee0 后关 fd”和 mmap 路径回归。
- 说明：这是复审建议的第一种方案（ctx 引用计数）。它同时解决了 R-P0-01 的 UAF 与 R-P0-02 的延迟释放；不采用“仅删掉 release_ctx() 中的 put”的半方案，因为那会留下 ctx 销毁与并发 `mitee_shm_free()` 的同步空洞。

### R-P1-01（复审跟进：SCM 恢复失败后无法重试）— 已修复（第五轮补齐 R-P1-06 回归）

- 位置：`mitee/src/mitee_ipc.c:79/94`（`static_scm_restore_pending` / `queue_scm_restore_pending`）、`:222-258`（静态区 unshare）、`:260-301`（队列 unshare）、`:315-365`（握手前陈旧队列清理）、`:559-620`（vm_down/vm_up 与 cleanup 入口；`mitee_ipc_rm_notify()` 在 `:663-704`）。
- 修复前：`ghd_rm_mem_reclaim()` 成功后立即把 `static_handle`/`msgq_handle_id` 清 0；若随后 `qcom_scm_assign_mem()` 失败，只记录日志并返回。调用方（如 rm_notify down）也只记录错误并清 `vm_state`，没有留下任何可按 handle/地址重试的状态；之后的 up/handshake 因 handle 已为 0 不会再次恢复权限。
- 修复后：
  - **reclaim 失败**：保留原 handle、不执行 SCM 恢复、返回错误，下一次调用可重新 reclaim。
  - **reclaim 成功**：先清 handle 并置 pending；SCM 成功才清 pending；SCM 失败保留 pending、返回错误，后续重试只做 SCM assign，不会对已回收 handle 再次 reclaim。
  - 重试入口：`mitee_ipc_rm_notify()` 的 down 会先尝试回收队列与静态区；**state 0 的 up 无论 `static_handle` 是否仍非 0，都会先重试队列 pending（或陈旧 `msgq_handle_id`）与静态区 stale handle/pending，成功清理后再共享静态区并进入 state 1**；state≥1 的重复 READY/RUNNING 仍幂等返回；`mitee_ipc_handshake_msg1()` 保留队列 pending/陈旧 handle 的清理兜底，probe error cleanup 与 remove 也会调用同一对 unshare 辅助函数。R-P1-06 删除的正是此前 state 0 且 `static_handle` 非 0 时直接置 state 1 的早退。
  - 若 up 的队列清理失败，会记录错误但**继续执行静态区 cleanup/share**（当前 R-P1-03 行为）；后续 handshake/remove 仍会重试队列，避免在旧队列 memparcel 尚未回收时覆盖其 handle。
  - 队列若存在 pending 但范围缺失，明确返回 `-EINVAL` 并保留 pending，不静默当成功。
- 验证：`test_scm_restore_retry_state()` 覆盖静态区与队列的 reclaim 失败、SCM 失败、失败后重试（验证不会第二次 reclaim），以及 rm_notify down（两项 SCM 失败）→ up（重试队列与静态恢复并共享静态区）→ handshake（共享新队列）的顺序。**`test_up_retries_failed_reclaim_handles()` 覆盖两个 handle 存在且 state=3 时 down 的两个 reclaim 均失败（handle 保留、state=0），恢复 reclaim 后 READY 再次触发 queue/static reclaim、清理旧 handle、重新共享静态区并进入 state 1**；该用例在修复前代码上失败（4 项断言），修复后通过。`test_static_unshare_paths()`、`test_remove_path()`、`test_probe_error_path()` 仍通过。
- 边界：模块 remove/probe 最终清理发生在对象即将销毁时，若此处的 SCM restore 仍失败，会记录错误并拒绝释放 DMA 缓冲，但模块卸载后已无内存状态可重试；这是“拒绝带着 peer 权限释放内存”的安全选择，不是可恢复的业务重试。

## 4. MiPPS / SC8581 修复逐条对照

### S-P0-01（`read_only_mode=1` 仍写寄存器并拉高 NLPM）— 已修复

- 位置：`mipps/src/sc8581_sy6541.c:2572-2710`（probe）、`:461-483`（NLPM 仅在非只读时 setup）、`:882`（disable）、`:639`（protection 编程注释与调用条件）。
- 修复前：probe 无条件 `setup_nlpm()`（拉高 NLPM）、`disable_outputs_locked()`、`program_protections_locked()`，默认 read_only=1 仍写 REG_CTRL1/保护/IRQ_MASK/0x84 分支。
- 修复后：probe 先取 `read_only` 快照；`read_only_mode=1` 时只做设备 ID 读取（0x6e）与状态/模式读取（0x0a/0x10/0x0e），不请求/拉高 NLPM，不写任何寄存器，不进入保护编程/0x84 分支，不请求 IRQ；`read_only_mode=0, enable_charge_pump=0` 才是显式的保护-only 过渡模式（关输出 + 写保护，不使能电荷泵，不跑 base init）。
- 验证：`test_read_only_zero_write()` 用带 `support_reverse_quick_charge` 的模拟 DT 完整 probe，断言 I2C write 计数 0、GPIO request/direction 计数 0，随后逐个调用全部运行时写 API 均返回 `-EPERM` 且计数不变；read-only remove 也 0 写/0 GPIO。

### S-P0-02（运行时写 API 绕过只读）— 已修复

- 位置：`sc8581_sy6541.c:230-239`（`sc8581_ro_guard`）及所有导出写 API 入口（`mipps_cp_enable_charge`、`set_mode`、`set_fsw`、`set_default_fsw`、`enable_adc`、`enable_qb`、`enable_ovpgate`、`enable_wpcgate`、`set_acdrv_manual`、`enable_busucp`、`set_pmid2outuvp_th`、`set_rcp`、`set_revchg`、`set_adjustable_timeout`、`reprogram_protections`），以及 `mipps_cp.h` 新增紧急接口。
- 修复前：`reprogram_protections` 无只读检查；`enable_busucp`、`set_revchg`、`enable_charge`、`enable_adc` 等只对使能方向检查，关闭方向可在只读模式写入。
- 修复后：上述所有普通写 API 入口统一 `sc8581_ro_guard()`，read_only=1 一律 `-EPERM`（包括关闭方向）；`enable_charge` 内部再加一层只读检查；`reprogram_protections` 同时要求 `write_allowed`（read_only=0 且 enable_charge_pump=1）。新增 `mipps_cp_force_safe_off()`（内部 `sc8581_force_safe_off_locked()`）作为显式紧急关断接口，只有它可以在只读模式执行写入。
- 验证：`test_read_only_zero_write()` 逐个调用并断言 `-EPERM` 与零写入；同一测试末尾显式调用 `mipps_cp_force_safe_off()` 验证紧急路径可用、锁存故障并按需申请/拉低 NLPM（见 R-P1-02）。

### S-P0-03 + S-P1-12（关断/错误路径/watchdog + reverse 关断）— 已修复

- 位置：`sc8581_sy6541.c:882-938`（`disable_outputs_locked` 重试+多点 readback）、`:955-1008`（safe_off / force_safe_off / fault_shutdown / probe cleanup）、`:1168`（charge 使能检查与 watchdog 布防）、`:1536-1610`（`set_revchg_locked` 关闭分支）、`:2332-2413`（IRQ 故障关断）、`:2420-2460`（watchdog work）、`:2711-2769`（remove/shutdown）。
- 修复前：`disable_outputs` 只查 bit7；remove/shutdown 忽略返回值且 remove 不拉低 NLPM；probe 在 `setup_nlpm` 后失败不回收；set_revchg(false) 不走完整安全关断；全文件无 watchdog 处理。
- 修复后：`disable_outputs_locked()` 对 REG_CTRL1 bit7:3 (0xf8) 全部清零，最多 5 轮重试（读/写失败均重试），每次写后做两次连续 readback；失败置 `fault_latched`。`set_revchg(false)` 统一调用它并做 readback，再重编程 mode 1；`enable_charge(true)` 要求 `prot_ok && !fault_latched`，watchdog 超时/IRQ 严重故障/禁用失败都会置故障并拒绝后续使能。**`remove` 与 `shutdown` 只有在 `read_only_mode=0` 时才执行 safe_off（输出+ADC）并拉低 NLPM**；默认 `read_only_mode=1` 下二者按只读设计返回，不写 I2C、不碰 NLPM。probe 拉高 NLPM 后的所有错误标签（检测/保护/IRQ/注册冲突）都会 safe_off + NLPM 低。watchdog delayed work 在充电中检测 REG_CTRL1 bit7 意外清除或连续 I2C 读失败并执行故障关断。
- 验证：`test_read_only_0_safe_off_and_watchdog()` 覆盖初始保护编程、`set_revchg(false)` 清 bit7:3、写/读 I2C 瞬时错误重试、readback 后 bit7:3 为 0、watchdog 超时后故障锁存/NLPM 低/后续 enable 返回 -EIO；`test_probe_error_pulls_nlpm_low()`、`test_remove_pulls_nlpm_low()`、`test_shutdown_pulls_nlpm_low()`、`test_disable_failure_latches_and_blocks()`、`test_irq_fault_shuts_down()` 分别覆盖其异常路径。

### R-P1-02（复审跟进：只读下 `force_safe_off()` 无法拉低 NLPM）— 已修复

- 位置：`mipps/src/sc8581_sy6541.c:442-460`（`sc8581_nlpm_ensure_requested`）、`:973-982`（`sc8581_force_safe_off_locked`）、`:2261-2269`（导出接口）。
- 修复前：默认 `read_only_mode=1` 的 probe 按严格只读要求不请求 NLPM GPIO；`sc8581_nlpm_drive()` 又只在 `nlpm_requested=true` 时驱动电平。因此 `mipps_cp_force_safe_off()` 在只读模式下只能清 I2C 输出，无法真正拉低 NLPM，与其注释/验收口径不一致。
- 修复后：新增 `sc8581_nlpm_ensure_requested()`；只有显式紧急路径 `sc8581_force_safe_off_locked()` 在 `nlpm_requested=false` 时按需用 devm 申请 `cp-nlpm-gpio`，随后由统一 safe-off 拉低；若 GPIO 申请失败，保留 I2C 安全关断并返回该申请错误。普通只读 probe、普通运行时写 API、只读 remove/shutdown 仍不申请/不驱动 GPIO。若 DT 未提供 `cp-nlpm-gpio`（或 `ic_role!=0`），该路径无法拉低引脚，此硬件覆盖缺口明确保留为台架未验证项。
- 验证：`test_read_only_zero_write()` 在只读 probe 后断言 GPIO request/dir 均为 0；调用 `mipps_cp_force_safe_off()` 后断言 GPIO request +1、方向事件为低、`nlpm_high=false`；再次调用不重复申请；随后只读 remove 仍为 0 写/0 GPIO。
- **口径修正**：本报告中“remove/shutdown 执行安全关断”一律特指 `read_only_mode=0`。默认 `read_only_mode=1` 下不写芯片、不拉 NLPM；若该只读模式作为产品默认，芯片保护已由 bootloader/其他阶段预置的前提仍需系统级确认。

## 5. §3.4 头文件/API 清理

- 删除了 `mitee/include_compat/linux/gunyah/{gh_common,gh_msgq,gh_rm_drv}.h` 与 `mitee/include_compat/soc/qcom/secure_buffer.h`，以及 `mipps/include_compat/linux/soc/qcom/qti_pmic_glink.h`；`mipps/src/Kbuild` 移除 `-I../include_compat`。
- `scripts/check_module.sh` 使用 6.18 的 `common`、`kernel_aarch64_headers_unpacked` 与 `soc-repo` 真实头文件，并以 `-isystem` 引入内核头（只对自有源码报 warning）；第五轮 stub/target 配置日志均为 **0 warning**。
- **口径修正**：默认编译**没有**启用 `CONFIG_GH_MSGQ`、`CONFIG_GH_RM_DRV`、`CONFIG_QTI_PMIC_GLINK`，因此 `gh_msgq_*`、`gh_rm_*`、`ghd_rm_*`、`pmic_glink_*` 在头文件中展开为 `static inline` stub；这类编译只证明源码与真实头文件的声明语法兼容，不能证明这些 API 会从目标内核模块链接成功。目标配置宏下的编译单列在 6.1.1，目标符号缺口见 6.5。

## 6. 验证命令与结果

### 6.1 模块编译：stub 配置（真实 6.18 头）

```bash
cd /home/kokomi/projects/k90kernel/re_drivers
OBJ_DIR=/tmp/k90_round5/obj_mitee_stub LOG_FILE=/tmp/k90_round5/check_mitee_stub.log \
  bash scripts/check_module.sh mitee
OBJ_DIR=/tmp/k90_round5/obj_mipps_stub LOG_FILE=/tmp/k90_round5/check_mipps_stub.log \
  bash scripts/check_module.sh mipps
```

结果为 `ALL OK (mitee)`、`ALL OK (mipps)`，7 个 MiTEE 与 4 个 MiPPS 源文件全部通过，warning 计数 0。
日志：`/tmp/k90_round5/check_mitee_stub.log`、`/tmp/k90_round5/check_mipps_stub.log`。
该配置没有启用 `CONFIG_GH_MSGQ`、`CONFIG_GH_RM_DRV`、`CONFIG_QTI_PMIC_GLINK`，因此 `gh_msgq_*`/`gh_rm_*`/`ghd_rm_*`/`pmic_glink_*` 在头文件中展开为 `static inline` stub；**这只是 stub 配置下的源码编译，不能当作目标 API 链接或符号闭包通过。**

### 6.1.1 目标头文件配置编译（只编译，不链接）

为暴露真实声明，在不修改内核树、不做 Bazel/Kbuild 的前提下，额外用目标配置宏重新编译：

```bash
cd /home/kokomi/projects/k90kernel/re_drivers
EXTRA_CFLAGS='-DCONFIG_GH_MSGQ=1 -DCONFIG_GH_RM_DRV=1 -DCONFIG_QTI_PMIC_GLINK=1' \
  OBJ_DIR=/tmp/k90_round5/obj_mitee_target \
  LOG_FILE=/tmp/k90_round5/check_mitee_target.log \
  bash scripts/check_module.sh mitee
EXTRA_CFLAGS='-DCONFIG_GH_MSGQ=1 -DCONFIG_GH_RM_DRV=1 -DCONFIG_QTI_PMIC_GLINK=1' \
  OBJ_DIR=/tmp/k90_round5/obj_mipps_target \
  LOG_FILE=/tmp/k90_round5/check_mipps_target.log \
  bash scripts/check_module.sh mipps
```

结果仍为 `ALL OK (mitee)`、`ALL OK (mipps)`，warning 计数 0；对象目录为 `/tmp/k90_round5/obj_mitee_target/`、`/tmp/k90_round5/obj_mipps_target/`。该结果只证明目标宏下的**源码编译/对象生成**成功，不是 Kbuild 构建、没有链接 `.ko`；未解析符号见 6.5。

### 6.2 宿主态 MiTEE / MiPPS 单测 + SC8581 I2C SiL

```bash
cd /home/kokomi/projects/k90kernel/re_drivers
UT_OUT=/tmp/k90_round5/ut UT_LOG=/tmp/k90_round5/ut.log bash tests/ut/run_ut.sh
ASAN=1 UT_OUT=/tmp/k90_round5/ut_asan UT_LOG=/tmp/k90_round5/ut_asan.log bash tests/ut/run_ut.sh
```

`/tmp/k90_round5/ut.log`（普通构建，gcc 14，测试翻译单元以 `-Werror` 编译）：
```text
=== test_sc8581
sc8581_sil: 127 checks, 0 failures
PASS (test_sc8581)
=== test_mitee_core
mitee_core: 2412 checks, 0 failures
PASS (test_mitee_core)
=== test_mitee_ipc
mitee_ipc: 286 checks, 0 failures
PASS (test_mitee_ipc)
=== test_mitee_supp
mitee_supp: 25 checks, 0 failures
PASS (test_mitee_supp)
=== test_mitee_shm_rm
mitee_shm_rm: 21 checks, 0 failures
PASS (test_mitee_shm_rm)
=== test_mitee_shm_id
mitee_shm_id: 1002 checks, 0 failures
PASS (test_mitee_shm_id)
=== test_mipps_pd
mipps_pd: 50 checks, 0 failures
PASS (test_mipps_pd)
=== test_mipps_glink
mipps_glink: 66 checks, 0 failures
PASS (test_mipps_glink)
=== test_mitee_tui
mitee_tui: 6 checks, 0 failures
PASS (test_mitee_tui)
ALL UT PASS
```

`/tmp/k90_round5/ut_asan.log`：
```text
=== test_sc8581
sc8581_sil: 127 checks, 0 failures
PASS (test_sc8581)
=== test_mitee_core
mitee_core: 2412 checks, 0 failures
PASS (test_mitee_core)
=== test_mitee_ipc
mitee_ipc: 286 checks, 0 failures
PASS (test_mitee_ipc)
=== test_mitee_supp
mitee_supp: 25 checks, 0 failures
PASS (test_mitee_supp)
=== test_mitee_shm_rm
mitee_shm_rm: 21 checks, 0 failures
PASS (test_mitee_shm_rm)
=== test_mitee_shm_id
mitee_shm_id: 1002 checks, 0 failures
PASS (test_mitee_shm_id)
=== test_mipps_pd
mipps_pd: 50 checks, 0 failures
PASS (test_mipps_pd)
=== test_mipps_glink
mipps_glink: 66 checks, 0 failures
PASS (test_mipps_glink)
=== test_mitee_tui
mitee_tui: 6 checks, 0 failures
PASS (test_mitee_tui)
ALL UT PASS
```

测试实现要点：`tests/ut/test_sc8581.c` 直接 `#include` 真实 `sc8581_sy6541.c`，通过 I2C 寄存器 bank、GPIO/NLPM 事件记录、DT 属性表和可注入 I2C 错误模拟完整 probe/运行时 API；`test_mitee_core.c` 与 `test_mitee_ipc.c` 分别直接 `#include` 真实 `mitee_core.c` 与 `mitee_ipc.c`，mock 函数调用序列与 SCM/Gunyah/msgq 行为；其余测试分别直接 `#include` 对应的 supp/shm_rm/mipps_glink/mipps_pd/mitee_tui 源文件。前几轮新增：R-P0-01/R-P0-02 的用户态 SHM 生命周期测试、R-P1-01 的 reclaim/SCM 失败与 up/handshake 重试测试、R-P1-02 的只读紧急关断 GPIO 断言。第三轮新增：A1 的 supp 并发/超时与迟到唤醒（`test_mitee_supp.c`，25 checks）、SHM free 的 cmd5 通知（`test_mitee_shm_rm.c`，21 checks）、SHM id/refcount 并发压力（`test_mitee_shm_id.c`，1002 checks，200 轮竞争）、PD 生命周期（`test_mipps_pd.c`；第三轮 34 checks，第四轮追加 R-P1-05 回归后为 50 checks）、Glink 响应校验/回调注销/remove 生命周期（`test_mipps_glink.c`，66 checks），以及 core/ipc/sc8581 中的 M-P1-01/02/05/06/07 与 S-P1-01 用例；A2 的 TUI 禁用与 0x5a/secmem 不支持返回由 `test_mitee_tui.c`（6 checks）和 `test_rpc_unsupported_families` 覆盖。第四轮新增：`test_mitee_ipc` 的 R-P1-04 回归（late RUNNING fail-closed、state 1/2 注入 RUNNING、msg_id 2 缺队列拒绝、正常 msg_id 0/1/2、probe 顺序/早到 RUNNING），使 `test_mitee_ipc` 从 232 增至 274 checks；`test_mipps_pd` 的 R-P1-05 回归（remove sysfs_exit 锁序、重复 probe 清理锁序），使 `test_mipps_pd` 从 34 增至 50 checks；`test_mitee_core` 新增 `test_do_call_requires_ipc_ready`（IPC 未 ready 时拒绝调用），使 core 从 2409 增至 2412 checks。第五轮新增：`test_up_retries_failed_reclaim_handles`（R-P1-06）覆盖 down 时 queue/static reclaim 都失败、handle 保留且 state=0 后，READY 再次回收两个 handle、重新共享静态区并进入 state 1，使 `test_mitee_ipc` 从 274 增至 286 checks。9 个测试合计 **3995 checks，0 failures**。

补充：以 `ASAN_OPTIONS=detect_leaks=1` 分跑 `test_mitee_core`（2412 checks，0 failures）与 `test_mitee_ipc`（286 checks，0 failures），均无泄漏报告（`/tmp/k90_round5/ut_asan_leak.log`）。本轮未覆盖 `re_drivers/logs/ut.log` 等既有日志。

### 6.3 MiTEE UAPI ABI

```bash
cd /home/kokomi/projects/k90kernel
{
  echo '=== generate check_mitee_abi.c'
  python3 test_env/re_sil/mitee_mock/verify_mitee_uapi.py \
    --spec re_drivers/tests/mitee_uapi_spec.json \
    --out /tmp/k90_round5/check_mitee_abi.c
  echo GEN_RC=$?
  echo '=== compile'
  /home/kokomi/kernel_work/android17-6.18/prebuilts/clang/host/linux-x86/clang-r596125/bin/clang \
    -std=c11 -Wall -Wextra -Werror -I re_drivers/tests \
    -c /tmp/k90_round5/check_mitee_abi.c -o /tmp/k90_round5/check_mitee_abi.o
  echo COMPILE_RC=$?
  echo 'PASS (mitee_uapi_abi)'
} > /tmp/k90_round5/check_mitee_abi.log 2>&1
```

`/tmp/k90_round5/check_mitee_abi.log`：
```text
=== generate check_mitee_abi.c
Generated ABI static-assert checker -> /tmp/k90_round5/check_mitee_abi.c
GEN_RC=0
=== compile with clang 22.0.2 (-std=c11 -Wall -Wextra -Werror)
COMPILE_RC=0
PASS (mitee_uapi_abi)
```

### 6.4 SC8581 golden trace（显式 read_only_mode=0 保护路径）

```bash
cd /home/kokomi/projects/k90kernel
{
  echo '=== golden SC8581 protect-only trace'
  python3 test_env/re_sil/i2c_mock/verify_i2c_trace.py \
    --spec re_drivers/tests/sc8581_golden_spec.json \
    --trace re_drivers/tests/sc8581_sim_trace.txt
  echo TRACE_RC=$?
} > /tmp/k90_round5/check_sc8581_i2c_sil.log 2>&1
```

`/tmp/k90_round5/check_sc8581_i2c_sil.log`：
```text
=== golden SC8581 protect-only trace
Parsed 50 I2C events against SC8581 (device_id=0x81, vendor=SC8581)
VERDICT: PASS
TRACE_RC=0
```

说明：`tests/sc8581_sim_trace.txt` 是合成数据（非真机/逻辑分析仪捕获），现在明确对应 `read_only_mode=0, enable_charge_pump=0` 的 protect-only 路径；默认 `read_only_mode=1` 的零写入路径由 `test_sc8581` 直接断言。该 trace 的 15 项写序列与安全不变量（未置位 CHG_EN）通过校验。

### 6.5 对象级符号核对（stub 配置与目标配置分开）

使用预置 clang 22.0.2 的 `llvm-nm` 对第五轮重新编译的中间对象逐个模块核对，并与 k90/common 两个 6.18 `Module.symvers` 的并集（10597 个符号）比较。以下 `external`/缺失计数排除了模块自带的 `__this_module`；`undefined` 为 `llvm-nm -u` 去重后的原始计数（包含 `__this_module`）。

**stub 配置**（`/tmp/k90_round5/symbol_check_stub.log`）：
```text
Symvers symbols: 10597
=== mitee objects=7 undefined=118 external=90
not-in-symvers: 
=== mipps_pd objects=3 undefined=64 external=41
not-in-symvers: 
=== sc8581 objects=1 undefined=49 external=48
not-in-symvers: 
```
该结果中没有 `gh_msgq_*`、`gh_rm_*`、`ghd_rm_*`、`pmic_glink_*` 未定义符号，原因是默认编译未启用对应 CONFIG，头文件把它们定义成了 `static inline` stub。**因此该“0 未解析”不能写成真实 API 的符号闭包已通过。**

**目标头文件配置**（`-DCONFIG_GH_MSGQ=1 -DCONFIG_GH_RM_DRV=1 -DCONFIG_QTI_PMIC_GLINK=1`，`/tmp/k90_round5/symbol_check_target.log`）：
```text
Symvers symbols: 10597
=== mitee objects=7 undefined=141 external=113
not-in-symvers: ghd_rm_get_vmid ghd_rm_mem_reclaim ghd_rm_mem_share gh_msgq_recv gh_msgq_register gh_msgq_send gh_msgq_unregister gh_rm_register_notifier gh_rm_unregister_notifier gh_rm_vm_get_status qcom_scm_assign_mem
=== mipps_pd objects=3 undefined=70 external=47
not-in-symvers: pmic_glink_register_client pmic_glink_unregister_client pmic_glink_write
=== sc8581 objects=1 undefined=49 external=48
not-in-symvers: 
```

目标配置编译会暴露真实未定义符号：MiTEE 仍有 `gh_msgq_*`、`gh_rm_*`、`ghd_rm_*`、`qcom_scm_assign_mem` 等 11 个符号不在提供的两个 `Module.symvers` 中；MiPPS 仍有 3 个 `pmic_glink_*` 符号不在其中。它们可能由目标内核/其它模块提供，但本轮未链接 `.ko`、未在目标配置下做 Kbuild/modpost，**无法验证目标内核配置下的符号解析与链接**；该缺口继续归入 I-04/未验证，不能以 stub 的 0 未解析替代。sc8581 对象未发现新的 symvers 缺口。

### 6.6 第三轮 A1/A2 逐项状态、证据与边界（第四轮更新；第五轮补修复验）

#### 6.6.1 A1 MiTEE（7 项）

- **R-P1-03（up 事件队列清理失败后仍共享静态区）— 已修复/已验证**：`mitee_ipc.c` 的 up 路径在队列 reclaim/SCM 恢复失败时不再提前返回，继续执行静态区 cleanup/share 与状态迁移，失败保留记录/重试状态。证据：`test_up_queue_failure_still_shares_static`。
- **M-P1-01（SMC data 分块长度/flags）— 已修复/已验证**：首块长度字段为总长度、flags 为 `1<<42`；后续块为本块长度、flags 为 `3<<40`；空数据与 25 字节分块均有断言。证据：`test_smc_data_chunk_lengths`。
- **M-P1-02（轮询/应答超时与迟到回复）— 已修复/已验证（驱动侧有界性，口径已修正）**：保留并完善空闲时丢弃迟到回复的 `active_gen`、队列响应 `task_id` 过滤；新增 `caller_len` 上限防止固件返回 RPC 参数放大导致越界、`task_id` 在 `call_lock` 内分配并跳过 0。`mitee_core.c:926/947/963-967` 的 30 秒 deadline **只约束轮询循环的检查点**，不是整次调用硬上限：每次 `mitee_ipc_round_trip()` 仍有自身 10 秒等待，RPC cmd5 的 `msleep_interruptible()` 不受该 deadline 约束。证据：`test_round_trip_late_reply`、`test_do_call_task_id_filter`、`test_do_call_wall_clock_deadline`、`test_do_call_rejects_oversized_final_response`。**边界**：线协议没有 generation 字段，无法在协议层证明某个回复属于某一次超时重试；驱动以每次调用的 task_id、轮询 deadline、空闲丢弃和 buffer 上限缓解，未宣称协议级幂等或整次调用硬超时。
- **M-P1-04（supp 并发/超时）— 已修复/已验证**：明确单 outstanding，pending/current 任一占用返回 `-EBUSY`；等待改为 `wait_for_completion_interruptible_timeout()` 10 s，超时返回 `-ETIMEDOUT` 且传播信号；release/超时唤醒接收等待；request 自带 params 副本；用 `completed/abandoned` 管理迟到 send/release 的生命周期。修复了内核 `current` 宏与局部变量同名的问题。证据：`test_mitee_supp.c`（25 checks，覆盖成功、单 outstanding、超时、信号、release 唤醒、超时后迟到 send、无 ctx）。**边界**：未实现多 outstanding；真实固件超时/并发时序未上机验证。
- **M-P1-05 / R-P1-04（VM 状态查询与握手门禁）— 第四轮已修复/已验证，第五轮复验**：probe 读取并校验 `peer-name`、解析 host/peer VMID；`mitee_ipc.c:992-1019` 先注册 msgq、启动接收线程，再注册 RM notifier 并调用 `gh_rm_vm_get_status()`，错误清理路径在 `:1027-1037` 先停接收线程。READY/RUNNING 都只经 `mitee_ipc_vm_up_locked()`（`:584-620`）共享静态区并进入 state 1；state≥1 时直接返回，**state 0 即使仍保留 `static_handle` 也会先重试 stale queue/static cleanup（R-P1-06）**；**RUNNING 不再映射到 state 3**。`vm_state=3` 只能由接收线程在 state 2、`static_handle` 和 `msgq_handle_id` 均非 0、且收到合法 `msg_id=2` 时设置（`:446-456`）；`mitee_ipc_ready()`（`:711-718`）同时要求 present、state 3 和两个 handle。晚加载 RUNNING 没有完整握手时保持 ready=false，`mitee_do_call_with_arg()` 返回 `-EAGAIN`。证据：`test_probe_late_running_vm`（已改为断言 state=1、msgq_handle_id=0、ready=false）、`test_notify_running_does_not_complete_handshake`、`test_handshake_msg2_requires_queue_handle`、`test_handshake_normal_msg0_msg1_msg2`、`test_probe_receiver_ready_before_rm_events`、`test_probe_late_ready_vm`、`test_probe_notifier_register_fails`、`test_probe_peer_name_required`、`test_notify_duplicate_ready_no_reset`、`test_notify_share_failure_keeps_state`、`test_notify_down_clears_channels`，以及 R-P1-06 的 `test_up_retries_failed_reclaim_handles`（`:548`）；上述 R-P1-04 测试函数位于 `tests/ut/test_mitee_ipc.c:744/886/938/975/1022`，并通过 `mock_mitee_ipc.c` 的 msgq/kthread/notifier 顺序计数验证 probe 顺序。**边界**：状态查询是尽力而为的补充，不替代 notifier；晚 RUNNING 时**不重放握手**、不伪造队列 handle，选择 fail-closed（保持 state 1/ready=false）；Gunyah RM 真实时序和固件是否会在晚共享后重新发送 msg_id 0/1/2 未上机验证。
- **M-P1-06（reclaim 前 RPC cmd5 通知）— 已修复/已验证**：正常 SHM free 路径在 `ghd_rm_mem_reclaim()` 前调用 `mitee_shm_rm_notify_free()`，发送 cmd=5、num_params=1、attr=5、c=handle；supp ctx 缺失、无 handle 或 IPC 未 ready 时跳过，通知失败只记录且仍继续 reclaim；错误清理路径不发 cmd5。证据：`test_mitee_shm_rm.c`（21 checks）与 core 的 `test_shm_free_sends_cmd5_before_unregister`。**边界**：固件是否按 cmd5 完成权限回收未真机验证。
- **M-P1-07（SHM id/refcount 并发窗口）— 已修复/已验证（补压力测试）**：代码已具备 free 前移除 idr、`refcount_inc_not_zero()` 与释放前检查；新增 `test_mitee_shm_id.c`，用真实 pthread mutex/rwsem/原子 refcount 做 200 轮 get_from_id 与最后 put 竞争（1002 checks）。**边界**：验证的是宿主态锁/引用协议，不能替代设备上的调度压力。

#### 6.6.2 A1 MiPPS / SC8581（5 项）

- **S-P1-01（base_init 失败状态、prot_ok 生命周期）— 已修复/已验证**：`sc8581_base_init_locked()` 改为 `int` fail-fast，任一关键步骤失败设置 `base_init_ok=false`；probe 在启用 charge pump 时若 base_init 失败直接失败且不发布 `g_cp`；新增统一输出使能门，charge/QB/WPCGATE/ACDRV/OVPGATE/reverse charging 均要求 `read_only=false`、写允许、`!fault_latched`、`prot_ok`、`base_init_ok`；disable 不受该门限制。I2C mock 增加指定寄存器读写失败注入。证据：`test_base_init_failure_blocks_probe`、`test_output_enable_gates` 及既有 `test_sc8581`（127 checks）。**边界**：真实 PMIC 瞬态错误与硬件状态未验证；fail-fast 会使部分以前只告警的路径转为 probe/使能失败。
- **S-P1-07（Glink 响应校验）— 已修复/已验证**：只接受 type=1、len=280 的响应，严格匹配 owner/opcode/prop/seq 后才 complete；错误响应同样校验 seq；malformed、字段不匹配或迟到响应不 complete；只有 READ 且 retcode=0 才拷贝 `rx_data`。证据：`test_response_validation`（`test_mipps_glink.c`）。**边界**：校验基于离线协议规格与 mock，真实 PMIC GLINK 的分片/异常帧未上机。
- **S-P1-08（ops 回调 UAF 与 sync_work 竞态）— 已修复/已验证**：main/QBG 各一个 ops slot，回调路径使用 `refcount_t` + completion，`unregister_ops` 等待正在执行的回调；`sync_work` 增加 state/gen 校验；`removing` 与 `state_lock` 处理移除/状态回调竞态。证据：`test_unregister_waits_for_callback`、`test_sync_work_generation`。**边界**：`unregister_ops` 会等待回调完成，若回调阻塞则注销也阻塞，未加超时；真实固件回调耗时未验证。
- **S-P1-09（Glink remove 生命周期与 QBG 路由）— 已修复/已验证**：新增 `mipps_glink_life_lock` rwsem 保护驱动就绪/状态/注册/xfer/remove；remove 持写锁等待在途 xfer 与异步消息回调，投递 down，取消 work，注销 main 与 QBG 客户端并清空全局；PMIC 异步消息回调通过 `mipps_glink_msg_cb()` 在生命周期读锁内重新检查已发布 transport；新增 QBG ops 注册/注销，owner `0x8009` 通知路由到 QBG slot，QBG 请求仍按原厂走 client_main；probe 的初始 state 快照受 state_cb 竞态保护、DOWN 优先级最高。证据：`test_notify_and_ops_unregister`、`test_remove_delivers_down`、`test_remove_waits_for_xfer`、`test_remove_waits_for_msg_callback`、`test_probe_state_callback_wins`。**边界**：不改变 pmic_glink 上游客户端查找语义；离线的 remove/callback 竞态覆盖不等于真实固件并发验证。
- **S-P1-10 / R-P1-05（PD API 空指针/生命周期与 sysfs 锁序）— 第四轮已修复/已验证，第五轮复验**：新增 `mipps_pd_life_lock`；导出 API 入口在 NULL/remove 后返回 `-ENODEV`，getter 在锁内读取，`get_pd_type` 先校验指针；probe 仅在 sysfs 成功后发布 `mipps_pd_dev`。`mipps_pd_remove()`（`mipps_pd_core.c:838-855`）改为先在**不持写锁**时调用 `mipps_pd_sysfs_exit()`（`:851`），再 `down_write()`（`:852`）等待在途导出 API、注销 Glink ops 并清全局；probe 重复实例路径（`:821-833`）在释放写锁后才执行 sysfs 清理（`:827`），避免同类 ABBA。证据：`test_mipps_pd.c` 中的 `test_pd_api_without_device`、`test_pd_probe_remove_lifecycle`、`test_pd_remove_waits_for_api`、`test_pd_sysfs_failure_not_published`，以及新增 `test_pd_remove_sysfs_callback_lock_order`（模拟 sysfs 回调已持有 active 引用后等待读锁，并在 sysfs_exit 入口检查写锁）与 `test_pd_duplicate_probe_sysfs_cleanup_lock_order`；新测试函数位于 `tests/ut/test_mipps_pd.c:263/302`，sysfs_exit 模拟桩位于 `:75-100`；该测试文件现为 50 checks。**边界**：PD 协议/真实固件状态未上机；`sysfs_exit` 在无写锁时仍可能等待在途回调完成，真实 kernfs/设备热插拔时序未上机。

#### 6.6.3 A2 安全降级（2 项，完整功能 BLOCKED）

- **M-P1-03 TUI — 安全降级 PASS，完整功能 BLOCKED**：`mitee_tui_init()` 直接返回 `-EOPNOTSUPP`，不创建 `/dev/mitee-tui*`，不调用 SMC notify connect/signal；`mitee_tui_exit()`/`mitee_tui_respond()` 在未启用状态下安全。核心 RPC 0x5a 统一由 `mitee_handle_rpc_0x5a()` 返回 `0xffff000a`，参数不做修改并限频告警。证据：`test_mitee_tui.c`（6 checks）、`test_rpc_unsupported_families`。**未实现（BLOCKED）**：`params[2].c` 的 tee_shm 指针/回显 token 语义、0x5a 回调注册和命令状态机离线无法验证，因此完整 TUI 不启用。**影响**：依赖 `/dev/mitee-tui*` 的用户态/HAL 将失去 TUI 功能；这是有意降级，不是静默失败。
- **M-P1-09 secmem — 安全降级 PASS，完整功能 BLOCKED**：RPC cmd6/7 的 type0（supp SHM_ALLOC/SHM_FREE）返回 `0xffff000a` 并限频告警，不再误报 `BAD_PARAMETERS` 或分配 SHM；0x5a 的 secmem（id0=0、id1=0/1）同样返回不支持；未调用 `ghd_rm_mem_lend()`。type1/2 内核 SHM 路径与既有共享池逻辑不受本降级影响。证据：`test_rpc_unsupported_families`、`test_mitee_core` 2412 checks。**未实现（BLOCKED）**：完整 secmem lend/unlend 所需的已验证 handle 生命周期、VM down/unload 清理和 max size 保护未落实，故不启用；依赖 supp SHM/secmem 的固件或用户态功能会得到明确的 NOT_SUPPORTED。

**A1/A2 判定**：A1 中第三轮点名的两个阻断项 **R-P1-04、R-P1-05 已在第四轮修复并有新增离线回归**；第四轮复审发现的 **R-P1-06 已在第五轮补修并有新增离线回归**；A1 其余项沿用第三轮证据，**A1 整体是否清零仍待 Lead 复审**。A2 只完成“显式拒绝 + 不执行危险操作”的安全降级，**不得表述为 TUI/secmem 功能已完成**。A1/A2 的离线 PASS 不替代目标内核链接、真实固件或设备验证；整体验收仍未宣布通过。

### 6.7 补丁重建与正反向校验

**基线来源与限制**：第五轮没有重新取得独立的原始审计快照。B 仍是从旧补丁反推的重建基线；本轮（第五轮）用第四轮源码副本（历史临时目录）反向应用第四轮累计补丁来重建 B（mitee 10 个文件、mipps 7 个文件），再以 B 为 `a/` 生成第五轮累计补丁。B 是重建结果，不是独立原始快照。第三轮曾对 pre-A1 反向应用旧补丁得到 **0 reject、0 fuzz、0 offset**；本轮不声称 B 有第二份独立来源。

第三轮重建细节保留供复核：pre-A1 的 `mitee_ipc_smc_data()` 中旧代码保留 `bool first`、`while (first || off < total)` 与 `if (!total) break`，旧注释为 “First chunk carries the total length (decomp L2781); later chunks use flags (0x3 << 40) (decomp L2801).”，旧 `args[1]` 为 `token | ((u64)total << 48) | (first ? (1ULL << 42) : (3ULL << 40))`；旧补丁涉及的 5 个 `include_compat` 头在 B 中恢复（mitee 4 个、mipps 1 个）。

第五轮用 `diff -ruN` 从 B 到第五轮当前源码生成累计补丁，并覆盖交付路径。校验结果（`/tmp/k90_round5/patch_validation.log`）：

- `mitee_p0_fix.patch`：3027 行，sha256 `c26b91bcf32275a97ac42b786fd487028a1239ab280be9f413c90b41ea638d72`。
- `mipps_p0_fix.patch`：2580 行，sha256 `2c499720fde551b4e5894439d049188500a381b86206badeec6147f645974156`。
- 新补丁在 B 的临时副本上 `patch -p1`：两个补丁均返回 0；随后对 `mitee/`、`mipps/` 执行 `diff -rq` 与当前工作树**无差异**。
- 新补丁对当前源码 `patch -p1 -R --dry-run`（临时副本与 `re_drivers/` 实际树）：两个补丁均返回 0，无 reject/fuzz。
- 第五轮补丁不包含 `tests/`、`scripts/` 的验证设施变更；这些变更保留在工作区。实际使用的 `/tmp` 对象、日志与校验产物路径见 6.8。

### 6.8 第五轮实际执行与临时日志清单

为遵守“本轮不覆盖既有日志”，`scripts/check_module.sh` 增加 `OBJ_DIR`/`LOG_FILE`/`EXTRA_CFLAGS` 覆盖，`tests/ut/run_ut.sh` 增加 `UT_OUT`/`UT_LOG` 覆盖（默认值保持历史布局）。所有第五轮临时产物都定向到 `/tmp/k90_round5/`，没有覆盖 `re_drivers/logs/` 既有日志；实际命令见 6.1、6.1.1、6.2、6.3、6.4、6.7 与第 9 节。结果索引：

| 产物 | 结果 |
|---|---|
| `/tmp/k90_round5/check_mitee_stub.log` / `check_mipps_stub.log` | stub 配置 7/7 + 4/4 编译，ALL OK，0 warning；不能作为真实链接证据 |
| `/tmp/k90_round5/check_mitee_target.log` / `check_mipps_target.log` | 目标配置宏 7/7 + 4/4 编译，ALL OK，0 warning；未链接 |
| `/tmp/k90_round5/obj_mitee_stub/`、`obj_mipps_stub/`、`obj_mitee_target/`、`obj_mipps_target/` | 第五轮对象文件 |
| `/tmp/k90_round5/ut.log` | 9 个测试，3995 checks，0 failures |
| `/tmp/k90_round5/ut_asan.log` | ASAN 9 个测试，3995 checks，0 failures |
| `/tmp/k90_round5/ut_asan_leak.log` | `test_mitee_core`（2412）、`test_mitee_ipc`（286）均 0 failures，无泄漏报告 |
| `/tmp/k90_round5/check_mitee_abi.log` | ABI 生成和 clang 编译均 PASS |
| `/tmp/k90_round5/check_sc8581_i2c_sil.log` | 合成 golden trace VERDICT: PASS（50 个事件） |
| `/tmp/k90_round5/symbol_check_stub.log` | stub 配置符号统计；无 gh/ghd/pmic 未定义符号（static inline stub） |
| `/tmp/k90_round5/symbol_check_target.log` | 目标配置符号统计；MiTEE 11 个、MiPPS 3 个符号不在提供的两个 `Module.symvers` 中 |
| `/tmp/k90_round5/patch_validation.log` | 第五轮补丁正向应用与 `diff -rq` 零差异、反向 dry-run 通过 |
| `/tmp/k90_round5/oldtree/old_test.log` | 对照证据：保留旧 state 0 早退分支时，新回归 286 checks 中 4 failures |

对象级符号核对使用预置 `llvm-nm` 的 `-u` 与 `--defined-only` 输出，`external`/缺失计数排除 `__this_module`；目标配置宏与 stub 配置分别单列，未将两者混为同一“符号闭包通过”。预置 clang 为 `/home/kokomi/kernel_work/android17-6.18/prebuilts/clang/host/linux-x86/clang-r596125/bin/clang`，`llvm-nm` 位于同一目录。

### 6.9 第五轮补修：R-P1-06（state 0 陈旧 handle 的 up 清理回归）

- 根因：`mitee_ipc_vm_up_locked()` 曾在 `vm_state == 0` 且 `static_handle != 0` 时直接 `WRITE_ONCE(vm_state, 1)` 并返回，跳过 stale queue/static cleanup。R-P1-01 的 down 路径在 reclaim 失败时保留两个 handle 并把 state 置 0；下一次 READY/RUNNING 到达时正是“state 0 + 非 0 旧 handle”，旧逻辑因此误判静态区仍然有效，既不回收旧队列/静态 handle，也不重新共享静态区。该缺陷是第四轮复审发现的回归，不影响此前“reclaim 失败保留 handle”的设计，但使恢复路径无法真正完成清理。
- 修复：删除该早退分支。当前 `re_drivers/mitee/src/mitee_ipc.c:584-620` 中，state≥1 仍在 `:592-593` 幂等返回；state 0 则会执行 `:596-611` 的队列/静态区 stale cleanup，成功后再在 `:612-618` 重新共享静态区并置 state 1。队列清理失败仍继续静态区 cleanup/share（R-P1-03 行为不变）。函数头注释同步说明“state 0 重试清理，state≥1 才 no-op”。
- 新回归：`re_drivers/tests/ut/test_mitee_ipc.c:548` 新增 `test_up_retries_failed_reclaim_handles()`，由 `main()` 在 `test_scm_restore_retry_state()` 之后调用（`:1140`）。用例以 `static_handle=0x80`、`msgq_handle_id=0x90`、`vm_state=3` 起步，先让 down 时 queue/static 两次 reclaim 都失败，断言 state=0、两个 handle 保留、reclaim_count=2（队列 0x90 后静态 0x80）、share 未发生；随后解除失败并注入 READY，断言 state=1、新 `static_handle=0x77`、`msgq_handle_id=0`、reclaim_count=4（再次回收 0x90/0x80）、share=1、SCM 调用计数=3、`!mitee_ipc_ready()`。该用例增加 12 checks，`test_mitee_ipc` 由 274 增至 286 checks。
- 旧代码失败证据：在 `/tmp/k90_round5/oldtree` 的旧源树上恢复该早退分支后，用同一新增测试编译运行，结果为 `mitee_ipc: 286 checks, 4 failures`（退出码 1）；失败断言为 “up clears stale handles and shares a fresh static memparcel”“up retried queue and static reclaims”“up shares static memory after cleanup”“up restores queue/static SCM and assigns the new static share”，日志 `/tmp/k90_round5/oldtree/old_test.log`。修复后同一测试与全套测试通过，证明该用例确实锁定 R-P1-06。
- 验证结果：普通 UT **3995 checks，0 failures**（`/tmp/k90_round5/ut.log`，其中 `test_mitee_ipc` 286/0），ASAN 同为 **3995 checks，0 failures**（`/tmp/k90_round5/ut_asan.log`）；`detect_leaks=1` 下 `test_mitee_core` 2412/0、`test_mitee_ipc` 286/0 且无泄漏（`/tmp/k90_round5/ut_asan_leak.log`）。stub/target 编译均 mitee 7/7、mipps 4/4、0 warning；ABI PASS；SC8581 golden trace 50 events PASS；stub 符号无 gh/ghd/pmic 未定义符号，target 仍有 MiTEE 11 个、MiPPS 3 个符号不在两个 `Module.symvers` 中（归 I-04）；第五轮补丁正反向校验通过。复现命令见 6.1–6.8 与第 9 节。
- 边界与结论：R-P1-06 只修复离线可验证的恢复路径回退；**A1 整体是否清零、整体验收是否通过仍待 Lead 复审，本报告不宣布通过或可上机**。A2 仍为 fail-closed/完整功能 BLOCKED；目标内核真实链接与符号闭包（I-04）未验证；未生成/加载 `.ko`，未做真机 I2C/PMIC/TEE/charger/watchdog 验证。

## 7. 逐条验收与清零判定

| 编号 | 状态 | 主要证据 |
|---|---|---|
| M-P0-01 | 已修复/已验证 | static_assert + test_frame_lengths（0x50/0x28） |
| M-P0-02 | 已修复/已验证 | test_memref_abi（池/vmalloc/用户注册/NULL） |
| M-P0-03 | 已修复/已验证 | 100 轮 kernel type1/2 pool alloc/free |
| M-P0-04 | 已修复/已验证 | refcount 归零、idr/kshm/pool 无残留 |
| M-P0-05 | 已修复/已验证 | ctx 关闭后 SHM_FREE、ASAN 无 UAF |
| M-P0-06 | 已修复/已验证 | 跨 ctx id/MEMREF 拒绝、kernel SHM 拒绝 |
| M-P0-07 | 已修复/已验证 | 初始 src=host-only |
| M-P0-08 | 已修复/已验证 | down/remove/probe err 三路径 reclaim+SCM；VMID 失败拒绝；失败后 pending 可重试 |
| M-P0-09 | 已修复/已验证 | down/remove queue reclaim+SCM 顺序；队列 pending 可重试 |
| M-P1-08 | 已修复/已验证 | acl 分配失败/share 失败均 SCM 回滚 |
| R-P0-01 | 已修复/已验证 | fd 关闭后立即释放；ctx 先关后 fd/VMA 仍安全；ASAN 无 UAF |
| R-P0-02 | 已修复/已验证 | ctx 引用计数 + fd 持有初始 SHM 引用；64 次循环不耗尽池；id/pool/链表即时释放 |
| R-P1-01 | 已修复/已验证（第五轮补 R-P1-06 回归） | reclaim/SCM 失败分支、pending 重试、down/up/handshake 重试；state 0 的 up 会重试 stale queue/static cleanup（`test_up_retries_failed_reclaim_handles`） |
| R-P1-02 | 已修复/已验证 | 只读 force_safe_off 按需请求并拉低 NLPM；普通路径 0 GPIO |
| S-P0-01 | 已修复/已验证 | read_only probe 0 写、0 GPIO、读 ID/状态 |
| S-P0-02 | 已修复/已验证 | 普通写 API 全部 -EPERM；force_safe_off 例外 |
| S-P0-03 | 已修复/已验证 | bit7:3 重试/readback、故障锁存、watchdog、probe 兜底；remove/shutdown 仅在 read_only=0 时 safe_off |
| S-P1-12 | 已修复/已验证 | set_revchg(false) 统一安全关断并清 bit7:3 |
| R-P1-03 | 已修复/已验证 | up 队列清理失败仍继续静态区 cleanup/share（`test_up_queue_failure_still_shares_static`） |
| M-P1-01 | 已修复/已验证 | SMC data 分块长度与 flags（`test_smc_data_chunk_lengths`） |
| M-P1-02 | 已修复/已验证（驱动侧） | active_gen/task_id/caller_len；**30 s deadline 仅约束轮询检查点**，单次 round_trip 10 s、cmd5 msleep 不受约束（`test_round_trip_late_reply`、`test_do_call_*`） |
| M-P1-04 | 已修复/已验证 | 单 outstanding、10 s 超时、迟到 send/release 生命周期（`test_mitee_supp`，25 checks） |
| M-P1-05 | 已修复/已验证（含 R-P1-04/R-P1-06） | RUNNING 只准备静态共享/state 1；state 3 仅由 msg_id 0/1/2 与两个 handle 设置；probe 接收在先；晚 RUNNING fail-closed；state 0 的 up 先清理陈旧 handle 再共享（`test_probe_late_running_vm`、`test_notify_running_does_not_complete_handshake`、`test_handshake_*`、`test_probe_receiver_ready_before_rm_events`、`test_up_retries_failed_reclaim_handles`） |
| M-P1-06 | 已修复/已验证 | reclaim 前 cmd5 通知（`test_mitee_shm_rm`、`test_shm_free_sends_cmd5_before_unregister`） |
| M-P1-07 | 已确认/已补并发测试 | 代码已有 free 前移除 idr 与 `refcount_inc_not_zero()`；新增 id/refcount 压力测试（`test_mitee_shm_id`，1002 checks） |
| S-P1-01 | 已修复/已验证 | base_init fail-fast/失败不发布/输出使能门（`test_base_init_failure_blocks_probe`、`test_output_enable_gates`） |
| S-P1-07 | 已修复/已验证 | Glink 响应严格校验（`test_response_validation`） |
| S-P1-08 | 已修复/已验证 | ops 引用计数/unregister 等待/sync_work gen（`test_unregister_waits_for_callback`、`test_sync_work_generation`） |
| S-P1-09 | 已修复/已验证 | Glink remove 等待 xfer/回调、down、QBG 路由（`test_remove_delivers_down`、`test_remove_waits_for_xfer`、`test_remove_waits_for_msg_callback`） |
| S-P1-10 | 已修复/已验证（含 R-P1-05） | remove 先 sysfs 后写锁；probe 重复实例清理不持写锁；锁序回归（`test_pd_remove_sysfs_callback_lock_order`、`test_pd_duplicate_probe_sysfs_cleanup_lock_order`，`test_mipps_pd` 50 checks） |
| R-P1-04 | **已修复/已验证（第三轮阻断）** | M-P1-05 的 RUNNING 伪造握手已关闭；`mitee_ipc_vm_up_locked` 不再写 3；ready 要求两个 handle；5 项新回归（见 6.6.1） |
| R-P1-05 | **已修复/已验证（第三轮阻断）** | S-P1-10 的 remove/sysfs ABBA 已关闭；sysfs 回调 active 引用+读锁模拟测试与重复 probe 清理测试（见 6.6.2） |
| R-P1-06 | **已修复/离线验证（第四轮复审发现，等待 Lead 复审）** | state 0 且保留 stale handles 时 up 不再早退；down reclaim 失败后 READY 重试 queue/static cleanup、重新共享静态区并置 state 1；`test_up_retries_failed_reclaim_handles`（新测试 12 checks；旧代码 4 failures，见 6.9） |
| M-P1-03 | **安全降级/完整功能 BLOCKED** | TUI 禁用，0x5a 返回 `0xffff000a`（`test_mitee_tui`、`test_rpc_unsupported_families`）；完整 TUI 未实现 |
| M-P1-09 | **安全降级/完整功能 BLOCKED** | supp SHM type0 与 0x5a secmem 返回不支持，不分配/不 lend（`test_rpc_unsupported_families`）；完整 secmem 未实现 |

**定向修复判定：此前已接受的前两轮 18 项保持不变；第三轮复审的两个阻断项 R-P1-04、R-P1-05 已在第四轮修复，第四轮复审的 R-P1-06 已在第五轮补修，三者均有新增离线回归；A1 其余项沿用第三轮离线证据，A1 整体清零仍待 Lead 复审。A2 两项仅完成安全降级，完整功能 BLOCKED。** 本报告不将 stub/target 头文件编译等同于目标内核链接，不将离线 PASS 等同于复审通过，也不将逐文件编译等同于 `.ko` 可加载或真机可用。

## 8. 仍残留/阻塞的后续项（不属于已通过的 A1 范围）

### 8.1 A2 完整功能（明确 BLOCKED）

- **M-P1-03 完整 TUI**：本轮仅做安全降级，`mitee_tui_init()` 返回 `-EOPNOTSUPP`、不创建 `/dev/mitee-tui*`、不调用 SMC connect/signal；核心 0x5a 统一返回 `0xffff000a`。完整 TUI 仍需 `params[2].c` 的 tee_shm 指针/回显 token 语义、0x5a 回调注册与命令状态机的固件证据，离线无法验证，故未实现。依赖 TUI 节点的用户态/HAL 功能缺失。
- **M-P1-09 完整 secmem**：本轮仅对 cmd6/7 type0 与 0x5a secmem 返回 `0xffff000a`，不分配 supp SHM、不调用 `ghd_rm_mem_lend()`。完整 secmem 仍需已验证的 handle 生命周期、VM down/unload 清理与 max size 保护，故未启用。依赖 supp SHM/secmem 的固件或用户态功能会得到明确 NOT_SUPPORTED，而不是被误认为成功。
- A2 的安全降级只保证“不执行未验证的危险内存/设备操作”，不能表述为 TUI/secmem 功能已完成；恢复完整功能前必须先补齐协议证据并在真机验证。

### 8.2 MiTEE 仍保留的边界/后续项

- M-P1-02 已做驱动侧 `active_gen`、task_id 过滤与 caller buffer 上限；30 秒 deadline **仅约束轮询检查点**，每次 `mitee_ipc_round_trip()` 仍有 10 秒等待，RPC cmd5 的 `msleep_interruptible()` 不受该 deadline 约束。协议没有 generation 字段，无法在协议层证明“超时后新请求绝不接收旧请求回复”；驱动侧缓解不等于协议级幂等或整次调用硬上限。
- M-P1-04 明确限制为单 outstanding；多 outstanding、固件并发时序与超时后的设备侧行为未验证。
- M-P1-05/R-P1-04：`gh_rm_vm_get_status()` 是尽力而为补充；晚 RUNNING 只共享静态区并进入 state 1，不重放 msg_id 0/1/2、不伪造队列 handle，IPC 保持 fail-closed；Gunyah RM 真实时序和固件是否重新发起握手未验证。
- R-P1-06（第五轮修复）：down reclaim 失败保留 stale handles 后，up 已改为在 state 0 先重试 queue/static cleanup 再重新共享静态区，避免跳过清理；该恢复路径由 `test_up_retries_failed_reclaim_handles` 锁定。A1 整体清零仍待 Lead 复审，不能由此推导为整体通过。
- M-P1-07 只增加宿主态并发压力测试；真机调度/内存压力下的行为未验证。
- M-P2 项目前不阻断：memlog owner/多读、SHM RM 并发重试、RPC 命令覆盖、memref attr 高位保留等仍保留为后续项。

### 8.3 MiPPS / SC8581 仍保留的边界/后续项

- 两轮复审提出的 R-P0-01/R-P0-02/R-P1-01/R-P1-02 与第三轮 A1 的 S-P1-01、S-P1-07/08/09/10 已在本版关闭，不在残留清单中；其中 S-P1-10 的 R-P1-05 阻断项在第四轮修复，第五轮复验。
- S-P1-02（read_only 下 ADC 使能）：未改，read_only 下 `enable_adc` 仍返回 `-EPERM`。
- S-P1-03（max_ibat 硬件限流）、S-P1-04（fault notifier 外部队列/消费者）：本轮增加驱动内 IRQ/watchdog 自动安全关断，但没有新增外部 notifier 消费者或初始故障状态轮询。
- S-P1-05（`read_only_mode`/`enable_charge_pump` 在两个模块重复定义）、S-P1-06（MCA/stock sysfs 集成）、S-P1-11（PD 协议只读语义）：未改，仍按审计报告保留。
- S-P1-01 改为 fail-fast 后，此前仅告警的瞬态 I2C/初始化失败会更早阻断 probe 或输出使能；真实 PMIC 行为未验证。
- S-P1-08/09/10 的回调/注销/remove 释放用生命周期锁与引用计数处理，但 `unregister_ops`/remove 在极端情况下会等待回调或调用方结束，未做真机并发/耗时验证。
- S-P2 项目前不阻断：sysfs 值域、current_pr、SY6541、dead code、suspend API、shutdown 清理等仍保留。

### 8.4 审计 §3.6 集成阻塞（I-01..I-05）

- 5 项均未改动：stock batterysecret 节点、xm_power class 归属、0x800a Glink 客户端冲突、MCA 消费者/符号闭包、新模块加入 modules.load 与真实构建/签名。
- 本轮未改 `xm_power` 架构，也未改 `modules.load`、DTB、内核树或镜像；因此“可加载/可上机”结论仍需后续真实构建与台架验证。
- 目标配置对象核对发现 `gh_msgq_*`、`gh_rm_*`、`ghd_rm_*`、`qcom_scm_assign_mem`、`pmic_glink_*` 等未定义符号不在提供的两个 6.18 `Module.symvers` 中；真实目标内核链接/符号闭包仍属于 I-04/未验证，不能用 stub 配置的 0 未解析替代。

### 8.5 运行时未验证项

- 未链接 `.ko`、未 modpost/签名/vermagic/CFI 检查、未加载；逐文件 clang 编译（包括目标配置宏编译）成功不等于模块可加载或目标符号已解析。
- Gunyah memparcel/SCM 的 RX/TX 行为、MiTEE 固件握手、TEE 会话/Invoke、RPC SHM、TUI、Keymint/指纹均未在真机验证；TUI/secmem 当前仍为安全降级状态。
- SC8581 的真实 I2C 时序、PMIC 状态、硬件 watchdog 行为、NLPM 极性/时序、OVP/OCP/TSHUT 物理保护、IRQ 触发与 `mipps_cp_force_safe_off` 的 HAL 消费者均未在真机验证。
- 默认 `read_only_mode=1` 下芯片 OVP/OCP/TSHUT 等保护是否已由 bootloader/其他阶段预置、以及 `mipps_cp_force_safe_off` 的调用方能否在紧急场景下及时调用，均未在整机系统级验证；若 DT 未提供 `cp-nlpm-gpio`，只读紧急路径无法拉低 NLPM。
- 本轮宿主态测试只验证源码级逻辑、寄存器序列、GPIO/I2C 计数和调用顺序，不能替代台架/限流电源与串口条件下的分阶段验证。

## 9. 复现命令汇总

```bash
cd /home/kokomi/projects/k90kernel/re_drivers
OBJ_DIR=/tmp/k90_round5/obj_mitee_stub LOG_FILE=/tmp/k90_round5/check_mitee_stub.log \
  bash scripts/check_module.sh mitee
OBJ_DIR=/tmp/k90_round5/obj_mipps_stub LOG_FILE=/tmp/k90_round5/check_mipps_stub.log \
  bash scripts/check_module.sh mipps
EXTRA_CFLAGS='-DCONFIG_GH_MSGQ=1 -DCONFIG_GH_RM_DRV=1 -DCONFIG_QTI_PMIC_GLINK=1' \
  OBJ_DIR=/tmp/k90_round5/obj_mitee_target LOG_FILE=/tmp/k90_round5/check_mitee_target.log \
  bash scripts/check_module.sh mitee
EXTRA_CFLAGS='-DCONFIG_GH_MSGQ=1 -DCONFIG_GH_RM_DRV=1 -DCONFIG_QTI_PMIC_GLINK=1' \
  OBJ_DIR=/tmp/k90_round5/obj_mipps_target LOG_FILE=/tmp/k90_round5/check_mipps_target.log \
  bash scripts/check_module.sh mipps
UT_OUT=/tmp/k90_round5/ut UT_LOG=/tmp/k90_round5/ut.log bash tests/ut/run_ut.sh
ASAN=1 UT_OUT=/tmp/k90_round5/ut_asan UT_LOG=/tmp/k90_round5/ut_asan.log bash tests/ut/run_ut.sh
ASAN_OPTIONS=detect_leaks=1 /tmp/k90_round5/ut_asan/test_mitee_core
ASAN_OPTIONS=detect_leaks=1 /tmp/k90_round5/ut_asan/test_mitee_ipc
cd /home/kokomi/projects/k90kernel
python3 test_env/re_sil/mitee_mock/verify_mitee_uapi.py \
  --spec re_drivers/tests/mitee_uapi_spec.json \
  --out /tmp/k90_round5/check_mitee_abi.c
/home/kokomi/kernel_work/android17-6.18/prebuilts/clang/host/linux-x86/clang-r596125/bin/clang \
  -std=c11 -Wall -Wextra -Werror -I re_drivers/tests \
  -c /tmp/k90_round5/check_mitee_abi.c -o /tmp/k90_round5/check_mitee_abi.o
{ echo '=== golden SC8581 protect-only trace'; \
  python3 test_env/re_sil/i2c_mock/verify_i2c_trace.py \
    --spec re_drivers/tests/sc8581_golden_spec.json \
    --trace re_drivers/tests/sc8581_sim_trace.txt; \
  echo TRACE_RC=$?; } > /tmp/k90_round5/check_sc8581_i2c_sil.log 2>&1
```

补丁应用：
```bash
cd /home/kokomi/projects/k90kernel/re_drivers
patch -p1 < mitee_p0_fix.patch
patch -p1 < mipps_p0_fix.patch
```

补丁反向 dry-run（对当前源码）：
```bash
cd /home/kokomi/projects/k90kernel/re_drivers
patch -p1 -R --dry-run < mitee_p0_fix.patch
patch -p1 -R --dry-run < mipps_p0_fix.patch
```

---

本报告只陈述离线修复与验证结果。完成本报告后停止，等待复审；未连接设备，未修改任何 6.18 镜像/内核树/DTB/加载清单。
