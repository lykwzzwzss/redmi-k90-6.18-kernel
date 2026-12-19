# Phase 2C-v11 报告：修复 qcom-spmi-sdam 非法 bits 导致的 ocp-log@76 注册失败

日期：2026-12-16  
项目目录：`/home/kokomi/projects/k90kernel`  
6.18 构建树：`/home/kokomi/kernel_work/android17-6.18`  
目标：不修改原厂 DTB、不修改 GKI 6.18 Image，仅重编 `nvmem_qcom-spmi-sdam.ko`，让 `sdam@7000` 的合法子 cell `ocp-log@76` 恢复注册，从而解除 `qti-ocp-notifier` 及 45 路 `rpmh-regulator` 的 sync_state 阻塞。

> **范围声明**：本阶段全程离线。没有连接设备，没有运行 `adb`/`fastboot`，没有刷机。所有结论来自离线构建、模块闭包、AVB 校验、镜像解包与 QEMU 仿真。**v11 尚未在真机上验证；本轮结束即停止，等待审查。**

## 1. 结论摘要

- v10 已确认 `debugcc-sun.ko` 生效：dmesg `[1.354630] gpu_cc-sun 3d90000.clock-controller: sync_state` 完成，v10 中已无 `soc:qcom,cc-debug` pending。这一部分不再修改。
- v10 唯一剩余的 SDAM/OCP 阻塞链完整闭合：`sm1510_present@5d` 的 `bits = <5 5>` 相对于 1 字节的 `reg` 越界，6.18 nvmem core 返回 `-EINVAL`，导致整个 `sdam@7000` 注册失败；同级的 `ocp-log@76` 因此无法注册。`qti-ocp-notifier` 在 `ocp_log` cell 上永久 deferred，进而让 45 路 `rpmh-regulator` 的 sync_state 全部 pending，其中包括 `gfxlvl` 和 `gmxclvl`。
- v11 只修改 `soc-repo/drivers/nvmem/qcom-spmi-sdam.c`。驱动在注册 nvmem 设备前自行解析 `sdam` 的直接子节点，沿用 legacy fixed-cell 规则（`reg = <offset len>` + 可选 `bits = <bit_offset nbits>`）；遇到 `bit_offset + nbits > bytes * 8` 时打印 `dev_warn` 并把 `nbits` 夹紧到 `bytes * 8 - bit_offset`，其他非法 bits 跳过。`sm1510_present@5d` 从 5 bits 夹紧为 3 bits，`ocp-log@76` 保持 6 字节。
- 重要实现偏差：`nvmem_add_one_cell()` 在源码中虽然带有 `EXPORT_SYMBOL_GPL`，但本 GKI 内核配置了 `CONFIG_TRIM_UNUSED_KSYMS=y`，且该符号不在模块符号表 `Module.symvers` 中，vmlinux 也没有 `__ksymtab_nvmem_add_one_cell`；直接调用会在 modpost 阶段报 `undefined`。因此改用 `nvmem_config.cells` 数组：core 会在 `device_add()` 之前通过内部 `nvmem_add_cells()` 调用 `nvmem_add_one_cell()`，并把 `info.np` 保存为 cell 的 phandle 关联。功能目标不变，而且避开了“先注册 provider、后补 cell”的窗口。
- v11 新增模块 `nvmem_qcom-spmi-sdam.ko` SHA256 为 `d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817`，大小 16256 字节。normal/capture 模块数保持 187/188；相对 v10 只有该模块变化，其余 186/187 个模块哈希完全不变，`modules.load`、`modules.load.recovery`、`modules.dep`、`modules.alias`、`modules.softdep` 逐字节不变。
- 目标 QEMU 合成 DT 回归通过：复刻 `sdam@7000`、非法 `sm1510_present@5d (reg=<0x5d 1>, bits=<5 5>)`、合法 `ocp-log@76 (reg=<0x76 6>)` 后，驱动成功注册，警告显示将 nbits 从 5 夹紧为 3，`ocp-log@76` 与 `sm1510_present@5d` 两个 phandle consumer 都读取成功，**没有出现 `Failed to register SDAM nvmem device rc=-22`**。
- 全量离线验证通过：AVB `verify_image` PASS；DTB/fstab/bootconfig 与 stock/v10 一致（bootconfig 7 行）；standalone 闭包 187/188、merged 闭包 190/191，均为 0 unresolved / 0 CRC mismatch / 0 bad vermagic / 0 duplicate exports；QEMU 6.18 normal 187 模块 smoke 为 187 PASS、0 FAIL、0 Kernel findings；v11 之前的 21 个镜像文件哈希全部不变。
- **v11 未连接设备、未刷机、未真机验证。** 目标 QEMU 测试只验证驱动解析、cell 注册与 phandle 解析，不等价于真实 SPMI SDAM 硬件访问或真实 `qti-ocp-notifier` 完整 probe。

