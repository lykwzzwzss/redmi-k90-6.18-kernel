# Runtime hwid symbols come from //k90/stubs:hwid in vendor_boot.
# This duplicate target only satisfies modpost for modules that depend on
# drivers/misc/hwid; it must not be packaged into vendor_dlkm.
def register_modules(registry):
    registry.register(
        name = "drivers/misc/hwid",
        out = "hwid.ko",
        # The registry only builds modules whose config is y/m; tie this
        # build-time provider to its current USB consumer.
        config = "CONFIG_QCOM_WCD_USBSS_I2C",
        srcs = [
            "drivers/misc/hwid/hwid.c",
            "drivers/misc/hwid/hwid.h",
        ],
    )
