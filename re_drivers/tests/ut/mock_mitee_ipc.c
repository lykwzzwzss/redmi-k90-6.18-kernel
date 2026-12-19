// SPDX-License-Identifier: GPL-2.0-only
/* Gunyah RM / SCM / msgq mocks for the MiTEE IPC unit test. */
#include <ut_kernel.h>
#include "mock_mitee_ipc.h"

u16 ut_host_vmid = 5;
u16 ut_peer_vmid = 6;
int ut_get_vmid_fail;
struct ut_scm_call ut_scm_calls[64];
int ut_scm_call_count;
int ut_scm_fail_call = -1;
int ut_scm_fail_next;
int ut_scm_fail_alloc_after_call = -1;
int ut_share_call_count;
int ut_share_fail;
u32 ut_share_handle = 0x77;
int ut_acl_n;
u16 ut_acl_vmid[2];
u8 ut_acl_perms[2];
int ut_sgl_n;
u64 ut_sgl_ipa;
u64 ut_sgl_size;
int ut_reclaim_count;
u32 ut_reclaim_handles[16];
int ut_reclaim_fail;
int ut_msgq_register_fail;
int ut_msgq_register_count;
int ut_msgq_unregister_count;
int ut_trigger_vm_status_on_register;
u8 ut_register_vm_status;
int ut_rm_register_fail;
u8 ut_vm_status;
int ut_vm_status_err;
int ut_vm_status_null;
int ut_vm_status_count;
int ut_notifier_register_msgq_count;
int ut_notifier_register_kthread_count;
int ut_vm_status_msgq_count;
int ut_vm_status_kthread_count;
int ut_register_notifier_count;
int ut_unregister_notifier_count;
int ut_send_count;
size_t ut_send_sizes[64];
unsigned long ut_send_flags[64];
u64 ut_send_args[64][5];
int ut_recv_mode;
int ut_recv_custom;
u32 ut_recv_type;
u32 ut_recv_len;
u32 ut_recv_msg_id;
u64 ut_recv_args[5];
void (*ut_mitee_on_send)(size_t size);

void ut_mitee_mock_reset(void)
{
	ut_host_vmid = 5;
	ut_peer_vmid = 6;
	ut_get_vmid_fail = 0;
	memset(ut_scm_calls, 0, sizeof(ut_scm_calls));
	ut_scm_call_count = 0;
	ut_scm_fail_call = -1;
	ut_scm_fail_next = 0;
	ut_scm_fail_alloc_after_call = -1;
	ut_share_call_count = 0;
	ut_share_fail = 0;
	ut_share_handle = 0x77;
	ut_acl_n = 0;
	memset(ut_acl_vmid, 0, sizeof(ut_acl_vmid));
	memset(ut_acl_perms, 0, sizeof(ut_acl_perms));
	ut_sgl_n = 0;
	ut_sgl_ipa = 0;
	ut_sgl_size = 0;
	ut_reclaim_count = 0;
	memset(ut_reclaim_handles, 0, sizeof(ut_reclaim_handles));
	ut_reclaim_fail = 0;
	ut_msgq_register_fail = 0;
	ut_msgq_register_count = 0;
	ut_msgq_unregister_count = 0;
	ut_trigger_vm_status_on_register = 0;
	ut_register_vm_status = 0;
	ut_rm_register_fail = 0;
	ut_vm_status = 0;
	ut_vm_status_err = -EOPNOTSUPP;
	ut_vm_status_null = 0;
	ut_vm_status_count = 0;
	ut_notifier_register_msgq_count = 0;
	ut_notifier_register_kthread_count = 0;
	ut_vm_status_msgq_count = 0;
	ut_vm_status_kthread_count = 0;
	ut_kthread_create_count = 0;
	ut_register_notifier_count = 0;
	ut_unregister_notifier_count = 0;
	ut_send_count = 0;
	memset(ut_send_sizes, 0, sizeof(ut_send_sizes));
	memset(ut_send_flags, 0, sizeof(ut_send_flags));
	memset(ut_send_args, 0, sizeof(ut_send_args));
	ut_recv_mode = 0;
	ut_recv_custom = 0;
	ut_recv_type = 0;
	ut_recv_len = 0;
	ut_recv_msg_id = 0;
	memset(ut_recv_args, 0, sizeof(ut_recv_args));
	ut_alloc_fail_next = 0;
}

int qcom_scm_assign_mem(phys_addr_t mem_addr, size_t mem_sz, u64 *src,
			const struct qcom_scm_vmperm *newvm, unsigned int dest_cnt)
{
	struct ut_scm_call *c;
	unsigned int i;

	if (ut_scm_call_count < (int)ARRAY_SIZE(ut_scm_calls)) {
		c = &ut_scm_calls[ut_scm_call_count];
		c->src = *src;
		c->dst_count = dest_cnt;
		for (i = 0; i < dest_cnt && i < 2; i++) {
			c->dst_vmid[i] = newvm[i].vmid;
			c->dst_perm[i] = newvm[i].perm;
		}
		c->pa = mem_addr;
		c->size = mem_sz;
	}
	if (ut_scm_call_count == ut_scm_fail_call)
		return -EIO;
	if (ut_scm_fail_next) {
		ut_scm_fail_next--;
		return -EIO;
	}
	if (ut_scm_call_count == ut_scm_fail_alloc_after_call)
		ut_alloc_fail_next = 1;
	ut_scm_call_count++;
	return 0;
}

int ghd_rm_get_vmid(enum gh_vm_names vm_name, gh_vmid_t *vmid)
{
	if (ut_get_vmid_fail)
		return -EINVAL;
	*vmid = (vm_name == GH_PRIMARY_VM) ? ut_host_vmid : ut_peer_vmid;
	return 0;
}

