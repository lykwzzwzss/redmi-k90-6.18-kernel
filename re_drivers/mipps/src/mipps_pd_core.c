// SPDX-License-Identifier: GPL-2.0-only
/*
 * MiPPS PD protocol core.
 *
 * Rewrite of qcom_adsp_pd_protocol.ko (property table, VDM command path,
 * cached verify state) together with the sysfs backend of mca_pd_auth.ko.
 * The MCA framework layers (protocol_class_pd_* dispatch, mca_event_block_*
 * notifications, mca_charge_mievent_report, platform_class_buckchg_ops_*)
 * are not part of the five modules reviewed and are not reimplemented here;
 * their observable effects on these attributes are reproduced directly in
 * mipps_pd_sysfs.c.  See mipps/SPEC.md for the full evidence and the list of
 * UNVERIFIED assumptions.
 *
 * Safety model (module parameters, fixed at load time):
 *   read_only_mode=1     : no port/power/charge-pump changing property write
 *   enable_charge_pump=0 : PPS/fixed-voltage/gear-shift writes are refused
 *   max_ibat_ma=2000     : PPS current requests are clamped to this value
 * Authentication/VDM handshake writes (request_vdm_cmd, verify_process,
 * pd_verified, data_role) stay available in read_only_mode so that the
 * "handshake only" bring-up stage works without enabling any power path.
 */
#include <linux/build_bug.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/rwsem.h>
#include <linux/string.h>
#include <linux/types.h>

#include "mipps_internal.h"
#include "mipps_pd.h"

static_assert(sizeof(struct mipps_pdo) == 12);
static_assert(sizeof(struct mipps_vdm_data) == 0x50);

static bool read_only_mode = true;
module_param(read_only_mode, bool, 0444);
MODULE_PARM_DESC(read_only_mode,
	"Refuse port/power changing writes except VDM/auth handshake (default 1)");

static bool enable_charge_pump;
module_param(enable_charge_pump, bool, 0444);
MODULE_PARM_DESC(enable_charge_pump,
	"Allow PPS/fixed-voltage/gear-shift requests; requires read_only_mode=0 (default 0)");

static int max_ibat_ma = 2000;
module_param(max_ibat_ma, int, 0444);
MODULE_PARM_DESC(max_ibat_ma,
	"Software upper bound for PPS current requests in mA (default 2000)");

static struct mipps_pd *mipps_pd_dev;
static DECLARE_RWSEM(mipps_pd_life_lock);

/* Look up the current PD instance while holding the lifecycle read lock.
 * The returned reference is valid until mipps_pd_put() is called. */
static struct mipps_pd *mipps_pd_get(void)
{
	struct mipps_pd *pd;

	down_read(&mipps_pd_life_lock);
	pd = READ_ONCE(mipps_pd_dev);
	if (!pd)
		up_read(&mipps_pd_life_lock);
	return pd;
}

static void mipps_pd_put(void)
{
	up_read(&mipps_pd_life_lock);
}

/* glink-only getters still require a probed PD instance, but do not need
 * the pd pointer after the read lock is taken. */
static int mipps_pd_read_prop_locked(u32 prop, void *data, size_t len)
{
	int ret;

	down_read(&mipps_pd_life_lock);
	if (!READ_ONCE(mipps_pd_dev))
		ret = -ENODEV;
	else
		ret = mipps_glink_read_prop(prop, data, len);
	up_read(&mipps_pd_life_lock);
	return ret;
}

