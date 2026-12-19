// SPDX-License-Identifier: GPL-2.0-only
/* Host-side unit test for MiPPS PMIC-GLink validation and lifecycle
 * (S-P1-07, S-P1-08, S-P1-09). */
#define UT_REAL_MUTEX 1
#include <ut_kernel.h>
#include <stdio.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include "../../mipps/src/mipps_glink.c"

static int failures;
static int checks;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

struct ut_pmic_client {
	struct pmic_glink_client client;
	bool active;
};

static struct ut_pmic_client ut_clients[2];
static int ut_client_count;
static int ut_register_count;
static int ut_unregister_count;
static int ut_write_count;
static int ut_write_ret;
static int ut_register_state_down;
static struct pmic_glink_client *ut_last_write_client;
static u32 ut_last_write_owner;
static u32 ut_last_write_opcode;
static u32 ut_last_write_prop;
static u32 ut_last_write_seq;
static void (*ut_write_hook)(struct pmic_glink_client *client,
			     const void *data, size_t len);

struct pmic_glink_client *pmic_glink_register_client(struct device *dev,
				const struct pmic_glink_client_data *cd)
{
	struct ut_pmic_client *u;

	(void)dev;
	ut_register_count++;
	if (ut_client_count >= (int)ARRAY_SIZE(ut_clients))
		return ERR_PTR(-ENOSPC);
	u = &ut_clients[ut_client_count++];
	memset(u, 0, sizeof(*u));
	u->active = true;
	u->client.name = cd->name;
	u->client.id = cd->id;
	u->client.priv = cd->priv;
	u->client.msg_cb = cd->msg_cb;
	u->client.state_cb = cd->state_cb;
	if (ut_register_state_down && cd->id == MIPPS_GLINK_OWNER_MAIN &&
	    cd->state_cb)
		cd->state_cb(cd->priv, PMIC_GLINK_STATE_DOWN);
	return &u->client;
}

int pmic_glink_unregister_client(struct pmic_glink_client *client)
{
	int i;

	ut_unregister_count++;
	for (i = 0; i < ut_client_count; i++) {
		if (&ut_clients[i].client == client) {
			ut_clients[i].active = false;
			return 0;
		}
	}
	return -ENODEV;
}

int pmic_glink_write(struct pmic_glink_client *client, void *data,
			    size_t len)
{
	const struct mipps_glink_req *req = data;

	ut_write_count++;
	ut_last_write_client = client;
	if (len >= sizeof(*req)) {
		ut_last_write_owner = le32_to_cpu(req->owner);
		ut_last_write_opcode = le32_to_cpu(req->opcode);
		ut_last_write_prop = le32_to_cpu(req->prop_id);
		ut_last_write_seq = le32_to_cpu(req->seq);
	} else {
		ut_last_write_owner = 0;
		ut_last_write_opcode = 0;
		ut_last_write_prop = 0;
		ut_last_write_seq = 0;
	}
	if (ut_write_hook)
		ut_write_hook(client, data, len);
	return ut_write_ret;
}

static void reset_glink_test(void)
{
	ut_client_count = 0;
	ut_register_count = 0;
	ut_unregister_count = 0;
	ut_write_count = 0;
	ut_write_ret = 0;
	ut_register_state_down = 0;
	ut_last_write_client = NULL;
	ut_last_write_owner = 0;
	ut_last_write_opcode = 0;
	ut_last_write_prop = 0;
	ut_last_write_seq = 0;
	ut_write_hook = NULL;
	mipps_glink_dev = NULL;
}

static int probe_glink(struct platform_device *pdev)
{
	memset(pdev, 0, sizeof(*pdev));
	return mipps_glink_probe(pdev);
}

enum ut_reply_mode {
	UT_REPLY_ECHO,
	UT_REPLY_NONE,
	UT_REPLY_BAD_OWNER,
	UT_REPLY_BAD_OPCODE,
	UT_REPLY_BAD_PROP,
	UT_REPLY_BAD_SEQ,
	UT_REPLY_SHORT,
	UT_REPLY_ERROR,
	UT_REPLY_ERROR_STALE_SEQ,
	UT_REPLY_TYPE3,
};