## 2. v10 实机证据与根因链

### 2.1 dmesg 因果链

日志：`out_phase2_boot/phase2c_v10/dmesg_phase2c_v10_95s.log`。

```text
[    0.819260][   T75] gpu_cc-sun 3d90000.clock-controller: Registered GPU CC clocks
[    0.855163][  T123] nvmem spmi_sdam1: nvmem: invalid bits on /soc/qcom,spmi@c42d000/qcom,pmk8550@0/sdam@7000/sm1510_present@5d
[    0.855284][  T123] qcom,spmi-sdam c42d000.qcom,spmi:qcom,pmk8550@0:sdam@7000: Failed to register SDAM nvmem device rc=-22
[    1.354630][   T75] gpu_cc-sun 3d90000.clock-controller: sync_state
[   12.510464][  T452] platform soc:regulator-ocp-notifier: deferred probe pending: platform: wait for supplier /soc/qcom,spmi@c42d000/qcom,pmk8550@0/sdam@7000/ocp-log@76
[   12.510618][  T452] qcom,rpmh-regulator 16500000.rsc:drv@2:rpmh-regulator-gfxlvl: sync_state() pending due to soc:regulator-ocp-notifier
[   12.510619][  T452] qcom,rpmh-regulator 16500000.rsc:drv@2:rpmh-regulator-gmxclvl: sync_state() pending due to soc:regulator-ocp-notifier
```

对整份 v10 dmesg 的唯一化统计（完整输出见 `out_phase2_boot/phase2c_v11/evidence/v10_dependency_analysis.txt`）：

- `sync_state() pending due to soc:regulator-ocp-notifier`：**45** 条，对应 45 个不同的 `rpmh-regulator-*`，含 `gfxlvl`、`gmxclvl`、`mxlvl`、`cxlvl`、`mxclvl`、`ebilvl`、`mmcxlvl`、`lmxlvl`、`msslvl`、`nsp*`、`bobb*`、`ldob*`、`ldod*`、`ldof*`、`ldog*`、`smpd*`、`smpf5`、`smpg1/3/4`。
- `deferred probe pending`：整份日志只有 1 条，即 `soc:regulator-ocp-notifier` 在等 `.../sdam@7000/ocp-log@76`。
- `sync_state() pending due to soc:qcom,cc-debug`：**0** 条；v10 已验证 debugcc 修复生效。
- `gpu_cc-sun ... sync_state` 完成行：存在（1.354630）。
- 日志里还有 cnss、cvp、cam、display、sensor 等其它子系统的 `sync_state() pending`，但它们不是 `rpmh-regulator` 的阻塞原因，也不在 `ocp-notifier` 依赖链上。

### 2.2 qti-ocp-notifier 的 nvmem 依赖

`soc-repo/drivers/regulator/qti-ocp-notifier.c` 的 probe 先读取必需的 `ocp_log` cell：