/* Property IDs and lengths, verified from qcom_adsp_pd_protocol.ko. */
#define MIPPS_PD_PROP_TYPE		0x2000c
#define MIPPS_PD_PROP_VERIFY_PROCESS	0x21002
#define MIPPS_PD_PROP_VDM_CMD1		0x21003
#define MIPPS_PD_PROP_VDM_CMD2		0x21004
#define MIPPS_PD_PROP_VDM_CMD3		0x21005
#define MIPPS_PD_PROP_VDM_CMD4		0x21006
#define MIPPS_PD_PROP_VDM_CMD5		0x21007
#define MIPPS_PD_PROP_VDM_CMD6		0x21008
#define MIPPS_PD_PROP_VDM_CMD7		0x21009
#define MIPPS_PD_PROP_VDM_CMD8		0x2100a
#define MIPPS_PD_PROP_CMD254		0x2100b
#define MIPPS_PD_PROP_CMD255		0x2100c
#define MIPPS_PD_PROP_CMD200		0x2100d
#define MIPPS_PD_PROP_CURRENT_STATE	0x2100e
#define MIPPS_PD_PROP_ADAPTER_ID	0x2100f
#define MIPPS_PD_PROP_USB_VID		0x21010
#define MIPPS_PD_PROP_PRODUCT_VDO	0x21011
#define MIPPS_PD_PROP_ADAPTER_SVID	0x21012
#define MIPPS_PD_PROP_SET_VERIFIED	0x21013
#define MIPPS_PD_PROP_GET_PDOS		0x21014
#define MIPPS_PD_PROP_VDM_STATE	0x21015
#define MIPPS_PD_PROP_PPS_MAX_CUR	0x21016
#define MIPPS_PD_PROP_PPS_APDO_MAX	0x21017
#define MIPPS_PD_PROP_TYPEC_MODE	0x21018
#define MIPPS_PD_PROP_CC_ORIENT	0x21019
#define MIPPS_PD_PROP_SELECT_PPS	0x2101a
#define MIPPS_PD_PROP_FIXED_VOLT	0x2101b
#define MIPPS_PD_PROP_PPS_STATUS	0x2101c
#define MIPPS_PD_PROP_PPS_MAX_POWER	0x2101e
#define MIPPS_PD_PROP_HAS_DP		0x21021
#define MIPPS_PD_PROP_CID_STATUS	0x21022
#define MIPPS_PD_PROP_OTG_PLUGIN	0x21023
#define MIPPS_PD_PROP_CC_TOGGLE	0x21024
#define MIPPS_PD_PROP_SNK_SRC_MODE	0x21025
#define MIPPS_PD_PROP_CC_STATUS	0x21026
#define MIPPS_PD_PROP_CC_SHORT_VBUS	0x21027
#define MIPPS_PD_PROP_PPS_PTF	0x21028
#define MIPPS_PD_PROP_SUSPEND_STATUS	0x21029
#define MIPPS_PD_PROP_ZIMI_CYPRESS	0x2102a
#define MIPPS_PD_PROP_GEAR_SHIFT	0x2102b

bool mipps_pd_read_only_mode(void)
{
	return READ_ONCE(read_only_mode);
}
EXPORT_SYMBOL_GPL(mipps_pd_read_only_mode);

bool mipps_pd_charge_pump_enabled(void)
{
	return READ_ONCE(enable_charge_pump);
}
EXPORT_SYMBOL_GPL(mipps_pd_charge_pump_enabled);

int mipps_pd_max_ibat_ma(void)
{
	return READ_ONCE(max_ibat_ma);
}
EXPORT_SYMBOL_GPL(mipps_pd_max_ibat_ma);

bool mipps_pd_is_ready(void)
{
	struct mipps_pd *pd;
	bool ready = false;

	pd = mipps_pd_get();
	if (pd) {
		ready = READ_ONCE(pd->glink_up) && mipps_glink_is_up();
		mipps_pd_put();
	}
	return ready;
}
EXPORT_SYMBOL_GPL(mipps_pd_is_ready);

/* Power-path writes need both switches off/on respectively. */
static int mipps_pd_check_power_write(struct mipps_pd *pd, const char *what)
{
	if (READ_ONCE(read_only_mode)) {
		dev_warn_ratelimited(pd->dev,
			"%s refused: read_only_mode=1\n", what);
		return -EPERM;
	}
	if (!READ_ONCE(enable_charge_pump)) {
		dev_warn_ratelimited(pd->dev,
			"%s refused: enable_charge_pump=0\n", what);
		return -EPERM;
	}
	return 0;
}

/* Port/CC writes only need read_only_mode=0. */
static int mipps_pd_check_port_write(struct mipps_pd *pd, const char *what)
{
	if (READ_ONCE(read_only_mode)) {
		dev_warn_ratelimited(pd->dev,
			"%s refused: read_only_mode=1\n", what);
		return -EPERM;
	}
	return 0;
}

