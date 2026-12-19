// SPDX-License-Identifier: GPL-2.0-only
/*
 * Clean-room MiTEE core: legacy TEE UAPI (SPEC §4), shared memory
 * (SPEC §4.10) and the synchronous equivalent of the vendor worker
 * (SPEC §5.5).  The vendor worker thread and its BUG() paths are
 * intentionally not reproduced; callers serialize on @call_lock and
 * perform the same TX/RX ring exchange synchronously.
 */
#include "mitee.h"
#include <linux/module.h>
#include <linux/overflow.h>
#include <linux/vmalloc.h>
#include <linux/mm.h>
#include <linux/stat.h>
#include <linux/string.h>
#include <linux/uuid.h>
#include <linux/cred.h>
#include <linux/uidgid.h>
#include <linux/pfn.h>
#include <linux/timekeeping.h>
#include <linux/delay.h>
#include <linux/jiffies.h>

struct mitee_dev *mitee_global;

static int mitee_shm_mmap(struct file *file, struct vm_area_struct *vma);
static int mitee_shm_release(struct inode *inode, struct file *file);
static const struct file_operations mitee_shm_fops = {
	.owner		= THIS_MODULE,
	.mmap		= mitee_shm_mmap,
	.release	= mitee_shm_release,
};

/* ------------------------------------------------------------------ */
/* 3-page bidirectional queue (SPEC §5.4)                              */
/* ------------------------------------------------------------------ */
int mitee_queue_init(struct mitee_queue *q)
{
	void *va;

	memset(q, 0, sizeof(*q));
	va = alloc_pages_exact(MITEE_QUEUE_SIZE, GFP_KERNEL | __GFP_ZERO);
	if (!va)
		return -ENOMEM;
	q->va = va;
	q->pa = virt_to_phys(va);
	q->size = MITEE_QUEUE_SIZE;
	q->rx_hdr = (struct mitee_ring_hdr *)(va + 0);
	q->tx_hdr = (struct mitee_ring_hdr *)(va + MITEE_TX_HDR_OFF);
	q->rx_data = (struct mitee_msg_slot *)(va + MITEE_RX_DATA_OFF);
	q->tx_data = (struct mitee_msg_slot *)(va + MITEE_TX_DATA_OFF);
	q->rx_hdr->size = MITEE_RING_SIZE;
	q->tx_hdr->size = MITEE_RING_SIZE;
	mutex_init(&q->tx_lock);
	mutex_init(&q->rx_lock);
	return 0;
}

void mitee_queue_reset(struct mitee_queue *q)
{
	if (!q->va)
		return;
	mutex_lock(&q->tx_lock);
	mutex_lock(&q->rx_lock);
	q->rx_hdr->head = 0;
	q->rx_hdr->tail = 0;
	q->tx_hdr->head = 0;
	q->tx_hdr->tail = 0;
	memset(q->rx_data, 0, MITEE_RING_SIZE * MITEE_SLOT_SIZE);
	memset(q->tx_data, 0, MITEE_RING_SIZE * MITEE_SLOT_SIZE);
	mutex_unlock(&q->rx_lock);
	mutex_unlock(&q->tx_lock);
}

void mitee_queue_deinit(struct mitee_queue *q)
{
	if (!q->va)
		return;
	free_pages_exact(q->va, q->size);
	memset(q, 0, sizeof(*q));
}

int mitee_tx_enqueue(struct mitee_queue *q, u32 task_id, u32 type,
		     const void *arg, size_t len)
{
	struct mitee_msg_slot *slot;
	u64 head, tail, size;
	int rc = 0;

	if (!q->va || !arg || len > MITEE_ARG_MAX)
		return -EINVAL;
	mutex_lock(&q->tx_lock);
	size = READ_ONCE(q->tx_hdr->size);
	if (!size || size > MITEE_RING_SIZE)
		size = MITEE_RING_SIZE;
	head = READ_ONCE(q->tx_hdr->head);
	tail = READ_ONCE(q->tx_hdr->tail);
	if (head >= size || tail >= size) {
		mutex_unlock(&q->tx_lock);
		return -EIO;
	}
	if ((head + 1) % size == tail) {
		rc = -ENOSPC;
		goto out;
	}
	slot = &q->tx_data[head];
	memset(slot, 0, MITEE_SLOT_SIZE);
	slot->magic = MITEE_TEE_MAGIC;
	slot->version = MITEE_TEE_VERSION;
	slot->reserved = 0;
	slot->task_id = task_id;
	slot->type = type;
	memcpy(slot->arg, arg, len);
	smp_wmb();
	WRITE_ONCE(q->tx_hdr->head, (head + 1) % size);
out:
	mutex_unlock(&q->tx_lock);
	return rc;
}

int mitee_rx_dequeue(struct mitee_queue *q, void *buf, size_t buflen,
		     u32 *task_id, u32 *status)
{
	struct mitee_msg_slot *slot;
	u64 head, tail, size;
	int rc = 0;

	if (!q->va || !buf || buflen < MITEE_ARG_MAX)
		return -EINVAL;
	mutex_lock(&q->rx_lock);
	size = READ_ONCE(q->rx_hdr->size);
	if (!size || size > MITEE_RING_SIZE)
		size = MITEE_RING_SIZE;
	head = READ_ONCE(q->rx_hdr->head);
	tail = READ_ONCE(q->rx_hdr->tail);
	if (head >= size || tail >= size) {
		rc = -EIO;
		goto out;
	}
	if (head == tail) {
		rc = -ENODATA;
		goto out;
	}
	slot = &q->rx_data[tail];
	smp_rmb();
	if (slot->magic != MITEE_TEE_MAGIC ||
	    slot->version != MITEE_TEE_VERSION) {
		rc = -EBADMSG;
		goto out;
	}
	memcpy(buf, slot->arg, MITEE_ARG_MAX);
	*task_id = slot->task_id;
	*status = slot->type;
	memset(slot, 0, MITEE_SLOT_SIZE);
	smp_wmb();
	WRITE_ONCE(q->rx_hdr->tail, (tail + 1) % size);
out:
	mutex_unlock(&q->rx_lock);
	return rc;
}

/* ------------------------------------------------------------------ */
/* Shared memory objects (SPEC §4.10)                                  */
/* ------------------------------------------------------------------ */
/* R-P0-02: a user SHM owns one reference on its context until the SHM
 * itself is freed.  The TEE file's open reference is dropped when the file
 * is released; ctx->shm_list is a non-owning index, so the SHM releases as
 * soon as its last fd/VMA reference is closed.  Keeping the ctx reference
 * makes the reverse order (ctx closed first, fd/VMA still open) safe too. */
static void mitee_ctx_get(struct mitee_ctx *ctx)
{
	refcount_inc(&ctx->refs);
}

static void mitee_ctx_put(struct mitee_ctx *ctx)
{
	if (refcount_dec_and_test(&ctx->refs))
		kfree(ctx);
}

