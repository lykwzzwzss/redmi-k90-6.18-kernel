// SPDX-License-Identifier: GPL-2.0-only
/*
 * Clean-room driver for the Southchip SC8561/SC8581/SC8585 and SY6541
 * charge pumps used on annibale (Redmi K90, SM8750).
 *
 * Rewritten from mipps/decompiled/sc8581_sy6541.decomp.c and the register /
 * protection analysis in mipps/SPEC.md.  All register offsets, bit fields and
 * threshold encodings come from that analysis; see the UNVERIFIED list there.
 *
 * Safety model:
 *  - read_only_mode=1 (default) is a strict zero-write mode: probe only
 *    reads the device id/status, never touches the NLPM GPIO and never
 *    writes any register.  Every runtime write API rejects with -EPERM;
 *    only the explicit mipps_cp_force_safe_off() emergency path may write.
 *  - read_only_mode=0 explicitly enables the protection programming path.
 *    With enable_charge_pump=0 the probe stays in a protect-only mode (it
 *    disables outputs and programs protections but does not enable the
 *    pump); full base init and runtime pump control require
 *    enable_charge_pump=1 as a second independent guard.
 *  - all safe-off paths clear REG_CTRL1 bits 7:3 with retry and multi-point
 *    read-back, pull NLPM low and latch a fault that blocks later
 *    enable_charge() until the module is reloaded.
 */
#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/delay.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <linux/interrupt.h>
#include <linux/debugfs.h>
#include <linux/seq_file.h>
#include <linux/pm_wakeup.h>
#include <linux/notifier.h>
#include <linux/swab.h>
#include <linux/slab.h>
#include <linux/device.h>
#include <linux/errno.h>
#include "mipps_cp.h"

/* I2C registers (see mipps/SPEC.md section 5 for the full table). */
#define REG_VBAT_OVP		0x01
#define REG_IBAT_OCP		0x02
#define REG_VUSB_OVP		0x03
#define REG_VWPC_OVP		0x04
#define REG_BUS_OVP		0x05
#define REG_BUS_OCP		0x06
#define REG_BUS_UCP		0x07
#define REG_PMID2_OVP		0x08
#define REG_PMID2_UVP		0x09
#define REG_STATUS_A		0x0a
#define REG_CTRL1		0x0b
#define REG_FSW		0x0c
#define REG_TIMEOUT		0x0d
#define REG_MODE		0x0e
#define REG_OVPGATE_STATUS	0x0f
#define REG_STATUS_B		0x10
#define REG_STATUS_C		0x13
#define REG_ADC_CTRL		0x15
#define REG_IRQ_MASK		0x16
#define REG_ADC_BASE		0x17
#define REG_RCP		0x40
#define REG_SC8585_CFG		0x42
#define REG_VBAT_ALARM		0x6c
#define REG_ALARM_MASK		0x6d
#define REG_DEVICE_ID		0x6e
#define REG_CFG_70		0x70
#define REG_KEY		0x76
#define REG_CFG_7C		0x7c
#define REG_CFG_84		0x84
#define REG_SY_CFG_F3		0xf3
#define REG_SY_CFG_F6		0xf6

#define SC8581_VENDOR_SC8561	1
#define SC8581_VENDOR_SC8581	2
#define SC8581_VENDOR_SC8585	3
#define SC8581_VENDOR_SY6541	5

/* static tables extracted from .rodata (ELF offsets 0x3140/0x3160/0x31a0..) */
static const u32 sc8581_work_mode_tbl[8] = { 0, 1, 2, 2, 4, 5, 6, 6 };
static const u32 sc8581_chg_mode_tbl[8]  = { 0, 1, 2, 2, 0, 1, 2, 2 };
static const u32 sc8581_bus_idx_tbl[8]   = { 0, 1, 2, 2, 0, 1, 2, 2 };
/* SC bus OVP base/step: [0]=SC8561/SC8581 (vendor 1/2), [1]=SC8585 (vendor 3) */
static const u32 sc_bus_base[2][3] = {
	{ 14000, 7000, 3500 },
	{ 15000, 7500, 3750 },
};
static const u32 sc_bus_step[2][3] = {
	{ 200, 100, 50 },
	{ 800, 400, 200 },
};
static const u32 sc_bus_max[3] = { 22000, 13300, 5500 };
/* SY6541 bus OVP base/max/step */
static const u32 sy_bus_base[3] = { 15000, 7500, 3750 };
static const u32 sy_bus_max[3]  = { 27000, 13500, 6750 };
static const u32 sy_bus_step[3] = { 800, 400, 200 };

struct sc8581_chip {
	struct device *dev;
	struct i2c_client *client;
	struct mutex lock;
	struct delayed_work irq_work;
	struct delayed_work watchdog_work;
	int irq;
	int irq_gpio;
	int nlpm_gpio;
	bool irq_requested;
	bool irq_wake;
	bool nlpm_requested;
	bool nlpm_high;
	u32 chip_vendor;
	u32 device_id;
	u32 ic_role;
	u32 bat_ovp_th;
	u32 bat_ovp_alarm_th;
	u32 wpc_ovp_th;
	u32 out_ovp_th;
	u32 pmid2_uvp_th;
	u32 pmid2_ovp_th;
	u32 bus_ovp_th[3];
	u32 usb_ovp_th[3];
	u32 bus_ocp_th[3];
	u32 fsw_max;
	u32 fsw_min;
	u32 fsw_step;
	u32 current_mode;
	u32 chg_mode_idx;
	u32 work_mode;
	bool support_reverse;
	bool chip_present;
	bool ovpgate_en;
	bool i2c_is_working;
	bool prot_ok;
	bool base_init_ok;	/* full base init completed without error */
	bool charge_enabled;	/* software shadow of REG_CTRL1 bit7 */
	bool fault_latched;	/* safe-off failure / watchdog / IRQ fault */
	int watchdog_i2c_errors;
	bool last_usb_present;
	bool last_cboot;
	struct dentry *debugfs_dir;
};

#define SC8581_SAFE_OFF_RETRIES	5
#define SC8581_WDT_POLL_MS		1000
#define SC8581_WDT_MAX_I2C_ERRORS	3

static void sc8581_watchdog_work_fn(struct work_struct *work);

static bool read_only_mode = true;
module_param(read_only_mode, bool, 0444);
MODULE_PARM_DESC(read_only_mode, "Strict zero-write read-only mode; probe only reads and runtime writes return -EPERM (default: true)");

static bool enable_charge_pump;
module_param(enable_charge_pump, bool, 0444);
MODULE_PARM_DESC(enable_charge_pump, "Allow enabling/controlling the pump (default: false)");

static int max_ibat_ma = 2000;
module_param(max_ibat_ma, int, 0444);
MODULE_PARM_DESC(max_ibat_ma, "Battery current budget exposed to the framework (default: 2000)");

/* UNVERIFIED: mca_get_hwid_info() is not in the five analysed modules; the
 * original switched the I2C address to 0x6f when hwid platform_version==3 &&
 * hwid_value==0x10004.  This module parameter allows that quirk to be forced.
 */
static bool buck_project;
module_param(buck_project, bool, 0444);
MODULE_PARM_DESC(buck_project, "Use I2C address 0x6f instead of the DT address (default: false)");

static struct sc8581_chip *g_cp;
static DEFINE_MUTEX(g_cp_lock);
static BLOCKING_NOTIFIER_HEAD(g_cp_notifiers);

/* ---------- low level I2C helpers (chip->lock must be held) ---------- */

static int sc8581_read_byte_locked(struct sc8581_chip *chip, u8 reg, u8 *val)
{
	int ret = i2c_smbus_read_byte_data(chip->client, reg);

	if (ret < 0) {
		dev_dbg(chip->dev, "i2c read 0x%02x failed: %d\n", reg, ret);
		return ret;
	}
	*val = (u8)ret;
	return 0;
}

static int sc8581_write_byte_locked(struct sc8581_chip *chip, u8 reg, u8 val)
{
	int ret = i2c_smbus_write_byte_data(chip->client, reg, val);

	if (ret < 0) {
		dev_dbg(chip->dev, "i2c write 0x%02x=0x%02x failed: %d\n", reg, val, ret);
		return ret;
	}
	return 0;
}

static int sc8581_rmw_locked(struct sc8581_chip *chip, u8 reg, u8 mask, u8 val)
{
	u8 old, new;
	int ret;

	ret = sc8581_read_byte_locked(chip, reg, &old);
	if (ret)
		return ret;
	new = (old & (u8)~mask) | (val & mask);
	if (new == old)
		return 0;
	return sc8581_write_byte_locked(chip, reg, new);
}

static bool sc8581_write_allowed(struct sc8581_chip *chip)
{
	if (READ_ONCE(read_only_mode)) {
		dev_warn_ratelimited(chip->dev, "write denied: read_only_mode=1\n");
		return false;
	}
	if (!READ_ONCE(enable_charge_pump)) {
		dev_warn_ratelimited(chip->dev, "write denied: enable_charge_pump=0\n");
		return false;
	}
	return true;
}

/* S-P0-02: every ordinary runtime write API is rejected in strict
 * read-only mode, including output-disable requests.  Only the explicit
 * mipps_cp_force_safe_off() emergency path is exempt. */
static int sc8581_ro_guard(struct sc8581_chip *chip)
{
	if (READ_ONCE(read_only_mode)) {
		dev_warn_ratelimited(chip->dev,
				     "write denied: read_only_mode=1 (use force_safe_off for emergency shutdown)\n");
		return -EPERM;
	}
	return 0;
}

static int sc8581_yield_permission(struct sc8581_chip *chip)
{
	if (READ_ONCE(read_only_mode))
		return -EPERM;
	if (!READ_ONCE(enable_charge_pump))
		return -EPERM;
	dev_warn_ratelimited(chip->dev, "write denied: enable_charge_pump=0\n");
	return -EPERM;
}

/* ---------- validation helpers ---------- */

static int sc8581_calc_bat_code(u32 th, u8 *code)
{
	if (th < 4450)
		th = 4450;
	if (th > 5225)
		return -EINVAL;
	*code = (u8)(((th - 4450) / 25) & 0x1f);
	return 0;
}

static int sc8581_calc_usb_code(struct sc8581_chip *chip, u32 th, u8 *code)
{
	u32 special = (chip->chip_vendor == SC8581_VENDOR_SC8585 ||
		       chip->chip_vendor == SC8581_VENDOR_SY6541) ? 7500 : 6500;

	if (th == special) {
		*code = 0x0f;
		return 0;
	}
	if (th < 11000 || th > 26000)
		return -EINVAL;
	*code = (u8)((th - 11000) / 1000);
	return 0;
}

static int sc8581_calc_bus_ocp_code(struct sc8581_chip *chip, u32 th, u8 *code)
{
	u32 base, step, c;

	if (chip->chip_vendor == SC8581_VENDOR_SC8585 ||
	    chip->chip_vendor == SC8581_VENDOR_SY6541) {
		base = 2100;
		step = 150;
	} else {
		base = 2500;
		step = 125;
	}
	if (th < base)
		th = base;
	c = (th - base) / step;
	if (c > 31)
		return -EINVAL;
	*code = (u8)c;
	return 0;
}

static int sc8581_calc_bus_ovp_code(struct sc8581_chip *chip, u32 idx, u32 th,
				    u8 *code, u8 *mask)
{
	u32 base, max, step, c;

	if (idx > 2)
		return -EINVAL;
	if (chip->chip_vendor == SC8581_VENDOR_SY6541) {
		base = sy_bus_base[idx];
		max = sy_bus_max[idx];
		step = sy_bus_step[idx];
		*mask = 0xfc;
	} else {
		int sel = (chip->chip_vendor == SC8581_VENDOR_SC8585) ? 1 : 0;

		base = sc_bus_base[sel][idx];
		max = sc_bus_max[idx];
		step = sc_bus_step[sel][idx];
		*mask = (chip->chip_vendor == SC8581_VENDOR_SC8585) ? 0x3c : 0xfc;
	}
	if (th < base)
		th = base;
	if (th > max)
		th = max;
	c = (th - base) / step;
	if (c > 63 || (c << 2) > 0xff)
		return -EINVAL;
	*code = (u8)c;
	return 0;
}

