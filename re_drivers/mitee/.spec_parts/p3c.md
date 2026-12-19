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
- **`data`**：把 `buf` 按最多 0x18 字节分块发送；第一块 args[1] 的 `len<<48` 与 bit42（`0x40000000000`）置位，后续块用 `(0x3<<40)|(chunk_len<<48)`（decomp L2780–2820；`uVar5` 看起来是上一轮返回的“剩余长度”，但来源未逐行核对 [U22]）。每个块的负载放在消息 args 之后的区域（+0x20 起），返回值恒 0。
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
