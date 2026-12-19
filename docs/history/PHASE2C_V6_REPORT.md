# Phase 2C-v6 EUD/DWC3 修复报告

> 范围：离线增量构建、修复、重打包、离线校验；**未连接设备、未使用 fastboot/adb、未刷机**。
> Bazel 参数：`--host_jvm_args=-Xmx2g --lto=none --jobs=2`；仅生成/更新 `eud.ko` 与 `dwc3-msm.ko`。

## 1. 结论

- v5 实机 95s 日志已进入用户态，但持续出现 `/sys/bus/gadget/drivers/configfs-gadget.g1` 缺失，`a600000.ssusb`（DWC3）没有完成子设备/UDC 初始化，ADB 无法上线。
- 原厂 DTB 中 `qcom,msm-eud@88e0000`（`qcom,msm-eud`，`status = ok`）存在，`ssusb@a600000` 的 `extcon = <0x344>` 正是指向它；但 v5 的 184 模块闭包没有 `eud.ko`，原厂 `modules.load.recovery` 中则存在 `eud.ko`。
- `dwc3-msm-core.c` 的 probe 中 `if (dwc3_msm_check_extcon_prop(pdev)) goto put_dwc3;` 丢弃了函数返回值：extcon 尚未就绪时内部返回 `-EPROBE_DEFER`，但 probe 以 `ret=0` 走清理路径，不触发 deferred probe，DWC3 不再尝试。
- v6 已构建 `eud.ko` 并修复为 `ret = dwc3_msm_check_extcon_prop(pdev); if (ret) goto put_dwc3;`；`modules.load` 与 `modules.load.recovery` 均保证 `eud.ko` 位于 `dwc3-msm.ko` 之前。
- v6 normal 185 模块、capture 186 模块；相对 v5 **仅新增 `eud.ko`、更新 `dwc3-msm.ko`**，其余 183/184 个模块哈希完全不变。
- 闭包 0 错误；两份 AVB `verify_image` PASS；DTB 与原厂逐字节一致；fstab 与 v5 一致（仅 vendor_dlkm 两行去掉 `,avb=vbmeta`）；QEMU normal `185 PASS / 0 FAIL / 0 Kernel findings / VERDICT PASS`。

## 2. 根因证据

### 2.1 实机日志

`out_phase2_boot/phase2c/dmesg_phase2c_v5_95s.log` 摘录：

```text
[   11.230528][   T89] msm-dwc3 a600000.ssusb: Failed to get gpio
[   11.230739][   T89] msm-dwc3 a600000.ssusb: error -ENXIO: IRQ hs_phy_irq not found
[   11.231088][   T89] msm-dwc3 a600000.ssusb: error -EINVAL: error finding dst node
[   74.426603][  T316] selinux: SELinux:  Could not stat /sys/bus/gadget/drivers/configfs-gadget.g1: No such file or directory.
```

其中 configfs-gadget 统计错误在后续日志持续出现，说明 UDC/gadget 驱动没有完成初始化。

### 2.2 原厂 DTB 的 EUD/extcon 关系

stock `vendor_boot_b.img` 解压出的 DTB 中：

```dts
qcom,msm-eud@88e0000 {
        compatible = "qcom,msm-eud";
        reg = <0x88e0000 0x2000 0x88e2000 0x1000>;
        reg-names = "eud_base", "eud_mode_mgr2";
        status = "ok";
        phandle = <0x344>;
};

ssusb@a600000 {
        compatible = "qcom,dwc-usb3-msm";
        extcon = <0x344>;
        ...
};
```

因此 EUD/extcon 是 DWC3 的运行时依赖，但 v5 boot 镜像中缺少 `eud.ko`。

### 2.3 模块缺失证据

- v5 closure `modules.load` 中 `eud.ko` 计数为 0；v5 模块总数为 184，全部模块清单中没有 `eud.ko`。
- stock vendor_boot ramdisk 的 `modules.load.recovery` 第 178 行有 `eud.ko`，第 243 行为 `dwc3-msm.ko`。
- `eud.c` 的驱动匹配表为 `{.compatible = "qcom,msm-eud"}`，`module_init()` 注册 platform driver；构建目标为 `//soc-repo:sun_perf/drivers/soc/qcom/eud`，`CONFIG_QCOM_EUD=m`。

### 2.4 DWC3 丢失 `-EPROBE_DEFER` 的路径

`soc-repo/drivers/usb/dwc3/dwc3-msm-core.c` 的 `dwc3_msm_probe()`：

```c
- if (dwc3_msm_check_extcon_prop(pdev))
-     goto put_dwc3;
+ ret = dwc3_msm_check_extcon_prop(pdev);
+ if (ret)
+     goto put_dwc3;
```

`put_dwc3` 路径会清理 role switch/ICC 并进入 `err` 清理，最终 `return ret;`。原代码未给 `ret` 赋值，因此在调用返回非零（包括 `-EPROBE_DEFER = -517`）时仍然返回 0，平台设备不再被延迟重试。

