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
