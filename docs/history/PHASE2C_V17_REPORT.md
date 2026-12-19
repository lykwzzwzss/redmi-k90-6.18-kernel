# Phase 2C-v17 QRTR-SMD 最小增量合入报告

- 日期：2026-12-17
- 基线：Phase 2C-v16（AVB `e183294e...`，ramdisk 187 个模块，纯镜像 `310281bc...`）
- 目标：在不改动 v16 原有 187 个模块的前提下，补入 GLINK/SMEM 到 QRTR 的传输层 `qrtr-smd.ko`，解除 ADSP/CDSP/MPSS QMI 服务在 QRTR 上不可见的问题，使 `sensors-hal` 能找到 sensors QMI 服务并让 `system_server` 越过 `sensorservice` 等待。
- 范围：离线日志审计、`qrtr-smd` 模块构建、vendor_boot 重打包、AVB 封装与离线验证。
- 设备状态：**未连接设备，未运行 adb/fastboot，未刷机，未做真机验收，也未生成新的 rawdump/KVA。**

## 0. 结论摘要

1. v16 实机归档日志已核实：`system_server` PID 链为 `1061 → 5517 → 8399`，多次在启动 `DeviceStateManagerService` 后等待 `sensorservice`，随后被 Watchdog 在 65 秒时判定主线程阻塞；`sensors-hal` 因等不到 sensors QMI service 连续重试 7 次后报 `FATAL: could not find sensors QMI service`。
2. 归档 `ps` 显示 `glink_adsp`、`glink_cdsp`、`qrtr_ns`、`pd-mapper`、`sscrpcd` 和第 2 次启动后的 `system_server` PID 5517 都在；v16 镜像有 `qrtr.ko`、`qrtr-gunyah.ko`、`qcom_glink*.ko`、`qcom_smd.ko`，但 **没有 `qrtr-smd.ko`**，`modules.load` 中也没有它。GLINK/SMEM 的 QRTR 传输层缺位与 QMI 服务不可见一致。
3. v17 只补 `qrtr-smd.ko`。构建成功：`BUILD_RC=0`，Bazel elapsed **72.473 s**，**5 total actions**；新模块 `qrtr-smd.ko` 为 `5dd9a91c...`，`modinfo` 为 `name=qrtr_smd`、`alias=rpmsg:IPCRTR`、`depends=qrtr,qcom_glink`。
4. `fastrpc` 审计结论：任务描述中的 `soc-repo/drivers/misc/fastrpc.c` **不存在**，`vendor/qcom/opensource/dsp-kernel` 包也不存在（但 `techpack_modules.bzl` 引用了 `//vendor/qcom/opensource/dsp-kernel:<arch>_frpc-adsprpc`）。实际只有 GKI `common/drivers/misc/fastrpc.c` 和 6.6 树 `kernel/drivers/misc/fastrpc.c`。原厂 `frpc-adsprpc.ko` 是 6.6.57 Android15 DDK 模块；GKI 版本虽在设备节点名和 UAPI ioctl 定义上对齐，但缺少原厂 OOT 的 10 个函数和 2 个 DT 属性，且 `CONFIG_QCOM_FASTRPC` 在 k90 与 sun_perf 配置中均未启用。按“缺少同源 OOT 源码/不能只靠 1–2 行适配并入”的规则，**v17 不硬凑 fastrpc，仅合入 qrtr-smd**，v18 再处理。
5. 离线验证：AVB `Algorithm: NONE` 且 `verify_image PASS`；DTB、fstab、7 行 bootconfig 与 v16/原厂一致；ramdisk 为 **195 文件 / 188 个 .ko**，相对 v16 只新增 `qrtr-smd.ko` 并改动 4 个模块清单元数据；原 187 个 `.ko` 哈希逐字节不变；standalone / merged closure 为 **188 / 191**，五项错误计数均为 0；QEMU 6.18 smoke 为 **188 PASS / 0 FAIL / 0 Kernel findings**；**82 个预 v17 镜像**哈希校验通过。
6. **真机是否解除 sensorservice 阻塞仍待验收**：离线验证可证明模块与镜像正确，不能证明实机上 QMI 服务发现已成功、`system_server` 已越过 `DeviceStateManagerService` 或 `boot_completed` 已达成。

