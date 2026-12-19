# Phase 2C-v10 报告：补回 debugcc-sun / qti-ocp-notifier，解除 GPU/GX sync_state 阻塞

日期：2026-12-16  
项目目录：`/home/kokomi/projects/k90kernel`  
6.18 构建树：`/home/kokomi/kernel_work/android17-6.18`  
目标：在保留 v9 已移除 normal `H2F_MSG_START`、保留 v8 `gmu_ab` 延迟启用和 governor 加载顺序的前提下，修复 coldboot 阶段 GMU `ResMgrCalibrateDcvsLvl` error 115 / line 1232。

> 范围声明：本阶段全程离线。没有连接设备，没有运行 `adb`/`fastboot`，没有刷机。以下验证均为离线构建、模块闭包、AVB 校验、镜像解包和 QEMU smoke；**v10 尚未实机验证**。

## 1. 结论摘要

- v9 缺少原厂 vendor_dlkm 正常提供的 `debugcc-sun.ko` 和 `qti-ocp-notifier.ko`。v9 的 normal/capture ramdisk 中都没有这两个文件，`modules.load` 中也没有它们；stock 6.6 的 `vendor_dlkm/modules.load` 第 14 行和第 76 行明确加载它们。
- 缺少两个 driver 后，DT 中 `soc:qcom,cc-debug` 和 `soc:regulator-ocp-notifier` 两个 consumer 节点无人绑定。v9 dmesg 在 12.766s 记录 7 条 `sync_state() pending due to soc:qcom,cc-debug` 和 45 条 `... due to soc:regulator-ocp-notifier`；`gpu_cc-sun`、`gx_clkctl-sun`、`rpmh-regulator-gfxlvl/gmxclvl` 均未完成 sync_state，整份 v9 日志没有 `gpu_cc-sun ...: sync_state` 完成行。
- 在这些 provider 的 sync_state 完成前，pre-sync 的电压/最高档代理票不会释放：rpmh-regulator 在 probe 时注册 proxy consumer，按 DT 执行 `regulator_enable()` / `regulator_set_voltage()`，直到 sync_state 才撤销；gpucc 在 probe 时通过 `clk_vdd_proxy_vote()` 对 clock VDD 投最高档，直到 `gpu_cc_sun_sync_state()` 调用 `qcom_cc_sync_state()` 才 unvote；6.18 common 的 `rpmhpd` 也保留 sync_state 前 clamp 到最高档的逻辑。
- GMU 随后在无法按 CLX 请求下降的 GFX/GMXC 等 rail 上做 CLX DCVS 校准，以 `ResMgrCalibrateDcvsLvl` 退出，第一条 `HFI_H2F_MSG_GX_BW_PERF_VOTE` 超时。**CLX 是触发条件，缺少 consumer driver 导致的 sync_state 阻塞是根因。**
- 外部证据对应 qualcomm-linux/kernel#1551 和 Oleg Keri 的 `rpmhpd` 修复：CLX 启用时首次 GX_BW_PERF_VOTE 被 GMU 拒绝；pre-sync_state 把 gfx/gmxc 固定在高档位是故障原因；该修复已在 qcom-next 7.4-rc4 报道合入。
- `0x18080040/0x18080044/0x18080050` 恒读 0 的语义已纠正：这是 GMU 固件 `0xe580` 读取的 GX 状态字段，硬件归属为 RSCC RSC / GMU AO 调试块；`GFX_PWR_CLK_STATUS=0` 按驱动语义是 GX ON，不能据此推断 GX 未上电。本轮不把这个 0 值当作硬件损坏证据，驱动根因仍落在 sync_state 阻塞。
- v10 的修复是**打包/模块清单修复**：用 6.18 构建树构建 `debugcc-sun.ko` 和 `qti-ocp-notifier.ko`，加入 vendor_boot ramdisk，放在 `governor_msm_adreno_tz.ko` 之前，因此也在 `msm_kgsl.ko` 之前；同时补齐 `modules.dep` / `modules.alias`。没有修改任何 KGSL、CLX 表、AB 或 normal start 源码。
- v10 离线验证通过：normal/capture 分别 187/188 模块，merged 190/191；QEMU normal smoke 187 PASS、0 FAIL、0 Kernel findings。**尚未在真机上验证。**

