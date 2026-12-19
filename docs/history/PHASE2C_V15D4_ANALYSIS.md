# Phase 2C-v15D4 采集分析：GDSC 在失败窗口内仍为 power-up（ON）

**日期：** 2026-12-17  
**输入：** `out_phase2_boot/phase2c_v15d4_capture/CAPTURE_REPORT.md`、`rawdump_v15d4.bin`（sha256 `1b746be23735036ddb40b14ce36a75d998daa14026f187e7fe3978f77b02c196`）。

## 1. 已证实的事实

1. v15D4 已经按 `boot_618_avb` → `vendor_dlkm_618_v7` → v15D4 `vendor_boot` 的顺序刷入 `_b`；实机复现同样的 mode2 失败 / wr_ptr timeout / kickoff timeout / panic 链。
2. 新增 `SDE_DIAG cesta_gdsc_snapshot` 在 `18.236643` 实际输出，`gdsc_ok=1` 三个 checkpoint 都是 1。
3. 三个 checkpoint（`pre_clk` / `post_clk` / `post_check`）的 GDSC 原始值完全相同：
   - `GDSCR = 0xfa22f802`：`HW_CONTROL=1`、`SW_COLLAPSE=0`、`SW_OVERRIDE=0`、`RETAIN_FF_ENABLE=1`、`PWR_ON(bit31)=1`；`CLK_DIS_WAIT=0xf`、`EN_FEW_WAIT=2`、`EN_REST_WAIT=2`。
   - `CFG_GDSCR = 0x4070000`：`GDSC_POWER_UP_COMPLETE(bit16)=1`，`GDSC_POWER_DOWN_COMPLETE(bit15)=0`。
4. DT 的 GDSC 带 `qcom,support-cfg-gdscr`，驱动 `gdsc_check_status()` 以 `CFG_GDSCR` bit16/bit15 判定 ON/OFF。因此三个时点的状态都是 **ON（power-up complete）**，没有完成 power-collapse。同段 `genpd=disp_cc_mdss_core_gdsc status=on` 与此相符。
5. 其他 v15D3 字段未变：三个 checkpoint 的 `rscc=0x0`、`pwr=0x0`、`scc_ctrl=0xf0`、`scc_ovr=0x1`、`scc_clk_gate=0x1`、`scc_hw=0x0`、`scc_flush=0x0`、`disp_cc_misc=0x11`、`clk_ret=0`。
6. 时间线：`18.236567` mode2 trial=10 status=0 → `18.236610` ret=-16 → `18.236643` GDSC 快照 → `18.342696` POST_ENABLE → `18.611131` wr_ptr wait failed → `18.916577` kickoff timed out → `19.059735` panic。较 v15D3 整体提前约 0.3 s，故障链未变。

## 2. 判读

- **最能确定的是：GDSC 在失败窗口的三个观测时点没有掉电。** 这里不是用 `genpd status` 推断，而是直接读到了 `CFG_GDSCR` 的 power-up/down complete 原始位。
- 这支持“mode2 失败是 GDSC 未完成 collapse 的结果”，而不支持“GDSC 其实已经 collapse、只是 RSCC 读数异常”。但两点必须保留：
  - 只有三个离散时点，不是全程连续记录；
  - GDSC 未 collapse 与 `RSCC` BIT(12)=0 是相互一致的状态，不能把两者当作两条独立证明。
- `GDSCR` 的 `HW_CONTROL=1`、`RETAIN_FF_ENABLE=1` 以及等待字段，与该 GDSC 的 `.flags` / 初始化值相符，**本身不是异常**。GDSC 的 `SKIP_DIS` 分支还会在 genpd disable 时跳过软件关 GDSC。
- **目前仍未解释“为什么 GDSC 没有进入 power-collapse”。** 候选包括 Cesta 时钟顺序（先关 clocks 再轮询）、HW control 路径下其他硬件/固件 vote、`SKIP_DIS`/GDSC 的预期状态、RSCC 自身行为等。Cesta branch/core/xo 的 enable count 仍不可得；`clk_ret=0`、`clk_get_rate=19.2MHz` 仍不能作为 enable count。

## 3. 下一步建议

优先做**单变量时钟顺序对照实验（v15D5）**：只把 `sde_cesta_resource_disable()` 里的 `msm_dss_enable_clk(..., false)` 延后到 mode2 轮询之后（或者仅在轮询期间保持 Cesta 时钟打开），保留 v15D3/v15D4 全部只读快照。判据：

- 若 `rscc` BIT(12) 出现（并伴随 `CFG_GDSCR` 从 power-up 转为 power-down complete），则支持“先关 Cesta 时钟导致 mode2/GDSC collapse 未完成”的假说；
- 若时钟保持期间仍为 0 且 GDSC 仍 ON，则重心转向 HW control/SKIP_DIS 路径、其他消费者或 RSCC/固件，并考虑增加实际时钟门控状态或更长时间只读观察。

若暂时不做顺序实验，也可先只读观察 500 µs 窗口之后更久（例如 10–20 ms）的 `rscc`/GDSC 是否最终变化，以排除单纯超时过短；这仍需下一轮构建/实机采集，不属于本轮结论。

**结论边界：** 本轮排除了“GDSC 在观测窗口内真正 collapse”的可能性，没有证明 mode2 失败的最终根因，也没有把 `-EBUSY` 或 panic 路径改成修复。
