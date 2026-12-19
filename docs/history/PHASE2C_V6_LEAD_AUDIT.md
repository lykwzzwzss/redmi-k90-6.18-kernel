# Phase 2C-v6 独立审查（总控 / 审查员）

审查时间：2026-12-16 08:33 (UTC+8)  
范围：仅离线只读复核；**未连接设备、未执行 adb/fastboot、未刷机**。  
独立复核脚本：`out_phase2_boot/phase2c_v6/evidence/independent_audit_lead.sh`  
原始日志：`out_phase2_boot/phase2c_v6/evidence/independent_audit_lead.txt`

## 结论：**PASS**（离线产物符合交付预期；真机行为仍未验证）

压缩包/报告中列出的全部数字均经独立重算复核一致。发现 1 个既有非阻塞项（见第 4 节 `missing_meta_deps`），不是 v6 引入的回归。

## 1. 交付镜像（独立 sha256sum / ls）

| 变体 | 文件 | 大小 | SHA256 |
|---|---|---:|---|
| normal（185 模块） | `out_phase2_boot/vendor_boot_618_phase2c_v6_avb.img` | 100,663,296 B（96 MiB） | `e5dc8c27805720bfd76ffc8bee0618749cb29ac0c1c278b3e6b51d061af3c734` |
| capture（186 模块） | `out_phase2_boot/vendor_boot_618_phase2c_v6_capture_avb.img` | 100,663,296 B（96 MiB） | `c8a77d2cc017817b6283e68b0d258f42586a7aeedd77f8131fa3d06cb5c96a96` |
| normal 纯镜像 | `out_phase2_boot/vendor_boot_618_phase2c_v6.img` | 11,636,736 B | `906c1e4019306d388009d85394f0b1d2f6b7d41c5fdd826c98b3b9bc8e87ccce` |
| capture 纯镜像 | `out_phase2_boot/vendor_boot_618_phase2c_v6_capture.img` | 11,640,832 B | `a450d18bcd2da983736c7bbafc73f5dc7de232951e48cb0e136621df5ec69d9e` |

v5 两份镜像及 `vendor_dlkm_618_min.img` 未被覆盖，哈希与报告一致（v5 normal `056045e9…cc0f`、v5 capture `49483f98…8ae04`、vendor_dlkm min `36cdfe2b…7529`）。

## 2. AVB、镜像头、原厂属性

- 直接对两份 96 MiB AVB 镜像运行 `avbtool verify_image`（复制为 `vendor_boot.img` 文件名后校验，bin 与交付文件 `cmp` 一致）：均 PASS，`Successfully verified footer and NONE vbmeta struct`，sha256 hash descriptor 校验通过，Partition Name 为 `vendor_boot`。
- `avbtool info_image`：v6 normal 与 v5 normal 的差异只有 `Original image size`、`VBMeta offset`、hash descriptor 的 `Image Size`/`Salt`/`Digest`；`Algorithm: NONE`、`Hash Algorithm: sha256`、Rollback Index/Flags 与 `Prop: com.android.build.vendor_boot.fingerprint -> 'Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys'` 全部相同。`vendor_boot` 的 AVB 属性只有 fingerprint（与 v5 一致）；`os_version` / `security_patch` 属 `boot_b` 的 AVB 属性。另独立核对本次可能一并刷写的 `out_phase1_boot/boot_618_avb.img`：96 MiB、`Algorithm: NONE`、sha256、`com.android.build.boot.os_version -> '15'`、`security_patch -> '2026-11-01'`、原厂 fingerprint（哈希 `72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de`）。本轮未改动 boot_b。
- 直接从最终 AVB 镜像解包（非依赖纯镜像）：两份 DTB 均 4,113,008 B，`cmp` 与原厂 `vendor_boot_b.img` 的 DTB 逐字节一致。
- `fstab.qcom`：v6 normal/capture 均与 v5 对应镜像逐字节一致；相对原厂只有第 75、76 行（`vendor_dlkm` 两行）去掉了 `,avb=vbmeta`，其余字节一致。
- bootconfig：两种变体均 7 行，与 v5 逐字节一致，末行为 `androidboot.selinux=permissive`。
- capture 的 cmdline 中有 `k90_boot_dumper.delay_sec=95`，normal 中没有；capture `modules.load` 第一行为 `k90_boot_dumper.ko`。

