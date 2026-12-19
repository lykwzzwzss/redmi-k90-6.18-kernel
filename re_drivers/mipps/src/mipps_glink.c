// SPDX-License-Identifier: GPL-2.0-only
/*
 * MiPPS PMIC-GLink transport (rewrite of mca_adsp_glink.ko, annibale/SM8750).
 *
 * Compared with the original binary this file:
 *  - validates every incoming length, owner, type, opcode, property and
 *    sequence number before completing a waiting request;
 *  - drops malformed or stale responses instead of completing the next
 *    request with stale data or a stale error;
 *  - synchronises ops unregistration against running state/notify callbacks
 *    and queued sync work;
 *  - supports both the main (0x800a) and QBG (0x8009) ops notification
 *    paths;
 *  - protects the global transport and in-flight requests with a lifecycle
 *    rwsem so remove() cannot race a transfer or callback;
 *  - unregisters both PMIC-GLink clients on remove (the original remove()
 *    was empty and leaked both clients).
 *
 * Wire protocol facts (all verified from mca_adsp_glink.ko, ELF 0x0000..):
 *  - request header 20 bytes: owner, type(1), opcode(1=read,2=write),
 *    prop_id, seq; followed by 256 payload bytes, total 276 (0x114).
 *  - response header 24 bytes: owner, type(1), opcode, prop_id, retcode,
 *    seq; followed by 256 payload bytes, total 280 (0x118).
 *  - notification header 16 bytes: owner, type(2), opcode, event; followed
 *    by payload (the original always passed 0x100 bytes to ops->notify).
 *  - seq is incremented once per request and must be echoed by ADSP.  A
 *    full 280-byte response with matching owner/opcode/property/seq is the
 *    only way to complete a waiting request.
 *  - a request sent while state != UP returns -107 (-ENOTCONN); timeout
 *    returns -110 (-ETIMEDOUT).  The synchronous helpers return the ADSP
 *    retcode field directly (0 on success).
 */
#include <linux/build_bug.h>
#include <linux/completion.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/refcount.h>
#include <linux/rwsem.h>
#include <linux/soc/qcom/qti_pmic_glink.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/workqueue.h>

#include "mipps_internal.h"

static_assert(sizeof(struct mipps_glink_req) == 276);
static_assert(sizeof(struct mipps_glink_rsp) == 280);
static_assert(offsetof(struct mipps_glink_req, seq) == 16);
static_assert(offsetof(struct mipps_glink_rsp, data) == 24);

struct mipps_glink_ops_slot {
	const struct mipps_glink_ops *ops;
	void			*priv;
	refcount_t		refs;
	struct completion	drained;
	bool			draining;
};

struct mipps_glink {
	struct device		*dev;
	struct pmic_glink_client	*client_main;
	struct pmic_glink_client	*client_qbg;
	struct mutex		rw_lock;	/* serialises requests */
	struct completion	done;
	int			state;		/* 1 = up, 0 = down */
	struct work_struct	sync_work;
	u32			seq;
	int			retcode;
	u8			rx_data[MIPPS_GLINK_DATA_SIZE];
	struct mutex		ops_lock;
	struct mipps_glink_ops_slot main_ops;
	struct mipps_glink_ops_slot qbg_ops;
	spinlock_t		state_lock;
	u32			state_gen;
	u32			sync_gen;
	bool			state_seen;
	bool			removing;
	spinlock_t		req_lock;
	bool			req_active;
	u32			req_owner;
	u32			req_opcode;
	u32			req_prop;
	u32			req_seq;
};

static struct mipps_glink *mipps_glink_dev;
static DECLARE_RWSEM(mipps_glink_life_lock);

static bool mipps_glink_slot_get(struct mipps_glink *g,
				 struct mipps_glink_ops_slot *slot,
				 const struct mipps_glink_ops **ops,
				 void **priv)
{
	mutex_lock(&g->ops_lock);
	if (!slot->ops) {
		mutex_unlock(&g->ops_lock);
		return false;
	}
	*ops = slot->ops;
	*priv = slot->priv;
	refcount_inc(&slot->refs);
	mutex_unlock(&g->ops_lock);
	return true;
}

