# common/ — 修改文件与 KernelSU 3.3.1

本目录只保存 `common` 树中被本次工作修改/新增的部分，不是完整 GKI common 树。

- 上游基线：`0021d4ae8a30ec37cb8c6387556274a82767ee9f`
  - 标题：`ANDROID: rust: omit crate and impl disambiguators for KMI stability`
  - 日期：2026-12-14 11:13:23 -0800
- 修改文件：
  - `bazel/modules.bzl`
  - `drivers/Kconfig`
  - `drivers/Makefile`
- 新增目录：`drivers/kernelsu/`（KernelSU 3.3.1 源码）。

## 复现方式

```bash
git -C common checkout 0021d4ae8a30ec37cb8c6387556274a82767ee9f
git -C common apply /path/to/kernel/patches/common-kernelsu.patch
cp -a /path/to/kernel/common/drivers/kernelsu common/drivers/kernelsu
```

`common-kernelsu.patch` 是三个已跟踪文件的 diff；`drivers/kernelsu/` 是新增目录，不包含在补丁内，需要单独复制。也可以直接用本目录的三个修改文件和 `drivers/kernelsu/` 覆盖到对应位置。

本目录不包含完整的 `common` 树；提交后的最终集成结果见 [v18 报告](../../docs/reports/PHASE2C_V18_REPORT.md) 与 [KernelSU 静态审计](../../docs/evidence/v18/ksu/kernelsu_v3.3.1_static_audit.md)。

