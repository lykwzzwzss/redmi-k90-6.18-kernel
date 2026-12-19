// SPDX-License-Identifier: GPL-2.0-only
/*
 * MiTEE memlog: /proc/mitee_log and /proc/mitee_log_key (SPEC §7).
 *
 * Layout (all UNVERIFIED offsets from the reverse-engineered header):
 *   +0x00 key_head, +0x04 key_tail, +0x08 key_cap (power of two)
 *   +0x0c log_head, +0x10 log_tail, +0x14 log_cap
 *   +0x171 key material (0x159 bytes)
 *   +0x3cb key ring, then log ring at +0x3cb+key_cap
 *
 * Differences from the vendor code (documented security fixes):
 *   - malformed ring sizes return EOF instead of BUG();
 *   - no global read_b_buf switch that permanently starves the log ring;
 *   - U47: minidump region registration is intentionally not implemented
 *     (the vendor called msm_minidump_add_region() at probe); no event is
 *     silently claimed as dumped, the feature remains an open item;
 *   - /proc files are removed and the mapping is released on unload.
 */
#include "mitee.h"
#include <linux/proc_fs.h>
#include <linux/poll.h>
#include <linux/io.h>
#include <linux/string.h>
#include <linux/kernel.h>

#define MEMLOG_DATA_OFF		0x3cb
#define MEMLOG_KEY_OFF		0x171
#define MEMLOG_KEY_LEN		0x159

struct mitee_memlog_hdr {
	u32 key_head;
	u32 key_tail;
	u32 key_cap;
	u32 log_head;
	u32 log_tail;
	u32 log_cap;
};

struct mitee_memlog {
	void *base;
	size_t size;
	phys_addr_t pa;
	bool mapped;
	bool initialized;
	u32 shadow;
	u32 count;
	u32 log_rd;
	u32 key_rd;
	wait_queue_head_t wq;
	struct proc_dir_entry *log;
	struct proc_dir_entry *key;
};

static struct mitee_memlog g_memlog;

static void memlog_load_hdr(struct mitee_memlog_hdr *h)
{
	memcpy(h, g_memlog.base, sizeof(*h));
}

static bool memlog_hdr_ok(const struct mitee_memlog_hdr *h)
{
	u64 need;

	if (!h->key_cap || !h->log_cap)
		return false;
	if (!is_power_of_2(h->key_cap) || !is_power_of_2(h->log_cap))
		return false;
	need = (u64)MEMLOG_DATA_OFF + h->key_cap + h->log_cap;
	return need <= g_memlog.size;
}

static u8 memlog_byte(u32 off)
{
	u8 v;

	memcpy(&v, (u8 *)g_memlog.base + off, 1);
	return v;
}

static ssize_t memlog_ring_read(bool key_ring, char __user *buf, size_t count)
{
	struct mitee_memlog_hdr h;
	u32 rd, head, tail, cap, data_off;
	u32 avail, n, i;
	u8 *out;
	int rc;

	mitee_late_init(NULL);
	if (!READ_ONCE(g_memlog.mapped))
		return 0;
	smp_rmb();
	if (!g_memlog.base || !count)
		return 0;
	memlog_load_hdr(&h);
	if (!memlog_hdr_ok(&h))
		return 0;
	if (key_ring) {
		rd = g_memlog.key_rd;
		head = h.key_head;
		tail = h.key_tail;
		cap = h.key_cap;
		data_off = MEMLOG_DATA_OFF;
	} else {
		rd = g_memlog.log_rd;
		head = h.log_head;
		tail = h.log_tail;
		cap = h.log_cap;
		data_off = MEMLOG_DATA_OFF + h.key_cap;
	}
	(void)head;
	/* Cast a wrapped or overrun producer index back into range. */
	if (tail - rd > cap)
		rd = tail - cap;
	if (tail < rd)
		rd = tail;
	if (rd == tail) {
		if (key_ring)
			g_memlog.key_rd = rd;
		else
			g_memlog.log_rd = rd;
		return 0;
	}
	avail = tail - rd;
	n = min_t(size_t, count, avail);
	if (n > SZ_1M)
		n = SZ_1M;
	out = kmalloc(n, GFP_KERNEL);
	if (!out)
		return -ENOMEM;
	for (i = 0; i < n; i++)
		out[i] = memlog_byte(data_off + ((rd + i) & (cap - 1)));
	rc = copy_to_user(buf, out, n);
	kfree(out);
	if (rc)
		return -EFAULT;
	if (key_ring)
		g_memlog.key_rd = rd + n;
	else
		g_memlog.log_rd = rd + n;
	return n;
}

static ssize_t memlog_read(struct file *file, char __user *buf, size_t count,
			   loff_t *ppos)
{
	return memlog_ring_read(false, buf, count);
}

