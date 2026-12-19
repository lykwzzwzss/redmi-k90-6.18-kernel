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