## 2. 根因证据

### 2.1 v9 缺失的两个模块

v9 模块目录：

- `out_phase2_boot/phase2c_v9/normal/work/ramdisk/lib/modules/`
- `out_phase2_boot/phase2c_v9/capture/work/ramdisk/lib/modules/`

检查结果：

- `debugcc-sun.ko` 不存在，`qti-ocp-notifier.ko` 不存在。
- v9 `modules.load` 中这两个名字出现次数均为 0。
- v9 的模块集是 185（normal）/186（capture）；v7 的 `vendor_dlkm_618_v7.img` 只包含 3 个模块 `k90_dlkm_ready.ko`、`qcom_q6v5_pas.ko`、`goodix_core.ko`，不是原厂完整 vendor_dlkm。v7 替换原厂 vendor_dlkm 时，原厂的这两个模块没有被带入后续 ramdisk。

stock 6.6 对照：

- `k90_annibale_dump/modules/vendor_dlkm/debugcc-sun.ko`、`qti-ocp-notifier.ko` 均存在。
- `k90_annibale_dump/modules/vendor_dlkm/modules.load`：第 14 行 `debugcc-sun.ko`，第 76 行 `qti-ocp-notifier.ko`。
- `k90_annibale_dump/modules/vendor_boot/lib/modules/modules.dep`：第 30 行 qti、第 127 行 debugcc。
- stock dmesg：`[1.884321] sun-debugcc soc:qcom,cc-debug: Registered debug measure clocks`；`[2.017876] ... init_module [qti_ocp_notifier]`；`[2.911317] gpu_cc-sun 3d90000.clock-controller: sync_state`。
- stock dmesg 的 `sync_state() pending` 计数为 0。

stock DT 同时存在两个 consumer 节点：

- `k90_annibale_dump/info/fdt.dts:10093`：`qcom,cc-debug`，`compatible = "qcom,sun-debugcc"`，其 clocks 列表使用 gcc、gpucc、gxclkctl 等。
- `k90_annibale_dump/info/fdt.dts:33506`：`regulator-ocp-notifier`，`compatible = "qcom,regulator-ocp-notifier"`，其 `periph-*-supply` 指向大量 regulator。

v9 和 v10 都使用 stock DTB，节点存在；v9 缺的是 driver。

### 2.2 v9 dmesg：pending 与首次失败

日志：`out_phase2_boot/phase2c_v9/dmesg_phase2c_v9_95s.log`

sync_state 阻塞：

```text
[   12.766362] gx_clkctl-sun 3d68024.clock-controller: sync_state() pending due to soc:qcom,cc-debug
[   12.766363] gpu_cc-sun 3d90000.clock-controller: sync_state() pending due to soc:qcom,cc-debug
[   12.766517] qcom,rpmh-regulator 16500000.rsc:drv@2:rpmh-regulator-gfxlvl: sync_state() pending due to soc:regulator-ocp-notifier
[   12.766519] qcom,rpmh-regulator 16500000.rsc:drv@2:rpmh-regulator-gmxclvl: sync_state() pending due to soc:regulator-ocp-notifier
```

计数：

- `sync_state() pending due to soc:qcom,cc-debug`：7 条，包括 gx_clkctl、gpucc、gcc、eva_cc、disp_cc、cam_cc、cam_bist_mclk_cc。
- `sync_state() pending due to soc:regulator-ocp-notifier`：45 条，包括 gfxlvl、gmxclvl、mxlvl、cxlvl 等。
- `gpu_cc-sun ...: sync_state` 完成行：0 条。

首次失败：

```text
[   62.669208] adreno-gen8-gmu 3d37000.qcom,gmu: HFI Error Received: 115 1232 ResMgrCalibrateD
[   63.678210] adreno-gen8-gmu 3d37000.qcom,gmu: Ack timeout for id:30 sequence=25 ticks=0x4e70d53e/0x4f98b01d
[   63.690618] adreno-gen8-gmu 3d37000.qcom,gmu: Failed to set GPU perf idx 2, bw idx 4294902015
[   63.691276] adreno-gen8-gmu 3d37000.qcom,gmu: Suspended GMU
```

