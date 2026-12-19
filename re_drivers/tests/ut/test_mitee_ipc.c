// SPDX-License-Identifier: GPL-2.0-only
/* Host-side unit test for the MiTEE IPC/SCM fixes (M-P0-01/07/08/09, M-P1-08). */
#include <ut_kernel.h>
#include <stdio.h>
#include "mock_mitee_ipc.h"
#include "../../mitee/src/mitee_ipc.c"

struct mitee_dev *mitee_global;

static int failures;
static int checks;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

static u64 ut_reply_args[5];
static int dummy_handle;

static void fastcall_reply(size_t size)
{
	(void)size;
	if (!g_ipc)
		return;
	memcpy(g_ipc->fastcall.val, ut_reply_args, sizeof(ut_reply_args));
	g_ipc->fastcall.flag = 1;
	complete(&g_ipc->fastcall.comp);
}

static void ring_reply(size_t size)
{
	u32 head, tail;

	(void)size;
	if (!g_ipc)
		return;
	head = g_ipc->ring.head;
	tail = g_ipc->ring.tail;
	if ((head + 1) % g_ipc->ring.size != tail) {
		memcpy(g_ipc->ring.entries[head], ut_reply_args,
		       sizeof(ut_reply_args));
		g_ipc->ring.head = (head + 1) % g_ipc->ring.size;
	}
	complete(&g_ipc->ring.comp);
}

static void init_ipc(struct mitee_ipc *ipc)
{
	memset(ipc, 0, sizeof(*ipc));
	ipc->peer_name = GH_OEM_VM;
	ipc->label = 5;
	ipc->present = true;
	ipc->msgq_handle = &dummy_handle;
	ipc->shared_pa = 0x100000;
	ipc->shared_size = 0x400000;
	ipc->msgq_pa = 0x400000;
	ipc->msgq_size = 0x3000;
	mutex_init(&ipc->rt_lock);
	mutex_init(&ipc->state_lock);
	spin_lock_init(&ipc->ring.lock);
	init_completion(&ipc->ring.comp);
	ipc->ring.size = MITEE_IPC_RING_SIZE;
	spin_lock_init(&ipc->fastcall.lock);
	init_completion(&ipc->fastcall.comp);
}

static void test_frame_lengths(void)
{
	struct mitee_ipc ipc, ipc2;
	u64 args[5] = { MITEE_RT_SMC_NOTIFY, 0, 0, 0, 0 };
	u8 data[25];
	int i;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	g_ipc = &ipc;

	/* Second handshake: both frames must be the full 0x50 message. */
	mitee_ipc_handshake_msg1(&ipc);
	CHECK(ut_send_count == 2, "handshake sends two frames");
	CHECK(ut_send_sizes[0] == 0x50 && ut_send_sizes[1] == 0x50,
	      "handshake frames use sizeof(mitee_ipc_msg)=0x50");
	CHECK(ipc.msgq_handle_id == 0x77, "queue memparcel handle recorded");

	/* Echo of the msg_id 0 handshake remains 0x28. */
	ut_mitee_mock_reset();
	init_ipc(&ipc2);
	ipc2.vm_state = 1;
	ipc2.static_handle = 0x77;
	ut_recv_mode = 1;
	g_ipc = &ipc2;
	ut_kthread_create(NULL, NULL, "test");
	mitee_ipc_recv_thread(&ipc2);
	CHECK(ut_send_count == 1 && ut_send_sizes[0] == 0x28,
	      "msg_id 0 echo stays 0x28");
	CHECK(ipc2.vm_state == 2, "echo sets vm_state=2");

	/* fastcall round_trip must send 0x50 and consume the hook reply. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.vm_state = 3;
	ut_reply_args[0] = 0x1234;
	ut_reply_args[1] = 0x5678;
	ut_mitee_on_send = fastcall_reply;
	g_ipc = &ipc;
	args[0] = 0x0d;
	args[1] = args[2] = args[3] = args[4] = 0;
	CHECK(mitee_ipc_round_trip(args) == 0, "fastcall round_trip succeeds");
	CHECK(ut_send_count == 1 && ut_send_sizes[0] == 0x50,
	      "round_trip sends 0x50");
	CHECK(args[0] == 0x1234 && args[1] == 0x5678, "fastcall reply copied");

	/* SMC notify data: every chunk must use the full 0x50 frame. */
	ut_send_count = 0;
	ut_reply_args[0] = 0;
	for (i = 0; i < (int)sizeof(data); i++)
		data[i] = (u8)i;
	CHECK(mitee_ipc_smc_data(0, 0, data, sizeof(data)) == 0,
	      "smc_data 25 bytes succeeds");
	CHECK(ut_send_count == 2, "smc_data 25 bytes uses two chunks");
	for (i = 0; i < ut_send_count; i++)
		CHECK(ut_send_sizes[i] == 0x50, "smc_data chunk sends 0x50");
	ut_send_count = 0;
	CHECK(mitee_ipc_smc_data(0, 0, NULL, 0) == 0, "smc_data empty succeeds");
	CHECK(ut_send_count == 1 && ut_send_sizes[0] == 0x50,
	      "smc_data empty chunk sends 0x50");
	ut_mitee_on_send = NULL;

	/* Async (negative command) round_trip also sends the full 0x50 frame. */
	ut_send_count = 0;
	ut_reply_args[0] = 0xbeef;
	ut_reply_args[1] = 0xfeed;
	ut_mitee_on_send = ring_reply;
	args[0] = 0xffffffffULL; /* s32 < 0: ring path */
	CHECK(mitee_ipc_round_trip(args) == 0, "async round_trip succeeds");
	CHECK(ut_send_count == 1 && ut_send_sizes[0] == 0x50,
	      "async round_trip sends 0x50");
	CHECK(args[0] == 0xbeef && args[1] == 0xfeed,
	      "async ring reply copied");
	ut_mitee_on_send = NULL;
}

/* M-P1-01: verify each SMC data chunk's length field, flags and payload.
 * The first chunk carries the total length with bit42; later chunks carry the
 * current chunk length and (3<<40). */
