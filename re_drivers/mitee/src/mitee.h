/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Clean-room MiTEE driver for Redmi K90 (annibale / SM8750), Linux 6.18.
 *
 * This driver re-implements the uapi of the vendor mitee_dlkm.ko:
 *   /dev/tee0, /dev/teepriv0, /dev/mitee-tui, /dev/mitee-tui-supp,
 *   /proc/mitee_log, /proc/mitee_log_key and the exported SMC notify API.
 *
 * Every value that could not be proven from the binary is marked
 * UNVERIFIED.  See re_drivers/mitee/SPEC.md for the full specification.
 */
#ifndef MITEE_H
#define MITEE_H

#include <linux/types.h>
#include <linux/list.h>
#include <linux/mutex.h>
#include <linux/wait.h>
#include <linux/completion.h>
#include <linux/idr.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/file.h>
#include <linux/anon_inodes.h>
#include <linux/of.h>
#include <linux/mm.h>
#include <linux/vmalloc.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/ioctl.h>
#include <linux/genalloc.h>
#include <linux/io.h>
#include <linux/overflow.h>
#include <linux/refcount.h>
#include <linux/atomic.h>
#include <crypto/sha1.h>
#include <linux/cred.h>
#include <linux/uuid.h>
#include <linux/dcache.h>
#include <uapi/linux/tee.h>

/* ------------------------------------------------------------------ */
/* Wire protocol constants (SPEC §5.3/§5.4)                            */
/* ------------------------------------------------------------------ */
#define MITEE_TEE_MAGIC		0x4d49	/* "MI" */
#define MITEE_TEE_VERSION	1
#define MITEE_RING_SIZE		16
#define MITEE_SLOT_SIZE		0x100
#define MITEE_ARG_MAX		0xec
#define MITEE_QUEUE_PAGES	3
#define MITEE_QUEUE_SIZE	(MITEE_QUEUE_PAGES * PAGE_SIZE)
#define MITEE_TX_HDR_OFF	0x800
#define MITEE_RX_DATA_OFF	0x1000
#define MITEE_TX_DATA_OFF	0x2000

#define MITEE_RX_STATUS_FINAL	0x80000001
#define MITEE_RX_STATUS_RPC	0x80000002

/* Worker / SMCCC round trip commands (SPEC §5.4, §6.4) */
#define MITEE_RT_POLL		0x80000000
#define MITEE_RT_POLL_ACK	0x80000002
#define MITEE_RT_GET_SHM	0x0a
#define MITEE_RT_GET_MEMLOG	0x0b
#define MITEE_RT_REG_QUEUE	0x0c
#define MITEE_RT_SMC_NOTIFY	0x0d

/* Message argument (SPEC §5.3) */
struct mitee_msg_arg {
	u32 cmd;
	u32 func;
	u32 session;
	u32 cancel_id;
	u32 pad;
	u32 ret;
	u32 ret_origin;
	u32 num_params;
};

struct mitee_msg_param {
	u64 attr;
	u64 a;
	u64 b;
	u64 c;
};

struct mitee_msg_slot {
	u32 magic;
	u32 version;
	u32 reserved;
	u32 task_id;
	u32 type;		/* TX: 1 = first, 2 = follow-up; RX: status */
	u8 arg[MITEE_ARG_MAX];
} __packed;

struct mitee_ring_hdr {
	u64 head;
	u64 tail;
	u64 size;
};

struct mitee_queue {
	void *va;
	phys_addr_t pa;
	size_t size;
	struct mitee_ring_hdr *rx_hdr;
	struct mitee_ring_hdr *tx_hdr;
	struct mitee_msg_slot *rx_data;
	struct mitee_msg_slot *tx_data;
	struct mutex tx_lock;
	struct mutex rx_lock;
};

/* ------------------------------------------------------------------ */
/* TEE objects                                                         */
/* ------------------------------------------------------------------ */
struct mitee_dev;

struct mitee_ctx {
	struct list_head node;
	struct mitee_dev *dev;
	refcount_t refs;		/* open file + one per live user SHM */
	bool supp;
	bool supp_nowait;
	struct list_head shm_list;	/* non-owning index of live user SHMs */
	struct list_head sess_list;
	struct mutex lock;
};

struct mitee_session {
	struct list_head node;
	u32 id;
};

struct mitee_shm {
	struct list_head node;		/* ctx->shm_list or dev->kshm_list */
	struct list_head fd_node;	/* unused */
	struct mitee_dev *dev;
	struct mitee_ctx *ctx;		/* owning ctx, kept until this SHM is freed */
	refcount_t refs;
	int id;				/* -1 if no idr entry */
	u32 flags;			/* flags reported to userspace */
	u32 sec_handle;			/* Gunyah memparcel handle (UNVERIFIED) */
	size_t size;
	void *kaddr;			/* vmalloc area or NULL */
	u64 paddr;			/* physical address for contiguous buffers */
	struct page **pages;
	unsigned int nr_pages;
	bool vmalloc;
	bool pinned;			/* pages pinned from userspace */
	bool kernel;			/* kernel shm from RPC SHM_ALLOC */
	bool from_pool;			/* allocated from the cmd 10 shared pool */
	size_t alloc_size;
};

