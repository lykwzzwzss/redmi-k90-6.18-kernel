# re_drivers/ — MiTEE 与 MiPPS 反编译重写（UNVERIFIED / No-Go）

> **未验证声明（UNVERIFIED）**：本目录下的 MiTEE 与 MiPPS / SC8581 重写代码**没有在真机验证**。静态审计结论为 **No-Go**；后续源码修复仍未经最终复审、目标内核链接与真机测试。不要加载到设备，不要替换原厂模块。

## 目录

- `mitee/` — MiTEE 反编译产物、SPEC、重写源码（`src/`）、元数据（`meta/`）与原厂 `orig/mitee_dlkm.ko`。
- `mipps/` — MiPPS / SC8581 的反编译产物、SPEC、重写源码、元数据与原厂 `orig/*.ko`。
- `tests/` — UAPI 规格、ABI 检查、SC8581 仿真与宿主态单元测试。
- `refs/` — 开源参考材料。
- `dt/` — 设备树分析记录。
- `scripts/` — 测试/分析脚本。
- `AUDIT_MITEE_MIPPS_618.md` — 2026-12-16 只读静态审计（No-Go）。
- `FIX_MITEE_MIPPS_P0_REPORT.md` — 第五轮源码修复与离线验证报告。
- `SUMMARY.md`、`HAL_CROSSCHECK.md` — 汇总与 ROM/HAL 对照。
- `mitee_p0_fix.patch`、`mipps_p0_fix.patch` — 累计源码补丁。

未包含：`tools/`（Ghidra/JDK）与 `logs/`（测试对象和编译产物）。

## 当前状态

- MiTEE：**No-Go**；审计计数 9 P0 / 9 P1 / 4 P2。
- MiPPS / SC8581：**No-Go**；审计计数 3 P0 / 12 P1 / 6 P2。
- 另有 5 项集成阻塞项。
- 后续已对 12 个 P0 及部分 P1 做源码修复并通过若干离线测试；A1 整体清零/验收仍待复审，A2 的 TUI 与 secmem 仍为 BLOCKED。
- 未完成目标内核 `.ko` 的最终链接、modpost、签名、vermagic/CFI 与真机 TEE / I2C / PMIC Glink / 充放电验证。

完整状态与禁止事项见 [STATUS.md](STATUS.md)；审计与修复细节见 [AUDIT_MITEE_MIPPS_618.md](AUDIT_MITEE_MIPPS_618.md) 与 [FIX_MITEE_MIPPS_P0_REPORT.md](FIX_MITEE_MIPPS_P0_REPORT.md)。

## 原厂二进制说明

`mitee/orig/` 与 `mipps/orig/` 下的 `.ko` 是从设备/固件提取的原厂二进制，仅用于对照反编译结果与研究分析；版权归原权利人，仓库未授予再分发许可。见 [../NOTICE.md](../NOTICE.md)。

