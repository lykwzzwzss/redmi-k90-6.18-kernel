// SPDX-License-Identifier: GPL-2.0
/*
 * binder_monitor.bpf.c — Linux 6.18 eBPF Binder 追踪
 *
 * 用途（替代闭源 vip_sched / millet_binder 内核补丁）：
 *  1. 监控发往已冻结 tgid 的同步 Binder 调用，通过 ringbuf 通知 k90-optd 毫秒级临时解冻；
 *  2. 追踪 VIP 进程发起的同步 Binder 调用，临时提升目标线程的调度权重。
 *
 * 事件过滤：只上报 kind 非零的事件（目标处于冻结集合 或 源进程属于 VIP）。
 * 用户态约定：frozen_tgids / vip_tgids 由 k90-optd 在冻结/解冻、前后台切换时更新。
 */
#include "vmlinux.h"
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_tracing.h>
#include "k90_bpf_common.h"

char _license[] SEC("license") = "GPL";

#define TF_ONE_WAY 0x01
#define K90_BINDER_EVT_FROZEN_TARGET 0x1
#define K90_BINDER_EVT_VIP_SOURCE 0x2

struct binder_event {
	__u64 ts_ns;
	__u32 from_tgid;
	__u32 from_tid;
	__u32 to_pid;
	__u32 to_tid;
	__u32 code;
	__u32 flags;
	__u8 reply;
	__u8 kind;
	__u16 pad;
};

struct {
	__uint(type, BPF_MAP_TYPE_RINGBUF);
	__uint(max_entries, 1 << 16);
} events SEC(".maps");

/* 被 k90-optd 冻结的应用 cgroup 对应 tgid 集合 */
struct {
	__uint(type, BPF_MAP_TYPE_HASH);
	__uint(max_entries, 4096);
	__type(key, u32);
	__type(value, u32);
} frozen_tgids SEC(".maps");

/* 前台/游戏关键 tgid 集合 */
struct {
	__uint(type, BPF_MAP_TYPE_HASH);
	__uint(max_entries, 4096);
	__type(key, u32);
	__type(value, u32);
} vip_tgids SEC(".maps");

SEC("tracepoint/binder/binder_transaction")
int k90_binder_transaction(struct trace_event_raw_binder_transaction *ctx)
{
	__u64 id = bpf_get_current_pid_tgid();
	__u32 from_tgid = id >> 32;
	__u32 from_tid = (__u32)id;
	__u32 to_pid = ctx->to_proc;
	__u32 kind = 0;
	struct binder_event ev = {};

	/* 过滤 one-way 异步事务，只关注可能引起阻塞的同步 Binder 调用 */
	if (ctx->flags & TF_ONE_WAY)
		return 0;

	if (bpf_map_lookup_elem(&frozen_tgids, &to_pid))
		kind |= K90_BINDER_EVT_FROZEN_TARGET;
	if (bpf_map_lookup_elem(&vip_tgids, &from_tgid))
		kind |= K90_BINDER_EVT_VIP_SOURCE;
	if (!kind)
		return 0;

	ev.ts_ns = bpf_ktime_get_ns();
	ev.from_tgid = from_tgid;
	ev.from_tid = from_tid;
	ev.to_pid = to_pid;
	ev.to_tid = ctx->to_thread;
	ev.code = ctx->code;
	ev.flags = ctx->flags;
	ev.reply = ctx->reply;
	ev.kind = kind;
	return bpf_ringbuf_output(&events, &ev, sizeof(ev), 0);
}