## 1. v16 实机证据核实

归档目录：`out_phase2_boot/phase2c_v16_capture/live_adb/`。8 个文件哈希见 `out_phase2_boot/phase2c_v17/evidence/analysis/live_adb_sha256.txt`；审计脚本逐项核对，见 `out_phase2_boot/phase2c_v17/evidence/analysis/qrtr_smd_fastrpc_audit.txt`。

### 1.1 system_server 循环与 sensorservice 等待

- `v16_logcat.txt`：`14:26:45.029 1061 I SystemServer: Entered the Android system server!`；`14:26:50.292 1061 2425 D SystemServerTimingAsync: StartNativeSensorService`。
- `14:27:00.294` 出现 `Waited one second for android.hardware.sensors.ISensors/default`，随后 `14:27:04.451` 进入 `DeviceStateManagerService`，`14:27:04.452` 主线程记录 `Waiting for service 'sensorservice' on '/dev/binder'...`。
- `v16_events.txt`：`14:28:20.776 1061 ... watchdog: Blocked in handler on main thread (main) for 65s`；随后 `14:28:26.994` 出现第 2 次 `system_server_start`（PID 5517），`v16_ps.txt` 中也确实为 `5517 system_server`；`14:30:02.679 5517 ... Blocked ... for 65s`，`14:30:08.894` 出现第 3 次 `system_server_start`（PID 8399），`14:30:09.999` 再次到 `boot_progress_pms_ready`。
- 结论：归档日志直接确认 `1061 → 5517 → 8399` 的框架重启链以及 `sensorservice` 等待；这是 system_server Watchdog 循环，不是内核 panic。

### 1.2 sensors-hal 的 QMI 失败

- `v16_logcat.txt` 共 18 行 `timeout while waiting for sensors QMI service`（来自 `sensors-hal`、`sensors_qesdk` 等进程的多轮重试）；首轮 `1170` 从 `14:26:46.348` 的 “will try 7 more” 逐次到 `14:26:58.348` 的 “will try 1 more”，共 16 秒；`14:27:00.349` 报 `qsh_qmi:36, qsh_qmi failed: FATAL: could not find sensors QMI service`，随后 `suid_lookup:44, failed to create qsh_interface conn`。
- 同一时刻 `sensors-hal` 还在等待 `android.hardware.sensors.ISensors/default` 注册；说明 HAL 已启动但找不到 ADSP 侧 sensors QMI 服务。

### 1.3 进程/模块侧证据

- `v16_ps.txt` 存在：`[glink_adsp]`、`[glink_cdsp]`、`[glink-LOOPBACK_CTL_CDSP]`、`[glink-LOOPBACK_CTL_LPASS]`、`[qrtr_ns]`、`pd-mapper`、`sscrpcd`、`android.hardware.sensors-service.multihal`、`qsap_sensors`。
- v16 `modules.load` 中有 `qcom_glink.ko`、`qcom_smd.ko`、`qrtr.ko`、`qrtr-gunyah.ko`，但没有 `qrtr-smd.ko`；v16 ramdisk 的 187 个 `.ko` 中同样没有 `qrtr-smd.ko`。
- `qrtr-gunyah` 是 Gunyah 虚拟化传输，不提供这里需要的 GLINK/SMEM IPCRTR endpoint；仅加载 `qrtr.ko` 并不会注册任何传输。
- 结论链：GLINK/SMEM 已存在且运行，但缺少 `qrtr-smd` 这一 IPCRTR rpmsg 传输 → ADSP/CDSP/MPSS 侧 QMI 服务无法暴露给 `pd-mapper`/`sensors-hal` → `sensors-hal` 反复等待 sensors QMI 服务并最终失败 → `ISensors` 不注册 → `sensorservice` 不可用 → system_server 在 `StartNativeSensorService`/`DeviceStateManagerService` 处阻塞并触发 65 秒 Watchdog。

