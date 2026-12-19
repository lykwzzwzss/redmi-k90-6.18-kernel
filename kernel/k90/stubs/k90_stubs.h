/* SPDX-License-Identifier: GPL-2.0 */
/* K90 first-stage transition stub prototypes. */
#ifndef __K90_STUBS_H
#define __K90_STUBS_H

#include <linux/stddef.h>
#include <linux/types.h>

/* hwid */
int get_hw_build_adc(void);
int get_hw_country_version(void);
int get_hw_id_value(void);
int get_hw_project_adc(void);
int get_hw_version_build(void);
int get_hw_version_major(void);
int get_hw_version_minor(void);
int get_hw_version_platform(void);
const char *product_name_get(void);

/* miev */
struct misight_mievent;
struct misight_mievent *cdev_tevent_alloc(unsigned int eventid);
int cdev_tevent_add_int(struct misight_mievent *event, const char *key, long value);
int cdev_tevent_add_str(struct misight_mievent *event, const char *key, const char *value);
int cdev_tevent_write(struct misight_mievent *event);
void cdev_tevent_destroy(struct misight_mievent *event);

/* perf_actuator */
int register_perf_actuator(void *a, void *b);
int register_xr_fbt(void *a, void *b);
int unregister_perf_actuator(void *a);
int unregister_xr_fbt(void *a);

/* rtg */
bool os_cpu_can_migrate_task(void *a, void *b, void *c);
void os_cpu_get_group_prefer_cpus(void *a, void *b);
u64 os_cpu_get_group_prefer_util(void *a);
void os_cpu_init_rtg_grp_prefer_cpus(void *a);
bool os_cpu_is_task_prefer_cpu(void *a, void *b);

/* ipclite */
void *get_global_partition_info(void);
void ipclite_atomic_init_i32(int *addr, int value);
void ipclite_atomic_init_u32(u32 *addr, u32 value);
int ipclite_global_atomic_dec(void *addr);
int ipclite_global_atomic_inc(void *addr);
int ipclite_global_atomic_load_i32(void *addr);
u32 ipclite_global_atomic_load_u32(void *addr);
int ipclite_global_atomic_store_i32(void *addr, int value);
int ipclite_global_atomic_store_u32(void *addr, u32 value);
int ipclite_global_test_and_clear_bit(unsigned int bit, unsigned long *addr);
int ipclite_global_test_and_set_bit(unsigned int bit, unsigned long *addr);
int ipclite_hw_mutex_acquire(unsigned int id);
int ipclite_hw_mutex_release(unsigned int id);
int ipclite_msg_send(void *msg, unsigned int len);
int ipclite_recover(void);
int ipclite_register_client(void *client);
int ipclite_register_test_client(void *client);
int ipclite_test_msg_send(void *msg, unsigned int len);

/* plat_common: base-BTF generic forms */
long plat_capacity_orig_of(void);
long plat_core_ctl_update(void);
long plat_cpu_halt_mask(void);
long plat_cpu_halted(void);
long plat_enable_gpsync(void);
long plat_find_idle_cpu_in_freq_domain(void);
long plat_flt_enable(void);
long plat_is_max_possible_cluster_cpu(void);
long plat_migt_enable(void);

/* plat_common: stock local-BTF forms */
void plat_free_mi_task_struct(void *a);
bool plat_game_check_rt(void *a);
int plat_game_choose_cpu(void *a);
int plat_game_choose_cpu_fastpath(void *a, void *b, void *c);
int plat_game_choose_exclusive_cpus(void *a);
void plat_game_get_ravg_window(void *a);
bool plat_game_should_skip_cpu_rt(void *a, void *b);
bool plat_game_should_skip_migrate(void *a, void *b);
bool plat_game_skip_cpus(void *a);
bool plat_game_skip_cpus_rt(void *a, void *b);
bool plat_game_vip_check(void *a);
void plat_get_group_prefer_cpus(void *a, void *b);
u64 plat_get_group_prefer_util(void *a);
void plat_get_wakeup_info(void *a);
void plat_init_sched_cgroup_id(void *a);
bool plat_is_relaxed_rt(void *a);
void *plat_lookup_related_thread_group(void *a);
void plat_mi_force_update_freq(void *a);
void plat_mi_game_find_energy_hook(void *a, void *b);
void plat_mi_game_schedule(void *a, void *b, void *c);
void plat_mi_game_scheduler_tick(void *a);
void plat_mi_game_task_fork(void *a);
void plat_mi_game_walt_get_indicies(void *a, void *b, void *c, void *d, void *e, void *f);
void plat_mi_set_next_freq(void *a, void *b, void *c, void *d, void *e, void *f, void *g, void *h, void *i, void *j);
long plat_sched_get_group_id(void *a);
int plat_sched_set_group_id(void *a, void *b);
u64 plat_task_util(void *a);
void plat_update_frame_load(void *a, void *b, void *c, void *d, void *e, void *f);
void plat_update_pkg_load(void *a, void *b, void *c, void *d, void *e);
int register_plat_func(void *a, void *b);
int unregister_plat_func(void *a);

#endif
