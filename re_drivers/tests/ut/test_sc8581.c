// SPDX-License-Identifier: GPL-2.0-only
/* Host-side SiL regression test for the SC8581/SC8585 driver. */
#include <ut_kernel.h>
#include <stdio.h>
#include "../../mipps/src/sc8581_sy6541.c"

static int failures;
static int checks;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

static struct device_node ut_dt_node;
static struct i2c_client ut_client;

static void setup_dt(void)
{
	static const u32 bus_ovp[3] = { 21000, 11000, 6000 };
	static const u32 usb_ovp[3] = { 21000, 14000, 6500 };
	static const u32 bus_ocp[3] = { 5100, 5850, 5000 };

	ut_dt_reset();
	ut_dt_set_u32("ic_role", 0);
	ut_dt_set_u32("bat-ovp-threshold", 4750);
	ut_dt_set_u32("bat-ovp-alarm-threshold", 4650);
	ut_dt_set_u32("wpc-ovp-threshold", 21000);
	ut_dt_set_u32("out-ovp-threshold", 5000);
	ut_dt_set_u32("pmid2-uvp-threshold", 100);
	ut_dt_set_u32("pmid2-ovp-threshold", 600);
	ut_dt_set_u32_array("bus-ovp-threshold", bus_ovp, 3);
	ut_dt_set_u32_array("usb-ovp-threshold", usb_ovp, 3);
	ut_dt_set_u32_array("bus-ocp-threshold", bus_ocp, 3);
	/* The target DT node has support_reverse_quick_charge. */
	ut_dt_set_bool("support_reverse_quick_charge");
	ut_dt_set_gpio("cp-int", 68);
	ut_dt_set_gpio("cp-nlpm-gpio", 110);
}

static void reset_mock(void)
{
	memset(ut_i2c_regs, 0, sizeof(ut_i2c_regs));
	ut_i2c_regs[0x6e] = 0x85; /* SC8585 */
	ut_i2c_read_count = 0;
	ut_i2c_write_count = 0;
	ut_i2c_fail_all_reads = 0;
	ut_i2c_fail_all_writes = 0;
	ut_i2c_fail_ctrl1_reads = 0;
	ut_i2c_fail_ctrl1_writes = 0;
	ut_i2c_ctrl1_write_attempts = 0;
	ut_i2c_fail_reg = 0;
	ut_i2c_fail_reg_reads = 0;
	ut_i2c_fail_reg_writes = 0;
	ut_gpio_dir_count = 0;
	ut_gpio_request_count = 0;
	memset(ut_gpio_dir_events, 0, sizeof(ut_gpio_dir_events));
	ut_alloc_fail_next = 0;
	setup_dt();
}

static struct i2c_client *make_client(void)
{
	memset(&ut_client, 0, sizeof(ut_client));
	ut_client.addr = 0x6e;
	ut_client.dev.of_node = &ut_dt_node;
	return &ut_client;
}

static int last_gpio_value(int gpio, int *found)
{
	int i;

	*found = 0;
	for (i = ut_gpio_dir_count - 1; i >= 0; i--) {
		if (ut_gpio_dir_events[i].gpio == (gpio & 0xff)) {
			*found = 1;
			return ut_gpio_dir_events[i].val;
		}
	}
	return -1;
}

