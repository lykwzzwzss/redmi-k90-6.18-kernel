// SPDX-License-Identifier: GPL-2.0-only
/* Host-side unit test for the MiTEE SHM/lifecycle fixes. */
#include <ut_kernel.h>
#include <stdio.h>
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

/* Stubs for the other MiTEE translation units. */
static bool ut_ipc_ready;
static int (*ut_round_trip_hook)(u64 args[5]);
bool mitee_ipc_present(void) { return false; }
bool mitee_ipc_ready(void) { return ut_ipc_ready; }
int mitee_ipc_init(struct mitee_dev *dev) { (void)dev; return -ENODEV; }
void mitee_ipc_exit(void) { }
int mitee_ipc_round_trip(u64 args[5])
{
	if (ut_round_trip_hook)
		return ut_round_trip_hook(args);
	return -ENODEV;
}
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
static int ut_rm_order, ut_notify_order, ut_unregister_order;
static int ut_notify_free_calls;
static u32 ut_notify_handle;
static struct mitee_ctx *ut_notify_ctx;
void mitee_shm_rm_notify_free(struct mitee_shm *shm, struct mitee_ctx *ctx)
{
	ut_notify_free_calls++;
	ut_notify_order = ++ut_rm_order;
	ut_notify_handle = shm ? shm->sec_handle : 0;
	ut_notify_ctx = ctx;
}
void mitee_shm_rm_unregister(struct mitee_shm *shm)
{ ut_unregister_order = ++ut_rm_order; if (shm) shm->sec_handle = 0; }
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

static u8 pool_backing[64 * 1024] __attribute__((aligned(PAGE_SIZE)));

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
	dev->pool = gen_pool_create(PAGE_SHIFT, -1);
	dev->pool_va = pool_backing;
	dev->pool_pa = 0x80000000ULL;
	dev->pool_size = sizeof(pool_backing);
	dev->pool_ready = true;
	CHECK(gen_pool_add_virt(dev->pool, (unsigned long)pool_backing,
				 dev->pool_pa, sizeof(pool_backing), -1) == 0,
	      "fake pool init");
}