### 1.4 FAST-RPC 的 v16 运行时证据

- `sscrpcd`/`adsprpcd` 路径出现 `fastrpc_wait_for_secure_device: Poll timeout`；`vppservice` 等报 `open_device_node failed for domain ID 3 ... errno 2 (No such file or directory)`。
- 说明 v16 确实不存在可用的 `/dev/fastrpc-*` 设备；这是 v17 之后仍会存在的关联缺口，不应误判为 QRTR-SMD 回归。

## 2. QRTR-SMD 审计、构建与合入

### 2.1 源码与配置核实

- `soc-repo/net/qrtr/modules.bzl` 已注册：`name = "net/qrtr/qrtr-smd"`、`out = "qrtr-smd.ko"`、`config = "CONFIG_QRTR_SMD"`。
- `soc-repo/configs/sun_perf.bzl` 已有 `"CONFIG_QRTR_SMD": "m"`。
- 源码：`soc-repo/net/qrtr/smd.c`（sha256 `e5474638e17edcdae3a8fbd953e1f5a957ad471ecb3c33855facaee40f46ee0f`）；它通过 `module_rpmsg_driver()` 注册 `IPCRTR` rpmsg 驱动，并在 probe 中调用 `qrtr_endpoint_register()`。
- 依赖：`modules.bzl` 的 deps 中列出 `net/qrtr/qrtr` 和 `drivers/rpmsg/qcom_glink`；构建出的模块 `modinfo` 为 `depends=qrtr,qcom_glink`。
- 因 `qrtr.ko`、`qcom_glink*.ko`、`qcom_smd.ko` 已在 v16 镜像中，v17 只需加入 `qrtr-smd.ko` 并更新 load/dep/alias 元数据。

### 2.2 构建

在 `/home/kokomi/kernel_work/android17-6.18` 使用要求的低内存参数执行：

```text
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //soc-repo:sun_perf/net/qrtr/qrtr-smd
```

- 结果：`BUILD_RC=0`；Bazel elapsed **72.473 s**（wall 74.991 s）；**5 total actions**（1214 action cache hit、1 internal、4 linux-sandbox）。
- 完整日志：`out_phase2_boot/phase2c_v17_build.log`（sha256 `f09ec6be2de7920eabbec54e93a6e440cf6fe8c0793340d178ff0c2f4ed92e0b`，872 行；证据目录另有同名副本）。
- 新 `qrtr-smd.ko`：sha256 `5dd9a91c1fd4062218a9a9134f3dba86aa64160be012f9766a9b161ff677753b`，大小 **17,072 B**，Build ID `2571d8a835fcfdbd809a0fbf550092ec1af3f664`。
- `modinfo`：`name=qrtr_smd`；`alias=rpmsg:IPCRTR`；`depends=qrtr,qcom_glink`；`license=GPL v2`；`vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`；无 softdep。
- 同次构建产出的 `qrtr.ko` 为 `1b19fe79...`，与 v16 逐字节一致，未发生附带改动。

### 2.3 镜像内元数据

- `modules.load` 与 `modules.load.recovery`：在 `qrtr.ko` 之后、`qrtr-gunyah.ko` 之前插入 `qrtr-smd.ko`；最终顺序 `qcom_smd.ko < qrtr.ko < qrtr-smd.ko`，且 `qcom_glink.ko` 和所有传递依赖均在其之前。
- `modules.dep` 新增：`/lib/modules/qrtr-smd.ko: /lib/modules/qrtr.ko /lib/modules/qcom_glink.ko /lib/modules/qcom_ipc_logging.ko /lib/modules/minidump.ko /lib/modules/debug_symbol.ko /lib/modules/smem.ko`。
- `modules.alias` 新增：`alias rpmsg:IPCRTR qrtr_smd`。
- `modules.softdep`、`modules.blocklist` 保持不变（新模块没有 softdep）。