## 3. 模块清单、顺序、闭包（从最终镜像解包后重算）

- normal **185** 个 `.ko`，capture **186** 个；`modules.load` 与 `modules.load.recovery` 完全一致，均无重复、无缺失（条目集合 == 文件集合）。
- 1-based 行号：normal `qcom-scm.ko`=57、`eud.ko`=58、`dwc3-msm.ko`=179；capture dumper=1、`qcom-scm.ko`=58、`eud.ko`=59、`dwc3-msm.ko`=180。v6 normal 与 capture 共有 185 个模块的哈希完全一致。
- 相对 v5：normal 新增 `eud.ko`、变更 `dwc3-msm.ko`、其余 183 个哈希不变；capture 新增 `eud.ko`、变更 `dwc3-msm.ko`、其余 184 个不变。无删除。
- `eud.ko`：39,936 B，SHA256 `9bb9351dc801b7e83aeeeed30dbf9679ac5091940b0cb8e3a8f3539033a8b49b`；`name=eud`、`depends=qcom-scm`、两个 alias `of:N*T*Cqcom,msm-eud` / `of:N*T*Cqcom,msm-eudC*`；vermagic 正确。
- `dwc3-msm.ko`：217,472 B，SHA256 `c63929d6c7d50d2e6bf463432a33392734924cbac0a910a98000da21c91d773d`；`name=dwc3_msm`，`depends=qcom_ipc_logging,redriver,repeater,clk-qcom,wcd_usbss_i2c`（与 v5 相同）；v5 的 SHA256 为 `ad48b738…238dd`，与报告一致。
- 185/186 个模块的 vermagic 全部等于 `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`。
- Bazel 实际输出 `…/eud/eud.ko` 与 `…/dwc3-msm/dwc3-msm.ko` 的 SHA256 与最终镜像内模块完全一致（构建产物确已进镜像）。
- **独立重跑闭包工具**：用最终镜像解包出的模块生成临时 TSV，重新执行 `phase2_module_closure.py`（不复用原 `summary.json`）：normal 185、capture 186；`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`，工具返回码 0。
- 将重算得到的 263 条依赖边与实际 `modules.load` 对照：normal、capture 的先后顺序违反数均为 0。`eud.ko` 的依赖边只有 `qcom-scm.ko`；`dwc3-msm.ko` 的依赖边为 `clk-qcom.ko`、`qcom_ipc_logging.ko`、`redriver.ko`、`repeater.ko`、`wcd_usbss_i2c.ko`，都在它之前。
- **既有非阻塞项**：重算/原 summary 的 `missing_meta_deps` 都有 4 条，全部是 `depends=sched-walt`（`cpucp_fast.ko`、`msm_performance.ko`、`thermal_pause.ko`、`ufs-qcom.ko`）。v5 summary 同样存在，源于 Phase 1 有意排除 WALT；不属于上述 5 个错误计数，也不是 v6 的回归。

## 4. 源码与二进制级验证

