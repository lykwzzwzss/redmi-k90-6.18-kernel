// SPDX-License-Identifier: GPL-2.0-only
/* Host-side unit test for the MiTEE supplicant bounded-wait fix. */
#include <ut_kernel.h>
#include <stdio.h>
#include "../../mitee/src/mitee_supp.c"

static int failures;
static int checks;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

static struct mitee_dev ut_dev;
static struct mitee_ctx ut_ctx;
static u8 ut_buf[0x400];

enum ut_supp_mode {
	UT_SUPP_TIMEOUT,
	UT_SUPP_SIGNAL,
	UT_SUPP_RELEASE,
	UT_SUPP_RESPOND,
	UT_SUPP_TAKE_ONLY,
};

static enum ut_supp_mode ut_mode;
static int ut_release_calls;
static int ut_recv_calls;
static int ut_send_calls;
static unsigned long ut_wait_timeout;

static void ut_fill_recv_buf(u32 req_params)
{
	u32 n = 1;

	memset(ut_buf, 0, sizeof(ut_buf));
	((u32 *)ut_buf)[1] = n;
	((u64 *)(ut_buf + 8))[0] = 0; /* first input param: attr=0 */
	(void)req_params;
}

static int ut_do_recv(void)
{
	ut_fill_recv_buf(1);
	ut_recv_calls++;
	return mitee_supp_recv(&ut_ctx, (u64)(uintptr_t)ut_buf, 8 + 1 * 0x20);
}

static int ut_do_send(u32 ret)
{
	struct mitee_msg_param *p;

	memset(ut_buf, 0, sizeof(ut_buf));
	((u32 *)ut_buf)[0] = ret;
	((u32 *)ut_buf)[1] = 1;
	p = (struct mitee_msg_param *)(ut_buf + 8);
	p[0].attr = 2;
	p[0].a = 0x111;
	p[0].b = 0x222;
	p[0].c = 0x333;
	ut_send_calls++;
	return mitee_supp_send(&ut_ctx, (u64)(uintptr_t)ut_buf, 8 + 1 * 0x20);
}

static long ut_supp_wait_hook(struct completion *c, unsigned long timeout)
{
	ut_wait_timeout = timeout;
	switch (ut_mode) {
	case UT_SUPP_TIMEOUT:
		return 0;
	case UT_SUPP_SIGNAL:
		return -ERESTARTSYS;
	case UT_SUPP_RELEASE:
		ut_release_calls++;
		mitee_supp_release(&ut_dev);
		return c->done ? 1 : 0;
	case UT_SUPP_RESPOND:
		if (ut_do_recv())
			return -EIO;
		if (ut_do_send(0))
			return -EIO;
		return c->done ? 1 : 0;
	case UT_SUPP_TAKE_ONLY:
		if (ut_do_recv())
			return -EIO;
		return 0;
	}
	return 0;
}

static int ut_release_recv_hook(wait_queue_head_t *wq)
{
	(void)wq;
	ut_release_calls++;
	if (ut_release_calls == 1) {
		mutex_lock(&ut_dev.supp_lock);
		ut_dev.supp_ctx = NULL;
		mutex_unlock(&ut_dev.supp_lock);
		mitee_supp_release(&ut_dev);
		return 0;
	}
	return -ERESTARTSYS;
}

static void init_supp(void)
{
	memset(&ut_dev, 0, sizeof(ut_dev));
	memset(&ut_ctx, 0, sizeof(ut_ctx));
	mutex_init(&ut_dev.supp_lock);
	init_waitqueue_head(&ut_dev.supp_wq);
	init_completion(&ut_dev.supp_avail);
	ut_dev.supp_next_id = UINT_MAX;
	ut_dev.supp_ctx = &ut_ctx;
	ut_ctx.dev = &ut_dev;
	ut_ctx.supp = true;
	ut_mode = UT_SUPP_TIMEOUT;
	ut_release_calls = 0;
	ut_recv_calls = 0;
	ut_send_calls = 0;
	ut_wait_timeout = 0;
	ut_wait_completion_hook = ut_supp_wait_hook;
	ut_wait_event_hook = NULL;
}

static void test_supp_no_ctx(void)
{
	struct mitee_msg_param p = { .attr = 2, .a = 0xaa };

	init_supp();
	ut_dev.supp_ctx = NULL;
	CHECK(mitee_supp_thrd_req(&ut_ctx, 1, 1, &p) == TEE_ERR_COMM,
	      "no supplicant reports TEE_ERROR_COMMUNICATION");
	CHECK(!ut_dev.supp_pending && !ut_dev.supp_current,
	      "no request is queued without a supplicant");
}

