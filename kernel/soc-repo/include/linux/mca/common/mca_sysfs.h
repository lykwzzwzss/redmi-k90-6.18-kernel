/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Minimal build-time compatibility for the Xiaomi MCA sysfs helper.
 * The real MCA stack is proprietary and not part of this tree; USB
 * enumeration does not need these debug attributes.  Only the API used by
 * dwc3-msm is provided here.
 */
#ifndef _LINUX_MCA_SYSFS_H
#define _LINUX_MCA_SYSFS_H

#include <linux/device.h>
#include <linux/string.h>
#include <linux/types.h>

enum {
	SYSFS_DEV_0,
	SYSFS_DEV_1,
	SYSFS_DEV_2,
	SYSFS_DEV_3,
};

struct mca_sysfs_attr_info {
	struct device_attribute attr;
	int sysfs_attr_name;
};

#define mca_sysfs_attr_ro(prefix, _mode, _attr_name, _field)		\
	{								\
		.attr = {						\
			.attr = { .name = #_field, .mode = (_mode) },	\
			.show = prefix##_show,				\
			.store = NULL,					\
		},							\
		.sysfs_attr_name = (_attr_name),			\
	}

#define mca_sysfs_attr_rw(prefix, _mode, _attr_name, _field)		\
	{								\
		.attr = {						\
			.attr = { .name = #_field, .mode = (_mode) },	\
			.show = prefix##_show,				\
			.store = prefix##_store,			\
		},							\
		.sysfs_attr_name = (_attr_name),			\
	}

static inline struct mca_sysfs_attr_info *
mca_sysfs_lookup_attr(const char *name, struct mca_sysfs_attr_info *tbl,
		      size_t size)
{
	size_t i;

	for (i = 0; i < size; i++) {
		if (tbl[i].attr.attr.name && !strcmp(tbl[i].attr.attr.name, name))
			return &tbl[i];
	}
	return NULL;
}

static inline int
mca_sysfs_create_files(int dev, struct mca_sysfs_attr_info *tbl, size_t size)
{
	return 0;
}

#endif /* _LINUX_MCA_SYSFS_H */
