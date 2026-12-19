// SPDX-License-Identifier: GPL-2.0
/* k90-opt eBPF 公共宏与 6.18 sched_ext kfunc 声明（仅在 >= 6.18 内核加载） */
#ifndef __K90_BPF_COMMON_H__
#define __K90_BPF_COMMON_H__

#ifndef __ksym
#define __ksym __attribute__((section(".ksyms")))
#endif

#ifndef SCX_SLICE_DFL
#define SCX_SLICE_DFL (20ULL * 1000000ULL)
#endif

/* 6.18 sched_ext kfunc（签名来自 kernel/sched/ext.c __bpf_kfunc） */
struct task_struct;
extern s32 scx_bpf_create_dsq(u64 dsq_id, s32 node) __ksym;
extern s32 scx_bpf_select_cpu_dfl(struct task_struct *p, s32 prev_cpu, u64 wake_flags, bool *is_idle) __ksym;
extern void scx_bpf_dsq_insert(struct task_struct *p, u64 dsq_id, u64 slice, u64 enq_flags) __ksym;
extern void scx_bpf_dsq_insert_vtime(struct task_struct *p, u64 dsq_id, u64 slice, u64 vtime, u64 enq_flags) __ksym;
extern bool scx_bpf_dsq_move_to_local(u64 dsq_id) __ksym;
extern u32 scx_bpf_dsq_nr_queued(u64 dsq_id) __ksym;
extern void scx_bpf_kick_cpu(s32 cpu, u64 flags) __ksym;
extern u32 scx_bpf_nr_cpu_ids(void) __ksym;

/* Linux 6.18 sched_ext struct_ops 程序段命名约定（与 tools/sched_ext 一致） */
#define BPF_STRUCT_OPS(name, args...) \
	SEC("struct_ops/"#name) \
	BPF_PROG(name, ##args)

#define BPF_STRUCT_OPS_SLEEPABLE(name, args...) \
	SEC("struct_ops.s/"#name) \
	BPF_PROG(name, ##args)

/* 6.18 使用 .struct_ops.link 段注册 sched_ext_ops */
#define SCX_OPS_DEFINE(__name, ...) \
	SEC(".struct_ops.link") \
	struct sched_ext_ops __name = { \
		__VA_ARGS__, \
	};

#endif /* __K90_BPF_COMMON_H__ */