static struct mitee_shm *mitee_shm_alloc_common(struct mitee_ctx *ctx,
						size_t size, u32 flags,
						bool from_pool, bool kernel)
{
	struct mitee_dev *dev = ctx->dev;
	struct mitee_shm *shm;
	u32 pgs;
	u32 i;
	int id = -1;
	int ret;
	void *va;

	if (!size || size > SIZE_MAX - PAGE_SIZE)
		return ERR_PTR(-EINVAL);
	shm = kzalloc(sizeof(*shm), GFP_KERNEL);
	if (!shm)
		return ERR_PTR(-ENOMEM);
	shm->dev = dev;
	/* Kernel (firmware-owned) SHM belongs to the device, not to the
	 * calling context: the firmware may keep it after ctx closes. */
	shm->ctx = kernel ? NULL : ctx;
	shm->kernel = kernel;
	shm->flags = flags;
	shm->size = size;
	shm->alloc_size = size;
	shm->id = -1;
	refcount_set(&shm->refs, 1);
	shm->from_pool = from_pool;

	if (from_pool) {
		unsigned long addr;

		if (!dev->pool_ready) {
			kfree(shm);
			return ERR_PTR(-ENOMEM);
		}
		addr = gen_pool_alloc(dev->pool, size);
		if (!addr) {
			kfree(shm);
			return ERR_PTR(-ENOMEM);
		}
		shm->kaddr = (void *)addr;
		shm->paddr = dev->pool_pa + (addr - (unsigned long)dev->pool_va);
		goto add_id;
	}

	va = vmalloc_user(size);
	if (!va) {
		kfree(shm);
		return ERR_PTR(-ENOMEM);
	}
	shm->kaddr = va;
	shm->vmalloc = true;
	pgs = DIV_ROUND_UP(size, PAGE_SIZE);
	shm->pages = kcalloc(pgs, sizeof(*shm->pages), GFP_KERNEL);
	if (!shm->pages) {
		vfree(va);
		kfree(shm);
		return ERR_PTR(-ENOMEM);
	}
	shm->nr_pages = pgs;
	for (i = 0; i < pgs; i++)
		shm->pages[i] = vmalloc_to_page((u8 *)va + i * PAGE_SIZE);

	/* U52: both registered and vmalloc "mem" SHM must carry a Gunyah
	 * memparcel handle to firmware instead of bare physical addresses. */
	ret = mitee_shm_rm_register(shm);
	if (ret) {
		vfree(va);
		kfree(shm->pages);
		kfree(shm);
		return ERR_PTR(ret);
	}

add_id:
	/* Only user SHM pins its context; kernel SHM is firmware-owned and has
	 * no ctx pointer (M-P0-05).  Take the reference before the object becomes
	 * visible through the idr or the ctx list. */
	if (!kernel)
		mitee_ctx_get(ctx);
	/* Only flags with bit 1 get an idr-visible id (M-P0-03 flags). */
	if (shm->flags & 0x2) {
		mutex_lock(&dev->shm_lock);
		id = idr_alloc(&dev->shm_idr, shm, 1, 0, GFP_KERNEL);
		mutex_unlock(&dev->shm_lock);
		if (id < 0) {
			if (shm->from_pool) {
				gen_pool_free(dev->pool,
					      (unsigned long)shm->kaddr, size);
			} else {
				mitee_shm_rm_unregister(shm);
				vfree(shm->kaddr);
			}
			kfree(shm->pages);
			kfree(shm);
			if (!kernel)
				mitee_ctx_put(ctx);
			return ERR_PTR(id);
		}
		shm->id = id;
	}

	if (kernel) {
		mutex_lock(&dev->shm_lock);
		list_add_tail(&shm->node, &dev->kshm_list);
		mutex_unlock(&dev->shm_lock);
	} else {
		mutex_lock(&ctx->lock);
		list_add_tail(&shm->node, &ctx->shm_list);
		mutex_unlock(&ctx->lock);
	}
	return shm;
}

struct mitee_shm *mitee_shm_alloc(struct mitee_ctx *ctx, size_t size, u32 flags)
{
	bool from_pool = false;

	/* Ordinary allocations live in the cmd-10 shared pool.  Kernel RPC
	 * SHM uses flags 0x81/0x83; tee_shm_alloc() turns those into the
	 * 0xa1/0xa3 values reported to clients.  The initial SHM reference is
	 * returned to the caller; ioctl transfers it to the new fd, so the SHM
	 * is freed when the last file/VMA reference is gone.  ctx->shm_list is
	 * only an index: the SHM keeps its own reference on the context. */
	if (flags == 0x23) {
		from_pool = true;
	} else if (flags == 0x81 || flags == 0x83) {
		flags |= 0x20;
		from_pool = true;
	}
	return mitee_shm_alloc_common(ctx, size, flags, from_pool, false);
}

struct mitee_shm *mitee_shm_register(struct mitee_ctx *ctx, u64 uaddr,
				     size_t size, u32 flags)
{
	struct mitee_dev *dev = ctx->dev;
	struct mitee_shm *shm;
	unsigned long start, nr_pages, got;
	int id;
	int ret;

	if (!size || !PAGE_ALIGNED(uaddr) ||
	    size > SIZE_MAX - PAGE_SIZE)
		return ERR_PTR(-EINVAL);
	start = (unsigned long)uaddr;
	nr_pages = DIV_ROUND_UP(size, PAGE_SIZE);
	if (!nr_pages || nr_pages > INT_MAX)
		return ERR_PTR(-EINVAL);
	if (!access_ok((void __user *)uaddr, size))
		return ERR_PTR(-EFAULT);

	/* U52: every registered user SHM is shared with MiTEE over Gunyah
	 * RM before it is exposed; firmware receives the memparcel handle. */
	shm = kzalloc(sizeof(*shm), GFP_KERNEL);
	if (!shm)
		return ERR_PTR(-ENOMEM);
	shm->dev = dev;
	shm->ctx = ctx;
	shm->flags = flags;
	shm->size = size;
	shm->alloc_size = size;
	shm->id = -1;
	refcount_set(&shm->refs, 1);
	/* Like mitee_shm_alloc(), the initial SHM reference is returned to the
	 * caller and ctx->shm_list does not own it. */
	shm->pages = kcalloc(nr_pages, sizeof(*shm->pages), GFP_KERNEL);
	if (!shm->pages) {
		kfree(shm);
		return ERR_PTR(-ENOMEM);
	}
	shm->nr_pages = nr_pages;
	got = pin_user_pages_fast(start, nr_pages, FOLL_WRITE, shm->pages);
	if (got != nr_pages) {
		if (got)
			unpin_user_pages(shm->pages, got);
		kfree(shm->pages);
		kfree(shm);
		return ERR_PTR(-EFAULT);
	}
	shm->pinned = true;
	ret = mitee_shm_rm_register(shm);
	if (ret) {
		unpin_user_pages(shm->pages, nr_pages);
		kfree(shm->pages);
		kfree(shm);
		return ERR_PTR(ret);
	}

	/* Keep the context alive until this registered SHM is freed; the list
	 * entry is non-owning and is removed by mitee_shm_free(). */
	mitee_ctx_get(ctx);
	mutex_lock(&dev->shm_lock);
	id = idr_alloc(&dev->shm_idr, shm, 1, 0, GFP_KERNEL);
	if (id < 0) {
		mutex_unlock(&dev->shm_lock);
		mitee_shm_rm_unregister(shm);
		unpin_user_pages(shm->pages, nr_pages);
		kfree(shm->pages);
		kfree(shm);
		mitee_ctx_put(ctx);
		return ERR_PTR(id);
	}
	shm->id = id;
	mutex_unlock(&dev->shm_lock);
	mutex_lock(&ctx->lock);
	list_add_tail(&shm->node, &ctx->shm_list);
	mutex_unlock(&ctx->lock);
	return shm;
}

struct mitee_shm *mitee_shm_get_from_id(struct mitee_ctx *ctx, int id)
{
	struct mitee_dev *dev = ctx->dev;
	struct mitee_shm *shm;

	mutex_lock(&dev->shm_lock);
	shm = idr_find(&dev->shm_idr, id);
	/* M-P0-06: ids are only valid for the context that owns the shm.
	 * refcount_inc_not_zero() closes the lookup-vs-last-put race. */
	if (shm && (shm->ctx != ctx || !refcount_inc_not_zero(&shm->refs)))
		shm = NULL;
	mutex_unlock(&dev->shm_lock);
	return shm;
}

static struct mitee_shm *mitee_shm_alloc_kernel(struct mitee_ctx *ctx,
						size_t size, bool with_id)
{
	if (!size || size > SIZE_MAX - PAGE_SIZE)
		return ERR_PTR(-EINVAL);

	/* M-P0-03: kernel RPC SHM must come from the cmd-10 shared pool so
	 * that the address handed to the firmware is inside the pool that
	 * MiTEE has mapped.  Final flags are 0xa1 (type 1) / 0xa3 (type 2). */
	return mitee_shm_alloc_common(ctx, size, with_id ? 0xa3 : 0xa1,
				      true, true);
}

static void mitee_shm_free(struct mitee_shm *shm)
{
	struct mitee_dev *dev = shm->dev;
	struct mitee_ctx *ctx = NULL;

	if (shm->id >= 0) {
		mutex_lock(&dev->shm_lock);
		idr_remove(&dev->shm_idr, shm->id);
		mutex_unlock(&dev->shm_lock);
	}
	if (shm->kernel) {
		mutex_lock(&dev->shm_lock);
		if (!list_empty(&shm->node))
			list_del_init(&shm->node);
		mutex_unlock(&dev->shm_lock);
	} else {
		ctx = shm->ctx;
		if (ctx) {
			mutex_lock(&ctx->lock);
			if (!list_empty(&shm->node))
				list_del_init(&shm->node);
			shm->ctx = NULL;
			mutex_unlock(&ctx->lock);
		}
	}
	/* M-P1-06: send the vendor cmd 5 while the SHM still has a live context
	 * (kernel SHMs pass ctx==NULL and skip it).  Must happen before reclaim. */
	mitee_shm_rm_notify_free(shm, ctx);
	mitee_shm_rm_unregister(shm);
	if (shm->from_pool) {
		gen_pool_free(dev->pool, (unsigned long)shm->kaddr,
			      shm->alloc_size);
	} else if (shm->kernel) {
		free_pages_exact(shm->kaddr, shm->alloc_size);
	} else if (shm->pinned) {
		unpin_user_pages(shm->pages, shm->nr_pages);
	} else if (shm->vmalloc) {
		vfree(shm->kaddr);
	}
	kfree(shm->pages);
	kfree(shm);
	/* R-P0-02: the SHM is now gone; release the context pin it held.  This
	 * is deliberately after the ctx list removal and after the SHM itself is
	 * freed, so the last SHM may free its already-released ctx here. */
	if (ctx)
		mitee_ctx_put(ctx);
}