static enum ut_reply_mode ut_reply_mode;
static u8 ut_reply_byte = 0xaa;

static void make_rsp(struct mipps_glink_rsp *rsp,
		     const struct mipps_glink_req *req)
{
	memset(rsp, 0, sizeof(*rsp));
	rsp->owner = req->owner;
	rsp->type = cpu_to_le32(MIPPS_GLINK_TYPE_REQ_RESP);
	rsp->opcode = req->opcode;
	rsp->prop_id = req->prop_id;
	rsp->retcode = 0;
	rsp->seq = req->seq;
	memset(rsp->data, ut_reply_byte, sizeof(rsp->data));
}

static void protocol_write_hook(struct pmic_glink_client *client,
				const void *data, size_t len)
{
	const struct mipps_glink_req *req = data;
	struct mipps_glink_rsp rsp;
	struct mipps_glink *g = client->priv;
	u32 seq;

	if (ut_reply_mode == UT_REPLY_NONE)
		return;
	make_rsp(&rsp, req);
	seq = le32_to_cpu(req->seq);
	switch (ut_reply_mode) {
	case UT_REPLY_BAD_OWNER:
		rsp.owner = cpu_to_le32(le32_to_cpu(req->owner) + 1);
		break;
	case UT_REPLY_BAD_OPCODE:
		rsp.opcode = cpu_to_le32(MIPPS_GLINK_OPCODE_WRITE);
		break;
	case UT_REPLY_BAD_PROP:
		rsp.prop_id = cpu_to_le32(le32_to_cpu(req->prop_id) + 1);
		break;
	case UT_REPLY_BAD_SEQ:
		rsp.seq = cpu_to_le32(seq + 1);
		break;
	case UT_REPLY_SHORT:
		mipps_glink_callback(g, &rsp, 24);
		return;
	case UT_REPLY_ERROR:
		rsp.retcode = cpu_to_le32(0xdead);
		break;
	case UT_REPLY_ERROR_STALE_SEQ:
		rsp.retcode = cpu_to_le32(0xdead);
		rsp.seq = cpu_to_le32(seq - 1);
		break;
	case UT_REPLY_TYPE3:
		rsp.type = cpu_to_le32(3);
		break;
	default:
		break;
	}
	mipps_glink_callback(g, &rsp, sizeof(rsp));
	(void)len;
}

/* S-P1-07: only a full 280-byte response with matching owner, type, opcode,
 * property and sequence may complete the pending request. */
static void test_response_validation(void)
{
	struct platform_device pdev;
	struct mipps_glink *g;
	u32 out;

	reset_glink_test();
	CHECK(probe_glink(&pdev) == 0, "Glink probe succeeds");
	g = mipps_glink_dev;
	CHECK(g != NULL, "Glink transport is published");
	if (!g)
		return;
	ut_write_hook = protocol_write_hook;
	ut_reply_mode = UT_REPLY_ECHO;
	ut_reply_byte = 0x5a;
	out = 0;
	CHECK(mipps_glink_read_prop(0x1234, &out, 4) == 0,
	      "matching read response completes");
	CHECK(out == 0x5a5a5a5a, "read response payload is copied");

	/* Malformed, mismatched and stale error responses must time out. */
	{
		static const enum ut_reply_mode bad_modes[] = {
			UT_REPLY_BAD_OWNER, UT_REPLY_BAD_OPCODE,
			UT_REPLY_BAD_PROP, UT_REPLY_BAD_SEQ,
			UT_REPLY_SHORT, UT_REPLY_TYPE3,
		};
		int variant;

	for (variant = 0; variant < (int)ARRAY_SIZE(bad_modes); variant++) {
		int rc;

		ut_reply_mode = bad_modes[variant];
		out = 0x55555555;
		rc = mipps_glink_read_prop(0x1234, &out, 4);
		CHECK(rc == -ETIMEDOUT,
		      "invalid/mismatched response causes -ETIMEDOUT");
		CHECK(out == 0x55555555,
		      "invalid response does not overwrite caller data");
	}
	}

	/* An error response with the matching sequence is delivered as a
	 * retcode; a stale error response must not be. */
	ut_reply_mode = UT_REPLY_ERROR;
	CHECK(mipps_glink_read_prop(0x1234, &out, 4) == 0xdead,
	      "matching error response returns its retcode");
	ut_reply_mode = UT_REPLY_ERROR_STALE_SEQ;
	CHECK(mipps_glink_read_prop(0x1234, &out, 4) == -ETIMEDOUT,
	      "stale error response does not complete the next request");

	/* The QBG owner request must be sent through the main client, as in
	 * the original driver; client_qbg only receives 0x8009 notifications. */
	ut_reply_mode = UT_REPLY_ECHO;
	CHECK(mipps_glink_qbg_read_prop(0x1234, &out, 4) == 0,
	      "QBG read request succeeds");
	CHECK(ut_last_write_client == g->client_main,
	      "QBG request is sent through the main pmic_glink client");
	CHECK(ut_last_write_owner == MIPPS_GLINK_OWNER_QBG,
	      "QBG request keeps owner 0x8009");

	/* A failed pmic_glink_write clears the pending request. */
	ut_reply_mode = UT_REPLY_NONE;
	ut_write_ret = -EIO;
	CHECK(mipps_glink_read_prop(0x1234, &out, 4) == -EIO,
	      "pmic_glink_write failure is propagated");
	ut_write_ret = 0;
	ut_reply_mode = UT_REPLY_ECHO;
	CHECK(mipps_glink_read_prop(0x1234, &out, 4) == 0,
	      "a later request works after a write failure");

	mipps_glink_remove(&pdev);
}

