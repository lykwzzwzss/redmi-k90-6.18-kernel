// SPDX-License-Identifier: GPL-2.0-only
/*
 * MiTEE <-> Linux message queue transport (SPEC §6).
 *
 * Implements the "xiaomi,mitee-hlos-ipc" platform driver on top of the
 * QTI Gunyah gh_msgq / gh_rm APIs, the 0x50-byte message header, the
 * asynchronous/fastcall reply demultiplexer and the VM handshake.
 * The vendor implementation never unregisters the notifier/msgq and
 * never stops its receive thread; this clean version does, and it bounds
 * every completion wait with a timeout.
 */
#include "mitee.h"
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/dma-mapping.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/sched.h>
#include <linux/build_bug.h>
#include <linux/firmware/qcom/qcom_scm.h>
#include <linux/gunyah/gh_msgq.h>
#include <linux/gunyah/gh_rm_drv.h>

#define MITEE_MSG_MAGIC		0x5147534d4f414958ULL	/* "XIAOMSGQ" */
#define MITEE_MSGQ_LABEL	5	/* hard-coded in vendor (UNVERIFIED U12) */
#define MITEE_IPC_TIMEOUT_JIFFIES	msecs_to_jiffies(10000)
#define MITEE_IPC_RING_SIZE	32
#define MITEE_IPC_RECV_BUF	0xf0
#define MITEE_IPC_SHARED_FALLBACK	SZ_4M

struct mitee_ipc_msg {
	u64 magic;
	u32 type;
	u32 len;
	u32 flags;
	u32 msg_id;
	u64 reserved[2];
	u64 arg[5];
};

static_assert(sizeof(struct mitee_ipc_msg) == 0x50,
	      "mitee_ipc_msg wire size must be 0x50");
static_assert(offsetof(struct mitee_ipc_msg, arg) == 0x28,
	      "mitee_ipc_msg arg must start at offset 0x28");

struct mitee_resp_ring {
	u64 entries[MITEE_IPC_RING_SIZE][5];
	u32 head;
	u32 tail;
	u32 size;
	u32 active_gen;		/* 0 when no ring round_trip is waiting */
	spinlock_t lock;
	struct completion comp;
};

struct mitee_fastcall_state {
	u64 val[5];
	u32 flag;
	u32 active_gen;		/* 0 when no fastcall round_trip is waiting */
	spinlock_t lock;
	struct completion comp;
};

struct mitee_ipc {
	struct device *dev;
	bool present;
	u32 label;
	bool master;
	u32 peer_name;
	u16 host_vmid;
	u16 peer_vmid;
	phys_addr_t shared_pa;
	size_t shared_size;
	phys_addr_t res_start;
	phys_addr_t res_end;
	void *dma_va;
	gh_memparcel_handle_t static_handle;
	bool static_scm_restore_pending;	/* reclaim done, SCM restore retry pending */
	u32 vm_state;
	struct mutex state_lock;
	struct notifier_block rm_nb;
	bool nb_registered;
	void *msgq_handle;
	struct task_struct *recv_task;
	bool exiting;
	struct mitee_resp_ring ring;
	struct mitee_fastcall_state fastcall;
	struct mutex rt_lock;
	u32 next_gen;		/* request generation, only used under rt_lock */
	u64 msgq_pa;
	u64 msgq_size;
	gh_memparcel_handle_t msgq_handle_id;
	bool queue_scm_restore_pending;	/* reclaim done, SCM restore retry pending */
	u32 msgq_label;
};

static struct mitee_ipc *g_ipc;

static int mitee_ipc_get_vmids(struct mitee_ipc *ipc)
{
	u16 vmid;
	int rc;

	rc = ghd_rm_get_vmid(GH_PRIMARY_VM, &vmid);
	if (rc || vmid == GH_VMID_INVAL)
		return -EINVAL;
	ipc->host_vmid = vmid;
	rc = ghd_rm_get_vmid((enum gh_vm_names)ipc->peer_name, &vmid);
	if (rc || vmid == GH_VMID_INVAL)
		return -EINVAL;
	ipc->peer_vmid = vmid;
	return 0;
}

/* U52: peer VMIDs used by registered/vmalloc SHM memparcel sharing. */
int mitee_ipc_get_peer_vmids(u16 *host, u16 *peer)
{
	struct mitee_ipc *ipc = g_ipc;

	if (!host || !peer)
		return -EINVAL;
	if (!ipc || !ipc->present)
		return -ENODEV;
	if (mitee_ipc_get_vmids(ipc))
		return -EINVAL;
	*host = ipc->host_vmid;
	*peer = ipc->peer_vmid;
	return 0;
}

/* Restore host-only ownership of a range that was shared with the peer. */
static int mitee_ipc_restore_scm(struct mitee_ipc *ipc, phys_addr_t pa,
				 size_t size)
{
	struct qcom_scm_vmperm dst;
	u64 src;
	int rc;

	if (mitee_ipc_get_vmids(ipc)) {
		dev_err(ipc->dev,
			"mitee msgq: cannot resolve VMIDs, refusing to restore SCM permissions for %pa+%zu\n",
			&pa, size);
		return -EINVAL;
	}
	src = BIT_ULL(ipc->host_vmid) | BIT_ULL(ipc->peer_vmid);
	dst.vmid = ipc->host_vmid;
	dst.perm = 7;
	rc = qcom_scm_assign_mem(pa, size, &src, &dst, 1);
	if (rc)
		dev_err(ipc->dev, "mitee msgq: SCM permission restore failed for %pa+%zu: %d\n",
			&pa, size, rc);
	return rc;
}