void mitee_shm_put(struct mitee_shm *shm)
{
	if (!shm)
		return;
	if (refcount_dec_and_test(&shm->refs))
		mitee_shm_free(shm);
}

void mitee_shm_release_ctx(struct mitee_ctx *ctx)
{
	struct mitee_shm *shm, *tmp;

	/* R-P0-02: ctx->shm_list is a non-owning index.  Detach every member
	 * while holding ctx->lock; a concurrent SHM fd close waits on the same
	 * lock before unlinking/freeing, and each live SHM holds a ctx reference
	 * so this ctx (and its lock) cannot go away underneath us.  The SHMs
	 * themselves stay alive until their last fd/file/VMA reference closes. */
	mutex_lock(&ctx->lock);
	list_for_each_entry_safe(shm, tmp, &ctx->shm_list, node) {
		list_del_init(&shm->node);
	}
	mutex_unlock(&ctx->lock);
}

static int mitee_shm_get_fd(struct mitee_shm *shm)
{
	int fd;

	/* The reference added here is owned by the new fd and is dropped by
	 * mitee_shm_release() when the last file/VMA reference is closed. */
	refcount_inc(&shm->refs);
	fd = anon_inode_getfd("tee_shm", &mitee_shm_fops, shm, O_RDWR);
	if (fd < 0)
		refcount_dec(&shm->refs);
	return fd;
}

/* ------------------------------------------------------------------ */
/* Parameter conversion (SPEC §4.6)                                    */
/* ------------------------------------------------------------------ */
struct mitee_param {
	u64 attr;
	u64 a;
	u64 b;
	u64 c;
	struct mitee_shm *shm;
};

static int mitee_params_from_user(struct mitee_ctx *ctx, u32 n,
				  u64 user_ptr, struct mitee_param *params)
{
	u32 i;
	int rc = 0;

	for (i = 0; i < n; i++) {
		struct tee_ioctl_param up;
		u64 attr;
		u32 type;

		if (copy_from_user(&up, (void __user *)(user_ptr + i * 0x20),
				   sizeof(up))) {
			rc = -EFAULT;
			goto err;
		}
		attr = up.attr;
		if (attr > 0x1ff) {
			rc = -EINVAL;
			goto err;
		}
		type = attr & 0xff;
		if (type > 7) {
			rc = -EINVAL;
			goto err;
		}
		params[i].attr = attr;
		params[i].shm = NULL;
		params[i].a = 0;
		params[i].b = 0;
		params[i].c = 0;
		if (type == 5 || type == 6 || type == 7) {
			struct mitee_shm *shm;

			if (up.c == U64_MAX) {
				/* TEE_GEN_CAP_MEMREF_NULL is not advertised. */
				rc = -EINVAL;
				goto err;
			}
			if (up.c > INT_MAX) {
				rc = -EINVAL;
				goto err;
			}
			shm = mitee_shm_get_from_id(ctx, (int)up.c);
			if (!shm) {
				rc = -EINVAL;
				goto err;
			}
			/* M-P0-06: user memrefs may never reference kernel SHM. */
			if (shm->kernel) {
				mitee_shm_put(shm);
				rc = -EINVAL;
				goto err;
			}
			if (up.a > shm->size || up.b > shm->size - up.a) {
				mitee_shm_put(shm);
				rc = -EINVAL;
				goto err;
			}
			params[i].shm = shm;
			params[i].a = up.a;
			params[i].b = up.b;
			params[i].c = up.c;
		} else if (type == 0 || type == 2) {
			/* NONE / VALUE_OUTPUT: do not read input values. */
		} else if (type == 1 || type == 3) {
			params[i].a = up.a;
			params[i].b = up.b;
			params[i].c = up.c;
		} else {
			/* type 4 is not a valid parameter type. */
			rc = -EINVAL;
			goto err;
		}
	}
	return 0;
err:
	while (i > 0) {
		i--;
		if (params[i].shm)
			mitee_shm_put(params[i].shm);
		params[i].shm = NULL;
	}
	return rc;
}

static void mitee_params_free(u32 n, struct mitee_param *params)
{
	u32 i;

	for (i = 0; i < n; i++) {
		if (params[i].shm)
			mitee_shm_put(params[i].shm);
		params[i].shm = NULL;
	}
}

static u64 mitee_shm_paddr(struct mitee_shm *shm)
{
	if (!shm)
		return 0;
	if (shm->paddr)
		return shm->paddr;
	if (shm->pages)
		return page_to_phys(shm->pages[0]);
	return 0;
}

static void mitee_to_msg_params(u32 n, const struct mitee_param *params,
				struct mitee_msg_param *mp)
{
	u32 i;

	for (i = 0; i < n; i++) {
		u32 type = params[i].attr & 0xff;

		if (type == 5 || type == 6 || type == 7) {
			struct mitee_shm *shm = params[i].shm;

			if (shm && (shm->sec_handle || (shm->flags & 0x8))) {
				/* Registered/shared SHM: memparcel handle form. */
				mp[i].attr = params[i].attr;
				mp[i].a = params[i].a;
				mp[i].b = params[i].b;
				mp[i].c = shm->sec_handle;
			} else {
				/* Ordinary pool SHM (and NULL): physical-address form.
				 * attr is type+4 (9/10/11), a=paddr+offset, c=shm. */
				mp[i].attr = params[i].attr + 4;
				mp[i].a = (shm ? mitee_shm_paddr(shm) : 0) +
					  (shm ? params[i].a : 0);
				mp[i].b = params[i].b;
				mp[i].c = (u64)(uintptr_t)shm;
			}
		} else {
			mp[i].attr = params[i].attr;
			mp[i].a = params[i].a;
			mp[i].b = params[i].b;
			mp[i].c = params[i].c;
		}
	}
}

static void mitee_from_msg_params(u32 n, struct mitee_param *params,
				  const struct mitee_msg_param *mp)
{
	u32 i;

	for (i = 0; i < n; i++) {
		u32 type = params[i].attr & 0xff;

		if (type == 5 || type == 6 || type == 7) {
			params[i].b = mp[i].b;
		} else {
			params[i].a = mp[i].a;
			params[i].b = mp[i].b;
			params[i].c = mp[i].c;
		}
	}
}

static int mitee_params_to_user(u32 n, u64 user_ptr,
				struct mitee_param *params)
{
	struct tee_ioctl_param *up;
	int rc = 0;
	u32 i;

	if (!n)
		return 0;
	up = kcalloc(n, sizeof(*up), GFP_KERNEL);
	if (!up) {
		mitee_params_free(n, params);
		return -ENOMEM;
	}
	for (i = 0; i < n; i++) {
		u32 type = params[i].attr & 0xff;

		up[i].attr = params[i].attr;
		if (type == 5 || type == 6 || type == 7) {
			up[i].a = params[i].a;
			up[i].b = params[i].b;
			up[i].c = params[i].shm ? params[i].shm->id : U64_MAX;
		} else {
			up[i].a = params[i].a;
			up[i].b = params[i].b;
			up[i].c = params[i].c;
		}
	}
	if (copy_to_user((void __user *)user_ptr, up, (size_t)n * sizeof(*up)))
		rc = -EFAULT;
	kfree(up);
	mitee_params_free(n, params);
	return rc;
}

/* ------------------------------------------------------------------ */
/* Client UUID authentication (SPEC §4.7)                              */
/* ------------------------------------------------------------------ */
static const uuid_t mitee_client_uuid_ns = UUID_INIT(0x58ac9ca0, 0x2086, 0x4683,
						     0xa1, 0xb8, 0xec, 0x4b,
						     0xc0, 0x8e, 0x01, 0xb6);

