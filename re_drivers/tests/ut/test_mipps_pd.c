// SPDX-License-Identifier: GPL-2.0-only
/* Host-side unit test for MiPPS PD API lifecycle/null guards (S-P1-10). */
#define UT_REAL_MUTEX 1
#include <ut_kernel.h>
#include <stdio.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include "../../mipps/src/mipps_pd_core.c"

static int failures;
static int checks;

struct platform_driver mipps_glink_driver;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

static bool ut_glink_ready = true;
static bool ut_glink_up = true;
static int ut_read_rc;
static int ut_write_rc;
static u32 ut_read_value;
static int ut_read_calls;
static int ut_write_calls;
static int (*ut_read_hook)(void);
static int ut_ops_registered;
static int ut_ops_unregistered;
static int ut_sysfs_fail;
static int ut_sysfs_exits;
static int ut_sysfs_cb_test;
static volatile int ut_sysfs_cb_active;
static volatile int ut_sysfs_cb_entered;
static volatile int ut_sysfs_cb_go;
static volatile int ut_sysfs_cb_done;
static int ut_sysfs_exit_write_held;
static int ut_sysfs_exit_wait_timeout;

bool mipps_glink_driver_ready(void) { return ut_glink_ready; }
bool mipps_glink_is_up(void) { return ut_glink_up; }
int mipps_glink_register_ops(const struct mipps_glink_ops *ops, void *priv)
{ (void)ops; (void)priv; ut_ops_registered++; return 0; }
void mipps_glink_unregister_ops(void *priv)
{ (void)priv; ut_ops_unregistered++; }

int mipps_glink_read_prop(u32 prop, void *data, u32 len)
{
	(void)prop;
	ut_read_calls++;
	if (ut_read_hook)
		return ut_read_hook();
	if (ut_read_rc)
		return ut_read_rc;
	if (data && len >= sizeof(u32))
		memcpy(data, &ut_read_value, sizeof(u32));
	return 0;
}

int mipps_glink_write_prop(u32 prop, const void *data, u32 len)
{(void)prop; (void)data; (void)len; ut_write_calls++; return ut_write_rc; }

int mipps_pd_sysfs_init(struct mipps_pd *pd)
{ (void)pd; return ut_sysfs_fail ? -EIO : 0; }

/* R-P1-05: simulate the kernfs lock-order hazard.  A sysfs callback has
 * already acquired an active reference and is waiting to enter an exported
 * API (down_read).  sysfs_exit() must be entered without the lifecycle write
 * lock; if the write lock is held, the callback cannot make progress and
 * remove() would deadlock waiting for the active reference to drain. */
void mipps_pd_sysfs_exit(struct mipps_pd *pd)
{
	int i;

	(void)pd;
	ut_sysfs_exits++;
	if (!ut_sysfs_cb_test)
		return;
	if (pthread_rwlock_tryrdlock(&mipps_pd_life_lock.lock) == 0) {
		pthread_rwlock_unlock(&mipps_pd_life_lock.lock);
	} else {
		ut_sysfs_exit_write_held = 1;
	}
	__atomic_store_n(&ut_sysfs_cb_go, 1, __ATOMIC_RELEASE);
	if (ut_sysfs_exit_write_held)
		return;
	for (i = 0; i < 2000 && __atomic_load_n(&ut_sysfs_cb_active,
						__ATOMIC_ACQUIRE); i++)
		usleep(1000);
	if (__atomic_load_n(&ut_sysfs_cb_active, __ATOMIC_ACQUIRE))
		ut_sysfs_exit_wait_timeout = 1;
}

static void reset_test(void)
{
	ut_glink_ready = true;
	ut_glink_up = true;
	ut_read_rc = 0;
	ut_write_rc = 0;
	ut_read_value = 0;
	ut_read_calls = 0;
	ut_write_calls = 0;
	ut_read_hook = NULL;
	ut_ops_registered = 0;
	ut_ops_unregistered = 0;
	ut_sysfs_fail = 0;
	ut_sysfs_exits = 0;
	ut_sysfs_cb_test = 0;
	ut_sysfs_cb_active = 0;
	ut_sysfs_cb_entered = 0;
	ut_sysfs_cb_go = 0;
	ut_sysfs_cb_done = 0;
	ut_sysfs_exit_write_held = 0;
	ut_sysfs_exit_wait_timeout = 0;
	mipps_pd_dev = NULL;
}