static void test_supp_single_outstanding(void)
{
	struct mitee_supp_req dummy;
	struct mitee_msg_param p = { .attr = 2, .a = 0xbb };

	init_supp();
	memset(&dummy, 0, sizeof(dummy));
	ut_dev.supp_current = &dummy;
	CHECK(mitee_supp_thrd_req(&ut_ctx, 1, 1, &p) == -EBUSY,
	      "a second request is rejected while one is delivered");
	CHECK(!ut_dev.supp_pending, "busy request is not queued");
	ut_dev.supp_current = NULL;
}

static void test_supp_pending_timeout(void)
{
	struct mitee_msg_param p = { .attr = 2, .a = 0xcc };

	init_supp();
	CHECK(mitee_supp_thrd_req(&ut_ctx, 9, 1, &p) == -ETIMEDOUT,
	      "unanswered request times out");
	CHECK(ut_wait_timeout == msecs_to_jiffies(10000),
	      "timeout is bounded by the supplicant deadline");
	CHECK(!ut_dev.supp_pending && !ut_dev.supp_current,
	      "timed-out pending request is removed");
	CHECK(p.a == 0xcc, "timeout does not rewrite caller parameters");
}

static void test_supp_signal_interrupt(void)
{
	struct mitee_msg_param p = { .attr = 2, .a = 0xdd };

	init_supp();
	ut_mode = UT_SUPP_SIGNAL;
	CHECK(mitee_supp_thrd_req(&ut_ctx, 9, 1, &p) == -ERESTARTSYS,
	      "signal interruption is propagated");
	CHECK(!ut_dev.supp_pending && !ut_dev.supp_current,
	      "interrupted pending request is removed");
}

static void test_supp_release_wakeup(void)
{
	struct mitee_msg_param p = { .attr = 2, .a = 0xee };

	init_supp();
	ut_mode = UT_SUPP_RELEASE;
	CHECK(mitee_supp_thrd_req(&ut_ctx, 9, 1, &p) == (int)TEE_ERR_COMM,
	      "release wakes a pending waiter with TEE_ERROR_COMMUNICATION");
	CHECK(ut_release_calls == 1, "release path actually ran");
	CHECK(!ut_dev.supp_pending && !ut_dev.supp_current,
	      "release leaves no pending or current request");
	CHECK(ut_dev.supp_next_id == UINT_MAX, "release clears next_id");
}

static void test_supp_success(void)
{
	struct mitee_msg_param p = { .attr = 2, .a = 0xaa, .b = 0xbb, .c = 0xcc };

	init_supp();
	ut_mode = UT_SUPP_RESPOND;
	CHECK(mitee_supp_thrd_req(&ut_ctx, 7, 1, &p) == 0,
	      "answered request returns the supplicant status");
	CHECK(ut_recv_calls == 1 && ut_send_calls == 1,
	      "recv and send complete exactly once");
	CHECK(p.a == 0x111 && p.b == 0x222 && p.c == 0x333,
	      "supplicant output parameters are copied back to the caller");
	CHECK(!ut_dev.supp_pending && !ut_dev.supp_current,
	      "successful request is removed");
}

static void test_supp_timeout_then_late_send(void)
{
	struct mitee_msg_param p = { .attr = 2, .a = 0x11 };

	init_supp();
	ut_mode = UT_SUPP_TAKE_ONLY;
	CHECK(mitee_supp_thrd_req(&ut_ctx, 7, 1, &p) == -ETIMEDOUT,
	      "request taken by supplicant still times out");
	CHECK(ut_dev.supp_current != NULL && ut_dev.supp_current->abandoned,
	      "delivered request is marked abandoned after timeout");
	p.a = 0xdeadbeef;
	CHECK(ut_do_send(0x1234) == 0, "late supplicant send is accepted");
	CHECK(p.a == 0xdeadbeef,
	      "late send uses request-owned params, not caller memory");
	CHECK(!ut_dev.supp_pending && !ut_dev.supp_current,
	      "late send releases the abandoned request from the current slot");
}

static void test_supp_recv_release_wakeup(void)
{
	init_supp();
	ut_fill_recv_buf(1);
	ut_wait_event_hook = ut_release_recv_hook;
	CHECK(mitee_supp_recv(&ut_ctx, (u64)(uintptr_t)ut_buf, 8 + 0x20) == -ENODEV,
	      "waiting recv wakes with -ENODEV when the supplicant is released");
	CHECK(ut_release_calls == 1, "recv wait was woken by release exactly once");
	ut_wait_event_hook = NULL;
}

int main(void)
{
	ut_verbose = 0;
	test_supp_no_ctx();
	test_supp_single_outstanding();
	test_supp_pending_timeout();
	test_supp_signal_interrupt();
	test_supp_release_wakeup();
	test_supp_success();
	test_supp_timeout_then_late_send();
	test_supp_recv_release_wakeup();
	ut_wait_completion_hook = NULL;
	printf("mitee_supp: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
