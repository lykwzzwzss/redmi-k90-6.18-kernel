# kernel/ — REDMI K90 6.18 内核源码快照

本目录是 REDMI K90（annibale / SM8750）Android 17 6.18 移植所使用的**修改后内核源码**。它不是完整 AOSP 内核树，也不包含构建工具链；完整构建需要 Android 17 `android17-6.18` 工作树与 prebuilts。

## 目录

| 路径 | 内容 | 约大小 |
|---|---|---:|
| `soc-repo/` | Qualcomm vendor 内核模块源码；本次 v13–v18 的相关改动在该目录树中 | 35M |
| `vendor/` | Xiaomi vendor 源码，包含本次修改的 `warsaw/goodix_9916k/goodix_ts_core.c` | 14M |
| `kgsl/` | `msm_kgsl` 源码 | 5.7M |
| `k90/` | K90 的 stub 与第一阶段配置 | 84K |
| `build/` | Kleaf / Bazel 扩展与构建规则 | 5.2M |
| `k90-opt/` | Rust / eBPF / KSU module 源码、配置与 `dist/`；不含 `target/` | 1.4M |
| `common/` | 仅 3 个被修改文件与新增的 `drivers/kernelsu/`（KernelSU 3.3.1） | 840K |
| `patches/` | `common-kernelsu.patch` 与 `goodix_ts_core_v8_minimal.patch` | 12K |

这些目录已按目录整体复制；`soc-repo`、`vendor`、`kgsl`、`k90`、`build` 没有上游 git 历史，只有源码快照。

## common 改动

- 基线 commit：`0021d4ae8a30ec37cb8c6387556274a82767ee9f`（`ANDROID: rust: omit crate and impl disambiguators for KMI stability`，2026-12-14）。
- 修改文件：`bazel/modules.bzl`、`drivers/Kconfig`、`drivers/Makefile`。
- 新增目录：`drivers/kernelsu/`（KernelSU 3.3.1）。
- 完整 common 树不在本仓库；应用方法见 [common/README.md](common/README.md) 与 [patches/README.md](patches/README.md)。

## 路径与构建

把本目录的 `soc-repo/`、`vendor/`、`kgsl/`、`k90/`、`build/` 对应到 `android17-6.18` 工作树，并在 `common/` 中合入上述改动。触摸模块的示例构建命令：

```bash
cd <android17-6.18>
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/xiaomi/proprietary/touch/driver:sun_perf_goodix_core
```

完整构建与校验以 [v18](../docs/reports/PHASE2C_V18_REPORT.md)、[v19](../docs/reports/PHASE2C_V19_REPORT.md) 报告与 [scripts/](../scripts/README.md) 为准。

## 回归约束

- `msm_kgsl.ko` 不改动；保留 v13 DRM fops、v14 SMMU/mem_buf、v15/v16 WB+DP+DP-PLL stub、v17 `qrtr-smd.ko`、v18 `qcom-pon.ko` 与内置 KernelSU 3.3.1。
- 历史镜像哈希与验证结果见 `docs/reports/`。

## 不包含

完整的 `common/`、`prebuilts/`、`out/`、`.repo/`、`bootable/`、`u-boot/`、`external/`、原厂 6.6.57 参考树与 96 MiB 镜像均不在本仓库。