```c
ocp_dev->ocp.nvmem_cell = devm_nvmem_cell_get(&pdev->dev, "ocp_log");
if (IS_ERR(ocp_dev->ocp.nvmem_cell)) {
    ret = PTR_ERR(ocp_dev->ocp.nvmem_cell);
    if (ret != -EPROBE_DEFER)
        dev_err(&pdev->dev, "failed to get nvmem cell, ret=%d\n", ret);
    return ret;
}
```

随后 `alarm_notifier_init()` 再读取 `alarm_log`；缺失 `alarm_log` 时对 `-EPROBE_DEFER` 返回 defer，其它错误视为可选。v10 日志中 `ocp-log@76` 位于 `sdam@7000`，`alarm-log@76` 位于 `sdam@7100`；只有 `sdam@7000` 报注册错误，所以只需要恢复 `sdam@7000` 及其两个 cell。

### 2.3 原厂 DT 的非法 cell

`k90_annibale_dump/info/fdt.dts:12725`：

```dts
sdam@7000 {
    compatible = "qcom,spmi-sdam";
    reg = <0x7000>;
    #address-cells = <0x01>;
    #size-cells = <0x01>;
    phandle = <0x70f>;

    sm1510_present@5d {
        reg = <0x5d 0x01>;        // 1 byte = 8 bits
        bits = <0x05 0x05>;        // bit_offset=5, nbits=5 -> 5 + 5 = 10 > 8
        phandle = <0x710>;
    };

    ocp-log@76 {
        reg = <0x76 0x06>;
        phandle = <0x679>;
    };
};
```

`regulator-ocp-notifier` 节点在 `fdt.dts:33506`，其 `nvmem-cells = <0x679 0x67a>`，`nvmem-cell-names = "ocp_log", "alarm_log"`。其中 `0x679` 就是 `ocp-log@76`。DTB 不修改。`sm1510_present@5d` 的 phandle `0x710` 在 DT 中没有 consumer；将其夹紧为 3 bits 不会影响现有消费者。

### 2.4 nvmem core 的行为

6.18 的 `common/drivers/nvmem/core.c`：

- `nvmem_register()` 在 `config->add_legacy_fixed_of_cells` 为 true 时调用 `nvmem_add_cells_from_legacy_of()`（1006-1010 行）；为 false 时只跳过 legacy OF child 扫描，`nvmem_add_cells_from_fixed_layout()` 仍然执行。
- 该函数内部的 `nvmem_add_cells_from_dt()` 在调用 `fixup_dt_cell_info` 之前就会校验 bits（816-822 行），越界时返回 `-EINVAL` 并释放 child；因此**不能**通过 `fixup_dt_cell_info` 在核心内部“修正后继续”。
- `nvmem_add_one_cell()` 位于 647-667 行并带 `EXPORT_SYMBOL_GPL`；但本 GKI 的最终 `Module.symvers` 中没有它，vmlinux 也没有 `__ksymtab_nvmem_add_one_cell`。`kernel_aarch64_dot_config` 中 `CONFIG_TRIM_UNUSED_KSYMS=y`、`CONFIG_UNUSED_KSYMS_WHITELIST="abi_symbollist.raw"`。直接调用时 modpost 报：

```text
ERROR: modpost: "nvmem_add_one_cell" [nvmem_qcom-spmi-sdam.ko] undefined!
```

证据：`out_phase2_boot/phase2c_v11/evidence/nvmem_export_analysis.txt`。

- `nvmem_register()` 对 `config->cells` 的处理在 1000-1004 行，调用内部 `nvmem_add_cells()`，后者调用内部的 `nvmem_add_one_cell()`；每个 cell 的 `info.np` 会被保存为 `nvmem_cell_entry.np`。这些 cell 在 `device_add()` 之前完成添加。

因此 v11 使用 `nvmem_config.cells`，而不是在驱动里直接调用被裁剪掉的外部符号。`add_legacy_fixed_of_cells` 置为 false，`of_node` 显式指向 `pdev->dev.of_node`，避免核心重复扫描并保证 `of_nvmem_cell_get()` 能按子节点 phandle 找到 cell。

