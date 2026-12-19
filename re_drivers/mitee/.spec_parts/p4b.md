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

- `class_create("tui_cls")` 在 6.18 变成 `class_create(name, owner)`；`device_create` 需要 class/parent/dev/fmt；`device_destroy`、`class_destroy` 应成对调用。`tui_dev` 若只做日志，可换 `pr_info` 或真实注册 platform_device。
- `anon_inode_getfd(name, fops, priv, flags)` 在 6.18 仍存在（flags=O_RDWR）；需要引入 `linux/anon_inodes.h`；`vmalloc_user`、`remap_vmalloc_range`、`remap_vmalloc_range_partial` 仍可用。`file_operations` 布局随内核变化，`tui_fops` 不能照搬二进制布局（6.18 新增 `fop_flags` 等字段，见 §9）。
- ioctl 编号 0x7401–0x7408 是自定义 `_IO` 编号（`_IO` 类型/序号无方向/大小编码；模块只检查 `cmd&0xff00==0x7400` 后精确 switch），必须原样保留；`struct tui_shm`(0x28) 与响应布局是用户态 ABI，需精确复刻（含 flags/id/fd 语义与错误码）。
- 固件侧 RPC 约定（0x5a，id0=1/id1=3，params[1].attr 非 0、params[2] memref）与 0x7405 的 token 流程（SMC notify connect/signal）必须保留；6.18 的 SMC/FFA 接口需要按 §9 重写。
- 建议修复：0x7407 NULL 判空；create_fd 所有路径解锁；限制名称长度并 NUL 终止；校验 `off/len` 与 font shm 大小；超时检查响应是否在本次等待中产生；0x7406 去重/注销回调；释放 shm 时清 fd private_data 或拒绝释放仍被引用的 shm；0x7405 传播错误；device_destroy/class_destroy。