int mipps_pd_get_verify_process(u32 *val)
{
	if (!val)
		return -EINVAL;
	return mipps_pd_read_prop_locked(MIPPS_PD_PROP_VERIFY_PROCESS, val, 4);
}
EXPORT_SYMBOL_GPL(mipps_pd_get_verify_process);

int mipps_pd_set_verify_process(u32 val)
{
	struct mipps_pd *pd = mipps_pd_get();
	int ret;

	if (!pd)
		return -ENODEV;
	ret = mipps_glink_write_prop(MIPPS_PD_PROP_VERIFY_PROCESS, &val, 4);
	if (ret) {
		dev_err(pd->dev, "set verify_process=%u failed: %d\n",
			val, ret);
		mipps_pd_put();
		return ret;
	}
	mutex_lock(&pd->lock);
	pd->verify_process = val;
	mutex_unlock(&pd->lock);
	mipps_pd_put();
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_set_verify_process);

int mipps_pd_get_pd_verifed(u32 *val)
{
	struct mipps_pd *pd;

	if (!val)
		return -EINVAL;
	pd = mipps_pd_get();
	if (!pd)
		return -ENODEV;
	mutex_lock(&pd->lock);
	*val = pd->pd_verified;
	mutex_unlock(&pd->lock);
	mipps_pd_put();
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_pd_verifed);

int mipps_pd_set_pd_verifed(u32 val)
{
	struct mipps_pd *pd = mipps_pd_get();
	u32 keep_pdo = 0;
	int ret, ret2;

	if (!pd)
		return -ENODEV;

	ret = mipps_glink_write_prop(MIPPS_PD_PROP_SET_VERIFIED, &val, 4);
	if (ret) {
		dev_err(pd->dev, "set pd_verifed=%u failed: %d\n", val, ret);
		mipps_pd_put();
		return ret;
	}
	mutex_lock(&pd->lock);
	pd->pd_verified = val;
	mutex_unlock(&pd->lock);

	/* Original reads prop 0x2100b into priv+0x44 after the write. */
	ret2 = mipps_glink_read_prop(MIPPS_PD_PROP_CMD254, &keep_pdo, 4);
	if (!ret2) {
		mutex_lock(&pd->lock);
		pd->support_keep_pdo = keep_pdo;
		mutex_unlock(&pd->lock);
	} else {
		dev_dbg(pd->dev, "read support_keep_pdo failed: %d\n", ret2);
	}
	dev_info(pd->dev, "set pd_verifed=%u, support_keep_pdo=%u\n",
		 val, keep_pdo);
	mipps_pd_put();
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_set_pd_verifed);

int mipps_pd_get_pd_active(u32 *val)
{
	struct mipps_pd *pd;

	if (!val)
		return -EINVAL;
	pd = mipps_pd_get();
	if (!pd)
		return -ENODEV;
	mutex_lock(&pd->lock);
	*val = pd->pd_active;
	mutex_unlock(&pd->lock);
	mipps_pd_put();
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_pd_active);

int mipps_pd_set_pd_active(u32 val)
{
	struct mipps_pd *pd = mipps_pd_get();

	if (!pd)
		return -ENODEV;
	mutex_lock(&pd->lock);
	pd->pd_active = val;
	mutex_unlock(&pd->lock);
	mipps_pd_put();
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_set_pd_active);

int mipps_pd_get_pd_type(u32 *val)
{
	struct mipps_pd *pd;
	u32 raw = 0, out;
	int ret;

	if (!val)
		return -EINVAL;
	pd = mipps_pd_get();
	if (!pd)
		return -ENODEV;
	ret = mipps_glink_read_prop(MIPPS_PD_PROP_TYPE, &raw, 4);
	if (ret) {
		mipps_pd_put();
		return ret;
	}
	mutex_lock(&pd->lock);
	if (raw == 0xb)
		out = pd->pd_verified ? 0xc : 0xb;
	else
		out = 0; /* verified from 0x00100cf0: non-0xb maps to 0 */
	mutex_unlock(&pd->lock);
	mipps_pd_put();
	*val = out;
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_pd_type);