static void mipps_glink_slot_put(struct mipps_glink *g,
				 struct mipps_glink_ops_slot *slot)
{
	if (refcount_dec_and_test(&slot->refs))
		complete(&slot->drained);
}

static void mipps_glink_dispatch_up(struct mipps_glink *g)
{
	struct mipps_glink_ops_slot *slots[2] = { &g->main_ops, &g->qbg_ops };
	int i;

	for (i = 0; i < 2; i++) {
		const struct mipps_glink_ops *ops;
		void *priv;

		if (!mipps_glink_slot_get(g, slots[i], &ops, &priv))
			continue;
		if (ops->up)
			ops->up(priv);
		mipps_glink_slot_put(g, slots[i]);
	}
}

static void mipps_glink_dispatch_down(struct mipps_glink *g)
{
	struct mipps_glink_ops_slot *slots[2] = { &g->main_ops, &g->qbg_ops };
	int i;

	for (i = 0; i < 2; i++) {
		const struct mipps_glink_ops *ops;
		void *priv;

		if (!mipps_glink_slot_get(g, slots[i], &ops, &priv))
			continue;
		if (ops->down)
			ops->down(priv);
		mipps_glink_slot_put(g, slots[i]);
	}
}

static void mipps_glink_dispatch_notify(struct mipps_glink *g, u32 owner,
					u32 event, const void *data, u32 len)
{
	struct mipps_glink_ops_slot *slot = (owner == MIPPS_GLINK_OWNER_QBG) ?
					    &g->qbg_ops : &g->main_ops;
	const struct mipps_glink_ops *ops;
	void *priv;

	if (!mipps_glink_slot_get(g, slot, &ops, &priv))
		return;
	if (ops->notify)
		ops->notify(event, data, len, priv);
	mipps_glink_slot_put(g, slot);
}

static int mipps_glink_slot_register(struct mipps_glink *g,
				     struct mipps_glink_ops_slot *slot,
				     const struct mipps_glink_ops *ops,
				     void *priv)
{
	int ret = 0;

	mutex_lock(&g->ops_lock);
	if (slot->ops || slot->draining) {
		ret = -EBUSY;
	} else {
		init_completion(&slot->drained);
		refcount_set(&slot->refs, 1);
		slot->priv = priv;
		slot->ops = ops;
	}
	mutex_unlock(&g->ops_lock);
	return ret;
}

static void mipps_glink_slot_unregister(struct mipps_glink *g,
				       struct mipps_glink_ops_slot *slot,
				       void *priv)
{
	bool wait = false;

	mutex_lock(&g->ops_lock);
	if (slot->ops && slot->priv == priv) {
		slot->ops = NULL;
		slot->priv = NULL;
		slot->draining = true;
		if (!refcount_dec_and_test(&slot->refs))
			wait = true;
	}
	mutex_unlock(&g->ops_lock);

	if (wait)
		wait_for_completion(&slot->drained);

	mutex_lock(&g->ops_lock);
	if (slot->draining)
		slot->draining = false;
	mutex_unlock(&g->ops_lock);
}

static void mipps_glink_sync_work(struct work_struct *work)
{
	struct mipps_glink *g = container_of(work, struct mipps_glink, sync_work);
	unsigned long flags;
	bool run;

	spin_lock_irqsave(&g->state_lock, flags);
	run = (READ_ONCE(g->state) == 1 && g->sync_gen == g->state_gen);
	spin_unlock_irqrestore(&g->state_lock, flags);
	if (run)
		mipps_glink_dispatch_up(g);
}

bool mipps_glink_driver_ready(void)
{
	bool ready;

	down_read(&mipps_glink_life_lock);
	ready = READ_ONCE(mipps_glink_dev) != NULL;
	up_read(&mipps_glink_life_lock);
	return ready;
}