static void test_smc_data_chunk_lengths(void)
{
	static const struct {
		u32 len;
		int chunks;
	} cases[] = {
		{ 25, 2 },
		{ 48, 2 },
		{ 49, 3 },
	};
	struct mitee_ipc ipc;
	u8 data[49];
	u32 ci;
	int i;

	for (ci = 0; ci < ARRAY_SIZE(cases); ci++) {
		u32 len = cases[ci].len;
		u32 off = 0;

		ut_mitee_mock_reset();
		init_ipc(&ipc);
		ipc.vm_state = 3;
		ut_reply_args[0] = 0;
		ut_mitee_on_send = fastcall_reply;
		g_ipc = &ipc;
		for (i = 0; i < (int)len; i++)
			data[i] = (u8)(0x40 + i);
		CHECK(mitee_ipc_smc_data(0x5, 0x12345678, data, len) == 0,
		      "smc_data boundary case succeeds");
		CHECK(ut_send_count == cases[ci].chunks,
		      "smc_data sends the expected number of chunks");
		for (i = 0; i < cases[ci].chunks; i++) {
			u64 word1 = ut_send_args[i][1];
			u32 plen = min_t(u32, 24, len - off);
			u32 field = (i == 0) ? len : plen;
			u8 expect[24];

			CHECK(ut_send_args[i][0] == MITEE_RT_SMC_NOTIFY,
			      "smc_data chunk uses cmd 0xd");
			CHECK((word1 & 0xffffffffffULL) ==
			      (((u64)0x5 << 32) | 0x12345678ULL),
			      "smc_data preserves 40-bit token");
			CHECK(((word1 >> 48) & 0xffff) == field,
			      "SMC chunk length field is total on first chunk and chunk size afterwards");
			CHECK((word1 & ((3ULL << 40) | (1ULL << 42))) ==
			      (i == 0 ? (1ULL << 42) : (3ULL << 40)),
			      "SMC chunk flags are bit42 on first chunk and 3<<40 afterwards");
			CHECK(ut_send_sizes[i] == 0x50,
			      "smc_data chunk sends full 0x50 frame");
			memset(expect, 0, sizeof(expect));
			memcpy(expect, data + off, plen);
			CHECK(memcmp(&ut_send_args[i][2], expect, sizeof(expect)) == 0,
			      "smc_data payload bytes are chunked in order");
			off += plen;
		}
	}
	ut_mitee_on_send = NULL;
}

/* M-P1-02: a reply arriving after a timed-out request must not be stored as
 * the result of the next request.  This test injects late type-5/type-4
 * messages while no round_trip is waiting and then performs a fresh call. */
static void test_round_trip_late_reply(void)
{
	struct mitee_ipc ipc;
	u64 args[5];

	/* fastcall (positive command) late reply */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.vm_state = 3;
	g_ipc = &ipc;
	ut_mitee_on_send = NULL;
	args[0] = 0x0d;
	args[1] = args[2] = args[3] = args[4] = 0;
	CHECK(mitee_ipc_round_trip(args) == -ETIMEDOUT,
	      "fastcall without reply times out");
	CHECK(ipc.fastcall.flag == 0, "fastcall timeout leaves no reply flag");

	ut_kthread_create(NULL, NULL, "late-fastcall");
	ut_recv_mode = 1;
	ut_recv_custom = 1;
	ut_recv_type = 5;
	ut_recv_len = 0x28;
	ut_recv_msg_id = 0;
	ut_recv_args[0] = 0xdead;
	ut_recv_args[1] = 0xbeef;
	ut_recv_args[2] = ut_recv_args[3] = ut_recv_args[4] = 0;
	mitee_ipc_recv_thread(&ipc);
	CHECK(ipc.fastcall.flag == 0,
	      "late fastcall reply while idle is not stored");
	CHECK(ipc.fastcall.val[0] == 0 && ipc.fastcall.val[1] == 0,
	      "late fastcall payload is discarded");

	ut_reply_args[0] = 0x2222;
	ut_reply_args[1] = 0x3333;
	ut_reply_args[2] = ut_reply_args[3] = ut_reply_args[4] = 0;
	ut_mitee_on_send = fastcall_reply;
	args[0] = 0x0d;
	args[1] = args[2] = args[3] = args[4] = 0;
	CHECK(mitee_ipc_round_trip(args) == 0,
	      "next fastcall round_trip succeeds after a late reply");
	CHECK(args[0] == 0x2222 && args[1] == 0x3333,
	      "next fastcall gets its own reply, not the late one");
	ut_mitee_on_send = NULL;

	/* asynchronous ring (negative command) late reply */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.vm_state = 3;
	g_ipc = &ipc;
	args[0] = 0xffffffffULL;
	args[1] = args[2] = args[3] = args[4] = 0;
	CHECK(mitee_ipc_round_trip(args) == -ETIMEDOUT,
	      "async ring call without reply times out");
	CHECK(ipc.ring.head == ipc.ring.tail,
	      "async ring timeout leaves an empty reply ring");

	ut_kthread_create(NULL, NULL, "late-ring");
	ut_recv_mode = 1;
	ut_recv_custom = 1;
	ut_recv_type = 4;
	ut_recv_len = 0x28;
	ut_recv_msg_id = 0;
	ut_recv_args[0] = 0xaaaa;
	ut_recv_args[1] = 0xbbbb;
	ut_recv_args[2] = ut_recv_args[3] = ut_recv_args[4] = 0;
	mitee_ipc_recv_thread(&ipc);
	CHECK(ipc.ring.head == ipc.ring.tail,
	      "late ring reply while idle is not queued");

	ut_reply_args[0] = 0x4444;
	ut_reply_args[1] = 0x5555;
	ut_reply_args[2] = ut_reply_args[3] = ut_reply_args[4] = 0;
	ut_mitee_on_send = ring_reply;
	args[0] = 0xfffffffeULL;
	args[1] = args[2] = args[3] = args[4] = 0;
	CHECK(mitee_ipc_round_trip(args) == 0,
	      "next async round_trip succeeds after a late reply");
	CHECK(args[0] == 0x4444 && args[1] == 0x5555,
	      "next async call gets its own reply, not the late one");
	ut_mitee_on_send = NULL;
}

static void check_restore_call(int idx, int host, int peer)
{
	CHECK(ut_scm_calls[idx].src == ((u64)1 << host | (u64)1 << peer),
	      "restore source mask is host+peer");
	CHECK(ut_scm_calls[idx].dst_count == 1 && ut_scm_calls[idx].dst_vmid[0] == host &&
	      ut_scm_calls[idx].dst_perm[0] == 7,
	      "restore destination is host perm 7");
}