#define MIPPS_PD_SIMPLE_GET(_name, _prop, _type) \
int _name(_type *val) \
{ \
	if (!val) \
		return -EINVAL; \
	return mipps_pd_read_prop_locked((_prop), val, sizeof(*val)); \
} \
EXPORT_SYMBOL_GPL(_name)

MIPPS_PD_SIMPLE_GET(mipps_pd_get_typec_mode, MIPPS_PD_PROP_TYPEC_MODE, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_typec_cc_orientation, MIPPS_PD_PROP_CC_ORIENT, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_adapter_id, MIPPS_PD_PROP_ADAPTER_ID, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_usb_vendor_id, MIPPS_PD_PROP_USB_VID, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_product_vdo, MIPPS_PD_PROP_PRODUCT_VDO, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_adapter_svid, MIPPS_PD_PROP_ADAPTER_SVID, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_has_dp, MIPPS_PD_PROP_HAS_DP, u8);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_cid_status, MIPPS_PD_PROP_CID_STATUS, u8);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_otg_plugin_status, MIPPS_PD_PROP_OTG_PLUGIN, u8);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_cc_toggle, MIPPS_PD_PROP_CC_TOGGLE, u8);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_snk_src_mode, MIPPS_PD_PROP_SNK_SRC_MODE, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_cc_status, MIPPS_PD_PROP_CC_STATUS, u8);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_cc_short_vbus, MIPPS_PD_PROP_CC_SHORT_VBUS, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_pps_ptf, MIPPS_PD_PROP_PPS_PTF, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_suspend_support_status, MIPPS_PD_PROP_SUSPEND_STATUS, u8);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_zimi_cypress_flag, MIPPS_PD_PROP_ZIMI_CYPRESS, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_pps_apdo_max, MIPPS_PD_PROP_PPS_APDO_MAX, u32);
MIPPS_PD_SIMPLE_GET(mipps_pd_get_pps_max_cur, MIPPS_PD_PROP_PPS_MAX_CUR, u32);

int mipps_pd_get_support_keep_pdo(u32 *val)
{
	struct mipps_pd *pd;

	if (!val)
		return -EINVAL;
	pd = mipps_pd_get();
	if (!pd)
		return -ENODEV;
	mutex_lock(&pd->lock);
	*val = pd->support_keep_pdo;
	mutex_unlock(&pd->lock);
	mipps_pd_put();
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_support_keep_pdo);

int mipps_pd_get_pps_status(u32 *vbus_mv, u32 *ibus_ma)
{
	u32 raw = 0;
	int ret;

	if (!vbus_mv || !ibus_ma)
		return -EINVAL;
	ret = mipps_pd_read_prop_locked(MIPPS_PD_PROP_PPS_STATUS, &raw, 4);
	if (ret) /* original leaves the outputs untouched on failure */
		return ret;
	*vbus_mv = (raw >> 16) * 20;
	*ibus_ma = (raw & 0xffff) * 50;
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_pps_status);

int mipps_pd_get_pdo_list(struct mipps_pdo *pdos, int count)
{
	struct mipps_pd *pd;
	int ret, i;

	if (!pdos)
		return -EINVAL;
	/* One entry is 12 bytes and the original transport limit is 255. */
	if (count < 1 || count > 21)
		return -EINVAL;
	pd = mipps_pd_get();
	if (!pd)
		return -ENODEV;
	ret = mipps_glink_read_prop(MIPPS_PD_PROP_GET_PDOS, pdos,
				    count * sizeof(*pdos));
	if (!ret) {
		for (i = 0; i < count; i++)
			dev_dbg(pd->dev,
				"pdo[%d] min=%u max=%u cur=%u\n", i,
				pdos[i].min_volt_mv, pdos[i].max_volt_mv,
				pdos[i].max_current_ma);
	}
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_pdo_list);

int mipps_pd_get_data_role(u8 *val)
{
	u32 raw = 1; /* matches the original initialisation (local_2c = 1) */
	int ret;

	if (!val)
		return -EINVAL;
	ret = mipps_pd_read_prop_locked(MIPPS_PD_PROP_CMD200, &raw, 4);
	*val = (u8)raw;
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_data_role);