/* Share a physically contiguous range with host+peer over Gunyah RM. */
static int mitee_ipc_share_mem(struct mitee_ipc *ipc, phys_addr_t pa,
			       size_t size, gh_label_t label,
			       gh_memparcel_handle_t *handle)
{
	struct gh_acl_desc *acl;
	struct gh_sgl_desc *sgl;
	struct qcom_scm_vmperm dst[2];
	u64 src;
	int rc;

	if (mitee_ipc_get_vmids(ipc)) {
		dev_err(ipc->dev, "mitee msgq: cannot resolve VMIDs for sharing %pa+%zu\n",
			&pa, size);
		return -EINVAL;
	}
	/* M-P0-07: the initial handout source is host-only; only the
	 * destination grants the peer read/write access. */
	src = BIT_ULL(ipc->host_vmid);
	dst[0].vmid = ipc->host_vmid;
	dst[0].perm = GH_RM_ACL_R | GH_RM_ACL_W;
	dst[1].vmid = ipc->peer_vmid;
	dst[1].perm = GH_RM_ACL_R | GH_RM_ACL_W;
	rc = qcom_scm_assign_mem(pa, size, &src, dst, ARRAY_SIZE(dst));
	if (rc)
		return rc;

	acl = kzalloc(struct_size(acl, acl_entries, 2), GFP_KERNEL);
	sgl = kzalloc(struct_size(sgl, sgl_entries, 1), GFP_KERNEL);
	if (!acl || !sgl) {
		kfree(acl);
		kfree(sgl);
		rc = -ENOMEM;
		goto err_restore;
	}
	acl->n_acl_entries = 2;
	acl->acl_entries[0].vmid = ipc->host_vmid;
	acl->acl_entries[0].perms = GH_RM_ACL_R | GH_RM_ACL_W;
	acl->acl_entries[1].vmid = ipc->peer_vmid;
	acl->acl_entries[1].perms = GH_RM_ACL_R | GH_RM_ACL_W;
	sgl->n_sgl_entries = 1;
	sgl->sgl_entries[0].ipa_base = pa;
	sgl->sgl_entries[0].size = size;

	rc = ghd_rm_mem_share(GH_RM_MEM_TYPE_NORMAL, 0, label, acl, sgl, NULL,
			      handle);
	if (rc) {
		dev_err(ipc->dev, "mitee msgq: mem_share failed for %pa+%zu: %d\n",
			&pa, size, rc);
	}
	kfree(acl);
	kfree(sgl);
	if (!rc)
		return 0;

err_restore:
	{
		int rrc = mitee_ipc_restore_scm(ipc, pa, size);

		if (rrc)
			dev_err(ipc->dev, "mitee msgq: sharing rollback failed: %d\n",
				rrc);
	}
	return rc;
}

static int mitee_ipc_unshare_static(struct mitee_ipc *ipc)
{
	u64 src;
	struct qcom_scm_vmperm dst;
	int rrc;

	if (!ipc->static_handle && !ipc->static_scm_restore_pending)
		return 0;
	if (mitee_ipc_get_vmids(ipc)) {
		dev_err(ipc->dev,
			"mitee msgq: cannot resolve VMIDs; refusing to reclaim static memory\n");
		return -EINVAL;
	}
	if (ipc->static_handle) {
		rrc = ghd_rm_mem_reclaim(ipc->static_handle, 0);
		if (rrc) {
			dev_err(ipc->dev, "mitee msgq: static mem_reclaim failed: %d\n", rrc);
			return rrc;
		}
		ipc->static_handle = 0;
	}
	/* R-P1-01: the memparcel is gone, but the SCM permission restore is
	 * a separate operation.  Remember that it is still pending so a later
	 * call can retry the assign without trying to reclaim the dead handle. */
	ipc->static_scm_restore_pending = true;
	src = BIT_ULL(ipc->host_vmid) | BIT_ULL(ipc->peer_vmid);
	dst.vmid = ipc->host_vmid;
	dst.perm = 7;
	rrc = qcom_scm_assign_mem(ipc->shared_pa, ipc->shared_size, &src, &dst, 1);
	if (rrc) {
		dev_err(ipc->dev, "mitee msgq: static SCM permission restore failed: %d\n",
			rrc);
		return rrc;
	}
	ipc->static_scm_restore_pending = false;
	return 0;
}

static int mitee_ipc_unshare_queue(struct mitee_ipc *ipc)
{
	u64 src;
	struct qcom_scm_vmperm dst;
	int rrc;

	if (!ipc->msgq_handle_id && !ipc->queue_scm_restore_pending)
		return 0;
	if (mitee_ipc_get_vmids(ipc)) {
		dev_err(ipc->dev,
			"mitee msgq: cannot resolve VMIDs; refusing to reclaim queue memory\n");
		return -EINVAL;
	}
	if (ipc->msgq_handle_id) {
		rrc = ghd_rm_mem_reclaim(ipc->msgq_handle_id, 0);
		if (rrc) {
			dev_err(ipc->dev, "mitee msgq: queue mem_reclaim failed: %d\n", rrc);
			return rrc;
		}
		ipc->msgq_handle_id = 0;
	}
	if (ipc->msgq_pa && ipc->msgq_size) {
		/* R-P1-01: see mitee_ipc_unshare_static(). */
		ipc->queue_scm_restore_pending = true;
		src = BIT_ULL(ipc->host_vmid) | BIT_ULL(ipc->peer_vmid);
		dst.vmid = ipc->host_vmid;
		dst.perm = 7;
		rrc = qcom_scm_assign_mem(ipc->msgq_pa, ipc->msgq_size, &src, &dst, 1);
		if (rrc) {
			dev_err(ipc->dev, "mitee msgq: queue SCM permission restore failed: %d\n",
				rrc);
			return rrc;
		}
		ipc->queue_scm_restore_pending = false;
	} else if (ipc->queue_scm_restore_pending) {
		/* A previous attempt had a range and failed; without the range
		 * we cannot safely finish the restore.  Keep the pending bit. */
		dev_err(ipc->dev, "mitee msgq: queue range missing for pending SCM restore\n");
		return -EINVAL;
	}
	return 0;
}