static void mitee_uuid_v5(uuid_t *uuid, const uuid_t *ns, const void *name,
			  size_t size)
{
	u8 hash[SHA1_DIGEST_SIZE];
	struct sha1_ctx sha;

	sha1_init(&sha);
	sha1_update(&sha, (const u8 *)ns, sizeof(*ns));
	sha1_update(&sha, name, size);
	sha1_final(&sha, hash);
	memcpy(uuid->b, hash, UUID_SIZE);
	uuid->b[6] = (hash[6] & 0x0f) | 0x50;
	uuid->b[8] = (hash[8] & 0x3f) | 0x80;
}

static int mitee_session_calc_client_uuid(uuid_t *uuid, u32 login,
					  const u8 data[16])
{
	char name[128];
	int len;
	gid_t ns_gid = (gid_t)-1;
	kgid_t kgid;

	if (login == TEE_IOCTL_LOGIN_PUBLIC ||
	    login == TEE_IOCTL_LOGIN_REE_KERNEL) {
		uuid_copy(uuid, &uuid_null);
		return 0;
	}
	switch (login) {
	case TEE_IOCTL_LOGIN_USER:
		len = snprintf(name, sizeof(name), "uid=%x", current_euid().val);
		if (len >= sizeof(name))
			return -E2BIG;
		break;
	case TEE_IOCTL_LOGIN_GROUP:
		memcpy(&ns_gid, data, sizeof(ns_gid));
		kgid = make_kgid(current_user_ns(), ns_gid);
		if (!gid_valid(kgid) || !in_egroup_p(kgid))
			return -EPERM;
		len = snprintf(name, sizeof(name), "gid=%x", kgid.val);
		if (len >= sizeof(name))
			return -E2BIG;
		break;
	default:
		return -EINVAL;
	}
	mitee_uuid_v5(uuid, &mitee_client_uuid_ns, name, len);
	return 0;
}

static bool mitee_ca_path_ok(void)
{
	static const char *const prefixes[] = {
		"/vendor/bin",
		"/odm/bin",
		"/apex/com.google.android.widevine/bin/hw",
	};
	char *buf;
	char *path;
	struct file *exe;
	bool ok = false;
	size_t i;

	exe = get_task_exe_file(current);
	if (!exe)
		return false;
	buf = kzalloc(512, GFP_KERNEL);
	if (!buf) {
		fput(exe);
		return false;
	}
	path = d_path(&exe->f_path, buf, 512);
	if (!IS_ERR(path)) {
		for (i = 0; i < ARRAY_SIZE(prefixes); i++) {
			size_t plen = strlen(prefixes[i]);

			if (!strncmp(path, prefixes[i], plen) &&
			    (path[plen] == '/' || path[plen] == 0)) {
				ok = true;
				break;
			}
		}
	}
	kfree(buf);
	fput(exe);
	return ok;
}

/* ------------------------------------------------------------------ */
/* Kernel shared memory helpers (RPC cmds 6/7, SPEC §5.5)             */
/* ------------------------------------------------------------------ */
static struct mitee_shm *mitee_kshm_lookup(struct mitee_dev *dev, u64 key)
{
	struct mitee_shm *shm;
	bool found = false;

	/* M-P0-04: the allocation reference (refs == 1) is owned by the
	 * firmware object; the SHM_FREE handler drops it exactly once with
	 * mitee_shm_put().  Do not take an extra temporary reference here. */
	mutex_lock(&dev->shm_lock);
	list_for_each_entry(shm, &dev->kshm_list, node) {
		if ((u64)(uintptr_t)shm == key || (u64)shm->paddr == key) {
			found = true;
			break;
		}
	}
	mutex_unlock(&dev->shm_lock);
	return found ? shm : NULL;
}

static void mitee_handle_rpc_shm_alloc(struct mitee_ctx *ctx,
				       struct mitee_msg_arg *m)
{
	struct mitee_msg_param *p = (struct mitee_msg_param *)(m + 1);
	struct mitee_shm *shm;
	u64 type, size;

	if (m->num_params != 1 || p[0].attr != 1) {
		m->ret = 0xffff0006;
		return;
	}
	type = p[0].a;
	size = p[0].b;
	if (type == 0) {
		/* A2/M-P1-09: supplicant SHM allocation depends on the vendor
		 * secmem/libpgtables path and is deliberately not enabled.  Tell
		 * firmware explicitly that it is unsupported instead of reporting
		 * a parameter error (0xffff0006). */
		pr_warn_ratelimited("mitee: RPC SHM_ALLOC type 0 (supp) is not supported\n");
		m->ret = 0xffff000a;
		return;
	}
	if (type != 1 && type != 2) {
		m->ret = 0xffff0006;
		return;
	}
	shm = mitee_shm_alloc_kernel(ctx, size, type == 2);
	if (IS_ERR(shm)) {
		m->ret = 0xffff000c;
		return;
	}
	p[0].attr = 0xa;
	p[0].a = shm->paddr;
	p[0].b = shm->size;
	p[0].c = (u64)(uintptr_t)shm;
	m->ret = 0;
}

static void mitee_handle_rpc_shm_free(struct mitee_ctx *ctx,
				      struct mitee_msg_arg *m)
{
	struct mitee_msg_param *p = (struct mitee_msg_param *)(m + 1);
	struct mitee_shm *shm;
	u64 type;

	if (m->num_params != 1 || p[0].attr != 1 || p[0].b == 0) {
		m->ret = 0xffff0006;
		return;
	}
	type = p[0].a;
	if (type == 0) {
		pr_warn_ratelimited("mitee: RPC SHM_FREE type 0 (supp) is not supported\n");
		m->ret = 0xffff000a;
		return;
	}
	if (type != 1 && type != 2) {
		m->ret = 0xffff0006;
		return;
	}
	shm = mitee_kshm_lookup(ctx->dev, p[0].b);
	if (!shm)
		shm = mitee_kshm_lookup(ctx->dev, p[0].c);
	if (!shm) {
		m->ret = 0xffff0006;
		return;
	}
	mitee_shm_put(shm);
	m->ret = 0;
}

/* A2/M-P1-09 + A2/M-P1-03: vendor RPC callback 0x5a carries both secmem
 * (id0=0, id1=0/1) and TUI (id0=1, id1=3) commands.  Both require runtime
 * protocol details that are not verified offline (see SPEC U45/U46 and the
 * TUI/secmem notes), so report TEE_ERROR_NOT_SUPPORTED and leave the caller's
 * params untouched.  This is an explicit degradation, not an accidental
 * BAD_PARAMETERS or a silent success. */
static void mitee_handle_rpc_0x5a(struct mitee_msg_arg *m)
{
	struct mitee_msg_param *p = (struct mitee_msg_param *)(m + 1);
	u32 id0 = 0, id1 = 0;

	if (m->num_params >= 1) {
		id1 = (u32)p[0].a;
		id0 = (u32)p[0].b;
	}
	pr_warn_ratelimited("mitee: RPC callback 0x5a (id0=%u id1=%u) is not supported\n",
			    id0, id1);
	m->ret = 0xffff000a;
}

/*
 * Synchronous replacement for the vendor "task -> worker thread -> msgq"
 * path.  The wire protocol (SPEC §5.3-§5.5) is preserved: TX slot type 1,
 * poll with 0x80000000, reply 0x80000002 is a service request, and the
 * final result arrives with 0x80000001.
 */
