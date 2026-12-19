// SPDX-License-Identifier: GPL-2.0-only
/*
 * /sys/class/xm_power/typec/strategy_pd_auth/ compatibility attributes.
 *
 * Path and ABI verified from mca_pd_auth.ko (strategy_pd_auth_sysfs_show at
 * 0x0010091c, _store at 0x00100f90) and the ROM init scripts, which chown/
 * chmod /sys/class/xm_power/typec/strategy_pd_auth/{name,request_vdm_cmd,
 * current_state,adapter_id,product_vdo,adapter_svid,verify_process,verified,
 * current_pr,is_pd_adapter,data_role}.  Attribute modes in mca_pd_auth.ko's
 * strategy_pd_auth_sysfs_field_tbl are 0440 (read only) and 0664 (read/write).
 *
 * Every show/store below reproduces the original formatting, including its
 * quirks:
 *  - request_vdm_cmd prints "<state>,Null" for states 0/4/6/7/9 and for
 *    states 50..59 / 100..109, "<state>,\n" for every other unsupported
 *    state, "<state+50>,Null" when state 5 data read fails, "5,<32 hex>"
 *    for state 5 success and "8,<value>" without a trailing newline;
 *  - current_pr prints none/source/sink (the power-role source is not in
 *    the five modules; see mipps_pd_get_power_role);
 *  - is_pd_adapter tests the max_volt field of the second returned PDO;
 *  - writes to read-only attributes are silently ignored and report success;
 *  - a successful store returns the original byte count.
 *
 * Deliberate hardening: hex parsing validates characters and length instead
 * of running off the stack, and request_vdm_cmd failures are logged.
 */
#include <linux/device.h>
#include <linux/err.h>
#include <linux/kobject.h>
#include <linux/module.h>
#include <linux/sprintf.h>
#include <linux/string.h>
#include <linux/sysfs.h>

#include "mipps_internal.h"
#include "mipps_pd.h"

enum {
	ATTR_NAME = 0,
	ATTR_REQUEST_VDM_CMD,
	ATTR_CURRENT_STATE,
	ATTR_ADAPTER_ID,
	ATTR_PRODUCT_VDO,
	ATTR_ADAPTER_SVID,
	ATTR_VERIFY_PROCESS,
	ATTR_VERIFIED,
	ATTR_CURRENT_PR,
	ATTR_IS_PD_ADAPTER,
	ATTR_DATA_ROLE,
	ATTR_NUM,
};

struct mipps_attr {
	struct kobj_attribute	kattr;
	int			id;
};

#define MIPPS_ATTR(_name, _mode, _id) \
	{ .kattr = __ATTR(_name, _mode, mipps_attr_show, mipps_attr_store), \
	  .id = (_id) }

static ssize_t mipps_attr_show(struct kobject *kobj,
			       struct kobj_attribute *kattr, char *buf);
static ssize_t mipps_attr_store(struct kobject *kobj,
				struct kobj_attribute *kattr, const char *buf,
				size_t count);

static struct mipps_attr mipps_attrs[] = {
	MIPPS_ATTR(name,		0440,	ATTR_NAME),
	MIPPS_ATTR(request_vdm_cmd, 0664,	ATTR_REQUEST_VDM_CMD),
	MIPPS_ATTR(current_state,	0440,	ATTR_CURRENT_STATE),
	MIPPS_ATTR(adapter_id,		0440,	ATTR_ADAPTER_ID),
	MIPPS_ATTR(product_vdo,	0440,	ATTR_PRODUCT_VDO),
	MIPPS_ATTR(adapter_svid,	0440,	ATTR_ADAPTER_SVID),
	MIPPS_ATTR(verify_process,	0664,	ATTR_VERIFY_PROCESS),
	MIPPS_ATTR(verified,		0664,	ATTR_VERIFIED),
	MIPPS_ATTR(current_pr,		0440,	ATTR_CURRENT_PR),
	MIPPS_ATTR(is_pd_adapter,	0440,	ATTR_IS_PD_ADAPTER),
	MIPPS_ATTR(data_role,		0664,	ATTR_DATA_ROLE),
};

