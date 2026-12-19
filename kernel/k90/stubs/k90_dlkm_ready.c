// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>

static int __init k90_dlkm_ready_init(void) { return 0; }
module_init(k90_dlkm_ready_init);
MODULE_DESCRIPTION("K90 vendor_dlkm load-ready marker");
MODULE_LICENSE("GPL");