/* S-P1-10: every exported PD entry point must refuse with -ENODEV before
 * probe and after remove, without dereferencing the missing pd. */
static void test_pd_api_without_device(void)
{
	u32 val = 0xabcd;
	u32 state = 0;
	struct mipps_vdm_data data;
	u8 byte = 0;

	reset_test();
	ut_read_rc = -EIO;
	ut_write_rc = -EIO;
	CHECK(mipps_pd_get_pd_type(&val) == -ENODEV,
	      "get_pd_type returns -ENODEV without a PD");
	CHECK(val == 0xabcd, "get_pd_type leaves output untouched");
	CHECK(ut_read_calls == 0,
	      "get_pd_type does not touch Glink without a PD");
	CHECK(mipps_pd_get_verify_process(&val) == -ENODEV,
	      "get_verify_process returns -ENODEV without a PD");
	CHECK(ut_read_calls == 0,
	      "simple getter does not touch Glink without a PD");
	CHECK(mipps_pd_set_verify_process(1) == -ENODEV,
	      "set_verify_process returns -ENODEV without a PD");
	CHECK(ut_write_calls == 0,
	      "setter does not touch Glink without a PD");
	CHECK(mipps_pd_get_current_state(&val) == -ENODEV,
	      "get_current_state returns -ENODEV without a PD");
	CHECK(mipps_pd_get_data_role(&byte) == -ENODEV,
	      "get_data_role returns -ENODEV without a PD");
	CHECK(mipps_pd_request_vdm_cmd(1, &val, 4) == -ENODEV,
	      "request_vdm_cmd returns -ENODEV without a PD");
	CHECK(mipps_pd_get_vdm_cmd(&state, &data) == -ENODEV,
	      "get_vdm_cmd returns -ENODEV without a PD");
	CHECK(!mipps_pd_is_ready(), "is_ready is false without a PD");
}

static void test_pd_probe_remove_lifecycle(void)
{
	struct platform_device pdev;
	struct device_node node;
	u32 val = 0;

	reset_test();
	memset(&pdev, 0, sizeof(pdev));
	memset(&node, 0, sizeof(node));
	pdev.dev.of_node = &node;
	CHECK(mipps_pd_probe(&pdev) == 0, "PD probe succeeds");
	CHECK(mipps_pd_dev != NULL && ut_ops_registered == 1,
	      "probe publishes PD after registering Glink ops");
	CHECK(mipps_pd_is_ready(), "probed PD is ready while Glink is up");
	CHECK(mipps_pd_get_verify_process(&val) == 0,
	      "probed PD getters succeed");

	/* Type 0xb maps to 0xc when the PD is verified. */
	ut_read_value = 0xb;
	mipps_pd_dev->pd_verified = 1;
	CHECK(mipps_pd_get_pd_type(&val) == 0 && val == 0xc,
	      "get_pd_type maps verified type 0xb to 0xc");

	mipps_pd_remove(&pdev);
	CHECK(mipps_pd_dev == NULL, "PD remove clears the global pointer");
	CHECK(ut_ops_unregistered == 1, "PD remove unregisters Glink ops");
	CHECK(ut_sysfs_exits == 1, "PD remove tears down sysfs");
	CHECK(mipps_pd_get_pd_type(&val) == -ENODEV,
	      "get_pd_type rejects calls after remove");
	CHECK(mipps_pd_get_verify_process(&val) == -ENODEV,
	      "simple getter rejects calls after remove");
	CHECK(!mipps_pd_is_ready(), "is_ready is false after remove");
}