## 3. FAST-RPC 兼容性审计与 v17 决策

### 3.1 路径与源码核实

| 路径 | 结果 |
|---|---|
| `soc-repo/drivers/misc/fastrpc.c` | **不存在** |
| `vendor/qcom/opensource/dsp-kernel` | **不存在** |
| `common/drivers/misc/fastrpc.c` | 存在（GKI 6.18 的 `fastrpc` 源码） |
| `kernel/drivers/misc/fastrpc.c` | 存在（6.6.57 树） |

- `soc-repo/kleaf-scripts/techpack_modules.bzl:10` 仍引用 `//vendor/qcom/opensource/dsp-kernel:<arch>_frpc-adsprpc`，但包目录不存在；Bazel 查询结果为 `no such package 'vendor/qcom/opensource/dsp-kernel'`。
- 因此任务描述的 `qcom_fastrpc` 模块/目标在当前树中不存在；6.18 侧没有可编译的 `frpc-adsprpc` 源包，也没有对应的外部缺失符号闭包可计算。
- k90 实际配置和 sun_perf 配置均为 `# CONFIG_QCOM_FASTRPC is not set`；v16 镜像不含 `fastrpc.ko`。

### 3.2 原厂模块与 GKI 驱动对比

| 项目 | 原厂 `frpc-adsprpc.ko` | GKI `fastrpc.c` |
|---|---|---|
| 源码 | 6.6.57 Android15 DDK OOT，当前缺失 | `common/drivers/misc/fastrpc.c`（6.18 GKI） |
| 模块名 | `frpc_adsprpc` | `fastrpc`（按文件名） |
| vermagic | `6.6.57-android15-8-4k ...` | 6.18.39 |
| 依赖 | `qcom-scm,pdr_interface,mem_buf_dev` | 由 GKI 配置控制，当前未编 |
| compatible | `qcom,fastrpc` | `qcom,fastrpc`（匹配） |
| 设备节点 | `/dev/fastrpc-{adsp,cdsp,mdsp,sdsp}{,-secure}` | `fastrpc-<domain>[-secure]`（节点名对齐） |
| UAPI ioctl | 同一标准 FastRPC ioctl 家族 | 6.6 与 6.18 的 `FASTRPC_IOCTL_*` 定义逐行一致；6.18 仅改了 `struct fastrpc_ioctl_capability.domain` 的字段名/注释 |
| 额外能力 | `fastrpc_dspsignal`、`fastrpc_queue_pd_status`、`fastrpc_pdr_cb`、`fastrpc_handle_ssr_request`、`fastrpc_create_persistent_headers`、`fastrpc_register_wakeup_source`、`fastrpc_lowest_capacity_corecount`、`fastrpc_init_privileged_gids`、`fastrpc_driver_register`、`fastrpc_check_privileged_process`；DT `qcom,fastrpc-gids`、`qcom,secure-context-bank` | **以上 10 个函数和 2 个 DT 属性均不存在** |

- 原厂 DT 有 2 个 `compatible = "qcom,fastrpc"` 节点（label 分别为 `adsp`/`cdsp`），匹配关系本身不是问题。
- 节点名和 UAPI 号层面对齐只是必要条件，不能据此认定 GKI 驱动与原厂 OOT `frpc-adsprpc` 完整 ABI 兼容；源码功能集合、secure/PD 等行为和依赖均不同。
- 若启用 GKI `fastrpc`，需要改 GKI 构建配置并重建 kernel；本轮没有 OOT `dsp-kernel` 源码，也没有 `qcom_fastrpc` 目标可以按 1–2 行 API 适配完成编译。原厂 6.6.57 模块也不能直接加载到 6.18.39。