static int ut_main_notify, ut_qbg_notify;
static u32 ut_main_event, ut_qbg_event;

static void main_notify_cb(u32 event, const void *data, u32 len, void *priv)
{ (void)data; (void)len; (void)priv; ut_main_notify++; ut_main_event = event; }
static void qbg_notify_cb(u32 event, const void *data, u32 len, void *priv)
{ (void)data; (void)len; (void)priv; ut_qbg_notify++; ut_qbg_event = event; }

static const struct mipps_glink_ops ut_main_ops = { .notify = main_notify_cb };
static const struct mipps_glink_ops ut_qbg_ops = { .notify = qbg_notify_cb };

/* S-P1-09: notifications are routed by owner to the main or QBG ops slot;
 * S-P1-08: unregister waits for a running notify callback before returning. */
static void test_notify_and_ops_unregister(void)
{
	struct platform_device pdev;
	struct mipps_glink *g;
	u8 notify[24];
	struct mipps_glink_notify *n = (struct mipps_glink_notify *)notify;
	int i;

	reset_glink_test();
	CHECK(probe_glink(&pdev) == 0, "Glink probe before notify test");
	g = mipps_glink_dev;
	if (!g)
		return;
	CHECK(mipps_glink_register_ops(&ut_main_ops, &ut_main_notify) == 0,
	      "main ops registration succeeds");
	CHECK(mipps_glink_qbg_register_ops(&ut_qbg_ops, &ut_qbg_notify) == 0,
	      "QBG ops registration succeeds");
	memset(notify, 0, sizeof(notify));
	n->owner = cpu_to_le32(MIPPS_GLINK_OWNER_MAIN);
	n->type = cpu_to_le32(MIPPS_GLINK_TYPE_NOTIFY);
	n->opcode = cpu_to_le32(1);
	n->event = cpu_to_le32(0x11);
	mipps_glink_callback(g, notify, sizeof(notify));
	CHECK(ut_main_notify == 1 && ut_main_event == 0x11,
	      "main notification reaches main ops");
	CHECK(ut_qbg_notify == 0, "main notification does not reach QBG ops");
	memset(notify, 0, sizeof(notify));
	n->owner = cpu_to_le32(MIPPS_GLINK_OWNER_QBG);
	n->type = cpu_to_le32(MIPPS_GLINK_TYPE_NOTIFY);
	n->event = cpu_to_le32(0x22);
	mipps_glink_callback(g, notify, sizeof(notify));
	CHECK(ut_qbg_notify == 1 && ut_qbg_event == 0x22,
	      "QBG notification reaches QBG ops");
	CHECK(ut_main_notify == 1, "QBG notification does not reach main ops");

	/* Short notifications are dropped without dispatching. */
	mipps_glink_callback(g, notify, 8);
	CHECK(ut_qbg_notify == 1, "short notification is dropped");
	(void)i;

	mipps_glink_unregister_ops(&ut_main_notify);
	mipps_glink_qbg_unregister_ops(&ut_qbg_notify);
	mipps_glink_remove(&pdev);
}