static ssize_t memlog_key_read(struct file *file, char __user *buf,
			       size_t count, loff_t *ppos)
{
	u8 *tmp;
	size_t n;
	int rc;

	mitee_late_init(NULL);
	if (!READ_ONCE(g_memlog.mapped))
		return 0;
	smp_rmb();
	if (!g_memlog.base)
		return 0;
	if (g_memlog.size < MEMLOG_KEY_OFF + MEMLOG_KEY_LEN)
		return 0;
	n = min_t(size_t, count, MEMLOG_KEY_LEN);
	if (!n)
		return 0;
	tmp = kmalloc(MEMLOG_KEY_LEN, GFP_KERNEL);
	if (!tmp)
		return -ENOMEM;
	memcpy(tmp, (u8 *)g_memlog.base + MEMLOG_KEY_OFF, MEMLOG_KEY_LEN);
	rc = copy_to_user(buf, tmp, n);
	kfree(tmp);
	if (rc)
		return -EFAULT;
	return n;
}

static int memlog_open(struct inode *inode, struct file *file)
{
	int rc = nonseekable_open(inode, file);

	if (!rc)
		g_memlog.shadow = READ_ONCE(g_memlog.count);
	return rc;
}

static int memlog_key_open(struct inode *inode, struct file *file)
{
	return nonseekable_open(inode, file);
}

static int memlog_release(struct inode *inode, struct file *file)
{
	return 0;
}

static __poll_t memlog_poll(struct file *file, struct poll_table_struct *wait)
{
	struct mitee_memlog_hdr h;

	mitee_late_init(NULL);
	if (!READ_ONCE(g_memlog.mapped))
		return 0;
	smp_rmb();
	if (!g_memlog.base)
		return 0;
	memlog_load_hdr(&h);
	if (memlog_hdr_ok(&h)) {
		if (g_memlog.log_rd != h.log_tail)
			return EPOLLIN | EPOLLRDNORM;
	}
	poll_wait(file, &g_memlog.wq, wait);
	if (g_memlog.shadow != READ_ONCE(g_memlog.count))
		return EPOLLIN | EPOLLRDNORM;
	return 0;
}

static __poll_t memlog_key_poll(struct file *file, struct poll_table_struct *wait)
{
	/* The vendor key proc never reports readiness. */
	return 0;
}

static const struct proc_ops memlog_proc_ops = {
	.proc_open = memlog_open,
	.proc_read = memlog_read,
	.proc_poll = memlog_poll,
	.proc_release = memlog_release,
};

static const struct proc_ops memlog_key_proc_ops = {
	.proc_open = memlog_key_open,
	.proc_read = memlog_key_read,
	.proc_poll = memlog_key_poll,
	.proc_release = memlog_release,
};

void mitee_memlog_note_activity(void)
{
	if (!g_memlog.initialized)
		return;
	WRITE_ONCE(g_memlog.count, READ_ONCE(g_memlog.count) + 1);
	wake_up_interruptible(&g_memlog.wq);
}

int mitee_memlog_set_region(phys_addr_t pa, size_t size)
{
	phys_addr_t start;
	size_t len;
	void *va;

	if (g_memlog.mapped)
		return 0;
	if (!size)
		return -EINVAL;
	start = PAGE_ALIGN(pa);
	len = round_down(pa + size, PAGE_SIZE);
	if (len <= start)
		return -EINVAL;
	len -= start;
	va = memremap(start, len, MEMREMAP_WB);
	if (!va) {
		pr_err("mitee_dlkm: miteelog ioremap failed");
		return -ENOMEM;
	}
	g_memlog.base = va;
	g_memlog.size = len;
	g_memlog.pa = start;
	smp_wmb();
	WRITE_ONCE(g_memlog.mapped, true);
	pr_info("mitee_dlkm: miteelog paddr=%pa, size=%zu", &start, len);
	return 0;
}

bool mitee_memlog_ready(void)
{
	return READ_ONCE(g_memlog.initialized) && READ_ONCE(g_memlog.mapped);
}

int mitee_memlog_init(void)
{
	if (g_memlog.initialized)
		return 0;
	memset(&g_memlog, 0, sizeof(g_memlog));
	init_waitqueue_head(&g_memlog.wq);
	g_memlog.initialized = true;
	g_memlog.log = proc_create("mitee_log", 0444, NULL, &memlog_proc_ops);
	if (!g_memlog.log) {
		pr_err("mitee_dlkm: mitee_log proc_create failed!");
		g_memlog.initialized = false;
		return -ENOMEM;
	}
	g_memlog.key = proc_create("mitee_log_key", 0444, NULL,
				   &memlog_key_proc_ops);
	if (!g_memlog.key) {
		pr_err("mitee_dlkm: mitee_log proc_key_create failed!");
		proc_remove(g_memlog.log);
		g_memlog.log = NULL;
		g_memlog.initialized = false;
		return -ENOMEM;
	}
	return 0;
}

void mitee_memlog_exit(void)
{
	if (!g_memlog.initialized)
		return;
	proc_remove(g_memlog.log);
	proc_remove(g_memlog.key);
	g_memlog.log = NULL;
	g_memlog.key = NULL;
	if (g_memlog.base) {
		memunmap(g_memlog.base);
		g_memlog.base = NULL;
	}
	g_memlog.mapped = false;
	g_memlog.initialized = false;
}
