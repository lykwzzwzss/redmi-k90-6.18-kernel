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
- `type=params[0].a`：`type∈{1,2}` → `tee_shm_put(shm=&params[0].b)`；`type==0` → `optee_rpc_cmd_free_suppl(ctx)`（注意：**未传 shm 指针**，该函数自行从被释放的最后一个 supp 请求取 id，见 §6.12）；其它 → `ret=0xffff0006`。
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