### 3.3 结论与 v18 方案

- **v17 决策：不纳入 fastrpc。** 依据：缺少同源高通 out-of-tree `dsp-kernel`/`frpc-adsprpc` 源码，无法在不改 GKI 构建配置和重建 kernel 的前提下得到可验证模块；按本轮“禁止硬凑/魔改”规则只合入 `qrtr-smd`。
- **v18 方案（需另立范围）**：
  1. 取得与本机 Android15/6.6.57 原厂模块及 6.18 目标内核兼容的 `dsp-kernel`/`frpc-adsprpc` 源包，或由用户批准 GKI `CONFIG_QCOM_FASTRPC` 启用实验。
  2. 对比原厂 `libadsprpc.so`/`sscrpcd` 实际打开的设备节点、ioctl 及 secure/PD 行为，确认 GKI 缺失的 10 个函数/2 个 DT 属性是否需要补齐。
  3. 通过完整图编译/闭包、检查 `sscrpcd`、`adsprpcd`、`cdsprpcd` 和 `/dev/fastrpc-*` 后再上机。

## 4. 其余相关缺失模块清单（仅记录，未插入）

原厂 `vendor_dlkm` 共 385 个 `.ko`；按文件名与 v16 ramdisk 对比，312 个原厂模块名不在 v16 ramdisk（其中很多是功能/机型差异模块，不代表都需要）。按 `qrtr/rpmsg/glink/fastrpc/dsp/qmi/adsp/cdsp/pdr/smd/mhi/gpr` 关键词筛出 22 个链路相关模块：`qrtr-smd.ko` 已作为 v17 合入项；其余 21 个均未插入：

- QRTR 其他传输/测试接口：`qrtr-tun.ko`、`qrtr-mhi.ko`。
- FastRPC：`frpc-adsprpc.ko`。
- ADSP/CDSP/GLINK/QMI 消费者或固件相关：`adsp_loader_dlkm.ko`、`adsp_sleepmon.ko`、`cdsprm.ko`、`charger-ulog-glink.ko`、`cnss_plat_ipc_qmi_svc.ko`、`coresight-qmi.ko`、`gpr_dlkm.ko`、`mca_adsp_glink.ko`、`q6_pdr_dlkm.ko`、`qcom_adsp_pd_protocol.ko`、`qti-glink-adc.ko`、`qti_qmi_cdev.ko`、`qti_qmi_sensor_v2.ko`、`snd-usb-audio-qmi.ko`。
- MHI 相关：`mhi.ko`、`mhi_dev_satellite.ko`、`mhi_dev_uci.ko`。
- 模式匹配但无关：`cs_dsp.ko`（Cirrus DSP 驱动，不属 Qualcomm ADSP/QRTR 链路）。

说明：`qti_qmi_sensor_v2.ko` 的字符串显示为 QMI thermal sensor（`qmi_ts`、`QMI_TS_*`、`qcom,qmi-sensor-names`），不是 Android `sensorservice` 的 sensors QMI 服务发现路径；`qti_qmi_cdev.ko` 是 cooling-device 驱动。这些模块不阻塞本次 `sensors-hal` 找 sensors QMI service。

## 5. v17 镜像、模块差异与验证

### 5.1 镜像与 AVB

- AVB：`out_phase2_boot/vendor_boot_618_phase2c_v17_avb.img`，sha256 `edb7e4d8537dea517b05decdd79331a879f4f5283325d0e6147d4504e9a75cfd`，大小 **100,663,296 B（96 MiB）**，`Algorithm: NONE`，`avbtool verify_image` **PASS**。
- 纯镜像：`out_phase2_boot/phase2c_v17/vendor_boot_618_phase2c_v17.img`，sha256 `be83d493a7bc121adb0556bf770983e2d40548bad16e8c8029917638bac92e5c`，大小 **11,452,416 B**（AVB `Original image size` 与之一致）。
- DTB 与原厂/ v16 一致；fstab 与 v16 一致；bootconfig 7 行，末行为 `androidboot.selinux=permissive`；未携带 `delay_sec=95`。

