// SPDX-License-Identifier: GPL-2.0-only
/*
 * TEE supplicant protocol for the clean-room mitee driver.
 * Mirrors optee_supp_recv/send of the vendor module (SPEC §4.8),
 * with defensive handling of malformed requests.
 */
#include "mitee.h"
#include <linux/jiffies.h>

#define MITEE_SUPP_MAX_PARAMS	31
#define MITEE_SUPP_MAX_BUF	0x400
#define TEE_ERR_COMM		0xffff000eU
#define MITEE_SUPP_TIMEOUT_MS	10000

#define TEE_SUPP_ATTR_SHM	0x103U

static void mitee_supp_req_free(struct mitee_supp_req *req)
{
	if (!req)
		return;
	kfree(req->params);
	kfree(req);
}

/* Mark the delivered request complete under supp_lock.  Returns true when
 * the waiter timed out/abandoned it earlier, so the caller (not the waiter)
 * owns the final free. */
static bool mitee_supp_finish_current_locked(struct mitee_dev *dev,
					     struct mitee_supp_req *req,
					     u32 ret)
{
	req->ret = ret;
	req->completed = true;
	dev->supp_current = NULL;
	dev->supp_next_id = UINT_MAX;
	complete(&req->done);
	return req->abandoned;
}

static struct mitee_supp_req *mitee_supp_take_pending(struct mitee_ctx *ctx)
{
	struct mitee_dev *dev = ctx->dev;
	struct mitee_supp_req *req = NULL;

	for (;;) {
		if (wait_event_interruptible(dev->supp_wq,
					     READ_ONCE(dev->supp_pending) != NULL ||
					     READ_ONCE(dev->supp_ctx) != ctx))
			return ERR_PTR(-ERESTARTSYS);
		mutex_lock(&dev->supp_lock);
		if (dev->supp_ctx != ctx) {
			mutex_unlock(&dev->supp_lock);
			return ERR_PTR(-ENODEV);
		}
		req = dev->supp_pending;
		if (req) {
			dev->supp_pending = NULL;
			/* Publish the current request atomically with the dequeue so a
			 * waiter timeout can always tell where its request lives. */
			dev->supp_current = req;
			break;
		}
		mutex_unlock(&dev->supp_lock);
	}
	mutex_unlock(&dev->supp_lock);
	return req;
}

int mitee_supp_thrd_req(struct mitee_ctx *ctx, u32 cmd, u32 num_params,
			struct mitee_msg_param *params)
{
	struct mitee_dev *dev = ctx->dev;
	struct mitee_supp_req *req;
	long wr;
	int ret, rc;
	bool done = false;

	if (num_params > 6)
		return -EINVAL;
	if (num_params && !params)
		return -EINVAL;

	req = kzalloc(sizeof(*req), GFP_KERNEL);
	if (!req)
		return -ENOMEM;
	req->cmd = cmd;
	req->num_params = num_params;
	if (num_params) {
		req->params = kmalloc(num_params * sizeof(*params), GFP_KERNEL);
		if (!req->params) {
			kfree(req);
			return -ENOMEM;
		}
		memcpy(req->params, params, num_params * sizeof(*params));
	}
	req->ret = TEE_ERR_COMM;
	init_completion(&req->done);

	mutex_lock(&dev->supp_lock);
	if (!dev->supp_ctx) {
		mutex_unlock(&dev->supp_lock);
		mitee_supp_req_free(req);
		/* No supplicant: report TEE_ERROR_COMMUNICATION (SPEC §4.8). */
		return TEE_ERR_COMM;
	}
	/* Explicitly single-outstanding: a request is either queued or delivered
	 * to the supplicant.  Concurrent TEE calls get a bounded -EBUSY rather
	 * than overwriting the current request. */
	if (dev->supp_pending || dev->supp_current) {
		mutex_unlock(&dev->supp_lock);
		mitee_supp_req_free(req);
		return -EBUSY;
	}
	req->id = ++dev->supp_id_gen;
	if (!req->id)
		req->id = ++dev->supp_id_gen;
	dev->supp_pending = req;
	wake_up_interruptible(&dev->supp_wq);
	mutex_unlock(&dev->supp_lock);

	wr = wait_for_completion_interruptible_timeout(&req->done,
						       msecs_to_jiffies(MITEE_SUPP_TIMEOUT_MS));
	if (wr > 0) {
		mutex_lock(&dev->supp_lock);
		ret = req->ret;
		mutex_unlock(&dev->supp_lock);
		if (req->num_params)
			memcpy(params, req->params,
			       req->num_params * sizeof(*params));
		mitee_supp_req_free(req);
		return ret;
	}