static void test_share_direction_and_rollbacks(void)
{
	struct mitee_ipc ipc;
	gh_memparcel_handle_t handle = 0;
	int rc;

	/* Successful initial share: src host-only, dst host+peer perm 6. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	rc = mitee_ipc_share_mem(&ipc, 0x200000, 0x200000, 7, &handle);
	CHECK(rc == 0, "share_mem succeeds");
	CHECK(handle == 0x77, "share_mem returns handle");
	CHECK(ut_scm_call_count == 1, "one SCM assign on success");
	CHECK(ut_scm_calls[0].src == ((u64)1 << 5), "initial SCM src is host-only");
	CHECK(ut_scm_calls[0].dst_count == 2,
	      "initial SCM grants host and peer");
	CHECK(ut_scm_calls[0].dst_vmid[0] == 5 && ut_scm_calls[0].dst_perm[0] == 6 &&
	      ut_scm_calls[0].dst_vmid[1] == 6 && ut_scm_calls[0].dst_perm[1] == 6,
	      "initial SCM dst perms are host/peer 6");
	CHECK(ut_share_call_count == 1 && ut_acl_n == 2 &&
	      ut_acl_vmid[0] == 5 && ut_acl_perms[0] == 6 &&
	      ut_acl_vmid[1] == 6 && ut_acl_perms[1] == 6,
	      "memparcel ACL is host+peer perm 6");
	CHECK(ut_sgl_n == 1 && ut_sgl_ipa == 0x200000 && ut_sgl_size == 0x200000,
	      "memparcel SGL covers the shared range");

	/* M-P1-08: ACL allocation failure must roll SCM back to host perm 7. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	handle = 0;
	ut_scm_fail_alloc_after_call = 0;
	rc = mitee_ipc_share_mem(&ipc, 0x200000, 0x200000, 7, &handle);
	CHECK(rc == -ENOMEM, "share_mem reports -ENOMEM on acl/sgl alloc failure");
	CHECK(ut_scm_call_count == 2, "allocation failure triggers SCM rollback");
	check_restore_call(1, 5, 6);
	CHECK(ut_share_call_count == 0, "no memparcel share after allocation failure");

	/* ghd_rm_mem_share failure also restores host-only ownership. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	handle = 0;
	ut_share_fail = 1;
	rc = mitee_ipc_share_mem(&ipc, 0x200000, 0x200000, 7, &handle);
	CHECK(rc == -EIO, "share_mem reports mem_share failure");
	CHECK(ut_scm_call_count == 2, "mem_share failure triggers SCM rollback");
	check_restore_call(1, 5, 6);
}

static void test_static_unshare_paths(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;
	int rc;

	/* Direct static unshare: reclaim then host+peer -> host perm 7. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.static_handle = 0x80;
	rc = mitee_ipc_unshare_static(&ipc);
	CHECK(rc == 0, "static unshare succeeds");
	CHECK(ipc.static_handle == 0, "static handle cleared after reclaim");
	CHECK(ut_reclaim_count == 1 && ut_reclaim_handles[0] == 0x80,
	      "static memparcel reclaimed");
	CHECK(ut_scm_call_count == 1, "static unshare restores SCM");
	check_restore_call(0, 5, 6);

	/* VMID lookup failure refuses to reclaim / unsafe continue. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.static_handle = 0x80;
	ut_get_vmid_fail = 1;
	rc = mitee_ipc_unshare_static(&ipc);
	CHECK(rc == -EINVAL, "static unshare fails when VMIDs are unavailable");
	CHECK(ipc.static_handle == 0x80, "static handle kept on VMID failure");
	CHECK(ut_reclaim_count == 0 && ut_scm_call_count == 0,
	      "VMID failure refuses reclaim and SCM call");

	/* rm_notify down: queue and static memparcels are both reclaimed. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.static_handle = 0x80;
	ipc.msgq_handle_id = 0x90;
	ipc.vm_state = 3;
	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = 0x0b;
	rc = mitee_ipc_rm_notify(&ipc.rm_nb, 0x56100008UL, &st);
	CHECK(rc == NOTIFY_OK, "rm_notify down handled");
	CHECK(ipc.static_handle == 0 && ipc.msgq_handle_id == 0,
	      "down clears static and queue handles");
	CHECK(ipc.vm_state == 0, "down resets vm_state");
	CHECK(ut_reclaim_count == 2 && ut_reclaim_handles[0] == 0x90 &&
	      ut_reclaim_handles[1] == 0x80,
	      "down reclaims queue then static memparcel");
	CHECK(ut_scm_call_count == 2, "down restores SCM for queue and static");
	CHECK(ut_scm_calls[0].pa == ipc.msgq_pa && ut_scm_calls[0].size == ipc.msgq_size,
	      "queue SCM restore uses queue range");
	check_restore_call(0, 5, 6);
	CHECK(ut_scm_calls[1].pa == ipc.shared_pa && ut_scm_calls[1].size == ipc.shared_size,
	      "static SCM restore uses static range");
	check_restore_call(1, 5, 6);
}

static void test_scm_restore_retry_state(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;
	int rc;

	/* R-P1-01: reclaim succeeded but the static SCM restore failed.  Keep
	 * a retry bit and never call mem_reclaim on the dead handle again. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.static_handle = 0x80;
	ut_scm_fail_call = 0;
	rc = mitee_ipc_unshare_static(&ipc);
	CHECK(rc == -EIO, "static SCM failure is reported");
	CHECK(ipc.static_handle == 0, "reclaimed static handle is cleared");
	CHECK(ipc.static_scm_restore_pending,
	      "static SCM restore pending is recorded");
	CHECK(ut_reclaim_count == 1, "static memparcel reclaimed once");
	CHECK(ut_scm_calls[0].pa == ipc.shared_pa &&
	      ut_scm_calls[0].size == ipc.shared_size,
	      "failed static SCM restore targeted the shared range");
	CHECK(ut_scm_call_count == 0, "mock did not count the failed SCM call");
	ut_scm_fail_call = -1;
	rc = mitee_ipc_unshare_static(&ipc);
	CHECK(rc == 0, "static SCM restore retry succeeds");
	CHECK(!ipc.static_scm_restore_pending, "static pending clears on success");
	CHECK(ut_reclaim_count == 1, "retry does not reclaim the cleared handle");
	CHECK(ut_scm_call_count == 1, "retry performs exactly one SCM restore");
	check_restore_call(0, 5, 6);

	/* A failed reclaim must leave the handle intact for a real retry. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.static_handle = 0x80;
	ut_reclaim_fail = 1;
	rc = mitee_ipc_unshare_static(&ipc);
	CHECK(rc == -EIO, "static reclaim failure is reported");
	CHECK(ipc.static_handle == 0x80, "failed reclaim keeps the handle");
	CHECK(!ipc.static_scm_restore_pending,
	      "failed reclaim does not mark SCM restore pending");
	CHECK(ut_scm_call_count == 0,
	      "failed reclaim does not attempt SCM restore");
	ut_reclaim_fail = 0;
	rc = mitee_ipc_unshare_static(&ipc);
	CHECK(rc == 0, "static reclaim retry succeeds");
	CHECK(ipc.static_handle == 0 && !ipc.static_scm_restore_pending,
	      "static reclaim retry completes cleanup");
	CHECK(ut_reclaim_count == 2 && ut_scm_call_count == 1,
	      "static retry reclaims again and restores SCM once");

	/* Queue SCM failure likewise leaves a retry bit and no extra reclaim. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.msgq_handle_id = 0x90;
	ut_scm_fail_call = 0;
	rc = mitee_ipc_unshare_queue(&ipc);
	CHECK(rc == -EIO, "queue SCM failure is reported");
	CHECK(ipc.msgq_handle_id == 0, "reclaimed queue handle is cleared");
	CHECK(ipc.queue_scm_restore_pending, "queue SCM pending is recorded");
	CHECK(ut_reclaim_count == 1 && ut_scm_call_count == 0,
	      "queue reclaim ran once and SCM failed");
	ut_scm_fail_call = -1;
	rc = mitee_ipc_unshare_queue(&ipc);
	CHECK(rc == 0, "queue SCM restore retry succeeds");
	CHECK(!ipc.queue_scm_restore_pending, "queue pending clears on success");
	CHECK(ut_reclaim_count == 1 && ut_scm_call_count == 1,
	      "queue retry skips reclaim and restores SCM once");
	CHECK(ut_scm_calls[0].pa == ipc.msgq_pa &&
	      ut_scm_calls[0].size == ipc.msgq_size,
	      "queue retry restores the queue range");
	check_restore_call(0, 5, 6);

	/* Queue reclaim failure keeps the handle, so a retry can reclaim it. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.msgq_handle_id = 0x90;
	ut_reclaim_fail = 1;
	rc = mitee_ipc_unshare_queue(&ipc);
	CHECK(rc == -EIO, "queue reclaim failure is reported");
	CHECK(ipc.msgq_handle_id == 0x90 && !ipc.queue_scm_restore_pending,
	      "queue reclaim failure leaves its handle retryable");
	CHECK(ut_scm_call_count == 0, "queue reclaim failure skips SCM");
	ut_reclaim_fail = 0;
	rc = mitee_ipc_unshare_queue(&ipc);
	CHECK(rc == 0 && ipc.msgq_handle_id == 0 &&
	      !ipc.queue_scm_restore_pending,
	      "queue reclaim retry completes cleanup");
	CHECK(ut_reclaim_count == 2 && ut_scm_call_count == 1,
	      "queue retry reclaims again and restores SCM once");

	/* rm_notify down records both pending restores; the next up event
	 * retries both without touching the dead handles again. */
	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.static_handle = 0x80;
	ipc.msgq_handle_id = 0x90;
	ipc.vm_state = 3;
	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = 0x0b;
	ut_scm_fail_call = 0;
	rc = mitee_ipc_rm_notify(&ipc.rm_nb, 0x56100008UL, &st);
	CHECK(rc == NOTIFY_OK, "down event recorded with failed SCM restores");
	CHECK(ipc.static_handle == 0 && ipc.msgq_handle_id == 0,
	      "down reclaimed both handles");
	CHECK(ipc.static_scm_restore_pending && ipc.queue_scm_restore_pending,
	      "down retains both pending SCM restores");
	CHECK(ipc.vm_state == 0, "down still resets vm_state");
	CHECK(ut_reclaim_count == 2, "down reclaimed queue and static once");
	ut_scm_fail_call = -1;
	st.vm_status = 2;
	rc = mitee_ipc_rm_notify(&ipc.rm_nb, 0x56100008UL, &st);
	CHECK(rc == NOTIFY_OK, "up event retries pending queue and static restores");
	CHECK(!ipc.static_scm_restore_pending && ipc.static_handle == 0x77,
	      "up retries static restore then shares a fresh handle");
	CHECK(!ipc.queue_scm_restore_pending && ipc.msgq_handle_id == 0,
	      "up also retries queue restore (no queue share before handshake)");
	CHECK(ut_scm_call_count == 3,
	      "up performs queue restore, static restore and static share");
	CHECK(ut_scm_calls[0].pa == ipc.msgq_pa &&
	      ut_scm_calls[0].size == ipc.msgq_size,
	      "up first restores the queue range");
	check_restore_call(0, 5, 6);
	CHECK(ut_scm_calls[1].pa == ipc.shared_pa &&
	      ut_scm_calls[1].size == ipc.shared_size,
	      "up restores the static range before re-sharing it");
	check_restore_call(1, 5, 6);
	CHECK(ut_reclaim_count == 2, "up did not reclaim dead handles again");
	CHECK(ut_share_call_count == 1, "up shares static memory after retry");
	ut_send_count = 0;
	mitee_ipc_handshake_msg1(&ipc);
	CHECK(!ipc.queue_scm_restore_pending && ipc.msgq_handle_id == 0x77,
	      "handshake shares a fresh queue handle");
	CHECK(ut_reclaim_count == 2,
	      "handshake does not reclaim anything after up cleaned up");
	CHECK(ut_share_call_count == 2 && ut_send_count == 2,
	      "handshake shares a fresh queue and sends both frames");
}

