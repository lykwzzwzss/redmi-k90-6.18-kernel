# kernel/patches/

| 补丁 | 说明 |
|---|---|
| `common-kernelsu.patch` | 相对 `common` 的 `0021d4ae8a30ec37cb8c6387556274a82767ee9f` 的 diff；修改 `bazel/modules.bzl`、`drivers/Kconfig`、`drivers/Makefile`。新增的 `drivers/kernelsu/` 在 [../common/drivers/kernelsu/](../common/drivers/kernelsu/) 单独提供。 |
| `goodix_ts_core_v8_minimal.patch` | v19 触摸最小补丁：配置文件名改为 `annibale_gtp_thp_config.ini`，ABS_MT_POSITION_X/Y 最大值改为 `panel_max_x/y - 1`。该补丁已包含在 `vendor/` 源码中。 |

历史 v9–v17 补丁见 `docs/history/patches/`；v18–v20 的验证材料见 `docs/evidence/`。