口径说明：

- 第一条 HFI Error 在 **62.669208s**；`80.165788s` 是后续重复失败中的一条，不是首次。
- 驱动日志中的 `ResMgrCalibrateD` 是消息被截断；完整名称为 `ResMgrCalibrateDcvsLvl`，错误码 115，固件行号 1232。
- `4294902015 = 0xFFFF00FF = INVALID_BW_VOTE`，是无效总线投票标记，不是实际总线档位。
- `Ack timeout for id:30` 是第一条 `HFI_H2F_MSG_GX_BW_PERF_VOTE` 之后等不到应答；`sequence=25` 是 v9 的首个超时序列。
- v9 移除 normal `H2F_MSG_START` 后仍以同一错误失败，说明 normal start 不是根因。

### 2.3 本地代码机制

- `soc-repo/drivers/regulator/rpmh-regulator.c:2111` 调用 `devm_regulator_proxy_consumer_register()`；`:2294` 把 `.sync_state` 设为 `regulator_proxy_consumer_sync_state`。
- `soc-repo/drivers/regulator/proxy-consumer.c`：注册时按 `qcom,proxy-consumer-enable` 执行 `regulator_enable()`，按 `qcom,proxy-consumer-voltage` 执行 `regulator_set_voltage()`；`regulator_proxy_consumer_sync_state()` 才 unregister 并撤销。
- stock DT 的 `rpmh-regulator-gfxlvl` 有 `proxy-supply`，子节点带 `qcom,proxy-consumer-enable` 和 `qcom,proxy-consumer-voltage = <0x40 0xffff>`。`qti-ocp-notifier` 缺失时，该 proxy consumer 一直保留。
- `soc-repo/drivers/clk/qcom/vdd-class.c:310` 的 `clk_vdd_proxy_vote()` 对 `num_levels - 1` 即最高档投票；`:328` 的 `clk_vdd_proxy_unvote()` 撤销。
- `soc-repo/drivers/clk/qcom/common.c:556` 的 `qcom_cc_sync_state()` 才调用 `clk_vdd_proxy_unvote()`。
- `soc-repo/drivers/clk/qcom/gpucc-sun.c:591` 的 `gpu_cc_sun_sync_state()` 调用 `qcom_cc_sync_state()`。
- `gx_clkctl_sun_driver` 源码中没有显式 `.sync_state` 回调；v9 日志中的 pending 行仍说明其 provider 同步被 consumer 阻塞。
- `common/drivers/pmdomain/qcom/rpmhpd.c:853` 在 `state_synced` 前把所有 vote clamp 到最高档；`:1087` 的 sync_state 才置位。

因果链：

```text
qti-ocp-notifier 缺失
  -> soc:regulator-ocp-notifier 不 probe
  -> rpmh-regulator-gfxlvl/gmxclvl 的 sync_state 不完成
  -> proxy consumer 一直 enable/设压
  -> GFX/GMXC 等 rail 不能被 CLX 校准请求拉动

debugcc-sun 缺失
  -> soc:qcom,cc-debug 不 probe
  -> gpucc/gx_clkctl 的 sync_state 不完成
  -> gpucc 的最高档 clock VDD 代理票不 unvote
  -> GPU clock provider 侧同样处于 pre-sync_state 状态

  => GMU CLX DCVS 校准失败，ResMgrCalibrateDcvsLvl
  => HFI_H2F_MSG_GX_BW_PERF_VOTE 超时
```

### 2.4 外部证据

- qualcomm-linux/kernel issue #1551：<https://github.com/qualcomm-linux/kernel/issues/1551>
  - 标题：`[Kaanapali] GPU hw init fails at boot on 7.4-rc3: GMU firmware rejects the first perf vote when CLX is enabled (ResMgrCalibrateDcvsLvl)`。
  - 现象：启用 CLX 后，首次 `HFI_H2F_MSG_GX_BW_PERF_VOTE` 超时；GMU debug queue（queue 2）报 `ResMgrCalibrateDcvsLvl`，随后停止服务；同一镜像晚些加载 msm 或重试可能成功。
