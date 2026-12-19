# f_fs 6.6 vs 6.18 差异审查（针对 ADB 掉线）

目标：判断 6.18 的 `drivers/usb/gadget/function/f_fs.c` 相对 stock 6.6 是否存在与 adbd 高吞吐/断开恢复相关的真实回归。

## 1. 差异范围

`/tmp/ffs.diff`（1201 行）比较：

- stock 6.6：`/home/kokomi/projects/k90kernel/kernel/drivers/usb/gadget/function/f_fs.c`
- 6.18：`/home/kokomi/kernel_work/android17-6.18/common/drivers/usb/gadget/function/f_fs.c`

主要功能差异：

1. AIO 取消/完成路径的锁变化（见第 2 节）。
2. 新增 `FUNCTIONFS_RW_PROXY_EPS` / rw_proxy epfile（`is_rw_proxy`、`ffs_epfile_wait_ep`）。
3. 新增 `FUNCTIONFS_ENDPOINT_ENABLE_ZLP` / `zlp_enabled`，写请求 `req->zero` 可控。
4. 新增 DMA-BUF transfer / fence / cleanup 工作队列（`ffs_dmabuf_*`）。
5. ep0 短读修复：`copy_to_user(buf, data, ret)`（CVE-2026-63895 的修复，已包含）。
6. 其它机械改动（`min_t`、`eventfd_signal` API、`__counted_by`、`unaligned.h`、去掉 `no_llseek`）。

## 2. AIO 取消/完成路径

| 版本 | `ffs_user_copy_worker()` 中 `usb_ep_free_request` | `ffs_aio_cancel()` 中 `eps_lock` |
|---|---|---|
| stock 6.6 | 在 `ffs_epfile_async_io_complete()` 中 free（无 cancel 保护） | 有 |
| Linux 6.12–6.16 | `usb_ep_free_request()` + `req = NULL` 在 `eps_lock` 内（CVE-2024-36894 修复后） | 有 |
| Linux 6.17+ | `usb_ep_free_request()` 无锁、不置 NULL | 无 |
| 本 6.18 树 | 同 6.17+ | 无 |

Linux 6.17 的改动不是回退，而是上游有意移除：

> `usb: gadget: f_fs: Remove unnecessary spinlocks.`
> Commit 24729b307eefc moved usb_ep_free_request() from ffs_epfile_async_io_complete() to ffs_user_copy_worker().
> In ffs_user_copy_worker(), ki_complete() is called before usb_ep_free_request(). Once ki_complete() returns,
> ffs_aio_cancel() can no longer be invoked for the completed kiocb, as ki_complete() removes it from the
> &ctx->active_reqs list in aio.c. ffs_aio_cancel() only applies to kiocb instances still present on this list.
> The potential race between ki_complete() and ffs_aio_cancel() is already guarded by the &ctx->ctx_lock in aio.c.
> As a result, there is no race condition ... Consequently, the spin lock/unlock operations on
> &io_data->ffs->eps_lock are no longer necessary.

来源：Linux 6.17 ChangeLog（`https://www.kernel.org/pub/linux/kernel/v6.x/ChangeLog-6.17`），commit 标题如上，2025-07-01，Ingo Rohloff。

结论：`ffs_aio_cancel` 去 `eps_lock` 是 upstream 6.17 设计，与本项目 6.18 定制无关；没有证据表明它会造成 adbd 的安静掉线。

## 3. rw_proxy / ZLP / DMA-BUF 是否影响 adbd