static void mitee_ipc_send_raw(struct mitee_ipc *ipc,
			       const struct mitee_ipc_msg *msg, size_t len)
{
	int rc;

	if (!ipc->msgq_handle || IS_ERR(ipc->msgq_handle))
		return;
	rc = gh_msgq_send(ipc->msgq_handle, (void *)msg, len, 0);
	if (rc)
		dev_err(ipc->dev, "mitee msgq: send failed with %d", rc);
}

static void mitee_ipc_handshake_msg1(struct mitee_ipc *ipc)
{
	struct mitee_ipc_msg msg;
	gh_memparcel_handle_t handle = 0;
	int rc;

	if (ipc->msgq_handle_id || ipc->queue_scm_restore_pending) {
		/* Never overwrite a stale queue handle: that would leak the old
		 * memparcel and keep the peer's old mapping alive.  A pending
		 * SCM restore from an earlier failed attempt is retried here. */
		rc = mitee_ipc_unshare_queue(ipc);
		if (rc) {
			dev_err(ipc->dev,
				"mitee msgq: stale queue share cleanup failed: %d\n",
				rc);
			return;
		}
	}
	memset(&msg, 0, sizeof(msg));
	msg.magic = MITEE_MSG_MAGIC;
	msg.type = 2;
	msg.len = 0x28;
	msg.flags = 0x8000;
	msg.arg[0] = 5;
	msg.arg[1] = ipc->shared_pa;
	msg.arg[2] = SZ_2M;
	msg.arg[3] = ipc->static_handle;
	msg.arg[4] = ipc->label;
	mitee_ipc_send_raw(ipc, &msg, 0x50);

	/* Vendor delays 0x147aeb8 __const_udelay() ticks here (UNVERIFIED). */
	usleep_range(5000, 6000);

	rc = mitee_ipc_share_mem(ipc, ipc->msgq_pa, ipc->msgq_size, 0, &handle);
	if (rc)
		dev_err(ipc->dev, "mitee msgq: share queue failed with %d", rc);
	else
		ipc->msgq_handle_id = handle;

	memset(&msg, 0, sizeof(msg));
	msg.magic = MITEE_MSG_MAGIC;
	msg.type = 2;
	msg.len = 0x28;
	msg.flags = 0x8000;
	msg.arg[0] = 0x0c;
	msg.arg[1] = ipc->msgq_pa;
	msg.arg[2] = ipc->msgq_size;
	msg.arg[3] = handle;
	msg.arg[4] = 0;
	mitee_ipc_send_raw(ipc, &msg, sizeof(msg));
}

/*
 * Receive thread: handshake requests (type 0), asynchronous replies
 * (type 4) and fastcall replies (type 5).  Uses non-blocking receive with
 * a short sleep so that kthread_stop() can always make progress
 * (UNVERIFIED: GH_MSGQ_NONBLOCK support in this Gunyah build).
 */