int ghd_rm_mem_share(u8 mem_type, u8 flags, gh_label_t label,
		     struct gh_acl_desc *acl_desc, struct gh_sgl_desc *sgl_desc,
		     struct gh_mem_attr_desc *mem_attr_desc,
		     gh_memparcel_handle_t *handle)
{
	(void)mem_type; (void)flags; (void)label; (void)mem_attr_desc;
	ut_share_call_count++;
	ut_acl_n = acl_desc ? (int)acl_desc->n_acl_entries : 0;
	if (acl_desc) {
		ut_acl_vmid[0] = acl_desc->acl_entries[0].vmid;
		ut_acl_perms[0] = acl_desc->acl_entries[0].perms;
		if (ut_acl_n > 1) {
			ut_acl_vmid[1] = acl_desc->acl_entries[1].vmid;
			ut_acl_perms[1] = acl_desc->acl_entries[1].perms;
		}
	}
	ut_sgl_n = sgl_desc ? (int)sgl_desc->n_sgl_entries : 0;
	if (sgl_desc && ut_sgl_n) {
		ut_sgl_ipa = sgl_desc->sgl_entries[0].ipa_base;
		ut_sgl_size = sgl_desc->sgl_entries[0].size;
	}
	if (ut_share_fail)
		return -EIO;
	if (handle)
		*handle = ut_share_handle;
	return 0;
}

int ghd_rm_mem_reclaim(gh_memparcel_handle_t handle, u8 flags)
{
	(void)flags;
	if (ut_reclaim_count < (int)ARRAY_SIZE(ut_reclaim_handles))
		ut_reclaim_handles[ut_reclaim_count] = handle;
	ut_reclaim_count++;
	return ut_reclaim_fail ? -EIO : 0;
}

int gh_rm_register_notifier(struct notifier_block *nb)
{
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;
	ut_register_notifier_count++;
	ut_notifier_register_msgq_count = ut_msgq_register_count;
	ut_notifier_register_kthread_count = ut_kthread_create_count;
	if (ut_rm_register_fail)
		return ut_rm_register_fail;
	if (ut_trigger_vm_status_on_register && nb->notifier_call) {
		memset(&st, 0, sizeof(st));
		st.vmid = ut_peer_vmid;
		st.vm_status = ut_register_vm_status;
		nb->notifier_call(nb, 0x56100008UL, &st);
	}
	return 0;
}
int gh_rm_unregister_notifier(struct notifier_block *nb) { (void)nb; ut_unregister_notifier_count++; return 0; }

struct gh_vm_status {
	u8 vm_status;
	u8 os_status;
	u16 app_status;
} __packed;

static struct gh_vm_status ut_vm_status_obj;

struct gh_vm_status *gh_rm_vm_get_status(gh_vmid_t vmid)
{
	(void)vmid;
	ut_vm_status_count++;
	ut_vm_status_msgq_count = ut_msgq_register_count;
	ut_vm_status_kthread_count = ut_kthread_create_count;
	if (ut_vm_status_null)
		return NULL;
	if (ut_vm_status_err)
		return ERR_PTR(ut_vm_status_err);
	ut_vm_status_obj.vm_status = ut_vm_status;
	ut_vm_status_obj.os_status = 0;
	ut_vm_status_obj.app_status = 0;
	return &ut_vm_status_obj;
}

static int ut_msgq_handle;
void *gh_msgq_register(int label) { (void)label; ut_msgq_register_count++; if (ut_msgq_register_fail) return ERR_PTR(-EIO); return &ut_msgq_handle; }
int gh_msgq_unregister(void *msgq_client_desc) { (void)msgq_client_desc; ut_msgq_unregister_count++; return 0; }
int gh_msgq_send(void *msgq_client_desc, void *buff, size_t size, unsigned long flags)
{
	(void)msgq_client_desc; (void)buff;
	if (ut_send_count < (int)ARRAY_SIZE(ut_send_sizes)) {
		ut_send_sizes[ut_send_count] = size;
		ut_send_flags[ut_send_count] = flags;
		if (size >= 0x50)
			memcpy(ut_send_args[ut_send_count],
			       (const u8 *)buff + 0x28,
			       sizeof(ut_send_args[ut_send_count]));
	}
	ut_send_count++;
	if (ut_mitee_on_send)
		ut_mitee_on_send(size);
	return 0;
}
int gh_msgq_recv(void *msgq_client_desc, void *buff, size_t buff_size,
		 size_t *recv_size, unsigned long flags)
{
	(void)msgq_client_desc; (void)flags;
	if (ut_recv_mode > 0 && buff_size >= 0x50) {
		ut_recv_mode--;
		memset(buff, 0, buff_size);
		*(u64 *)buff = 0x5147534d4f414958ULL; /* "XIAOMSGQ" */
		*(u32 *)((u8 *)buff + 8) = ut_recv_custom ? ut_recv_type : 0;
		*(u32 *)((u8 *)buff + 12) = ut_recv_custom ? ut_recv_len : 0;
		*(u32 *)((u8 *)buff + 16) = 0; /* flags */
		*(u32 *)((u8 *)buff + 20) = ut_recv_custom ? ut_recv_msg_id : 0;
		if (ut_recv_custom)
			memcpy((u8 *)buff + 0x28, ut_recv_args, sizeof(ut_recv_args));
		*recv_size = ut_recv_custom ? 0x50 : 0x28;
		kthread_stop(NULL);
		return 0;
	}
	kthread_stop(NULL);
	return -ENODATA;
}