对 `dwc3_msm_check_extcon_prop()` 的审计：

- 该函数内部 `dwc3_msm_extcon_register(mdwc)` 的返回值会立即 `return ret`；末尾 `return ret`。
- `dwc3_msm_extcon_register()` 中 `extcon_get_edev_by_phandle()` 返回 `-EPROBE_DEFER` 时，`IS_ERR(edev) && PTR_ERR(edev) != -ENODEV` 会直接返回该错误。
- 函数内未发现其他会吞掉 `-EPROBE_DEFER` 的路径；本次仅修复 probe 调用点，未改动 extcon 注册逻辑。

## 3. 增量构建

### 3.1 eud.ko

- 目标：`//soc-repo:sun_perf/drivers/soc/qcom/eud`。
- 构建日志：`out_phase2_boot/evidence/build/phase2c_v6_eud_build.log`，`Build completed successfully, 4 total actions`，`Elapsed time: 59.351s`，`BUILD_RC=0`。
- 产物：`eud.ko`，39,936 字节，SHA256 `9bb9351dc801b7e83aeeeed30dbf9679ac5091940b0cb8e3a8f3539033a8b49b`。
- modinfo：`name=eud`、`depends=qcom-scm`、`alias=of:N*T*Cqcom,msm-eud`、`alias=of:N*T*Cqcom,msm-eudC*`、6.18 vermagic；没有改动 `eud.c`。

### 3.2 dwc3-msm.ko

- 目标：`//soc-repo:sun_perf/drivers/usb/dwc3/dwc3-msm`。
- 源码仅修改上述一行赋值；补丁：`out_phase2_boot/phase2c_v6/evidence/phase2c_v6_dwc3_eud_fix.patch`，SHA256 `54521cd70abf7abe02a684184804a0e545b8916669a659b8e425769b29a5e2a4`。
- 构建日志：`out_phase2_boot/evidence/build/phase2c_v6_dwc3_build.log`，`Build completed successfully, 11 total actions`，`Elapsed time: 49.873s`，`BUILD_RC=0`。
- Bazel 同时重建了若干依赖模块（11 actions），但逐模块哈希对比显示这些额外重建产物与 v5 完全一致；最终仅 `dwc3-msm.ko` 变化。
- 新旧模块对比：

| 模块 | v5 SHA256 | v6 SHA256 | 大小 |
|---|---|---|---:|
| `dwc3-msm.ko` | `ad48b7389fa9c0b2d9234b2ff5565dfbc8b2e7c5b0dec5b96d6214dcb41238dd` | `c63929d6c7d50d2e6bf463432a33392734924cbac0a910a98000da21c91d773d` | 217,472 |
| `eud.ko` | 不存在 | `9bb9351dc801b7e83aeeeed30dbf9679ac5091940b0cb8e3a8f3539033a8b49b` | 39,936 |

`dwc3-msm.ko` 的 modinfo depends 仍为 `qcom_ipc_logging,redriver,repeater,clk-qcom,wcd_usbss_i2c`；`eud.ko` 仅有 `qcom-scm` 模块依赖，`qcom-scm.ko` 已在闭包中。

## 4. 模块顺序与闭包

