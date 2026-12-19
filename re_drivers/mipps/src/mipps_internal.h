/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * MiPPS PMIC-GLink transport definitions.
 *
 * Wire format verified against mca_adsp_glink.ko (annibale / SM8750, 6.6):
 *   request  = owner(le32) type(le32) opcode(le32) prop_id(le32) seq(le32)
 *              data[256]                                    => 276 bytes
 *   response = owner(le32) type(le32) opcode(le32) prop_id(le32)
 *              retcode(le32) seq(le32) data[256]             => 280 bytes
 *   notify   = owner(le32) type(le32) opcode(le32) event(le32)
 *              payload[256]                                 => 272 bytes
 * All values are native-endian on the AP (LE) and sent as-is, exactly like
 * the original driver (no byte swapping is done by mca_adsp_glink.ko).
 */
#ifndef _MIPPS_INTERNAL_H
#define _MIPPS_INTERNAL_H

#include <linux/device.h>
#include <linux/kobject.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/types.h>

#define MIPPS_GLINK_OWNER_MAIN		0x800a	/* mca_adap_glink (BATTMGR) */
#define MIPPS_GLINK_OWNER_QBG		0x8009	/* mca_adap_qbg_glink, id UNVERIFIED */
#define MIPPS_GLINK_TYPE_REQ_RESP	1
#define MIPPS_GLINK_TYPE_NOTIFY		2
#define MIPPS_GLINK_OPCODE_READ		1
#define MIPPS_GLINK_OPCODE_WRITE	2
#define MIPPS_GLINK_DATA_SIZE		256
/* The original driver only accepts payload lengths < 0x100 (0..255). */
#define MIPPS_GLINK_DATA_MAX		255
#define MIPPS_GLINK_RESP_LEN		0x118	/* 280, checked by original callback */
#define MIPPS_GLINK_TIMEOUT		250	/* jiffies, original literal 250 */
#define MIPPS_GLINK_PROP_NONE		0xffffffffU

struct mipps_glink_req {
	__le32	owner;
	__le32	type;
	__le32	opcode;
	__le32	prop_id;
	__le32	seq;
	u8	data[MIPPS_GLINK_DATA_SIZE];
} __packed;

struct mipps_glink_rsp {
	__le32	owner;
	__le32	type;
	__le32	opcode;
	__le32	prop_id;
	__le32	retcode;
	__le32	seq;
	u8	data[MIPPS_GLINK_DATA_SIZE];
} __packed;

struct mipps_glink_notify {
	__le32	owner;
	__le32	type;
	__le32	opcode;
	__le32	event;
	u8	data[];
} __packed;

/* Callbacks used by mca_adsp_glink's registered ops lists.  Notifications
 * addressed to owner 0x8009 are routed to the QBG ops slot. */
struct mipps_glink_ops {
	void (*down)(void *priv);
	void (*up)(void *priv);
	void (*notify)(u32 event, const void *data, u32 len, void *priv);
};

bool mipps_glink_driver_ready(void);
bool mipps_glink_is_up(void);
int mipps_glink_register_ops(const struct mipps_glink_ops *ops, void *priv);
void mipps_glink_unregister_ops(void *priv);
int mipps_glink_qbg_register_ops(const struct mipps_glink_ops *ops, void *priv);
void mipps_glink_qbg_unregister_ops(void *priv);

int mipps_glink_read_prop(u32 prop, void *data, u32 len);
int mipps_glink_write_prop(u32 prop, const void *data, u32 len);
int mipps_glink_qbg_read_prop(u32 prop, void *data, u32 len);
int mipps_glink_qbg_write_prop(u32 prop, const void *data, u32 len);

/* Defined in mipps_glink.c, registered by mipps_pd.c. */
extern struct platform_driver mipps_glink_driver;

/* Per-port PD protocol state (the original qcom_adsp_pd_protocol private data). */
struct mipps_pd {
	struct device	*dev;
	struct mutex	lock;		/* protects the cached fields below */
	u32		pd_verified;	/* original priv+0x0c */
	u32		pd_active;	/* original priv+0x08 */
	u32		verify_process;	/* original priv+0x40 */
	u32		support_keep_pdo; /* original priv+0x44 */
	bool		glink_up;
	/* /sys/class/xm_power/typec/strategy_pd_auth/ compatibility view */
	struct class	*xm_power_class;
	struct device	*typec_dev;
	struct kobject	strategy_kobj;
	bool		strategy_kobj_added;
};

int mipps_pd_sysfs_init(struct mipps_pd *pd);
void mipps_pd_sysfs_exit(struct mipps_pd *pd);

#endif /* _MIPPS_INTERNAL_H */
