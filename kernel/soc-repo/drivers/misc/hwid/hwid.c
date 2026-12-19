// SPDX-License-Identifier: GPL-2.0
/*
 * Build-time provider for the K90 hwid ABI so that modules which reference
 * get_hw_*() or product_name_get() can pass modpost. At runtime the symbols
 * are already supplied by the Phase 1 //k90/stubs:hwid module in vendor_boot,
 * so this duplicate hwid.ko is NOT packaged into vendor_dlkm.
 */
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include "hwid.h"

int get_hw_build_adc(void) { return 0; }
int get_hw_country_version(void) { return 0; }
int get_hw_id_value(void) { return 0; }
int get_hw_project_adc(void) { return 0; }
int get_hw_version_build(void) { return 0; }
int get_hw_version_major(void) { return 0; }
int get_hw_version_minor(void) { return 0; }
int get_hw_version_platform(void) { return 0; }

const char *product_name_get(void) { return "annibale"; }

EXPORT_SYMBOL(get_hw_build_adc);
EXPORT_SYMBOL(get_hw_country_version);
EXPORT_SYMBOL(get_hw_id_value);
EXPORT_SYMBOL(get_hw_project_adc);
EXPORT_SYMBOL(get_hw_version_build);
EXPORT_SYMBOL(get_hw_version_major);
EXPORT_SYMBOL(get_hw_version_minor);
EXPORT_SYMBOL(get_hw_version_platform);
EXPORT_SYMBOL(product_name_get);

static int __init hwid_provider_init(void) { return 0; }
static void __exit hwid_provider_exit(void) { }
module_init(hwid_provider_init);
module_exit(hwid_provider_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 hwid ABI build-time provider");