static int sc8581_calc_out_code(u32 th, u8 *code)
{
	if (th < 4800)
		th = 4800;
	if (th > 5400)
		return -EINVAL;
	*code = (u8)(((th - 4800) / 200) & 0x03);
	return 0;
}

static int sc8581_calc_pmid2_uvp_code(struct sc8581_chip *chip, u32 th, u8 *code)
{
	if (chip->chip_vendor == SC8581_VENDOR_SC8585) {
		*code = (th < 8) ? 0 : 5;
		return 0;
	}
	if (th < 100)
		th = 100;
	if (th > 450)
		return -EINVAL;
	*code = (u8)(((th - 100) / 50) & 0x07);
	return 0;
}

static int sc8581_calc_pmid2_ovp_code(u32 th, u8 *code)
{
	if (th < 200)
		th = 200;
	if (th > 900)
		return -EINVAL;
	*code = (u8)(((th - 200) / 100) & 0x07);
	return 0;
}

#define REG_SY_28		0x28

/* ---------- device tree, detection and GPIO ---------- */

static int sc8581_parse_dt(struct sc8581_chip *chip)
{
	struct device_node *np = chip->dev->of_node;
	int ret;

	if (!np) {
		dev_err(chip->dev, "no device tree node\n");
		return -ENODEV;
	}

	if (of_property_read_u32(np, "ic_role", &chip->ic_role))
		chip->ic_role = 0;

	chip->bat_ovp_th = 4500;
	of_property_read_u32(np, "bat-ovp-threshold", &chip->bat_ovp_th);
	chip->bat_ovp_alarm_th = 4400;
	of_property_read_u32(np, "bat-ovp-alarm-threshold", &chip->bat_ovp_alarm_th);
	chip->wpc_ovp_th = 22000;
	of_property_read_u32(np, "wpc-ovp-threshold", &chip->wpc_ovp_th);
	chip->out_ovp_th = 5000;
	of_property_read_u32(np, "out-ovp-threshold", &chip->out_ovp_th);
	chip->pmid2_uvp_th = 100;
	of_property_read_u32(np, "pmid2-uvp-threshold", &chip->pmid2_uvp_th);
	chip->pmid2_ovp_th = 600;
	of_property_read_u32(np, "pmid2-ovp-threshold", &chip->pmid2_ovp_th);

	ret = of_property_read_u32_array(np, "bus-ovp-threshold", chip->bus_ovp_th, 3);
	if (ret) {
		dev_err(chip->dev, "missing bus-ovp-threshold: %d\n", ret);
		return -EINVAL;
	}
	ret = of_property_read_u32_array(np, "usb-ovp-threshold", chip->usb_ovp_th, 3);
	if (ret) {
		dev_err(chip->dev, "missing usb-ovp-threshold: %d\n", ret);
		return -EINVAL;
	}
	ret = of_property_read_u32_array(np, "bus-ocp-threshold", chip->bus_ocp_th, 3);
	if (ret) {
		dev_err(chip->dev, "missing bus-ocp-threshold: %d\n", ret);
		return -EINVAL;
	}

	chip->support_reverse = of_property_read_bool(np, "support_reverse_quick_charge");

	chip->irq_gpio = of_get_named_gpio(np, "cp-int", 0);
	if (chip->irq_gpio < 0) {
		dev_err(chip->dev, "missing/invalid cp-int gpio: %d\n", chip->irq_gpio);
		return -EINVAL;
	}
	chip->nlpm_gpio = of_get_named_gpio(np, "cp-nlpm-gpio", 0);
	if (chip->nlpm_gpio < 0)
		dev_warn(chip->dev, "missing/invalid cp-nlpm-gpio: %d\n", chip->nlpm_gpio);

	return 0;
}

static void sc8581_nlpm_drive(struct sc8581_chip *chip, bool high)
{
	int ret;

	if (chip->ic_role != 0 || chip->nlpm_gpio < 0 || !chip->nlpm_requested)
		return;
	ret = gpiod_direction_output_raw(gpio_to_desc(chip->nlpm_gpio),
					 high ? 1 : 0);
	if (ret) {
		dev_err(chip->dev, "unable to set nlpm gpio %s: %d\n",
			high ? "high" : "low", ret);
		return;
	}
	chip->nlpm_high = high;
}

/* R-P1-02: strict read-only probe intentionally does not request the NLPM
 * GPIO.  The explicit emergency path may still need the hardware fallback,
 * so request it on demand (managed by devm) before driving it low. */
static int sc8581_nlpm_ensure_requested(struct sc8581_chip *chip)
{
	int ret;

	if (chip->ic_role != 0 || chip->nlpm_gpio < 0)
		return 0;
	if (chip->nlpm_requested)
		return 0;
	ret = devm_gpio_request_one(chip->dev, chip->nlpm_gpio, 0,
				   dev_name(chip->dev));
	if (ret) {
		dev_err(chip->dev, "force safe off: unable to request nlpm gpio %d: %d\n",
			chip->nlpm_gpio, ret);
		return ret;
	}
	chip->nlpm_requested = true;
	return 0;
}

static int sc8581_setup_nlpm(struct sc8581_chip *chip)
{
	int ret;

	if (chip->ic_role != 0 || chip->nlpm_gpio < 0)
		return 0;
	ret = devm_gpio_request_one(chip->dev, chip->nlpm_gpio, 0,
				   dev_name(chip->dev));
	if (ret) {
		dev_warn(chip->dev, "unable to request nlpm gpio %d: %d\n", chip->nlpm_gpio, ret);
		return ret;
	}
	chip->nlpm_requested = true;
	sc8581_nlpm_drive(chip, true);
	msleep(400);
	return 0;
}

static int sc8581_setup_irq_gpio(struct sc8581_chip *chip)
{
	int ret;

	ret = devm_gpio_request_one(chip->dev, chip->irq_gpio, 0,
				   dev_name(chip->dev));
	if (ret) {
		dev_err(chip->dev, "unable to request cp-int gpio %d: %d\n", chip->irq_gpio, ret);
		return ret;
	}
	chip->irq = gpiod_to_irq(gpio_to_desc(chip->irq_gpio));
	if (chip->irq < 0) {
		dev_err(chip->dev, "unable to map cp-int gpio to irq: %d\n", chip->irq);
		return chip->irq;
	}
	return 0;
}

static int sc8581_detect_locked(struct sc8581_chip *chip)
{
	int ret = -EIO;
	u8 id = 0;
	int i;

	for (i = 0; i < 5; i++) {
		ret = i2c_smbus_read_byte_data(chip->client, REG_DEVICE_ID);
		if (ret >= 0) {
			id = (u8)ret;
			break;
		}
		if (i < 4)
			msleep(100);
	}
	if (ret < 0) {
		dev_err(chip->dev, "failed to read device id from 0x%02x: %d\n",
			REG_DEVICE_ID, ret);
		return ret;
	}
	switch (id) {
	case 0x61:
		chip->chip_vendor = SC8581_VENDOR_SC8561;
		break;
	case 0x81:
		chip->chip_vendor = SC8581_VENDOR_SC8581;
		break;
	case 0x85:
		chip->chip_vendor = SC8581_VENDOR_SC8585;
		break;
	case 0x46:
		chip->chip_vendor = SC8581_VENDOR_SY6541;
		break;
	default:
		dev_err(chip->dev, "invalid device id 0x%02x\n", id);
		return -ENODEV;
	}
	chip->device_id = id;
	dev_info(chip->dev, "detected device id 0x%02x, vendor %u\n", id, chip->chip_vendor);
	return 0;
}

/* ---------- protection programming and read-back verification ---------- */

static int sc8581_set_key_locked(struct sc8581_chip *chip, bool enable)
{
	static const u8 seq[] = { 0x44, 0x41, 0x47, 0x41, 0x4d, 0x41 };
	u8 val;
	int i, j, ret;

	for (i = 0; i < 10; i++) {
		ret = sc8581_read_byte_locked(chip, REG_KEY, &val);
		if (ret)
			return ret;
		if ((val & 1) == (enable ? 1 : 0)) {
			dev_dbg(chip->dev, "%s key mode\n", enable ? "enter" : "exit");
			return 0;
		}
		for (j = 0; j < ARRAY_SIZE(seq); j++) {
			ret = sc8581_write_byte_locked(chip, REG_KEY, seq[j]);
			if (ret)
				return ret;
		}
	}
	dev_warn(chip->dev, "failed to %s key mode\n", enable ? "enter" : "exit");
	return -EIO;
}

static int sc8581_enable_busucp_locked(struct sc8581_chip *chip, bool enable)
{
	int ret;

	/* Bits 7, 1 and 3 are active-low UCP controls in the original driver. */
	ret = sc8581_rmw_locked(chip, REG_BUS_UCP, 0x80, enable ? 0x00 : 0x80);
	if (ret)
		return ret;
	ret = sc8581_rmw_locked(chip, REG_BUS_UCP, 0x02, enable ? 0x00 : 0x02);
	if (ret)
		return ret;
	return sc8581_rmw_locked(chip, REG_BUS_UCP, 0x08, enable ? 0x00 : 0x08);
}

static void sc8581_set_fsw_constants(struct sc8581_chip *chip)
{
	switch (chip->chip_vendor) {
	case SC8581_VENDOR_SC8585:
		chip->fsw_max = 1080;
		chip->fsw_min = 180;
		chip->fsw_step = 60;
		break;
	case SC8581_VENDOR_SY6541:
		chip->fsw_max = 1050;
		chip->fsw_min = 300;
		chip->fsw_step = 50;
		break;
	default:
		chip->fsw_max = 1075;
		chip->fsw_min = 300;
		chip->fsw_step = 25;
		break;
	}
}

static int sc8581_prot_write(struct sc8581_chip *chip, u8 reg, u8 mask, u8 val,
			     const char *what)
{
	int ret = sc8581_rmw_locked(chip, reg, mask, val);

	if (ret) {
		dev_err(chip->dev, "%s: write reg 0x%02x failed: %d\n", what, reg, ret);
		chip->prot_ok = false;
	}
	return ret;
}

static bool sc8581_prot_check(struct sc8581_chip *chip, u8 reg, u8 mask,
			      u8 expected, const char *what)
{
	u8 val;
	int ret;

	ret = sc8581_read_byte_locked(chip, reg, &val);
	if (ret) {
		dev_err(chip->dev, "%s: read-back reg 0x%02x failed: %d\n", what, reg, ret);
		chip->prot_ok = false;
		return false;
	}
	if ((val & mask) != (expected & mask)) {
		dev_err(chip->dev, "%s: reg 0x%02x read-back 0x%02x, expected 0x%02x (mask 0x%02x)\n",
			what, reg, val, expected & mask, mask);
		chip->prot_ok = false;
		return false;
	}
	return true;
}

/*
 * Program every hardware protection threshold for one operation mode, then
 * read every written field back from the chip and compare.  Callers must have
 * already verified read_only_mode=0 (probe or a guarded runtime write API);
 * this never enables the charge pump.
 */