	/* Timeout (0) or a signal (<0).  The request may still be pending, may
	 * already have been delivered and completed, or may now be abandoned by
	 * us with the supplicant still owning the current slot. */
	rc = wr == 0 ? -ETIMEDOUT : (int)wr;
	mutex_lock(&dev->supp_lock);
	if (dev->supp_pending == req) {
		dev->supp_pending = NULL;
		mutex_unlock(&dev->supp_lock);
		mitee_supp_req_free(req);
		return rc;
	}
	if (req->completed) {
		done = true;
		ret = req->ret;
	} else if (dev->supp_current == req) {
		/* The supplicant already took it.  It must not touch the caller's
		 * buffers anymore, so keep only the request-owned parameters and
		 * let the later send/release free the request. */
		req->abandoned = true;
	} else {
		req->abandoned = true;
	}
	mutex_unlock(&dev->supp_lock);
	if (done) {
		if (req->num_params)
			memcpy(params, req->params,
			       req->num_params * sizeof(*params));
		mitee_supp_req_free(req);
		return ret;
	}
	return rc;
}

static bool is_supp_ctx(struct mitee_ctx *ctx)
{
	return ctx->supp && ctx->dev->supp_ctx == ctx;
}

int mitee_supp_recv(struct mitee_ctx *ctx, u64 ubuf, u64 buf_len)
{
	struct mitee_dev *dev = ctx->dev;
	struct mitee_supp_req *req;
	u8 *kbuf = NULL;
	u32 hdr[2], func, n, on;
	bool reserved, out_reserved;
	int ret = 0;
	u32 i, out_off;
	size_t need;

	if (!is_supp_ctx(ctx))
		return -EACCES;
	if (buf_len < 8 || buf_len > MITEE_SUPP_MAX_BUF)
		return -EINVAL;
	if (copy_from_user(hdr, (void __user *)ubuf, 8))
		return -EFAULT;
	n = hdr[1];
	if (n == 0 || n > MITEE_SUPP_MAX_PARAMS)
		return -EINVAL;
	need = 8 + (size_t)n * 0x20;
	if (buf_len != need)
		return -EINVAL;
	kbuf = kzalloc(need, GFP_KERNEL);
	if (!kbuf)
		return -ENOMEM;
	if (copy_from_user(kbuf, (void __user *)ubuf, need)) {
		ret = -EFAULT;
		goto out_free;
	}
	/* Validate input attributes: only 0 and 0x100 are legal. */
	reserved = false;
	for (i = 0; i < n; i++) {
		u64 attr = *(u64 *)(kbuf + 8 + i * 0x20);

		if (attr != 0 && attr != 0x100) {
			ret = -EINVAL;
			goto out_free;
		}
	}
	reserved = (*(u64 *)(kbuf + 8) == 0x100);

	req = mitee_supp_take_pending(ctx);
	if (IS_ERR(req)) {
		ret = PTR_ERR(req);
		goto out_free;
	}

	if (n < req->num_params + (reserved ? 1 : 0)) {
		/* Never leave a taken request in limbo: fail it so the
		 * TEE thread which owns @req is released and frees it.
		 * (The vendor re-queued it; that can deadlock an
		 * interrupted TEE thread waiting for completion.)
		 */
		mutex_lock(&dev->supp_lock);
		if (mitee_supp_finish_current_locked(dev, req, TEE_ERR_COMM)) {
			mutex_unlock(&dev->supp_lock);
			mitee_supp_req_free(req);
		} else {
			mutex_unlock(&dev->supp_lock);
		}
		ret = -EINVAL;
		goto out_free;
	}

	mutex_lock(&dev->supp_lock);
	if (reserved)
		dev->supp_next_id = UINT_MAX;
	else
		dev->supp_next_id = req->id;
	mutex_unlock(&dev->supp_lock);

	out_reserved = reserved;
	on = req->num_params + (out_reserved ? 1 : 0);
	func = req->cmd;

	memset(kbuf, 0, need);
	memcpy(kbuf, &func, 4);
	memcpy(kbuf + 4, &on, 4);
	out_off = 8;
	if (out_reserved) {
		u64 attr = TEE_SUPP_ATTR_SHM;
		u64 a = req->id;

		memcpy(kbuf + out_off, &attr, 8);
		memcpy(kbuf + out_off + 8, &a, 8);
		out_off += 0x20;
	}
	if (req->num_params) {
		if (out_off + (size_t)req->num_params * 0x20 > need) {
			ret = -EINVAL;
			goto out_requeue;
		}
		memcpy(kbuf + out_off, req->params,
		       (size_t)req->num_params * 0x20);
	}
	if (copy_to_user((void __user *)ubuf, kbuf,
			 8 + (size_t)on * 0x20)) {
		ret = -EFAULT;
		goto out_fail_req;
	}
	goto out_free;

out_requeue:
	mutex_lock(&dev->supp_lock);
	if (mitee_supp_finish_current_locked(dev, req, TEE_ERR_COMM)) {
		mutex_unlock(&dev->supp_lock);
		mitee_supp_req_free(req);
	} else {
		mutex_unlock(&dev->supp_lock);
	}
	goto out_free;

out_fail_req:
	mutex_lock(&dev->supp_lock);
	if (mitee_supp_finish_current_locked(dev, req, TEE_ERR_COMM)) {
		mutex_unlock(&dev->supp_lock);
		mitee_supp_req_free(req);
	} else {
		mutex_unlock(&dev->supp_lock);
	}
out_free:
	kfree(kbuf);
	return ret;
}