int mipps_pd_get_current_state(u32 *val)
{
	if (!val)
		return -EINVAL;
	return mipps_pd_read_prop_locked(MIPPS_PD_PROP_CURRENT_STATE, val, 4);
}
EXPORT_SYMBOL_GPL(mipps_pd_get_current_state);

int mipps_pd_get_current_state_str(char *buf, size_t size)
{
	const char *s;
	u32 raw = 0;
	int ret;

	if (!buf || size < 0x40) /* original rejects len < 64 */
		return -EINVAL;
	ret = mipps_pd_read_prop_locked(MIPPS_PD_PROP_CURRENT_STATE, &raw, 4);
	if (ret)
		return ret;
	switch (raw) {
	case 2:
		s = "SNK_Ready";
		break;
	case 1:
		s = "SNK_STARTUP";
		break;
	case 0:
		s = "SRC_Ready";
		break;
	default:
		s = "UNKNOWN";
		break;
	}
	strscpy(buf, s, size);
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_current_state_str);

/*
 * UNVERIFIED: the original current_pr show() calls protocol_class_pd_
 * get_power_role(), whose provider is not among the five modules reviewed.
 * We derive the power role from the PD state property 0x2100e: state 0 is
 * SRC_Ready (source), states 1 and 2 are SNK_STARTUP/SNK_Ready (sink).
 * Returns 1=source, 0=sink, 0xff=unknown state.
 */
int mipps_pd_get_power_role(u8 *val)
{
	u32 raw = 0;
	int ret;

	if (!val)
		return -EINVAL;
	ret = mipps_pd_read_prop_locked(MIPPS_PD_PROP_CURRENT_STATE, &raw, 4);
	if (ret)
		return ret;
	if (raw == 0)
		*val = 1;
	else if (raw == 1 || raw == 2)
		*val = 0;
	else
		*val = 0xff;
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_power_role);

int mipps_pd_select_pps_pdo(u32 vbus_mv, u32 ibus_ma)
{
	struct mipps_pd *pd = mipps_pd_get();
	u32 req_ma = ibus_ma;
	u32 raw;
	int ret;

	if (!pd)
		return -ENODEV;
	ret = mipps_pd_check_power_write(pd, "select_pps_pdo");
	if (ret) {
		mipps_pd_put();
		return ret;
	}

	if (ibus_ma > (u32)READ_ONCE(max_ibat_ma)) {
		dev_warn_ratelimited(pd->dev,
			"clamping PPS current %u mA to max_ibat_ma=%d\n",
			ibus_ma, READ_ONCE(max_ibat_ma));
		req_ma = READ_ONCE(max_ibat_ma);
	}
	if (vbus_mv / 20 > 0xffff || req_ma / 50 > 0xffff) {
		dev_err(pd->dev, "PPS request out of range: %u mV %u mA\n",
			vbus_mv, req_ma);
		mipps_pd_put();
		return -ERANGE;
	}
	raw = ((vbus_mv / 20) << 16) | (req_ma / 50);
	dev_info(pd->dev, "select_pps_pdo: %u mV, %u mA (requested %u mA)\n",
		 (raw >> 16) * 20, (raw & 0xffff) * 50, ibus_ma);
	ret = mipps_glink_write_prop(MIPPS_PD_PROP_SELECT_PPS, &raw, 4);
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_select_pps_pdo);

int mipps_pd_set_fixed_pd_volt(u32 vbus_mv)
{
	struct mipps_pd *pd = mipps_pd_get();
	bool verifying;
	int ret;

	if (!pd)
		return -ENODEV;
	ret = mipps_pd_check_power_write(pd, "set_fixed_pd_volt");
	if (ret) {
		mipps_pd_put();
		return ret;
	}
	mutex_lock(&pd->lock);
	verifying = pd->verify_process != 0;
	mutex_unlock(&pd->lock);
	if (verifying) {
		/* Original silently skipped the write; we report -EBUSY. */
		dev_warn(pd->dev,
			"pd verify processing, won't set fixed pd volt\n");
		mipps_pd_put();
		return -EBUSY;
	}
	dev_info(pd->dev, "set_fixed_pd_volt: %u mV\n", vbus_mv);
	ret = mipps_glink_write_prop(MIPPS_PD_PROP_FIXED_VOLT, &vbus_mv, 4);
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_set_fixed_pd_volt);

