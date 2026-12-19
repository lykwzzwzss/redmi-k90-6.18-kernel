/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * MiPPS PD protocol public kernel API.
 *
 * Clean rewrite of qcom_adsp_pd_protocol.ko's protocol_class_pd_* ops and of
 * mca_pd_auth.ko's sysfs backend.  All property IDs, payload sizes, encodings
 * and the sysfs ABI are taken from the decompiled annibale/SM8750 modules;
 * see mipps/SPEC.md for the evidence trail and the UNVERIFIED items.
 */
#ifndef _MIPPS_PD_H
#define _MIPPS_PD_H

#include <linux/types.h>

/* One 12-byte PDO entry as returned by property 0x21014. */
struct mipps_pdo {
	u32 min_volt_mv;
	u32 max_volt_mv;
	u32 max_current_ma;
};

/*
 * Layout of the data buffer filled by mipps_pd_get_vdm_cmd() (0x50 bytes).
 * Offsets are the ones used by adsp_pd_protocol_get_vdm_cmd() and read by
 * mca_pd_auth's request_vdm_cmd show().  Only fields 1/2/3/5 are ever filled.
 */
struct mipps_vdm_data {
	u32 cmd1_data;	/* 0x00: state 1, low 32 bits read from 0x21003 */
	u32 cmd3_data;	/* 0x04: state 3, read from 0x21005 */
	u32 cmd2_data;	/* 0x08: state 2, read from 0x21004 */
	u32 cmd8_data;	/* 0x0c: never filled; printed by state 8 show */
	u8  reserved[0x20];
	u64 words[4];	/* 0x30: state 5, low 32 bits of each 64-bit slot */
};

/* Safety switches (module parameters, see mipps_pd.c). */
bool mipps_pd_read_only_mode(void);
bool mipps_pd_charge_pump_enabled(void);
int mipps_pd_max_ibat_ma(void);
bool mipps_pd_is_ready(void);

int mipps_pd_get_verify_process(u32 *val);
int mipps_pd_set_verify_process(u32 val);
int mipps_pd_get_pd_verifed(u32 *val);
int mipps_pd_set_pd_verifed(u32 val);
int mipps_pd_get_pd_active(u32 *val);
int mipps_pd_set_pd_active(u32 val);
int mipps_pd_get_pd_type(u32 *val);
int mipps_pd_get_typec_mode(u32 *val);
int mipps_pd_get_typec_cc_orientation(u32 *val);
int mipps_pd_get_adapter_id(u32 *val);
int mipps_pd_get_usb_vendor_id(u32 *val);
int mipps_pd_get_product_vdo(u32 *val);
int mipps_pd_get_adapter_svid(u32 *val);
int mipps_pd_get_has_dp(u8 *val);
int mipps_pd_get_cid_status(u8 *val);
int mipps_pd_get_otg_plugin_status(u8 *val);
int mipps_pd_get_cc_toggle(u8 *val);
int mipps_pd_set_cc_toggle(u8 val);
int mipps_pd_get_snk_src_mode(u32 *val);
int mipps_pd_get_cc_status(u8 *val);
int mipps_pd_get_cc_short_vbus(u32 *val);
int mipps_pd_get_pps_ptf(u32 *val);
int mipps_pd_get_suspend_support_status(u8 *val);
int mipps_pd_get_zimi_cypress_flag(u32 *val);
int mipps_pd_get_support_keep_pdo(u32 *val);
int mipps_pd_get_pps_apdo_max(u32 *val);
int mipps_pd_get_pps_max_cur(u32 *val);
int mipps_pd_get_pps_status(u32 *vbus_mv, u32 *ibus_ma);
int mipps_pd_get_pdo_list(struct mipps_pdo *pdos, int count);
int mipps_pd_get_data_role(u8 *val);
int mipps_pd_get_current_state(u32 *val);
int mipps_pd_get_current_state_str(char *buf, size_t size);
int mipps_pd_get_power_role(u8 *val);

int mipps_pd_select_pps_pdo(u32 vbus_mv, u32 ibus_ma);
int mipps_pd_set_fixed_pd_volt(u32 vbus_mv);
int mipps_pd_set_gear_shift(u32 val);
int mipps_pd_put_pps_max_power(u32 val);
int mipps_pd_request_vdm_cmd(u32 cmd, const void *data, u32 len);
int mipps_pd_get_vdm_cmd(u32 *state, struct mipps_vdm_data *data);

#endif /* _MIPPS_PD_H */