static void test_pd_sysfs_failure_not_published(void)
{
	struct platform_device pdev;

	reset_test();
	ut_sysfs_fail = 1;
	memset(&pdev, 0, sizeof(pdev));
	CHECK(mipps_pd_probe(&pdev) == -EIO, "PD probe reports sysfs failure");
	CHECK(mipps_pd_dev == NULL, "sysfs failure leaves no published PD");
	CHECK(ut_ops_registered == 1 && ut_ops_unregistered == 1,
	      "sysfs failure unregisters the Glink ops");
}

struct pd_thread_arg {
	struct platform_device *pdev;
	int done;
	int ret;
};

static volatile int ut_block_entered;
static volatile int ut_block_release;

static int blocking_read_hook(void)
{
	__atomic_store_n(&ut_block_entered, 1, __ATOMIC_RELEASE);
	while (!__atomic_load_n(&ut_block_release, __ATOMIC_ACQUIRE))
		sched_yield();
	return 0;
}

static void *pd_remove_thread(void *arg)
{
	struct pd_thread_arg *a = arg;

	mipps_pd_remove(a->pdev);
	__atomic_store_n(&a->done, 1, __ATOMIC_RELEASE);
	return NULL;
}

static void *pd_get_thread(void *arg)
{
	struct pd_thread_arg *a = arg;
	u32 val;

	a->ret = mipps_pd_get_verify_process(&val);
	return NULL;
}

struct pd_sysfs_cb_arg {
	int ret;
};

static void *pd_sysfs_cb_thread(void *arg)
{
	struct pd_sysfs_cb_arg *a = arg;
	u32 val;

	__atomic_store_n(&ut_sysfs_cb_active, 1, __ATOMIC_RELEASE);
	__atomic_store_n(&ut_sysfs_cb_entered, 1, __ATOMIC_RELEASE);
	while (!__atomic_load_n(&ut_sysfs_cb_go, __ATOMIC_ACQUIRE))
		sched_yield();
	a->ret = mipps_pd_get_verify_process(&val);
	__atomic_store_n(&ut_sysfs_cb_done, 1, __ATOMIC_RELEASE);
	__atomic_store_n(&ut_sysfs_cb_active, 0, __ATOMIC_RELEASE);
	return NULL;
}

/* R-P1-05: remove() must not hold the lifecycle write lock when it enters
 * sysfs removal.  The simulated sysfs callback already owns an active
 * reference and needs the read lock; holding the write lock would deadlock
 * exactly like kernfs + exported PD API in the real unbind path. */
static void test_pd_remove_sysfs_callback_lock_order(void)
{
	struct platform_device pdev;
	struct pd_sysfs_cb_arg cb_arg;
	struct pd_thread_arg remove_arg;
	pthread_t cb_thread, remove_thread;

	reset_test();
	memset(&pdev, 0, sizeof(pdev));
	memset(&cb_arg, 0, sizeof(cb_arg));
	memset(&remove_arg, 0, sizeof(remove_arg));
	CHECK(mipps_pd_probe(&pdev) == 0,
	      "PD probe before sysfs callback lock-order test");
	remove_arg.pdev = &pdev;
	ut_sysfs_cb_test = 1;
	ut_sysfs_exit_write_held = 0;
	ut_sysfs_exit_wait_timeout = 0;
	CHECK(pthread_create(&cb_thread, NULL, pd_sysfs_cb_thread, &cb_arg) == 0,
	      "simulated sysfs callback thread starts");
	while (!__atomic_load_n(&ut_sysfs_cb_entered, __ATOMIC_ACQUIRE))
		sched_yield();
	CHECK(pthread_create(&remove_thread, NULL, pd_remove_thread, &remove_arg) == 0,
	      "remove thread starts with an active sysfs callback");
	pthread_join(remove_thread, NULL);
	pthread_join(cb_thread, NULL);
	CHECK(remove_arg.done, "remove completes after the sysfs callback");
	CHECK(!ut_sysfs_exit_write_held,
	      "remove does not hold the lifecycle write lock during sysfs_exit");
	CHECK(!ut_sysfs_exit_wait_timeout,
	      "sysfs_exit waits for the active callback without deadlock");
	CHECK(__atomic_load_n(&ut_sysfs_cb_done, __ATOMIC_ACQUIRE) &&
	      cb_arg.ret == 0,
	      "simulated sysfs callback completed its exported API call");
	CHECK(ut_sysfs_exits == 1, "sysfs teardown ran exactly once");
	CHECK(mipps_pd_dev == NULL, "PD is cleared after the callback drained");
}

