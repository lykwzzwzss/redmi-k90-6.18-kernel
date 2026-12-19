// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) read-only kernel log exporter.
 *
 * Exposes the printk ring buffer through /proc/k90_kmsg (mode 0444).  The
 * file is world-readable so an unprivileged adb shell can read the kernel log
 * without changing dmesg_restrict or using a capture/panic workflow.
 *
 * Primary implementation uses the exported kmsg_dump API.  The GKI 6.18
 * Module.symvers exports kmsg_dump_rewind, kmsg_dump_get_line, kmsg_dump_get_buffer
 * and seq_file/procfs helpers, so no console hook or private ring is needed.
 */
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kmsg_dump.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/slab.h>

/*
 * A printk record is at most 1024 bytes of text (PRINTKRB_RECORD_MAX), but it
 * can contain several lines and every line gets its own prefix when dumped.
 * 64 KiB keeps the formatted record complete even in the worst case.
 */
#define K90_KMSG_LINE_SIZE	(64 * 1024)

struct k90_kmsg_state {
	struct kmsg_dump_iter iter;
	char *line;
	size_t line_len;
	loff_t loaded_pos;
	bool valid;
};

static bool k90_kmsg_fill(struct k90_kmsg_state *st, loff_t pos)
{
	size_t len = 0;
	bool ok;

	ok = kmsg_dump_get_line(&st->iter, false, st->line,
				K90_KMSG_LINE_SIZE, &len);
	st->loaded_pos = pos;
	st->line_len = ok ? len : 0;
	st->valid = ok;
	return ok;
}

static bool k90_kmsg_seek(struct k90_kmsg_state *st, loff_t pos)
{
	loff_t i;

	kmsg_dump_rewind(&st->iter);
	st->loaded_pos = -1;
	st->valid = false;

	for (i = 0; i < pos; i++) {
		if (!kmsg_dump_get_line(&st->iter, false, st->line,
					K90_KMSG_LINE_SIZE, NULL))
			return false;
	}

	return k90_kmsg_fill(st, pos);
}

static void *k90_kmsg_start(struct seq_file *m, loff_t *pos)
{
	struct k90_kmsg_state *st = m->private;

	if (*pos == 0) {
		kmsg_dump_rewind(&st->iter);
		st->loaded_pos = -1;
		st->valid = false;
		return k90_kmsg_fill(st, 0) ? st : NULL;
	}

	if (st->loaded_pos == *pos)
		return st->valid ? st : NULL;

	return k90_kmsg_seek(st, *pos) ? st : NULL;
}

static void *k90_kmsg_next(struct seq_file *m, void *v, loff_t *pos)
{
	struct k90_kmsg_state *st = m->private;

	(void)v;
	(*pos)++;
	return k90_kmsg_fill(st, *pos) ? st : NULL;
}

static void k90_kmsg_stop(struct seq_file *m, void *v)
{
	(void)m;
	(void)v;
}

static int k90_kmsg_show(struct seq_file *m, void *v)
{
	struct k90_kmsg_state *st = m->private;

	(void)v;
	/*
	 * Ignore seq_write()'s overflow return: seq_file grows its buffer and
	 * retries the show callback, and start()/next() keep the same record
	 * loaded for *pos.  Returning an error here would abort the read.
	 */
	(void)seq_write(m, st->line, st->line_len);
	return 0;
}

static const struct seq_operations k90_kmsg_seq_ops = {
	.start	= k90_kmsg_start,
	.next	= k90_kmsg_next,
	.stop	= k90_kmsg_stop,
	.show	= k90_kmsg_show,
};

static int k90_kmsg_open(struct inode *inode, struct file *file)
{
	struct k90_kmsg_state *st;
	struct seq_file *m;
	int ret;

	ret = seq_open(file, &k90_kmsg_seq_ops);
	if (ret)
		return ret;

	m = file->private_data;
	st = kzalloc(sizeof(*st), GFP_KERNEL_ACCOUNT);
	if (!st) {
		seq_release(inode, file);
		return -ENOMEM;
	}

	st->line = kvmalloc(K90_KMSG_LINE_SIZE, GFP_KERNEL_ACCOUNT);
	if (!st->line) {
		kfree(st);
		seq_release(inode, file);
		return -ENOMEM;
	}

	st->loaded_pos = -1;
	m->private = st;
	return 0;
}

static int k90_kmsg_release(struct inode *inode, struct file *file)
{
	struct seq_file *m = file->private_data;
	struct k90_kmsg_state *st = m->private;

	if (st) {
		kvfree(st->line);
		kfree(st);
		m->private = NULL;
	}

	return seq_release(inode, file);
}

static const struct proc_ops k90_kmsg_proc_ops = {
	.proc_open	= k90_kmsg_open,
	.proc_read	= seq_read,
	.proc_lseek	= seq_lseek,
	.proc_release	= k90_kmsg_release,
};

static struct proc_dir_entry *k90_kmsg_pde;

static int __init k90_kmsg_ro_init(void)
{
	k90_kmsg_pde = proc_create("k90_kmsg", 0444, NULL,
				  &k90_kmsg_proc_ops);
	if (!k90_kmsg_pde)
		return -ENOMEM;

	pr_info("k90_kmsg_ro: /proc/k90_kmsg ready (mode 0444)\n");
	return 0;
}

static void __exit k90_kmsg_ro_exit(void)
{
	proc_remove(k90_kmsg_pde);
	k90_kmsg_pde = NULL;
	pr_info("k90_kmsg_ro: /proc/k90_kmsg removed\n");
}

module_init(k90_kmsg_ro_init);
module_exit(k90_kmsg_ro_exit);

MODULE_DESCRIPTION("Read-only /proc/k90_kmsg kernel log exporter");
MODULE_LICENSE("GPL");