/* R-P1-06: if the previous VM down left both memparcel handles behind
 * because reclaim failed, the next READY event must retry both reclaims
 * before entering state 1 and sharing static memory again. */
static void test_up_retries_failed_reclaim_handles(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;
	int rc;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	g_ipc = &ipc;
	ipc.static_handle = 0x80;
	ipc.msgq_handle_id = 0x90;
	ipc.vm_state = 3;
	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = 0x0b;
	ut_reclaim_fail = 1;
	rc = mitee_ipc_rm_notify(&ipc.rm_nb, 0x56100008UL, &st);
	CHECK(rc == NOTIFY_OK, "down with failed reclaims is handled");
	CHECK(ipc.vm_state == 0, "down still resets vm_state after reclaim failure");
	CHECK(ipc.static_handle == 0x80 && ipc.msgq_handle_id == 0x90,
	      "failed reclaim keeps both stale handles");
	CHECK(ut_reclaim_count == 2 && ut_reclaim_handles[0] == 0x90 &&
	      ut_reclaim_handles[1] == 0x80,
	      "down attempted queue then static reclaim");
	CHECK(ut_share_call_count == 0, "down did not share memory");

	ut_reclaim_fail = 0;
	st.vm_status = 2;
	rc = mitee_ipc_rm_notify(&ipc.rm_nb, 0x56100008UL, &st);
	CHECK(rc == NOTIFY_OK, "up after failed reclaim is handled");
	CHECK(ipc.vm_state == 1, "up retries cleanup and enters handshake state 1");
	CHECK(ipc.static_handle == 0x77 && ipc.msgq_handle_id == 0,
	      "up clears stale handles and shares a fresh static memparcel");
	CHECK(ut_reclaim_count == 4 && ut_reclaim_handles[2] == 0x90 &&
	      ut_reclaim_handles[3] == 0x80,
	      "up retried queue and static reclaims");
	CHECK(ut_share_call_count == 1, "up shares static memory after cleanup");
	CHECK(ut_scm_call_count == 3,
	      "up restores queue/static SCM and assigns the new static share");
	CHECK(!mitee_ipc_ready(), "state 1 after cleanup is not ready");
	g_ipc = NULL;
}