/* S-P1-08: a queued sync_work from an earlier UP must not run ops->up after
 * the link has already gone DOWN. */
static int ut_up_calls;
static int ut_down_calls;
static void test_up_cb(void *priv) { (void)priv; ut_up_calls++; }
static void test_down_cb(void *priv) { (void)priv; ut_down_calls++; }
static const struct mipps_glink_ops ut_state_ops = {
	.up = test_up_cb,
	.down = test_down_cb,
};

static void test_sync_work_generation(void)
{
	struct platform_device pdev;
	struct mipps_glink *g;

	reset_glink_test();
	ut_up_calls = 0;
	ut_down_calls = 0;
	CHECK(probe_glink(&pdev) == 0, "Glink probe before work test");
	g = mipps_glink_dev;
	if (!g)
		return;
	CHECK(mipps_glink_register_ops(&ut_state_ops, NULL) == 0,
	      "state ops registration succeeds");
	mipps_glink_state_cb(g, PMIC_GLINK_STATE_UP);
	CHECK(ut_up_calls == 0, "UP callback is deferred to sync_work");
	CHECK(g->sync_work.pending, "state_cb queues sync_work");
	mipps_glink_state_cb(g, PMIC_GLINK_STATE_DOWN);
	CHECK(ut_down_calls == 1, "DOWN callback is delivered synchronously");
	mipps_glink_sync_work(&g->sync_work);
	CHECK(ut_up_calls == 0, "stale queued UP work is discarded after DOWN");

	mipps_glink_state_cb(g, PMIC_GLINK_STATE_UP);
	mipps_glink_sync_work(&g->sync_work);
	CHECK(ut_up_calls == 1, "current UP work still delivers ops->up");
	mipps_glink_remove(&pdev);
}

static volatile int ut_ops_entered;
static volatile int ut_ops_release;
static volatile int ut_ops_returned;

static void blocking_notify_cb(u32 event, const void *data, u32 len, void *priv)
{
	(void)event; (void)data; (void)len; (void)priv;
	__atomic_store_n(&ut_ops_entered, 1, __ATOMIC_RELEASE);
	while (!__atomic_load_n(&ut_ops_release, __ATOMIC_ACQUIRE))
		sched_yield();
	__atomic_store_n(&ut_ops_returned, 1, __ATOMIC_RELEASE);
}

static const struct mipps_glink_ops ut_block_ops = {
	.notify = blocking_notify_cb,
};

struct ut_ops_thread_arg {
	void *priv;
	int done;
	int ret;
};

static void *unregister_thread(void *arg)
{
	struct ut_ops_thread_arg *a = arg;

	mipps_glink_unregister_ops(a->priv);
	__atomic_store_n(&a->done, 1, __ATOMIC_RELEASE);
	return NULL;
}

struct ut_callback_thread_arg {
	struct mipps_glink *g;
};

static void *notify_thread(void *arg)
{
	struct ut_callback_thread_arg *a = arg;
	u8 notify[24];
	struct mipps_glink_notify *n = (struct mipps_glink_notify *)notify;

	memset(notify, 0, sizeof(notify));
	n->owner = cpu_to_le32(MIPPS_GLINK_OWNER_MAIN);
	n->type = cpu_to_le32(MIPPS_GLINK_TYPE_NOTIFY);
	n->event = cpu_to_le32(0x33);
	mipps_glink_callback(a->g, notify, sizeof(notify));
	return NULL;
}

static void *notify_msg_thread(void *arg)
{
	struct ut_callback_thread_arg *a = arg;
	u8 notify[24];
	struct mipps_glink_notify *n = (struct mipps_glink_notify *)notify;

	memset(notify, 0, sizeof(notify));
	n->owner = cpu_to_le32(MIPPS_GLINK_OWNER_MAIN);
	n->type = cpu_to_le32(MIPPS_GLINK_TYPE_NOTIFY);
	n->event = cpu_to_le32(0x33);
	mipps_glink_msg_cb(a->g, notify, sizeof(notify));
	return NULL;
}

