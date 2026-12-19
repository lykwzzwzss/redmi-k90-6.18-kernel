// SPDX-License-Identifier: GPL-2.0-only
/*
 * MiTEE registered/vmalloc SHM Gunyah memparcel sharing (SPEC §6.9, U52).
 *
 * The vendor driver routes TEE_IOC_SHM_REGISTER and the TEE_IOC_SHM_ALLOC
 * "mem" (vmalloc) path through mitee_msgq_shm_register(): an SG table is
 * built from the pages, hyp_assign_table() grants host+peer access, a
 * multi-entry gh_sgl_desc is generated, ghd_rm_mem_share() creates the
 * memparcel, and the returned handle is inserted into a locked record table.
 * Unregister/free reverses this with ghd_rm_mem_reclaim(), hyp_assign_table()
 * back to the host, and sg_free_table().
 *
 * M-P1-06: the vendor also sends RPC cmd 5 to MiTEE before reclaiming.  The
 * SHM owns a context reference now, so the normal teardown path still has a
 * valid tee_context for that call.  It is made before ghd_rm_mem_reclaim()
 * and outside all object locks; errors are logged but reclaim still runs.
 *
 * UNVERIFIED U52 (runtime): ghd_rm_mem_share()/hyp_assign_table() behaviour
 * on 6.18, the peer VMID obtained from the DT peer-name, and whether the
 * firmware accepts the handle as the memref identifier can only be tested on
 * a device.  The SGL layout, ACL order, host/peer permissions and rollback
 * mirror the vendor disassembly (SPEC §6.9).
 */
#include "mitee.h"
#include <linux/scatterlist.h>
#include <linux/gunyah/gh_rm_drv.h>
#include <soc/qcom/secure_buffer.h>

/* One handle record per shared SHM; vendor rhashtable equivalent. */
struct mitee_rm_parcel {
	struct list_head node;
	struct mitee_shm *shm;
	struct sg_table *sgt;
	gh_memparcel_handle_t handle;
	u16 host_vmid;
	u16 peer_vmid;
};

static DEFINE_MUTEX(mitee_rm_lock);
static LIST_HEAD(mitee_rm_handles);

static struct mitee_rm_parcel *
mitee_rm_lookup_locked(struct mitee_shm *shm)
{
	struct mitee_rm_parcel *parcel;

	list_for_each_entry(parcel, &mitee_rm_handles, node) {
		if (parcel->shm == shm)
			return parcel;
	}
	return NULL;
}

static int mitee_rm_assign_peer(struct sg_table *sgt, u16 host, u16 peer)
{
	u32 src = host;
	int dst[2] = { host, peer };
	int perms[2] = { GH_RM_ACL_R | GH_RM_ACL_W,
			 GH_RM_ACL_R | GH_RM_ACL_W };

	return hyp_assign_table(sgt, &src, 1, dst, perms, 2);
}

static int mitee_rm_reclaim_host(struct sg_table *sgt, u16 host, u16 peer)
{
	u32 src[2] = { host, peer };
	int dst = host;
	int perm = PERM_READ | PERM_WRITE | PERM_EXEC; /* vendor value 7 */

	return hyp_assign_table(sgt, src, ARRAY_SIZE(src), &dst, &perm, 1);
}

static void mitee_rm_reclaim_parcel(struct mitee_rm_parcel *parcel)
{
	int rc;

	if (parcel->shm)
		WRITE_ONCE(parcel->shm->sec_handle, 0);
	rc = ghd_rm_mem_reclaim(parcel->handle, 0);
	if (rc)
		pr_warn("mitee_dlkm: mem_reclaim: failed with 0x%x %d\n",
			parcel->handle, rc);
	rc = mitee_rm_reclaim_host(parcel->sgt, parcel->host_vmid,
				   parcel->peer_vmid);
	if (rc)
		pr_warn("mitee_dlkm: hyp_assign_table reclaim failed rc=%d\n", rc);
	sg_free_table(parcel->sgt);
	kfree(parcel->sgt);
	kfree(parcel);
}