- Oleg Keri 的补丁：`pmdomain: qcom: rpmhpd: don't clamp gfx and gmxc before sync_state`：<https://lore.kernel.org/lkml/20261021080517.2161-1-okerixx@gmail.com/>
  - 镜像：<https://lore-kernel.gnuweeb.org/lkml/20261021080517.2161-1-okerixx@gmail.com/>
- Oleg 的详细分析：<https://lore-kernel.gnuweeb.org/lkml/179248663855.32151.9955864156939592299@gmail.com/>
  - `gxclkctl` probe 在 0.18s runtime resume/suspend GFX/GMXC；`rpmhpd` 到 2.8s 才 sync。之后两条 rail 停在最高档；GMU 在不会移动的 rail 上做 CLX DCVS 校准，到第九级停止并报 `ResMgrCalibrateDcvsLvl`。
  - 把 gfx/gmxc 从 clamp 排除后，首次 GPU 初始化（含 CLX tables）成功。
  - 同一分析也指出：失败尝试后的 GMU 恢复是另一个问题，不应与根因混淆。
- issue 评论指出该补丁在启用 CLX 时必须，并已在 qcom-next 7.4-rc4 报道合入。

上游补丁作用于 `rpmhpd` 的 clamp；本地 6.18 vendor 树的 proxy consumer / clock VDD 代理票机制不同，但失败条件相同：**sync_state 不完成时 rail 不会被释放**。v10 没有移植 Oleg 补丁，也没有改 CLX 表；v10 补回缺失 consumer driver，使本地同步链可以向前完成。

### 2.5 关于 `0x18080040/0x18080044/0x18080050` 恒读 0

- GMU 固件 `ResMgrCalibrateDcvsLvl` 通过 `0xe580` 读取 `[0x18080040]`、`[0x18080044]`、`[0x18080050]` 的 GX 状态字段；`0x18080050` 的值按 `0xfff` 掩码取低 12 位。相关反汇编见 `gmu_resmgr_115_1232_disasm.txt`。
- 这些字段的硬件归属是 **RSCC RSC 调试块**和 **GMU AO 状态块**：在 dump section 中，RSCC 的 `+0x40/+0x44/+0x50` 对应索引 `0x14010/0x14011/0x14014`；GMU AO 对应索引 `0x20010/0x20011/0x20014`。
- section size 包含 8 字节 header；有效数据区是 `[off+8, off+size)`，解析时必须先跳过 header。
- `GFX_PWR_CLK_STATUS=0` 按驱动语义为 **GX ON**，不能解释为 GX OFF；因此 `0x18080040/44/50` 恒读 0 不能作为 GX 未上电或硬件损坏的证据。
- 驱动依据：`kgsl/adreno_gen8_gmu.c` 定义 `GX_GDSC_POWER_OFF=BIT(0)`、`GX_CLK_OFF=BIT(1)`，并用 `is_on(val) = !(val & (GX_GDSC_POWER_OFF | GX_CLK_OFF))` 判断 GX 是否上电；值为 0 时两个 OFF 位都为 0，即 GX ON。
- 本轮结论：所谓“恒读 0”并非可用的故障判据；真正确定性的失败是 GMU 在 CLX DCVS 校准阶段报 `ResMgrCalibrateDcvsLvl`，其驱动侧根因是缺少 debugcc-sun / qti-ocp-notifier 造成的 sync_state 阻塞。

## 3. v8 / v9 旧结论的处置

- **v8 AB 假设已推翻。** v8 的实机实验强制关闭 AB（`gmu_ab=0`）后仍出现相同 `ResMgrCalibrateDcvsLvl` error 115 / line 1232；AB vote 时序不是根因。
- **v9 normal `H2F_MSG_START` 假设已推翻。** v9 移除 normal start 后，首次 `id:30` 的 `sequence=25` 仍出现相同错误，`Ack timeout` 和 `Failed to set GPU perf` 仍在。
- **v9 报告把 `gpu_cc-sun sync_state` 当作排除项，这是错误的。** v9 dmesg 明确有 gpucc/gx_clkctl 的 `sync_state() pending due to soc:qcom,cc-debug`；这份日志在 v9 阶段已经存在，只是没有被当作根因证据。
- v9 的镜像、脚本、补丁、日志和报告均未被修改，作为历史记录保留；本报告负责纠正 v8/v9 的上述结论。