### 5.2 模块差异

- v16：194 个文件、187 个 `.ko`；v17：195 个文件、188 个 `.ko`。
- 新增：`lib/modules/qrtr-smd.ko`（`5dd9a91c...`）。
- 元数据变更：`modules.load`、`modules.load.recovery`、`modules.dep`、`modules.alias`。
- 元数据未变：`modules.softdep`、`modules.blocklist`。
- 原 187 个 `.ko` 的 sha256 全部逐字节一致；`msm_drm.ko` `b4e7cfa5...`、`msm_kgsl.ko` `7abd539d...`、`qcom_va_minidump.ko` `a0d8ec35...`、`nvmem_qcom-spmi-sdam.ko` `d7607130...` 均未变。
- 唯一清单补丁：`out_phase2_boot/phase2c_v17/phase2c_v17_fix.patch`，sha256 `4744a1693efec6f1df876405b5817983b225f5a5624183ef05f728261f7108bd`；它只列 4 个元数据差异，不包含二进制模块。

### 5.3 离线验证结果

- standalone closure：**188** 个模块；merged closure（额外合入 `vendor_dlkm_618_v7.img` 的 3 个模块）：**191** 个模块。
- 两项均为 `UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
- QEMU 6.18 normal smoke：**188 PASS / 0 FAIL / 0 Kernel findings**，`VERDICT: PASS`；`qrtr-smd.ko` 在 QEMU 中成功加载并出现在 `/proc/modules`，initramfs 与镜像 payload/`modules.load` 一致。
- v17 镜像与 QEMU initramfs 的 `qrtr-smd.ko` 一致（`5dd9a91c...`）；QEMU 只验证模块加载，不覆盖 GLINK/QRTR/QMI 或真机传感器流程。
- 82 个预 v17 镜像哈希校验通过：包括 `out_phase1_boot/*.img`、`out_phase2_boot` 顶层所有镜像、各 phase2c 目录中的历史纯镜像，覆盖 `boot_618_avb.img`、`vendor_dlkm_618_v7.img`、v16 AVB 与 v16 纯镜像。v16 之前的 45 项历史清单均包含在内。
- 全部离线约束保持：无设备连接、无 adb/fastboot、无刷机；未修改任何内核源码、Kconfig、Bazel 配置或历史镜像。

## 6. v17 真机验收点

1. `qrtr_smd` 出现在 `/proc/modules` 和 `/sys/module/qrtr_smd`；dmesg 无 `qrtr-smd` 加载错误。
2. `sensors-hal` 不再出现 `qmi_wait_for_service` 超时和 `qsh_qmi failed: FATAL`；`android.hardware.sensors.ISensors/default` 注册成功，`sensorservice` 可用。
3. `system_server` 不再在 `sensorservice`/`DeviceStateManagerService` 等待中触发 65 秒 Watchdog；能继续到 `boot_completed`。
4. `pd-mapper` 可正常提供 PD 映射；`glink_adsp`/`glink_cdsp` 仍在。若仍有阻塞，保留新的 logcat/事件日志，区分是否已过 sensors 阻塞点。
5. 不出现 new kernel panic、异常重启或模块加载失败。
6. **fastrpc 仍不在 v17 中**：`/dev/fastrpc-*` 仍会缺失，`sscrpcd`/`vppservice` 的 fastrpc 错误预计仍在；这些不作为 v17 的回归判据，待 v18 处理。

## 7. 限制

- 未连接设备，以上结论均为离线证据与模块/镜像验证；不能替代真机验收。
- QEMU 只验证 6.18 模块加载与元数据，不覆盖 ADSP/CDSP/MPSS 固件、GLINK/QMI 服务发现、真实传感器 HAL。
- v17 不解决 fastrpc、相机/VPP 或其余原厂缺失模块；只解决 QRTR 的 GLINK/SMEM 传输层缺失。
- v17 构建是带明确目标的增量构建，不是全量 clean build；目标、参数、构建日志和所有产物哈希已核对。

## 8. 交付物与哈希

| 交付物 | sha256 |
|---|---|
| `out_phase2_boot/vendor_boot_618_phase2c_v17_avb.img` | `edb7e4d8537dea517b05decdd79331a879f4f5283325d0e6147d4504e9a75cfd` |
| `out_phase2_boot/phase2c_v17/vendor_boot_618_phase2c_v17.img` | `be83d493a7bc121adb0556bf770983e2d40548bad16e8c8029917638bac92e5c` |
| `out_phase2_boot/phase2c_v17/evidence/qrtr-smd.ko` | `5dd9a91c1fd4062218a9a9134f3dba86aa64160be012f9766a9b161ff677753b` |
| `out_phase2_boot/phase2c_v17/phase2c_v17_fix.patch` | `4744a1693efec6f1df876405b5817983b225f5a5624183ef05f728261f7108bd` |
| `out_phase2_boot/phase2c_v17/evidence/analysis/qrtr_smd_fastrpc_audit.txt` | `58ed2f93d218b6c3965ed0a78701c6e8b4d898dbedcffd7a83095f94a8baa882` |
| `out_phase2_boot/phase2c_v17/evidence/analysis/qrtr_smd_fastrpc_audit.py` | `4987298b90f6cad824799456058fb475452a4d96cafb3c5b7ea5d57eadca2221` |
| `out_phase2_boot/phase2c_v17_build.log` | `f09ec6be2de7920eabbec54e93a6e440cf6fe8c0793340d178ff0c2f4ed92e0b` |
| `out_phase2_boot/phase2c_v17/evidence/build_command_v17.txt` | `0efc170ef9379deebc36c53ac95719e5a112a49b176314878fef06e7c2a69c8c` |
| `out_phase2_boot/phase2c_v17/evidence/qrtr-smd.modinfo.txt` | `6bc0d53c85d21d89c108bcf0a2bfa8b48a7193c3c78b064ac3b1abb6b3bb6ce4` |
| `out_phase2_boot/phase2c_v17_package.log` | `4cf4f03cbd236be61d0976602c7bd4b19f446076cd0b12222250a76be92f95cc` |
| `out_phase2_boot/scripts/package_phase2c_v17.sh` | `ba8f60c3bb78eef92674180a32fd819b2931556a7ccc9749fd158b43816477bf` |
| `out_phase2_boot/phase2c_v17/evidence/qemu_phase2c_v17_188.log` | `9424fe3f8456a4f935f51a246a5f464dda10c65e9213faec3f3e822c9397501c` |
| `out_phase2_boot/phase2c_v17/evidence/qemu_phase2c_v17_188.run.txt` | `e43d7db04a8fb595380003b1e71403bbbea69c0c09847ab27eb899fa32da3049` |

最终验证记录：`out_phase2_boot/phase2c_v17/evidence/final_verification_phase2c_v17.txt`（同步副本 `final_verification_phase2c_v17.txt`），末尾输出 `FINAL_VERIFICATION_V17=PASS`。其文件哈希在最终验证结束后由最终消息给出。

## 9. 最终声明

- `NO_DEVICE_ACCESS=yes`；`REAL_DEVICE_VALIDATION=PENDING`。
- 本轮源码/构建配置未改；只做 `qrtr-smd.ko` 的增量构建与 `vendor_boot` 清单打包。
- v17 是否解决 sensorservice 阻塞、是否恢复 `boot_completed`，仍需下一轮真机验收。
