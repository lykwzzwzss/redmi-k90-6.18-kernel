// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) plat_common transition stub.
 *
 * Stock plat_common.ko exports 40 __ksymtab_gpl platform hooks used by
 * sched_walt, rtg, vip_sched and xr_* modules.  For the minimal first
 * stage we export every symbol with neutral defaults.  Arity and return
 * kinds for locally-defined prototypes come from stock BTF; prototypes
 * that live in the base BTF use a conservative no-argument long form.
 * Parameter types are not encoded in the exported ABI, so void * is used.
 */
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include "k90_stubs.h"
#include <linux/stddef.h>
#include <linux/types.h>

/* Prototypes inherited from the GKI base BTF; keep a generic ABI. */
long plat_capacity_orig_of(void) { return 0; }
long plat_core_ctl_update(void) { return 0; }
long plat_cpu_halt_mask(void) { return 0; }
long plat_cpu_halted(void) { return 0; }
long plat_enable_gpsync(void) { return 0; }
long plat_find_idle_cpu_in_freq_domain(void) { return -1; }
long plat_flt_enable(void) { return 0; }
long plat_is_max_possible_cluster_cpu(void) { return 0; }
long plat_migt_enable(void) { return 0; }

/* Prototypes present in stock plat_common BTF. */
void plat_free_mi_task_struct(void *a) { }
bool plat_game_check_rt(void *a) { return false; }
int plat_game_choose_cpu(void *a) { return 0; }
int plat_game_choose_cpu_fastpath(void *a, void *b, void *c) { return 0; }
int plat_game_choose_exclusive_cpus(void *a) { return 0; }
void plat_game_get_ravg_window(void *a) { }
bool plat_game_should_skip_cpu_rt(void *a, void *b) { return false; }
bool plat_game_should_skip_migrate(void *a, void *b) { return false; }
bool plat_game_skip_cpus(void *a) { return false; }
bool plat_game_skip_cpus_rt(void *a, void *b) { return false; }
bool plat_game_vip_check(void *a) { return false; }
void plat_get_group_prefer_cpus(void *a, void *b) { }
u64 plat_get_group_prefer_util(void *a) { return 0; }
void plat_get_wakeup_info(void *a) { }
void plat_init_sched_cgroup_id(void *a) { }
bool plat_is_relaxed_rt(void *a) { return false; }
void *plat_lookup_related_thread_group(void *a) { return NULL; }
void plat_mi_force_update_freq(void *a) { }
void plat_mi_game_find_energy_hook(void *a, void *b) { }
void plat_mi_game_schedule(void *a, void *b, void *c) { }
void plat_mi_game_scheduler_tick(void *a) { }
void plat_mi_game_task_fork(void *a) { }
void plat_mi_game_walt_get_indicies(void *a, void *b, void *c,
				    void *d, void *e, void *f) { }
void plat_mi_set_next_freq(void *a, void *b, void *c, void *d, void *e,
			   void *f, void *g, void *h, void *i, void *j) { }
long plat_sched_get_group_id(void *a) { return 0; }
int plat_sched_set_group_id(void *a, void *b) { return 0; }
u64 plat_task_util(void *a) { return 0; }
void plat_update_frame_load(void *a, void *b, void *c, void *d, void *e,
			    void *f) { }
void plat_update_pkg_load(void *a, void *b, void *c, void *d, void *e) { }
int register_plat_func(void *a, void *b) { return 0; }
int unregister_plat_func(void *a) { return 0; }

EXPORT_SYMBOL_GPL(plat_capacity_orig_of);
EXPORT_SYMBOL_GPL(plat_core_ctl_update);
EXPORT_SYMBOL_GPL(plat_cpu_halt_mask);
EXPORT_SYMBOL_GPL(plat_cpu_halted);
EXPORT_SYMBOL_GPL(plat_enable_gpsync);
EXPORT_SYMBOL_GPL(plat_find_idle_cpu_in_freq_domain);
EXPORT_SYMBOL_GPL(plat_flt_enable);
EXPORT_SYMBOL_GPL(plat_free_mi_task_struct);
EXPORT_SYMBOL_GPL(plat_game_check_rt);
EXPORT_SYMBOL_GPL(plat_game_choose_cpu);
EXPORT_SYMBOL_GPL(plat_game_choose_cpu_fastpath);
EXPORT_SYMBOL_GPL(plat_game_choose_exclusive_cpus);
EXPORT_SYMBOL_GPL(plat_game_get_ravg_window);
EXPORT_SYMBOL_GPL(plat_game_should_skip_cpu_rt);
EXPORT_SYMBOL_GPL(plat_game_should_skip_migrate);
EXPORT_SYMBOL_GPL(plat_game_skip_cpus);
EXPORT_SYMBOL_GPL(plat_game_skip_cpus_rt);
EXPORT_SYMBOL_GPL(plat_game_vip_check);
EXPORT_SYMBOL_GPL(plat_get_group_prefer_cpus);
EXPORT_SYMBOL_GPL(plat_get_group_prefer_util);
EXPORT_SYMBOL_GPL(plat_get_wakeup_info);
EXPORT_SYMBOL_GPL(plat_init_sched_cgroup_id);
EXPORT_SYMBOL_GPL(plat_is_max_possible_cluster_cpu);
EXPORT_SYMBOL_GPL(plat_is_relaxed_rt);
EXPORT_SYMBOL_GPL(plat_lookup_related_thread_group);
EXPORT_SYMBOL_GPL(plat_mi_force_update_freq);
EXPORT_SYMBOL_GPL(plat_mi_game_find_energy_hook);
EXPORT_SYMBOL_GPL(plat_mi_game_schedule);
EXPORT_SYMBOL_GPL(plat_mi_game_scheduler_tick);
EXPORT_SYMBOL_GPL(plat_mi_game_task_fork);
EXPORT_SYMBOL_GPL(plat_mi_game_walt_get_indicies);
EXPORT_SYMBOL_GPL(plat_mi_set_next_freq);
EXPORT_SYMBOL_GPL(plat_migt_enable);
EXPORT_SYMBOL_GPL(plat_sched_get_group_id);
EXPORT_SYMBOL_GPL(plat_sched_set_group_id);
EXPORT_SYMBOL_GPL(plat_task_util);
EXPORT_SYMBOL_GPL(plat_update_frame_load);
EXPORT_SYMBOL_GPL(plat_update_pkg_load);
EXPORT_SYMBOL_GPL(register_plat_func);
EXPORT_SYMBOL_GPL(unregister_plat_func);

static int __init plat_common_stub_init(void) { return 0; }
static void __exit plat_common_stub_exit(void) { }
module_init(plat_common_stub_init);
module_exit(plat_common_stub_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 plat_common transition stub");
