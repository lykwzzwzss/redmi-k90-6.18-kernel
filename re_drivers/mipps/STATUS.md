# MiPPS / SC8581 — UNVERIFIED / No-Go

本目录是 MiPPS / SC8581 的反编译与重写材料。**未在真机验证；禁止加载或替换原厂模块，禁止用它控制真实充电。**

- 原厂二进制：`orig/mca_adsp_glink.ko`、`orig/mca_pd_auth.ko`、`orig/qcom_adsp_pd_protocol.ko`、`orig/sc8581_sy6541.ko`（只用于对照）。
- 审计（2026-12-16）：3 P0 / 12 P1 / 6 P2，判定 **No-Go**。
- 修复前审计确认 `read_only_mode=1` 时 probe 仍会写芯片/拉 NLPM；修复报告声称已改为只读路径并通过离线回归，但未经真机验证。
- 验证边界：未链接为 `.ko`、未做 modpost/签名/vermagic/CFI、未做真机 I2C/PMIC Glink/充放电测试。

完整声明：[../STATUS.md](../STATUS.md)；审计：[../AUDIT_MITEE_MIPPS_618.md](../AUDIT_MITEE_MIPPS_618.md)；修复报告：[../FIX_MITEE_MIPPS_P0_REPORT.md](../FIX_MITEE_MIPPS_P0_REPORT.md)。

