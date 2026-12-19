// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) hwid transition stub.
 *
 * The stock hwid.ko exports these symbols with __ksymtab (non-GPL).
 * Real values come from the device's DT/hwid partition; for the first
 * bring-up phase we return conservative defaults so consumers can probe.
 */
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include "k90_stubs.h"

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

static int __init hwid_stub_init(void) { return 0; }
static void __exit hwid_stub_exit(void) { }
module_init(hwid_stub_init);
module_exit(hwid_stub_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 hwid transition stub");