bool mipps_glink_is_up(void)
{
	struct mipps_glink *g;
	bool up = false;

	down_read(&mipps_glink_life_lock);
	g = READ_ONCE(mipps_glink_dev);
	if (g)
		up = READ_ONCE(g->state) == 1;
	up_read(&mipps_glink_life_lock);
	return up;
}

int mipps_glink_register_ops(const struct mipps_glink_ops *ops, void *priv)
{
	struct mipps_glink *g;
	int ret;

	if (!ops)
		return -EINVAL;
	down_read(&mipps_glink_life_lock);
	g = READ_ONCE(mipps_glink_dev);
	if (!g) {
		up_read(&mipps_glink_life_lock);
		return -ENODEV;
	}
	ret = mipps_glink_slot_register(g, &g->main_ops, ops, priv);
	up_read(&mipps_glink_life_lock);
	return ret;
}

void mipps_glink_unregister_ops(void *priv)
{
	struct mipps_glink *g;

	down_read(&mipps_glink_life_lock);
	g = READ_ONCE(mipps_glink_dev);
	if (g)
		mipps_glink_slot_unregister(g, &g->main_ops, priv);
	up_read(&mipps_glink_life_lock);
}

int mipps_glink_qbg_register_ops(const struct mipps_glink_ops *ops, void *priv)
{
	struct mipps_glink *g;
	int ret;

	if (!ops)
		return -EINVAL;
	down_read(&mipps_glink_life_lock);
	g = READ_ONCE(mipps_glink_dev);
	if (!g) {
		up_read(&mipps_glink_life_lock);
		return -ENODEV;
	}
	ret = mipps_glink_slot_register(g, &g->qbg_ops, ops, priv);
	up_read(&mipps_glink_life_lock);
	return ret;
}

void mipps_glink_qbg_unregister_ops(void *priv)
{
	struct mipps_glink *g;

	down_read(&mipps_glink_life_lock);
	g = READ_ONCE(mipps_glink_dev);
	if (g)
		mipps_glink_slot_unregister(g, &g->qbg_ops, priv);
	up_read(&mipps_glink_life_lock);
}

/*
 * Complete the pending request only when every response field matches the
 * request currently on the wire.  Notifications are routed by owner to the
 * main or QBG ops slot.  Malformed or mismatched frames are dropped without
 * completing, so the caller times out instead of consuming stale data.
 */
static int mipps_glink_callback(void *priv, void *data, size_t len)
{
	struct mipps_glink *g = priv;
	struct mipps_glink_rsp *rsp = data;
	u32 type, owner, opcode, prop, retcode, seq;
	unsigned long flags;
	bool do_complete = false;

	if (!g || !data || len < 8)
		return 0;

	type = le32_to_cpu(rsp->type);
	owner = le32_to_cpu(rsp->owner);

	if (type == MIPPS_GLINK_TYPE_NOTIFY) {
		struct mipps_glink_notify *n = data;
		u32 event, payload_len;

		if (len < sizeof(*n)) {
			dev_err_ratelimited(g->dev,
				"short notify: owner=0x%x len=%zu\n",
				owner, len);
			return 0;
		}
		event = le32_to_cpu(n->event);
		payload_len = min_t(size_t, len - sizeof(*n),
				    MIPPS_GLINK_DATA_SIZE);
		mipps_glink_dispatch_notify(g, owner, event, n->data,
					    payload_len);
		return 0;
	}

	if (type != MIPPS_GLINK_TYPE_REQ_RESP) {
		dev_err_ratelimited(g->dev,
			"unsupported glink type %u owner=0x%x len=%zu\n",
			type, owner, len);
		return 0;
	}
	if (len != MIPPS_GLINK_RESP_LEN) {
		dev_err_ratelimited(g->dev,
			"bad response length %zu owner=0x%x\n", len, owner);
		return 0;
	}

	opcode = le32_to_cpu(rsp->opcode);
	prop = le32_to_cpu(rsp->prop_id);
	retcode = le32_to_cpu(rsp->retcode);
	seq = le32_to_cpu(rsp->seq);

	spin_lock_irqsave(&g->req_lock, flags);
	if (!g->req_active || owner != g->req_owner ||
	    opcode != g->req_opcode || prop != g->req_prop ||
	    seq != g->req_seq) {
		spin_unlock_irqrestore(&g->req_lock, flags);
		dev_err_ratelimited(g->dev,
			"late/mismatched response owner=0x%x op=%u prop=0x%x seq=%u (active=%d)\n",
			owner, opcode, prop, seq, g->req_active);
		return 0;
	}
	if (retcode == 0 && opcode == MIPPS_GLINK_OPCODE_READ)
		memcpy(g->rx_data, rsp->data, MIPPS_GLINK_DATA_SIZE);
	WRITE_ONCE(g->retcode, (int)retcode);
	g->req_active = false;
	do_complete = true;
	spin_unlock_irqrestore(&g->req_lock, flags);
	if (do_complete)
		complete(&g->done);
	return 0;
}

