# docs/ — 报告、证据与历史

最新状态请先读：

- [PHASE2C_V20_REPORT.md](reports/PHASE2C_V20_REPORT.md) — 当前最新结论（触摸复核 + ADB 掉线定位）。
- [PHASE2C_V19_REPORT.md](reports/PHASE2C_V19_REPORT.md) — 触摸修复。
- [PHASE2C_V18_REPORT.md](reports/PHASE2C_V18_REPORT.md) — 6.18 基线（KernelSU 3.3.1 + qcom-pon）。

## 目录

### `reports/`

- `PHASE2C_V18_REPORT.md`、`PHASE2C_V19_REPORT.md`、`PHASE2C_V20_REPORT.md`。
- `INDEPENDENT_REVIEW_v18.md`：v18 独立评审。
- `READINESS_REPORT_v18.md`：v18 构建就绪性报告。

### `evidence/`

- `v18/`：v18 的模块哈希、验证脚本、日志与静态审计（13M）。
- `v19/`：触摸 HAL 反汇编、goodix 源码 diff、构建日志与闭包结果。
- `v20/`：触摸复核、ADB 掉线证据、宿主建议、设备端黑盒脚本与源码 diff。
- `v18_readiness/`：v18 readiness 的原始材料。

### `history/`

从原工作区顶层收集的历史材料，**不是当前状态**，其中的路径（如 `/home/kokomi/...`）与镜像名是当时的环境记录：

- `*.md`：v9–v17 各阶段报告、交接文档、环境审计等。
- `final_verification_*.txt`：各阶段验证输出。
- `root-cause/`：显示、GPU、SMMU 等根因分析文本。
- `patches/`：v9–v17 的历史补丁。
- `logs/`：v12 实机日志。
- `WORKSPACE_CLEANUP_2026-12-18.tsv`：工作区清理记录。

历史文件保留原状，未做内容修订。若与 v18/v19/v20 报告冲突，以最新报告为准。

`re_drivers/` 的审计与修复报告不在本目录，见 [../re_drivers/README.md](../re_drivers/README.md) 和 [../re_drivers/STATUS.md](../re_drivers/STATUS.md)。