static void test_remove_path(void)
{
	struct mitee_ipc *ipc;
	struct mitee_dev dev;
	struct platform_device pdev;

	ut_mitee_mock_reset();
	memset(&dev, 0, sizeof(dev));
	memset(&pdev, 0, sizeof(pdev));
	ipc = kzalloc(sizeof(*ipc), GFP_KERNEL);
	CHECK(ipc != NULL, "remove test ipc allocation");
	if (!ipc) return;
	init_ipc(ipc);
	ipc->static_handle = 0x80;
	ipc->msgq_handle_id = 0x90;
	ipc->msgq_handle = NULL;
	ipc->recv_task = NULL;
	ipc->nb_registered = false;
	ipc->dma_va = NULL;
	ipc->present = true;
	dev.ipc = ipc;
	mitee_global = &dev;
	g_ipc = ipc;
	pdev.dev.driver_data = ipc;
	mitee_msgq_remove(&pdev);
	CHECK(ut_reclaim_count == 2 && ut_reclaim_handles[0] == 0x90 &&
	      ut_reclaim_handles[1] == 0x80,
	      "remove reclaims queue then static memparcel");
	CHECK(ut_scm_call_count == 2, "remove restores SCM for queue and static");
	check_restore_call(0, 5, 6);
	check_restore_call(1, 5, 6);
	CHECK(g_ipc == NULL && dev.ipc == NULL, "remove clears global ipc pointers");
	CHECK(pdev.dev.driver_data == NULL, "remove clears platform drvdata");
}

/* R-P1-03: a failed queue cleanup during the up event must not prevent the
 * independent static shared-memory recovery.  The subsequent handshake must
 * still retry the queue and end with both ranges shared. */
static void test_up_queue_failure_still_shares_static(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;
	int rc;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.static_handle = 0x80;
	ipc.msgq_handle_id = 0x90;
	ipc.vm_state = 3;
	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = 0x0b;
	/* Make both SCM restores fail during down so both pending bits are set. */
	ut_scm_fail_call = 0;
	rc = mitee_ipc_rm_notify(&ipc.rm_nb, 0x56100008UL, &st);
	CHECK(rc == NOTIFY_OK, "down with failed restores is handled");
	CHECK(ipc.static_handle == 0 && ipc.msgq_handle_id == 0,
	      "down reclaimed both memparcels");
	CHECK(ipc.static_scm_restore_pending && ipc.queue_scm_restore_pending,
	      "down retained both SCM restore states");
	CHECK(ut_reclaim_count == 2, "down reclaimed queue and static once");

	/* up: the queue SCM restore fails once, but the static recovery must
	 * still run and complete in the same event. */
	ut_scm_fail_call = -1;
	ut_scm_fail_next = 1;
	st.vm_status = 2;
	rc = mitee_ipc_rm_notify(&ipc.rm_nb, 0x56100008UL, &st);
	CHECK(rc == NOTIFY_OK, "up with queue failure is handled");
	CHECK(ut_scm_fail_next == 0,
	      "up attempted the queue restore and consumed the injected failure");
	CHECK(ipc.queue_scm_restore_pending,
	      "queue restore remains pending after its failure");
	CHECK(!ipc.static_scm_restore_pending && ipc.static_handle == 0x77,
	      "up still restores and shares static memory after queue failure");
	CHECK(ut_share_call_count == 1, "up shared static memory once");
	CHECK(ut_reclaim_count == 2, "up did not reclaim cleared handles");
	CHECK(ut_scm_call_count == 2,
	      "up performed static restore and static share after queue failure");
	CHECK(ut_scm_calls[0].pa == ipc.shared_pa &&
	      ut_scm_calls[0].size == ipc.shared_size,
	      "static restore ran after the queue failure");
	check_restore_call(0, 5, 6);
	CHECK(ut_scm_calls[1].dst_count == 2,
	      "static share follows the static restore");

	/* handshake retries the queue pending state and succeeds; the static
	 * share must remain in place afterwards. */
	ut_send_count = 0;
	mitee_ipc_handshake_msg1(&ipc);
	CHECK(!ipc.queue_scm_restore_pending && ipc.msgq_handle_id == 0x77,
	      "handshake retries queue restore then shares the queue");
	CHECK(ipc.static_handle == 0x77,
	      "static share remains after handshake");
	CHECK(ut_share_call_count == 2 && ut_send_count == 2,
	      "handshake shares a fresh queue and sends both frames");
	CHECK(ut_scm_call_count == 4,
	      "handshake performs queue restore and queue share");
	CHECK(ut_scm_calls[2].pa == ipc.msgq_pa &&
	      ut_scm_calls[2].size == ipc.msgq_size,
	      "handshake queue SCM restore uses the queue range");
	CHECK(ut_reclaim_count == 2,
	      "handshake does not reclaim the cleared queue handle");
}