static int sc8581_program_protections_locked(struct sc8581_chip *chip, u32 mode)
{
	u32 chg_idx, work_mode, bus_idx;
	u8 bat_code, alarm_code = 0, bus_code, bus_mask, usb_code, wpc_code;
	u8 ocp_code, out_code, uvp_code = 0, ovp_code = 0;
	u8 irq_mask;
	bool is_sy = (chip->chip_vendor == SC8581_VENDOR_SY6541);
	bool ok = true;
	int ret;

	if (mode > 7) {
		dev_err(chip->dev, "operation mode %u out of range\n", mode);
		return -EINVAL;
	}
	chg_idx = sc8581_chg_mode_tbl[mode];
	work_mode = sc8581_work_mode_tbl[mode];
	bus_idx = sc8581_bus_idx_tbl[mode];

	ret = sc8581_calc_bat_code(chip->bat_ovp_th, &bat_code);
	if (ret) {
		dev_err(chip->dev, "invalid bat-ovp-threshold %u\n", chip->bat_ovp_th);
		return -EINVAL;
	}
	ret = sc8581_calc_bus_ovp_code(chip, bus_idx, chip->bus_ovp_th[bus_idx],
				       &bus_code, &bus_mask);
	if (ret) {
		dev_err(chip->dev, "invalid bus-ovp-threshold[%u] %u\n", bus_idx,
			chip->bus_ovp_th[bus_idx]);
		return -EINVAL;
	}
	ret = sc8581_calc_usb_code(chip, chip->usb_ovp_th[bus_idx], &usb_code);
	if (ret) {
		dev_err(chip->dev, "invalid usb-ovp-threshold[%u] %u\n", bus_idx,
			chip->usb_ovp_th[bus_idx]);
		return -EINVAL;
	}
	ret = sc8581_calc_usb_code(chip, chip->wpc_ovp_th, &wpc_code);
	if (ret) {
		dev_err(chip->dev, "invalid wpc-ovp-threshold %u\n", chip->wpc_ovp_th);
		return -EINVAL;
	}
	ret = sc8581_calc_bus_ocp_code(chip, chip->bus_ocp_th[bus_idx], &ocp_code);
	if (ret) {
		dev_err(chip->dev, "invalid bus-ocp-threshold[%u] %u\n", bus_idx,
			chip->bus_ocp_th[bus_idx]);
		return -EINVAL;
	}
	ret = sc8581_calc_out_code(chip->out_ovp_th, &out_code);
	if (ret) {
		dev_err(chip->dev, "invalid out-ovp-threshold %u\n", chip->out_ovp_th);
		return -EINVAL;
	}
	if (!is_sy) {
		ret = sc8581_calc_bat_code(chip->bat_ovp_alarm_th, &alarm_code);
		if (ret) {
			dev_err(chip->dev, "invalid bat-ovp-alarm-threshold %u\n",
				chip->bat_ovp_alarm_th);
			return -EINVAL;
		}
		ret = sc8581_calc_pmid2_uvp_code(chip, chip->pmid2_uvp_th, &uvp_code);
		if (ret) {
			dev_err(chip->dev, "invalid pmid2-uvp-threshold %u\n",
				chip->pmid2_uvp_th);
			return -EINVAL;
		}
		ret = sc8581_calc_pmid2_ovp_code(chip->pmid2_ovp_th, &ovp_code);
		if (ret) {
			dev_err(chip->dev, "invalid pmid2-ovp-threshold %u\n",
				chip->pmid2_ovp_th);
			return -EINVAL;
		}
	}

	chip->prot_ok = false;

	/* VBAT OVP / alarm */
	ret = sc8581_prot_write(chip, REG_VBAT_OVP, 0x9f, bat_code, "VBAT_OVP");
	if (ret)
		return ret;
	if (!is_sy) {
		ret = sc8581_prot_write(chip, REG_VBAT_ALARM, 0x9f, alarm_code,
					"VBAT_ALARM");
		if (ret)
			return ret;
		ret = sc8581_prot_write(chip, REG_ALARM_MASK, 0x80, 0x00,
					"ALARM_MASK");
		if (ret)
			return ret;
	}

	/* IBAT OCP configuration bits */
	if (is_sy) {
		ret = sc8581_prot_write(chip, REG_IBAT_OCP, 0x0f, 0x04, "IBAT_OCP_CFG");
		if (ret)
			return ret;
	} else if (chip->chip_vendor != SC8581_VENDOR_SC8585) {
		/* original: reg |= 0x80, then (reg & 0xF0) | 4 */
		ret = sc8581_prot_write(chip, REG_IBAT_OCP, 0x8f, 0x84, "IBAT_OCP_CFG");
		if (ret)
			return ret;
	}

	/* BUS OCP, BUS UCP */
	ret = sc8581_prot_write(chip, REG_BUS_OCP, 0x9f, ocp_code, "BUS_OCP");
	if (ret)
		return ret;
	ret = sc8581_enable_busucp_locked(chip, true);
	if (ret) {
		dev_err(chip->dev, "BUS_UCP programming failed: %d\n", ret);
		chip->prot_ok = false;
		return ret;
	}

	/* BUS OVP + OUT OVP share register 0x05 */
	ret = sc8581_prot_write(chip, REG_BUS_OVP, bus_mask,
				(u8)((bus_code << 2) & bus_mask), "BUS_OVP");
	if (ret)
		return ret;
	ret = sc8581_prot_write(chip, REG_BUS_OVP, 0x03, out_code, "OUT_OVP");
	if (ret)
		return ret;

	/* USB OVP, WPC OVP */
	ret = sc8581_prot_write(chip, REG_VUSB_OVP, 0x0f, usb_code, "VUSB_OVP");
	if (ret)
		return ret;
	ret = sc8581_prot_write(chip, REG_VWPC_OVP, 0x0f, wpc_code, "VWPC_OVP");
	if (ret)
		return ret;

	if (!is_sy) {
		ret = sc8581_prot_write(chip, REG_PMID2_UVP, 0x87, uvp_code,
					"PMID2_UVP");
		if (ret)
			return ret;
		ret = sc8581_prot_write(chip, REG_PMID2_OVP, 0x87, ovp_code,
					"PMID2_OVP");
		if (ret)
			return ret;
		/* UNVERIFIED: reg 0x84 semantics are undocumented; original writes
		 * 3 through key mode only for SC8585 with reverse charging. */
		if (chip->chip_vendor == SC8581_VENDOR_SC8585 &&
		    chip->support_reverse) {
			ret = sc8581_set_key_locked(chip, true);
			if (ret) {
				dev_warn(chip->dev, "reverse UVP key mode failed: %d\n", ret);
			} else {
				ret = sc8581_write_byte_locked(chip, REG_CFG_84, 0x03);
				if (ret)
					dev_warn(chip->dev, "reg 0x84 write failed: %d\n", ret);
				ret = sc8581_set_key_locked(chip, false);
				if (ret)
					dev_warn(chip->dev, "exit key mode failed: %d\n", ret);
			}
		}
	}

	/* Operation mode field (threshold profile selection, not an enable) */
	ret = sc8581_prot_write(chip, REG_MODE, 0x07, (u8)work_mode, "MODE");
	if (ret)
		return ret;

	if (is_sy) {
		if (work_mode == 0) {
			ret = sc8581_prot_write(chip, REG_SY_CFG_F3, 0x08, 0x00,
						"SY_CFG_F3");
			if (ret)
				return ret;
		} else if (work_mode <= 2) {
			ret = sc8581_prot_write(chip, REG_SY_CFG_F3, 0x08, 0x08,
						"SY_CFG_F3");
			if (ret)
				return ret;
		}
	}

	/* Interrupt mask: the original clears all masks except bits 1/2 on
	 * SC8585 and SY6541 (0x16 & 0x06), and every bit on SC8561/SC8581. */
	ret = sc8581_read_byte_locked(chip, REG_IRQ_MASK, &irq_mask);
	if (ret) {
		dev_err(chip->dev, "IRQ_MASK read failed: %d\n", ret);
		chip->prot_ok = false;
		return ret;
	}
	irq_mask &= (is_sy || chip->chip_vendor == SC8581_VENDOR_SC8585) ? 0x06 : 0x00;
	ret = sc8581_write_byte_locked(chip, REG_IRQ_MASK, irq_mask);
	if (ret) {
		dev_err(chip->dev, "IRQ_MASK write failed: %d\n", ret);
		chip->prot_ok = false;
		return ret;
	}

	/* Read back every protection field. */
	ok &= sc8581_prot_check(chip, REG_VBAT_OVP, 0x9f, bat_code, "VBAT_OVP");
	ok &= sc8581_prot_check(chip, REG_BUS_OCP, 0x9f, ocp_code, "BUS_OCP");
	ok &= sc8581_prot_check(chip, REG_BUS_UCP, 0x8a, 0x00, "BUS_UCP");
	ok &= sc8581_prot_check(chip, REG_BUS_OVP, bus_mask,
				(u8)((bus_code << 2) & bus_mask), "BUS_OVP");
	ok &= sc8581_prot_check(chip, REG_BUS_OVP, 0x03, out_code, "OUT_OVP");
	ok &= sc8581_prot_check(chip, REG_VUSB_OVP, 0x0f, usb_code, "VUSB_OVP");
	ok &= sc8581_prot_check(chip, REG_VWPC_OVP, 0x0f, wpc_code, "VWPC_OVP");
	ok &= sc8581_prot_check(chip, REG_MODE, 0x07, (u8)work_mode, "MODE");
	if (is_sy) {
		ok &= sc8581_prot_check(chip, REG_IBAT_OCP, 0x0f, 0x04,
					"IBAT_OCP_CFG");
		if (work_mode == 0)
			ok &= sc8581_prot_check(chip, REG_SY_CFG_F3, 0x08, 0x00,
						"SY_CFG_F3");
		else if (work_mode <= 2)
			ok &= sc8581_prot_check(chip, REG_SY_CFG_F3, 0x08, 0x08,
						"SY_CFG_F3");
		ok &= sc8581_prot_check(chip, REG_IRQ_MASK, 0xf9, 0x00,
					"IRQ_MASK");
	} else {
		ok &= sc8581_prot_check(chip, REG_VBAT_ALARM, 0x9f, alarm_code,
					"VBAT_ALARM");
		ok &= sc8581_prot_check(chip, REG_ALARM_MASK, 0x80, 0x00,
					"ALARM_MASK");
		if (chip->chip_vendor != SC8581_VENDOR_SC8585)
			ok &= sc8581_prot_check(chip, REG_IBAT_OCP, 0x8f, 0x84,
						"IBAT_OCP_CFG");
		ok &= sc8581_prot_check(chip, REG_PMID2_OVP, 0x87, ovp_code,
					"PMID2_OVP");
		ok &= sc8581_prot_check(chip, REG_PMID2_UVP, 0x87, uvp_code,
					"PMID2_UVP");
		ok &= sc8581_prot_check(chip, REG_IRQ_MASK,
					(chip->chip_vendor == SC8581_VENDOR_SC8585) ?
					0xf9 : 0xff, 0x00, "IRQ_MASK");
	}
	if (!ok) {
		dev_err(chip->dev, "protection read-back verification FAILED\n");
		chip->prot_ok = false;
		return -EIO;
	}
	chip->prot_ok = true;
	chip->current_mode = mode;
	chip->chg_mode_idx = chg_idx;
	chip->work_mode = work_mode;
	dev_info(chip->dev, "protections programmed and verified (mode %u, vendor %u)\n",
		 mode, chip->chip_vendor);
	return 0;
}