## 3. v11 改动说明

改动文件：`soc-repo/drivers/nvmem/qcom-spmi-sdam.c`（构建目标使用 `soc-repo` 下的副本；`common/` 下的同源文件未修改，也不参与该 target）。

核心逻辑：

1. `sdam_parse_legacy_cells()` 统计 `dev->of_node` 下带 `reg` 属性的直接子节点，分配 `nvmem_cell_info` 数组，然后逐个解析：
   - `reg = <offset bytes>`；`reg` 长度不足 8 字节时打印 `dev_warn` 并跳过该 cell，不使整个 SDAM 注册失败；
   - 可选 `bits = <bit_offset nbits>`；若 `nbits == 0` 或 `bit_offset >= bytes * 8`，打印 `dev_warn` 并跳过；
   - 若 `nbits > bytes * 8 - bit_offset`，打印 `dev_warn` 并夹紧为 `bytes * 8 - bit_offset`；
   - cell 名称使用与 core 一致的 `%pOFn` 格式，`info.np = of_node_get(child)`，保证 phandle 查找可用。
2. 将数组挂到 `sdam_config.cells` / `ncells`，设置 `add_legacy_fixed_of_cells = false` 与 `of_node = pdev->dev.of_node`，再调用 `devm_nvmem_register()`。
3. 注册成功后释放驱动自己分配的 cell 名称，并把 `of_node` 引用所有权交给 nvmem core。注册失败时只清理名称，避免对 core 可能已经释放的 `np` 引用重复 `of_node_put()`。

对 `sdam@7000` 的结果：`sm1510_present@5d` 以 `bit_offset=5, nbits=3, bytes=1` 注册，`ocp-log@76` 以 `offset=0x76, bytes=6` 注册；SDAM provider 本身注册成功。

没有修改：GKI Image、原厂 DTB、KGSL/CLX/AB/normal start、v10 的 `debugcc-sun.ko` 和 `qti-ocp-notifier.ko`，以及 `vendor_dlkm_618_v7.img`。

## 4. 构建结果

