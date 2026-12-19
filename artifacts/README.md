# artifacts/ — 小型最终产物

本目录只保留两个小型产物；96 MiB 的 `boot` / `vendor_boot` 镜像未纳入仓库。

| 文件 | SHA256 | 大小 | 状态 |
|---|---|---:|---|
| `vendor_dlkm_618_v20.img` | `8887ba8bf8d1caa2fce501b61a3c864eb38777ddfe2ec3e3688ceff88387d06f` | 270336 B | 与 `vendor_dlkm_618_v8.img` 字节相同；含 v19 触摸修复；离线校验通过，**未真机刷入** |
| `goodix_core.ko` | `c6a0f149a853e23b2cb715804f407d2a69dee0d55159f8ede0b2eb23732a34fb` | 559656 B | 6.18 触摸模块；`depends=xiaomi_touch`；离线构建并通过闭包检查，**未真机加载** |

供定位 v18/v20 基线但**未包含**在本仓库的镜像：

| 文件 | SHA256 | 大小 | 说明 |
|---|---|---:|---|
| `boot_618_v18_ksu_avb.img` | `5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0` | 96 MiB | v18 基线；v20 的 `boot` 与其字节相同 |
| `vendor_boot_618_phase2c_v18_avb.img` | `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8` | 96 MiB | v18 基线；v20 的 `vendor_boot` 与其字节相同 |
| `vendor_dlkm_618_v7.img` | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` | 270336 B | v18 使用的旧 vendor_dlkm |
| `vendor_boot_618_phase2c_v18_battery_candidate_avb.img` | `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec` | 96 MiB | battery candidate；**未验证** |

另有 `k90-opt` 的发布压缩包位于 `kernel/k90-opt/dist/`（`k90-opt-ksu-v0.3.0.zip` 等），未重复放入本目录。

v20 的 `vendor_dlkm` 与 v8 字节相同；v20 没有新增编译。详见 [../docs/reports/PHASE2C_V20_REPORT.md](../docs/reports/PHASE2C_V20_REPORT.md) 与 [../docs/reports/PHASE2C_V19_REPORT.md](../docs/reports/PHASE2C_V19_REPORT.md)。

