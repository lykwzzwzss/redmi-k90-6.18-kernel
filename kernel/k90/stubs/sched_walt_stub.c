// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) Phase 1 sched_walt transition stub.
 *
 * sched-walt.ko registers a large set of scheduling vendor hooks that target
 * older scheduler internals.  For the first 6.18 EEVDF boot we only provide the
 * six symbols imported by first-stage modules, with safe no-op behavior.
 */
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include <linux/notifier.h>
#include <linux/types.h>
#include "sched_walt_stub.h"

void sched_walt_oscillate(unsigned int busy_cpu) { }
int walt_pause_cpus(struct cpumask *cpus, enum pause_client client) { return 0; }
int walt_resume_cpus(struct cpumask *cpus, enum pause_client client) { return 0; }
int sched_set_boost(int type) { return 0; }
int walt_set_enforce_high_irq_cpus(struct cpumask *set) { return 0; }
int walt_unset_enforce_high_irq_cpus(struct cpumask *unset) { return 0; }
void core_ctl_notifier_register(struct notifier_block *n) { }
void core_ctl_notifier_unregister(struct notifier_block *n) { }

EXPORT_SYMBOL_GPL(sched_walt_oscillate);
EXPORT_SYMBOL_GPL(walt_pause_cpus);
EXPORT_SYMBOL_GPL(walt_resume_cpus);
EXPORT_SYMBOL_GPL(sched_set_boost);
EXPORT_SYMBOL_GPL(walt_set_enforce_high_irq_cpus);
EXPORT_SYMBOL_GPL(walt_unset_enforce_high_irq_cpus);
EXPORT_SYMBOL_GPL(core_ctl_notifier_register);
EXPORT_SYMBOL_GPL(core_ctl_notifier_unregister);

static int __init sched_walt_stub_init(void) { return 0; }
static void __exit sched_walt_stub_exit(void) { }
module_init(sched_walt_stub_init);
module_exit(sched_walt_stub_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 sched_walt 6-symbol transition stub");
