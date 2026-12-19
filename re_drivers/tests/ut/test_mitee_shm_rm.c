// SPDX-License-Identifier: GPL-2.0-only
/* Host-side unit test for MiTEE SHM cmd5-before-reclaim (M-P1-06). */
#include <ut_kernel.h>
#include <stdio.h>
#include "mock_mitee_ipc.h"
#include "../../mitee/src/mitee_shm_rm.c"

static int failures;
static int checks;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

static int ut_ipc_ready;
static int ut_call_count;
static int ut_call_rc;
static u32 ut_call_cmd;
static u32 ut_call_num_params;
static u64 ut_call_attr;
static u64 ut_call_handle;
static int ut_call_saw_reclaim;
static int ut_hyp_count;
static int ut_hyp_fail;

bool mitee_ipc_ready(void) { return ut_ipc_ready; }
bool mitee_ipc_present(void) { return ut_ipc_ready; }
int mitee_ipc_get_peer_vmids(u16 *host, u16 *peer)
{
	*host = ut_host_vmid;
	*peer = ut_peer_vmid;
	return 0;
}

int hyp_assign_table(struct sg_table *table, u32 *source_vm_list,
		     int source_nelems, int *dest_vm_list,
		     int *dest_perm_list, int dest_nelems)
{
	(void)table; (void)source_vm_list; (void)source_nelems;
	(void)dest_vm_list; (void)dest_perm_list; (void)dest_nelems;
	ut_hyp_count++;
	return ut_hyp_fail;
}

int mitee_do_call_with_arg(struct mitee_ctx *ctx, struct mitee_msg_arg *arg)
{
	struct mitee_msg_param *p;

	(void)ctx;
	ut_call_count++;
	ut_call_saw_reclaim = ut_reclaim_count;
	if (!arg)
		return -EINVAL;
	ut_call_cmd = arg->cmd;
	ut_call_num_params = arg->num_params;
	p = (struct mitee_msg_param *)(arg + 1);
	ut_call_attr = arg->num_params ? p[0].attr : 0;
	ut_call_handle = arg->num_params ? p[0].c : 0;
	return ut_call_rc;
}

static void reset_rm(void)
{
	ut_mitee_mock_reset();
	ut_ipc_ready = 1;
	ut_call_count = 0;
	ut_call_rc = 0;
	ut_call_cmd = 0;
	ut_call_num_params = 0;
	ut_call_attr = 0;
	ut_call_handle = 0;
	ut_call_saw_reclaim = -1;
	ut_hyp_count = 0;
	ut_hyp_fail = 0;
}

static struct page *ut_pages[2];

static void init_test_shm(struct mitee_shm *shm, struct mitee_ctx *ctx)
{
	memset(shm, 0, sizeof(*shm));
	memset(ctx, 0, sizeof(*ctx));
	ut_pages[0] = (struct page *)(uintptr_t)0x100000;
	ut_pages[1] = (struct page *)(uintptr_t)0x101000;
	shm->pages = ut_pages;
	shm->nr_pages = 2;
	ctx->supp = false;
}

/* M-P1-06: the cmd5 RPC must carry the vendor argument layout and be sent
 * before ghd_rm_mem_reclaim() in the normal free path. */
static void test_notify_before_reclaim(void)
{
	struct mitee_shm shm;
	struct mitee_ctx ctx;
	int rc;

	reset_rm();
	init_test_shm(&shm, &ctx);
	rc = mitee_shm_rm_register(&shm);
	CHECK(rc == 0, "SHM memparcel registration succeeds");
	CHECK(shm.sec_handle == 0x77, "registration records the memparcel handle");
	mitee_shm_rm_notify_free(&shm, &ctx);
	CHECK(ut_call_count == 1, "notify_free sends exactly one cmd5 call");
	CHECK(ut_call_cmd == 5 && ut_call_num_params == 1,
	      "cmd5 arg has cmd=5 and one parameter");
	CHECK(ut_call_attr == 5 && ut_call_handle == 0x77,
	      "cmd5 param is attr=5 with the SHM memparcel handle");
	CHECK(ut_call_saw_reclaim == 0,
	      "cmd5 is sent before the memparcel is reclaimed");
	CHECK(ut_reclaim_count == 0, "notify_free itself does not reclaim");
	mitee_shm_rm_unregister(&shm);
	CHECK(ut_reclaim_count == 1 && ut_reclaim_handles[0] == 0x77,
	      "unregister reclaims the parcel after cmd5");

	/* A failed RPC must not prevent the reclaim from running. */
	reset_rm();
	init_test_shm(&shm, &ctx);
	CHECK(mitee_shm_rm_register(&shm) == 0, "second registration succeeds");
	ut_call_rc = -EIO;
	mitee_shm_rm_notify_free(&shm, &ctx);
	CHECK(ut_call_count == 1, "failed cmd5 was attempted");
	mitee_shm_rm_unregister(&shm);
	CHECK(ut_reclaim_count == 1,
	      "reclaim still runs after a failed cmd5 RPC");
}

static void test_notify_skips_when_not_allowed(void)
{
	struct mitee_shm shm;
	struct mitee_ctx ctx;

	/* Supplicant context: vendor's _supp unregister path does not send cmd5. */
	reset_rm();
	init_test_shm(&shm, &ctx);
	CHECK(mitee_shm_rm_register(&shm) == 0, "supp SHM registration succeeds");
	ctx.supp = true;
	mitee_shm_rm_notify_free(&shm, &ctx);
	CHECK(ut_call_count == 0, "supplicant context does not send cmd5");
	mitee_shm_rm_unregister(&shm);
	CHECK(ut_reclaim_count == 1, "supp SHM is still reclaimed");

	/* IPC not ready: do not block the teardown on an EAGAIN call. */
	reset_rm();
	init_test_shm(&shm, &ctx);
	CHECK(mitee_shm_rm_register(&shm) == 0, "ready-gated SHM registration succeeds");
	ut_ipc_ready = 0;
	mitee_shm_rm_notify_free(&shm, &ctx);
	CHECK(ut_call_count == 0, "cmd5 is skipped while IPC is not ready");
	mitee_shm_rm_unregister(&shm);
	CHECK(ut_reclaim_count == 1, "SHM is still reclaimed while IPC is not ready");

	/* No memparcel handle means there is no id for the firmware to drop. */
	reset_rm();
	init_test_shm(&shm, &ctx);
	shm.sec_handle = 0;
	mitee_shm_rm_notify_free(&shm, &ctx);
	CHECK(ut_call_count == 0, "zero memparcel handle skips cmd5");

	/* Missing context: cannot call, and must not crash. */
	reset_rm();
	init_test_shm(&shm, &ctx);
	CHECK(mitee_shm_rm_register(&shm) == 0, "context-less SHM registration succeeds");
	mitee_shm_rm_notify_free(&shm, NULL);
	CHECK(ut_call_count == 0, "missing context skips cmd5");
	mitee_shm_rm_unregister(&shm);
	CHECK(ut_reclaim_count == 1, "context-less SHM is still reclaimed");
}

int main(void)
{
	ut_verbose = 0;
	test_notify_before_reclaim();
	test_notify_skips_when_not_allowed();
	printf("mitee_shm_rm: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