static void test_read_only_zero_write(void)
{
	struct i2c_client *client;
	int before_writes, before_dir, before_req, found, val;
	int ret;

	reset_mock();
	read_only_mode = true;
	enable_charge_pump = false;
	client = make_client();
	before_writes = ut_i2c_write_count;
	ret = sc8581_probe(client);
	CHECK(ret == 0, "read-only probe succeeds");
	CHECK(g_cp != NULL, "read-only probe registers chip");
	CHECK(ut_i2c_write_count == before_writes, "read-only probe performs zero I2C writes");
	CHECK(ut_i2c_read_count > 0, "read-only probe reads device id/status");
	CHECK(ut_gpio_request_count == 0, "read-only probe requests no GPIO");
	CHECK(ut_gpio_dir_count == 0, "read-only probe drives no GPIO");
	CHECK(g_cp && !g_cp->prot_ok && !g_cp->nlpm_requested,
	      "read-only probe skips protection programming and NLPM");

	before_writes = ut_i2c_write_count;
	before_dir = ut_gpio_dir_count;
	before_req = ut_gpio_request_count;
	CHECK(mipps_cp_enable_charge(true) == -EPERM, "enable_charge(true) rejected");
	CHECK(mipps_cp_enable_charge(false) == -EPERM, "enable_charge(false) rejected");
	CHECK(mipps_cp_set_mode(1) == -EPERM, "set_mode rejected");
	CHECK(mipps_cp_set_fsw(600) == -EPERM, "set_fsw rejected");
	CHECK(mipps_cp_set_default_fsw() == -EPERM, "set_default_fsw rejected");
	CHECK(mipps_cp_enable_adc(true) == -EPERM, "enable_adc(true) rejected");
	CHECK(mipps_cp_enable_adc(false) == -EPERM, "enable_adc(false) rejected");
	CHECK(mipps_cp_enable_qb(true) == -EPERM, "enable_qb(true) rejected");
	CHECK(mipps_cp_enable_qb(false) == -EPERM, "enable_qb(false) rejected");
	CHECK(mipps_cp_enable_ovpgate(true) == -EPERM, "enable_ovpgate(true) rejected");
	CHECK(mipps_cp_enable_ovpgate(false) == -EPERM, "enable_ovpgate(false) rejected");
	CHECK(mipps_cp_enable_wpcgate(true) == -EPERM, "enable_wpcgate(true) rejected");
	CHECK(mipps_cp_enable_wpcgate(false) == -EPERM, "enable_wpcgate(false) rejected");
	CHECK(mipps_cp_set_acdrv_manual(true) == -EPERM, "set_acdrv_manual rejected");
	CHECK(mipps_cp_enable_busucp(true) == -EPERM, "enable_busucp(true) rejected");
	CHECK(mipps_cp_enable_busucp(false) == -EPERM, "enable_busucp(false) rejected");
	CHECK(mipps_cp_set_pmid2outuvp_th(100) == -EPERM, "set_pmid2outuvp_th rejected");
	CHECK(mipps_cp_set_rcp(true) == -EPERM, "set_rcp rejected");
	CHECK(mipps_cp_set_revchg(false) == -EPERM, "set_revchg(false) rejected");
	CHECK(mipps_cp_set_adjustable_timeout(0x28) == -EPERM, "set_adjustable_timeout rejected");
	CHECK(mipps_cp_reprogram_protections() == -EPERM, "reprogram_protections rejected");
	CHECK(ut_i2c_write_count == before_writes, "read-only write APIs do zero I2C writes");
	CHECK(ut_gpio_dir_count == before_dir, "read-only write APIs drive no NLPM");
	CHECK(ut_gpio_request_count == before_req, "read-only write APIs request no GPIO");

	/* Explicit emergency path is the only allowed write in read-only mode. */
	ut_i2c_regs[0x0b] = 0xf8;
	ret = mipps_cp_force_safe_off();
	CHECK(ret == 0, "force_safe_off works in read-only mode");
	CHECK(g_cp && g_cp->fault_latched, "force_safe_off latches fault");
	CHECK(ut_i2c_write_count > before_writes, "force_safe_off performs explicit writes");
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "force_safe_off clears all outputs");
	CHECK(ut_gpio_request_count == before_req + 1,
	      "force_safe_off requests NLPM on demand in read-only mode");
	CHECK(ut_gpio_dir_count > before_dir,
	      "force_safe_off drives NLPM after requesting it");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "force_safe_off pulls NLPM low in read-only mode");
	CHECK(g_cp && g_cp->nlpm_high == false,
	      "force_safe_off tracks NLPM low state");

	/* Repeating the emergency request must not request/drive the GPIO twice. */
	before_dir = ut_gpio_dir_count;
	before_req = ut_gpio_request_count;
	ret = mipps_cp_force_safe_off();
	CHECK(ret == 0, "force_safe_off is repeatable");
	CHECK(ut_gpio_request_count == before_req,
	      "force_safe_off does not re-request the NLPM GPIO");
	CHECK(ut_gpio_dir_count == before_dir + 1,
	      "force_safe_off still drives the already-requested NLPM low");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "repeated force_safe_off keeps NLPM low");

	/* read-only remove must not write or touch NLPM. */
	ut_i2c_write_count = 0;
	ut_gpio_dir_count = 0;
	ut_gpio_request_count = 0;
	sc8581_remove(client);
	CHECK(g_cp == NULL, "read-only remove unregisters chip");
	CHECK(ut_i2c_write_count == 0, "read-only remove performs zero writes");
	CHECK(ut_gpio_dir_count == 0, "read-only remove drives no GPIO");
	(void)found;
}