- `is_rw_proxy` 只在 configfs 以 `FUNCTIONFS_RW_PROXY_EPS` 创建的 proxy epfile 上为 true；adbd 直接打开 `/dev/usb-ffs/adb/ep0`、`ep1`、`ep2`，不是 rw_proxy。
- `zlp_enabled` 是 `ffs_epfile` 的 kzalloc 字段，默认 0；只有用户态调用 `FUNCTIONFS_ENDPOINT_ENABLE_ZLP` ioctl 才置位。adbd 在用户态自己处理 ZLP（`usb_ffs.cpp` 的 `zero_packet`/空包写），不依赖这个新 ioctl。
- `FUNCTIONFS_DMABUF_TRANSFER` 只在 adbd 显式调用时才走；adbd 使用 `read`/`write`/AIO，不走 dmabuf。
- 因此新增功能对 adbd 默认路径没有行为改变。

## 4. adbd 的 AIO 用法与主机交互

- AOSP adbd（`daemon/usb.cpp`）用 `io_submit()` 对 `read`/`write` fd 提交 AIO；`HandleEvents()` 用 `io_getevents()` 收结果；`CancelWrites()` 用 `io_cancel()` 取消写；`io_destroy()` 在停止时取消上下文。
- 对读错误，adbd 有一段针对“新内核取消已派发读”的特判：

```c
// On initial connection, some clients will send a ClearFeature(HALT) to
// attempt to resynchronize host and device after the adb server is killed.
// On newer device kernels, the reads we've already dispatched will be cancelled.
// Instead of treating this as a failure, which will tear down the interface and
// lead to the client doing the same thing again, just resubmit if this happens
// before we've actually read anything.
if (!connection_started_ && event.res == -EPIPE &&
    id.direction == TransferDirection::READ) { ... resubmit ... }
else { HandleError(error); }
```

（AOSP main 摘录：`evidence/raw/aosp_adbd_usb_excerpt.txt`。）

- 也就是说：一旦已经读到过数据（`connection_started_ = true`），主机侧的 ClearFeature(HALT)/USB reset 所导致的读取消会被 adbd 当成错误，adbd 会 `HandleError()` 并销毁/重建 UsbFfs 连接（`monitor thread finished` 等）。这不需要控制器断开、不会重启 adbd 进程、不会改变 USB_STATE——与当前“内核无事件、主机 no devices、PnP OK”的观测一致。
- 这条链路需要主机侧 adb server 被终止/重开或发送 ClearFeature(HALT) 才会触发；因此 host 侧 adb server 生命周期是优先排查项。

## 5. 已知 f_fs CVE 检查

详见 `evidence/cve_review.txt`。结论：

- CVE-2026-90044（AIO error path UAF）在本 6.18.39 树中存在，但 stock 6.6 也有同样写法；不是 6.18 回归；无 oops 证据；不构成本轮补丁依据。
- CVE-2026-98764（仅 FS 描述符时 FUNCTIONFS_ENDPOINT_DESC 空指针）不适用于 adbd（adbd 提供 FS/HS/SS 描述符集合）。
- CVE-2026-146001（DMABUF fence）不在 adbd 路径。
- CVE-2026-63895（ep0 短读未初始化泄漏）已在本树修复（`copy_to_user(buf, data, ret)`）。
- CVE-2026-64594（reset_work 未初始化）对应的 `cancel_work_sync(&ffs->reset_work)` 不在本树的 `ffs_fs_kill_sb()` 中，不适用。

## 6. f_fs_ipc_log

- 只读 kprobe 日志模块，不改 f_fs 行为。
- 本机 6.18 的 4 条 `register_kretprobe failed ... returned -2` 是因为 `ffs_epfile_io`/`ffs_data_opened`/`functionfs_bind`/`ffs_closed` 被 LTO 内联、在 System.map 中不存在；同表中 `ffs_ep0_read/write`、`ffs_epfile_read_iter/write_iter`、`ffs_aio_cancel` 等仍存在，所以部分探针仍工作。
- stock 6.6 也加载本模块并同样在两条上失败；6.18 多两条只是内联差异。建议保留。

## 7. 结论

没有找到 6.18 f_fs 相对于 stock 6.6 的、与 adbd 高吞吐/断开恢复相关的可证实回归。**本轮不修改 f_fs / 不重编 boot。**
