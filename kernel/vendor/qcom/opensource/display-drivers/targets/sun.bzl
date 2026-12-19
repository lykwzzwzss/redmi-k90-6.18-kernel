load(":display_modules.bzl", "display_driver_modules")
load(":display_driver_build.bzl", "define_target_variant_modules")

def define_sun():
    define_target_variant_modules(
        target = "sun",
        variant = "perf",
        registry = display_driver_modules,
        modules = [
            "msm_drm",
        ],
        # K90 display bring-up set.  The DT connectors list requires DSI,
        # SMMU and CESTA component providers; RSC is enabled as well.
        # disp_cc-sun sync_state waits for every DT consumer to probe:
        # - WB: enable the normal SDE writeback driver for wb-display@1/2.
        # - DP: full DP cannot load because this GKI exports no drm_dp_*
        #   helpers; CONFIG_DRM_MSM_DP stays off and the bind-only shim
        #   selects CONFIG_DRM_MSM_DP_BIND_STUB for qcom,dp-display.
        # Optional downstream features (HDCP, SMMU proxy, MMRM, HW fences,
        # external display, VM, Xiaomi mi_disp) stay off.
        # v15d diagnostic: compile the SDE VA-minidump registration path so
        # the next panic rawdump can carry SDE register/evtlog snapshots.
        # This is instrumentation only, not a root-cause fix.
        config_options = [
            "CONFIG_DRM_MSM_SDE",
            "CONFIG_SYNC_FILE",
            "CONFIG_DRM_MSM_DSI",
            # Bind-only qcom,dp-display shim; full DP is intentionally off.
            "CONFIG_DRM_MSM_DP_BIND_STUB",
            "CONFIG_DSI_PARSER",
            "CONFIG_DRM_SDE_RSC",
            "CONFIG_DRM_SDE_WB",
            "CONFIG_DRM_SDE_CESTA",
            # sde_cesta calls crm_get_device(); without this option crm.h
            # selects the -ENODEV stub instead of the real crm-v2 export.
            "CONFIG_QCOM_CRM_V2",
            "CONFIG_QCOM_VA_MINIDUMP",
            "CONFIG_QCOM_MDSS_PLL",
            "CONFIG_THERMAL_OF",
            "MI_DISPLAY_MODIFY",
            "CONFIG_QCOM_MEM_BUF_DEV",
        ],
    )
