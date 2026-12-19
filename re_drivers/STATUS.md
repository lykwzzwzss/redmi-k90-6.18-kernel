# re_drivers 状态：UNVERIFIED / No-Go

**结论：MiTEE 与 MiPPS / SC8581 均未验证，禁止直接加载或替换原厂模块。**

## 审计事实（2026-12-16，修复前）

| 模块 | 判定 | P0 | P1 | P2 |
|---|---|---:|---:|---:|
| MiTEE | **No-Go** | 9 | 9 | 4 |
| MiPPS / SC8581 | **No-Go** | 3 | 12 | 6 |
| 合计 | — | 12 | 21 | 10 |

另有 5 项集成阻塞项。审计的验证边界：只做了逐文件 clang 编译与 `nm` 符号核对；没有链接 `.ko`、modpost、签名、vermagic/CFI 检查，也没有真机 I2C、PMIC Glink、TEE 调用或充放电实验。

审计中的代表性 P0 问题包括：

- MiTEE：消息发送长度被截断到 0x28、普通 SHM memref 线格式错误、kernel/RPC SHM 分配与生命周期缺陷、SHM id 跨 context 隔离缺失、SCM 权限方向错误；当前版本连握手和基本 TEE 调用都无法成立，并存在本地安全缺陷。
- MiPPS / SC8581：修复前 `read_only_mode=1` 下 probe 仍写 REG_CTRL1、保护寄存器、IRQ mask、0x84 并拉 NLPM GPIO；remove/shutdown 对 I2C 失败无兜底、无 watchdog 超时处理。

## 后续修复（第五轮）

- 报告称已完成 12 个 P0（MiTEE 9 个 + SC8581 3 个）、2 个紧耦合 P1 以及复审项的源码修复与离线回归。
- 报告同时明确：A1 整体是否清零与整体验收仍待 Lead 复审；A2 的 TUI 与 secmem 继续安全降级，完整功能标记 BLOCKED。
- 目标内核的真实链接、目标符号闭包与运行时行为仍是 UNVERIFIED；没有在真机上验证。
- `read_only_mode=1` 的只读路径是修复报告中的设计声明与离线测试结果，不能替代真机验证；在验证前不要把它当作安全互锁。

## 禁止事项

- 不要 `insmod` / `modprobe`，不要替换原厂 `mitee_dlkm.ko`、`sc8581_sy6541.ko` 等模块。
- 不要用 MiTEE 服务 Keymint、锁屏或指纹；不要用 MiPPS 控制真实电池充电。
- 不要把本目录的代码当作已经过安全审计的产品代码。
- 在带电池手机上做任何后续台架验证前，先准备硬件级断电/保护方案与回滚路径。

## 后续必须完成的验证

1. 对当前源码做最终复审，清零 A1 并处理 A2 的 BLOCKED 项或明确永久降级范围。
2. 在目标 6.18 配置下链接 `.ko`，运行 modpost、签名、vermagic/CFI 与符号闭包检查。
3. 真机分阶段验证，覆盖 TEE 握手/基本调用、TUI/secmem 降级行为、I2C/PMIC Glink 与充放电保护。
4. 在此之前保持原厂模块与充电链路不变。

详见 [AUDIT_MITEE_MIPPS_618.md](AUDIT_MITEE_MIPPS_618.md)、[FIX_MITEE_MIPPS_P0_REPORT.md](FIX_MITEE_MIPPS_P0_REPORT.md) 与 [SUMMARY.md](SUMMARY.md)。