命令：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  //soc-repo:sun_perf/drivers/nvmem/nvmem_qcom-spmi-sdam
```

结果：

- 首次按“直接调用 `nvmem_add_one_cell()`”实现时，modpost 因该符号未导出而失败；改用 `nvmem_config.cells` 后构建成功。
- 最终增量构建：`BUILD_RC=0`，日志 `out_phase2_boot/phase2c_v11_build.log`。
- `nvmem_qcom-spmi-sdam.ko`：16256 字节，SHA256 `d7607130c464423ccd90d131714d13656109f2a6c8715376274b12c8509a3817`。
- `.modinfo`：`depends=` 为空；别名保持 `of:N*T*Cqcom,spmi-sdam`；vermagic 为 `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`。完整元数据见 `out_phase2_boot/phase2c_v11/evidence/modinfo_v11.txt`。
- 相对 v10，normal 187 个模块中只有 `nvmem_qcom-spmi-sdam.ko` 改变（其余 186 个不变）；capture 188 个模块中只有它改变（其余 187 个不变）。

## 5. 验证结果

### 5.1 目标 QEMU 合成 DT 回归

使用临时 QEMU-only 测试模块（不进入交付镜像，已归档到证据目录）搭配合成 DT：

- 顶层 `sdam-test` 节点由测试模块提供伪 regmap，并调用 `of_platform_populate()` 创建子设备；
- `sdam@7000` 复刻 stock DT，含非法 `sm1510_present@5d (reg=<0x5d 1>, bits=<5 5>)` 与合法 `ocp-log@76 (reg=<0x76 6>)`；
- 两个 consumer 节点分别通过 `nvmem-cells = <&ocp_log_test>` 和 `<&sm1510_present_test>` 引用 cell；
- 测试模块只加载 v11 的 `nvmem_qcom-spmi-sdam.ko` 与自身，不进入真机镜像。

关键日志：

```text
k90-sdam-nvmem-test sdam-test: SDAM_TEST_PARENT sdam-test regmap ready
qcom,spmi-sdam sdam-test:sdam@7000: nvmem: invalid bits on /sdam-test/sdam@7000/sm1510_present@5d (bit_offset=5, nbits=5, bytes=1); clamping nbits to 3
k90-sdam-nvmem-test-consumer sdam-test:ocp-consumer: SDAM_TEST_CONSUMER ocp-consumer PASS len=6 value=0x00
k90-sdam-nvmem-test-consumer sdam-test:present-consumer: SDAM_TEST_CONSUMER present-consumer PASS len=1 value=0x05
[SMOKE_DONE] pass=2 fail=0
```

日志中没有 `Failed to register SDAM nvmem device`，也没有 `rc=-22`。这验证了：`sdam@7000` 能够注册、非法 bits 被夹紧、`ocp-log@76` 能通过 phandle 被 `of_nvmem_cell_get()` 解析并读取。完整日志、DTB、DTS 和测试模块源码见 `out_phase2_boot/phase2c_v11/evidence/qemu_sdam_synthetic/`。

### 5.2 全量离线验证

执行 `out_phase2_boot/scripts/final_verification_phase2c_v11.sh`，输出位于 `final_verification_phase2c_v11.txt` 和 evidence 目录。结果：

| 检查项 | 结果 |
|---|---|
| AVB `verify_image` normal/capture | PASS，Embedded NONE vbmeta + sha256 hash |
| normal 模块数 / capture 模块数 | 187 / 188 |
| 相对 v10 改变的模块 | 仅 `nvmem_qcom-spmi-sdam.ko`，其余 186/187 哈希不变 |
| `modules.load/recovery/dep/alias/softdep` | 与 v10 逐字节一致 |
| DTB 与 stock 比较 | v11 normal/capture 均逐字节一致 |
| fstab 与 v10 比较 | 逐字节一致 |
| bootconfig 与 v10 比较 | 逐字节一致，7 行，末行 `androidboot.selinux=permissive` |
| standalone 闭包 | 187/188，0 unresolved / 0 CRC mismatch / 0 bad vermagic / 0 duplicate exports |
| merged 闭包（+ vendor_dlkm 3 模块） | 190/191，同上全 0 错 |
| QEMU 6.18 normal smoke | 187 PASS、0 FAIL、0 Kernel findings |
| `vendor_dlkm_618_v7.img` | 哈希未变，内容/SELinux xattr 检查 PASS |
| v11 之前的 21 个镜像 | 全部 `sha256sum -c` OK，未被覆盖 |

镜像与哈希：

| 产物 | 大小 | SHA256 |
|---|---|---|
| `out_phase2_boot/vendor_boot_618_phase2c_v11_avb.img` | 100663296 | `9e5fe84dd77a9ae7d44e4349ad78f73436e78fc825323ce06eacf355687bba7a` |
| `out_phase2_boot/vendor_boot_618_phase2c_v11_capture_avb.img` | 100663296 | `329adaa6ae961d928c20fc392b1f4dc14eee1de8242916c838f2f36dd933e090` |
| `out_phase2_boot/vendor_dlkm_618_v7.img` | 270336 | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`（未修改） |

未加 footer 的内部 vendor_boot：normal 纯镜像 SHA256 `7ca0f1117fb7d09819671c3c7ed3e3940a9a08528923168d3ac50c8924ac74b0`，capture 纯镜像 SHA256 `7c2a97519742d3835348bf8fc4bb531f83402a1cf6ef54fa1ac2d27c72c2effc`，均为 11390976 字节。

## 6. 交付物