static void test_read_only_0_safe_off_and_watchdog(void)
{
	struct i2c_client *client;
	int found, val;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = false;
	client = make_client();
	CHECK(sc8581_probe(client) == 0, "protect-only probe succeeds");
	CHECK(g_cp != NULL && g_cp->prot_ok, "protections verified in protect-only mode");
	CHECK(ut_gpio_dir_count >= 1, "NLPM driven during non-read-only probe");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 1, "NLPM driven high during probe");
	CHECK(ut_i2c_regs[0x42] == 0, "base init skipped with enable_charge_pump=0");
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "outputs disabled during probe");
	CHECK(mipps_cp_enable_charge(true) == -EPERM, "enable_charge blocked with enable_charge_pump=0");

	/* enable_charge_pump is a 0444 module parameter in production; the test
	 * opens it explicitly to exercise the runtime safe-off paths. */
	enable_charge_pump = true;
	CHECK(sc8581_base_init_locked(g_cp) == 0,
	      "base init succeeds after the pump is enabled for runtime tests");
	CHECK(g_cp && g_cp->base_init_ok,
	      "successful base init is recorded in chip state");

	/* S-P1-12: set_revchg(false) must clear bit7:3 and read back. */
	ut_i2c_regs[0x0b] = 0xf8;
	CHECK(mipps_cp_set_revchg(false) == 0, "set_revchg(false) succeeds");
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "set_revchg(false) cleared all outputs");

	/* S-P0-03: transient I2C failures are retried on disable. */
	ut_i2c_regs[0x0b] = 0xf8;
	ut_i2c_fail_ctrl1_writes = 2;
	ut_i2c_ctrl1_write_attempts = 0;
	CHECK(sc8581_disable_outputs_locked(g_cp) == 0, "disable_outputs retries I2C write");
	CHECK(ut_i2c_ctrl1_write_attempts >= 3, "disable_outputs retried after two failures");
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "disable_outputs left bit7:3 clear");
	CHECK(!g_cp->fault_latched, "successful retry does not latch fault");
	/* Read-side transient errors are retried too. */
	ut_i2c_regs[0x0b] = 0xf8;
	ut_i2c_fail_ctrl1_reads = 2;
	ut_i2c_ctrl1_write_attempts = 0;
	CHECK(sc8581_disable_outputs_locked(g_cp) == 0, "disable_outputs retries I2C reads");
	CHECK(ut_i2c_ctrl1_write_attempts >= 1, "disable_outputs eventually writes after read retries");
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "read-retry path leaves outputs clear");

	/* Enable charge, then emulate a hardware watchdog clearing bit7. */
	CHECK(mipps_cp_enable_charge(true) == 0, "enable_charge succeeds with pump enabled");
	CHECK((ut_i2c_regs[0x0b] & 0x80) != 0 && g_cp->charge_enabled,
	      "charge enabled bit and software shadow set");
	ut_i2c_regs[0x0b] &= ~0x80;
	ut_gpio_dir_count = 0;
	sc8581_watchdog_work_fn(&g_cp->watchdog_work.work);
	CHECK(g_cp->fault_latched, "watchdog timeout latches fault");
	CHECK(!g_cp->charge_enabled, "watchdog timeout clears charge shadow");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "watchdog timeout pulls NLPM low");
	CHECK(mipps_cp_enable_charge(true) == -EIO, "fault state blocks later enable_charge");

	sc8581_remove(client);
	CHECK(g_cp == NULL, "remove after watchdog fault unregisters chip");
}

