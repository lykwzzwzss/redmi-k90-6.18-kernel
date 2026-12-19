// SPDX-License-Identifier: GPL-2.0-only
/*
 * Public SMC-notify API exported by the vendor module (SPEC §1.3):
 *   mitee_smc_notify_connect / _signal / _data, GPL-only.
 * The calls are transported as round_trip command 0x0d.
 */
#include "mitee.h"

int mitee_smc_notify_connect(u32 arg0, u32 arg1)
{
	return mitee_ipc_smc_connect(arg0, arg1);
}
EXPORT_SYMBOL_GPL(mitee_smc_notify_connect);

int mitee_smc_notify_signal(u32 arg0, u32 arg1, u32 arg2)
{
	return mitee_ipc_smc_signal(arg0, arg1, arg2);
}
EXPORT_SYMBOL_GPL(mitee_smc_notify_signal);

int mitee_smc_notify_data(u32 arg0, u32 arg1, const void *data, u32 len)
{
	return mitee_ipc_smc_data(arg0, arg1, data, len);
}
EXPORT_SYMBOL_GPL(mitee_smc_notify_data);