/* S-P1-08: unregister_ops must wait for a callback that already acquired
 * the ops reference. */
static void test_unregister_waits_for_callback(void)
{
	struct platform_device pdev;
	struct ut_callback_thread_arg cb_arg;
	struct ut_ops_thread_arg unreg_arg;
	pthread_t cb_thread, unreg_thread;

	reset_glink_test();
	ut_ops_entered = 0;
	ut_ops_release = 0;
	ut_ops_returned = 0;
	CHECK(probe_glink(&pdev) == 0, "Glink probe before unregister test");
	if (!mipps_glink_dev)
		return;
	CHECK(mipps_glink_register_ops(&ut_block_ops, NULL) == 0,
	      "blocking ops registration succeeds");
	cb_arg.g = mipps_glink_dev;
	memset(&unreg_arg, 0, sizeof(unreg_arg));
	CHECK(pthread_create(&cb_thread, NULL, notify_thread, &cb_arg) == 0,
	      "notify callback thread starts");
	while (!__atomic_load_n(&ut_ops_entered, __ATOMIC_ACQUIRE))
		sched_yield();
	CHECK(pthread_create(&unreg_thread, NULL, unregister_thread, &unreg_arg) == 0,
	      "ops unregister thread starts");
	usleep(50000);
	CHECK(!__atomic_load_n(&unreg_arg.done, __ATOMIC_ACQUIRE),
	      "unregister waits for an in-flight notify callback");
	__atomic_store_n(&ut_ops_release, 1, __ATOMIC_RELEASE);
	pthread_join(cb_thread, NULL);
	pthread_join(unreg_thread, NULL);
	CHECK(__atomic_load_n(&ut_ops_returned, __ATOMIC_ACQUIRE),
	      "in-flight callback completed");
	CHECK(unreg_arg.done, "unregister completes after the callback");
	mipps_glink_remove(&pdev);
}

/* S-P1-09: remove() must deliver DOWN, unregister both clients and clear the
 * global before the transport can be freed. */
static void test_remove_delivers_down(void)
{
	struct platform_device pdev;
	struct mipps_glink *g;
	int unreg_before;

	reset_glink_test();
	ut_up_calls = 0;
	ut_down_calls = 0;
	CHECK(probe_glink(&pdev) == 0, "Glink probe before remove test");
	g = mipps_glink_dev;
	if (!g)
		return;
	CHECK(mipps_glink_register_ops(&ut_state_ops, NULL) == 0,
	      "state ops registration before remove");
	mipps_glink_state_cb(g, PMIC_GLINK_STATE_UP);
	unreg_before = ut_unregister_count;
	mipps_glink_remove(&pdev);
	CHECK(ut_down_calls == 1, "remove delivers the DOWN callback");
	CHECK(ut_unregister_count == unreg_before + 2,
	      "remove unregisters both pmic_glink clients");
	CHECK(mipps_glink_dev == NULL, "remove clears the global transport");
	CHECK(!mipps_glink_driver_ready(), "transport is not ready after remove");
}

/* S-P1-09: a probe-time state_cb DOWN must not be overwritten by a later
 * unconditional state=1 in probe. */
static void test_probe_state_callback_wins(void)
{
	struct platform_device pdev;

	reset_glink_test();
	ut_register_state_down = 1;
	CHECK(probe_glink(&pdev) == 0, "Glink probe with early DOWN succeeds");
	CHECK(!mipps_glink_is_up(),
	      "probe does not overwrite a DOWN state callback");
	if (mipps_glink_dev)
		mipps_glink_remove(&pdev);
}

static volatile int ut_write_entered;
static volatile int ut_write_release;

static void blocking_write_hook(struct pmic_glink_client *client,
				const void *data, size_t len)
{
	(void)client; (void)data; (void)len;
	__atomic_store_n(&ut_write_entered, 1, __ATOMIC_RELEASE);
	while (!__atomic_load_n(&ut_write_release, __ATOMIC_ACQUIRE))
		sched_yield();
}

struct ut_xfer_thread_arg {
	int done;
	int ret;
};