static int sc8581_disable_outputs_locked(struct sc8581_chip *chip)
{
	u8 ctrl;
	int attempt, i, ret, last_ret = 0;
	bool verified;

	/* S-P0-03: clear REG_CTRL1 bit7 (charge), bit6 (QB), bit5 (ACDRV),
	 * bit4 (WPC gate) and bit3 (OVPGATE), retrying transient I2C
	 * failures and requiring two consecutive clean read-backs. */
	for (attempt = 0; attempt < SC8581_SAFE_OFF_RETRIES; attempt++) {
		ret = sc8581_read_byte_locked(chip, REG_CTRL1, &ctrl);
		if (ret) {
			last_ret = ret;
			dev_warn(chip->dev,
				 "disable outputs: read attempt %d failed: %d\n",
				 attempt + 1, ret);
			msleep(5);
			continue;
		}
		if (ctrl & 0xf8) {
			ret = sc8581_write_byte_locked(chip, REG_CTRL1,
						      ctrl & ~0xf8);
			if (ret) {
				last_ret = ret;
				dev_warn(chip->dev,
					 "disable outputs: write attempt %d failed: %d\n",
					 attempt + 1, ret);
				msleep(5);
				continue;
			}
		}
		verified = true;
		for (i = 0; i < 2; i++) {
			ret = sc8581_read_byte_locked(chip, REG_CTRL1, &ctrl);
			if (ret || (ctrl & 0xf8)) {
				last_ret = ret ? ret : -EIO;
				verified = false;
				break;
			}
		}
		if (verified) {
			chip->ovpgate_en = false;
			chip->charge_enabled = false;
			return 0;
		}
		dev_warn(chip->dev,
			 "disable outputs: read-back not clean (attempt %d, ctrl=0x%02x)\n",
			 attempt + 1, ctrl);
		msleep(5);
	}
	dev_err(chip->dev,
		"failed to disable outputs: CTRL1 bits7:3 not all clear (%d)\n",
		last_ret);
	chip->ovpgate_en = false;
	chip->fault_latched = true;
	return last_ret ? last_ret : -EIO;
}

static int sc8581_disable_adc_locked(struct sc8581_chip *chip)
{
	int attempt, ret, last_ret = 0;

	for (attempt = 0; attempt < 3; attempt++) {
		ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x80, 0x00);
		if (!ret)
			return 0;
		last_ret = ret;
		msleep(5);
	}
	dev_err(chip->dev, "failed to disable ADC: %d\n", last_ret);
	return last_ret;
}

static int sc8581_safe_off_locked(struct sc8581_chip *chip)
{
	int ret, adc_ret;

	ret = sc8581_disable_outputs_locked(chip);
	adc_ret = sc8581_disable_adc_locked(chip);
	if (adc_ret && !ret)
		ret = adc_ret;
	/* NLPM low is the last-resort hardware fallback even when an I2C
	 * disable failed. */
	sc8581_nlpm_drive(chip, false);
	if (ret)
		chip->fault_latched = true;
	return ret;
}

/* Explicit emergency path (S-P0-02): latch the fault and shut every output
 * down.  Ordinary write APIs never call this function implicitly. */
static int sc8581_force_safe_off_locked(struct sc8581_chip *chip)
{
	int nlpm_ret, ret;

	chip->fault_latched = true;
	nlpm_ret = sc8581_nlpm_ensure_requested(chip);
	ret = sc8581_safe_off_locked(chip);
	if (ret)
		return ret;
	return nlpm_ret;
}

static void sc8581_fault_shutdown_locked(struct sc8581_chip *chip,
					 const char *reason)
{
	int ret;

	dev_err(chip->dev, "fault shutdown: %s\n", reason);
	chip->fault_latched = true;
	ret = sc8581_safe_off_locked(chip);
	if (ret)
		dev_err(chip->dev, "fault shutdown: safe off failed: %d\n", ret);
}

static void sc8581_probe_error_cleanup(struct sc8581_chip *chip)
{
	int ret;

	mutex_lock(&chip->lock);
	ret = sc8581_safe_off_locked(chip);
	mutex_unlock(&chip->lock);
	if (ret)
		dev_err(chip->dev, "probe cleanup: safe off failed: %d\n", ret);
}

static int sc8581_set_fsw_locked(struct sc8581_chip *chip, u32 fsw)
{
	u32 clamped, code;
	u8 val;
	int ret;

	if (!chip->fsw_step)
		return -EINVAL;
	clamped = clamp(fsw, chip->fsw_min, chip->fsw_max);
	code = (clamped - chip->fsw_min) / chip->fsw_step;
	if (chip->chip_vendor == SC8581_VENDOR_SY6541) {
		ret = sc8581_rmw_locked(chip, REG_SY_28, 0x03, 0x03);
		if (ret)
			return ret;
		ret = sc8581_rmw_locked(chip, REG_FSW, 0x78,
					(u8)((code & 0x0f) << 3));
		if (ret)
			return ret;
		ret = sc8581_rmw_locked(chip, REG_SY_28, 0x03, 0x01);
		if (ret)
			return ret;
		ret = sc8581_read_byte_locked(chip, REG_SY_28, &val);
		if (ret)
			return ret;
		if ((val & 0x03) != 0x01) {
			dev_err(chip->dev, "SY FSW unlock sequence failed (0x28=0x%02x)\n",
				val);
			return -EIO;
		}
	} else if (chip->chip_vendor == SC8581_VENDOR_SC8585) {
		ret = sc8581_rmw_locked(chip, REG_FSW, 0x78,
					(u8)((code & 0x0f) << 3));
		if (ret)
			return ret;
	} else {
		ret = sc8581_rmw_locked(chip, REG_FSW, 0xf8,
					(u8)((code & 0x1f) << 3));
		if (ret)
			return ret;
	}

	ret = sc8581_read_byte_locked(chip, REG_FSW, &val);
	if (ret)
		return ret;
	if (chip->chip_vendor == SC8581_VENDOR_SC8585 ||
	    chip->chip_vendor == SC8581_VENDOR_SY6541)
		val &= 0x78;
	else
		val &= 0xf8;
	if ((val >> 3) != code) {
		dev_err(chip->dev, "FSW read-back mismatch: wrote %u, read %u\n",
			code, val >> 3);
		return -EIO;
	}
	return 0;
}

/* Full original init sequence (only when both safety switches are open).
 * Deviation: register 0x0B bits 5:3 (ACDRV/WPC/OVPGATE) are never set during
 * probe; those gates are only enabled through the explicit API calls. */