static void test_probe_error_path(void)
{
	struct device_node node;
	struct platform_device pdev;
	int rc;

	ut_mitee_mock_reset();
	ut_dt_reset();
	ut_dt_set_u32("gunyah-shm-label", 5);
	ut_dt_set_bool("xiaomi,master");
	ut_dt_set_u32("peer-name", GH_OEM_VM);
	memset(&node, 0, sizeof(node));
	memset(&pdev, 0, sizeof(pdev));
	pdev.dev.of_node = &node;
	ut_trigger_vm_status_on_register = 1;
	ut_register_vm_status = 2;
	ut_msgq_register_fail = 1;
	mitee_global = NULL;
	rc = mitee_msgq_probe(&pdev);
	CHECK(rc == -EIO, "probe returns msgq register failure");
	/* R-P1-04: msgq registration now happens before the RM notifier and
	 * status query, so a msgq failure must not leave a notifier registered,
	 * a receiver running, or a static share behind. */
	CHECK(ut_msgq_register_count == 1 && ut_msgq_unregister_count == 0,
	      "probe attempted msgq register once and had nothing to unregister");
	CHECK(ut_register_notifier_count == 0 &&
	      ut_unregister_notifier_count == 0,
	      "msgq failure occurs before RM notifier registration");
	CHECK(ut_vm_status_count == 0,
	      "msgq failure occurs before the VM status query");
	CHECK(ut_kthread_create_count == 0,
	      "msgq failure does not start a receiver thread");
	CHECK(ut_share_call_count == 0 && ut_reclaim_count == 0,
	      "msgq failure does not share or reclaim a memparcel");
	ut_trigger_vm_status_on_register = 0;
}

static void ut_setup_ipc_dt(void)
{
	ut_dt_reset();
	ut_dt_set_u32("gunyah-shm-label", 5);
	ut_dt_set_bool("xiaomi,master");
	ut_dt_set_u32("peer-name", GH_OEM_VM);
}

/* M-P1-05/R-P1-04: a module loaded after the VM already reached RUNNING may
 * share the static range, but RUNNING must not fabricate a completed
 * handshake or a queue memparcel.  The IPC must remain not-ready. */
static void test_probe_late_running_vm(void)
{
	struct device_node node;
	struct platform_device pdev;
	int rc;

	ut_mitee_mock_reset();
	ut_setup_ipc_dt();
	memset(&node, 0, sizeof(node));
	memset(&pdev, 0, sizeof(pdev));
	pdev.dev.of_node = &node;
	ut_vm_status_err = 0;
	ut_vm_status = GH_RM_VM_STATUS_RUNNING;
	mitee_global = NULL;
	rc = mitee_msgq_probe(&pdev);
	CHECK(rc == 0, "probe succeeds when the VM is already running");
	CHECK(g_ipc != NULL, "probe publishes g_ipc");
	if (g_ipc) {
		CHECK(g_ipc->vm_state == 1,
		      "RUNNING only prepares static sharing and handshake state 1");
		CHECK(g_ipc->static_handle == 0x77,
		      "running status query shares the static range");
		CHECK(g_ipc->msgq_handle_id == 0,
		      "RUNNING does not fabricate a queue memparcel handle");
		CHECK(!mitee_ipc_ready(),
		      "late RUNNING without msg_id 2 is not ready");
	}
	CHECK(ut_share_call_count == 1,
	      "late load shares static memory exactly once");
	CHECK(ut_vm_status_count == 1, "probe queries gh_rm_vm_get_status once");
	CHECK(ut_msgq_register_count == 1 && ut_kthread_create_count == 1,
	      "probe starts msgq and receiver before the status query");
	CHECK(ut_notifier_register_msgq_count == 1 &&
	      ut_notifier_register_kthread_count == 1,
	      "RM notifier is registered after msgq and receiver are ready");
	CHECK(ut_vm_status_msgq_count == 1 &&
	      ut_vm_status_kthread_count == 1,
	      "VM status query runs after msgq and receiver are ready");
	if (rc == 0 && g_ipc)
		mitee_msgq_remove(&pdev);
	mitee_global = NULL;
}

/* M-P1-05: a READY (not yet RUNNING) VM also needs an initial status query,
 * so the static range is shared before the handshake messages arrive. */
static void test_probe_late_ready_vm(void)
{
	struct device_node node;
	struct platform_device pdev;
	int rc;

	ut_mitee_mock_reset();
	ut_setup_ipc_dt();
	memset(&node, 0, sizeof(node));
	memset(&pdev, 0, sizeof(pdev));
	pdev.dev.of_node = &node;
	ut_vm_status_err = 0;
	ut_vm_status = GH_RM_VM_STATUS_READY;
	mitee_global = NULL;
	rc = mitee_msgq_probe(&pdev);
	CHECK(rc == 0, "probe succeeds when the VM is already ready");
	if (g_ipc) {
		CHECK(g_ipc->vm_state == 1,
		      "ready status query starts the handshake state machine");
		CHECK(g_ipc->static_handle == 0x77,
		      "ready status query shares the static range");
		CHECK(g_ipc->msgq_handle_id == 0,
		      "ready status query does not activate the queue path");
		CHECK(!mitee_ipc_ready(),
		      "ready status query alone does not mark the IPC ready");
	}
	CHECK(ut_share_call_count == 1,
	      "late ready load shares static memory exactly once");
	CHECK(ut_notifier_register_msgq_count == 1 &&
	      ut_notifier_register_kthread_count == 1 &&
	      ut_vm_status_msgq_count == 1 &&
	      ut_vm_status_kthread_count == 1,
	      "late ready probe registers and queries after receiver start");
	if (rc == 0 && g_ipc)
		mitee_msgq_remove(&pdev);
	mitee_global = NULL;
}

/* M-P1-05: notifier registration failure must fail probe instead of leaving
 * a half-initialised IPC that can never observe VM status. */
static void test_probe_notifier_register_fails(void)
{
	struct device_node node;
	struct platform_device pdev;
	int rc;

	ut_mitee_mock_reset();
	ut_setup_ipc_dt();
	memset(&node, 0, sizeof(node));
	memset(&pdev, 0, sizeof(pdev));
	pdev.dev.of_node = &node;
	ut_rm_register_fail = -EIO;
	mitee_global = NULL;
	rc = mitee_msgq_probe(&pdev);
	CHECK(rc == -EIO, "probe propagates RM notifier registration failure");
	CHECK(g_ipc == NULL, "failed notifier registration does not publish IPC");
	CHECK(ut_msgq_register_count == 1 && ut_kthread_create_count == 1,
	      "probe registered msgq and started receiver before notifier failure");
	CHECK(ut_notifier_register_msgq_count == 1 &&
	      ut_notifier_register_kthread_count == 1,
	      "notifier registration is attempted after receiver startup");
	CHECK(ut_vm_status_count == 0,
	      "failed notifier registration does not run the status query");
	CHECK(ut_share_call_count == 0,
	      "failed notifier registration does not share memory");
	CHECK(ut_msgq_unregister_count == 1,
	      "probe error path unregisters the msgq after the notifier failure");
	if (rc == 0 && g_ipc)
		mitee_msgq_remove(&pdev);
	mitee_global = NULL;
}

