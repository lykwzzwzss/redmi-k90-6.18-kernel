// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) 6.18 controlled panic helper for rawdump capture.
 * Loads from vendor_boot and panics after delay_sec seconds so the boot
 * dmesg is persisted by the Qualcomm rawdump machinery.
 */
#include <linux/init.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/panic.h>
#include <linux/workqueue.h>

static unsigned int delay_sec = 20;
module_param(delay_sec, uint, 0444);
MODULE_PARM_DESC(delay_sec, "Seconds to wait before the controlled panic (default 20)");

static struct delayed_work k90_dump_work;

static void k90_dump_work_fn(struct work_struct *work)
{
	pr_err("k90_boot_dumper: triggering controlled panic for rawdump capture\n");
	panic("k90_boot_dumper_capture");
}

static int __init k90_boot_dumper_init(void)
{
	pr_info("k90_boot_dumper: armed for %u s\n", delay_sec);
	INIT_DELAYED_WORK(&k90_dump_work, k90_dump_work_fn);
	schedule_delayed_work(&k90_dump_work, (unsigned long)delay_sec * HZ);
	return 0;
}

static void __exit k90_boot_dumper_exit(void)
{
	cancel_delayed_work_sync(&k90_dump_work);
}

module_init(k90_boot_dumper_init);
module_exit(k90_boot_dumper_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 controlled panic for rawdump capture");
