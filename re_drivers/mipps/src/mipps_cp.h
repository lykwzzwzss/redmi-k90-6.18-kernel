/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * MiPPS charge-pump kernel API (SC8561/SC8581/SC8585 and SY6541).
 *
 * Clean replacement for the platform_class_cp_ops hand-off that the
 * original sc8581_sy6541.ko made to the out-of-tree mca_platform_cp_class
 * module.  Only one CP chip is supported at a time (the original driver
 * already shared unsafe module-wide globals between instances).
 *
 * Event codes are the values found in the original interrupt handler; the
 * exact mca_event mapping could not be verified (see mipps/SPEC.md).
 */
#ifndef _MIPPS_CP_H
#define _MIPPS_CP_H

#include <linux/types.h>
#include <linux/notifier.h>

enum mipps_cp_event {
	MIPPS_CP_EVT_USB_PRESENT = 0x15,
	MIPPS_CP_EVT_USB_ABSENT = 0x16,
	MIPPS_CP_EVT_VUSB_OVP = 0x17,
	MIPPS_CP_EVT_VBAT_OVP = 0x18,
	MIPPS_CP_EVT_VBUS_OVP = 0x19,
	MIPPS_CP_EVT_VWPC_OVP = 0x1a,
	MIPPS_CP_EVT_PMID2_OVP = 0x1b,
	MIPPS_CP_EVT_PMID2_UVP = 0x1c,
	MIPPS_CP_EVT_IBAT_OCP = 0x1d,
	MIPPS_CP_EVT_IBUS_OCP = 0x1e,
	MIPPS_CP_EVT_IBUS_UCP = 0x1f,
	MIPPS_CP_EVT_CBOOT = 0x20,
	MIPPS_CP_EVT_VOUT_UVLO = 0x21,
	MIPPS_CP_EVT_POR = 0x22,
	MIPPS_CP_EVT_TSHUT = 0x24,
};

/* Safety switches (module parameters, 0444: reload to change). */
bool mipps_cp_read_only_mode(void);
bool mipps_cp_charge_pump_enabled(void);
int mipps_cp_max_ibat_ma(void);
bool mipps_cp_is_ready(void);

/* Optional event consumer replacing mca_event_block_notify(3, ...). */
int mipps_cp_register_notifier(struct notifier_block *nb);
int mipps_cp_unregister_notifier(struct notifier_block *nb);

int mipps_cp_enable_charge(bool enable);
int mipps_cp_get_charge_enable(bool *enabled);
int mipps_cp_set_mode(u32 mode);
int mipps_cp_get_mode(u32 *mode);
int mipps_cp_set_fsw(u32 fsw);
int mipps_cp_get_fsw(u32 *fsw);
int mipps_cp_get_fsw_step(u32 *step);
int mipps_cp_set_default_fsw(void);
int mipps_cp_enable_adc(bool enable);
int mipps_cp_get_adc(u32 channel, u32 *val);
int mipps_cp_get_vbus(u32 *val);
int mipps_cp_get_ibus(u32 *val);
int mipps_cp_get_vusb(u32 *val);
int mipps_cp_get_vbatt(u32 *val);
int mipps_cp_get_ibatt(u32 *val);
int mipps_cp_get_batt_temp(u32 *val);
int mipps_cp_get_tdie(u32 *val);
int mipps_cp_get_present(u8 *present);
int mipps_cp_get_battery_present(u8 *present);
int mipps_cp_get_chip_vendor(u32 *vendor);
int mipps_cp_get_bypass_support(u8 *support);
int mipps_cp_enable_qb(bool enable);
int mipps_cp_enable_ovpgate(bool enable);
int mipps_cp_get_ovpgate_status(bool *enabled);
int mipps_cp_enable_wpcgate(bool enable);
int mipps_cp_set_acdrv_manual(bool enable);
int mipps_cp_enable_busucp(bool enable);
int mipps_cp_set_pmid2outuvp_th(u32 mv);
int mipps_cp_set_rcp(bool enable);
int mipps_cp_set_revchg(bool enable);
int mipps_cp_set_adjustable_timeout(u32 val);
int mipps_cp_get_int_stat(u32 index, u8 *val);
int mipps_cp_get_errorhl_stat(u8 *val);
int mipps_cp_reprogram_protections(void);
int mipps_cp_dump_registers(void);
/* Explicit emergency shutdown: allowed even in read_only_mode=1; clears
 * outputs/ADC, requests NLPM on demand and latches the fault state. */
int mipps_cp_force_safe_off(void);

#endif /* _MIPPS_CP_H */