static void test_probe_error_pulls_nlpm_low(void)
{
	struct i2c_client *client;
	int found, val;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = false;
	ut_i2c_regs[0x6e] = 0x00; /* invalid device id */
	client = make_client();
	CHECK(sc8581_probe(client) < 0, "probe fails on invalid device id");
	CHECK(g_cp == NULL, "failed probe leaves no registered chip");
	CHECK(ut_gpio_dir_count >= 2, "probe drove NLPM high then pulled it low");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "probe error path leaves NLPM low");
}

static void test_disable_failure_latches_and_blocks(void)
{
	struct i2c_client *client;
	int found, val;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = true;
	client = make_client();
	CHECK(sc8581_probe(client) == 0, "probe succeeds before disable failure test");
	ut_i2c_regs[0x0b] = 0xf8;
	ut_i2c_fail_ctrl1_writes = 1000;
	CHECK(sc8581_disable_outputs_locked(g_cp) < 0, "persistent disable failure is reported");
	CHECK(g_cp->fault_latched, "disable failure latches fault");
	CHECK(mipps_cp_enable_charge(true) == -EIO, "disable failure blocks enable_charge");
	sc8581_remove(client);
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "remove still pulls NLPM low after disable failure");
	CHECK(g_cp == NULL, "remove after disable failure unregisters chip");
}

static void test_irq_fault_shuts_down(void)
{
	struct i2c_client *client;
	int found, val;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = true;
	client = make_client();
	CHECK(sc8581_probe(client) == 0, "probe succeeds before IRQ fault test");
	CHECK(mipps_cp_enable_charge(true) == 0, "enable charge before IRQ fault test");

	/* status_a bit1=0 enters the abnormal branch, 0x13 bit6 is TSHUT. */
	ut_i2c_regs[0x0a] = 0x00;
	ut_i2c_regs[0x10] = 0x00;
	ut_i2c_regs[0x13] = 0x40;
	ut_gpio_dir_count = 0;
	sc8581_irq_work_fn(&g_cp->irq_work.work);
	CHECK(g_cp->fault_latched, "IRQ fault latches fault");
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "IRQ fault disables all outputs");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "IRQ fault pulls NLPM low");
	sc8581_remove(client);
}

static void test_remove_pulls_nlpm_low(void)
{
	struct i2c_client *client;
	int found, val;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = false;
	client = make_client();
	CHECK(sc8581_probe(client) == 0, "probe succeeds before remove test");
	ut_i2c_regs[0x0b] = 0xf8;
	sc8581_remove(client);
	CHECK(g_cp == NULL, "remove unregisters chip");
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "remove clears outputs");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "remove pulls NLPM low");
}

static void test_shutdown_pulls_nlpm_low(void)
{
	struct i2c_client *client;
	int found, val;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = false;
	client = make_client();
	CHECK(sc8581_probe(client) == 0, "probe succeeds before shutdown test");
	ut_i2c_regs[0x0b] = 0xf8;
	sc8581_shutdown(client);
	CHECK((ut_i2c_regs[0x0b] & 0xf8) == 0, "shutdown clears all outputs");
	val = last_gpio_value(110, &found);
	CHECK(found && val == 0, "shutdown pulls NLPM low");
	sc8581_remove(client);
}

/* S-P1-01: a failure inside the base init sequence must abort probe and
 * never publish a charge pump that is only partially configured. */
static void test_base_init_failure_blocks_probe(void)
{
	struct i2c_client *client;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = true;
	client = make_client();
	ut_i2c_fail_reg = REG_SC8585_CFG;
	ut_i2c_fail_reg_writes = 1;
	CHECK(sc8581_probe(client) < 0,
	      "probe fails when a base init register write fails");
	CHECK(g_cp == NULL,
	      "failed base init leaves no registered charge pump");
	CHECK(ut_i2c_regs[REG_SC8585_CFG] != 0x82,
	      "failed base init write did not take effect");
}

/* S-P1-01: every output-enable path must require prot_ok, base_init_ok and
 * an unlatched fault.  Disable paths remain usable for safe shutdown. */
