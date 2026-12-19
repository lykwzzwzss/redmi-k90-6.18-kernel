// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) miev transition stub.
 *
 * Exact prototypes come from include/miev/mievent.h in the 6.11
 * byron-w vendor tree.  We cannot forward events, so allocation returns
 * NULL and writers report -ENODEV; callers already have fallback paths.
 */
#include <linux/errno.h>
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include "k90_stubs.h"

struct misight_mievent;

struct misight_mievent *cdev_tevent_alloc(unsigned int eventid)
{
	return NULL;
}

int cdev_tevent_add_int(struct misight_mievent *event, const char *key,
			long value)
{
	return -ENODEV;
}

int cdev_tevent_add_str(struct misight_mievent *event, const char *key,
			const char *value)
{
	return -ENODEV;
}

int cdev_tevent_write(struct misight_mievent *event)
{
	return -ENODEV;
}

void cdev_tevent_destroy(struct misight_mievent *event)
{
}

EXPORT_SYMBOL_GPL(cdev_tevent_add_int);
EXPORT_SYMBOL_GPL(cdev_tevent_add_str);
EXPORT_SYMBOL_GPL(cdev_tevent_alloc);
EXPORT_SYMBOL_GPL(cdev_tevent_destroy);
EXPORT_SYMBOL_GPL(cdev_tevent_write);

static int __init miev_stub_init(void) { return 0; }
static void __exit miev_stub_exit(void) { }
module_init(miev_stub_init);
module_exit(miev_stub_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 miev transition stub");