- normal：`eud.ko` 第 58 行，`dwc3-msm.ko` 第 179 行。
- capture：`k90_boot_dumper.ko` 第 1 行，`eud.ko` 第 59 行，`dwc3-msm.ko` 第 180 行，`delay_sec=95`。
- `modules.load.recovery` 与 `modules.load` 相同顺序；normal/capture 均满足 `eud.ko` 在 `dwc3-msm.ko` 之前。
- 闭包：normal 185、capture 186，`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。

## 5. 镜像与 SHA256

| 变体 | 96 MiB AVB 镜像 | SHA256 | 纯镜像 SHA256 |
|---|---|---|---|
| normal（185 模块） | `out_phase2_boot/vendor_boot_618_phase2c_v6_avb.img` | `e5dc8c27805720bfd76ffc8bee0618749cb29ac0c1c278b3e6b51d061af3c734` | `906c1e4019306d388009d85394f0b1d2f6b7d41c5fdd826c98b3b9bc8e87ccce` |
| capture（186 模块） | `out_phase2_boot/vendor_boot_618_phase2c_v6_capture_avb.img` | `c8a77d2cc017817b6283e68b0d258f42586a7aeedd77f8131fa3d06cb5c96a96` | `a450d18bcd2da983736c7bbafc73f5dc7de232951e48cb0e136621df5ec69d9e` |

- 两份 AVB 均为 100,663,296 字节，`Algorithm: NONE`、hash 为 sha256，fingerprint 与 v5 相同。
- normal 纯镜像 11,636,736 字节；capture 纯镜像 11,640,832 字节。
- v5 两份镜像及 `vendor_dlkm_618_min.img` 均未覆盖：

```text
056045e94465ea129f7558384b86b58ad397f618c0c29d04b84a0d099653cc0f  out_phase2_boot/vendor_boot_618_phase2c_v5_avb.img
49483f98201e1e12e95da47e520fd546cb0f56e8ea03c07c0d1062d11868ae04  out_phase2_boot/vendor_boot_618_phase2c_v5_capture_avb.img
36cdfe2b56f92eb352cb9e456857776f9b700eb213b2704f655e094d4a457529  out_phase2_boot/vendor_dlkm_618_min.img
```

## 6. 离线校验结果

最终校验入口：`out_phase2_boot/scripts/final_verification_phase2c_v6.sh`；结果：`final_verification_phase2c_v6.txt` 与 `out_phase2_boot/phase2c_v6/evidence/final_verification_phase2c_v6.txt`；结论 `PHASE2C_FINAL_VERIFICATION=PASS`。

- **闭包**：185/186 模块，五项错误计数全为 0；`eud.ko` 的依赖和符号全部在集合内。
- **模块差异（按最终镜像内模块计算）**：normal 新增 `eud.ko`、更新 `dwc3-msm.ko`、其余 183 个相同；capture 同样新增/更新，其余 184 个相同。
- **modinfo/顺序**：`eud.ko` 含两个 `qcom,msm-eud` of alias，且 `modules.load`/`.recovery` 中位于 `dwc3-msm.ko` 之前。
- **AVB**：两份 `verify_image` 均输出 `Successfully verified footer and NONE vbmeta struct` 与 `vendor_boot: Successfully verified sha256 hash`。
- **DTB**：从最终镜像解出的 DTB 与 stock `vendor_boot_b.img` DTB 逐字节 `cmp` 一致。
- **fstab**：从最终镜像解出的 `fstab.qcom` 与 v5 逐字节一致；相对 stock 仅第 75、76 行 vendor_dlkm 删除 `,avb=vbmeta`，其余行不变。
- **bootconfig**：7 行，末行 `androidboot.selinux=permissive`，与 v5 一致。
- **QEMU**：normal 185 模块，`185 PASS / 0 FAIL / 0 Kernel findings / VERDICT PASS`。

## 7. 残余风险与下一次真机检查

1. 未做真机验证。下一次启动重点确认：`eud.ko` 加载成功；`dwc3_msm_probe` 的 `probe_cnt` 日志最终走向 probe 成功（若 EUD 尚未就绪，应看到 deferred retry）；`/sys/bus/gadget/drivers/configfs-gadget.g1` 出现；ADB 能上线。
2. 若 `eud.ko` probe 失败，本轮未改动 `eud.c`，新增日志有限；可能受 `usb2-phy`、`power_supply`、时钟或 `qcom-scm` 影响，需要下一次 dmesg 中的 `msm-eud`/`eud` 相关错误再定位。
3. `dwc3_msm_check_extcon_prop()` 现在会将所有负错误向上传播；在 EUD/extcon 未就绪时会持续 `-EPROBE_DEFER`，这是预期行为。若 EUD 始终不可用，DWC3 会保持 defer，不会误返回 0 并跳过初始化。
4. QEMU 没有 `qcom,msm-eud`/`ssusb@a600000` 设备节点，只验证模块加载、依赖与基本内核日志，不能验证 EUD extcon 通知和 UDC 生成。
5. `vendor_dlkm` 不在本轮修改范围，继续沿用 v5 极简镜像；v5 镜像哈希已复核未变。

## 8. 交付物与证据

- 交付镜像：
  - `out_phase2_boot/vendor_boot_618_phase2c_v6_avb.img`
  - `out_phase2_boot/vendor_boot_618_phase2c_v6_capture_avb.img`
  - 哈希清单：`out_phase2_boot/phase2c_v6/evidence/images.sha256`
- 源码补丁：`out_phase2_boot/phase2c_v6/evidence/phase2c_v6_dwc3_eud_fix.patch`（SHA256 `54521cd70abf7abe02a684184804a0e545b8916669a659b8e425769b29a5e2a4`）
- 构建日志：
  - `out_phase2_boot/evidence/build/phase2c_v6_eud_build.log`
  - `out_phase2_boot/evidence/build/phase2c_v6_dwc3_build.log`
- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v6.sh`
- 最终校验脚本/结果：`out_phase2_boot/scripts/final_verification_phase2c_v6.sh`、`final_verification_phase2c_v6.txt`
- 证据目录：`out_phase2_boot/phase2c_v6/evidence/`
  - `eud_dwc3_evidence.txt`、`module_diff_vs_v5_normal.txt`、`module_diff_vs_v5_capture.txt`、`module_hashes_v6.txt`
- QEMU 日志：`out_phase2_boot/phase2c_v6/normal/evidence/qemu_phase2c_v6_185.log`（摘要对应 `.run.txt`）
- 修改源码：`soc-repo/drivers/usb/dwc3/dwc3-msm-core.c`（仅一行赋值修复）
- 本次未修改 `eud.c`；仅增量构建 `eud.ko` 并将其加入 v6 闭包。