#define MITEE_RT_MAX_RETRY	1000000
#define MITEE_POLL_DEADLINE_MS	30000
int mitee_do_call_with_arg(struct mitee_ctx *ctx, struct mitee_msg_arg *arg)
{
	struct mitee_dev *dev = ctx->dev;
	u8 cur[MITEE_ARG_MAX];
	u8 rx[MITEE_ARG_MAX];
	u32 caller_len, tx_len, req_task_id, rx_task_id;
	unsigned long deadline;
	u32 type = 1;
	u32 i;
	int rc;

	if (!arg || arg->num_params > 6)
		return -EINVAL;
	caller_len = 0x20 + arg->num_params * 0x20;
	tx_len = caller_len;
	if (caller_len > MITEE_ARG_MAX)
		return -EINVAL;
	if (!mitee_ipc_ready())
		return -EAGAIN;

	deadline = jiffies + msecs_to_jiffies(MITEE_POLL_DEADLINE_MS);

	mutex_lock(&dev->call_lock);
	/* M-P1-07: allocate the task id under call_lock so the id order matches
	 * the serialized queue order, and never hand out the reserved id 0. */
	do {
		req_task_id = (u32)atomic_inc_return(&dev->task_id);
	} while (!req_task_id);
	memset(cur, 0, sizeof(cur));
	memcpy(cur, arg, caller_len);

	for (;;) {
		u64 rt[5] = { MITEE_RT_POLL, 0, 0, 0, 0 };
		u32 rx_len, rpc_len;
		struct mitee_msg_arg *rarg;

		/* M-P1-02: bound the polling loop at its checkpoints by a real
		 * wall-clock deadline instead of only the per-round retry counter.
		 * Each mitee_ipc_round_trip() still has its own 10 s wait, and the
		 * RPC cmd5 handler's msleep_interruptible() is not bounded by this
		 * deadline; this is not a hard upper bound on the whole call. */
		if (time_after_eq(jiffies, deadline)) {
			rc = -ETIMEDOUT;
			goto out;
		}
		rc = mitee_tx_enqueue(&dev->queue, req_task_id, type, cur,
				      tx_len);
		if (rc) {
			rc = -EIO;
			goto out;
		}
		/* Wait for a queue response whose task_id matches this call.
		 * Responses left over from an older timed-out call are discarded. */
		for (;;) {
			for (i = 0; ; i++) {
				if (time_after_eq(jiffies, deadline)) {
					rc = -ETIMEDOUT;
					goto out;
				}
				if (i >= MITEE_RT_MAX_RETRY) {
					rc = -ETIMEDOUT;
					goto out;
				}
				rt[0] = MITEE_RT_POLL;
				rc = mitee_ipc_round_trip(rt);
				if (rc) {
					rc = (rc == -ETIMEDOUT) ? -ETIMEDOUT : -EIO;
					goto out;
				}
				mitee_memlog_note_activity();
				if (rt[0] != MITEE_RT_POLL_ACK)
					break;
				cond_resched();
			}
			memset(rx, 0, sizeof(rx));
			rc = mitee_rx_dequeue(&dev->queue, rx, sizeof(rx),
					      &rx_task_id, &type);
			if (rc) {
				rc = -EIO;
				goto out;
			}
			if (rx_task_id != req_task_id) {
				pr_warn_ratelimited("mitee: dropping stale queue response task_id=0x%x (want 0x%x)\n",
						    rx_task_id, req_task_id);
				continue;
			}
			break;
		}
		rarg = (struct mitee_msg_arg *)rx;
		if (rarg->num_params > 6) {
			rc = -EIO;
			goto out;
		}
		rx_len = 0x20 + rarg->num_params * 0x20;
		if (type == MITEE_RX_STATUS_FINAL) {
			if (rx_len > caller_len) {
				rc = -EIO;
				goto out;
			}
			memset(arg, 0, caller_len);
			memcpy(arg, rx, rx_len);
			rc = 0;
			goto out;
		}
		if (type != MITEE_RX_STATUS_RPC) {
			rc = -EIO;
			goto out;
		}
		/* Service request from the secure world. */
		rarg->ret_origin = 2;
		if (rarg->cmd == 6) {
			mitee_handle_rpc_shm_alloc(ctx, rarg);
		} else if (rarg->cmd == 7) {
			mitee_handle_rpc_shm_free(ctx, rarg);
		} else if (rarg->cmd == 3) {
			struct timespec64 ts;
			struct mitee_msg_param *p = (struct mitee_msg_param *)(rarg + 1);

			if (rarg->num_params == 1 && (p[0].attr & 0xff) == 2) {
				ktime_get_real_ts64(&ts);
				p[0].a = (u64)ts.tv_sec;
				p[0].b = (u64)ts.tv_nsec;
				rarg->ret = 0;
			} else {
				pr_err("mitee: invalid get_time cmd");
				rarg->ret = 0xffff0006;
			}
		} else if (rarg->cmd == 5) {
			struct mitee_msg_param *p = (struct mitee_msg_param *)(rarg + 1);

			if (rarg->num_params == 1 && (p[0].attr & 0xff) == 1) {
				msleep_interruptible((u32)p[0].a);
				rarg->ret = 0;
			} else {
				pr_err("mitee: invalid suspend cmd");
				rarg->ret = 0xffff0006;
			}
		} else if (rarg->cmd == 0x5a) {
			mitee_handle_rpc_0x5a(rarg);
		} else {
			int sret = mitee_supp_thrd_req(ctx, rarg->cmd,
						       rarg->num_params,
						       (struct mitee_msg_param *)(rarg + 1));

			if (sret >= 0)
				rarg->ret = (u32)sret;
			else if ((u32)sret >= 0xffff0000U)
				rarg->ret = (u32)sret;
			else if (sret == -ENOMEM)
				rarg->ret = 0xffff000c;
			else if (sret == -EINVAL || sret == -EBUSY)
				rarg->ret = 0xffff0006;
			else
				rarg->ret = 0xffff000e;
		}
		rpc_len = 0x20 + rarg->num_params * 0x20;
		if (rpc_len > MITEE_ARG_MAX) {
			rc = -EIO;
			goto out;
		}
		memset(cur, 0, sizeof(cur));
		memcpy(cur, rx, rpc_len);
		tx_len = rpc_len;
		type = 2;
	}
out:
	mutex_unlock(&dev->call_lock);
	return rc;
}

/* ------------------------------------------------------------------ */
/* Sessions and the legacy TEE ioctl interface (SPEC §4.5)             */
/* ------------------------------------------------------------------ */
static struct mitee_session *mitee_find_session(struct mitee_ctx *ctx, u32 id)
{
	struct mitee_session *s;

	list_for_each_entry(s, &ctx->sess_list, node)
		if (s->id == id)
			return s;
	return NULL;
}

static int mitee_add_session(struct mitee_ctx *ctx, u32 id)
{
	struct mitee_session *s = kmalloc(sizeof(*s), GFP_KERNEL);

	if (!s)
		return -ENOMEM;
	s->id = id;
	mutex_lock(&ctx->lock);
	list_add(&s->node, &ctx->sess_list);
	mutex_unlock(&ctx->lock);
	return 0;
}

static void mitee_send_close(struct mitee_ctx *ctx, u32 session)
{
	struct mitee_msg_arg *msg = kzalloc(0x20, GFP_KERNEL);

	if (!msg)
		return;
	msg->cmd = 2;
	msg->session = session;
	msg->num_params = 0;
	mitee_do_call_with_arg(ctx, msg);
	kfree(msg);
}

static long mitee_ioctl_open_session(struct mitee_ctx *ctx, unsigned long arg)
{
	struct tee_ioctl_buf_data bd;
	struct tee_ioctl_open_session_arg sarg;
	struct mitee_param *params = NULL;
	struct mitee_msg_arg *msg = NULL;
	struct mitee_msg_param *mp;
	uuid_t clnt_uuid;
	u32 n;
	size_t mlen;
	bool have_session = false;
	long rc;
	int ret;

	if (copy_from_user(&bd, (void __user *)arg, sizeof(bd)))
		return -EFAULT;
	if (bd.buf_len < sizeof(sarg) || bd.buf_len > TEE_MAX_ARG_SIZE)
		return -EINVAL;
	if (copy_from_user(&sarg, (void __user *)bd.buf_ptr, sizeof(sarg)))
		return -EFAULT;
	n = sarg.num_params;
	if (bd.buf_len != sizeof(sarg) + (u64)n * 0x20)
		return -EINVAL;
	/* The 0xec-byte wire limit leaves room for 4 user + 2 meta params. */
	if (n > 4)
		return -EINVAL;
	if (!mitee_ca_path_ok())
		return -EINVAL;

	params = kcalloc(n ? n : 1, sizeof(*params), GFP_KERNEL);
	if (!params)
		return -ENOMEM;
	ret = mitee_params_from_user(ctx, n, bd.buf_ptr + 0x38, params);
	if (ret) {
		kfree(params);
		return ret;
	}
	ret = mitee_session_calc_client_uuid(&clnt_uuid, sarg.clnt_login,
					     sarg.clnt_uuid);
	if (ret) {
		mitee_params_free(n, params);
		kfree(params);
		return ret;
	}
	mlen = 0x20 + (size_t)(n + 2) * 0x20;
	if (mlen > MITEE_ARG_MAX) {
		mitee_params_free(n, params);
		kfree(params);
		return -EINVAL;
	}
	msg = kzalloc(mlen, GFP_KERNEL);
	if (!msg) {
		mitee_params_free(n, params);
		kfree(params);
		return -ENOMEM;
	}
	mp = (struct mitee_msg_param *)(msg + 1);
	mp[0].attr = 0x101;
	memcpy(&mp[0].a, sarg.uuid, 8);
	memcpy(&mp[0].b, sarg.uuid + 8, 8);
	mp[1].attr = 0x101;
	memcpy(&mp[1].a, &clnt_uuid, 8);
	memcpy(&mp[1].b, clnt_uuid.b + 8, 8);
	mp[1].c = sarg.clnt_login;
	msg->cmd = 0;
	msg->cancel_id = sarg.cancel_id;
	msg->num_params = n + 2;
	mitee_to_msg_params(n, params, mp + 2);

	rc = mitee_do_call_with_arg(ctx, msg);
	if (rc) {
		msg->ret = 0xffff000e;
		msg->ret_origin = 2;
	} else if (msg->ret == 0) {
		have_session = true;
		if (mitee_add_session(ctx, msg->session)) {
			mitee_send_close(ctx, msg->session);
			have_session = false;
			msg->ret = 0xffff000c;
			msg->ret_origin = 2;
		}
	}
	(void)have_session;
	mitee_from_msg_params(n, params, mp + 2);
	sarg.session = msg->session;
	sarg.ret = msg->ret;
	sarg.ret_origin = msg->ret_origin;
	ret = 0;
	if (copy_to_user((void __user *)bd.buf_ptr, &sarg, sizeof(sarg)))
		ret = -EFAULT;
	if (mitee_params_to_user(n, bd.buf_ptr + sizeof(sarg), params))
		ret = ret ? ret : -EFAULT;
	kfree(msg);
	kfree(params);
	return ret;
}