/* M-P1-05: a missing peer-name must not silently degrade to GH_SELF_VM. */
static void test_probe_peer_name_required(void)
{
	struct device_node node;
	struct platform_device pdev;
	int rc;

	ut_mitee_mock_reset();
	ut_dt_reset();
	ut_dt_set_u32("gunyah-shm-label", 5);
	ut_dt_set_bool("xiaomi,master");
	memset(&node, 0, sizeof(node));
	memset(&pdev, 0, sizeof(pdev));
	pdev.dev.of_node = &node;
	mitee_global = NULL;
	rc = mitee_msgq_probe(&pdev);
	CHECK(rc < 0, "probe fails without a peer-name property");
	CHECK(g_ipc == NULL, "missing peer-name does not publish IPC");
	if (rc == 0 && g_ipc)
		mitee_msgq_remove(&pdev);
	mitee_global = NULL;
}

/* R-P1-04(b): a RUNNING notification must not advance state 1 or state 2 to
 * the ready state.  It may only prepare static sharing from state 0. */
static void test_notify_running_does_not_complete_handshake(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;

	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = GH_RM_VM_STATUS_RUNNING;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	g_ipc = &ipc;
	ipc.vm_state = 1;
	ipc.static_handle = 0x77;
	CHECK(mitee_ipc_rm_notify(&ipc.rm_nb, GH_RM_NOTIF_VM_STATUS, &st) == NOTIFY_OK,
	      "RUNNING notification in state 1 is accepted");
	CHECK(ipc.vm_state == 1,
	      "RUNNING does not advance handshake state 1 to state 3");
	CHECK(!mitee_ipc_ready(), "state 1 with RUNNING is not ready");
	CHECK(ut_share_call_count == 0,
	      "RUNNING in state 1 does not re-share memory");

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	g_ipc = &ipc;
	ipc.vm_state = 2;
	ipc.static_handle = 0x77;
	ipc.msgq_handle_id = 0x88;
	CHECK(mitee_ipc_rm_notify(&ipc.rm_nb, GH_RM_NOTIF_VM_STATUS, &st) == NOTIFY_OK,
	      "RUNNING notification in state 2 is accepted");
	CHECK(ipc.vm_state == 2,
	      "RUNNING does not bypass a missing msg_id 2");
	CHECK(!mitee_ipc_ready(), "state 2 with RUNNING is not ready");
	CHECK(ut_share_call_count == 0,
	      "RUNNING in state 2 does not re-share memory");

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	g_ipc = &ipc;
	CHECK(mitee_ipc_rm_notify(&ipc.rm_nb, GH_RM_NOTIF_VM_STATUS, &st) == NOTIFY_OK,
	      "RUNNING notification in state 0 is accepted");
	CHECK(ipc.vm_state == 1,
	      "RUNNING from state 0 only prepares static sharing");
	CHECK(ipc.static_handle == 0x77 && ipc.msgq_handle_id == 0,
	      "RUNNING from state 0 shares static memory but no queue");
	CHECK(!mitee_ipc_ready(), "RUNNING from state 0 leaves IPC not ready");
	CHECK(ut_share_call_count == 1,
	      "RUNNING from state 0 shares static memory once");
}

/* R-P1-04(c): msg_id 2 is only valid in state 2 when both memparcels are
 * present.  Without msgq_handle_id it must be rejected. */
static void test_handshake_msg2_requires_queue_handle(void)
{
	struct mitee_ipc ipc;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	g_ipc = &ipc;
	ipc.vm_state = 2;
	ipc.static_handle = 0x77;
	ipc.msgq_handle_id = 0;
	ut_recv_mode = 1;
	ut_recv_custom = 1;
	ut_recv_type = 0;
	ut_recv_len = 0;
	ut_recv_msg_id = 2;
	ut_kthread_create(NULL, NULL, "msg2-no-queue");
	mitee_ipc_recv_thread(&ipc);
	CHECK(ipc.vm_state == 2,
	      "msg_id 2 without msgq_handle_id is rejected");
	CHECK(!mitee_ipc_ready(),
	      "rejected msg_id 2 does not make the IPC ready");
	CHECK(ut_send_count == 0,
	      "rejected msg_id 2 does not send a handshake frame");

	/* Even a corrupted state 3 must not open the call gate without both
	 * memparcel handles. */
	ipc.vm_state = 3;
	CHECK(!mitee_ipc_ready(),
	      "ready gate rejects state 3 without a queue memparcel");
	ipc.static_handle = 0;
	ipc.msgq_handle_id = 0x88;
	CHECK(!mitee_ipc_ready(),
	      "ready gate rejects state 3 without a static memparcel");
}

/* R-P1-04(d): the normal private msg_id 0/1/2 sequence still reaches state 3
 * and ready only after the queue memparcel is shared. */
static void test_handshake_normal_msg0_msg1_msg2(void)
{
	struct mitee_ipc ipc;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	g_ipc = &ipc;
	ipc.vm_state = 1;
	ipc.static_handle = 0x77;
	ipc.msgq_handle_id = 0;
	ut_share_handle = 0x88;
	ut_recv_custom = 1;
	ut_recv_type = 0;
	ut_recv_len = 0;

	ut_recv_mode = 1;
	ut_recv_msg_id = 0;
	ut_kthread_create(NULL, NULL, "handshake-msg0");
	mitee_ipc_recv_thread(&ipc);
	CHECK(ipc.vm_state == 2, "msg_id 0 advances state 1 to 2");
	CHECK(ut_send_count == 1, "msg_id 0 is acknowledged exactly once");

	ut_send_count = 0;
	ut_recv_mode = 1;
	ut_recv_msg_id = 1;
	ut_kthread_create(NULL, NULL, "handshake-msg1");
	mitee_ipc_recv_thread(&ipc);
	CHECK(ipc.vm_state == 2, "msg_id 1 keeps handshake at state 2");
	CHECK(ipc.msgq_handle_id == 0x88,
	      "msg_id 1 stores the queue memparcel handle");
	CHECK(ut_share_call_count == 1,
	      "msg_id 1 shares the queue exactly once");
	CHECK(ut_send_count == 2, "msg_id 1 sends both protocol frames");

	ut_send_count = 0;
	ut_recv_mode = 1;
	ut_recv_msg_id = 2;
	ut_kthread_create(NULL, NULL, "handshake-msg2");
	mitee_ipc_recv_thread(&ipc);
	CHECK(ipc.vm_state == 3, "msg_id 2 completes the handshake");
	CHECK(mitee_ipc_ready(),
	      "normal msg_id 0/1/2 path makes the IPC ready");
}

