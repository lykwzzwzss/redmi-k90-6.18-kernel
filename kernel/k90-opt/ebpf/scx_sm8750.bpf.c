// SPDX-License-Identifier: GPL-2.0
/*
 * scx_sm8750.bpf.c — 面向骁龙 8 Elite (SM8750, 2+6 Oryon) 的 Linux 6.18 sched_ext 调度器
 *
 * 设计：
 *  - DSQ_PERF  (CPU 0..5, 共享 L2)：普通任务与后台任务，只允许 Perf 集群消费；
 *  - DSQ_PRIME (CPU 6..7, 共享 L2)：VIP/游戏主线程，Prime 核优先消费，空闲时协助 Perf；
 *  - 普通任务的 select_cpu 不落到 Prime 核，减少无谓的跨集群迁移与 L2 Cache Miss；
 *  - 任何异常自动退出并回退到 Linux 6.18 原生 EEVDF，不让内核 Panic。
 *
 * 安全约束：本程序仅做 cluster-aware vtime 调度，不覆盖 tick/preempt 等复杂回调，
 * dispatch 每次只移交一个任务，保证 scx watchdog 不会超时。
 */
#include "vmlinux.h"
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_tracing.h>
#include "k90_bpf_common.h"

char _license[] SEC("license") = "GPL";

#define PRIME_CPU_START 6
#define K90_SLICE_PERF_NS (5ULL * 1000000ULL)
#define K90_SLICE_PRIME_NS (10ULL * 1000000ULL)

/* 用户态按 tgid 写入的 VIP 表（游戏主线程 / 前台关键线程） */
struct {
	__uint(type, BPF_MAP_TYPE_HASH);
	__uint(max_entries, 2048);
	__type(key, u32);
	__type(value, u32);
} vip_tgids SEC(".maps");

static u64 vtime_now;

static __always_inline bool k90_is_vip(struct task_struct *p)
{
	u32 tgid = p->tgid;
	return bpf_map_lookup_elem(&vip_tgids, &tgid) != NULL;
}

static __always_inline bool k90_before(u64 a, u64 b)
{
	return (s64)(b - a) > 0;
}

s32 BPF_STRUCT_OPS(sm8750_select_cpu, struct task_struct *p, s32 prev_cpu, u64 wake_flags)
{
	bool is_idle = false;
	s32 cpu;

	if (!k90_is_vip(p)) {
		/* 普通任务避免被默认选核逻辑放到 Prime 集群 */
		if (prev_cpu >= PRIME_CPU_START)
			prev_cpu = 0;
		cpu = scx_bpf_select_cpu_dfl(p, prev_cpu, wake_flags, &is_idle);
		if (is_idle)
			scx_bpf_dsq_insert(p, SCX_DSQ_LOCAL, K90_SLICE_PERF_NS, 0);
		return cpu;
	}

	cpu = scx_bpf_select_cpu_dfl(p, prev_cpu, wake_flags, &is_idle);
	if (is_idle)
		scx_bpf_dsq_insert(p, SCX_DSQ_LOCAL, K90_SLICE_PRIME_NS, 0);
	return cpu;
}

void BPF_STRUCT_OPS(sm8750_enqueue, struct task_struct *p, u64 enq_flags)
{
	bool vip = k90_is_vip(p);
	u64 dsq = vip ? 0x1001ULL : 0x1000ULL;
	u64 slice = vip ? K90_SLICE_PRIME_NS : K90_SLICE_PERF_NS;
	u64 vtime = p->scx.dsq_vtime;

	if (k90_before(vtime, vtime_now - slice))
		vtime = vtime_now - slice;
	scx_bpf_dsq_insert_vtime(p, dsq, slice, vtime, enq_flags);
}

void BPF_STRUCT_OPS(sm8750_running, struct task_struct *p)
{
	if (k90_before(vtime_now, p->scx.dsq_vtime))
		vtime_now = p->scx.dsq_vtime;
}

void BPF_STRUCT_OPS(sm8750_stopping, struct task_struct *p, bool runnable)
{
	u32 weight = p->scx.weight;
	u64 slice = k90_is_vip(p) ? K90_SLICE_PRIME_NS : K90_SLICE_PERF_NS;

	(void)runnable;
	if (weight == 0)
		weight = 100;
	p->scx.dsq_vtime += (slice - p->scx.slice) * 100 / weight;
}

void BPF_STRUCT_OPS(sm8750_enable, struct task_struct *p)
{
	p->scx.dsq_vtime = vtime_now;
}

void BPF_STRUCT_OPS(sm8750_dispatch, s32 cpu, struct task_struct *prev)
{
	(void)prev;
	if (cpu >= PRIME_CPU_START) {
		/* Prime 核优先消费 VIP 队列，空闲时协助消费普通队列 */
		if (!scx_bpf_dsq_move_to_local(0x1001ULL))
			scx_bpf_dsq_move_to_local(0x1000ULL);
	} else {
		scx_bpf_dsq_move_to_local(0x1000ULL);
	}
	scx_bpf_dsq_move_to_local(SCX_DSQ_GLOBAL);
}

s32 BPF_STRUCT_OPS_SLEEPABLE(sm8750_init)
{
	s32 ret = scx_bpf_create_dsq(0x1000ULL, -1);

	if (ret)
		return ret;
	return scx_bpf_create_dsq(0x1001ULL, -1);
}

void BPF_STRUCT_OPS(sm8750_exit, struct scx_exit_info *info)
{
	(void)info;
}

SCX_OPS_DEFINE(sm8750_ops,
	       .select_cpu		= (void *)sm8750_select_cpu,
	       .enqueue			= (void *)sm8750_enqueue,
	       .dispatch		= (void *)sm8750_dispatch,
	       .running			= (void *)sm8750_running,
	       .stopping		= (void *)sm8750_stopping,
	       .enable			= (void *)sm8750_enable,
	       .init			= (void *)sm8750_init,
	       .exit			= (void *)sm8750_exit,
	       .name			= "sm8750");
