// SPDX-License-Identifier: GPL-2.0-only
/* Host-side SPDX test for MiTEE SHM id/refcount lookup races (M-P1-07). */
#define UT_REAL_MUTEX 1
#include <ut_kernel.h>
#include <stdio.h>
#include <pthread.h>
#include <sched.h>
#include "../../mitee/src/mitee_core.c"

static int failures;
static int checks;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

static int ut_unreg_calls;
static int ut_notify_calls;

/* Stubs for the other MiTEE translation units. */
bool mitee_ipc_present(void) { return false; }
bool mitee_ipc_ready(void) { return false; }
int mitee_ipc_init(struct mitee_dev *dev) { (void)dev; return -ENODEV; }
void mitee_ipc_exit(void) { }
int mitee_ipc_round_trip(u64 args[5]) { (void)args; return -ENODEV; }
int mitee_ipc_get_peer_vmids(u16 *host, u16 *peer)
{ (void)host; (void)peer; return -ENODEV; }
int mitee_supp_thrd_req(struct mitee_ctx *ctx, u32 cmd, u32 num_params,
			struct mitee_msg_param *params)
{ (void)ctx; (void)cmd; (void)num_params; (void)params; return -ENODEV; }
void mitee_supp_release(struct mitee_dev *dev) { (void)dev; }
int mitee_supp_recv(struct mitee_ctx *ctx, u64 ubuf, u64 buf_len)
{ (void)ctx; (void)ubuf; (void)buf_len; return -ENODEV; }
int mitee_supp_send(struct mitee_ctx *ctx, u64 ubuf, u64 buf_len)
{ (void)ctx; (void)ubuf; (void)buf_len; return -ENODEV; }
int mitee_shm_rm_register(struct mitee_shm *shm)
{ shm->sec_handle = 0x5151; return 0; }
void mitee_shm_rm_unregister(struct mitee_shm *shm)
{
	if (shm)
		shm->sec_handle = 0;
	__atomic_add_fetch(&ut_unreg_calls, 1, __ATOMIC_RELAXED);
}
void mitee_shm_rm_notify_free(struct mitee_shm *shm, struct mitee_ctx *ctx)
{ (void)shm; (void)ctx; __atomic_add_fetch(&ut_notify_calls, 1, __ATOMIC_RELAXED); }
void mitee_shm_rm_cleanup(void) { }
int mitee_memlog_init(void) { return -ENODEV; }
void mitee_memlog_exit(void) { }
int mitee_memlog_set_region(phys_addr_t pa, size_t size)
{ (void)pa; (void)size; return -ENODEV; }
bool mitee_memlog_ready(void) { return false; }
void mitee_memlog_note_activity(void) { }
int mitee_tui_init(void) { return -ENODEV; }
void mitee_tui_exit(void) { }
bool mitee_tui_respond(u32 id, const void *buf, size_t len)
{ (void)id; (void)buf; (void)len; return false; }

static void init_dev(struct mitee_dev *dev)
{
	memset(dev, 0, sizeof(*dev));
	mutex_init(&dev->ctx_lock);
	INIT_LIST_HEAD(&dev->ctx_list);
	mutex_init(&dev->supp_lock);
	mutex_init(&dev->shm_lock);
	idr_init(&dev->shm_idr);
	INIT_LIST_HEAD(&dev->kshm_list);
	mutex_init(&dev->call_lock);
	atomic_set(&dev->task_id, 0);
	mutex_init(&dev->late_init_lock);
}

static void init_ctx(struct mitee_ctx *ctx, struct mitee_dev *dev)
{
	memset(ctx, 0, sizeof(*ctx));
	ctx->dev = dev;
	refcount_set(&ctx->refs, 1);
	mutex_init(&ctx->lock);
	INIT_LIST_HEAD(&ctx->shm_list);
	INIT_LIST_HEAD(&ctx->sess_list);
}

struct lookup_race {
	struct mitee_ctx *ctx;
	int id;
	int start;
	int stop;
	long lookups;
	long hits;
};

static void *lookup_worker(void *arg)
{
	struct lookup_race *race = arg;

	while (!__atomic_load_n(&race->start, __ATOMIC_ACQUIRE))
		sched_yield();
	while (!__atomic_load_n(&race->stop, __ATOMIC_ACQUIRE)) {
		struct mitee_shm *shm = mitee_shm_get_from_id(race->ctx, race->id);

		if (shm) {
			__atomic_add_fetch(&race->hits, 1, __ATOMIC_RELAXED);
			mitee_shm_put(shm);
		}
		__atomic_add_fetch(&race->lookups, 1, __ATOMIC_RELAXED);
	}
	return NULL;
}

/* M-P1-07: race get_from_id() against the last put().  The idr entry may
 * disappear while another thread is looking it up, but a lookup must never
 * resurrect a zero-refcount SHM or return a freed object. */
static void test_shm_id_lookup_vs_last_put(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	long total_hits = 0;
	int round;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	for (round = 0; round < 200; round++) {
		struct lookup_race race;
		struct mitee_shm *shm;
		pthread_t threads[2];
		int i;
		int id;

		shm = mitee_shm_alloc(&ctx, 0x1000, 0x14a);
		CHECK(!IS_ERR(shm), "SHM allocation for race round");
		if (IS_ERR(shm))
			break;
		id = shm->id;
		memset(&race, 0, sizeof(race));
		race.ctx = &ctx;
		race.id = id;
		for (i = 0; i < 2; i++) {
			CHECK(pthread_create(&threads[i], NULL, lookup_worker, &race) == 0,
			      "lookup worker thread starts");
		}
		__atomic_store_n(&race.start, 1, __ATOMIC_RELEASE);
		while (__atomic_load_n(&race.lookups, __ATOMIC_RELAXED) < 20)
			sched_yield();
		mitee_shm_put(shm);
		__atomic_store_n(&race.stop, 1, __ATOMIC_RELEASE);
		for (i = 0; i < 2; i++)
			pthread_join(threads[i], NULL);
		total_hits += __atomic_load_n(&race.hits, __ATOMIC_RELAXED);
		CHECK(mitee_shm_get_from_id(&ctx, id) == NULL,
		      "freed SHM id is no longer resolvable");
		CHECK(__atomic_load_n(&ut_unreg_calls, __ATOMIC_RELAXED) == round + 1,
		      "SHM was reclaimed exactly once after the race");
	}
	CHECK(total_hits > 0,
	      "lookup race observed live SHM references before the last put");
	CHECK(idr_find(&dev.shm_idr, 1) == NULL,
	      "idr entry is removed after all SHM references are gone");
}

int main(void)
{
	ut_verbose = 0;
	test_shm_id_lookup_vs_last_put();
	printf("mitee_shm_id: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