static long mitee_ioctl_invoke(struct mitee_ctx *ctx, unsigned long arg)
{
	struct tee_ioctl_buf_data bd;
	struct tee_ioctl_invoke_arg iarg;
	struct mitee_param *params = NULL;
	struct mitee_msg_arg *msg = NULL;
	struct mitee_msg_param *mp;
	u32 n;
	size_t mlen;
	long rc;
	int ret = 0;

	if (copy_from_user(&bd, (void __user *)arg, sizeof(bd)))
		return -EFAULT;
	if (bd.buf_len < sizeof(iarg) || bd.buf_len > TEE_MAX_ARG_SIZE)
		return -EINVAL;
	if (copy_from_user(&iarg, (void __user *)bd.buf_ptr, sizeof(iarg)))
		return -EFAULT;
	n = iarg.num_params;
	if (bd.buf_len != sizeof(iarg) + (u64)n * 0x20)
		return -EINVAL;
	if (n > 6)
		return -EINVAL;

	params = kcalloc(n ? n : 1, sizeof(*params), GFP_KERNEL);
	if (!params)
		return -ENOMEM;
	ret = mitee_params_from_user(ctx, n, bd.buf_ptr + 0x18, params);
	if (ret) {
		kfree(params);
		return ret;
	}
	mutex_lock(&ctx->lock);
	if (!mitee_find_session(ctx, iarg.session)) {
		mutex_unlock(&ctx->lock);
		mitee_params_free(n, params);
		kfree(params);
		return -EINVAL;
	}
	mutex_unlock(&ctx->lock);

	mlen = 0x20 + (size_t)n * 0x20;
	msg = kzalloc(mlen, GFP_KERNEL);
	if (!msg) {
		mitee_params_free(n, params);
		kfree(params);
		return -ENOMEM;
	}
	mp = (struct mitee_msg_param *)(msg + 1);
	msg->cmd = 1;
	msg->func = iarg.func;
	msg->session = iarg.session;
	msg->cancel_id = iarg.cancel_id;
	msg->num_params = n;
	mitee_to_msg_params(n, params, mp);
	rc = mitee_do_call_with_arg(ctx, msg);
	if (rc) {
		msg->ret = 0xffff000e;
		msg->ret_origin = 2;
	}
	mitee_from_msg_params(n, params, mp);
	iarg.ret = msg->ret;
	iarg.ret_origin = msg->ret_origin;
	if (copy_to_user((void __user *)bd.buf_ptr, &iarg, sizeof(iarg)))
		ret = -EFAULT;
	if (mitee_params_to_user(n, bd.buf_ptr + sizeof(iarg), params))
		ret = ret ? ret : -EFAULT;
	kfree(msg);
	kfree(params);
	return ret;
}

static long mitee_ioctl_close_session(struct mitee_ctx *ctx, unsigned long arg)
{
	struct tee_ioctl_close_session_arg carg;
	struct mitee_session *s;

	if (copy_from_user(&carg, (void __user *)arg, sizeof(carg)))
		return -EFAULT;
	mutex_lock(&ctx->lock);
	s = mitee_find_session(ctx, carg.session);
	if (!s) {
		mutex_unlock(&ctx->lock);
		return -EINVAL;
	}
	list_del(&s->node);
	mutex_unlock(&ctx->lock);
	kfree(s);
	mitee_send_close(ctx, carg.session);
	return 0;
}

static long mitee_ioctl_cancel(struct mitee_ctx *ctx, unsigned long arg)
{
	struct tee_ioctl_cancel_arg carg;

	if (copy_from_user(&carg, (void __user *)arg, sizeof(carg)))
		return -EFAULT;
	pr_info("mitee_dlkm: %s: %s cancel is not support!",
		"optee_cancel_req", "optee_cancel_req");
	return -EACCES;
}

static long mitee_ioctl_shm_alloc(struct mitee_ctx *ctx, unsigned long arg)
{
	struct tee_ioctl_shm_alloc_data d;
	struct mitee_shm *shm;
	u32 flags;
	int fd;

	if (copy_from_user(&d, (void __user *)arg, sizeof(d)))
		return -EFAULT;
	if ((u32)d.flags == 0x6d656d)
		flags = 0x14a;
	else
		flags = 0x23;
	shm = mitee_shm_alloc(ctx, d.size, flags);
	if (IS_ERR(shm))
		return PTR_ERR(shm);
	d.size = shm->size;
	d.flags = shm->flags;
	d.id = shm->id;
	if (copy_to_user((void __user *)arg, &d, sizeof(d))) {
		mitee_shm_put(shm);
		return -EFAULT;
	}
	fd = mitee_shm_get_fd(shm);
	/* Transfer the initial reference to the new fd (or release it if
	 * get_fd() failed).  ctx->shm_list does not hold a SHM reference. */
	mitee_shm_put(shm);
	return fd;
}

static long mitee_ioctl_shm_register(struct mitee_ctx *ctx, unsigned long arg)
{
	struct tee_ioctl_shm_register_data d;
	struct mitee_shm *shm;
	int fd;

	if (copy_from_user(&d, (void __user *)arg, sizeof(d)))
		return -EFAULT;
	if ((u32)d.flags != 0)
		return -EINVAL;
	shm = mitee_shm_register(ctx, d.addr, d.length, 0x1a);
	if (IS_ERR(shm))
		return PTR_ERR(shm);
	d.length = shm->size;
	d.flags = shm->flags;
	d.id = shm->id;
	if (copy_to_user((void __user *)arg, &d, sizeof(d))) {
		mitee_shm_put(shm);
		return -EFAULT;
	}
	fd = mitee_shm_get_fd(shm);
	/* Same reference transfer as mitee_ioctl_shm_alloc(). */
	mitee_shm_put(shm);
	return fd;
}

static long mitee_ioctl_version(struct mitee_ctx *ctx, unsigned long arg)
{
	struct tee_ioctl_version_data vers;

	memset(&vers, 0, sizeof(vers));
	vers.impl_id = TEE_IMPL_ID_OPTEE;
	vers.impl_caps = 1;
	vers.gen_caps = ctx->supp ? (TEE_GEN_CAP_GP | TEE_GEN_CAP_PRIVILEGED)
				  : (TEE_GEN_CAP_GP | TEE_GEN_CAP_REG_MEM);
	if (copy_to_user((void __user *)arg, &vers, sizeof(vers)))
		return -EFAULT;
	return 0;
}

