# Phase 2C-v18 构建任务书

**收件人**：外部 Kernel Build Agent（WSL2 Debian-13，离线）  
**总控**：lead  
**下发日期**：2026-12-17（CST）  
**目标**：在 v17 成功开机（boot_completed=1，sensors 阻塞已消除）基础上，给 6.18 内核加入内置 KernelSU，补回电源键所需 qcom-pon，并对电池/USB 供电与触控屏状态做静态审计。

## 0. 硬约束（先读）

- 全程离线：禁止连接设备、禁止 adb/fastboot、禁止刷机。你只交付离线构建物与报告；实机操作由总控在用户明确批准后进行。
- 只能对 `_b` 槽所使用的高层分区做方案，绝不触碰 `init_boot_b`、`vbmeta*` 或任何底层分区；不要改 `k90_annibale_dump/images/` 里的原厂备份。
- 低内存构建参数必须保持：
  `tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 --//build/kernel/kleaf:allow_ddk_unsafe_headers --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group <target>`
- 禁止覆盖或修改历史镜像（尤其 `boot_618_avb.img`、`vendor_boot_618_phase2c_v17_avb.img`、`vendor_dlkm_618_v7.img`）。新产物放 `out_phase2_boot/phase2c_v18/` 或本任务指定的新顶层文件名。
- **回归保护**：v17 的 188 个 `.ko` 必须逐字节不变，`msm_drm.ko`、`msm_kgsl.ko`、`qrtr-smd.ko` 尤其不动；`vendor_dlkm_618_v7.img` 不动。任何看似“顺手更新模块”的改动都不要做。
- **不要写 MCA 兼容层 / 不要恢复 MCA**：6.18 的 `soc-repo/drivers/power/supply/mca/modules.bzl` 明确是 no-op（MCA 已在 Phase 1-3 剔除）。
- **DT 改动门槛**：除第 4 节明确要求的“电池候选 DTB 单一属性改动”外，不改任何 DTB/DTBO。该候选未获用户批准前不得提高为可刷镜像；更不能改屏幕相关节点、时钟、电压。

## 1. 已核实的前置事实

手机已回原厂 `6.6.118-android15-8-g0908354dac1b-ab16143355-4k`，`_b`，`boot_completed=1`；`su -v` 为 `3.3.1:KernelSU`，`su -c id` 为 root，`ksud --version` 为 `3.3.1 (uapi: 5)`。

`/data/adb/modules` 有 21 个模块，**0 个 `.ko` 文件，0 个含 `insmod/modprobe` 的脚本**。因此没有发现 6.6 vermagic 绑定模块被这些模块带入 6.18（Zygisk/LSPosed 等用户态模块待 6.18 启动后另测）。

v17 的关键结论（已由实机证据确认）：`boot_completed=1`、`qrtr_smd` 已加载、无 sensors QMI 超时/无 watchdog；未解决的直接问题为电池节点缺失（`dumpsys battery` 显示 present=false、0%、USB powered=false）、无 pmic_pwrkey 输入设备、ADB 频繁掉线。v17 的 188 个 `.ko`、`vendor_dlkm_618_v7.img`（3 个模块）、`boot_618_avb.img`（SHA256 `72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de`）、`vendor_boot_618_phase2c_v17_avb.img`（SHA256 `edb7e4d8537dea517b05decdd79331a879f4f5283325d0e6147d4504e9a75cfd`）是当前基线。

完整的只读核查报告、原厂电源/输入基线、KernelSU/init_boot 审计见：`out_phase2_boot/phase2c_v18_readiness/READINESS_REPORT.md`。

## 2. 子任务 A：KernelSU 内置到 6.18 内核 Image

### 2.1 选源

- 手机原厂版本为 `3.3.1`，对应官方 **`tiann/KernelSU` tag `v3.3.1`**，commit **`0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d`**。
- 只用官方仓库，不要用 KernelSU-Next / SukiSU / 来路不明的安全补丁。不要拉 `main` 替代：v3.3.1 之后有 6.18.65 的 KMI generation 6 拆分（issue #4060 / PR #4079），而我们的内核是 **6.18.39**，必须锁定与原厂 userspace 匹配的 v3.3.1 源码。
- 官方文档说明：自 v3.0 起 GKI 预制 boot 镜像模式已停止分发，v3.3.1 只发布 LKM 资产；本任务的“内置 GKI”指从 KernelSU 源码构建进自定义 GKI Kernel Image，不是下载现成的 GKI boot.img。
- 审计用克隆：`/home/kokomi/kernel_work/KernelSU-v3.3.1-src`。交付中记录你实际使用的 tag/commit 与源码哈希。