static struct attribute *mipps_attr_list[] = {
	&mipps_attrs[0].kattr.attr,
	&mipps_attrs[1].kattr.attr,
	&mipps_attrs[2].kattr.attr,
	&mipps_attrs[3].kattr.attr,
	&mipps_attrs[4].kattr.attr,
	&mipps_attrs[5].kattr.attr,
	&mipps_attrs[6].kattr.attr,
	&mipps_attrs[7].kattr.attr,
	&mipps_attrs[8].kattr.attr,
	&mipps_attrs[9].kattr.attr,
	&mipps_attrs[10].kattr.attr,
	NULL,
};

static const struct attribute_group mipps_pd_auth_group = {
	.attrs = mipps_attr_list,
};

static ssize_t mipps_show_request_vdm_cmd(char *buf)
{
	struct mipps_vdm_data data;
	u32 state = 0;
	int ret;

	memset(&data, 0, sizeof(data));
	ret = mipps_pd_get_vdm_cmd(&state, &data);
	switch (state) {
	case 0:
	case 4:
	case 6:
	case 7:
	case 9:
		return sysfs_emit(buf, "%d,Null\n", (int)state);
	case 1:
		return sysfs_emit(buf, "%d,%x\n", (int)state, data.cmd1_data);
	case 2:
		return sysfs_emit(buf, "%d,%d\n", (int)state,
				   (s32)data.cmd2_data);
	case 3:
		return sysfs_emit(buf, "%d,%d\n", (int)state,
				   (s32)data.cmd3_data);
	case 5:
		if (ret)
			/* quirk: original prints state + 0x32 on failure */
			return sysfs_emit(buf, "%d,Null\n",
					  (int)(state + 0x32));
		return sysfs_emit(buf, "%d,%08x%08x%08x%08x\n", (int)state,
				  (u32)data.words[0], (u32)data.words[1],
				  (u32)data.words[2], (u32)data.words[3]);
	case 8:
		/* no trailing newline, value at data+0x0c */
		return sysfs_emit(buf, "%d,%d", (int)state,
				  (s32)data.cmd8_data);
	default:
		if ((state >= 50 && state <= 59) ||
		    (state >= 100 && state <= 109))
			return sysfs_emit(buf, "%d,Null\n", (int)state);
		pr_err_ratelimited("mipps_pd: feedbak cmd:%d is not support\n",
				   (int)state);
		return sysfs_emit(buf, "%d,\n", (int)state);
	}
}

static ssize_t mipps_attr_show(struct kobject *kobj,
			       struct kobj_attribute *kattr, char *buf)
{
	struct mipps_attr *a = container_of(kattr, struct mipps_attr, kattr);
	u32 v = 0;
	u8 b = 0;
	size_t n;
	int ret;

	switch (a->id) {
	case ATTR_NAME:
		/* original default branch writes nothing */
		return 0;
	case ATTR_REQUEST_VDM_CMD:
		return mipps_show_request_vdm_cmd(buf);
	case ATTR_CURRENT_STATE: {
		char st[64] = { 0 };

		mipps_pd_get_current_state_str(st, sizeof(st));
		return sysfs_emit(buf, "%s\n", st);
	}
	case ATTR_ADAPTER_ID:
		mipps_pd_get_adapter_id(&v);
		return sysfs_emit(buf, "%08x\n", v);
	case ATTR_PRODUCT_VDO:
		mipps_pd_get_product_vdo(&v);
		/* uppercase in the original */
		return sysfs_emit(buf, "%08X\n", v);
	case ATTR_ADAPTER_SVID:
		mipps_pd_get_adapter_svid(&v);
		return sysfs_emit(buf, "%04x\n", v);
	case ATTR_VERIFY_PROCESS:
		mipps_pd_get_verify_process(&v);
		return sysfs_emit(buf, "%d\n", (int)v);
	case ATTR_VERIFIED:
		mipps_pd_get_pd_verifed(&v);
		return sysfs_emit(buf, "%d\n", (int)v);
	case ATTR_CURRENT_PR:
		ret = mipps_pd_get_power_role(&b);
		if (ret)
			return sysfs_emit(buf, "none\n");
		if (b == 1)
			return sysfs_emit(buf, "source\n");
		if (b == 0)
			return sysfs_emit(buf, "sink\n");
		/* original leaves the buffer empty for an unknown role */
		return 0;
	case ATTR_IS_PD_ADAPTER: {
		struct mipps_pdo pdos[7];

		memset(pdos, 0, sizeof(pdos));
		mipps_pd_get_pdo_list(pdos, ARRAY_SIZE(pdos));
		/* original checks buffer+0x10 == PDO[1].max_volt_mv */
		if (pdos[1].max_volt_mv)
			return sysfs_emit(buf, "true\n");
		return sysfs_emit(buf, "false\n");
	}
	case ATTR_DATA_ROLE:
		mipps_pd_get_data_role(&b);
		if (b == 2)
			return sysfs_emit(buf, "dfp\n");
		if (b == 1)
			return sysfs_emit(buf, "ufp\n");
		return sysfs_emit(buf, "unknown\n");
	default:
		n = 0;
		return n;
	}
}