static long mitee_tee_ioctl(struct file *file, unsigned int cmd,
			    unsigned long arg)
{
	struct mitee_ctx *ctx = file->private_data;

	/* U53: lazy retry for pool/cmd10 and memlog/cmd11 init. */
	mitee_late_init(ctx->dev);
	switch (cmd) {
	case TEE_IOC_VERSION:
		return mitee_ioctl_version(ctx, arg);
	case TEE_IOC_SHM_ALLOC:
		return mitee_ioctl_shm_alloc(ctx, arg);
	case TEE_IOC_SHM_REGISTER:
		return mitee_ioctl_shm_register(ctx, arg);
	case TEE_IOC_OPEN_SESSION:
		return mitee_ioctl_open_session(ctx, arg);
	case TEE_IOC_INVOKE:
		return mitee_ioctl_invoke(ctx, arg);
	case TEE_IOC_CANCEL:
		return mitee_ioctl_cancel(ctx, arg);
	case TEE_IOC_CLOSE_SESSION:
		return mitee_ioctl_close_session(ctx, arg);
	case TEE_IOC_SUPPL_RECV: {
		struct tee_ioctl_buf_data bd;

		if (copy_from_user(&bd, (void __user *)arg, sizeof(bd)))
			return -EFAULT;
		return mitee_supp_recv(ctx, bd.buf_ptr, bd.buf_len);
	}
	case TEE_IOC_SUPPL_SEND: {
		struct tee_ioctl_buf_data bd;

		if (copy_from_user(&bd, (void __user *)arg, sizeof(bd)))
			return -EFAULT;
		return mitee_supp_send(ctx, bd.buf_ptr, bd.buf_len);
	}
	default:
		return -EINVAL;
	}
}

/* ------------------------------------------------------------------ */
/* File operations and device setup                                    */
/* ------------------------------------------------------------------ */
static int mitee_shm_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct mitee_shm *shm = file->private_data;
	unsigned long size = vma->vm_end - vma->vm_start;
	unsigned long pages, i;
	unsigned long long off;

	if (!shm)
		return -EINVAL;
	/* Bit 4 is rejected by the vendor code; keep the same rule. */
	if ((shm->flags & 0x10) || !(shm->flags & 0x2))
		return -EINVAL;
	if (!size || (size & ~PAGE_MASK))
		return -EINVAL;
	pages = size >> PAGE_SHIFT;
	off = (unsigned long long)vma->vm_pgoff + pages;
	if (off > DIV_ROUND_UP(shm->size, PAGE_SIZE))
		return -EINVAL;

	if (shm->pages) {
		for (i = 0; i < pages; i++) {
			unsigned long idx = vma->vm_pgoff + i;
			int rc;

			if (idx >= shm->nr_pages)
				return -EINVAL;
			rc = remap_pfn_range(vma,
					     vma->vm_start + i * PAGE_SIZE,
					     page_to_pfn(shm->pages[idx]),
					     PAGE_SIZE, vma->vm_page_prot);
			if (rc)
				return rc;
		}
	} else if (shm->paddr) {
		unsigned long pfn = (shm->paddr >> PAGE_SHIFT) +
				    vma->vm_pgoff;

		return remap_pfn_range(vma, vma->vm_start, pfn, size,
				       vma->vm_page_prot);
	} else {
		return -EINVAL;
	}
	return 0;
}

static int mitee_shm_release(struct inode *inode, struct file *file)
{
	struct mitee_shm *shm = file->private_data;

	mitee_shm_put(shm);
	return 0;
}

static int mitee_tee_open(struct inode *inode, struct file *file)
{
	struct mitee_dev *dev = mitee_global;
	struct mitee_ctx *ctx;

	if (!dev)
		return -ENODEV;
	ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
	if (!ctx)
		return -ENOMEM;
	refcount_set(&ctx->refs, 1);	/* the open file reference */
	ctx->dev = dev;
	mutex_init(&ctx->lock);
	INIT_LIST_HEAD(&ctx->shm_list);
	INIT_LIST_HEAD(&ctx->sess_list);

	if (inode->i_cdev == &dev->supp_cdev) {
		mutex_lock(&dev->supp_lock);
		if (dev->supp_ctx) {
			mutex_unlock(&dev->supp_lock);
			kfree(ctx);
			return -EBUSY;
		}
		ctx->supp = true;
		dev->supp_ctx = ctx;
		mutex_unlock(&dev->supp_lock);
	} else if (inode->i_cdev == &dev->clnt_cdev) {
		mutex_lock(&dev->ctx_lock);
		list_add(&ctx->node, &dev->ctx_list);
		mutex_unlock(&dev->ctx_lock);
	} else {
		kfree(ctx);
		return -ENODEV;
	}
	file->private_data = ctx;
	return 0;
}

static int mitee_tee_release(struct inode *inode, struct file *file)
{
	struct mitee_ctx *ctx = file->private_data;
	struct mitee_session *s, *tmp;

	if (!ctx)
		return 0;
	list_for_each_entry_safe(s, tmp, &ctx->sess_list, node) {
		list_del(&s->node);
		mitee_send_close(ctx, s->id);
		kfree(s);
	}
	mitee_shm_release_ctx(ctx);
	if (ctx->supp) {
		struct mitee_dev *dev = ctx->dev;

		mutex_lock(&dev->supp_lock);
		if (dev->supp_ctx == ctx)
			dev->supp_ctx = NULL;
		mutex_unlock(&dev->supp_lock);
		mitee_supp_release(dev);
	} else {
		struct mitee_dev *dev = ctx->dev;

		mutex_lock(&dev->ctx_lock);
		list_del(&ctx->node);
		mutex_unlock(&dev->ctx_lock);
	}
	/* R-P0-02: the file reference is now gone.  Live user SHMs may still
	 * hold references (and survive through their fd/VMA); the last one frees
	 * the context after removing its SHM from all lists. */
	mitee_ctx_put(ctx);
	return 0;
}

static const struct file_operations mitee_tee_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = mitee_tee_ioctl,
	.compat_ioctl = compat_ptr_ioctl,
	.open = mitee_tee_open,
	.release = mitee_tee_release,
};

static ssize_t implementation_id_show(struct device *dev,
				      struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d", TEE_IMPL_ID_OPTEE);
}
static DEVICE_ATTR_RO(implementation_id);

static struct attribute *mitee_tee_attrs[] = {
	&dev_attr_implementation_id.attr,
	NULL,
};
static const struct attribute_group mitee_tee_group = {
	.attrs = mitee_tee_attrs,
};
static const struct attribute_group *mitee_tee_groups[] = {
	&mitee_tee_group,
	NULL,
};

static int mitee_tee_devs_create(struct mitee_dev *dev)
{
	dev_t devt;
	int rc;

	rc = alloc_chrdev_region(&dev->tee_devt, 0, 2, "tee");
	if (rc)
		return rc;
	dev->tee_class = class_create("tee");
	if (IS_ERR(dev->tee_class)) {
		rc = PTR_ERR(dev->tee_class);
		dev->tee_class = NULL;
		goto err_region;
	}
	cdev_init(&dev->clnt_cdev, &mitee_tee_fops);
	dev->clnt_cdev.owner = THIS_MODULE;
	devt = dev->tee_devt;
	rc = cdev_add(&dev->clnt_cdev, devt, 1);
	if (rc)
		goto err_class;
	dev->clnt_device = device_create_with_groups(dev->tee_class, NULL, devt,
						     NULL, mitee_tee_groups,
						     "tee0");
	if (IS_ERR(dev->clnt_device)) {
		rc = PTR_ERR(dev->clnt_device);
		dev->clnt_device = NULL;
		cdev_del(&dev->clnt_cdev);
		goto err_class;
	}
	cdev_init(&dev->supp_cdev, &mitee_tee_fops);
	dev->supp_cdev.owner = THIS_MODULE;
	devt = MKDEV(MAJOR(dev->tee_devt), MINOR(dev->tee_devt) + 1);
	rc = cdev_add(&dev->supp_cdev, devt, 1);
	if (rc)
		goto err_clnt_dev;
	dev->supp_device = device_create_with_groups(dev->tee_class, NULL, devt,
						     NULL, mitee_tee_groups,
						     "teepriv0");
	if (IS_ERR(dev->supp_device)) {
		rc = PTR_ERR(dev->supp_device);
		dev->supp_device = NULL;
		cdev_del(&dev->supp_cdev);
		goto err_clnt_dev;
	}
	return 0;

err_clnt_dev:
	device_destroy(dev->tee_class, dev->tee_devt);
	dev->clnt_device = NULL;
err_class:
	class_destroy(dev->tee_class);
	dev->tee_class = NULL;
err_region:
	unregister_chrdev_region(dev->tee_devt, 2);
	return rc;
}