static void test_output_enable_gates(void)
{
	struct i2c_client *client;

	reset_mock();
	read_only_mode = false;
	enable_charge_pump = true;
	client = make_client();
	CHECK(sc8581_probe(client) == 0, "probe succeeds before output gate test");
	CHECK(g_cp && g_cp->base_init_ok,
	      "probe records a successful base init");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0xf8) == 0,
	      "probe leaves all output enables clear");

	CHECK(mipps_cp_enable_charge(true) == 0,
	      "valid base init allows charge enable");
	CHECK(mipps_cp_enable_charge(false) == 0,
	      "charge disable remains allowed");
	CHECK(mipps_cp_enable_qb(true) == 0, "QB enable allowed after valid init");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0x40) != 0, "QB bit set");
	CHECK(mipps_cp_enable_qb(false) == 0, "QB disable allowed");
	CHECK(mipps_cp_enable_ovpgate(true) == 0,
	      "OVPGATE enable allowed after valid init");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0x08) != 0, "OVPGATE bit set");
	CHECK(mipps_cp_enable_ovpgate(false) == 0, "OVPGATE disable allowed");
	CHECK(mipps_cp_enable_wpcgate(true) == 0,
	      "WPCGATE enable allowed after valid init");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0x10) != 0, "WPCGATE bit set");
	CHECK(mipps_cp_enable_wpcgate(false) == 0, "WPCGATE disable allowed");
	CHECK(mipps_cp_set_acdrv_manual(true) == 0,
	      "ACDRV manual enable allowed after valid init");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0x20) != 0, "ACDRV bit set");
	CHECK(mipps_cp_set_acdrv_manual(false) == 0, "ACDRV disable allowed");

	/* A missing/failed base init blocks every enable path. */
	g_cp->base_init_ok = false;
	CHECK(mipps_cp_enable_charge(true) == -EIO,
	      "base_init_ok=0 blocks charge enable");
	CHECK(mipps_cp_enable_qb(true) == -EIO,
	      "base_init_ok=0 blocks QB enable");
	CHECK(mipps_cp_enable_ovpgate(true) == -EIO,
	      "base_init_ok=0 blocks OVPGATE enable");
	CHECK(mipps_cp_enable_wpcgate(true) == -EIO,
	      "base_init_ok=0 blocks WPCGATE enable");
	CHECK(mipps_cp_set_acdrv_manual(true) == -EIO,
	      "base_init_ok=0 blocks ACDRV enable");
	CHECK(mipps_cp_set_revchg(true) == -EIO,
	      "base_init_ok=0 blocks reverse charging enable");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0xf8) == 0,
	      "blocked enable paths leave all output bits clear");

	/* A failed protection reprogram also blocks every enable path. */
	g_cp->base_init_ok = true;
	g_cp->prot_ok = false;
	CHECK(mipps_cp_enable_charge(true) == -EIO,
	      "prot_ok=0 blocks charge enable");
	CHECK(mipps_cp_enable_qb(true) == -EIO, "prot_ok=0 blocks QB enable");
	CHECK(mipps_cp_set_revchg(true) == -EIO,
	      "prot_ok=0 blocks reverse charging enable");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0xf8) == 0,
	      "prot_ok=0 leaves all output bits clear");

	/* A latched fault must block every enable path. */
	g_cp->prot_ok = true;
	g_cp->fault_latched = true;
	CHECK(mipps_cp_enable_charge(true) == -EIO,
	      "fault_latched blocks charge enable");
	CHECK(mipps_cp_enable_wpcgate(true) == -EIO,
	      "fault_latched blocks WPCGATE enable");
	CHECK((ut_i2c_regs[REG_CTRL1] & 0xf8) == 0,
	      "fault_latched leaves all output bits clear");
	sc8581_remove(client);
}

int main(void)
{
	ut_verbose = 0;
	test_read_only_zero_write();
	test_read_only_0_safe_off_and_watchdog();
	test_probe_error_pulls_nlpm_low();
	test_disable_failure_latches_and_blocks();
	test_irq_fault_shuts_down();
	test_remove_pulls_nlpm_low();
	test_shutdown_pulls_nlpm_low();
	test_base_init_failure_blocks_probe();
	test_output_enable_gates();
	printf("sc8581_sil: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