struct mitee_ipc;

struct mitee_dev {
	struct device *clnt_device;
	struct device *supp_device;
	struct cdev clnt_cdev;
	struct cdev supp_cdev;
	struct class *tee_class;
	dev_t tee_devt;
	struct mutex ctx_lock;
	struct list_head ctx_list;
	struct mutex shm_lock;
	struct idr shm_idr;
	struct list_head kshm_list;

	struct mitee_queue queue;
	struct mutex call_lock;
	atomic_t task_id;

	struct mutex supp_lock;
	wait_queue_head_t supp_wq;
	struct completion supp_avail;
	struct mitee_ctx *supp_ctx;
	struct mitee_supp_req *supp_pending;
	struct mitee_supp_req *supp_current;
	u32 supp_next_id;
	u32 supp_id_gen;

	struct mitee_ipc *ipc;
	void *pool_va;
	phys_addr_t pool_pa;
	size_t pool_size;
	struct gen_pool *pool;
	bool pool_ready;
	struct mutex late_init_lock;	/* U53: serialise deferred cmd10/cmd11 init */
	unsigned long late_init_next;	/* U53: retry throttle (jiffies) */
	bool queue_release_blocked;	/* IPC queue pages still owned by peer */
	bool tui_supported;
	bool memlog_supported;
};

struct mitee_supp_req {
	struct list_head node;
	u32 id;
	u32 cmd;
	u32 num_params;
	struct mitee_msg_param *params;
	u32 ret;
	bool completed;
	bool abandoned;
	struct completion done;
};

extern struct mitee_dev *mitee_global;

/* core */
int mitee_queue_init(struct mitee_queue *q);
void mitee_queue_deinit(struct mitee_queue *q);
void mitee_queue_reset(struct mitee_queue *q);
int mitee_tx_enqueue(struct mitee_queue *q, u32 task_id, u32 type,
		     const void *arg, size_t len);
int mitee_rx_dequeue(struct mitee_queue *q, void *buf, size_t buflen,
		     u32 *task_id, u32 *status);
int mitee_do_call_with_arg(struct mitee_ctx *ctx, struct mitee_msg_arg *arg);
struct mitee_shm *mitee_shm_alloc(struct mitee_ctx *ctx, size_t size, u32 flags);
struct mitee_shm *mitee_shm_register(struct mitee_ctx *ctx, u64 uaddr,
				     size_t size, u32 flags);
void mitee_shm_put(struct mitee_shm *shm);

/* Gunyah memparcel sharing for registered/vmalloc SHM (SPEC §6.9, U52) */
int mitee_shm_rm_register(struct mitee_shm *shm);
void mitee_shm_rm_unregister(struct mitee_shm *shm);
void mitee_shm_rm_notify_free(struct mitee_shm *shm, struct mitee_ctx *ctx);
void mitee_shm_rm_cleanup(void);

/* Deferred pool (cmd10) / memlog (cmd11) init after the VM becomes ready (U53) */
void mitee_late_init(struct mitee_dev *dev);
struct mitee_shm *mitee_shm_get_from_id(struct mitee_ctx *ctx, int id);
int mitee_supp_thrd_req(struct mitee_ctx *ctx, u32 cmd, u32 num_params,
			struct mitee_msg_param *params);
void mitee_supp_release(struct mitee_dev *dev);
int mitee_supp_recv(struct mitee_ctx *ctx, u64 ubuf, u64 buf_len);
int mitee_supp_send(struct mitee_ctx *ctx, u64 ubuf, u64 buf_len);
void mitee_shm_release_ctx(struct mitee_ctx *ctx);

/* ipc */
int mitee_ipc_init(struct mitee_dev *dev);
void mitee_ipc_exit(void);
bool mitee_ipc_ready(void);
bool mitee_ipc_present(void);
int mitee_ipc_get_peer_vmids(u16 *host, u16 *peer);
int mitee_ipc_round_trip(u64 args[5]);
int mitee_ipc_smc_connect(u32 a, u32 b);
int mitee_ipc_smc_signal(u32 a, u32 b, u32 arg);
int mitee_ipc_smc_data(u32 a, u32 b, const void *data, u32 len);

/* tui (optional device nodes) */
int mitee_tui_init(void);
void mitee_tui_exit(void);
bool mitee_tui_respond(u32 id, const void *buf, size_t len);

/* memlog (/proc/mitee_log, /proc/mitee_log_key) */
int mitee_memlog_init(void);
void mitee_memlog_exit(void);
int mitee_memlog_set_region(phys_addr_t pa, size_t size);
bool mitee_memlog_ready(void);
void mitee_memlog_note_activity(void);

/* exported SMC notify API (SPEC §1.3) */
int mitee_smc_notify_connect(u32 arg0, u32 arg1);
int mitee_smc_notify_signal(u32 arg0, u32 arg1, u32 arg2);
int mitee_smc_notify_data(u32 arg0, u32 arg1, const void *data, u32 len);

#endif /* MITEE_H */