static int sc8581_base_init_locked(struct sc8581_chip *chip)
{
	bool is_sy = (chip->chip_vendor == SC8581_VENDOR_SY6541);
	int ret;

	chip->base_init_ok = false;
	if (!sc8581_write_allowed(chip))
		return -EPERM;
	if (is_sy) {
		ret = sc8581_rmw_locked(chip, REG_MODE, 0x08, 0x08);
		if (ret) {
			dev_err(chip->dev, "base init mode bit3: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_TIMEOUT, 0x38, 0x28);
		if (ret) {
			dev_err(chip->dev, "base init timeout: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_BUS_UCP, 0x30, 0x10);
		if (ret) {
			dev_err(chip->dev, "base init busucp cfg: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_VUSB_OVP, 0x80, 0x80);
		if (ret) {
			dev_err(chip->dev, "base init usb ovp cfg: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x40, 0x00);
		if (!ret)
			ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x01, 0x00);
		if (!ret)
			ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x80, 0x00);
		if (ret) {
			dev_err(chip->dev, "base init adc ctrl: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_SY_CFG_F6, 0x20, 0x20);
		if (ret) {
			dev_err(chip->dev, "base init sy f6: %d\n", ret);
			return ret;
		}
	} else {
		ret = sc8581_rmw_locked(chip, REG_MODE, 0x88, 0x08);
		if (ret) {
			dev_err(chip->dev, "base init mode: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_TIMEOUT, 0x38, 0x28);
		if (ret) {
			dev_err(chip->dev, "base init timeout: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_BUS_UCP, 0x30, 0x10);
		if (ret) {
			dev_err(chip->dev, "base init busucp cfg: %d\n", ret);
			return ret;
		}
		if (chip->chip_vendor != SC8581_VENDOR_SC8585) {
			ret = sc8581_rmw_locked(chip, REG_CFG_7C, 0x08, 0x08);
			if (!ret)
				ret = sc8581_rmw_locked(chip, REG_MODE, 0x10, 0x00);
			if (!ret)
				ret = sc8581_rmw_locked(chip, REG_CFG_70, 0x08, 0x00);
			if (ret) {
				dev_err(chip->dev, "base init vendor cfg: %d\n", ret);
				return ret;
			}
		}
		ret = sc8581_rmw_locked(chip, REG_FSW, 0x03, 0x03);
		if (ret) {
			dev_err(chip->dev, "base init fsw unlock: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_VUSB_OVP, 0x80, 0x00);
		if (ret) {
			dev_err(chip->dev, "base init usb ovp cfg: %d\n", ret);
			return ret;
		}
		ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x40, 0x00);
		if (!ret)
			ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x01, 0x00);
		if (!ret)
			ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x80, 0x00);
		if (ret) {
			dev_err(chip->dev, "base init adc ctrl: %d\n", ret);
			return ret;
		}
		if (chip->chip_vendor == SC8581_VENDOR_SC8581) {
			ret = sc8581_rmw_locked(chip, REG_OVPGATE_STATUS, 0x20, 0x20);
			if (!ret)
				ret = sc8581_rmw_locked(chip, REG_CFG_7C, 0x01, 0x01);
			if (ret) {
				dev_err(chip->dev, "base init vendor2 cfg: %d\n", ret);
				return ret;
			}
		}
		if (chip->chip_vendor == SC8581_VENDOR_SC8585) {
			ret = sc8581_write_byte_locked(chip, REG_SC8585_CFG, 0x82);
			if (ret) {
				dev_err(chip->dev, "base init 0x42: %d\n", ret);
				return ret;
			}
		}
	}
	ret = sc8581_set_fsw_locked(chip, 600);
	if (ret) {
		dev_err(chip->dev, "base init set_fsw(600): %d\n", ret);
		return ret;
	}
	chip->base_init_ok = true;
	dev_info(chip->dev, "full base init sequence completed\n");
	return 0;
}

static int sc8581_verify_bit_locked(struct sc8581_chip *chip, u8 reg, u8 mask,
				    u8 expected, const char *what)
{
	u8 val;
	int ret;

	ret = sc8581_read_byte_locked(chip, reg, &val);
	if (ret) {
		dev_err(chip->dev, "%s: read reg 0x%02x failed: %d\n", what, reg, ret);
		return ret;
	}
	if ((val & mask) != (expected & mask)) {
		dev_err(chip->dev, "%s: reg 0x%02x=0x%02x, expected 0x%02x (mask 0x%02x)\n",
			what, reg, val, expected & mask, mask);
		return -EIO;
	}
	return 0;
}

/* S-P1-01: one gate for every path that can turn an output on.  Read-only
 * and write permission errors keep their -EPERM contract; an unsafe chip
 * state (failed protection programming, failed base init or a latched fault)
 * refuses with -EIO.  Disable paths are not gated so emergency shutdown and
 * normal teardown still work. */
static int sc8581_enable_gate_locked(struct sc8581_chip *chip, const char *what)
{
	if (READ_ONCE(read_only_mode))
		return -EPERM;
	if (!sc8581_write_allowed(chip))
		return -EPERM;
	if (chip->fault_latched || !chip->prot_ok || !chip->base_init_ok) {
		dev_err(chip->dev,
			"%s enable refused: fault=%d prot_ok=%d base_init_ok=%d\n",
			what, chip->fault_latched, chip->prot_ok,
			chip->base_init_ok);
		return -EIO;
	}
	return 0;
}

static int sc8581_enable_charge_locked(struct sc8581_chip *chip, bool enable)
{
	u8 val;
	int ret;

	if (READ_ONCE(read_only_mode))
		return -EPERM;
	if (enable) {
		ret = sc8581_enable_gate_locked(chip, "charge");
		if (ret)
			return ret;
	}
	if (enable && chip->chip_vendor == SC8581_VENDOR_SY6541) {
		ret = sc8581_read_byte_locked(chip, REG_SY_CFG_F6, &val);
		if (ret)
			return ret;
		if (val != 0x20) {
			dev_err(chip->dev, "SY6541 reg 0xf6=0x%02x, charge enable refused\n", val);
			return -EIO;
		}
	}
	ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x80, enable ? 0x80 : 0x00);
	if (ret)
		return ret;
	ret = sc8581_verify_bit_locked(chip, REG_CTRL1, 0x80,
				      enable ? 0x80 : 0x00, "charge enable");
	if (ret) {
		if (enable) {
			sc8581_rmw_locked(chip, REG_CTRL1, 0x80, 0x00);
			chip->charge_enabled = false;
		}
		return ret;
	}
	chip->charge_enabled = enable;
	if (enable)
		schedule_delayed_work(&chip->watchdog_work,
				      msecs_to_jiffies(SC8581_WDT_POLL_MS));
	else
		cancel_delayed_work(&chip->watchdog_work);
	dev_info(chip->dev, "%s charge pump\n", enable ? "enabled" : "disabled");
	return 0;
}

static int sc8581_get_charge_enable_locked(struct sc8581_chip *chip, bool *enabled)
{
	u8 val;
	int ret;

	if (chip->chip_vendor == SC8581_VENDOR_SY6541) {
		ret = sc8581_read_byte_locked(chip, REG_STATUS_A, &val);
		if (ret)
			return ret;
		*enabled = !!(val & 0x02);
	} else {
		ret = sc8581_read_byte_locked(chip, REG_CTRL1, &val);
		if (ret)
			return ret;
		*enabled = !!(val & 0x80);
	}
	return 0;
}

static int sc8581_get_mode_locked(struct sc8581_chip *chip, u32 *mode)
{
	u8 val;
	int ret = sc8581_read_byte_locked(chip, REG_MODE, &val);

	if (ret)
		return ret;
	*mode = val & 0x07;
	return 0;
}

static int sc8581_get_fsw_locked(struct sc8581_chip *chip, u32 *fsw)
{
	u8 val;
	u32 code;
	int ret;

	ret = sc8581_read_byte_locked(chip, REG_FSW, &val);
	if (ret)
		return ret;
	if (chip->chip_vendor == SC8581_VENDOR_SC8585 ||
	    chip->chip_vendor == SC8581_VENDOR_SY6541)
		code = (val >> 3) & 0x0f;
	else
		code = (val >> 3) & 0x1f;
	*fsw = chip->fsw_min + code * chip->fsw_step;
	return 0;
}

static int sc8581_enable_adc_locked(struct sc8581_chip *chip, bool enable)
{
	int ret;

	if (enable && !sc8581_write_allowed(chip))
		return -EPERM;
	ret = sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x80, enable ? 0x80 : 0x00);
	if (ret)
		return ret;
	return sc8581_verify_bit_locked(chip, REG_ADC_CTRL, 0x80,
					enable ? 0x80 : 0x00, "ADC enable");
}

static int sc8581_read_adc_locked(struct sc8581_chip *chip, u32 channel, u32 *val)
{
	u16 word;
	u32 raw, out;
	int ret;

	if (channel > 8)
		return -EINVAL;
	ret = i2c_smbus_read_word_data(chip->client,
				      (u8)(REG_ADC_BASE + 2 * channel));
	if (ret < 0) {
		dev_err(chip->dev, "ADC channel %u read failed: %d\n", channel, ret);
		return ret;
	}
	word = (u16)ret;
	raw = __swab16(word);
	if (chip->chip_vendor == SC8581_VENDOR_SY6541) {
		switch (channel) {
		case 0:
			out = raw * 732 / 1000;
			break;
		case 1:
		case 2:
		case 3:
			out = raw * 11718 / 10000;
			break;
		case 4:
		case 5:
			out = raw * 22 / 100;
			break;
		case 8:
			out = (u32)((s32)(raw * 495 / 1000) - 40) & 0xffff;
			break;
		case 6:
		case 7:
		default:
			out = raw;
			break;
		}
	} else {
		switch (channel) {
		case 0:
			out = (chip->chip_vendor == SC8581_VENDOR_SC8585) ?
				raw * 1875 / 1000 : raw * 15625 / 10000;
			break;
		case 1:
		case 2:
		case 3:
			out = raw * 625 / 100;
			break;
		case 4:
		case 5:
			out = raw * 125 / 100;
			break;
		case 6:
			out = raw * 3125 / 1000;
			break;
		case 7:
			out = raw * 9766 / 100000;
			break;
		case 8:
			out = raw >> 1;
			break;
		default:
			out = raw;
			break;
		}
		out &= 0xffff;
	}
	*val = out;
	dev_dbg(chip->dev, "ADC%u raw=0x%04x -> %u\n", channel, raw, out);
	return 0;
}

static int sc8581_get_tdie_locked(struct sc8581_chip *chip, u32 *val)
{
	u8 hi, lo;
	int ret, ret2;

	if (chip->chip_vendor == SC8581_VENDOR_SY6541) {
		ret = sc8581_read_byte_locked(chip, 0x23, &hi);
		ret2 = sc8581_read_byte_locked(chip, 0x24, &lo);
		if (ret || ret2) {
			*val = 0;
			dev_err(chip->dev, "SY6541 tdie read failed: %d/%d\n", ret, ret2);
			return ret ? ret : ret2;
		}
		*val = (u32)lo * 495 / 1000;
		return 0;
	}
	*val = 0;
	if (chip->chip_vendor != SC8581_VENDOR_SC8585)
		return 0;
	ret = sc8581_read_byte_locked(chip, 0x27, &hi);
	ret2 = sc8581_read_byte_locked(chip, 0x28, &lo);
	if (ret || ret2) {
		dev_err(chip->dev, "SC8585 tdie read failed: %d/%d\n", ret, ret2);
		return 0;
	}
	*val = (u32)lo * 5;
	return 0;
}

static int sc8581_enable_qb_locked(struct sc8581_chip *chip, bool enable)
{
	int ret;

	if (enable) {
		ret = sc8581_enable_gate_locked(chip, "QB");
		if (ret)
			return ret;
	}
	ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x40, enable ? 0x40 : 0x00);
	if (ret)
		return ret;
	return sc8581_verify_bit_locked(chip, REG_CTRL1, 0x40,
					enable ? 0x40 : 0x00, "QB");
}

static int sc8581_enable_wpcgate_locked(struct sc8581_chip *chip, bool enable)
{
	int ret;

	if (enable) {
		ret = sc8581_enable_gate_locked(chip, "WPCGATE");
		if (ret)
			return ret;
	}
	ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x10, enable ? 0x10 : 0x00);
	if (ret)
		return ret;
	return sc8581_verify_bit_locked(chip, REG_CTRL1, 0x10,
					enable ? 0x10 : 0x00, "WPCGATE");
}

static int sc8581_set_acdrv_manual_locked(struct sc8581_chip *chip, bool enable)
{
	int ret;

	if (enable) {
		ret = sc8581_enable_gate_locked(chip, "ACDRV_MANUAL");
		if (ret)
			return ret;
	}
	ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x20, enable ? 0x20 : 0x00);
	if (ret)
		return ret;
	return sc8581_verify_bit_locked(chip, REG_CTRL1, 0x20,
					enable ? 0x20 : 0x00, "ACDRV_MANUAL");
}

static int sc8581_enable_ovpgate_locked(struct sc8581_chip *chip, bool enable)
{
	u8 val;
	int i, ret;

	if (enable) {
		ret = sc8581_enable_gate_locked(chip, "OVPGATE");
		if (ret)
			return ret;
	}
	chip->ovpgate_en = enable;
	if (!chip->i2c_is_working)
		msleep(30);
	ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x08, enable ? 0x08 : 0x00);
	if (ret)
		return ret;
	for (i = 0; i < 10; i++) {
		ret = sc8581_read_byte_locked(chip, REG_CTRL1, &val);
		if (ret)
			return ret;
		if (((val >> 3) & 1) == (enable ? 1 : 0)) {
			dev_info(chip->dev, "ovpgate %s\n", enable ? "enabled" : "disabled");
			return 0;
		}
		msleep(10);
		ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x08, enable ? 0x08 : 0x00);
		if (ret)
			return ret;
	}
	dev_err(chip->dev, "ovpgate state did not follow requested %d\n", enable);
	return -EIO;
}

static int sc8581_get_ovpgate_status_locked(struct sc8581_chip *chip, bool *enabled)
{
	u8 val;
	int ret = sc8581_read_byte_locked(chip, REG_OVPGATE_STATUS, &val);

	if (ret)
		return ret;
	*enabled = !!(val & 0x80);
	return 0;
}

static int sc8581_set_pmid2outuvp_th_locked(struct sc8581_chip *chip, u32 mv)
{
	u8 code;
	int ret;

	if (chip->chip_vendor == SC8581_VENDOR_SY6541)
		return -EOPNOTSUPP;
	ret = sc8581_calc_pmid2_uvp_code(chip, mv, &code);
	if (ret) {
		dev_err(chip->dev, "invalid pmid2-uvp threshold %u\n", mv);
		return -EINVAL;
	}
	ret = sc8581_rmw_locked(chip, REG_PMID2_UVP, 0x87, code);
	if (ret)
		return ret;
	ret = sc8581_verify_bit_locked(chip, REG_PMID2_UVP, 0x87, code, "PMID2_UVP");
	if (ret)
		return ret;
	if (chip->chip_vendor == SC8581_VENDOR_SC8585 && chip->support_reverse) {
		ret = sc8581_set_key_locked(chip, true);
		if (ret) {
			dev_warn(chip->dev, "reverse UVP key mode failed: %d\n", ret);
		} else {
			ret = sc8581_write_byte_locked(chip, REG_CFG_84, 0x03);
			if (ret)
				dev_warn(chip->dev, "reg 0x84 write failed: %d\n", ret);
			ret = sc8581_set_key_locked(chip, false);
			if (ret)
				dev_warn(chip->dev, "exit key mode failed: %d\n", ret);
		}
	}
	chip->pmid2_uvp_th = mv;
	return 0;
}

static int sc8581_set_rcp_locked(struct sc8581_chip *chip, bool enable)
{
	u8 reg = (chip->chip_vendor == SC8581_VENDOR_SY6541) ? 0x25 : REG_RCP;
	int ret;

	ret = sc8581_rmw_locked(chip, reg, 0x80, enable ? 0x80 : 0x00);
	if (ret)
		return ret;
	return sc8581_verify_bit_locked(chip, reg, 0x80,
					enable ? 0x80 : 0x00, "RCP");
}

static int sc8581_set_adjustable_timeout_locked(struct sc8581_chip *chip, u32 val)
{
	if (chip->chip_vendor == SC8581_VENDOR_SY6541)
		return sc8581_rmw_locked(chip, REG_TIMEOUT, 0x3f, (u8)(val & 0x3f));
	return sc8581_write_byte_locked(chip, REG_TIMEOUT, (u8)val);
}

static int sc8581_get_int_stat_locked(struct sc8581_chip *chip, u32 index, u8 *val)
{
	u8 reg;
	int ret;

	if (index >= 6) {
		*val = 0;
		return 0;
	}
	ret = sc8581_read_byte_locked(chip, REG_STATUS_B, &reg);
	if (ret)
		return ret;
	*val = (reg >> (5 - index)) & 1;
	return 0;
}

static int sc8581_get_errorhl_stat_locked(struct sc8581_chip *chip, u8 *val)
{
	u8 reg;
	int ret = sc8581_read_byte_locked(chip, REG_STATUS_A, &reg);

	if (ret)
		return ret;
	if (reg & 0x10)
		*val = 1;
	else if (reg & 0x08)
		*val = 2;
	else
		*val = 0;
	return 0;
}

static int sc8581_set_revchg_locked(struct sc8581_chip *chip, bool enable)
{
	bool is_sy = (chip->chip_vendor == SC8581_VENDOR_SY6541);
	bool charge_on;
	u8 ctrl, mode;
	int i, ret;

	if (READ_ONCE(read_only_mode))
		return -EPERM;
	if (enable) {
		ret = sc8581_enable_gate_locked(chip, "reverse charging");
		if (ret)
			return ret;
	}

	for (i = 0; i < 10; i++) {
		if (enable) {
			/* force charging off before changing the threshold profile */
			ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x80, 0x00);
			if (ret)
				return ret;
			chip->charge_enabled = false;
			if (is_sy) {
				ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x40, 0x40);
				if (ret)
					return ret;
			}
			ret = sc8581_program_protections_locked(chip, 5);
			if (ret)
				return ret;
			ret = sc8581_enable_ovpgate_locked(chip, true);
			if (ret)
				return ret;
			if (is_sy) {
				ret = sc8581_rmw_locked(chip, REG_CTRL1, 0x20, 0x20);
				if (ret)
					return ret;
			}
			ret = sc8581_read_byte_locked(chip, REG_CTRL1, &ctrl);
			if (ret)
				return ret;
			ret = sc8581_read_byte_locked(chip, REG_MODE, &mode);
			if (ret)
				return ret;
			if ((ctrl & 0x08) && ((mode & 0x07) == 0x05)) {
				dev_info(chip->dev, "reverse charging enabled\n");
				return 0;
			}
			msleep(10);
			continue;
		}
		/* disable path: unified full safe-off (bit7:3) with read-back */
		ret = sc8581_disable_outputs_locked(chip);
		if (ret)
			return ret;
		ret = sc8581_program_protections_locked(chip, 1);
		if (ret)
			return ret;
		ret = sc8581_get_charge_enable_locked(chip, &charge_on);
		if (ret)
			return ret;
		ret = sc8581_read_byte_locked(chip, REG_MODE, &mode);
		if (ret)
			return ret;
		if (!charge_on && (mode & 0x07) == 0x01) {
			dev_info(chip->dev, "reverse charging disabled\n");
			return 0;
		}
		msleep(10);
	}
	dev_err(chip->dev, "failed to set reverse charging %d\n", enable);
	return -EIO;
}


static int sc8581_reprogram_protections_locked(struct sc8581_chip *chip)
{
	u8 ctrl;
	int ret;

	ret = sc8581_read_byte_locked(chip, REG_CTRL1, &ctrl);
	if (ret)
		return ret;
	if (ctrl & 0x80) {
		dev_err(chip->dev, "charge enabled: refusing protection reprogram\n");
		return -EBUSY;
	}
	return sc8581_program_protections_locked(chip, chip->current_mode);
}

static int sc8581_dump_registers_locked(struct sc8581_chip *chip)
{
	static const u8 regs[] = {
		0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
		0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x13, 0x15, 0x16,
		0x40, 0x42, 0x6c, 0x6d, 0x6e, 0x70, 0x7c, 0x84, 0xf3, 0xf6,
	};
	u8 val;
	int i, ret;

	dev_info(chip->dev, "register dump (vendor %u, mode %u, prot_ok %d)\n",
		 chip->chip_vendor, chip->current_mode, chip->prot_ok);
	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		ret = sc8581_read_byte_locked(chip, regs[i], &val);
		if (ret)
			dev_info(chip->dev, "  0x%02x = <read error %d>\n", regs[i], ret);
		else
			dev_info(chip->dev, "  0x%02x = 0x%02x\n", regs[i], val);
	}
	return 0;
}

/* ---------- exported API wrappers ---------- */

static struct sc8581_chip *sc8581_get_locked(void)
{
	struct sc8581_chip *chip;

	mutex_lock(&g_cp_lock);
	chip = g_cp;
	if (!chip) {
		mutex_unlock(&g_cp_lock);
		return NULL;
	}
	mutex_lock(&chip->lock);
	return chip;
}

static void sc8581_put_locked(struct sc8581_chip *chip)
{
	mutex_unlock(&chip->lock);
	mutex_unlock(&g_cp_lock);
}

bool mipps_cp_read_only_mode(void)
{
	return READ_ONCE(read_only_mode);
}
EXPORT_SYMBOL_GPL(mipps_cp_read_only_mode);

bool mipps_cp_charge_pump_enabled(void)
{
	return READ_ONCE(enable_charge_pump);
}
EXPORT_SYMBOL_GPL(mipps_cp_charge_pump_enabled);

int mipps_cp_max_ibat_ma(void)
{
	return READ_ONCE(max_ibat_ma);
}
EXPORT_SYMBOL_GPL(mipps_cp_max_ibat_ma);

bool mipps_cp_is_ready(void)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	bool ready;

	if (!chip)
		return false;
	ready = chip->chip_present;
	sc8581_put_locked(chip);
	return ready;
}
EXPORT_SYMBOL_GPL(mipps_cp_is_ready);