static void fini_dev(struct mitee_dev *dev)
{
	if (dev->pool)
		gen_pool_destroy(dev->pool);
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

struct rpc_msg {
	struct mitee_msg_arg arg;
	struct mitee_msg_param p[2];
};

static void rpc_msg_init(struct rpc_msg *m, u64 type, u64 size)
{
	memset(m, 0, sizeof(*m));
	m->arg.num_params = 1;
	m->p[0].attr = 1;
	m->p[0].a = type;
	m->p[0].b = size;
}

static struct mitee_shm *rpc_alloc(struct mitee_ctx *ctx, u32 type, size_t size,
				   struct rpc_msg *m)
{
	mitee_handle_rpc_shm_alloc(ctx, &m->arg);
	CHECK(m->arg.ret == 0, "RPC SHM_ALLOC returns 0");
	if (m->arg.ret)
		return NULL;
	return (struct mitee_shm *)(uintptr_t)m->p[0].c;
}

static void rpc_free(struct mitee_ctx *ctx, u64 type, struct mitee_shm *shm,
		     struct rpc_msg *m)
{
	memset(m, 0, sizeof(*m));
	m->arg.num_params = 1;
	m->p[0].attr = 1;
	m->p[0].a = type;
	m->p[0].b = shm->paddr;
	mitee_handle_rpc_shm_free(ctx, &m->arg);
	CHECK(m->arg.ret == 0, "RPC SHM_FREE returns 0");
}

static void test_memref_abi(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct mitee_shm *pool_shm, *reg_shm;
	struct mitee_shm *ureg_shm;
	static u8 user_pages[0x2000] __attribute__((aligned(PAGE_SIZE)));
	struct mitee_param p;
	struct mitee_msg_param mp;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	pool_shm = mitee_shm_alloc(&ctx, 0x2000, 0x23);
	CHECK(!IS_ERR(pool_shm), "pool SHM allocation succeeds");
	CHECK(pool_shm->from_pool && !pool_shm->kernel, "ordinary SHM is pool-backed");

	memset(&p, 0, sizeof(p));
	p.attr = 5;
	p.a = 0x100;
	p.b = 0x200;
	p.shm = pool_shm;
	memset(&mp, 0, sizeof(mp));
	mitee_to_msg_params(1, &p, &mp);
	CHECK(mp.attr == 9, "unregistered memref attr is type+4");
	CHECK(mp.a == pool_shm->paddr + 0x100, "unregistered a is paddr+offset");
	CHECK(mp.b == 0x200, "unregistered b is size");
	CHECK(mp.c == (u64)(uintptr_t)pool_shm, "unregistered c is shm pointer");

	reg_shm = mitee_shm_alloc(&ctx, 0x2000, 0x14a);
	CHECK(!IS_ERR(reg_shm), "vmalloc registered SHM allocation succeeds");
	CHECK(reg_shm->flags & 0x8, "registered SHM has TEE_SHM_REGISTER flag");
	CHECK(reg_shm->sec_handle == 0x5151, "registered SHM has memparcel handle");
	p.shm = reg_shm;
	memset(&mp, 0, sizeof(mp));
	mitee_to_msg_params(1, &p, &mp);
	CHECK(mp.attr == 5, "registered memref attr is type");
	CHECK(mp.a == 0x100, "registered a is offset");
	CHECK(mp.b == 0x200, "registered b is size");
	CHECK(mp.c == 0x5151, "registered c is handle");

	ureg_shm = mitee_shm_register(&ctx, (u64)(uintptr_t)user_pages, 0x2000, 0x1a);
	CHECK(!IS_ERR(ureg_shm), "user SHM_REGISTER succeeds");
	CHECK(ureg_shm->pinned && ureg_shm->flags == 0x1a &&
	      ureg_shm->sec_handle == 0x5151,
	      "user registered SHM has pinned pages, 0x1a flags and handle");
	p.shm = ureg_shm;
	memset(&mp, 0, sizeof(mp));
	mitee_to_msg_params(1, &p, &mp);
	CHECK(mp.attr == 5 && mp.a == 0x100 && mp.b == 0x200 && mp.c == 0x5151,
	      "user registered memref uses handle form");

	p.shm = NULL;
	p.attr = 6;
	p.a = 0x40;
	p.b = 0x80;
	memset(&mp, 0, sizeof(mp));
	mitee_to_msg_params(1, &p, &mp);
	CHECK(mp.attr == 10, "NULL memref attr is type+4");
	CHECK(mp.a == 0 && mp.b == 0x80 && mp.c == 0, "NULL memref fields");

	mitee_shm_release_ctx(&ctx);
	CHECK(list_empty(&ctx.shm_list), "ctx SHM list empty after release");
	/* R-P0-02: the ctx list is non-owning, so dropping the caller's initial
	 * references is what releases the SHMs. */
	mitee_shm_put(pool_shm);
	mitee_shm_put(reg_shm);
	mitee_shm_put(ureg_shm);
	CHECK(dev.pool->alloc_count == 0, "pool allocations released");
	CHECK(idr_find(&dev.shm_idr, 1) == NULL && idr_find(&dev.shm_idr, 2) == NULL &&
	      idr_find(&dev.shm_idr, 3) == NULL,
	      "registered SHM ids removed");
	fini_dev(&dev);
}

/* M-P1-06: the normal SHM free path must tell MiTEE (cmd 5) before the
 * memparcel is reclaimed, while the owning context is still alive. */
static void test_shm_free_sends_cmd5_before_unregister(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct mitee_shm *shm;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	shm = mitee_shm_alloc(&ctx, 0x1000, 0x14a);
	CHECK(!IS_ERR(shm), "registered vmalloc SHM allocation succeeds");
	if (IS_ERR(shm)) {
		fini_dev(&dev);
		return;
	}
	CHECK(shm->sec_handle == 0x5151, "SHM has a memparcel handle");
	ut_rm_order = 0;
	ut_notify_order = 0;
	ut_unregister_order = 0;
	ut_notify_free_calls = 0;
	ut_notify_handle = 0;
	ut_notify_ctx = NULL;
	mitee_shm_put(shm);
	CHECK(ut_notify_free_calls == 1,
	      "SHM free sends the cmd 5 notification");
	CHECK(ut_notify_handle == 0x5151,
	      "cmd 5 notification carries the SHM memparcel handle");
	CHECK(ut_notify_ctx == &ctx,
	      "cmd 5 notification receives the owning live context");
	CHECK(ut_notify_order == 1 && ut_unregister_order == 2,
	      "cmd 5 notification happens before the memparcel reclaim");
	fini_dev(&dev);
}

struct ut_rpc_0x5a_msg {
	struct mitee_msg_arg arg;
	struct mitee_msg_param p[2];
};

/* A2/M-P1-03 + A2/M-P1-09: unsupported RPC families must fail explicitly
 * with TEE_ERROR_NOT_SUPPORTED and leave all firmware-visible fields alone. */
static void test_rpc_unsupported_families(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct rpc_msg m;
	struct ut_rpc_0x5a_msg c;
	u64 orig_a, orig_b, orig_c;
	int variant;

	init_dev(&dev);
	init_ctx(&ctx, &dev);

	/* cmd 6 type 0 (supp SHM allocation) is unsupported. */
	memset(&m, 0, sizeof(m));
	m.arg.num_params = 1;
	m.p[0].attr = 1;
	m.p[0].a = 0;
	m.p[0].b = 0x1000;
	m.arg.ret = 0;
	mitee_handle_rpc_shm_alloc(&ctx, &m.arg);
	CHECK(m.arg.ret == 0xffff000a,
	      "RPC SHM_ALLOC type 0 reports NOT_SUPPORTED");
	CHECK(list_empty(&dev.kshm_list),
	      "unsupported SHM_ALLOC does not create a kernel SHM");

	/* cmd 7 type 0 (supp SHM free) is unsupported too. */
	memset(&m, 0, sizeof(m));
	m.arg.num_params = 1;
	m.p[0].attr = 1;
	m.p[0].a = 0;
	m.p[0].b = 0x1000;
	m.arg.ret = 0;
	mitee_handle_rpc_shm_free(&ctx, &m.arg);
	CHECK(m.arg.ret == 0xffff000a,
	      "RPC SHM_FREE type 0 reports NOT_SUPPORTED");

	/* 0x5a is used by secmem (id0=0,id1=0/1) and TUI (id0=1,id1=3). */
	for (variant = 0; variant < 3; variant++) {
		memset(&c, 0, sizeof(c));
		c.arg.num_params = 2;
		c.arg.ret = 0;
		if (variant < 2) {
			c.p[0].a = variant; /* id1 = 0 or 1 */
			c.p[0].b = 0;      /* id0 = 0 (secmem) */
		} else {
			c.p[0].a = 3;      /* id1 = 3 (TUI) */
			c.p[0].b = 1;      /* id0 = 1 */
		}
		c.p[0].c = 0x12345678;
		c.p[1].attr = 9;
		c.p[1].a = 0x40;
		c.p[1].b = 0x80;
		c.p[1].c = 0xabcdef;
		orig_a = c.p[0].a;
		orig_b = c.p[0].b;
		orig_c = c.p[0].c;
		mitee_handle_rpc_0x5a(&c.arg);
		CHECK(c.arg.ret == 0xffff000a,
		      "RPC 0x5a callback reports NOT_SUPPORTED");
		CHECK(c.p[0].a == orig_a && c.p[0].b == orig_b &&
		      c.p[0].c == orig_c,
		      "unsupported 0x5a callback leaves params unchanged");
		CHECK(c.p[1].attr == 9 && c.p[1].a == 0x40 &&
		      c.p[1].b == 0x80 && c.p[1].c == 0xabcdef,
		      "unsupported 0x5a callback leaves second memref unchanged");
	}
	fini_dev(&dev);
}

static void test_kernel_shm_pool_and_lifecycle(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct rpc_msg m;
	int i;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	for (i = 0; i < 100; i++) {
		struct mitee_shm *s1, *s2;
		int id2;
		u32 flags1;

		rpc_msg_init(&m, 1, 0x1000);
		s1 = rpc_alloc(&ctx, 1, 0x1000, &m);
		CHECK(s1 != NULL, "RPC type 1 alloc succeeds");
		if (!s1) break;
		CHECK(s1->from_pool && s1->kernel && s1->ctx == NULL,
		      "kernel type 1 SHM is pool-backed and ctx-independent");
		CHECK(refcount_read(&s1->refs) == 1, "kernel SHM starts with refcount 1");
		flags1 = s1->flags;
		CHECK(flags1 == 0xa1, "type 1 final flags are 0xa1");
		CHECK(s1->id == -1, "type 1 SHM has no id");
		CHECK(list_empty(&ctx.shm_list) && !list_empty(&dev.kshm_list),
		      "kernel SHM lives only on kshm_list");
		rpc_free(&ctx, 1, s1, &m);

		rpc_msg_init(&m, 2, 0x2000);
		s2 = rpc_alloc(&ctx, 2, 0x2000, &m);
		CHECK(s2 != NULL, "RPC type 2 alloc succeeds");
		if (!s2) break;
		CHECK(s2->from_pool && s2->kernel && s2->ctx == NULL,
		      "kernel type 2 SHM is pool-backed and ctx-independent");
		CHECK(s2->flags == 0xa3, "type 2 final flags are 0xa3");
		id2 = s2->id;
		CHECK(id2 > 0, "type 2 SHM has an idr id");
		CHECK(idr_find(&dev.shm_idr, id2) == s2, "idr maps id to SHM");
		CHECK(refcount_read(&s2->refs) == 1, "type 2 SHM starts with refcount 1");
		rpc_free(&ctx, 2, s2, &m);
		CHECK(idr_find(&dev.shm_idr, id2) == NULL, "type 2 idr entry removed on free");
		CHECK(dev.pool->alloc_count == 0, "pool allocation returned on free");
	}
	CHECK(dev.pool->alloc_count == 0, "no pool leak after 100 alloc/free cycles");
	CHECK(list_empty(&dev.kshm_list), "no kshm list leak");
	CHECK(idr_find(&dev.shm_idr, 1) == NULL && idr_find(&dev.shm_idr, 2) == NULL,
	      "no idr leak");
	fini_dev(&dev);
}

static void test_ctx_close_then_shm_free_no_uaf(void)
{
	struct mitee_dev dev;
	struct mitee_ctx *ctx_a, *ctx_b;
	struct rpc_msg m;
	struct mitee_shm *shm;
	int id;

	init_dev(&dev);
	ctx_a = kzalloc(sizeof(*ctx_a), GFP_KERNEL);
	ctx_b = kzalloc(sizeof(*ctx_b), GFP_KERNEL);
	CHECK(ctx_a && ctx_b, "ctx allocations succeed");
	if (!ctx_a || !ctx_b) { kfree(ctx_a); kfree(ctx_b); fini_dev(&dev); return; }
	init_ctx(ctx_a, &dev);
	init_ctx(ctx_b, &dev);
	rpc_msg_init(&m, 2, 0x1000);
	shm = rpc_alloc(ctx_a, 2, 0x1000, &m);
	CHECK(shm != NULL, "kernel SHM allocated for ctx A");
	if (!shm) { kfree(ctx_a); kfree(ctx_b); fini_dev(&dev); return; }
	id = shm->id;
	CHECK(shm->ctx == NULL, "kernel SHM does not keep a ctx pointer");
	mitee_shm_release_ctx(ctx_a);
	mitee_ctx_put(ctx_a); /* simulate the last file reference closing */
	rpc_free(ctx_b, 2, shm, &m);
	CHECK(idr_find(&dev.shm_idr, id) == NULL, "SHM_FREE after ctx close removes id");
	CHECK(dev.pool->alloc_count == 0, "SHM_FREE after ctx close frees pages");
	CHECK(list_empty(&dev.kshm_list), "SHM_FREE after ctx close removes kshm");
	mitee_ctx_put(ctx_b);
	fini_dev(&dev);
}

static void test_cross_ctx_isolation(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx_a, ctx_b;
	struct mitee_shm *user_shm, *kshm;
	struct mitee_param params[1];
	struct tee_ioctl_param up;
	struct rpc_msg m;
	int uid, kid;

	init_dev(&dev);
	init_ctx(&ctx_a, &dev);
	init_ctx(&ctx_b, &dev);

	user_shm = mitee_shm_alloc(&ctx_a, 0x2000, 0x23);
	CHECK(!IS_ERR(user_shm) && user_shm->id > 0, "user SHM created in ctx A");
	uid = user_shm->id;
	CHECK(mitee_shm_get_from_id(&ctx_b, uid) == NULL,
	      "ctx B cannot reference ctx A SHM id");
	CHECK(mitee_shm_get_from_id(&ctx_a, uid) == user_shm,
	      "ctx A can reference its own SHM id");
	mitee_shm_put(user_shm); /* drop the lookup reference */

	memset(&up, 0, sizeof(up));
	up.attr = 5;
	up.a = 0;
	up.b = user_shm->size;
	up.c = uid;
	memset(params, 0, sizeof(params));
	CHECK(mitee_params_from_user(&ctx_b, 1, (u64)(uintptr_t)&up, params) == -EINVAL,
	      "ctx B MEMREF parameter is rejected");
	memset(params, 0, sizeof(params));
	CHECK(mitee_params_from_user(&ctx_a, 1, (u64)(uintptr_t)&up, params) == 0,
	      "ctx A MEMREF parameter is accepted");
	CHECK(params[0].shm == user_shm, "ctx A MEMREF resolves its SHM");
	mitee_params_free(1, params);

	rpc_msg_init(&m, 2, 0x1000);
	kshm = rpc_alloc(&ctx_a, 2, 0x1000, &m);
	CHECK(kshm != NULL && kshm->kernel && kshm->id > 0, "kernel SHM has an id");
	kid = kshm->id;
	CHECK(mitee_shm_get_from_id(&ctx_a, kid) == NULL,
	      "kernel SHM id is not reachable by userspace lookup");
	memset(&up, 0, sizeof(up));
	up.attr = 5;
	up.b = kshm->size;
	up.c = kid;
	memset(params, 0, sizeof(params));
	CHECK(mitee_params_from_user(&ctx_a, 1, (u64)(uintptr_t)&up, params) == -EINVAL,
	      "user MEMREF cannot reference kernel SHM");
	rpc_free(&ctx_a, 2, kshm, &m);
	mitee_shm_release_ctx(&ctx_a);
	/* The ctx list is non-owning; release the user SHM's initial reference
	 * before checking that the pool and lists are empty. */
	mitee_shm_put(user_shm);
	CHECK(dev.pool->alloc_count == 0, "all SHM freed in isolation test");
	CHECK(list_empty(&dev.kshm_list) && list_empty(&ctx_a.shm_list),
	      "all SHM lists empty in isolation test");
	fini_dev(&dev);
}

static void test_alloc_flag_recognition(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct mitee_shm *s1, *s2;
	int s2_id;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	s1 = mitee_shm_alloc(&ctx, 0x1000, 0x81);
	CHECK(!IS_ERR(s1), "flags 0x81 allocation succeeds");
	CHECK(s1->from_pool && s1->flags == 0xa1 && s1->id == -1,
	      "flags 0x81 recognized as pool, final flags 0xa1, no id");
	s2 = mitee_shm_alloc(&ctx, 0x1000, 0x83);
	CHECK(!IS_ERR(s2), "flags 0x83 allocation succeeds");
	CHECK(s2->from_pool && s2->flags == 0xa3 && s2->id > 0,
	      "flags 0x83 recognized as pool, final flags 0xa3, with id");
	s2_id = s2->id;
	mitee_shm_release_ctx(&ctx);
	/* Drop the caller-owned initial references of these direct-API SHMs. */
	mitee_shm_put(s1);
	mitee_shm_put(s2);
	CHECK(dev.pool->alloc_count == 0, "0x81/0x83 pool allocations released");
	CHECK(idr_find(&dev.shm_idr, s2_id) == NULL, "0x83 idr entry released");
	fini_dev(&dev);
}

/* R-P0-01/R-P0-02: exercise the real ioctl reference sequence.  The ioctl
 * returns with only the fd's SHM reference; the ctx list is a non-owning
 * index and each live user SHM holds a reference on its ctx.  Closing
 * /dev/tee0 before the SHM fd must therefore keep the SHM alive until the
 * fd is closed. */
static void test_user_shm_fd_then_ctx_close(void)
{
	struct mitee_dev dev;
	struct mitee_ctx *ctx;
	struct tee_ioctl_shm_alloc_data d;
	struct file file;
	struct mitee_shm *shm;
	int fd, id;

	init_dev(&dev);
	ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
	CHECK(ctx != NULL, "ctx allocation succeeds");
	if (!ctx) {
		fini_dev(&dev);
		return;
	}
	init_ctx(ctx, &dev);
	memset(&d, 0, sizeof(d));
	d.size = 0x2000;
	d.flags = 0;
	fd = mitee_ioctl_shm_alloc(ctx, (unsigned long)&d);
	CHECK(fd >= 0, "shm alloc ioctl returns an fd");
	CHECK(!list_empty(&ctx->shm_list), "allocated SHM is on ctx->shm_list");
	if (fd < 0 || list_empty(&ctx->shm_list)) {
		if (ctx)
			mitee_ctx_put(ctx);
		fini_dev(&dev);
		return;
	}
	shm = list_first_entry(&ctx->shm_list, struct mitee_shm, node);
	id = shm->id;
	CHECK(refcount_read(&shm->refs) == 1,
	      "ioctl result owns only the fd's SHM reference");
	CHECK(refcount_read(&ctx->refs) == 2,
	      "ctx has one file reference and one user SHM reference");
	CHECK(idr_find(&dev.shm_idr, id) == shm, "SHM id is published");

	/* close /dev/tee0 while the SHM fd is still open */
	mitee_shm_release_ctx(ctx);
	CHECK(list_empty(&ctx->shm_list), "ctx list index detached on close");
	CHECK(refcount_read(&shm->refs) == 1,
	      "ctx close drops no SHM reference");
	CHECK(shm->ctx == ctx, "live SHM still records its owning ctx");
	mitee_ctx_put(ctx); /* drop the file reference; SHM keeps ctx alive */
	CHECK(refcount_read(&ctx->refs) == 1,
	      "SHM keeps the ctx alive after the file closes");
	CHECK(idr_find(&dev.shm_idr, id) == shm,
	      "SHM stays registered while the fd keeps it alive");
	CHECK(dev.pool->alloc_count > 0, "pool buffer is still owned by the open fd");

	/* now close the SHM fd: this is the last reference and frees both */
	memset(&file, 0, sizeof(file));
	file.private_data = shm;
	CHECK(mitee_shm_release(NULL, &file) == 0, "fd release succeeds");
	CHECK(idr_find(&dev.shm_idr, id) == NULL, "fd release removes the SHM id");
	CHECK(dev.pool->alloc_count == 0, "fd release frees the pool buffer");
	/* ctx is released by the final SHM free; do not dereference it here. */
	fini_dev(&dev);
}

static void test_user_shm_fd_close_before_ctx(void)
{
	struct mitee_dev dev;
	struct mitee_ctx *ctx;
	struct tee_ioctl_shm_alloc_data d;
	struct file file;
	struct mitee_shm *shm;
	int fd, id;

	init_dev(&dev);
	ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
	CHECK(ctx != NULL, "reverse-order ctx allocation succeeds");
	if (!ctx) {
		fini_dev(&dev);
		return;
	}
	init_ctx(ctx, &dev);
	memset(&d, 0, sizeof(d));
	d.size = 0x2000;
	fd = mitee_ioctl_shm_alloc(ctx, (unsigned long)&d);
	CHECK(fd >= 0, "reverse-order shm alloc ioctl succeeds");
	if (fd < 0 || list_empty(&ctx->shm_list)) {
		mitee_ctx_put(ctx);
		fini_dev(&dev);
		return;
	}
	shm = list_first_entry(&ctx->shm_list, struct mitee_shm, node);
	id = shm->id;
	CHECK(refcount_read(&shm->refs) == 1,
	      "reverse-order SHM has only the fd reference");
	CHECK(refcount_read(&ctx->refs) == 2,
	      "reverse-order ctx has file plus SHM references");

	/* Close the SHM fd while /dev/tee0 is still open.  The object must be
	 * released immediately rather than lingering until the ctx closes. */
	memset(&file, 0, sizeof(file));
	file.private_data = shm;
	CHECK(mitee_shm_release(NULL, &file) == 0, "fd release before ctx close succeeds");
	CHECK(idr_find(&dev.shm_idr, id) == NULL,
	      "fd close releases the SHM id immediately");
	CHECK(dev.pool->alloc_count == 0,
	      "fd close returns the pool buffer immediately");
	CHECK(list_empty(&ctx->shm_list),
	      "fd close unlinks the SHM from ctx->shm_list");
	CHECK(refcount_read(&ctx->refs) == 1,
	      "ctx is left with only the open file reference");

	/* Closing /dev/tee0 afterwards frees the ctx. */
	mitee_shm_release_ctx(ctx);
	mitee_ctx_put(ctx);
	CHECK(dev.pool->alloc_count == 0, "pool stays empty after ctx close");
	fini_dev(&dev);
}

static void test_user_shm_mmap_survives_ctx_close(void)
{
	struct mitee_dev dev;
	struct mitee_ctx *ctx, *reg_ctx;
	struct tee_ioctl_shm_alloc_data d;
	struct tee_ioctl_shm_register_data rd;
	struct vm_area_struct vma;
	struct file file;
	struct mitee_shm *shm, *reg_shm;
	static u8 user_pages[0x2000] __attribute__((aligned(PAGE_SIZE)));
	int fd, reg_fd, id, reg_id;

	init_dev(&dev);
	ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
	CHECK(ctx != NULL, "mmap ctx allocation succeeds");
	if (!ctx) {
		fini_dev(&dev);
		return;
	}
	init_ctx(ctx, &dev);
	memset(&d, 0, sizeof(d));
	d.size = 0x2000;
	fd = mitee_ioctl_shm_alloc(ctx, (unsigned long)&d);
	CHECK(fd >= 0, "mmap test shm alloc ioctl succeeds");
	if (fd < 0 || list_empty(&ctx->shm_list)) {
		mitee_ctx_put(ctx);
		fini_dev(&dev);
		return;
	}
	shm = list_first_entry(&ctx->shm_list, struct mitee_shm, node);
	id = shm->id;
	CHECK(refcount_read(&shm->refs) == 1, "mmap test SHM has only the fd reference");
	CHECK(refcount_read(&ctx->refs) == 2, "mmap test ctx has file+SHM references");

	/* A VMA keeps the SHM fd's struct file alive. */
	memset(&file, 0, sizeof(file));
	file.private_data = shm;
	memset(&vma, 0, sizeof(vma));
	vma.vm_start = 0x10000000;
	vma.vm_end = vma.vm_start + 0x1000;
	CHECK(mitee_shm_mmap(&file, &vma) == 0, "SHM mmap succeeds before ctx close");

	mitee_shm_release_ctx(ctx);
	mitee_ctx_put(ctx); /* file reference dropped; SHM keeps ctx alive */
	CHECK(list_empty(&ctx->shm_list), "mmap ctx list index detached");
	CHECK(refcount_read(&shm->refs) == 1,
	      "ctx close leaves the file/VMA reference alive");
	CHECK(refcount_read(&ctx->refs) == 1,
	      "mmap SHM keeps ctx alive after /dev/tee0 close");
	CHECK(mitee_shm_mmap(&file, &vma) == 0,
	      "SHM mmap still works after /dev/tee0 close");
	CHECK(dev.pool->alloc_count > 0, "pool buffer survives while VMA holds the fd");
	CHECK(mitee_shm_release(NULL, &file) == 0,
	      "closing the fd/VMA releases the final SHM reference");
	CHECK(idr_find(&dev.shm_idr, id) == NULL, "mmap SHM id removed after VMA close");
	CHECK(dev.pool->alloc_count == 0, "mmap SHM pool buffer freed after VMA close");

	/* The register ioctl has the same fd-owned lifecycle. */
	reg_ctx = kzalloc(sizeof(*reg_ctx), GFP_KERNEL);
	CHECK(reg_ctx != NULL, "registered SHM ctx allocation succeeds");
	if (!reg_ctx) {
		fini_dev(&dev);
		return;
	}
	init_ctx(reg_ctx, &dev);
	memset(&rd, 0, sizeof(rd));
	rd.addr = (u64)(uintptr_t)user_pages;
	rd.length = 0x2000;
	reg_fd = mitee_ioctl_shm_register(reg_ctx, (unsigned long)&rd);
	CHECK(reg_fd >= 0, "shm register ioctl returns an fd");
	if (reg_fd >= 0 && !list_empty(&reg_ctx->shm_list)) {
		reg_shm = list_first_entry(&reg_ctx->shm_list, struct mitee_shm, node);
		reg_id = reg_shm->id;
		CHECK(refcount_read(&reg_shm->refs) == 1,
		      "registered SHM has only the fd reference");
		mitee_shm_release_ctx(reg_ctx);
		mitee_ctx_put(reg_ctx);
		CHECK(refcount_read(&reg_shm->refs) == 1,
		      "ctx close drops no registered SHM reference");
		CHECK(idr_find(&dev.shm_idr, reg_id) == reg_shm,
		      "registered SHM stays alive for its fd");
		memset(&file, 0, sizeof(file));
		file.private_data = reg_shm;
		CHECK(mitee_shm_release(NULL, &file) == 0,
		      "registered SHM fd release succeeds");
		CHECK(idr_find(&dev.shm_idr, reg_id) == NULL,
		      "registered SHM id removed on fd release");
	} else {
		mitee_ctx_put(reg_ctx);
	}
	fini_dev(&dev);
}

/* R-P0-02: closing an SHM fd while /dev/tee0 stays open must release the
 * SHM, its id, pool allocation and ctx list node immediately.  A 64 KiB
 * mock pool can hold at most sixteen 4 KiB allocations, so a loop of 64
 * cycles fails with -ENOMEM if the old "list owns the allocation" model
 * lingers. */
static void test_user_shm_fd_close_releases_pool(void)
{
	struct mitee_dev dev;
	struct mitee_ctx *ctx;
	struct tee_ioctl_shm_alloc_data d;
	struct file file;
	struct mitee_shm *shm;
	int i, fd, id;

	init_dev(&dev);
	ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
	CHECK(ctx != NULL, "repeated fd-close ctx allocation succeeds");
	if (!ctx) {
		fini_dev(&dev);
		return;
	}
	init_ctx(ctx, &dev);
	for (i = 0; i < 64; i++) {
		memset(&d, 0, sizeof(d));
		d.size = 0x1000;
		fd = mitee_ioctl_shm_alloc(ctx, (unsigned long)&d);
		CHECK(fd >= 0, "repeated alloc succeeds while ctx stays open");
		if (fd < 0)
			break;
		CHECK(!list_empty(&ctx->shm_list),
		      "new SHM is indexed on ctx before fd close");
		if (list_empty(&ctx->shm_list))
			break;
		shm = list_first_entry(&ctx->shm_list, struct mitee_shm, node);
		id = shm->id;
		memset(&file, 0, sizeof(file));
		file.private_data = shm;
		CHECK(mitee_shm_release(NULL, &file) == 0,
		      "repeated fd release succeeds");
		CHECK(idr_find(&dev.shm_idr, id) == NULL,
		      "fd close removes the id before ctx close");
		CHECK(list_empty(&ctx->shm_list),
		      "fd close removes the ctx list node before ctx close");
		CHECK(dev.pool->alloc_count == 0,
		      "fd close returns pool memory before ctx close");
		CHECK(refcount_read(&ctx->refs) == 1,
		      "only the open file reference remains after fd close");
	}
	CHECK(i == 64, "64 alloc/fd-close cycles complete without pool exhaustion");
	CHECK(dev.pool->alloc_count == 0, "pool is empty after the loop");
	CHECK(list_empty(&ctx->shm_list), "ctx list is empty after the loop");
	mitee_shm_release_ctx(ctx);
	mitee_ctx_put(ctx);
	fini_dev(&dev);
}

/* Exercise the real miTEE file open/release path (not just the static SHM
 * helpers) with a live user SHM: the ctx must stay alive through the SHM
 * until its fd is closed, and the file release must remove it from
 * dev->ctx_list. */
static void test_tee_file_ctx_lifecycle(void)
{
	struct mitee_dev dev;
	struct inode inode;
	struct file file;
	struct mitee_ctx *ctx;
	struct tee_ioctl_shm_alloc_data d;
	struct mitee_shm *shm;
	int fd = -1, id = -1;

	init_dev(&dev);
	memset(&inode, 0, sizeof(inode));
	inode.i_cdev = &dev.clnt_cdev;
	memset(&file, 0, sizeof(file));
	mitee_global = &dev;
	CHECK(mitee_tee_open(&inode, &file) == 0, "tee file open succeeds");
	ctx = file.private_data;
	CHECK(ctx != NULL, "tee file open creates ctx");
	if (!ctx) {
		mitee_global = NULL;
		fini_dev(&dev);
		return;
	}
	CHECK(refcount_read(&ctx->refs) == 1, "opened ctx has one file reference");
	CHECK(!list_empty(&dev.ctx_list), "opened ctx is on dev->ctx_list");

	memset(&d, 0, sizeof(d));
	d.size = 0x2000;
	fd = mitee_ioctl_shm_alloc(ctx, (unsigned long)&d);
	CHECK(fd >= 0, "shm alloc through real ctx succeeds");
	if (fd >= 0 && !list_empty(&ctx->shm_list)) {
		shm = list_first_entry(&ctx->shm_list, struct mitee_shm, node);
		id = shm->id;
		CHECK(refcount_read(&shm->refs) == 1, "fd owns the SHM reference");
		CHECK(refcount_read(&ctx->refs) == 2,
		      "live SHM holds one ctx reference");
		CHECK(mitee_tee_release(&inode, &file) == 0,
		      "tee file release succeeds with live SHM");
		CHECK(list_empty(&dev.ctx_list),
		      "tee file release removes ctx from dev->ctx_list");
		CHECK(refcount_read(&ctx->refs) == 1,
		      "SHM keeps ctx alive after tee file release");
		CHECK(idr_find(&dev.shm_idr, id) == shm,
		      "SHM id survives until its fd closes");
		CHECK(dev.pool->alloc_count > 0,
		      "pool buffer survives until SHM fd closes");
		memset(&file, 0, sizeof(file));
		file.private_data = shm;
		CHECK(mitee_shm_release(NULL, &file) == 0,
		      "SHM fd release succeeds after tee file release");
		CHECK(idr_find(&dev.shm_idr, id) == NULL,
		      "SHM fd release removes the id");
		CHECK(dev.pool->alloc_count == 0,
		      "SHM fd release frees the pool buffer");
	} else {
		mitee_tee_release(&inode, &file);
	}
	mitee_global = NULL;
	fini_dev(&dev);
}

static int ut_rt_poll_ack_calls;
static int ut_rt_poll_ack_advance_calls;

static int ut_rt_poll_ack(u64 args[5])
{
	ut_rt_poll_ack_calls++;
	/* A non-ACK poll result means "go dequeue the response". */
	args[0] = 0;
	return 0;
}

static int ut_rt_poll_ack_advance(u64 args[5])
{
	ut_rt_poll_ack_advance_calls++;
	args[0] = MITEE_RT_POLL_ACK;
	jiffies += 40000; /* jump past the 30 s call deadline */
	return 0;
}

static void fill_rx_slot(struct mitee_queue *q, unsigned int idx, u32 task_id,
			 u32 status, u32 ret)
{
	struct mitee_msg_slot *slot = &q->rx_data[idx];
	struct mitee_msg_arg *m = (struct mitee_msg_arg *)slot->arg;

	memset(slot, 0, sizeof(*slot));
	slot->magic = MITEE_TEE_MAGIC;
	slot->version = MITEE_TEE_VERSION;
	slot->task_id = task_id;
	slot->type = status;
	memset(m, 0, 0x20);
	m->ret = ret;
	m->num_params = 0;
}

/* M-P1-02: a final response carrying an old task_id must be discarded; the
 * call must keep waiting for and consume the response for its own id. */
static void test_do_call_task_id_filter(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct mitee_msg_arg arg;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	CHECK(mitee_queue_init(&dev.queue) == 0, "queue init for task_id test");
	atomic_set(&dev.task_id, 0);
	fill_rx_slot(&dev.queue, 0, 0x99, MITEE_RX_STATUS_FINAL, 0xdead);
	fill_rx_slot(&dev.queue, 1, 1, MITEE_RX_STATUS_FINAL, 0x1234);
	dev.queue.rx_hdr->head = 2;
	dev.queue.rx_hdr->tail = 0;

	ut_ipc_ready = true;
	ut_round_trip_hook = ut_rt_poll_ack;
	ut_rt_poll_ack_calls = 0;
	memset(&arg, 0, sizeof(arg));
	CHECK(mitee_do_call_with_arg(&ctx, &arg) == 0,
	      "do_call succeeds after discarding a stale response");
	CHECK(arg.ret == 0x1234,
	      "do_call consumes the matching response, not the stale one");
	CHECK(dev.queue.rx_hdr->tail == 2,
	      "both the stale and matching responses were drained");
	CHECK(ut_rt_poll_ack_calls == 2,
	      "stale response triggers one extra poll before the match");

	ut_ipc_ready = false;
	ut_round_trip_hook = NULL;
	mitee_queue_deinit(&dev.queue);
	fini_dev(&dev);
}

/* M-P1-02: a firmware that keeps answering POLL_ACK forever must hit the
 * wall-clock call deadline instead of the 1,000,000-retry counter. */
static void test_do_call_wall_clock_deadline(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct mitee_msg_arg arg;
	unsigned long saved_jiffies = jiffies;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	CHECK(mitee_queue_init(&dev.queue) == 0, "queue init for deadline test");
	atomic_set(&dev.task_id, 0);
	ut_ipc_ready = true;
	ut_round_trip_hook = ut_rt_poll_ack_advance;
	ut_rt_poll_ack_advance_calls = 0;
	memset(&arg, 0, sizeof(arg));
	CHECK(mitee_do_call_with_arg(&ctx, &arg) == -ETIMEDOUT,
	      "do_call returns -ETIMEDOUT when the wall-clock deadline expires");
	CHECK(ut_rt_poll_ack_advance_calls <= 2,
	      "deadline bounds polling instead of using the 1,000,000 retry count");
	CHECK(arg.ret == 0, "deadline path does not copy partial results");

	jiffies = saved_jiffies;
	ut_ipc_ready = false;
	ut_round_trip_hook = NULL;
	mitee_queue_deinit(&dev.queue);
	fini_dev(&dev);
}

/* R-P1-04: the TEE call gate must fail closed when the IPC handshake has not
 * completed (for example a late RUNNING VM with no msg_id 0/1/2 sequence). */
static void test_do_call_requires_ipc_ready(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct mitee_msg_arg arg;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	memset(&arg, 0, sizeof(arg));
	ut_ipc_ready = false;
	CHECK(mitee_do_call_with_arg(&ctx, &arg) == -EAGAIN,
	      "do_call returns -EAGAIN while the IPC handshake is incomplete");
	CHECK(arg.ret == 0,
	      "unready do_call leaves the caller argument untouched");
	ut_ipc_ready = true;
	fini_dev(&dev);
}

struct ut_arg_canary {
	struct mitee_msg_arg arg;
	u8 canary[0x40];
};

static void fill_rx_slot_params(struct mitee_queue *q, unsigned int idx,
				u32 task_id, u32 status, u32 num_params)
{
	struct mitee_msg_slot *slot = &q->rx_data[idx];
	struct mitee_msg_arg *m = (struct mitee_msg_arg *)slot->arg;

	memset(slot, 0, sizeof(*slot));
	slot->magic = MITEE_TEE_MAGIC;
	slot->version = MITEE_TEE_VERSION;
	slot->task_id = task_id;
	slot->type = status;
	memset(m, 0, 0x20);
	m->cmd = 0x77;
	m->num_params = num_params;
}

/* M-P1-02 (follow-up): an RPC request with more parameters than the original
 * call must not expand the caller's output buffer limit.  A final response
 * larger than the caller's original buffer has to be rejected before any
 * copy, leaving memory past the caller's arg untouched. */
static void test_do_call_rejects_oversized_final_response(void)
{
	struct mitee_dev dev;
	struct mitee_ctx ctx;
	struct ut_arg_canary buf;
	unsigned int i;

	init_dev(&dev);
	init_ctx(&ctx, &dev);
	CHECK(mitee_queue_init(&dev.queue) == 0, "queue init for response overflow test");
	atomic_set(&dev.task_id, 0);
	fill_rx_slot_params(&dev.queue, 0, 1, MITEE_RX_STATUS_RPC, 2);
	fill_rx_slot_params(&dev.queue, 1, 1, MITEE_RX_STATUS_FINAL, 2);
	dev.queue.rx_hdr->head = 2;
	dev.queue.rx_hdr->tail = 0;

	memset(&buf, 0, sizeof(buf));
	buf.arg.num_params = 1;
	for (i = 0; i < sizeof(buf.canary); i++)
		buf.canary[i] = 0xa5;

	ut_ipc_ready = true;
	ut_round_trip_hook = ut_rt_poll_ack;
	ut_rt_poll_ack_calls = 0;
	CHECK(mitee_do_call_with_arg(&ctx, &buf.arg) == -EIO,
	      "do_call rejects a final response larger than the caller buffer");
	CHECK(buf.arg.ret == 0, "rejected response does not update the caller arg");
	CHECK(buf.canary[0] == 0xa5 && buf.canary[sizeof(buf.canary) - 1] == 0xa5,
	      "caller canary past the original arg remains intact");

	ut_ipc_ready = false;
	ut_round_trip_hook = NULL;
	mitee_queue_deinit(&dev.queue);
	fini_dev(&dev);
}

int main(void)
{
	ut_verbose = 0;
	test_memref_abi();
	test_shm_free_sends_cmd5_before_unregister();
	test_rpc_unsupported_families();
	test_kernel_shm_pool_and_lifecycle();
	test_ctx_close_then_shm_free_no_uaf();
	test_cross_ctx_isolation();
	test_alloc_flag_recognition();
	test_user_shm_fd_then_ctx_close();
	test_user_shm_fd_close_before_ctx();
	test_user_shm_mmap_survives_ctx_close();
	test_user_shm_fd_close_releases_pool();
	test_tee_file_ctx_lifecycle();
	test_do_call_task_id_filter();
	test_do_call_wall_clock_deadline();
	test_do_call_requires_ipc_ready();
	test_do_call_rejects_oversized_final_response();
	printf("mitee_core: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