int mipps_pd_set_gear_shift(u32 val)
{
	struct mipps_pd *pd = mipps_pd_get();
	int ret;

	if (!pd)
		return -ENODEV;
	ret = mipps_pd_check_power_write(pd, "set_gear_shift");
	if (ret) {
		mipps_pd_put();
		return ret;
	}
	ret = mipps_glink_write_prop(MIPPS_PD_PROP_GEAR_SHIFT, &val, 4);
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_set_gear_shift);

/*
 * The original adsp_pd_protocol_get_pps_max_power() writes 4 bytes to prop
 * 0x2101e (a write despite its name).  The expected value semantics are
 * UNVERIFIED; keep the write but only when power writes are enabled.
 */
int mipps_pd_put_pps_max_power(u32 val)
{
	struct mipps_pd *pd = mipps_pd_get();
	int ret;

	if (!pd)
		return -ENODEV;
	ret = mipps_pd_check_power_write(pd, "put_pps_max_power");
	if (ret) {
		mipps_pd_put();
		return ret;
	}
	ret = mipps_glink_write_prop(MIPPS_PD_PROP_PPS_MAX_POWER, &val, 4);
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_put_pps_max_power);

int mipps_pd_set_cc_toggle(u8 val)
{
	struct mipps_pd *pd = mipps_pd_get();
	int ret;

	if (!pd)
		return -ENODEV;
	ret = mipps_pd_check_port_write(pd, "set_cc_toggle");
	if (ret) {
		mipps_pd_put();
		return ret;
	}
	ret = mipps_glink_write_prop(MIPPS_PD_PROP_CC_TOGGLE, &val, 1);
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_set_cc_toggle);

/*
 * VDM/auth handshake path.  This is the only write family allowed in
 * read_only_mode (bring-up stage 1: "handshake only").
 *
 * Fixes over the original:
 *  - unknown commands are rejected (original printed a message and still
 *    wrote the data to property 0x21003, i.e. as command 1);
 *  - commands 4/5/8 require at least 16 bytes before the four 32-bit words
 *    are accessed (original accepted len>=4 and read 16 bytes, an OOB read
 *    on short buffers);
 *  - all other commands require at least 4 bytes (original allowed len=0);
 *  - the caller's buffer is never modified (original byte-swapped it in
 *    place).
 */
int mipps_pd_request_vdm_cmd(u32 cmd, const void *data, u32 len)
{
	struct mipps_pd *pd = mipps_pd_get();
	u8 buf[MIPPS_GLINK_DATA_MAX];
	u32 prop;
	bool swap = false;
	int i, ret;

	if (!pd)
		return -ENODEV;
	if (len && !data) {
		mipps_pd_put();
		return -EINVAL;
	}
	if (len > MIPPS_GLINK_DATA_MAX) {
		mipps_pd_put();
		return -EINVAL;
	}

	switch (cmd) {
	case 1:	prop = MIPPS_PD_PROP_VDM_CMD1; break;
	case 2:	prop = MIPPS_PD_PROP_VDM_CMD2; break;
	case 3:	prop = MIPPS_PD_PROP_VDM_CMD3; break;
	case 4:	prop = MIPPS_PD_PROP_VDM_CMD4; swap = true; break;
	case 5:	prop = MIPPS_PD_PROP_VDM_CMD5; swap = true; break;
	case 6:	prop = MIPPS_PD_PROP_VDM_CMD6; break;
	case 7:	prop = MIPPS_PD_PROP_VDM_CMD7; break;
	case 8:	prop = MIPPS_PD_PROP_VDM_CMD8; swap = true; break;
	case 200: prop = MIPPS_PD_PROP_CMD200; break;
	case 254: prop = MIPPS_PD_PROP_CMD254; break;
	case 255: prop = MIPPS_PD_PROP_CMD255; break;
	default:
		dev_err_ratelimited(pd->dev, "cmd:%u is not support\n", cmd);
		mipps_pd_put();
		return -EINVAL;
	}

	if (swap ? (len < 16) : (len < 4)) {
		mipps_pd_put();
		return -EINVAL;
	}

	memcpy(buf, data, len);
	if (swap) {
		for (i = 0; i < 4; i++) {
			u32 v;

			memcpy(&v, buf + i * 4, 4);
			v = ((v & 0x000000ffU) << 24) |
			    ((v & 0x0000ff00U) << 8) |
			    ((v & 0x00ff0000U) >> 8) |
			    ((v & 0xff000000U) >> 24);
			memcpy(buf + i * 4, &v, 4);
		}
	}
	/* The original byte-swapped caller memory in place; we do not. */
	ret = mipps_glink_write_prop(prop, buf, len);
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_request_vdm_cmd);