/* PMIC-GLINK invokes this entry asynchronously.  Take the lifecycle read
 * lock and re-check the published transport before touching g, so a callback
 * racing remove() either completes before remove can proceed or observes a
 * different/NULL global and drops without dereferencing freed memory. */
static int mipps_glink_msg_cb(void *priv, void *data, size_t len)
{
	struct mipps_glink *g = priv;
	int rc;

	down_read(&mipps_glink_life_lock);
	if (READ_ONCE(mipps_glink_dev) != g) {
		up_read(&mipps_glink_life_lock);
		return 0;
	}
	rc = mipps_glink_callback(g, data, len);
	up_read(&mipps_glink_life_lock);
	return rc;
}

static void mipps_glink_state_cb(void *priv, enum pmic_glink_state state)
{
	struct mipps_glink *g = priv;
	unsigned long flags;
	bool up = (state == PMIC_GLINK_STATE_UP);

	spin_lock_irqsave(&g->state_lock, flags);
	if (g->removing) {
		spin_unlock_irqrestore(&g->state_lock, flags);
		return;
	}
	g->state_seen = true;
	g->state_gen++;
	if (up) {
		WRITE_ONCE(g->state, 1);
		g->sync_gen = g->state_gen;
		queue_work_on(WORK_CPU_UNBOUND, system_wq, &g->sync_work);
	} else {
		WRITE_ONCE(g->state, 0);
	}
	spin_unlock_irqrestore(&g->state_lock, flags);

	if (up)
		return;
	/* Down is delivered synchronously, as in the original. */
	mipps_glink_dispatch_down(g);
}