/* R-P1-05: the duplicate-probe cleanup path must also remove its sysfs
 * attributes without holding the lifecycle write lock. */
static void test_pd_duplicate_probe_sysfs_cleanup_lock_order(void)
{
	struct platform_device pdev1, pdev2;

	reset_test();
	memset(&pdev1, 0, sizeof(pdev1));
	memset(&pdev2, 0, sizeof(pdev2));
	CHECK(mipps_pd_probe(&pdev1) == 0, "first PD probe succeeds");
	ut_sysfs_cb_test = 1;
	ut_sysfs_exit_write_held = 0;
	CHECK(mipps_pd_probe(&pdev2) == -EBUSY,
	      "duplicate PD probe fails with -EBUSY");
	CHECK(!ut_sysfs_exit_write_held,
	      "duplicate-probe cleanup does not hold the write lock during sysfs_exit");
	CHECK(ut_sysfs_exits == 1, "duplicate probe removed its own sysfs group");
	CHECK(mipps_pd_dev != NULL, "duplicate probe kept the existing PD published");
	CHECK(ut_ops_unregistered == 1,
	      "duplicate probe unregistered its own Glink ops");
	ut_sysfs_cb_test = 0;
	mipps_pd_remove(&pdev1);
	CHECK(mipps_pd_dev == NULL, "first PD removed after duplicate cleanup");
}

/* S-P1-10: remove() must wait for an in-flight public API that holds the
 * lifecycle read lock, so the PD cannot be freed under it. */
static void test_pd_remove_waits_for_api(void)
{
	struct platform_device pdev;
	struct pd_thread_arg get_arg, remove_arg;
	pthread_t get_thread, remove_thread;

	reset_test();
	memset(&pdev, 0, sizeof(pdev));
	CHECK(mipps_pd_probe(&pdev) == 0, "PD probe before concurrency test");
	memset(&get_arg, 0, sizeof(get_arg));
	memset(&remove_arg, 0, sizeof(remove_arg));
	remove_arg.pdev = &pdev;
	ut_block_entered = 0;
	ut_block_release = 0;
	ut_read_hook = blocking_read_hook;
	CHECK(pthread_create(&get_thread, NULL, pd_get_thread, &get_arg) == 0,
	      "API reader thread starts");
	while (!__atomic_load_n(&ut_block_entered, __ATOMIC_ACQUIRE))
		sched_yield();
	CHECK(pthread_create(&remove_thread, NULL, pd_remove_thread, &remove_arg) == 0,
	      "remove thread starts");
	usleep(50000);
	CHECK(!__atomic_load_n(&remove_arg.done, __ATOMIC_ACQUIRE),
	      "remove blocks while an API reader holds the lifecycle lock");
	CHECK(mipps_pd_dev != NULL,
	      "PD stays published until the in-flight API finishes");
	__atomic_store_n(&ut_block_release, 1, __ATOMIC_RELEASE);
	pthread_join(get_thread, NULL);
	pthread_join(remove_thread, NULL);
	CHECK(get_arg.ret == 0, "in-flight API completed before remove");
	CHECK(remove_arg.done, "remove completes after the API reader exits");
	CHECK(mipps_pd_dev == NULL, "PD is cleared after remove");
}

int main(void)
{
	ut_verbose = 0;
	test_pd_api_without_device();
	test_pd_probe_remove_lifecycle();
	test_pd_sysfs_failure_not_published();
	test_pd_remove_waits_for_api();
	test_pd_remove_sysfs_callback_lock_order();
	test_pd_duplicate_probe_sysfs_cleanup_lock_order();
	printf("mipps_pd: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
