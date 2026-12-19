// SPDX-License-Identifier: GPL-2.0-only
/* Host-side test for the safe TUI degradation (A2/M-P1-03). */
#include <ut_kernel.h>
#include <stdio.h>
#include "../../mitee/src/mitee_tui.c"

static int failures;
static int checks;

#define CHECK(cond, msg) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
	} \
} while (0)

static int connect_calls;
static int signal_calls;

int mitee_smc_notify_connect(u32 a, u32 b)
{ (void)a; (void)b; connect_calls++; return 0x1234; }
int mitee_smc_notify_signal(u32 a, u32 b, u32 c)
{ (void)a; (void)b; (void)c; signal_calls++; return 0; }

int main(void)
{
	ut_verbose = 0;
	CHECK(mitee_tui_init() == -EOPNOTSUPP,
	      "TUI init returns -EOPNOTSUPP while firmware RPC 0x5a is unverified");
	CHECK(g_tui == NULL, "TUI init does not create the device state");
	CHECK(connect_calls == 0,
	      "disabled TUI init does not call SMC notify connect");
	CHECK(signal_calls == 0,
	      "disabled TUI init does not call SMC notify signal");
	mitee_tui_exit();
	CHECK(g_tui == NULL, "TUI exit is safe after disabled init");
	CHECK(!mitee_tui_respond(1, "x", 1),
	      "TUI respond reports false while disabled");
	printf("mitee_tui: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