static void mitee_tee_devs_destroy(struct mitee_dev *dev)
{
	dev_t supp_devt;

	if (!dev->tee_class)
		return;
	supp_devt = MKDEV(MAJOR(dev->tee_devt), MINOR(dev->tee_devt) + 1);
	if (dev->supp_device)
		device_destroy(dev->tee_class, supp_devt);
	if (dev->clnt_device)
		device_destroy(dev->tee_class, dev->tee_devt);
	if (dev->supp_cdev.ops)
		cdev_del(&dev->supp_cdev);
	if (dev->clnt_cdev.ops)
		cdev_del(&dev->clnt_cdev);
	class_destroy(dev->tee_class);
	dev->tee_class = NULL;
	unregister_chrdev_region(dev->tee_devt, 2);
}

/* ------------------------------------------------------------------ */
/* Shared pool from round_trip cmd 10 (SPEC §2.6 step 7)               */
/* ------------------------------------------------------------------ */
static int mitee_pool_setup(struct mitee_dev *dev)
{
	u64 a[5] = { MITEE_RT_GET_SHM, 0, 0, 0, 0 };
	phys_addr_t start;
	size_t size;
	void *va;
	int rc;

	if (dev->pool_ready)
		return 0;
	if (!mitee_ipc_present())
		return -ENODEV;
	rc = mitee_ipc_round_trip(a);
	if (rc)
		return rc;
	if (a[2] != 1 || !a[1])
		return -EINVAL;
	if (a[0] > U64_MAX - a[1])
		return -EOVERFLOW;
	start = PAGE_ALIGN(a[0]);
	size = round_down(a[0] + a[1], PAGE_SIZE);
	if (size <= start || size - start < 0x2000)
		return -EINVAL;
	size -= start;
	va = memremap(start, size, MEMREMAP_WB);
	if (!va)
		return -ENOMEM;
	dev->pool = gen_pool_create(PAGE_SHIFT, -1);
	if (!dev->pool) {
		memunmap(va);
		return -ENOMEM;
	}
	rc = gen_pool_add_virt(dev->pool, (unsigned long)va, start, size, -1);
	if (rc) {
		gen_pool_destroy(dev->pool);
		dev->pool = NULL;
		memunmap(va);
		return rc;
	}
	dev->pool_va = va;
	dev->pool_pa = start;
	dev->pool_size = size;
	dev->pool_ready = true;
	return 0;
}

static int mitee_memlog_query_region(void)
{
	u64 a[5] = { MITEE_RT_GET_MEMLOG, 0, 0, 0, 0 };
	int rc;

	rc = mitee_ipc_round_trip(a);
	if (rc)
		return rc;
	if (!a[1])
		return -ENODEV;
	return mitee_memlog_set_region(a[0], a[1]);
}

/*
 * U53: the vendor initialises the cmd10 pool and cmd11 memlog region right
 * after the IPC probe.  If that is too early (IPC not present yet, or the
 * MiTEE VM handshake has not reached vm_state 3), retry lazily on the first
 * TEE ioctl / memlog access.  The mutex prevents concurrent round trips and
 * @late_init_next throttles repeated failures to once per second.
 */
#define MITEE_LATE_INIT_RETRY_JIFFIES	msecs_to_jiffies(1000)
void mitee_late_init(struct mitee_dev *dev)
{
	bool need_pool, need_memlog;
	int rc;

	if (!dev)
		dev = READ_ONCE(mitee_global);
	if (!dev)
		return;
	mutex_lock(&dev->late_init_lock);
	need_pool = !dev->pool_ready;
	need_memlog = !mitee_memlog_ready();
	if (!need_pool && !need_memlog)
		goto out;
	if (!mitee_ipc_present() || !mitee_ipc_ready())
		goto out;
	if (dev->late_init_next && time_before(jiffies, dev->late_init_next))
		goto out;

	if (need_pool) {
		rc = mitee_pool_setup(dev);
		if (rc)
			pr_warn_ratelimited("mitee_dlkm: deferred pool (cmd10) setup failed: %d\n",
					    rc);
		else
			pr_info("mitee_dlkm: deferred pool (cmd10) setup succeeded\n");
	}
	if (need_memlog) {
		rc = mitee_memlog_init();
		if (!rc)
			rc = mitee_memlog_query_region();
		if (rc)
			pr_warn_ratelimited("mitee_dlkm: deferred memlog (cmd11) setup failed: %d\n",
					    rc);
		else
			pr_info("mitee_dlkm: deferred memlog (cmd11) setup succeeded\n");
	}

	if (!dev->pool_ready || !mitee_memlog_ready())
		dev->late_init_next = jiffies + MITEE_LATE_INIT_RETRY_JIFFIES;
	else
		dev->late_init_next = 0;
out:
	mutex_unlock(&dev->late_init_lock);
}

static void mitee_pool_teardown(struct mitee_dev *dev)
{
	if (dev->pool)
		gen_pool_destroy(dev->pool);
	if (dev->pool_va)
		memunmap(dev->pool_va);
	dev->pool = NULL;
	dev->pool_va = NULL;
	dev->pool_ready = false;
}

static int __init mitee_init(void)
{
	struct device_node *np;
	struct mitee_dev *dev;
	bool tui;
	int rc;

	np = of_find_compatible_node(NULL, NULL, "xiaomi,mitee");
	if (!np) {
		pr_err("mitee_dlkm: missing xiaomi,mitee device tree node");
		return -ENODEV;
	}
	tui = of_property_read_bool(np, "tui-supported");
	of_node_put(np);

	dev = kzalloc(sizeof(*dev), GFP_KERNEL);
	if (!dev)
		return -ENOMEM;
	mutex_init(&dev->ctx_lock);
	INIT_LIST_HEAD(&dev->ctx_list);
	mutex_init(&dev->shm_lock);
	idr_init(&dev->shm_idr);
	INIT_LIST_HEAD(&dev->kshm_list);
	mutex_init(&dev->call_lock);
	atomic_set(&dev->task_id, 0);
	mutex_init(&dev->supp_lock);
	mutex_init(&dev->late_init_lock);
	init_waitqueue_head(&dev->supp_wq);
	init_completion(&dev->supp_avail);
	dev->supp_next_id = UINT_MAX;
	dev->tui_supported = tui;
	mitee_global = dev;

	rc = mitee_queue_init(&dev->queue);
	if (rc)
		goto err_free;
	rc = mitee_tee_devs_create(dev);
	if (rc)
		goto err_queue;

	/* Tolerate a missing/unready IPC: the TEE nodes still exist and
	 * all firmware calls fail with TEE_ERROR_COMMUNICATION as on the
	 * vendor driver before the VM reaches vm_state 3. */
	rc = mitee_ipc_init(dev);
	if (rc)
		pr_warn("mitee_dlkm: ipc init failed: %d", rc);

	if (mitee_ipc_present()) {
		u64 q[5] = { MITEE_RT_REG_QUEUE, (u64)dev->queue.pa,
			   (u64)dev->queue.size, 0, 0 };

		mitee_ipc_round_trip(q);
	}
	rc = mitee_memlog_init();
	if (rc)
		pr_warn("mitee_dlkm: memlog init failed: %d", rc);
	/* U53: only program cmd10/cmd11 once the MiTEE VM is ready; otherwise
	 * the first TEE ioctl / memlog access retries lazily. */
	mitee_late_init(dev);
	if (tui) {
		rc = mitee_tui_init();
		if (rc)
			pr_warn("mitee_dlkm: tui init failed: %d", rc);
	}
	return 0;

err_queue:
	mitee_queue_deinit(&dev->queue);
err_free:
	mitee_global = NULL;
	kfree(dev);
	return rc;
}

static void __exit mitee_exit(void)
{
	struct mitee_dev *dev = mitee_global;

	if (!dev)
		return;
	if (dev->tui_supported)
		mitee_tui_exit();
	mitee_shm_rm_cleanup();
	mitee_memlog_exit();
	mitee_ipc_exit();
	mitee_pool_teardown(dev);
	if (dev->queue_release_blocked)
		pr_err("mitee_dlkm: refusing to free queue pages still shared with peer\n");
	else
		mitee_queue_deinit(&dev->queue);
	mitee_tee_devs_destroy(dev);
	idr_destroy(&dev->shm_idr);
	mitee_global = NULL;
	kfree(dev);
}

module_init(mitee_init);
module_exit(mitee_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Clean-room MiTEE driver for Redmi K90 (annibale)");
MODULE_AUTHOR("clean-room reimplementation");
