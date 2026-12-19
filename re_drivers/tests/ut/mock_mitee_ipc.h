/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef UT_MOCK_MITEE_IPC_H
#define UT_MOCK_MITEE_IPC_H
#include <ut_kernel.h>

extern u16 ut_host_vmid;
extern u16 ut_peer_vmid;
extern int ut_get_vmid_fail;
struct ut_scm_call {
	u64 src;
	int dst_count;
	int dst_vmid[2];
	int dst_perm[2];
	phys_addr_t pa;
	size_t size;
};
extern struct ut_scm_call ut_scm_calls[64];
extern int ut_scm_call_count;
extern int ut_scm_fail_call;
extern int ut_scm_fail_next;
extern int ut_scm_fail_alloc_after_call;
extern int ut_share_call_count;
extern int ut_share_fail;
extern u32 ut_share_handle;
extern int ut_acl_n;
extern u16 ut_acl_vmid[2];
extern u8 ut_acl_perms[2];
extern int ut_sgl_n;
extern u64 ut_sgl_ipa;
extern u64 ut_sgl_size;
extern int ut_reclaim_count;
extern u32 ut_reclaim_handles[16];
extern int ut_reclaim_fail;
extern int ut_msgq_register_fail;
extern int ut_msgq_register_count;
extern int ut_msgq_unregister_count;
extern int ut_trigger_vm_status_on_register;
extern u8 ut_register_vm_status;
extern int ut_rm_register_fail;
extern u8 ut_vm_status;
extern int ut_vm_status_err;
extern int ut_vm_status_null;
extern int ut_vm_status_count;
extern int ut_notifier_register_msgq_count;
extern int ut_notifier_register_kthread_count;
extern int ut_vm_status_msgq_count;
extern int ut_vm_status_kthread_count;
extern int ut_register_notifier_count;
extern int ut_unregister_notifier_count;
extern int ut_send_count;
extern size_t ut_send_sizes[64];
extern unsigned long ut_send_flags[64];
extern u64 ut_send_args[64][5];
extern int ut_recv_mode;
extern int ut_recv_custom;
extern u32 ut_recv_type;
extern u32 ut_recv_len;
extern u32 ut_recv_msg_id;
extern u64 ut_recv_args[5];
extern void (*ut_mitee_on_send)(size_t size);
void ut_mitee_mock_reset(void);
#endif