static int mipps_glink_xfer(u32 owner, u32 opcode, u32 prop,
			    const void *out, u32 out_len,
			    void *in, u32 in_len)
{
	struct mipps_glink *g;
	struct mipps_glink_req req;
	struct pmic_glink_client *client;
	unsigned long flags;
	u32 seq;
	int ret;

	down_read(&mipps_glink_life_lock);
	g = READ_ONCE(mipps_glink_dev);
	if (!g) {
		ret = -ENODEV;
		goto out_life;
	}
	if (out_len > MIPPS_GLINK_DATA_MAX || in_len > MIPPS_GLINK_DATA_MAX) {
		ret = -EINVAL;
		goto out_life;
	}
	if ((out_len && !out) || (in_len && !in)) {
		ret = -EINVAL;
		goto out_life;
	}

	mutex_lock(&g->rw_lock);
	if (READ_ONCE(g->state) != 1) {
		ret = -ENOTCONN;
		goto out_unlock;
	}

	memset(&req, 0, sizeof(req));
	req.owner = cpu_to_le32(owner);
	req.type = cpu_to_le32(MIPPS_GLINK_TYPE_REQ_RESP);
	req.opcode = cpu_to_le32(opcode);
	req.prop_id = cpu_to_le32(prop);
	seq = READ_ONCE(g->seq) + 1;
	WRITE_ONCE(g->seq, seq);
	req.seq = cpu_to_le32(seq);
	if (out_len)
		memcpy(req.data, out, out_len);

	reinit_completion(&g->done);
	WRITE_ONCE(g->retcode, 0);
	spin_lock_irqsave(&g->req_lock, flags);
	g->req_active = true;
	g->req_owner = owner;
	g->req_opcode = opcode;
	g->req_prop = prop;
	g->req_seq = seq;
	spin_unlock_irqrestore(&g->req_lock, flags);

	/* The original sends every owner through client #1 (main).  The QBG
	 * client exists for receiving owner 0x8009 notifications. */
	client = g->client_main;
	if (!client) {
		ret = -ENOTCONN;
		goto out_req;
	}
	ret = pmic_glink_write(client, &req, sizeof(req));
	if (ret)
		goto out_req;

	if (!wait_for_completion_timeout(&g->done, MIPPS_GLINK_TIMEOUT)) {
		dev_err_ratelimited(g->dev, "timeout prop=0x%x\n", prop);
		ret = -ETIMEDOUT;
		goto out_req;
	}

	ret = READ_ONCE(g->retcode);
	if (!ret && in_len)
		memcpy(in, g->rx_data, in_len);

out_req:
	spin_lock_irqsave(&g->req_lock, flags);
	g->req_active = false;
	spin_unlock_irqrestore(&g->req_lock, flags);
out_unlock:
	mutex_unlock(&g->rw_lock);
out_life:
	up_read(&mipps_glink_life_lock);
	return ret;
}

int mipps_glink_read_prop(u32 prop, void *data, u32 len)
{
	return mipps_glink_xfer(MIPPS_GLINK_OWNER_MAIN, MIPPS_GLINK_OPCODE_READ,
				prop, NULL, 0, data, len);
}

int mipps_glink_write_prop(u32 prop, const void *data, u32 len)
{
	return mipps_glink_xfer(MIPPS_GLINK_OWNER_MAIN, MIPPS_GLINK_OPCODE_WRITE,
				prop, data, len, NULL, 0);
}

int mipps_glink_qbg_read_prop(u32 prop, void *data, u32 len)
{
	return mipps_glink_xfer(MIPPS_GLINK_OWNER_QBG, MIPPS_GLINK_OPCODE_READ,
				prop, NULL, 0, data, len);
}

int mipps_glink_qbg_write_prop(u32 prop, const void *data, u32 len)
{
	return mipps_glink_xfer(MIPPS_GLINK_OWNER_QBG, MIPPS_GLINK_OPCODE_WRITE,
				prop, data, len, NULL, 0);
}

static const struct of_device_id mipps_glink_of_match[] = {
	{ .compatible = "mca,adsp_glink" },
	{ }
};
MODULE_DEVICE_TABLE(of, mipps_glink_of_match);

