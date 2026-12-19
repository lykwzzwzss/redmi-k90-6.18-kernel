// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) perf_actuator transition stub.
 *
 * BTF arity: register_*() take 2 arguments, unregister_*() take 1,
 * all return int.  Registration is accepted but no callbacks run.
 */
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include "k90_stubs.h"

int register_perf_actuator(void *a, void *b) { return 0; }
int register_xr_fbt(void *a, void *b) { return 0; }
int unregister_perf_actuator(void *a) { return 0; }
int unregister_xr_fbt(void *a) { return 0; }

EXPORT_SYMBOL_GPL(register_perf_actuator);
EXPORT_SYMBOL_GPL(register_xr_fbt);
EXPORT_SYMBOL_GPL(unregister_perf_actuator);
EXPORT_SYMBOL_GPL(unregister_xr_fbt);

static int __init perf_actuator_stub_init(void) { return 0; }
static void __exit perf_actuator_stub_exit(void) { }
module_init(perf_actuator_stub_init);
module_exit(perf_actuator_stub_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 perf_actuator transition stub");