int mipps_cp_register_notifier(struct notifier_block *nb)
{
	if (!nb)
		return -EINVAL;
	return blocking_notifier_chain_register(&g_cp_notifiers, nb);
}
EXPORT_SYMBOL_GPL(mipps_cp_register_notifier);

int mipps_cp_unregister_notifier(struct notifier_block *nb)
{
	if (!nb)
		return -EINVAL;
	return blocking_notifier_chain_unregister(&g_cp_notifiers, nb);
}
EXPORT_SYMBOL_GPL(mipps_cp_unregister_notifier);

int mipps_cp_enable_charge(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	ret = sc8581_enable_charge_locked(chip, enable);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_enable_charge);

int mipps_cp_get_charge_enable(bool *enabled)
{
	struct sc8581_chip *chip;
	int ret;

	if (!enabled)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_get_charge_enable_locked(chip, enabled);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_charge_enable);

int mipps_cp_set_mode(u32 mode)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	u8 ctrl;
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret)
		goto out;
	if (!sc8581_write_allowed(chip)) {
		ret = -EPERM;
		goto out;
	}
	ret = sc8581_read_byte_locked(chip, REG_CTRL1, &ctrl);
	if (ret)
		goto out;
	if (ctrl & 0x80) {
		dev_err(chip->dev, "refusing mode change while charging is enabled\n");
		ret = -EBUSY;
		goto out;
	}
	ret = sc8581_program_protections_locked(chip, mode);
out:
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_mode);

int mipps_cp_get_mode(u32 *mode)
{
	struct sc8581_chip *chip;
	int ret;

	if (!mode)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_get_mode_locked(chip, mode);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_mode);

int mipps_cp_set_fsw(u32 fsw)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	if (!sc8581_write_allowed(chip))
		ret = -EPERM;
	else
		ret = sc8581_set_fsw_locked(chip, fsw);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_fsw);

int mipps_cp_get_fsw(u32 *fsw)
{
	struct sc8581_chip *chip;
	int ret;

	if (!fsw)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_get_fsw_locked(chip, fsw);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_fsw);

int mipps_cp_get_fsw_step(u32 *step)
{
	struct sc8581_chip *chip;

	if (!step)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	*step = chip->fsw_step;
	sc8581_put_locked(chip);
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_fsw_step);

int mipps_cp_set_default_fsw(void)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	if (!sc8581_write_allowed(chip))
		ret = -EPERM;
	else
		ret = sc8581_set_fsw_locked(chip, 600);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_default_fsw);

int mipps_cp_enable_adc(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	ret = sc8581_enable_adc_locked(chip, enable);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_enable_adc);

int mipps_cp_get_adc(u32 channel, u32 *val)
{
	struct sc8581_chip *chip;
	int ret;

	if (!val)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_read_adc_locked(chip, channel, val);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_adc);

#define SC8581_ADC_WRAPPER(fn, channel) \
	int fn(u32 *val) \
	{ \
		struct sc8581_chip *chip; \
		int ret; \
		if (!val) \
			return -EINVAL; \
		chip = sc8581_get_locked(); \
		if (!chip) \
			return -ENODEV; \
		ret = sc8581_read_adc_locked(chip, (channel), val); \
		sc8581_put_locked(chip); \
		return ret; \
	} \
	EXPORT_SYMBOL_GPL(fn)

SC8581_ADC_WRAPPER(mipps_cp_get_vbus, 1);
SC8581_ADC_WRAPPER(mipps_cp_get_ibus, 0);
SC8581_ADC_WRAPPER(mipps_cp_get_vusb, 2);
SC8581_ADC_WRAPPER(mipps_cp_get_vbatt, 5);
SC8581_ADC_WRAPPER(mipps_cp_get_ibatt, 6);
SC8581_ADC_WRAPPER(mipps_cp_get_batt_temp, 7);

int mipps_cp_get_tdie(u32 *val)
{
	struct sc8581_chip *chip;
	int ret;

	if (!val)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_get_tdie_locked(chip, val);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_tdie);

int mipps_cp_get_present(u8 *present)
{
	struct sc8581_chip *chip;

	if (!present)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	*present = chip->chip_present ? 1 : 0;
	sc8581_put_locked(chip);
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_present);

int mipps_cp_get_battery_present(u8 *present)
{
	struct sc8581_chip *chip;
	u8 val;
	int ret;

	if (!present)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_read_byte_locked(chip, REG_STATUS_B, &val);
	if (!ret)
		*present = (val >> 3) & 1;
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_battery_present);

int mipps_cp_get_chip_vendor(u32 *vendor)
{
	struct sc8581_chip *chip;

	if (!vendor)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	*vendor = chip->chip_vendor;
	sc8581_put_locked(chip);
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_chip_vendor);

int mipps_cp_get_bypass_support(u8 *support)
{
	if (!support)
		return -EINVAL;
	*support = 1;
	return 0;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_bypass_support);

int mipps_cp_enable_qb(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	if (enable && !sc8581_write_allowed(chip))
		ret = -EPERM;
	else
		ret = sc8581_enable_qb_locked(chip, enable);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_enable_qb);

int mipps_cp_enable_ovpgate(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	if (enable && !sc8581_write_allowed(chip))
		ret = -EPERM;
	else
		ret = sc8581_enable_ovpgate_locked(chip, enable);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_enable_ovpgate);

int mipps_cp_get_ovpgate_status(bool *enabled)
{
	struct sc8581_chip *chip;
	int ret;

	if (!enabled)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_get_ovpgate_status_locked(chip, enabled);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_ovpgate_status);

int mipps_cp_enable_wpcgate(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	if (enable && !sc8581_write_allowed(chip))
		ret = -EPERM;
	else
		ret = sc8581_enable_wpcgate_locked(chip, enable);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_enable_wpcgate);

int mipps_cp_set_acdrv_manual(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	if (enable && !sc8581_write_allowed(chip))
		ret = -EPERM;
	else
		ret = sc8581_set_acdrv_manual_locked(chip, enable);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_acdrv_manual);

int mipps_cp_enable_busucp(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret)
		goto out;
	if (!enable && !sc8581_write_allowed(chip)) {
		ret = -EPERM;
		goto out;
	}
	ret = sc8581_enable_busucp_locked(chip, enable);
	if (!ret)
		ret = sc8581_verify_bit_locked(chip, REG_BUS_UCP, 0x8a,
					      enable ? 0x00 : 0x8a, "BUS_UCP");
out:
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_enable_busucp);

int mipps_cp_set_pmid2outuvp_th(u32 mv)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret)
		goto out;
	if (!sc8581_write_allowed(chip)) {
		ret = -EPERM;
		goto out;
	}
	ret = sc8581_set_pmid2outuvp_th_locked(chip, mv);
out:
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_pmid2outuvp_th);

int mipps_cp_set_rcp(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret)
		goto out;
	if (!sc8581_write_allowed(chip)) {
		ret = -EPERM;
		goto out;
	}
	ret = sc8581_set_rcp_locked(chip, enable);
out:
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_rcp);

int mipps_cp_set_revchg(bool enable)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	ret = sc8581_set_revchg_locked(chip, enable);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_revchg);

int mipps_cp_set_adjustable_timeout(u32 val)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret)
		goto out;
	if (!sc8581_write_allowed(chip)) {
		ret = -EPERM;
		goto out;
	}
	ret = sc8581_set_adjustable_timeout_locked(chip, val);
out:
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_set_adjustable_timeout);

int mipps_cp_get_int_stat(u32 index, u8 *val)
{
	struct sc8581_chip *chip;
	int ret;

	if (!val)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_get_int_stat_locked(chip, index, val);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_int_stat);

int mipps_cp_get_errorhl_stat(u8 *val)
{
	struct sc8581_chip *chip;
	int ret;

	if (!val)
		return -EINVAL;
	chip = sc8581_get_locked();
	if (!chip)
		return -ENODEV;
	ret = sc8581_get_errorhl_stat_locked(chip, val);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_get_errorhl_stat);