int mitee_supp_send(struct mitee_ctx *ctx, u64 ubuf, u64 buf_len)
{
	struct mitee_dev *dev = ctx->dev;
	struct mitee_supp_req *req;
	bool free_req;
	u8 *kbuf = NULL;
	u32 hdr[2], n, skip = 0, i;
	size_t need;
	int ret = 0;

	if (!is_supp_ctx(ctx))
		return -EACCES;
	if (buf_len < 8 || buf_len > MITEE_SUPP_MAX_BUF)
		return -EINVAL;
	if (copy_from_user(hdr, (void __user *)ubuf, 8))
		return -EFAULT;
	n = hdr[1];
	if (n == 0 || n > MITEE_SUPP_MAX_PARAMS)
		return -EINVAL;
	need = 8 + (size_t)n * 0x20;
	if (buf_len != need)
		return -EINVAL;
	kbuf = kzalloc(need, GFP_KERNEL);
	if (!kbuf)
		return -ENOMEM;
	if (copy_from_user(kbuf, (void __user *)ubuf, need)) {
		ret = -EFAULT;
		goto out_free;
	}

	mutex_lock(&dev->supp_lock);
	req = dev->supp_current;
	if (!req) {
		mutex_unlock(&dev->supp_lock);
		ret = -ENOENT;
		goto out_free;
	}
	if (dev->supp_next_id == UINT_MAX) {
		u64 attr = *(u64 *)(kbuf + 8);
		u64 id = *(u64 *)(kbuf + 16);

		if (attr != TEE_SUPP_ATTR_SHM || id != req->id) {
			mutex_unlock(&dev->supp_lock);
			ret = -EINVAL;
			goto out_free;
		}
		skip = 1;
	}
	if (n - skip != req->num_params) {
		mutex_unlock(&dev->supp_lock);
		ret = -EINVAL;
		goto out_free;
	}
	for (i = 0; i < req->num_params; i++) {
		const u8 *p = kbuf + 8 + (i + skip) * 0x20;
		u64 attr = *(const u64 *)p;
		u32 type = attr & 0xff;

		if (type == 6 || type == 7) {
			/* MEMREF_OUTPUT/INOUT: only the resulting size */
			req->params[i].b = *(const u64 *)(p + 16);
		} else if (type == 2 || type == 3) {
			/* VALUE_OUTPUT/INOUT */
			req->params[i].a = *(const u64 *)(p + 8);
			req->params[i].b = *(const u64 *)(p + 16);
			req->params[i].c = *(const u64 *)(p + 24);
		}
	}
	req->ret = hdr[0];
	req->completed = true;
	dev->supp_current = NULL;
	dev->supp_next_id = UINT_MAX;
	complete(&req->done);
	free_req = req->abandoned;
	mutex_unlock(&dev->supp_lock);
	if (free_req)
		mitee_supp_req_free(req);
out_free:
	kfree(kbuf);
	return ret;
}

void mitee_supp_release(struct mitee_dev *dev)
{
	struct mitee_supp_req *pending, *cur;
	bool free_pending = false, free_current = false;

	mutex_lock(&dev->supp_lock);
	pending = dev->supp_pending;
	dev->supp_pending = NULL;
	if (pending) {
		pending->ret = TEE_ERR_COMM;
		pending->completed = true;
		complete(&pending->done);
		free_pending = pending->abandoned;
	}
	cur = dev->supp_current;
	dev->supp_current = NULL;
	if (cur && cur != pending) {
		cur->ret = TEE_ERR_COMM;
		cur->completed = true;
		complete(&cur->done);
		free_current = cur->abandoned;
	} else if (cur) {
		free_current = false;
	}
	dev->supp_next_id = UINT_MAX;
	mutex_unlock(&dev->supp_lock);
	wake_up_interruptible(&dev->supp_wq);
	if (free_pending)
		mitee_supp_req_free(pending);
	if (free_current)
		mitee_supp_req_free(cur);
}