int mipps_pd_get_vdm_cmd(u32 *state, struct mipps_vdm_data *data)
{
	struct mipps_pd *pd;
	int ret;

	if (!state || !data)
		return -EINVAL;
	pd = mipps_pd_get();
	if (!pd)
		return -ENODEV;
	ret = mipps_glink_read_prop(MIPPS_PD_PROP_VDM_STATE, state, 4);
	if (ret) {
		mipps_pd_put();
		return ret;
	}

	switch (*state) {
	case 1:
		ret = mipps_glink_read_prop(MIPPS_PD_PROP_VDM_CMD1,
					    &data->cmd1_data, 4);
		break;
	case 2:
		ret = mipps_glink_read_prop(MIPPS_PD_PROP_VDM_CMD2,
					    &data->cmd2_data, 4);
		break;
	case 3:
		ret = mipps_glink_read_prop(MIPPS_PD_PROP_VDM_CMD3,
					    &data->cmd3_data, 4);
		break;
	case 5: {
		u32 v[4] = { 0, 0, 0, 0 };

		ret = mipps_glink_read_prop(MIPPS_PD_PROP_VDM_CMD5, v, 16);
		/*
		 * Original copies local_48/local_40 (zero-initialised) even
		 * when the read fails, so the four 64-bit slots are written
		 * with zero-extended 32-bit words in both cases.
		 */
		data->words[0] = v[0];
		data->words[1] = v[1];
		data->words[2] = v[2];
		data->words[3] = v[3];
		break;
	}
	default:
		/* States 0/4/6/7/... return success without touching data. */
		ret = 0;
		break;
	}
	mipps_pd_put();
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_pd_get_vdm_cmd);

static void mipps_pd_glink_down(void *priv)
{
	struct mipps_pd *pd = priv;

	WRITE_ONCE(pd->glink_up, false);
	/*
	 * Mirrors the original mca event handler for event 0/value 0:
	 * pd_verified, verify_process and support_keep_pdo are cleared.
	 */
	mutex_lock(&pd->lock);
	pd->pd_verified = 0;
	pd->verify_process = 0;
	pd->support_keep_pdo = 0;
	mutex_unlock(&pd->lock);
	dev_info(pd->dev, "PMIC-GLink down, verification state cleared\n");
}

static void mipps_pd_glink_up(void *priv)
{
	struct mipps_pd *pd = priv;

	WRITE_ONCE(pd->glink_up, true);
	dev_info(pd->dev, "PMIC-GLink up\n");
}

static void mipps_pd_glink_notify(u32 event, const void *data, u32 len,
				  void *priv)
{
	struct mipps_pd *pd = priv;

	dev_dbg(pd->dev, "glink notify event=%u len=%u\n", event, len);
}

static const struct mipps_glink_ops mipps_pd_glink_ops = {
	.down	= mipps_pd_glink_down,
	.up	= mipps_pd_glink_up,
	.notify	= mipps_pd_glink_notify,
};