/* R-P1-04(e): query/notifier must run only after msgq registration and the
 * receiver thread exist.  Early RUNNING events still cannot mark the IPC
 * ready without the private handshake. */
static void test_probe_receiver_ready_before_rm_events(void)
{
	struct device_node node;
	struct platform_device pdev;
	int rc;

	ut_mitee_mock_reset();
	ut_setup_ipc_dt();
	memset(&node, 0, sizeof(node));
	memset(&pdev, 0, sizeof(pdev));
	pdev.dev.of_node = &node;
	ut_vm_status = GH_RM_VM_STATUS_RUNNING;
	ut_trigger_vm_status_on_register = 1;
	ut_register_vm_status = GH_RM_VM_STATUS_RUNNING;
	mitee_global = NULL;
	rc = mitee_msgq_probe(&pdev);
	CHECK(rc == 0, "probe succeeds with early RUNNING events");
	CHECK(ut_notifier_register_msgq_count == 1 &&
	      ut_notifier_register_kthread_count == 1,
	      "RM notifier fires only after msgq and receiver startup");
	CHECK(ut_vm_status_msgq_count == 1 &&
	      ut_vm_status_kthread_count == 1,
	      "status query runs only after msgq and receiver startup");
	CHECK(g_ipc != NULL && g_ipc->vm_state == 1 &&
	      g_ipc->static_handle == 0x77 && g_ipc->msgq_handle_id == 0,
	      "early RUNNING only prepares static sharing");
	CHECK(!mitee_ipc_ready(),
	      "early RUNNING events cannot make the IPC ready before handshake");
	if (rc == 0 && g_ipc)
		mitee_msgq_remove(&pdev);
	mitee_global = NULL;
}

/* M-P1-05: a duplicate READY event while already running must be a no-op;
 * re-sharing the static range would invalidate the live peer mapping. */
static void test_notify_duplicate_ready_no_reset(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.vm_state = 3;
	ipc.static_handle = 0x77;
	ipc.msgq_handle_id = 0x78;
	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = GH_RM_VM_STATUS_READY;
	CHECK(mitee_ipc_rm_notify(&ipc.rm_nb, GH_RM_NOTIF_VM_STATUS, &st) == NOTIFY_OK,
	      "duplicate READY is handled");
	CHECK(ipc.vm_state == 3, "duplicate READY does not downgrade state");
	CHECK(ipc.static_handle == 0x77 && ipc.msgq_handle_id == 0x78,
	      "duplicate READY keeps existing memparcel handles");
	CHECK(ut_share_call_count == 0 && ut_reclaim_count == 0,
	      "duplicate READY does not unshare/re-share memory");
}

/* M-P1-05: a failed static share must not leave vm_state=1 (which would let
 * the handshake proceed with static_handle==0). */
static void test_notify_share_failure_keeps_state(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.vm_state = 0;
	ut_share_fail = 1;
	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = GH_RM_VM_STATUS_READY;
	CHECK(mitee_ipc_rm_notify(&ipc.rm_nb, GH_RM_NOTIF_VM_STATUS, &st) == NOTIFY_OK,
	      "failed share event is handled");
	CHECK(ipc.vm_state == 0,
	      "failed static share leaves the IPC unready");
	CHECK(ipc.static_handle == 0, "failed static share stores no handle");
	CHECK(ut_share_call_count == 1, "up attempted the static share once");
}

/* M-P1-05: a RESET/down event must also clear in-flight IPC generation and
 * ring state so a wait cannot be satisfied by data from the old VM. */
static void test_notify_down_clears_channels(void)
{
	struct mitee_ipc ipc;
	struct { u16 vmid, reserved; u8 vm_status, os_status; u16 app_status; } st;

	ut_mitee_mock_reset();
	init_ipc(&ipc);
	ipc.vm_state = 3;
	ipc.static_handle = 0x80;
	ipc.msgq_handle_id = 0x90;
	ipc.ring.active_gen = 7;
	ipc.ring.head = 1;
	ipc.ring.tail = 0;
	ipc.fastcall.active_gen = 9;
	ipc.fastcall.flag = 1;
	memset(&st, 0, sizeof(st));
	st.vmid = 6;
	st.vm_status = GH_RM_VM_STATUS_RESET;
	CHECK(mitee_ipc_rm_notify(&ipc.rm_nb, GH_RM_NOTIF_VM_STATUS, &st) == NOTIFY_OK,
	      "RESET event is handled");
	CHECK(ipc.vm_state == 0, "RESET clears vm_state");
	CHECK(ipc.ring.active_gen == 0 && ipc.fastcall.active_gen == 0,
	      "RESET clears ring/fastcall generations");
	CHECK(ipc.ring.head == ipc.ring.tail && ipc.fastcall.flag == 0,
	      "RESET drains ring and fastcall reply state");
	CHECK(ut_reclaim_count == 2, "RESET reclaims queue and static memparcels");
}

int main(void)
{
	ut_verbose = 0;
	test_frame_lengths();
	test_smc_data_chunk_lengths();
	test_round_trip_late_reply();
	test_share_direction_and_rollbacks();
	test_static_unshare_paths();
	test_scm_restore_retry_state();
	test_up_retries_failed_reclaim_handles();
	test_up_queue_failure_still_shares_static();
	test_remove_path();
	test_probe_error_path();
	test_probe_late_running_vm();
	test_probe_late_ready_vm();
	test_probe_notifier_register_fails();
	test_probe_peer_name_required();
	test_notify_running_does_not_complete_handshake();
	test_handshake_msg2_requires_queue_handle();
	test_handshake_normal_msg0_msg1_msg2();
	test_probe_receiver_ready_before_rm_events();
	test_notify_duplicate_ready_no_reset();
	test_notify_share_failure_keeps_state();
	test_notify_down_clears_channels();
	printf("mitee_ipc: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