- 源码树 `soc-repo` 中 2026-12-16 修改的普通源文件只有 `drivers/usb/dwc3/dwc3-msm-core.c`（mtime 08:20:10）；`drivers/soc/qcom/eud.c` 未修改（mtime 12-15 13:25:12）。
- 第 6963–6965 行现为 `ret = dwc3_msm_check_extcon_prop(pdev); if (ret) goto put_dwc3;`，与补丁一致；`put_dwc3` 清理路径最终 `return ret`（第 6985 行），`ret` 是 int。
- 阅读确认：`dwc3_msm_check_extcon_prop()` 初值 `int ret = 0`；存在 `extcon` 属性时 `ret = dwc3_msm_extcon_register(mdwc); if (ret) return ret;`；`dwc3_msm_extcon_register()` 中 `extcon_get_edev_by_phandle()` 返回非 `-ENODEV` 错误（含 `-EPROBE_DEFER=-517`）时 `return PTR_ERR(edev)`。因此修复后 `-EPROBE_DEFER` 会经 `put_dwc3` 路径回到平台驱动核心并触发 deferred probe。
- **反汇编最终 `dwc3-msm.ko` 的 `dwc3_msm_probe`（v5 vs v6）**：v5 在 `c9ec` 只有 `cbnz w28, ca8c`，没有先把返回值写入 ret 寄存器 `w23`；v6 在 `c9f0` 增加了 `mov w23, w28`，随后 `c9f4: cbnz w28, ca98`，统一退出处 `d430: mov w0, w23`。证明修复确实进入交付模块（证据：`out_phase2_boot/phase2c_v6/evidence/dwc3_probe_return_path_v5_v6.txt`）。
- 构建日志：eud `Build completed successfully, 4 total actions` / `BUILD_RC=0`；dwc3 `Build completed successfully, 11 total actions` / `BUILD_RC=0`。构建日志未包含完整命令行，强制 Bazel 参数（--host_jvm_args=-Xmx2g --lto=none --jobs=2）依据编译 Agent 的声明，未从日志独立复核；不影响产物本体校验。

## 5. QEMU 独立重跑

用最终 v6 normal 解包出的 185 个模块独立重跑 `test_env/qemu_618/run_qemu_smoke.sh`（512 MB、120s）：`Packed 185 .ko files`、`Exited rc=0`、`Smoke completed : True`、`Modules PASS : 185`、`Modules FAIL : 0`、`Kernel findings : 0`、`VERDICT: PASS`。日志：`out_phase2_boot/phase2c_v6/evidence/qemu_phase2c_v6_185_lead_rerun.run.txt` 与 `.log`。QEMU 没有 `qcom,msm-eud` / `ssusb@a600000` 节点，不能证明 EUD/extcon/UDC/ADB 真机成功。

## 6. 残余风险与真机验证点

- **真机未验证**（本轮没有触碰设备）。预期：`eud.ko` 加载并注册 extcon；DWC3 probe 若先于 EUD 则返回 `-EPROBE_DEFER` 并被重试，最终出现 `a600000.dwc3`/UDC、`/sys/bus/gadget/drivers/configfs-gadget.g1` 与 ADB。
- 原厂 DT 的 EUD 节点没有 `usb2-phy`、`qcom,eud-clock-vote-req`、`qcom,eud-tcsr-check-enable`；有 `qcom,secure-eud-en`、`eud_mode_mgr2` 资源、`eud_irq`。核对 `phy-core.c`：`devm_phy_optional_get()` 在 `-ENODEV` 时返回 NULL，因此缺少 usb2-phy 属性不是 EUD probe 的错误路径；clock-vote/tcsr-check 分支在此 DT 上不启用。EUD probe 仍依赖 `qcom-scm`（闭包已确认在 eud 之前加载/导出符号）及 `uart_add_one_port()` 成功。
- 若 EUD 自身 probe 失败或一直推迟，修复后的 DWC3 会保持 defer，不再错误返回 0；需要下一次 dmesg 的 `msm-eud`/`EUD`/`dwc3_msm_probe` 日志继续定位。本轮未改 `eud.c`。
- 其余未发现阻塞刷机的离线问题。

## 7. 下一步（必须先取得用户明确批准）

待用户明确批准后才执行手册的两步刷机：每步刷前校验 `fastboot getvar current-slot` 为 `b`；fastbootd 中校验 `is-userspace: yes` 后刷 `vendor_dlkm_b` ← `out_phase2_boot/vendor_dlkm_618_min.img`（SHA256 `36cdfe2b…7529`）；回 bootloader 校验 `is-userspace: no` 后刷 `boot_b` ← `out_phase1_boot/boot_618_avb.img`（SHA256 `72e8a841…62de`）与 `vendor_boot_b` ← `out_phase2_boot/vendor_boot_618_phase2c_v6_avb.img`（SHA256 `e5dc8c27…c734`），然后 `fastboot reboot`。**不刷 capture 镜像**，不碰 `vbmeta*` 及任何底层分区。