int mipps_cp_reprogram_protections(void)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_ro_guard(chip);
	if (ret) {
		sc8581_put_locked(chip);
		return ret;
	}
	if (!sc8581_write_allowed(chip)) {
		sc8581_put_locked(chip);
		return -EPERM;
	}
	ret = sc8581_reprogram_protections_locked(chip);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_reprogram_protections);

/* Explicit emergency shutdown.  This is the only runtime write path that
 * is allowed while read_only_mode=1; ordinary write APIs never call it.
 * It clears outputs/ADC, requests NLPM on demand if strict read-only probe
 * skipped it, pulls NLPM low when cp-nlpm-gpio is described, and latches
 * the fault state. */
int mipps_cp_force_safe_off(void)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	dev_warn(chip->dev, "explicit force safe off requested\n");
	ret = sc8581_force_safe_off_locked(chip);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_force_safe_off);

int mipps_cp_dump_registers(void)
{
	struct sc8581_chip *chip = sc8581_get_locked();
	int ret;

	if (!chip)
		return -ENODEV;
	ret = sc8581_dump_registers_locked(chip);
	sc8581_put_locked(chip);
	return ret;
}
EXPORT_SYMBOL_GPL(mipps_cp_dump_registers);

/* ---------- interrupt handling (hard IRQ only wakes, I2C runs in work) ---------- */

struct sc8581_event_buf {
	u32 events[16];
	int nr;
};

static void sc8581_event_add(struct sc8581_event_buf *buf, u32 event)
{
	if (buf->nr < ARRAY_SIZE(buf->events))
		buf->events[buf->nr++] = event;
}

static void sc8581_event_add_if(struct sc8581_chip *chip, u8 reg, u8 bit,
				u32 event, struct sc8581_event_buf *buf)
{
	u8 val;

	if (!sc8581_read_byte_locked(chip, reg, &val) && (val & bit))
		sc8581_event_add(buf, event);
}

static bool sc8581_event_is_fault(u32 event)
{
	switch (event) {
	case MIPPS_CP_EVT_VOUT_UVLO:
	case MIPPS_CP_EVT_POR:
	case MIPPS_CP_EVT_VBAT_OVP:
	case MIPPS_CP_EVT_VBUS_OVP:
	case MIPPS_CP_EVT_VUSB_OVP:
	case MIPPS_CP_EVT_VWPC_OVP:
	case MIPPS_CP_EVT_PMID2_OVP:
	case MIPPS_CP_EVT_PMID2_UVP:
	case MIPPS_CP_EVT_IBAT_OCP:
	case MIPPS_CP_EVT_IBUS_OCP:
	case MIPPS_CP_EVT_IBUS_UCP:
	case MIPPS_CP_EVT_TSHUT:
		return true;
	default:
		return false;
	}
}

static void sc8581_irq_work_fn(struct work_struct *work)
{
	struct sc8581_chip *chip = container_of(to_delayed_work(work),
						struct sc8581_chip, irq_work);
	struct sc8581_event_buf buf = {};
	bool is_sy = (chip->chip_vendor == SC8581_VENDOR_SY6541);
	u8 status_a = 0, status_b = 0;
	bool have_a, have_b, usb, cboot;
	int i, ret;

	mutex_lock(&chip->lock);
	if (!chip->i2c_is_working) {
		mutex_unlock(&chip->lock);
		return;
	}
	ret = sc8581_read_byte_locked(chip, REG_STATUS_B, &status_b);
	have_b = (ret == 0);
	if (!have_b) {
		if (chip->last_usb_present) {
			sc8581_event_add(&buf, MIPPS_CP_EVT_USB_ABSENT);
			chip->last_usb_present = false;
		}
	} else {
		usb = !!(status_b & 0x01);
		if (usb != chip->last_usb_present) {
			sc8581_event_add(&buf, usb ? MIPPS_CP_EVT_USB_PRESENT :
					 MIPPS_CP_EVT_USB_ABSENT);
			chip->last_usb_present = usb;
		}
	}
	ret = sc8581_read_byte_locked(chip, REG_STATUS_A, &status_a);
	have_a = (ret == 0);
	if (have_a && !(status_a & 0x02)) {
		/* abnormal charging judge, mirrors the original handler */
		if (have_b && !(status_b & 0x08))
			sc8581_event_add(&buf, MIPPS_CP_EVT_VOUT_UVLO);
		if (have_b && (status_b & 0x3f) == 0x3f) {
			dev_info(chip->dev, "VIN have problem (0x10=0x%02x 0x0a=0x%02x)\n",
				 status_b, status_a);
			if (status_a & 0x10)
				dev_warn(chip->dev, "VBUS_ERRORHI_STAT\n");
			if (status_a & 0x08)
				dev_warn(chip->dev, "VBUS_ERRORLO_STAT\n");
			cboot = !!(status_a & 0x01);
			if (cboot != chip->last_cboot) {
				chip->last_cboot = cboot;
				sc8581_event_add(&buf, MIPPS_CP_EVT_CBOOT);
			}
		}
		if (status_a & 0x80)
			sc8581_event_add(&buf, MIPPS_CP_EVT_POR);
		sc8581_event_add_if(chip, REG_VBAT_OVP, 0x20,
				    MIPPS_CP_EVT_VBAT_OVP, &buf);
		if (!is_sy && chip->chip_vendor != SC8581_VENDOR_SC8585)
			sc8581_event_add_if(chip, REG_IBAT_OCP, 0x10,
					    MIPPS_CP_EVT_IBAT_OCP, &buf);
		sc8581_event_add_if(chip, REG_VUSB_OVP, 0x20,
				    MIPPS_CP_EVT_VUSB_OVP, &buf);
		sc8581_event_add_if(chip, REG_VWPC_OVP, 0x20,
				    MIPPS_CP_EVT_VWPC_OVP, &buf);
		sc8581_event_add_if(chip, REG_BUS_OCP, 0x20,
				    MIPPS_CP_EVT_IBUS_OCP, &buf);
		sc8581_event_add_if(chip, REG_BUS_UCP, 0x01,
				    MIPPS_CP_EVT_IBUS_UCP, &buf);
		if (!is_sy) {
			sc8581_event_add_if(chip, REG_PMID2_OVP, 0x08,
					    MIPPS_CP_EVT_PMID2_OVP, &buf);
			sc8581_event_add_if(chip, REG_PMID2_UVP, 0x08,
					    MIPPS_CP_EVT_PMID2_UVP, &buf);
		}
		sc8581_event_add_if(chip, REG_STATUS_C, 0x40,
				    MIPPS_CP_EVT_TSHUT, &buf);
		sc8581_event_add_if(chip, REG_STATUS_C, 0x02,
				    MIPPS_CP_EVT_VBUS_OVP, &buf);
	}
	for (i = 0; i < buf.nr; i++) {
		if (sc8581_event_is_fault(buf.events[i])) {
			if (!READ_ONCE(read_only_mode))
				sc8581_fault_shutdown_locked(chip, "IRQ fault");
			break;
		}
	}
	mutex_unlock(&chip->lock);

	for (i = 0; i < buf.nr; i++)
		blocking_notifier_call_chain(&g_cp_notifiers, buf.events[i], NULL);
}

static void sc8581_watchdog_work_fn(struct work_struct *work)
{
	struct sc8581_chip *chip = container_of(to_delayed_work(work),
						struct sc8581_chip, watchdog_work);
	u8 ctrl;
	bool resched = false;
	int ret;

	mutex_lock(&chip->lock);
	if (READ_ONCE(read_only_mode))
		goto out;
	if (chip->i2c_is_working && chip->charge_enabled) {
		ret = sc8581_read_byte_locked(chip, REG_CTRL1, &ctrl);
		if (ret) {
			chip->watchdog_i2c_errors++;
			dev_warn_ratelimited(chip->dev,
					     "watchdog: CTRL1 read failed (%d/%d): %d\n",
					     chip->watchdog_i2c_errors,
					     SC8581_WDT_MAX_I2C_ERRORS, ret);
			if (chip->watchdog_i2c_errors >=
			    SC8581_WDT_MAX_I2C_ERRORS)
				sc8581_fault_shutdown_locked(chip,
							     "watchdog: I2C read failures");
		} else {
			chip->watchdog_i2c_errors = 0;
			if (!(ctrl & 0x80)) {
				dev_err(chip->dev,
					"watchdog timeout: charge enable bit cleared unexpectedly\n");
				sc8581_fault_shutdown_locked(chip,
							     "watchdog timeout");
			}
		}
	}
	resched = chip->chip_present && chip->charge_enabled &&
		  !chip->fault_latched && !READ_ONCE(read_only_mode);
out:
	mutex_unlock(&chip->lock);
	if (resched)
		schedule_delayed_work(&chip->watchdog_work,
				      msecs_to_jiffies(SC8581_WDT_POLL_MS));
}

static irqreturn_t sc8581_int_isr(int irq, void *data)
{
	struct sc8581_chip *chip = data;

	pm_wakeup_dev_event(chip->dev, 500, true);
	schedule_delayed_work(&chip->irq_work, 0);
	return IRQ_HANDLED;
}

/* ---------- debugfs (read-only diagnostic interface) ---------- */

static const u8 sc8581_dump_regs[] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
	0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x13, 0x15, 0x16,
	0x40, 0x42, 0x6c, 0x6d, 0x6e, 0x70, 0x7c, 0x84, 0xf3, 0xf6,
};

static int sc8581_regs_show(struct seq_file *s, void *unused)
{
	struct sc8581_chip *chip = s->private;
	u8 val;
	int i, ret;

	mutex_lock(&chip->lock);
	seq_printf(s, "vendor=%u device_id=0x%02x ic_role=%u mode=%u prot_ok=%d present=%d\n",
		   chip->chip_vendor, chip->device_id, chip->ic_role,
		   chip->current_mode, chip->prot_ok, chip->chip_present);
	seq_printf(s, "read_only_mode=%d enable_charge_pump=%d max_ibat_ma=%d\n",
		   READ_ONCE(read_only_mode), READ_ONCE(enable_charge_pump),
		   READ_ONCE(max_ibat_ma));
	seq_printf(s, "thresholds bat_ovp=%u alarm=%u wpc=%u out=%u pmid2_uvp=%u pmid2_ovp=%u\n",
		   chip->bat_ovp_th, chip->bat_ovp_alarm_th, chip->wpc_ovp_th,
		   chip->out_ovp_th, chip->pmid2_uvp_th, chip->pmid2_ovp_th);
	seq_printf(s, "bus_ovp=%u,%u,%u usb_ovp=%u,%u,%u bus_ocp=%u,%u,%u\n",
		   chip->bus_ovp_th[0], chip->bus_ovp_th[1], chip->bus_ovp_th[2],
		   chip->usb_ovp_th[0], chip->usb_ovp_th[1], chip->usb_ovp_th[2],
		   chip->bus_ocp_th[0], chip->bus_ocp_th[1], chip->bus_ocp_th[2]);
	for (i = 0; i < ARRAY_SIZE(sc8581_dump_regs); i++) {
		ret = sc8581_read_byte_locked(chip, sc8581_dump_regs[i], &val);
		if (ret)
			seq_printf(s, "0x%02x=<err %d>%s", sc8581_dump_regs[i], ret,
				   (i % 8 == 7) ? "\n" : " ");
		else
			seq_printf(s, "0x%02x=0x%02x%s", sc8581_dump_regs[i], val,
				   (i % 8 == 7) ? "\n" : " ");
	}
	seq_putc(s, 10);
	mutex_unlock(&chip->lock);
	return 0;
}

static int sc8581_regs_open(struct inode *inode, struct file *file)
{
	return single_open(file, sc8581_regs_show, inode->i_private);
}

static const struct file_operations sc8581_regs_fops = {
	.owner = THIS_MODULE,
	.open = sc8581_regs_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
};