### 2.2 集成与配置

按 KernelSU 官方 `kernel/setup.sh` 的等效步骤，在 `/home/kokomi/kernel_work/android17-6.18` 做最小集成：

1. 把 `KernelSU/kernel` 接入 `common/drivers/kernelsu`（symlink 或清晰可审计的复制）。
2. `common/drivers/Makefile` 增加 `obj-$(CONFIG_KSU) += kernelsu/`；`common/drivers/Kconfig` 在 `endmenu` 前 `source "drivers/kernelsu/Kconfig"`。
3. 在 `soc-repo/configs/sun_perf.bzl` 增加 `"CONFIG_KSU": "y"`（使用该配置生成最终的 `.config`）。不要设 `=m`：用户要求内置进 Image。
4. 依赖已满足：当前生成 `.config` 中 `CONFIG_KPROBES=y`、`CONFIG_KPROBE_EVENTS=y`、`CONFIG_EXT4_FS=y`，不要改成模块。
5. 不改 `init_boot_b`。原厂 init_boot 的 `init` 是 ksuinit 包装器：它先调 `has_kernelsu()`（KernelSU v2/legacy supercall 探测），若内核已有 KSU 就打印 `KernelSU may be already loaded in kernel, skip!`，跳过 6.6 `kernelsu.ko` 加载，然后 `exec /init.real`。所以内置 KSU 无需改 initramfs，也不能把 6.6 `kernelsu.ko` 当成功路径。

### 2.3 构建与验证

- 用上述强制参数构建 `//common:kernel_aarch64_dist`（确认产物来自加入 KSU 后的同一份树）。如构建遇阻，只允许补充有明确上游依据的 v3.3.1 配置/编译修复，并在报告中逐条说明，禁止盲改内核。
- 校验生成 `.config`：必须有 `CONFIG_KSU=y`，`CONFIG_KSU_DEBUG` 等按上游默认并在报告中记录；对比加 KSU 前后的 `.config`，列出所有差异，确认没有意外关闭已有选项。
- 校验 `vmlinux`/`Image` 确实含内置 KSU（例如在 `System.map` 中查 `ksu_handle_execveat_ksud`、`ksu_install_rc_hook` 或等价可见符号；具体以 v3.3.1 源码符号为准），并确认没有生成/打包一个 6.18 `kernelsu.ko` 到 vendor_boot。
- 按 Phase 1 的打包口径生成新 boot 镜像（参考 `out_phase1_boot/scripts/package_phase1_boot.sh` 与 `PHASE1_BOOT_READY.md`，但不要覆盖旧文件）：96 MiB、`header_version=4`、cmdline 空、ramdisk 空；AVB footer `Algorithm: NONE`、`hash: sha256`，保留原厂 `os_version` / `security_patch` / fingerprint 等所有属性，`avbtool verify_image` PASS，payload 前缀与原始镜像一致。
- 输出约定：
  - 可刷：`out_phase2_boot/boot_618_v18_ksu_avb.img`
  - 纯 payload：`out_phase2_boot/phase2c_v18/boot_618_v18_ksu.img`
  - 同时写明 SHA256、大小、解包后的 kernel 哈希、与旧 boot 的差异（仅 kernel 应改变）。

## 3. 子任务 B1：vendor_boot 补回 `qcom-pon` 与 `reboot-mode`（电源键）

**根因证据**：6.18 源码 `soc-repo/drivers/power/reset/qcom-pon.c` 的 probe 末尾调用 `devm_of_platform_populate()`，才会创建 `pon_hlos@1300` 下 `compatible = "qcom,pmk8350-pwrkey"` / `resin` / `pwrkey-bark` / `pwrkey-resin-bark` 子设备。原厂 DTS 的 `pon_hlos@1300` 是 `compatible = "qcom,pm8998-pon"`，在 qcom-pon 的 match 表内。v17 已有 `pm8941_pwrkey`、`pmic_pon_log`，但缺 `qcom-pon` 与其依赖 `reboot-mode`，所以没有 `pmic_pwrkey` 输入设备。

