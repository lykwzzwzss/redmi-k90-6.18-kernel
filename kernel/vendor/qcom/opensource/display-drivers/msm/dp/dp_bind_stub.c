// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2024-2025 Qualcomm Innovation Center, Inc. All rights reserved.
 */

/*
 * Bind-only consumer shim for qcom,dp-display and qcom,dp-pll-3nm-v1 while
 * full DP is disabled.
 *
 * disp_cc-sun's sync_state() is blocked while any DT clock consumer has not
 * probed. Full DP cannot be enabled in this GKI image because none of the
 * drm_dp_* helper symbols are exported. This driver only claims the DP
 * display and PLL platform devices so fw_devlink marks the consumers bound;
 * it does not touch DP hardware, clocks, regulators, DRM, or USB-C altmode.
 * The real DP driver provides these entry points when CONFIG_DRM_MSM_DP is
 * enabled.
 */

#include <linux/init.h>
#include <linux/kconfig.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>

#include "msm_drv.h"

#if !IS_ENABLED(CONFIG_DRM_MSM_DP)

static int msm_dp_bind_stub_probe(struct platform_device *pdev)
{
	dev_info(&pdev->dev, "bound only for dispcc sync_state (full DP disabled)\n");
	return 0;
}

static const struct of_device_id msm_dp_bind_stub_match[] = {
	{ .compatible = "qcom,dp-display" },
	{ .compatible = "qcom,dp-pll-3nm-v1" },
	{ }
};

static struct platform_driver msm_dp_bind_stub_driver = {
	.probe = msm_dp_bind_stub_probe,
	.driver = {
		.name = "msm_dp_bind_stub",
		.of_match_table = msm_dp_bind_stub_match,
		.suppress_bind_attrs = true,
	},
};

void __init dp_display_register(void)
{
	platform_driver_register(&msm_dp_bind_stub_driver);
}

void __exit dp_display_unregister(void)
{
	platform_driver_unregister(&msm_dp_bind_stub_driver);
}

#endif /* !CONFIG_DRM_MSM_DP */
