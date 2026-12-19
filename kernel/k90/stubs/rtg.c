// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) rtg transition stub.
 *
 * BTF arity and return kinds were recovered from the stock module:
 *   bool os_cpu_can_migrate_task(3 args)
 *   void os_cpu_get_group_prefer_cpus(2 args)
 *   u64  os_cpu_get_group_prefer_util(1 arg)
 *   void os_cpu_init_rtg_grp_prefer_cpus(1 arg)
 *   bool os_cpu_is_task_prefer_cpu(2 args)
 * Parameter types are not in the exported symbols, so use void *.
 */
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include "k90_stubs.h"
#include <linux/stddef.h>
#include <linux/types.h>

bool os_cpu_can_migrate_task(void *a, void *b, void *c) { return true; }
void os_cpu_get_group_prefer_cpus(void *a, void *b) { }
u64 os_cpu_get_group_prefer_util(void *a) { return 0; }
void os_cpu_init_rtg_grp_prefer_cpus(void *a) { }
bool os_cpu_is_task_prefer_cpu(void *a, void *b) { return false; }

EXPORT_SYMBOL_GPL(os_cpu_can_migrate_task);
EXPORT_SYMBOL_GPL(os_cpu_get_group_prefer_cpus);
EXPORT_SYMBOL_GPL(os_cpu_get_group_prefer_util);
EXPORT_SYMBOL_GPL(os_cpu_init_rtg_grp_prefer_cpus);
EXPORT_SYMBOL_GPL(os_cpu_is_task_prefer_cpu);

static int __init rtg_stub_init(void) { return 0; }
static void __exit rtg_stub_exit(void) { }
module_init(rtg_stub_init);
module_exit(rtg_stub_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 rtg transition stub");