static int mitee_ipc_recv_thread(void *data)
{
	struct mitee_ipc *ipc = data;
	struct mitee_ipc_msg msg;
	u8 *buf;
	size_t size;
	int rc;

	buf = kzalloc(MITEE_IPC_RECV_BUF, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	while (!kthread_should_stop()) {
		if (READ_ONCE(ipc->exiting))
			break;
		memset(buf, 0, MITEE_IPC_RECV_BUF);
		size = 0;
		rc = gh_msgq_recv(ipc->msgq_handle, buf, MITEE_IPC_RECV_BUF,
				  &size, GH_MSGQ_NONBLOCK);
		if (rc || !size) {
			if (rc && rc != -EAGAIN && rc != -EWOULDBLOCK &&
			    rc != -ENODATA)
				dev_warn(ipc->dev,
					 "mitee msgq: recv failed with %d", rc);
			msleep(2);
			continue;
		}
		if (size > MITEE_IPC_RECV_BUF) {
			dev_err(ipc->dev, "mitee msgq: oversized message %zu", size);
			continue;
		}
		memset(&msg, 0, sizeof(msg));
		memcpy(&msg, buf, min_t(size_t, size, sizeof(msg)));
		if (msg.magic != MITEE_MSG_MAGIC) {
			pr_err("mitee msgq: data magic num is wrong!");
			continue;
		}
		if (msg.len > MITEE_IPC_RECV_BUF) {
			pr_err("mitee msgq: data length is too long!");
			continue;
		}
		switch (msg.type) {
		case 0:
			/* Serialize every state transition with the RM notifier so a
			 * late VM event cannot race a handshake and jump the state
			 * backwards.  Only accept the next expected message for the
			 * current state, and never acknowledge before the static range
			 * was actually shared. */
			mutex_lock(&ipc->state_lock);
			if (READ_ONCE(ipc->exiting))
				goto unlock_handshake;
			if (msg.len != 0) {
				pr_err("mitee msgq: incorrect msg length");
				goto unlock_handshake;
			}
			switch (msg.msg_id) {
			case 0:
				if (!ipc->static_handle ||
				    READ_ONCE(ipc->vm_state) != 1) {
					pr_err("mitee msgq: unexpected handshake msg_id 0 in state %u\n",
					       READ_ONCE(ipc->vm_state));
					break;
				}
				msg.flags |= 0x8000;
				mitee_ipc_send_raw(ipc, &msg, 0x28);
				WRITE_ONCE(ipc->vm_state, 2);
				break;
			case 1:
				if (!ipc->static_handle ||
				    READ_ONCE(ipc->vm_state) != 2) {
					pr_err("mitee msgq: unexpected handshake msg_id 1 in state %u\n",
					       READ_ONCE(ipc->vm_state));
					break;
				}
				msg.flags |= 0x8000;
				mitee_ipc_handshake_msg1(ipc);
				break;
			case 2:
				if (!ipc->static_handle || !ipc->msgq_handle_id ||
				    READ_ONCE(ipc->vm_state) != 2) {
					pr_err("mitee msgq: unexpected handshake msg_id 2 in state %u\n",
					       READ_ONCE(ipc->vm_state));
					break;
				}
				WRITE_ONCE(ipc->vm_state, 3);
				break;
			default:
				pr_err("mitee msgq: unknown msg_id 0x%x",
				       msg.msg_id);
				break;
			}
unlock_handshake:
			mutex_unlock(&ipc->state_lock);
			break;
		case 1:
			pr_err("mitee msgq: warining, should not reach here ");
			break;
		case 4: {
			unsigned long flags;
			u32 head, tail;
			bool push = false;

			if (msg.len != 0x28) {
				pr_err("mitee msgq: incorrect data size for reply");
				break;
			}
			spin_lock_irqsave(&ipc->ring.lock, flags);
			/* M-P1-02: no ring request is waiting, so this is a late
			 * response (or an unsolicited one); drop it. */
			if (!ipc->ring.active_gen) {
				spin_unlock_irqrestore(&ipc->ring.lock, flags);
				break;
			}
			head = ipc->ring.head;
			tail = ipc->ring.tail;
			if ((head + 1) % ipc->ring.size != tail) {
				memcpy(ipc->ring.entries[head], msg.arg,
				       sizeof(msg.arg));
				ipc->ring.head = (head + 1) % ipc->ring.size;
				push = true;
			} else {
				pr_err("mitee msgq: recv_queue is full");
			}
			spin_unlock_irqrestore(&ipc->ring.lock, flags);
			if (push)
				complete(&ipc->ring.comp);
			break;
		}
		case 5: {
			unsigned long flags;
			bool store = false;

			if (msg.len != 0x28) {
				pr_err("mitee msgq: incorrect data size for fastcall reply");
				break;
			}
			spin_lock_irqsave(&ipc->fastcall.lock, flags);
			/* M-P1-02: drop a reply that arrives while no fastcall
			 * request is outstanding. */
			if (!ipc->fastcall.active_gen) {
				spin_unlock_irqrestore(&ipc->fastcall.lock, flags);
				break;
			}
			if (!ipc->fastcall.flag) {
				memcpy(ipc->fastcall.val, msg.arg,
				       sizeof(msg.arg));
				ipc->fastcall.flag = 1;
				store = true;
			} else {
				pr_err("mitee msgq: recv_queue is full");
			}
			spin_unlock_irqrestore(&ipc->fastcall.lock, flags);
			if (store)
				complete(&ipc->fastcall.comp);
			break;
		}
		default:
			pr_err("mitee msgq: unknown msg type from mitee %x",
			       msg.type);
			break;
		}
	}
	kfree(buf);
	return 0;
}

/* Drop all in-flight reply state after the peer VM reset.  Completing both
 * waiters makes a waiting round_trip return immediately instead of sleeping
 * until its timeout; active_gen==0 makes the stale completion fail. */
static void mitee_ipc_reset_channels(struct mitee_ipc *ipc)
{
	unsigned long flags;

	spin_lock_irqsave(&ipc->ring.lock, flags);
	ipc->ring.head = 0;
	ipc->ring.tail = 0;
	ipc->ring.active_gen = 0;
	spin_unlock_irqrestore(&ipc->ring.lock, flags);
	spin_lock_irqsave(&ipc->fastcall.lock, flags);
	ipc->fastcall.flag = 0;
	ipc->fastcall.active_gen = 0;
	memset(ipc->fastcall.val, 0, sizeof(ipc->fastcall.val));
	spin_unlock_irqrestore(&ipc->fastcall.lock, flags);
	complete(&ipc->ring.comp);
	complete(&ipc->fastcall.comp);
}

static void mitee_ipc_vm_down_locked(struct mitee_ipc *ipc)
{
	int rc;

	rc = mitee_ipc_unshare_queue(ipc);
	if (rc)
		dev_err(ipc->dev, "mitee msgq: queue unshare failed: %d", rc);
	rc = mitee_ipc_unshare_static(ipc);
	if (rc)
		dev_err(ipc->dev, "mitee msgq: static unshare failed: %d", rc);
	WRITE_ONCE(ipc->vm_state, 0);
	mitee_ipc_reset_channels(ipc);
}

/* Share the static range for a new VM instance and enter handshake state 1.
 * A duplicate READY/RUNNING while a handshake is already established
 * (state >= 1) is a no-op: re-sharing it would invalidate the live peer
 * mapping.  A state-0 entry must still retry cleanup left by a previous
 * failed unshare/reclaim before sharing the static range.
 *
 * R-P1-04: RM status events may only prepare static sharing.  They must not
 * set vm_state 2/3: state 3 is reserved for the private msg_id 0/1/2
 * handshake after both the static and queue memparcels were shared.  A late
 * RUNNING observation therefore leaves the IPC fail-closed (not ready) until
 * the firmware actually starts and completes the handshake. */
static int mitee_ipc_vm_up_locked(struct mitee_ipc *ipc)
{
	u32 state;
	int rc;

	if (READ_ONCE(ipc->exiting))
		return -ESHUTDOWN;
	state = READ_ONCE(ipc->vm_state);
	if (state >= 1)
		return 0;
	/* R-P1-01/R-P1-03: retry cleanup left by the previous VM instance, but
	 * keep going if only the queue cleanup fails; the handshake retries it. */
	if (ipc->msgq_handle_id || ipc->queue_scm_restore_pending) {
		rc = mitee_ipc_unshare_queue(ipc);
		if (rc)
			dev_err(ipc->dev,
				"mitee msgq: stale queue share cleanup failed: %d\n",
				rc);
	}
	if (ipc->static_handle || ipc->static_scm_restore_pending) {
		rc = mitee_ipc_unshare_static(ipc);
		if (rc) {
			dev_err(ipc->dev,
				"mitee msgq: stale static share cleanup failed: %d\n",
				rc);
			return rc;
		}
	}
	rc = mitee_ipc_share_mem(ipc, ipc->shared_pa, ipc->shared_size,
				 ipc->label, &ipc->static_handle);
	if (rc) {
		dev_err(ipc->dev, "mitee msgq: failed to share memory: %d", rc);
		return rc;
	}
	WRITE_ONCE(ipc->vm_state, 1);
	return 0;
}

/* Query the current RM VM state on probe.  The notifier only delivers future
 * transitions, so a module loaded after the VM booted would otherwise never
 * share the static range.  R-P1-04: RUNNING is treated like READY here; only
 * the private handshake may raise vm_state to 3. */
static void mitee_ipc_query_vm_status(struct mitee_ipc *ipc)
{
	struct gh_vm_status *st;
	int rc;

	mutex_lock(&ipc->state_lock);
	if (READ_ONCE(ipc->exiting) || mitee_ipc_get_vmids(ipc))
		goto out_unlock;
	st = gh_rm_vm_get_status(ipc->peer_vmid);
	if (IS_ERR_OR_NULL(st)) {
		rc = IS_ERR(st) ? PTR_ERR(st) : -ENODATA;
		if (rc != -EOPNOTSUPP && rc != -ENODEV)
			dev_warn(ipc->dev,
				 "mitee msgq: vm status query failed: %d\n", rc);
		goto out_unlock;
	}
	switch (st->vm_status) {
	case GH_RM_VM_STATUS_READY:
		mitee_ipc_vm_up_locked(ipc);
		break;
	case GH_RM_VM_STATUS_RUNNING:
		/* R-P1-04: do not bypass msg_id 0/1/2 after a late load. */
		mitee_ipc_vm_up_locked(ipc);
		break;
	case GH_RM_VM_STATUS_RESET:
	case GH_RM_VM_STATUS_INIT_FAILED:
	case GH_RM_VM_STATUS_EXITED:
	case GH_RM_VM_STATUS_RESET_FAILED:
		mitee_ipc_vm_down_locked(ipc);
		break;
	default:
		break;
	}
out_unlock:
	mutex_unlock(&ipc->state_lock);
}

static int mitee_ipc_rm_notify(struct notifier_block *nb,
			       unsigned long event, void *data)
{
	struct mitee_ipc *ipc = container_of(nb, struct mitee_ipc, rm_nb);
	struct {
		u16 vmid;
		u16 reserved;
		u8 vm_status;
		u8 os_status;
		u16 app_status;
	} st;

	if (event != GH_RM_NOTIF_VM_STATUS || !data)
		return NOTIFY_OK;
	memcpy(&st, data, sizeof(st));
	mutex_lock(&ipc->state_lock);
	if (READ_ONCE(ipc->exiting))
		goto out_unlock;
	if (mitee_ipc_get_vmids(ipc) || st.vmid != ipc->peer_vmid)
		goto out_unlock;
	switch (st.vm_status) {
	case GH_RM_VM_STATUS_READY:
		mitee_ipc_vm_up_locked(ipc);
		break;
	case GH_RM_VM_STATUS_RUNNING:
		/* R-P1-04: RUNNING may share static memory but never completes
		 * the handshake or raises an in-progress handshake to 3. */
		mitee_ipc_vm_up_locked(ipc);
		break;
	case GH_RM_VM_STATUS_RESET:
	case GH_RM_VM_STATUS_INIT_FAILED:
	case GH_RM_VM_STATUS_EXITED:
	case GH_RM_VM_STATUS_RESET_FAILED:
		mitee_ipc_vm_down_locked(ipc);
		break;
	default:
		break;
	}
out_unlock:
	mutex_unlock(&ipc->state_lock);
	return NOTIFY_OK;
}

bool mitee_ipc_present(void)
{
	return g_ipc && g_ipc->present;
}

bool mitee_ipc_ready(void)
{
	/* R-P1-04: vm_state 3 is only reachable through the private msg_id
	 * 0/1/2 handshake.  Also require both memparcel handles so a partial or
	 * corrupted state can never open the TEE call gate. */
	return g_ipc && g_ipc->present && READ_ONCE(g_ipc->vm_state) == 3 &&
	       READ_ONCE(g_ipc->static_handle) &&
	       READ_ONCE(g_ipc->msgq_handle_id);
}

int mitee_ipc_round_trip(u64 args[5])
{
	struct mitee_ipc *ipc = g_ipc;
	struct mitee_ipc_msg msg;
	unsigned long timeout;
	u32 cmd, gen;
	int rc = 0;

	if (!ipc || !ipc->present || !args)
		return -ENODEV;
	cmd = (u32)args[0];
	if (cmd == 0x0a) {
		args[0] = ipc->shared_pa;
		args[1] = SZ_2M;
		args[2] = 1;
		return 0;
	}
	if (cmd == 0x0b) {
		if (ipc->shared_size <= SZ_2M)
			return -EINVAL;
		args[0] = ipc->shared_pa + SZ_2M;
		args[1] = ipc->shared_size - SZ_2M;
		return 0;
	}
	if (cmd == 0x0c) {
		ipc->msgq_pa = args[1];
		ipc->msgq_size = args[2];
		ipc->msgq_label = 0;
		return 0;
	}
	if (READ_ONCE(ipc->vm_state) < 2)
		return -EAGAIN;

	mutex_lock(&ipc->rt_lock);
	memset(&msg, 0, sizeof(msg));
	msg.magic = MITEE_MSG_MAGIC;
	msg.flags = 0x8000;
	msg.len = 0x28;
	if ((s32)cmd < 0) {
		unsigned long flags;
		u32 head, tail;

		msg.type = 3;
		memcpy(msg.arg, args, sizeof(msg.arg));
		gen = ++ipc->next_gen;
		if (!gen)
			gen = ++ipc->next_gen;
		/* M-P1-02: discard any stale replies and arm a new request
		 * generation before sending. */
		spin_lock_irqsave(&ipc->ring.lock, flags);
		ipc->ring.head = 0;
		ipc->ring.tail = 0;
		ipc->ring.active_gen = gen;
		spin_unlock_irqrestore(&ipc->ring.lock, flags);
		reinit_completion(&ipc->ring.comp);
		mitee_ipc_send_raw(ipc, &msg, sizeof(msg));
		timeout = wait_for_completion_timeout(&ipc->ring.comp,
						      MITEE_IPC_TIMEOUT_JIFFIES);
		if (!timeout) {
			spin_lock_irqsave(&ipc->ring.lock, flags);
			ipc->ring.active_gen = 0;
			ipc->ring.head = 0;
			ipc->ring.tail = 0;
			spin_unlock_irqrestore(&ipc->ring.lock, flags);
			rc = -ETIMEDOUT;
			goto out;
		}
		spin_lock_irqsave(&ipc->ring.lock, flags);
		head = ipc->ring.head;
		tail = ipc->ring.tail;
		if (head == tail || !ipc->ring.active_gen) {
			rc = -EIO;
		} else {
			memcpy(args, ipc->ring.entries[tail], sizeof(msg.arg));
			ipc->ring.tail = (tail + 1) % ipc->ring.size;
		}
		ipc->ring.active_gen = 0;
		spin_unlock_irqrestore(&ipc->ring.lock, flags);
	} else {
		unsigned long flags;
		bool got = false;

		msg.type = 2;
		memcpy(msg.arg, args, sizeof(msg.arg));
		gen = ++ipc->next_gen;
		if (!gen)
			gen = ++ipc->next_gen;
		reinit_completion(&ipc->fastcall.comp);
		spin_lock_irqsave(&ipc->fastcall.lock, flags);
		ipc->fastcall.flag = 0;
		ipc->fastcall.active_gen = gen;
		memset(ipc->fastcall.val, 0, sizeof(ipc->fastcall.val));
		spin_unlock_irqrestore(&ipc->fastcall.lock, flags);
		mitee_ipc_send_raw(ipc, &msg, sizeof(msg));
		timeout = wait_for_completion_timeout(&ipc->fastcall.comp,
						      MITEE_IPC_TIMEOUT_JIFFIES);
		if (!timeout) {
			spin_lock_irqsave(&ipc->fastcall.lock, flags);
			ipc->fastcall.flag = 0;
			ipc->fastcall.active_gen = 0;
			spin_unlock_irqrestore(&ipc->fastcall.lock, flags);
			rc = -ETIMEDOUT;
			goto out;
		}
		spin_lock_irqsave(&ipc->fastcall.lock, flags);
		if (ipc->fastcall.flag && ipc->fastcall.active_gen == gen) {
			memcpy(args, ipc->fastcall.val, sizeof(msg.arg));
			ipc->fastcall.flag = 0;
			ipc->fastcall.active_gen = 0;
			memset(ipc->fastcall.val, 0, sizeof(ipc->fastcall.val));
			got = true;
		} else {
			/* Mismatched/stale reply: do not consume it as this
			 * request's result. */
			ipc->fastcall.flag = 0;
			ipc->fastcall.active_gen = 0;
		}
		spin_unlock_irqrestore(&ipc->fastcall.lock, flags);
		if (!got)
			rc = -EIO;
	}
out:
	mutex_unlock(&ipc->rt_lock);
	return rc;
}

/* Exported SMC notify helpers (SPEC §6.6). */
int mitee_ipc_smc_connect(u32 a, u32 b)
{
	u64 args[5] = { MITEE_RT_SMC_NOTIFY,
			(((u64)a << 32) | b) & 0xffffffffffULL |
			(1ULL << 40), 0, 0, 0 };
	int rc = mitee_ipc_round_trip(args);

	if (rc)
		return rc;
	return (int)(u32)args[0];
}

int mitee_ipc_smc_signal(u32 a, u32 b, u32 arg)
{
	u64 args[5] = { MITEE_RT_SMC_NOTIFY,
			(((u64)a << 32) | b) & 0xffffffffffULL |
			(0x102ULL << 40), arg & 0xff, 0, 0 };

	return mitee_ipc_round_trip(args);
}

int mitee_ipc_smc_data(u32 a, u32 b, const void *data, u32 len)
{
	u64 token = (((u64)a << 32) | b) & 0xffffffffffULL;
	u32 off = 0;
	u16 total = len & 0xffff;
	bool first = true;

	if (!data && total)
		return -EINVAL;
	while (first || off < total) {
		u64 args[5] = { MITEE_RT_SMC_NOTIFY, 0, 0, 0, 0 };
		u32 n = min_t(u32, 24, total - off);
		u8 chunk[24] = { 0 };
		int rc;

		memcpy(chunk, (const u8 *)data + off, n);
		/* M-P1-01 (decomp L2781/L2801): the first chunk's length field is
		 * the total transfer length with bit42; later chunks carry their own
		 * chunk length and flags (0x3 << 40). */
		args[1] = token | ((u64)(first ? total : n) << 48) |
			  (first ? (1ULL << 42) : (3ULL << 40));
		memcpy(&args[2], chunk, 8);
		memcpy(&args[3], chunk + 8, 8);
		memcpy(&args[4], chunk + 16, 8);
		rc = mitee_ipc_round_trip(args);
		if (rc)
			return rc;
		off += n;
		first = false;
		if (!total)
			break;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Platform driver                                                     */
/* ------------------------------------------------------------------ */
static int mitee_msgq_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct device_node *np = dev->of_node;
	struct device_node *shm_np;
	struct resource res;
	struct mitee_ipc *ipc;
	u32 label;
	int rc;

	if (!np)
		return -ENODEV;
	ipc = kzalloc(sizeof(*ipc), GFP_KERNEL);
	if (!ipc)
		return -ENOMEM;
	ipc->dev = dev;
	ipc->msgq_label = 0;
	mutex_init(&ipc->rt_lock);
	mutex_init(&ipc->state_lock);
	spin_lock_init(&ipc->ring.lock);
	init_completion(&ipc->ring.comp);
	ipc->ring.size = MITEE_IPC_RING_SIZE;
	spin_lock_init(&ipc->fastcall.lock);
	init_completion(&ipc->fastcall.comp);

	rc = of_property_read_u32(np, "gunyah-shm-label", &label);
	if (rc) {
		dev_err(dev, "failed to read label info %d", rc);
		goto err_free;
	}
	ipc->label = label;
	if (!of_find_property(np, "xiaomi,master", NULL)) {
		dev_err(dev, "mitee msgq: master property is required");
		rc = -EINVAL;
		goto err_free;
	}
	ipc->master = true;
	rc = of_property_read_u32(np, "peer-name", &ipc->peer_name);
	if (rc) {
		dev_err(dev, "mitee msgq: peer-name property is required");
		goto err_free;
	}
	if (!ipc->peer_name || ipc->peer_name >= GH_VM_MAX) {
		dev_err(dev, "mitee msgq: invalid peer-name %u", ipc->peer_name);
		rc = -EINVAL;
		goto err_free;
	}
	if (mitee_ipc_get_vmids(ipc)) {
		dev_err(dev, "mitee msgq: cannot resolve host/peer VMIDs");
		rc = -EINVAL;
		goto err_free;
	}

	shm_np = of_parse_phandle(np, "shared-buffer", 0);
	if (shm_np) {
		rc = of_address_to_resource(shm_np, 0, &res);
		of_node_put(shm_np);
		if (rc) {
			dev_err(dev, "of_address_to_resource failed!");
			goto err_free;
		}
		ipc->res_start = res.start;
		ipc->res_end = res.end;
		ipc->shared_pa = res.start;
		ipc->shared_size = res.end - res.start + 1;
	} else {
		ipc->dma_va = dma_alloc_coherent(dev, MITEE_IPC_SHARED_FALLBACK,
						 &ipc->shared_pa, GFP_KERNEL);
		if (!ipc->dma_va) {
			rc = -ENOMEM;
			goto err_free;
		}
		ipc->shared_size = MITEE_IPC_SHARED_FALLBACK;
		ipc->res_start = ipc->shared_pa;
		ipc->res_end = ipc->shared_pa + ipc->shared_size - 1;
	}

	/* R-P1-04: start the receive side before registering the RM notifier or
	 * querying the VM state.  Both paths can share the static range and make
	 * the firmware start msg_id 0/1/2, so the receiver must already be able
	 * to read and answer those messages first. */
	if (mitee_global) {
		ipc->msgq_pa = (u64)mitee_global->queue.pa;
		ipc->msgq_size = mitee_global->queue.size;
	}
	ipc->msgq_handle = gh_msgq_register(MITEE_MSGQ_LABEL);
	if (IS_ERR_OR_NULL(ipc->msgq_handle)) {
		rc = ipc->msgq_handle ? PTR_ERR(ipc->msgq_handle) : -ENODEV;
		ipc->msgq_handle = NULL;
		dev_err(dev, "mitee msgq: register label %d failed %d",
		MITEE_MSGQ_LABEL, rc);
		goto err_cleanup;
	}
	ipc->recv_task = kthread_run(mitee_ipc_recv_thread, ipc,
				     "mitee_msgq_recv_task");
	if (IS_ERR(ipc->recv_task)) {
		rc = PTR_ERR(ipc->recv_task);
		ipc->recv_task = NULL;
		dev_err(dev, "mitee msgq: recv thread failed %d", rc);
		goto err_cleanup;
	}
	ipc->rm_nb.notifier_call = mitee_ipc_rm_notify;
	ipc->rm_nb.priority = INT_MAX;
	rc = gh_rm_register_notifier(&ipc->rm_nb);
	if (rc) {
		dev_err(dev, "mitee msgq: rm notifier register failed %d", rc);
		goto err_cleanup;
	}
	ipc->nb_registered = true;
	/* The notifier only reports future transitions; query the current VM
	 * state after the receiver is live.  R-P1-04: the query can only prepare
	 * static sharing/handshake state 1, never state 3. */
	mitee_ipc_query_vm_status(ipc);
	ipc->present = true;
	platform_set_drvdata(pdev, ipc);
	g_ipc = ipc;
	if (mitee_global)
		mitee_global->ipc = ipc;
	return 0;

err_cleanup:
	/* Stop the receiver before unregistering the msgq or freeing state. */
	if (ipc->recv_task) {
		WRITE_ONCE(ipc->exiting, true);
		kthread_stop(ipc->recv_task);
		ipc->recv_task = NULL;
	}
	if (ipc->nb_registered) {
		gh_rm_unregister_notifier(&ipc->rm_nb);
		ipc->nb_registered = false;
	}
	{
		int qrc = mitee_ipc_unshare_queue(ipc);
		int src = mitee_ipc_unshare_static(ipc);

		if (qrc)
			dev_err(dev, "mitee msgq: queue unshare failed: %d", qrc);
		if (src)
			dev_err(dev, "mitee msgq: static unshare failed: %d", src);
		if (qrc && mitee_global)
			mitee_global->queue_release_blocked = true;
		if (ipc->dma_va) {
			if (qrc || src)
				dev_err(dev, "mitee msgq: peer still owns shared memory; refusing to free DMA buffer");
			else
				dma_free_coherent(dev, ipc->shared_size,
						  ipc->dma_va, ipc->shared_pa);
		}
	}
	if (ipc->msgq_handle)
		gh_msgq_unregister(ipc->msgq_handle);
err_free:
	kfree(ipc);
	return rc;
}

static void mitee_msgq_remove(struct platform_device *pdev)
{
	struct mitee_ipc *ipc = platform_get_drvdata(pdev);

	if (!ipc)
		return;
	ipc->present = false;
	WRITE_ONCE(ipc->exiting, true);
	if (ipc->recv_task)
		kthread_stop(ipc->recv_task);
	if (ipc->nb_registered) {
		gh_rm_unregister_notifier(&ipc->rm_nb);
		ipc->nb_registered = false;
	}
	{
		int qrc = mitee_ipc_unshare_queue(ipc);
		int src = mitee_ipc_unshare_static(ipc);

		if (qrc)
			dev_err(ipc->dev, "mitee msgq: queue unshare failed: %d", qrc);
		if (src)
			dev_err(ipc->dev, "mitee msgq: static unshare failed: %d", src);
		if (qrc && mitee_global && mitee_global->ipc == ipc)
			mitee_global->queue_release_blocked = true;
		if (ipc->dma_va) {
			if (qrc || src)
				dev_err(ipc->dev, "mitee msgq: peer still owns shared memory; refusing to free DMA buffer");
			else
				dma_free_coherent(ipc->dev, ipc->shared_size,
						  ipc->dma_va, ipc->shared_pa);
		}
	}
	if (ipc->msgq_handle) {
		gh_msgq_unregister(ipc->msgq_handle);
		ipc->msgq_handle = NULL;
	}
	if (mitee_global && mitee_global->ipc == ipc)
		mitee_global->ipc = NULL;
	if (g_ipc == ipc)
		g_ipc = NULL;
	platform_set_drvdata(pdev, NULL);
	kfree(ipc);
}

static const struct of_device_id mitee_msgq_of_match[] = {
	{ .compatible = "xiaomi,mitee-hlos-ipc" },
	{ }
};
MODULE_DEVICE_TABLE(of, mitee_msgq_of_match);

static struct platform_driver mitee_msgq_driver = {
	.probe = mitee_msgq_probe,
	.remove = mitee_msgq_remove,
	.driver = {
		.name = "mitee_msgq",
		.of_match_table = mitee_msgq_of_match,
	},
};

int mitee_ipc_init(struct mitee_dev *dev)
{
	(void)dev;
	return platform_driver_register(&mitee_msgq_driver);
}

void mitee_ipc_exit(void)
{
	platform_driver_unregister(&mitee_msgq_driver);
}