static int mipps_pd_probe(struct platform_device *pdev)
{
	struct mipps_pd *pd;
	int ret;

	if (!mipps_glink_driver_ready())
		return -EPROBE_DEFER;

	pd = devm_kzalloc(&pdev->dev, sizeof(*pd), GFP_KERNEL);
	if (!pd)
		return -ENOMEM;

	pd->dev = &pdev->dev;
	mutex_init(&pd->lock);
	WRITE_ONCE(pd->glink_up, mipps_glink_is_up());

	ret = mipps_glink_register_ops(&mipps_pd_glink_ops, pd);
	if (ret) {
		dev_err(&pdev->dev, "register glink ops failed: %d\n", ret);
		return ret;
	}
	platform_set_drvdata(pdev, pd);

	ret = mipps_pd_sysfs_init(pd);
	if (ret) {
		dev_err(&pdev->dev, "sysfs init failed: %d\n", ret);
		mipps_glink_unregister_ops(pd);
		return ret;
	}
	down_write(&mipps_pd_life_lock);
	if (READ_ONCE(mipps_pd_dev)) {
		up_write(&mipps_pd_life_lock);
		/* R-P1-05: never remove sysfs while holding the lifecycle write
		 * lock; kernfs waits for active sysfs callbacks, and those
		 * callbacks take mipps_pd_life_lock for read in exported APIs. */
		mipps_pd_sysfs_exit(pd);
		mipps_glink_unregister_ops(pd);
		return -EBUSY;
	}
	WRITE_ONCE(mipps_pd_dev, pd);
	up_write(&mipps_pd_life_lock);
	dev_info(&pdev->dev, "MiPPS PD protocol ready (glink %s)\n",
		 READ_ONCE(pd->glink_up) ? "up" : "down");
	return 0;
}

static void mipps_pd_remove(struct platform_device *pdev)
{
	struct mipps_pd *pd = platform_get_drvdata(pdev);

	if (!pd)
		return;
	/* R-P1-05: remove sysfs before taking the write lock.  kernfs waits
	 * in sysfs_remove_group() for active show/store callbacks; those
	 * callbacks call exported PD APIs that take the lifecycle read lock.
	 * Holding the write lock here would make the remove path wait for a
	 * callback that is itself waiting for the read lock (ABBA deadlock).
	 * Once sysfs is gone, take the write lock to drain in-flight exported
	 * API users, unregister Glink ops and clear the global pointer. */
	mipps_pd_sysfs_exit(pd);
	down_write(&mipps_pd_life_lock);
	mipps_glink_unregister_ops(pd);
	if (READ_ONCE(mipps_pd_dev) == pd)
		WRITE_ONCE(mipps_pd_dev, NULL);
	up_write(&mipps_pd_life_lock);
}

static const struct of_device_id mipps_pd_of_match[] = {
	{ .compatible = "mca,adsp_pd_protocol" },
	{ }
};
MODULE_DEVICE_TABLE(of, mipps_pd_of_match);

static struct platform_driver mipps_pd_driver = {
	.probe		= mipps_pd_probe,
	.remove		= mipps_pd_remove,
	.driver		= {
		.name			= "mipps_pd_protocol",
		.of_match_table		= mipps_pd_of_match,
	},
};

static int __init mipps_pd_init(void)
{
	int ret;

	if (max_ibat_ma <= 0) {
		pr_err("mipps_pd: max_ibat_ma must be positive\n");
		return -EINVAL;
	}
	ret = platform_driver_register(&mipps_glink_driver);
	if (ret)
		return ret;
	ret = platform_driver_register(&mipps_pd_driver);
	if (ret) {
		platform_driver_unregister(&mipps_glink_driver);
		return ret;
	}
	pr_info("mipps_pd: loaded (read_only_mode=%d enable_charge_pump=%d max_ibat_ma=%d)\n",
		read_only_mode, enable_charge_pump, max_ibat_ma);
	return 0;
}

static void __exit mipps_pd_exit(void)
{
	platform_driver_unregister(&mipps_pd_driver);
	platform_driver_unregister(&mipps_glink_driver);
}

module_init(mipps_pd_init);
module_exit(mipps_pd_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MiPPS PMIC-GLink PD protocol and strategy_pd_auth sysfs");
MODULE_AUTHOR("Clean-room rewrite for annibale/SM8750");