- 两个目标已用 Bazel query 确认存在：`//soc-repo:sun_perf/drivers/power/reset/qcom-pon`、`//soc-repo:sun_perf/drivers/power/reset/reboot-mode`。对应配置原本就是 `CONFIG_POWER_RESET_QCOM_PON=m`、`CONFIG_REBOOT_MODE=m`。
- 把 **`qcom-pon.ko` 和 `reboot-mode.ko` 都** 放入 v18 的 vendor_boot ramdisk（`lib/modules/`），更新 `modules.dep` / `modules.alias` / `modules.load` 等元数据；`reboot-mode` 必须先于 `qcom-pon` 加载。`modinfo` 的 `depends` 应显示 `qcom-pon` 依赖 `reboot-mode`（以实际构建出的 modinfo 为准）。
- 预期数量：v17 188 个 + 2 个 = **190 个 `.ko`**；v17 原有 188 个哈希全部保持不变。加上 vendor_dlkm_618_v7.img 现有 3 个后的 merged closure 应自洽无损。
- 做 standalone 与 merged closure：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`；做 QEMU 6.18 加载 smoke（190 PASS / 0 FAIL），检查这两个模块在 QEMU 中能否加载/出现于 `/proc/modules`。
- 不用 MCA。不要改现有 188 个模块排序之外的无关内容；只允许新增这 2 个及对应 dep 元数据。
- 输出约定：与 v18 的 KSU boot 一起做同一个 `vendor_boot` 候选（见第 5 节），AVB 规则与 v17 相同。
- 真机（总控执行）的验收：`/proc/bus/input/devices` 中应出现 `pmic_pwrkey`、`pmic_resin`、`pmic_pwrkey_bark`、`pmic_pwrkey_resin_bark`（以实际为准）；测试电源键唤醒/息屏。

## 4. 子任务 B2：电池/USB 供电驱动——先审计，候选需用户批准

### 4.1 已经核实的事实（不要重新猜测）

- 原厂 6.6 的 `battery` 节点来自 `mca_business_battery`，`usb/wireless` 来自 `mca_business_charger`；原厂 `/proc/modules` **没有 qti_battery_charger**。
- 原厂 DTS 里有 `qcom,pmic_glink/qcom,battery_charger`，`compatible = "qcom,battery-charger"`（qti_battery_charger 的 match），但 **`status = "disabled"`**。
- 6.18 的 mca 注册器是 no-op；6.18 `sun_perf` 配置已有 `CONFIG_QTI_BATTERY_CHARGER=m`、`CONFIG_QTI_BATTERY_GLINK_DEBUG=m`；v17 ramdisk 未包含 `qti_battery_charger.ko`。
- qti_battery_charger 的 21 个依赖（`qti_pmic_glink`、`panel_event_notifier`、`pdr_interface`、`qmi_helpers`、`rproc_qcom_common`、`qcom_smd`、`qcom_glink*`、`qcom_scm`、`gh_*`、`mem_buf_dev`、`secure_buffer`、`debug_symbol` 等）在 v17 已全部加载。Bazel 目标 `//soc-repo:sun_perf/drivers/power/supply/qti_battery_charger` 已确认存在。

### 4.2 要做的事

