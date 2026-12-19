/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _K90_SCHED_WALT_STUB_H
#define _K90_SCHED_WALT_STUB_H

#include <linux/cpumask.h>
#include <linux/notifier.h>

/* Must match soc-repo/include/linux/sched/walt.h for gendwarfksyms CRCs. */
enum pause_client {
	PAUSE_CORE_CTL	= 0x01,
	PAUSE_THERMAL	= 0x02,
	PAUSE_HYP	= 0x04,
	PAUSE_SBT	= 0x08,
};

void sched_walt_oscillate(unsigned int busy_cpu);
int walt_pause_cpus(struct cpumask *cpus, enum pause_client client);
int walt_resume_cpus(struct cpumask *cpus, enum pause_client client);
int sched_set_boost(int type);
int walt_set_enforce_high_irq_cpus(struct cpumask *set);
int walt_unset_enforce_high_irq_cpus(struct cpumask *unset);
void core_ctl_notifier_register(struct notifier_block *n);
void core_ctl_notifier_unregister(struct notifier_block *n);

#endif /* _K90_SCHED_WALT_STUB_H */