int mitee_shm_rm_register(struct mitee_shm *shm)
{
	struct sg_table *sgt;
	struct gh_sgl_desc *sgl;
	struct gh_acl_desc *acl;
	struct mitee_rm_parcel *parcel;
	struct scatterlist *sg;
	gh_memparcel_handle_t handle = 0;
	u16 host, peer;
	u32 nents;
	int rc, i;

	if (!shm || !shm->pages || !shm->nr_pages)
		return -EINVAL;

	mutex_lock(&mitee_rm_lock);
	if (mitee_rm_lookup_locked(shm)) {
		mutex_unlock(&mitee_rm_lock);
		return 0;
	}
	mutex_unlock(&mitee_rm_lock);

	rc = mitee_ipc_get_peer_vmids(&host, &peer);
	if (rc)
		return rc;

	sgt = kzalloc(sizeof(*sgt), GFP_KERNEL);
	if (!sgt)
		return -ENOMEM;
	rc = sg_alloc_table_from_pages_segment(sgt, shm->pages, shm->nr_pages,
						0,
						(unsigned long)shm->nr_pages << PAGE_SHIFT,
						0xffffffffU, GFP_KERNEL);
	if (rc)
		goto err_free_sgt;
	nents = sgt->nents;
	if (!nents) {
		rc = -ENOMEM;
		goto err_free_table;
	}

	/* The vendor logs an assign failure but continues to share. */
	rc = mitee_rm_assign_peer(sgt, host, peer);
	if (rc)
		pr_warn_ratelimited("mitee_dlkm: hyp_assign_table mem failed with err=%d\n",
				     rc);

	acl = kzalloc(struct_size(acl, acl_entries, 2), GFP_KERNEL);
	sgl = kzalloc(struct_size(sgl, sgl_entries, nents), GFP_KERNEL);
	if (!acl || !sgl) {
		kfree(acl);
		kfree(sgl);
		rc = -ENOMEM;
		goto err_unassign;
	}

	acl->n_acl_entries = 2;
	acl->acl_entries[0].vmid = host;
	acl->acl_entries[0].perms = GH_RM_ACL_R | GH_RM_ACL_W;
	acl->acl_entries[1].vmid = peer;
	acl->acl_entries[1].perms = GH_RM_ACL_R | GH_RM_ACL_W;
	sgl->n_sgl_entries = nents;
	i = 0;
	for_each_sg(sgt->sgl, sg, nents, i) {
		/* page_to_phys() is the 6.18 equivalent of the vendor
		 * sgt_to_gh_sgl_desc() address expression. */
		sgl->sgl_entries[i].ipa_base = page_to_phys(sg_page(sg)) +
						  sg->offset;
		sgl->sgl_entries[i].size = sg->length;
	}

	rc = ghd_rm_mem_share(GH_RM_MEM_TYPE_NORMAL, 0, 0, acl, sgl, NULL,
			      &handle);
	kfree(acl);
	kfree(sgl);
	if (rc) {
		pr_warn("mitee_dlkm: mitee msgq shared memory failed with rc 0x%x\n",
			rc);
		if (handle)
			ghd_rm_mem_reclaim(handle, 0);
		goto err_unassign;
	}

	parcel = kzalloc(sizeof(*parcel), GFP_KERNEL);
	if (!parcel) {
		rc = -ENOMEM;
		goto err_reclaim;
	}
	parcel->shm = shm;
	parcel->sgt = sgt;
	parcel->handle = handle;
	parcel->host_vmid = host;
	parcel->peer_vmid = peer;

	mutex_lock(&mitee_rm_lock);
	if (mitee_rm_lookup_locked(shm)) {
		mutex_unlock(&mitee_rm_lock);
		kfree(parcel);
		rc = -EEXIST;
		goto err_reclaim;
	}
	WRITE_ONCE(shm->sec_handle, handle);
	list_add_tail(&parcel->node, &mitee_rm_handles);
	mutex_unlock(&mitee_rm_lock);

	return 0;

err_reclaim:
	if (handle)
		ghd_rm_mem_reclaim(handle, 0);
err_unassign:
	{
		int rrc = mitee_rm_reclaim_host(sgt, host, peer);

		if (rrc)
			pr_warn("mitee_dlkm: hyp_assign_table rollback failed rc=%d\n",
				rrc);
	}
err_free_table:
	sg_free_table(sgt);
	kfree(sgt);
	return rc;
err_free_sgt:
	kfree(sgt);
	return rc;
}

void mitee_shm_rm_unregister(struct mitee_shm *shm)
{
	struct mitee_rm_parcel *parcel;

	if (!shm)
		return;
	mutex_lock(&mitee_rm_lock);
	parcel = mitee_rm_lookup_locked(shm);
	if (parcel)
		list_del_init(&parcel->node);
	mutex_unlock(&mitee_rm_lock);
	if (!parcel)
		return;
	mitee_rm_reclaim_parcel(parcel);
}

/* M-P1-06: tell MiTEE to drop its memref before Linux reclaims the parcel.
 * Mirrors vendor mitee_msgq_shm_unregister (decomp 4034-4064): cmd=5,
 * one param with attr=5 and c=handle.  The vendor continues reclaim even if
 * the RPC fails, so this is best-effort. */
void mitee_shm_rm_notify_free(struct mitee_shm *shm, struct mitee_ctx *ctx)
{
	struct mitee_msg_arg *arg;
	struct mitee_msg_param *p;
	int rc;

	if (!shm || !ctx || ctx->supp || !shm->sec_handle)
		return;
	if (!mitee_ipc_ready())
		return;
	arg = kzalloc(0x40, GFP_KERNEL);
	if (!arg)
		return;
	arg->cmd = 5;
	arg->num_params = 1;
	p = (struct mitee_msg_param *)(arg + 1);
	p[0].attr = 5;
	p[0].c = shm->sec_handle;
	rc = mitee_do_call_with_arg(ctx, arg);
	if (rc)
		pr_warn("mitee_dlkm: Unregister SHM id 0x%x rc %d\n",
			shm->sec_handle, rc);
	kfree(arg);
}

void mitee_shm_rm_cleanup(void)
{
	struct mitee_rm_parcel *parcel;

	for (;;) {
		mutex_lock(&mitee_rm_lock);
		if (list_empty(&mitee_rm_handles)) {
			mutex_unlock(&mitee_rm_lock);
			break;
		}
		parcel = list_first_entry(&mitee_rm_handles,
					  struct mitee_rm_parcel, node);
		list_del_init(&parcel->node);
		mutex_unlock(&mitee_rm_lock);
		mitee_rm_reclaim_parcel(parcel);
	}
}