1. 构建 `qti_battery_charger.ko`，检查 `modinfo` 的 `depends` 与 v17/v18 已加载模块闭包，若出现新缺失依赖必须报告，不得盲加。
2. **单加 .ko 不会 probe**，因为 DT 节点 disabled。请给出一份**最小 DTB 变更提案**：只把 `/soc/qcom,pmic_glink/qcom,battery_charger` 的 `status` 从 `disabled` 改为 `okay`，完整列出原/新值，并用 dtc 解出的 diff 证明其他节点与属性零变化（不改 sensor、display、thermal、电压、时钟等）。
3. 可离线构建一个单独的实验候选：在 v18 基线 ramdisk 上再加入 `qti_battery_charger.ko`，并对 v18 使用的 DTB 副本做上面的一处 `status` 改动。**在报告中必须标注 `REQUIRES_USER_APPROVAL_FOR_DTB_STATUS`，且该候选不得称为已批准可刷镜像**。若对 DT 节点启用有安全顾虑，先报告，别硬来。
4. 审计并记录：启用该节点后 `qti_battery_charger` 会做哪些 write/charger 控制，是否会加载 wireless 固件；不得新增强制充电参数、不得在 init 脚本写充电控制节点、不得启用快充/电荷泵。只是基础供电/电池驱动探测。
5. 如果 `qti_battery_charger` 的 probe 或数据依赖在当前 6.18/DT 上不完整，立即停止“可生效”假设，改为报告缺失项，不写 MCA 兼容层。

候选文件名：`out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img`（纯 payload 放 `out_phase2_boot/phase2c_v18/vendor_boot_618_phase2c_v18_battery_candidate.img`）。候选的模块数应为 191（190 + qti_battery_charger，若闭包证实不需要额外模块）。**请保留一份不带电池改动的 v18 基线，供先行只验证 KSU + 电源键。**

## 5. 交付物与命名

1. **v18 基线（无 DTB 改动）**：
   - `out_phase2_boot/boot_618_v18_ksu_avb.img`
   - `out_phase2_boot/vendor_boot_618_phase2c_v18_avb.img`（190 ko = v17 188 + qcom-pon + reboot-mode）
   - `out_phase2_boot/phase2c_v18/` 下对应纯镜像。
2. **电池候选（DTB 需审批）**：
   - `out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img`
   - 同名纯镜像与 DTB patch/diff。
3. **`out_phase2_boot/phase2c_v18/PHASE2C_V18_REPORT.md`**（并保留证据目录 `evidence/`）：
   - KernelSU tag/commit、修改文件与原因、KSU 源码集成 diff（不含第三方整个仓库的拷贝）；
   - 构建命令、构建日志、`.config` 差异、`CONFIG_KSU=y` 与关键符号证据；
   - boot 镜像/AVB 校验、哈希与大小；
   - vendor_boot 190 模块清单、与 v17 模块哈希对比（应仅新增 2 个，原 188 个不变）、closed closure 与 QEMU 结果；
   - qti_battery_charger 闭包、DT 节点原文/变更、候选标记；
   - 明确 `REAL_DEVICE_VALIDATION=PENDING`、`NO_DEVICE_ACCESS=yes`。
4. 交付记录里请用 WSL `sha256sum` 给出产物最终 SHA256，并保留构建日志。不要覆盖任何历史文件。

## 6. 静态审计要求：`goodix_core.ko` / 触摸（不要凭“第 3 个设备”臆测）

- v17 的 `v17_logcat.txt:9190` 有 `TouchMonitorThread ... get /dev/input/event1 name=goodix_ts`；v17 `/proc/modules` 中 `goodix_core` 和 `xiaomi_touch` 也已加载。**“goodix 未注册输入设备”并不成立**：v17 只出现 event0/event1，是因为缺少 pmic_pwrkey/haptics 等设备。
- 因此本轮不要改 `goodix_core.ko` 或触摸 DT 来“修无触摸”。只做静态审计：核对 `goodix_core` 的依赖/DT 状态、v17 与 6.6 的差异；如发现真正缺失的 DT 节点/依赖，列出来作为“待实机 dmesg 验证后的下一步”，严禁盲改。
- 6.18 启动并拿到 `su` 后（总控执行）再采集 `/proc/bus/input/devices`、`getevent -lp`、`dmesg` 验证触摸上报；在没有真机证据前，不改触摸相关代码或模块。

## 7. 完成后请回报

- 哪些产物已完成、哪些被门禁阻塞（DT status 待用户批准）；
- 每个产物的绝对路径和 SHA256；
- 构建命令、是否发生再构建/重编、`.config` 差异；
- 任何新发现的未满足依赖或有风险的内核行为。

**门禁提醒**：本轮没有用户对“启用 `qcom,battery_charger` DT 节点”的明确批准。你可以构建并标注电池候选，但不得把它标为已审批可刷；也不得自行刷机。