static int mipps_glink_probe(struct platform_device *pdev)
{
	struct mipps_glink *g;
	struct pmic_glink_client_data cd;
	unsigned long flags;
	int ret;

	g = devm_kzalloc(&pdev->dev, sizeof(*g), GFP_KERNEL);
	if (!g)
		return -ENOMEM;

	g->dev = &pdev->dev;
	mutex_init(&g->rw_lock);
	init_completion(&g->done);
	mutex_init(&g->ops_lock);
	spin_lock_init(&g->state_lock);
	spin_lock_init(&g->req_lock);
	INIT_WORK(&g->sync_work, mipps_glink_sync_work);
	WRITE_ONCE(g->state, 0);
	WRITE_ONCE(g->seq, 0);
	WRITE_ONCE(g->retcode, 0);
	g->state_gen = 0;
	g->sync_gen = 0;
	g->state_seen = false;
	g->removing = false;
	g->req_active = false;

	memset(&cd, 0, sizeof(cd));
	cd.name = "mca_adap_glink";
	cd.id = MIPPS_GLINK_OWNER_MAIN;
	cd.priv = g;
	cd.msg_cb = mipps_glink_msg_cb;
	cd.state_cb = mipps_glink_state_cb;
	g->client_main = pmic_glink_register_client(&pdev->dev, &cd);
	if (IS_ERR(g->client_main)) {
		ret = PTR_ERR(g->client_main);
		if (ret != -EPROBE_DEFER)
			dev_err(&pdev->dev,
				"register pmic_glink client failed: %d\n", ret);
		return ret;
	}

	cd.name = "mca_adap_qbg_glink";
	cd.id = MIPPS_GLINK_OWNER_QBG;
	g->client_qbg = pmic_glink_register_client(&pdev->dev, &cd);
	if (IS_ERR(g->client_qbg)) {
		ret = PTR_ERR(g->client_qbg);
		pmic_glink_unregister_client(g->client_main);
		g->client_main = NULL;
		if (ret != -EPROBE_DEFER)
			dev_err(&pdev->dev,
				"register qbg glink client failed: %d\n", ret);
		return ret;
	}

	platform_set_drvdata(pdev, g);
	down_write(&mipps_glink_life_lock);
	if (READ_ONCE(mipps_glink_dev)) {
		up_write(&mipps_glink_life_lock);
		pmic_glink_unregister_client(g->client_qbg);
		pmic_glink_unregister_client(g->client_main);
		g->client_qbg = NULL;
		g->client_main = NULL;
		return -EBUSY;
	}
	WRITE_ONCE(mipps_glink_dev, g);
	/* pmic_glink_register_client() succeeds only while the QTI PMIC-GLINK
	 * core is currently up, so use that as the initial snapshot.  Any state
	 * callback that ran during registration set state_seen and therefore
	 * wins over this fallback (in particular a concurrent DOWN event). */
	spin_lock_irqsave(&g->state_lock, flags);
	if (!g->state_seen) {
		WRITE_ONCE(g->state, 1);
		g->state_gen++;
		g->sync_gen = g->state_gen;
	}
	spin_unlock_irqrestore(&g->state_lock, flags);
	up_write(&mipps_glink_life_lock);
	dev_info(&pdev->dev, "MiPPS PMIC-GLink transport ready\n");
	return 0;
}

static void mipps_glink_remove(struct platform_device *pdev)
{
	struct mipps_glink *g = platform_get_drvdata(pdev);
	unsigned long flags;

	if (!g)
		return;

	down_write(&mipps_glink_life_lock);
	if (READ_ONCE(mipps_glink_dev) == g)
		WRITE_ONCE(mipps_glink_dev, NULL);
	/* Stop new transfers and invalidate any queued UP work before telling
	 * registered consumers that the link is down. */
	spin_lock_irqsave(&g->state_lock, flags);
	g->removing = true;
	WRITE_ONCE(g->state, 0);
	g->state_gen++;
	g->state_seen = true;
	spin_unlock_irqrestore(&g->state_lock, flags);
	cancel_work_sync(&g->sync_work);
	mipps_glink_dispatch_down(g);
	if (g->client_qbg) {
		pmic_glink_unregister_client(g->client_qbg);
		g->client_qbg = NULL;
	}
	if (g->client_main) {
		pmic_glink_unregister_client(g->client_main);
		g->client_main = NULL;
	}
	platform_set_drvdata(pdev, NULL);
	up_write(&mipps_glink_life_lock);
}

struct platform_driver mipps_glink_driver = {
	.probe		= mipps_glink_probe,
	.remove		= mipps_glink_remove,
	.driver		= {
		.name			= "mipps_glink",
		.of_match_table		= mipps_glink_of_match,
	},
};