## 4. v10 修复内容

### 4.1 构建

没有修改 KGSL、CLX、AB、normal start 源码；v10 复用 v9 的 `msm_kgsl.ko`（`c04dcfc4...`）和两个 governor，保持 v9 的 normal start 移除结果。

新建模块的命令：

```bash
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //soc-repo:sun_perf/drivers/clk/qcom/debugcc-sun \
  //soc-repo:sun_perf/drivers/regulator/qti-ocp-notifier
```

构建结果：`Build completed successfully`，EXIT=0。首次构建耗时 25.372s；保存的日志 `out_phase2_boot/phase2c_v10_build.log` 为后续增量重建（2.164s，action cache hit），构建产物哈希与首次一致。

模块信息：

| 模块 | SHA256 | 大小 | depends | alias |
|---|---|---:|---|---|
| `debugcc-sun.ko` | `7e42c14f55c098b7c96260c3249c80237bff0f4bb7abd1c33603aae0fae1fadb` | 55536 | `clk-qcom,clk-dummy` | 无 |
| `qti-ocp-notifier.ko` | `a86c228969206f60a9f755ddf3c720ad5eb4662517b2100159974aabdea48fed` | 18424 | `qcom_ipc_logging` | `of:N*T*Cqcom,regulator-ocp-notifier` 及 `...C*` |

vermagic：`6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`。

### 4.2 模块清单和加载顺序

- normal 187 个模块；capture 188 个模块。v9 是 185/186。
- 两个新模块插在 `governor_msm_adreno_tz.ko` 之前，因此也在 `governor_gpubw_mon.ko` 和 `msm_kgsl.ko` 之前。
- 依赖顺序：`debugcc-sun.ko` 在 `clk-qcom.ko` / `clk-dummy.ko` 之后；`qti-ocp-notifier.ko` 在 `qcom_ipc_logging.ko` 之后。
- `modules.dep` 中各增加一行：
  - `/lib/modules/debugcc-sun.ko: /lib/modules/clk-dummy.ko /lib/modules/clk-qcom.ko`
  - `/lib/modules/qti-ocp-notifier.ko: /lib/modules/qcom_ipc_logging.ko`
- `modules.alias` 追加 stock 对应的两行：
  - `alias of:N*T*Cqcom,regulator-ocp-notifier qti_ocp_notifier`
  - `alias of:N*T*Cqcom,regulator-ocp-notifierC* qti_ocp_notifier`
- `debugcc-sun.ko` 没有 module alias；`modules.softdep` 保持 v9 不变。
- `modules.load` 和 `modules.load.recovery` 同步更新。
- capture 首行仍为 `k90_boot_dumper.ko`，延迟参数仍为 `k90_boot_dumper.delay_sec=95`；normal 无 dumper。
- `qcom_q6v5_pas.ko` / `goodix_core.ko` 只保留在 v7 vendor_dlkm，不在 vendor_boot normal/capture 中。

### 4.3 镜像和打包

打包脚本：`out_phase2_boot/scripts/package_phase2c_v10.sh`；日志：`out_phase2_boot/phase2c_v10_package.log`（副本 `out_phase2_boot/phase2c_v10/evidence/package_phase2c_v10.log`）。