static int mipps_hex_nibble(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

static ssize_t mipps_store_request_vdm_cmd(const char *buf, size_t len)
{
	char hex[65] = { 0 };
	int cmd = 0;
	int n, hi, lo, nib;
	u8 bytes[32];
	size_t slen, blen = 0, i;
	int ret;

	n = sscanf(buf, "%d,%64s", &cmd, hex);
	if (n <= 0)
		return len;

	slen = strnlen(hex, sizeof(hex));
	if ((slen + 1) / 2 > sizeof(bytes)) {
		pr_err_ratelimited("mipps_pd: hex string too long (%zu)\n",
				   slen);
		return -EINVAL;
	}
	for (i = 0; i + 1 < slen; i += 2) {
		hi = mipps_hex_nibble(hex[i]);
		lo = mipps_hex_nibble(hex[i + 1]);
		if (hi < 0 || lo < 0) {
			pr_err_ratelimited("mipps_pd: invalid hex string\n");
			return -EINVAL;
		}
		bytes[blen++] = (hi << 4) | lo;
	}
	if (slen & 1) {
		nib = mipps_hex_nibble(hex[slen - 1]);
		if (nib < 0) {
			pr_err_ratelimited("mipps_pd: invalid hex string\n");
			return -EINVAL;
		}
		/* original maps a lone trailing digit to a low nibble */
		bytes[blen++] = nib;
	}
	ret = mipps_pd_request_vdm_cmd(cmd, bytes, blen);
	if (ret)
		pr_err_ratelimited("mipps_pd: request_vdm_cmd(%d) failed: %d\n",
				   cmd, ret);
	/* original ignores the request result and returns count */
	return len;
}

static ssize_t mipps_store_verify_process(const char *buf, size_t len)
{
	int v;
	int ret;

	if (sscanf(buf, "%d", &v) != 1) {
		pr_err_ratelimited("mipps_pd: verify process value invalid\n");
		return -EINVAL;
	}
	ret = mipps_pd_set_verify_process(v);
	if (ret)
		pr_err_ratelimited("mipps_pd: set verify_process failed: %d\n",
				   ret);
	/*
	 * Original also emitted mca_event_block_notify(1, 7, {v == 0}).
	 * The MCA event bus is not part of the reviewed modules; log only.
	 */
	if (v == 0)
		pr_info("mipps_pd: verify_process cleared (MCA event 1/7 skipped)\n");
	return len;
}

static ssize_t mipps_store_verified(const char *buf, size_t len,
				     struct mipps_pd *pd)
{
	int v;
	int ret;

	if (sscanf(buf, "%d", &v) != 1) {
		pr_err_ratelimited("mipps_pd: verified value invalid\n");
		return -EINVAL;
	}
	ret = mipps_pd_set_pd_verifed(v);
	if (ret)
		pr_err_ratelimited("mipps_pd: set pd_verifed failed: %d\n", ret);
	if (v == 0) {
		/*
		 * Original strategy_pd_auth_fail_report_dfx(): only when the
		 * charger is online and the adapter SVID is Xiaomi's 0x2717
		 * does it report the adapter id via mca_charge_mievent_report().
		 * Neither the online provider nor the mievent reporter exists
		 * in the reviewed modules, so this is log-only (UNVERIFIED).
		 */
		u32 svid = 0, id = 0;

		if (!mipps_pd_get_adapter_svid(&svid) && svid == 0x2717 &&
		    !mipps_pd_get_adapter_id(&id) && pd)
			dev_info(pd->dev,
				 "DFX adapter_id=0x%x report skipped\n", id);
	} else {
		/* Original emitted mca_event_block_notify(1, 5, {0xc}). */
		pr_info("mipps_pd: pd verified (MCA event 1/5 skipped)\n");
	}
	return len;
}

static ssize_t mipps_store_data_role(const char *buf, size_t len)
{
	u32 v;
	int ret;

	if (!strncmp(buf, "ufp", 3))
		v = 1;
	else if (!strncmp(buf, "dfp", 3))
		v = 2;
	else
		return -EINVAL;
	ret = mipps_pd_request_vdm_cmd(200, &v, 4);
	if (ret)
		pr_err_ratelimited("mipps_pd: set data_role failed: %d\n", ret);
	return len;
}

static ssize_t mipps_attr_store(struct kobject *kobj,
				struct kobj_attribute *kattr, const char *buf,
				size_t count)
{
	struct mipps_attr *a = container_of(kattr, struct mipps_attr, kattr);

	switch (a->id) {
	case ATTR_REQUEST_VDM_CMD:
		return mipps_store_request_vdm_cmd(buf, count);
	case ATTR_VERIFY_PROCESS:
		return mipps_store_verify_process(buf, count);
	case ATTR_VERIFIED:
		return mipps_store_verified(buf, count,
			container_of(kobj, struct mipps_pd, strategy_kobj));
	case ATTR_DATA_ROLE:
		return mipps_store_data_role(buf, count);
	default:
		/* original ignores writes to read-only attributes */
		return count;
	}
}

static void mipps_strategy_kobj_release(struct kobject *kobj)
{
	/* The containing struct mipps_pd is devm-managed. */
}

static const struct kobj_type mipps_strategy_ktype = {
	.release	= mipps_strategy_kobj_release,
	.sysfs_ops	= &kobj_sysfs_ops,
};

int mipps_pd_sysfs_init(struct mipps_pd *pd)
{
	int ret;

	static_assert(ARRAY_SIZE(mipps_attrs) == ATTR_NUM);

	pd->xm_power_class = class_create("xm_power");
	if (IS_ERR(pd->xm_power_class)) {
		ret = PTR_ERR(pd->xm_power_class);
		pd->xm_power_class = NULL;
		pr_err("mipps_pd: class_create(xm_power) failed: %d\n", ret);
		return ret;
	}
	pd->typec_dev = device_create(pd->xm_power_class, NULL, 0, NULL,
				      "typec");
	if (IS_ERR(pd->typec_dev)) {
		ret = PTR_ERR(pd->typec_dev);
		pd->typec_dev = NULL;
		class_destroy(pd->xm_power_class);
		pd->xm_power_class = NULL;
		pr_err("mipps_pd: device_create(typec) failed: %d\n", ret);
		return ret;
	}
	ret = kobject_init_and_add(&pd->strategy_kobj, &mipps_strategy_ktype,
				   &pd->typec_dev->kobj,
				   "strategy_pd_auth");
	if (ret) {
		kobject_put(&pd->strategy_kobj);
		device_unregister(pd->typec_dev);
		pd->typec_dev = NULL;
		class_destroy(pd->xm_power_class);
		pd->xm_power_class = NULL;
		pr_err("mipps_pd: strategy_pd_auth kobject failed: %d\n", ret);
		return ret;
	}
	pd->strategy_kobj_added = true;
	ret = sysfs_create_group(&pd->strategy_kobj, &mipps_pd_auth_group);
	if (ret) {
		kobject_del(&pd->strategy_kobj);
		kobject_put(&pd->strategy_kobj);
		pd->strategy_kobj_added = false;
		device_unregister(pd->typec_dev);
		pd->typec_dev = NULL;
		class_destroy(pd->xm_power_class);
		pd->xm_power_class = NULL;
		pr_err("mipps_pd: sysfs group failed: %d\n", ret);
		return ret;
	}
	return 0;
}

void mipps_pd_sysfs_exit(struct mipps_pd *pd)
{
	if (pd->strategy_kobj_added) {
		sysfs_remove_group(&pd->strategy_kobj, &mipps_pd_auth_group);
		kobject_del(&pd->strategy_kobj);
		kobject_put(&pd->strategy_kobj);
		pd->strategy_kobj_added = false;
	}
	if (pd->typec_dev) {
		device_unregister(pd->typec_dev);
		pd->typec_dev = NULL;
	}
	if (pd->xm_power_class) {
		class_destroy(pd->xm_power_class);
		pd->xm_power_class = NULL;
	}
}
