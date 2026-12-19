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