| 产物 | SHA256 | 大小 |
|---|---|---:|
| `vendor_boot_618_phase2c_v10_avb.img` | `9539bbebd0cb8a2aa9eb8f8c3cb6dc23f834545795afde84cac361c10b5e436e` | 100663296 |
| `vendor_boot_618_phase2c_v10_capture_avb.img` | `43dc91b8e39d36f21db44a6d84a3fe296d5fdb1f15d31c76990d84cbf998c119` | 100663296 |
| `vendor_dlkm_618_v7.img`（复用，未改） | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` | 270336 |

未签名 pure 镜像：

- normal：`ce66181e303ebc39dd567aa12229c8f50675def5367a76bb91b3a18843d35fb5`，大小 11386880。
- capture：`02ce20f88342b9de2da1318ea689ab9f6fee0cbd61bf1054fce2d06c65a3c0e7`，大小 11390976。

打包结果：normal/capture 的 load/dep 均为 187/188；`RAMDISK_HASH_VERIFY=PASS`；AVB 为 96MiB、NONE footer、sha256 校验 PASS。

## 5. 离线最终验证

验证脚本：`out_phase2_boot/scripts/final_verification_phase2c_v10.sh`  
完整输出：`final_verification_phase2c_v10.txt`（以及 `out_phase2_boot/phase2c_v10/evidence/final_verification_phase2c_v10.txt`）

| 检查项 | 结果 |
|---|---|
| v10 normal/capture AVB `verify_image` | PASS / PASS |
| normal/capture DTB 与 stock 逐字节比较 | PASS / PASS |
| fstab.qcom、7 行 bootconfig 与 v9 比较 | PASS / PASS |
| normal 模块 / load / dep | 187 / 187 / 187 PASS |
| capture 模块 / load / dep | 188 / 188 / 188 PASS |
| v10 相对 v9 的模块集合 | 只新增 debugcc-sun、qti-ocp-notifier；v9 其它模块哈希全部不变 PASS |
| debugcc-sun / qti-ocp-notifier 在 msm_kgsl 前、且依赖已加载 | PASS |
| eud.ko 在 dwc3-msm.ko 前 | PASS |
| normal 合并 vendor_dlkm 后闭包 | 190，0 unresolved、0 CRC mismatch、0 bad vermagic、0 duplicate exports PASS |
| capture 合并 vendor_dlkm 后闭包 | 191，0 unresolved、0 CRC mismatch、0 bad vermagic、0 duplicate exports PASS |
| normal 独立闭包 | 187 PASS |
| capture 独立闭包 | 188 PASS |
| QEMU 6.18 normal smoke | 187 modules PASS、0 FAIL、0 Kernel findings、VERDICT PASS |
| v9/v8/v7/v6/v5 镜像保留 | PASS（AVB 哈希逐一核对） |
| `phase2c_v10_fix.patch` 应用到 v9 normal/capture 模块清单副本 | 生成结果与 v10 对应清单逐字节一致 PASS |

验证输出末尾：

```text
PHASE2C_V10_PACKAGE=PASS
PHASE2C_FINAL_VERIFICATION_V10=PASS
```

`phase2c_v10/evidence/` 还包含 module closure 的 summary/final_modules.tsv、QEMU 日志、新模块哈希、DTB/ramdisk/bootconfig 验证记录和 `modinfo_v10.txt`。

## 6. 限制与后续

- **v10 尚未实机验证。** 离线闭包只证明依赖、符号、CRC、vermagic 和模块加载关系；QEMU smoke 也没有 sun/K90 的 DT 和设备，不能证明 debugcc-sun/qti-ocp-notifier 在真机的 probe、sync_state 和 GMU 校准一定成功。
- 后续人工实机确认点：
  1. `debugcc_sun`、`qti_ocp_notifier` 已加载；`sun-debugcc ... Registered debug measure clocks` 出现。
  2. `gpu_cc-sun ...: sync_state` 出现；`gx_clkctl-sun`、`rpmh-regulator-gfxlvl/gmxclvl` 不再出现 `pending due to soc:qcom,cc-debug` / `soc:regulator-ocp-notifier`。
  3. 不再出现 `HFI Error Received ... ResMgrCalibrateD`、`Ack timeout for id:30`、`Failed to set GPU perf`。
  4. 若仍失败，先保存完整 dmesg、HFI Q0/rawdump、GMU 日志，并确认两个模块是否 probe/sync；不要在没有新证据时回到 AB 或 normal-start 结论。
- **CLX 表版本**（前序记录为 stock v1 / 6.18 v2 的差异）仍是未来候选，但 v10 没有修改它。v10 的前提判断是：v9 的 GMU 失败发生在 CLX 校准阶段，而 sync_state 阻塞足以解释；若补回模块后 sync_state 确实完成但错误仍在，下一轮应优先核对 CLX 表和 GMU 固件版本。
- v10 没有修改 `vendor_dlkm_618_v7.img`；两个新模块放在 vendor_boot，是为了在不改变 v7 产物的前提下恢复 v9 丢失的 driver。

## 7. 解码口径纠正

- `GFX_PWR_CLK_STATUS=0` 按驱动语义为 **GX ON**，不能作为 GX 未上电证据；旧分析把它当作 GX OFF 是反向误读。
- RSCC 数据区 `+0x40/0x44/0x50` 对应索引 `0x14010/0x14011/0x14014`；GMU AO 对应索引 `0x20010/0x20011/0x20014`。
- section size 包含 8 字节 header；有效数据区是 `[off+8, off+size)`，不是 `[off, off+size)`。
- `Failed to set GPU perf idx 2, bw idx 4294902015` 中的 `4294902015 = 0xFFFF00FF` 是 `INVALID_BW_VOTE`，不是实际 bus level。

## 8. 未被修改的基线

最终验证重新核对了以下产物：

- v9 normal AVB：`cee19ccc9dc5064e3444fc67faf11ba6b1a397d39097a287164542b0a40daa39`
- v9 capture AVB：`2464cc701a74b0e3cf5466a7df73f84c868065c837e7f36b6f9806201b658feb`
- v8 normal AVB：`29604578318593940db95fd99656c53dd43467a80179dfb9ffc9683a72bc4aa7`
- v8 capture AVB：`fefd840e00cef9fbd3d6f9d374cd0f09944c40d772b4b0e1ac674ae382db100a`
- v7 normal AVB：`eb76c88341449a8dcc2389a4ee91ec2a59fc396e193645a101b588760d95380f`
- v7 capture AVB：`03c9ecafa25669675653e0bc430ab81bc6620d4ef82451645765eda0deb4624a`
- `vendor_dlkm_618_v7.img`：`a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`
- v9 `msm_kgsl.ko`：`c04dcfc4f0a624761fdc3949bbe225ad52c2895f6c34f78f30b658fb8b596055`
- v9 governor 两个模块与 v8 相同：`90b89d271b93cf101c139e300c28cd72f9af15d1607809e54bef2a9048124e7f`、`cab48326cac668cca3b97b8855576bf1238f561cbf081b1bd9a8277452976a8d`

v9 及更早的脚本、镜像、源码备份和报告均未被覆盖；v9 报告作为历史记录保留。

## 9. 交付物

- 镜像：`out_phase2_boot/vendor_boot_618_phase2c_v10_avb.img`、`out_phase2_boot/vendor_boot_618_phase2c_v10_capture_avb.img`
- 打包目录：`out_phase2_boot/phase2c_v10/`，含 normal/capture 工作树和 `evidence/`
- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v10.sh`
- 验证脚本和输出：`out_phase2_boot/scripts/final_verification_phase2c_v10.sh`、`final_verification_phase2c_v10.txt`
- 模块清单补丁：`phase2c_v10_fix.patch`（仅模块清单/打包变更，不是 KGSL 源码补丁）
- 根因说明：`gmu_18080050_root_cause.txt`
- 报告：`PHASE2C_V10_REPORT.md`
- 构建与打包日志：`out_phase2_boot/phase2c_v10_build.log`、`out_phase2_boot/phase2c_v10_package.log`
- 新模块元数据：`out_phase2_boot/phase2c_v10/evidence/modinfo_v10.txt`

## 10. 参考

1. qualcomm-linux/kernel issue #1551：<https://github.com/qualcomm-linux/kernel/issues/1551>
2. Oleg Keri，`pmdomain: qcom: rpmhpd: don't clamp gfx and gmxc before sync_state`：<https://lore.kernel.org/lkml/20261021080517.2161-1-okerixx@gmail.com/>
3. Oleg Keri，CLX 失败机制分析：<https://lore-kernel.gnuweeb.org/lkml/179248663855.32151.9955864156939592299@gmail.com/>
4. Akhil P Oommen，`drm/msm/a6xx: Enable CLX feature on A840`（CLX 讨论线程）：<https://lore-kernel.gnuweeb.org/lkml/20260516-a8xx-clx-support-v1-2-62508bf651ac@oss.qualcomm.com/>