- 报告：`/home/kokomi/projects/k90kernel/PHASE2C_V11_REPORT.md`
- 源码补丁：`/home/kokomi/projects/k90kernel/phase2c_v11_sdam_nvmem_fix.patch`（187 行，仅 `soc-repo/drivers/nvmem/qcom-spmi-sdam.c`；已用 `patch -p1` 在干净副本上 dry-run 并实际应用，结果与构建源码一致）
- 全量验证输出：`/home/kokomi/projects/k90kernel/final_verification_phase2c_v11.txt`
- normal 镜像：`/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v11_avb.img`
- capture 镜像：`/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v11_capture_avb.img`
- 证据目录：`/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v11/evidence/`
- 打包脚本：`/home/kokomi/projects/k90kernel/out_phase2_boot/scripts/package_phase2c_v11.sh`
- 验证脚本：`/home/kokomi/projects/k90kernel/out_phase2_boot/scripts/final_verification_phase2c_v11.sh`
- 临时 QEMU 合成 DT harness 归档：`out_phase2_boot/phase2c_v11/evidence/qemu_sdam_synthetic/`（测试源码、DTB/DTS、测试模块、日志；不属于交付 kernel/vendor_boot）

## 7. 限制与真机验收点

1. **v11 尚未真机验证。** 本阶段没有连接设备，也没有进行任何设备侧操作。
2. QEMU 合成 DT 测试使用伪 regmap 和合成 platform 设备，只证明：nvmem cell 解析/夹紧/注册逻辑正确，`ocp-log@76` 与 `sm1510_present@5d` 的 phandle 解析正确。它不证明真实 SPMI 控制器、实际 SDAM 掉电保持寄存器内容或真实 `qti-ocp-notifier` 的完整 probe。
3. 真机验收应重点检查：
   - 出现新的 `nvmem: invalid bits on .../sm1510_present@5d ... clamping nbits to 3` 警告；
   - 不再出现 `Failed to register SDAM nvmem device rc=-22`；
   - 不再出现 `platform soc:regulator-ocp-notifier: deferred probe pending: ... ocp-log@76`；
   - 原 45 条 `rpmh-regulator-*: sync_state() pending due to soc:regulator-ocp-notifier` 消失，`gfxlvl`/`gmxclvl` 完成 sync_state；
   - `qti-ocp-notifier` probe 完成；若它在这之后因 OCP log 内容、其它 regulator 查找或 IRQ 返回新的错误，需要基于新的 dmesg 再迭代。
4. `sm1510_present@5d` 的 `bits` 从 5 位夹紧为 3 位；原 DT 中没有该 cell 的 consumer（phandle 0x710 未被引用），因此不会影响当前启动路径。若未来有消费者需要原始 5 位语义，必须修改 DTB 或使用另一路 SDAM，这不是 v11 的范围。
5. 本轮没有改变 v10 的 normal start 行为、AB 延迟、KGSL/CLX 代码以及 governor 加载顺序；如果解除 sync_state 后 GMU CLX 校准仍在真机上失败，下一轮应基于新的 `ResMgrCalibrateDcvsLvl` / `GX_BW_PERF_VOTE` 时序重新定位，而不是继续假设 SDAM 阻塞。

## 8. 复现命令

```bash
# 1) 构建修改后的模块（必须保留 Bazel 参数）
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  //soc-repo:sun_perf/drivers/nvmem/nvmem_qcom-spmi-sdam

# 2) 打包 v11 normal/capture 镜像（只读使用 v10，不覆盖历史镜像）
cd /home/kokomi/projects/k90kernel
bash out_phase2_boot/scripts/package_phase2c_v11.sh

# 3) 全量离线验证（含目标 SDAM QEMU 回归）
bash out_phase2_boot/scripts/final_verification_phase2c_v11.sh

# 4) 补丁在干净树上的应用检查（从 kernel 树根目录执行）
cd /home/kokomi/kernel_work/android17-6.18
patch -p1 --dry-run < /home/kokomi/projects/k90kernel/phase2c_v11_sdam_nvmem_fix.patch
```
