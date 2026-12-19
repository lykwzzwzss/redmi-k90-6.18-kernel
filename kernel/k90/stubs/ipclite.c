// SPDX-License-Identifier: GPL-2.0
/*
 * REDMI K90 (annibale) ipclite transition stub.
 *
 * ipclite.ko has no BTF.  Prototypes below are recovered from the stock
 * disassembly where it is unambiguous (e.g. atomic_init writes w1 to
 * [x0]); the remaining argument lists are conservative ABI-compatible
 * placeholders.  All 18 symbols are exported non-GPL as in stock.
 */
#include <linux/export.h>
#include <linux/init.h>
#include <linux/module.h>
#include "k90_stubs.h"
#include <linux/types.h>

void *get_global_partition_info(void) { return NULL; }

void ipclite_atomic_init_i32(int *addr, int value)
{
	if (addr)
		*addr = value;
}

void ipclite_atomic_init_u32(u32 *addr, u32 value)
{
	if (addr)
		*addr = value;
}

int ipclite_global_atomic_dec(void *addr) { return 0; }
int ipclite_global_atomic_inc(void *addr) { return 0; }
int ipclite_global_atomic_load_i32(void *addr) { return 0; }
u32 ipclite_global_atomic_load_u32(void *addr) { return 0; }
int ipclite_global_atomic_store_i32(void *addr, int value) { return 0; }
int ipclite_global_atomic_store_u32(void *addr, u32 value) { return 0; }
int ipclite_global_test_and_clear_bit(unsigned int bit, unsigned long *addr)
{
	return 0;
}
int ipclite_global_test_and_set_bit(unsigned int bit, unsigned long *addr)
{
	return 0;
}
int ipclite_hw_mutex_acquire(unsigned int id) { return 0; }
int ipclite_hw_mutex_release(unsigned int id) { return 0; }
int ipclite_msg_send(void *msg, unsigned int len) { return 0; }
int ipclite_recover(void) { return 0; }
int ipclite_register_client(void *client) { return 0; }
int ipclite_register_test_client(void *client) { return 0; }
int ipclite_test_msg_send(void *msg, unsigned int len) { return 0; }

EXPORT_SYMBOL(get_global_partition_info);
EXPORT_SYMBOL(ipclite_atomic_init_i32);
EXPORT_SYMBOL(ipclite_atomic_init_u32);
EXPORT_SYMBOL(ipclite_global_atomic_dec);
EXPORT_SYMBOL(ipclite_global_atomic_inc);
EXPORT_SYMBOL(ipclite_global_atomic_load_i32);
EXPORT_SYMBOL(ipclite_global_atomic_load_u32);
EXPORT_SYMBOL(ipclite_global_atomic_store_i32);
EXPORT_SYMBOL(ipclite_global_atomic_store_u32);
EXPORT_SYMBOL(ipclite_global_test_and_clear_bit);
EXPORT_SYMBOL(ipclite_global_test_and_set_bit);
EXPORT_SYMBOL(ipclite_hw_mutex_acquire);
EXPORT_SYMBOL(ipclite_hw_mutex_release);
EXPORT_SYMBOL(ipclite_msg_send);
EXPORT_SYMBOL(ipclite_recover);
EXPORT_SYMBOL(ipclite_register_client);
EXPORT_SYMBOL(ipclite_register_test_client);
EXPORT_SYMBOL(ipclite_test_msg_send);

static int __init ipclite_stub_init(void) { return 0; }
static void __exit ipclite_stub_exit(void) { }
module_init(ipclite_stub_init);
module_exit(ipclite_stub_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("K90 ipclite transition stub");