static void *xfer_thread(void *arg)
{
	struct ut_xfer_thread_arg *a = arg;
	u32 out;

	a->ret = mipps_glink_read_prop(0x1234, &out, 4);
	__atomic_store_n(&a->done, 1, __ATOMIC_RELEASE);
	return NULL;
}

static void *remove_thread(void *arg)
{
	struct platform_device *pdev = arg;

	mipps_glink_remove(pdev);
	return NULL;
}

/* S-P1-09: remove() must wait for an in-flight transfer holding the
 * lifecycle read lock before unregistering/freeing the transport. */
static void test_remove_waits_for_xfer(void)
{
	struct platform_device pdev;
	struct ut_xfer_thread_arg xfer_arg;
	pthread_t xfer_tid, remove_tid;

	reset_glink_test();
	ut_write_entered = 0;
	ut_write_release = 0;
	CHECK(probe_glink(&pdev) == 0, "Glink probe before xfer/remove test");
	if (!mipps_glink_dev)
		return;
	ut_write_hook = blocking_write_hook;
	memset(&xfer_arg, 0, sizeof(xfer_arg));
	CHECK(pthread_create(&xfer_tid, NULL, xfer_thread, &xfer_arg) == 0,
	      "in-flight transfer thread starts");
	while (!__atomic_load_n(&ut_write_entered, __ATOMIC_ACQUIRE))
		sched_yield();
	CHECK(pthread_create(&remove_tid, NULL, remove_thread, &pdev) == 0,
	      "remove thread starts during transfer");
	usleep(50000);
	CHECK(mipps_glink_dev != NULL,
	      "remove waits before unpublishing during an in-flight transfer");
	__atomic_store_n(&ut_write_release, 1, __ATOMIC_RELEASE);
	pthread_join(xfer_tid, NULL);
	pthread_join(remove_tid, NULL);
	CHECK(xfer_arg.done && xfer_arg.ret == -ETIMEDOUT,
	      "in-flight transfer finishes with its timeout/error");
	CHECK(mipps_glink_dev == NULL, "remove completes after the transfer exits");
}

/* S-P1-09: a PMIC-GLINK message callback holds the lifecycle read lock; remove
 * must wait for it rather than freeing the transport underneath the callback. */
static void test_remove_waits_for_msg_callback(void)
{
	struct platform_device pdev;
	struct ut_callback_thread_arg cb_arg;
	pthread_t cb_tid, remove_tid;

	reset_glink_test();
	ut_ops_entered = 0;
	ut_ops_release = 0;
	ut_ops_returned = 0;
	CHECK(probe_glink(&pdev) == 0, "Glink probe before msg-callback/remove test");
	if (!mipps_glink_dev)
		return;
	CHECK(mipps_glink_register_ops(&ut_block_ops, NULL) == 0,
	      "blocking ops registration for msg-callback test");
	cb_arg.g = mipps_glink_dev;
	CHECK(pthread_create(&cb_tid, NULL, notify_msg_thread, &cb_arg) == 0,
	      "msg callback thread starts");
	while (!__atomic_load_n(&ut_ops_entered, __ATOMIC_ACQUIRE))
		sched_yield();
	CHECK(pthread_create(&remove_tid, NULL, remove_thread, &pdev) == 0,
	      "remove thread starts during msg callback");
	usleep(50000);
	CHECK(mipps_glink_dev != NULL,
	      "remove waits before unpublishing during an in-flight msg callback");
	__atomic_store_n(&ut_ops_release, 1, __ATOMIC_RELEASE);
	pthread_join(cb_tid, NULL);
	pthread_join(remove_tid, NULL);
	CHECK(__atomic_load_n(&ut_ops_returned, __ATOMIC_ACQUIRE),
	      "in-flight msg callback completed");
	CHECK(mipps_glink_dev == NULL, "remove completes after the msg callback exits");
}

int main(void)
{
	ut_verbose = 0;
	test_response_validation();
	test_notify_and_ops_unregister();
	test_sync_work_generation();
	test_unregister_waits_for_callback();
	test_remove_delivers_down();
	test_probe_state_callback_wins();
	test_remove_waits_for_xfer();
	test_remove_waits_for_msg_callback();
	printf("mipps_glink: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