static int sc8581_status_show(struct seq_file *s, void *unused)
{
	struct sc8581_chip *chip = s->private;
	bool enabled;
	u32 mode, fsw;
	int ret;

	mutex_lock(&chip->lock);
	seq_printf(s, "ready=%d vendor=%u device_id=0x%02x ic_role=%u\n",
		   chip->chip_present, chip->chip_vendor, chip->device_id,
		   chip->ic_role);
	seq_printf(s, "prot_ok=%d current_mode=%u work_mode=%u chg_mode_idx=%u\n",
		   chip->prot_ok, chip->current_mode, chip->work_mode,
		   chip->chg_mode_idx);
	seq_printf(s, "support_reverse_quick_charge=%d\n", chip->support_reverse);
	seq_printf(s, "fsw=%u..%u step=%u\n", chip->fsw_min, chip->fsw_max,
		   chip->fsw_step);
	ret = sc8581_get_mode_locked(chip, &mode);
	seq_printf(s, "reg_mode=%s%u\n", ret ? "err:" : "", ret ? (u32)0 : mode);
	ret = sc8581_get_fsw_locked(chip, &fsw);
	seq_printf(s, "reg_fsw=%s%u\n", ret ? "err:" : "", ret ? (u32)0 : fsw);
	ret = sc8581_get_charge_enable_locked(chip, &enabled);
	seq_printf(s, "charge_enabled=%d (%s)\n", ret ? 0 : enabled,
		   ret ? "read error" : "ok");
	seq_printf(s, "read_only_mode=%d enable_charge_pump=%d max_ibat_ma=%d\n",
		   READ_ONCE(read_only_mode), READ_ONCE(enable_charge_pump),
		   READ_ONCE(max_ibat_ma));
	mutex_unlock(&chip->lock);
	return 0;
}

static int sc8581_status_open(struct inode *inode, struct file *file)
{
	return single_open(file, sc8581_status_show, inode->i_private);
}

static const struct file_operations sc8581_status_fops = {
	.owner = THIS_MODULE,
	.open = sc8581_status_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
};

/* ---------- probe / remove / shutdown / PM ---------- */

static int sc8581_probe(struct i2c_client *client)
{
	struct sc8581_chip *chip;
	bool read_only;
	int ret;

	chip = devm_kzalloc(&client->dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;
	chip->dev = &client->dev;
	chip->client = client;
	chip->nlpm_gpio = -1;
	chip->i2c_is_working = true;
	mutex_init(&chip->lock);
	INIT_DELAYED_WORK(&chip->irq_work, sc8581_irq_work_fn);
	INIT_DELAYED_WORK(&chip->watchdog_work, sc8581_watchdog_work_fn);
	i2c_set_clientdata(client, chip);

	if (READ_ONCE(buck_project)) {
		client->addr = 0x6f;
		dev_info(chip->dev, "buck_project forced: i2c address set to 0x6f\n");
	}

	ret = sc8581_parse_dt(chip);
	if (ret)
		return ret;
	read_only = READ_ONCE(read_only_mode);
	if (!read_only)
		sc8581_setup_nlpm(chip);

	mutex_lock(&chip->lock);
	ret = sc8581_detect_locked(chip);
	if (ret)
		goto err_unlock;
	sc8581_set_fsw_constants(chip);
	if (read_only) {
		u8 status_a = 0, status_b = 0;
		u32 mode = 0;

		/* S-P0-01: strict zero-write probe.  Only device id/status and
		 * mode are read; NLPM is not requested or driven. */
		ret = sc8581_read_byte_locked(chip, REG_STATUS_A, &status_a);
		if (ret)
			goto err_unlock;
		ret = sc8581_read_byte_locked(chip, REG_STATUS_B, &status_b);
		if (ret)
			goto err_unlock;
		if (!sc8581_get_mode_locked(chip, &mode))
			chip->current_mode = mode;
		dev_info(chip->dev,
			 "read-only probe: device_id=0x%02x status_a=0x%02x status_b=0x%02x mode=%u (no writes, NLPM untouched)\n",
			 chip->device_id, status_a, status_b, mode);
	} else {
		ret = sc8581_disable_outputs_locked(chip);
		if (ret)
			goto err_unlock;
		ret = sc8581_program_protections_locked(chip, 1);
		if (ret)
			goto err_unlock;
		if (READ_ONCE(enable_charge_pump)) {
			ret = sc8581_base_init_locked(chip);
			if (ret) {
				dev_err(chip->dev, "base init failed: %d\n", ret);
				goto err_unlock;
			}
		} else {
			dev_info(chip->dev,
				 "protection-only init (read_only_mode=0 enable_charge_pump=0)\n");
		}
	}
	mutex_unlock(&chip->lock);

	if (!read_only) {
		ret = sc8581_setup_irq_gpio(chip);
		if (ret)
			goto err_safeoff;
		ret = request_threaded_irq(chip->irq, sc8581_int_isr, NULL,
					   IRQF_ONESHOT | IRQF_TRIGGER_FALLING,
					   dev_name(chip->dev), chip);
		if (ret) {
			dev_err(chip->dev, "request_threaded_irq(%d) failed: %d\n",
				chip->irq, ret);
			goto err_safeoff;
		}
		chip->irq_requested = true;
		ret = irq_set_irq_wake(chip->irq, 1);
		if (!ret)
			chip->irq_wake = true;
		else
			dev_warn(chip->dev, "irq_set_irq_wake failed: %d\n", ret);
	}

	chip->chip_present = true;
	chip->debugfs_dir = debugfs_create_dir("sc8581_sy6541", NULL);
	if (IS_ERR_OR_NULL(chip->debugfs_dir)) {
		chip->debugfs_dir = NULL;
		dev_warn(chip->dev, "debugfs directory creation failed\n");
	} else {
		debugfs_create_file("registers", 0444, chip->debugfs_dir, chip,
				    &sc8581_regs_fops);
		debugfs_create_file("status", 0444, chip->debugfs_dir, chip,
				    &sc8581_status_fops);
	}
	(void)device_set_wakeup_capable(chip->dev, true);
	(void)device_wakeup_enable(chip->dev);

	mutex_lock(&g_cp_lock);
	if (g_cp) {
		mutex_unlock(&g_cp_lock);
		dev_err(chip->dev, "another charge pump instance is already registered\n");
		ret = -EBUSY;
		goto err_irq;
	}
	g_cp = chip;
	mutex_unlock(&g_cp_lock);

	dev_info(chip->dev, "probe success: vendor=%u device_id=0x%02x read_only_mode=%d enable_charge_pump=%d max_ibat_ma=%d\n",
		 chip->chip_vendor, chip->device_id, READ_ONCE(read_only_mode),
		 READ_ONCE(enable_charge_pump), READ_ONCE(max_ibat_ma));
	return 0;

err_irq:
	debugfs_remove_recursive(chip->debugfs_dir);
	chip->debugfs_dir = NULL;
	if (chip->irq_wake) {
		irq_set_irq_wake(chip->irq, 0);
		chip->irq_wake = false;
	}
	if (chip->irq_requested) {
		free_irq(chip->irq, chip);
		chip->irq_requested = false;
	}
	err_safeoff:
	if (!read_only)
		sc8581_probe_error_cleanup(chip);
	return ret;
err_unlock:
	mutex_unlock(&chip->lock);
	if (!read_only)
		sc8581_probe_error_cleanup(chip);
	return ret;
}

static void sc8581_remove(struct i2c_client *client)
{
	struct sc8581_chip *chip = i2c_get_clientdata(client);

	if (!chip)
		return;
	mutex_lock(&g_cp_lock);
	if (g_cp == chip)
		g_cp = NULL;
	mutex_unlock(&g_cp_lock);
	if (chip->irq_requested) {
		if (chip->irq_wake) {
			irq_set_irq_wake(chip->irq, 0);
			chip->irq_wake = false;
		}
		free_irq(chip->irq, chip);
		chip->irq_requested = false;
	}
	cancel_delayed_work_sync(&chip->watchdog_work);
	cancel_delayed_work_sync(&chip->irq_work);
	debugfs_remove_recursive(chip->debugfs_dir);
	chip->debugfs_dir = NULL;
	chip->chip_present = false;
	if (READ_ONCE(read_only_mode)) {
		dev_info(chip->dev,
			 "removed; strict read-only mode: no chip writes, NLPM untouched\n");
		return;
	}
	mutex_lock(&chip->lock);
	{
		int ret = sc8581_safe_off_locked(chip);

		if (ret)
			dev_err(chip->dev, "remove: safe off failed: %d\n", ret);
	}
	mutex_unlock(&chip->lock);
	dev_info(chip->dev, "removed; outputs/ADC disabled and NLPM pulled low\n");
}

static void sc8581_shutdown(struct i2c_client *client)
{
	struct sc8581_chip *chip = i2c_get_clientdata(client);

	if (!chip)
		return;
	if (READ_ONCE(read_only_mode)) {
		dev_info(chip->dev,
			 "shutdown: strict read-only mode: no chip writes, NLPM untouched\n");
		return;
	}
	mutex_lock(&chip->lock);
	{
		int ret = sc8581_safe_off_locked(chip);

		if (ret)
			dev_err(chip->dev, "shutdown: safe off failed: %d\n", ret);
	}
	mutex_unlock(&chip->lock);
	dev_info(chip->dev, "shutdown: outputs/ADC disabled and NLPM pulled low\n");
}

static int sc8581_suspend(struct device *dev)
{
	struct sc8581_chip *chip = i2c_get_clientdata(to_i2c_client(dev));

	if (!chip)
		return 0;
	mutex_lock(&chip->lock);
	chip->i2c_is_working = false;
	if (!READ_ONCE(read_only_mode) && READ_ONCE(enable_charge_pump))
		sc8581_rmw_locked(chip, REG_ADC_CTRL, 0x80, 0x00);
	mutex_unlock(&chip->lock);
	return 0;
}

static int sc8581_resume(struct device *dev)
{
	struct sc8581_chip *chip = i2c_get_clientdata(to_i2c_client(dev));

	if (!chip)
		return 0;
	mutex_lock(&chip->lock);
	chip->i2c_is_working = true;
	mutex_unlock(&chip->lock);
	return 0;
}

static const struct dev_pm_ops sc8581_pm_ops = {
	.suspend = sc8581_suspend,
	.resume = sc8581_resume,
};

static const struct of_device_id sc8581_of_match[] = {
	{ .compatible = "sc8581" },
	{ .compatible = "sc8585_master" },
	{ .compatible = "sc8585_slave" },
	{ }
};
MODULE_DEVICE_TABLE(of, sc8581_of_match);

static const struct i2c_device_id sc8581_id[] = {
	{ "sc8581", 0 },
	{ "sc8585_master", 0 },
	{ "sc8585_slave", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, sc8581_id);

static struct i2c_driver sc8581_driver = {
	.driver = {
		.name = "sc8581_charger_pump",
		.of_match_table = sc8581_of_match,
		.pm = &sc8581_pm_ops,
	},
	.probe = sc8581_probe,
	.remove = sc8581_remove,
	.shutdown = sc8581_shutdown,
	.id_table = sc8581_id,
};

static int __init sc8581_init(void)
{
	if (max_ibat_ma <= 0) {
		pr_err("sc8581_sy6541: max_ibat_ma must be > 0 (got %d)\n", max_ibat_ma);
		return -EINVAL;
	}
	return i2c_add_driver(&sc8581_driver);
}

static void __exit sc8581_exit(void)
{
	i2c_del_driver(&sc8581_driver);
}

module_init(sc8581_init);
module_exit(sc8581_exit);

MODULE_AUTHOR("Xiaomi (original sc8581_sy6541.ko); clean-room rewrite");
MODULE_DESCRIPTION("Southchip SC8581/SC8585 and SY6541 charge pump driver (clean-room)");
MODULE_LICENSE("GPL v2");
