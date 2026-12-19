# Phase 2C-v18 离线构建与审计报告

- 日期：2026-12-17（CST）
- 设备：REDMI K90 / annibale / SM8750，目标槽位 _b（本轮未连接）
- 基线：Phase 2C-v17（vendor_boot 188 个模块，AVB edb7e4d8...；boot AVB 72e8a841...）
- 性质：离线构建、审计、打包和验证；未连接设备，未运行 adb/fastboot，未刷机
- 权威验证记录：out_phase2_boot/phase2c_v18/evidence/final_verification_phase2c_v18.txt（根目录有同名副本）
- 最终验证标记：FINAL_VERIFICATION_V18=PASS
- 门禁：NO_DEVICE_ACCESS=yes；REAL_DEVICE_VALIDATION=PENDING

## 0. 结论摘要

1. 已按任务 A 将官方 tiann/KernelSU tag v3.3.1（commit 0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d）接入 6.18.39 内核源码并内置到 Image，未下载任何预制 GKI boot 镜像。KernelSU 目录按 setup.sh 的等价方式放入 common/drivers/kernelsu；common/drivers/Makefile、common/drivers/Kconfig 和 soc-repo/configs/sun_perf.bzl 已接入。Kbuild 中仅把 offline fallback 的 KSU_VERSION 固定为 32680（= 30000 + 2680；与设备原厂 v3.3.1 kernelsu.ko 日志和本镜像启动日志一致）；除此之外 KernelSU 源码与上游 v3.3.1 相同。
2. 已用任务规定的低内存参数构建 //common:kernel_aarch64_dist：BUILD_RC=0，Bazel elapsed 845.400 s，21 total actions。生成的 .config 有 CONFIG_KSU=y，前 188 个旧模块与配置基线相比只有 KernelSU 配置块变化。System.map 中有 199 个以 ksu_ 开头的文本符号，关键内置符号均存在；没有生成可加载的 6.18 kernelsu.ko，也没有把它放入 vendor_boot。modules.builtin 仅把 kernel/drivers/kernelsu/kernelsu.ko 记为 built-in 元数据。
3. boot KSU 镜像已按 Phase 1 规范重建：96 MiB、header_version=4、cmdline 空、ramdisk 空、AVB Algorithm=NONE、sha256、原厂三项 boot AVB props 原样保留，avbtool verify_image PASS。与 v17 boot 的结构差异仅在 kernel 内容/大小。
4. 已构建 qcom-pon.ko 和 reboot-mode.ko，构成 190 模块的 v18 基线 vendor_boot；boot 段模块顺序保持原有 188 模块相对顺序，并在 pm8941-pwrkey.ko 之前插入 reboot-mode.ko、qcom-pon.ko（reboot-mode 先于 qcom-pon）。基线不修改 DTB。
5. qti_battery_charger.ko 已构建，但构建过程必须先做一项 6.18 API 编译适配：struct power_supply_config 已无 of_node，改为 psy_cfg.fwnode = dev_fwnode(bcdev->dev)（仅一行语义等价迁移，未改充电策略/参数）。随后构建成功；该源码改动应和电池候选一并审查，审计本身不批准它。
6. 电池候选包含 191 个模块，并只把 DTB 中 /soc/qcom,pmic_glink/qcom,battery_charger 的 status 从 disabled 改为 okay。vendor_boot 的 DTB 实际是 8 个拼接 FDT，候选对全部 8 个 FDT 做同一个属性修改；dtc 解码 diff 证明每份 FDT 仅此一项属性变化。候选标记为 REQUIRES_USER_APPROVAL_FOR_DTB_STATUS，当前未获用户批准，不得当作已批准可刷镜像。
7. qti_battery_charger 的静态审计显示：目标节点、21 个 Bazel 依赖、25 个模块闭包和 ADSP 运行链均已具备，未发现缺失依赖；probe 仅做必需的 BATT_CHG_CTRL_LIM_MAX 读取和一次 BC_SET_NOTIFY_REQ 写入，不写充电电流/电压/OTG/快充/电荷泵，不在 probe 或启动阶段自动加载无线固件。离线无法证明 ADSP charger-PD 固件会在 probe 时响应 BATT_CHG_CTRL_LIM_MAX；这是候选唯一无法离线闭合的运行前提。
8. goodix_core / xiaomi_touch 只做了静态审计，未修改源码、模块或触摸 DT。v17 日志已证明 goodix_ts 注册；6.18 与归档 6.6 的 goodix 源码来源（warsaw 与 p11）及配置文件名（warsaw_gtp_thp_config.ini 与 annibale_gtp_thp_config.ini）存在已记录差异，待真机 dmesg 验证，不构成本轮修改。
9. 离线验证通过：v18 基线 standalone/merged closure 为 190/193，电池候选为 191/194，五项错误计数全 0；QEMU 6.18 smoke 基线 190 PASS / 0 FAIL / 0 Kernel findings，候选 191 PASS / 0 FAIL / 0 Kernel findings，KSU 内置启动日志为 version 32680；84 个预 v18 历史镜像逐项哈希校验通过。
10. 待用户批准事项：电池候选的 DTB status 改动；qti_battery_charger.c 的 fwnode 编译适配；之后才可进行真机验收。基线（KSU + 电源键，无电池 DTB 改动）可先单独验证。

## 1. 基线、范围与不可变对象

### 1.1 已确认的 v18 输入事实

- 手机当前为原厂 6.6.118（_b，sys.boot_completed=1），su -v 为 3.3.1:KernelSU，su -c id 为 uid=0(root)，ksud 3.3.1 (uapi: 5)；/data/adb/modules 21 个模块，无 .ko、无含 insmod/modprobe 的脚本。本轮没有再次接触设备，全部以归档事实为准。
- v17 实机已达成 boot_completed=1、qrtr_smd 已加载、无 sensors QMI 超时、无 watchdog。v17 的 188 个模块是回归基线。
- 本轮使用的历史镜像哈希必须保持不变：boot_618_avb.img 为 72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de；v17 AVB 为 edb7e4d8537dea517b05decdd79331a879f4f5283325d0e6147d4504e9a75cfd；v17 纯镜像为 be83d493a7bc121adb0556bf770983e2d40548bad16e8c8029917638bac92e5c；vendor_dlkm_618_v7.img 为 a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb。
- 原厂 DTB 为 8 个拼接 FDT，sha256 为 1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924；本轮只对候选副本做电池节点 status 修改，原 DTB、DTBO、init_boot_b、vbmeta* 和底层分区均未触碰。

### 1.2 本轮不变量

- 全程离线，未执行 adb、fastboot、刷机或设备文件写入。
- 未覆盖任何历史镜像；最终验证对 84 个预 v18 镜像逐项校验，结果全部 OK。
- v17 原有 188 个 .ko 在 v18 基线及电池候选 vendor_boot 中全部逐字节不变；特别核对了 msm_drm.ko（b4e7cfa5...）、msm_kgsl.ko（7abd539d...）、qrtr-smd.ko（5dd9a91c...）、qcom_va_minidump.ko（a0d8ec35...）、nvmem_qcom-spmi-sdam.ko（d7607130...）。
- vendor_dlkm_618_v7.img 未改动；boot_618_avb.img、init_boot、vbmeta、原厂备份均未改动。
- 未写 MCA 兼容层，未恢复 MCA；qti_battery_charger 仅作为独立候选模块。

## 2. 任务 A：KernelSU v3.3.1 内置到 6.18 Image

### 2.1 来源、集成和版本码

- 来源：/home/kokomi/kernel_work/KernelSU-v3.3.1-src，tiann/KernelSU tag v3.3.1，commit 0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d；clone 为 shallow，工作区干净。
- 官方自 v3.0 起不发布预制 GKI boot；本轮没有下载任何预制 GKI boot 镜像，全部从源码编进 Image。
- 源码拷贝到 common/drivers/kernelsu。由于上游 kernel/include/uapi 是指向仓库顶层 uapi 的相对符号链接，拷贝将 6 个 UAPI 头文件实际物化到 common/drivers/kernelsu/include/uapi；最终目录为 94 个 kernel 文件 + 6 个 UAPI 文件 = 100 个文件，无符号链接、无 .git。除 Kbuild 的版本 pin 外，拷贝与上游 v3.3.1 逐文件一致（源码清单见 evidence/ksu/kernelsu_v3.3.1_source.sha256 和 kernelsu_copied_tree.sha256）。
- 集成改动：
  - common/drivers/Makefile：新增 obj-$(CONFIG_KSU) += kernelsu/
  - common/drivers/Kconfig：在 endmenu 前新增 source "drivers/kernelsu/Kconfig"
  - soc-repo/configs/sun_perf.bzl：新增 "CONFIG_KSU": "y"
  - 未改 common/arch/arm64/configs/gki_defconfig（其哈希与 pre-v18 快照一致，为 887059725669bb5a8abe54386a3ed2d92438e94515b9132ce47f0883f4f10563）
- 版本码：KernelSU 上游公式是 30000 + git rev-list --count HEAD。离线 clone 只有 1 个 commit，若直接使用 git fallback 会得到错误值 30001 或 16。设备原厂 v3.3.1 的 kernelsu.ko 启动日志为 welcoming version 32680；本镜像的 Kbuild fallback 固定为 KSU_VERSION=32680。Kbuild 的唯一本地修改见 evidence/ksu/kernelsu_v3.3.1_version_pin.diff。
- 所有 KernelSU 上游代码在 6.18.39 上编译通过，静态审计未发现必须的额外源码修复；详见 evidence/ksu/kernelsu_v3.3.1_static_audit.md。

### 2.2 配置差异

- //common:kernel_aarch64_dist 实际使用 common/arch/arm64/configs/gki_defconfig；该 defconfig 未修改。KernelSU 的 Kconfig 为默认 y，依赖 CONFIG_KPROBES=y、CONFIG_KPROBE_EVENTS=y、CONFIG_EXT4_FS=y 已满足，因此最终 GKI .config 自动得到 CONFIG_KSU=y。
- 生成配置（kernel_aarch64_config/out_dir/.config）相对 pre-v18 基线只增加了 KernelSU 菜单块：新增 9 行（含一个空行），0 行删除，具体为 CONFIG_KSU=y、KSU_DEBUG/KSU_DISABLE_MANAGER/KSU_DISABLE_POLICY 均未设置、# end of KernelSU。
- sun_perf.bzl 的 CONFIG_KSU=y 使 DDK 的 sun_perf 生成配置同样增加同一 KernelSU 块；diff 为 9 行新增、0 行删除。sun_perf.bzl 本身不驱动 GKI Image，最终 Image 的 KSU=y 来自 Kconfig 默认值；这点已用最终 .config 和 System.map 验证。
- 未修改 CONFIG_KPROBES、CONFIG_KPROBE_EVENTS、CONFIG_EXT4_FS、CONFIG_KALLSYMS_ALL 等既有配置。

### 2.3 构建结果与符号证据

~~~bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //common:kernel_aarch64_dist
~~~

- BUILD_RC=0；Bazel Elapsed 845.400 s，Critical Path 784.95 s，21 total actions（1384 action cache hit、2 internal、19 linux-sandbox）。
- Image：44,075,520 B，sha256 1164b6fd0ba31fb363b62af95b41a671f5f7f1be8efc9a4bf55b2172cab6c123。vmlinux sha256 ed096363ca6aee84a5b5cfb781c07622e233a9942d6118208158daa93d137dd6；System.map sha256 12b8043fcb0211e4886353c44c8364f8ab03e5e4f5288614154174701d39c75b；.config sha256 002ced95d9c3c5cd7d36adc5dcf7360ef1a1ebb93d2b002b6561e75df8964c9e。
- System.map 中有 199 个 [tT] ksu_ 符号；全局符号包括 kernelsu_init、ksu_supercall_handle_ioctl、ksu_handle_execveat_ksud、ksu_handle_setresuid、ksu_lsm_hook、ksu_handle_execve_sucompat、ksu_handle_umount 等。ksu_install_rc_hook 为 static 且被内联，不在 System.map 中，不把它作为检查项。
- Image 和 vmlinux 均含字符串 KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu；QEMU 启动日志也打印了同一行。
- 没有生成 kernelsu.ko 文件；build 输出目录和 vendor_boot 的 lib/modules 中均无 kernelsu.ko。kernel_aarch64/modules.builtin 第 456 行把 kernel/drivers/kernelsu/kernelsu.ko 记为 built-in 元数据。
- 构建日志：out_phase2_boot/phase2c_v18_build.log（sha256 6a4a555a443b89a23a8891bf56e011804530bf77583622fa3d27d60eac71f0b0）；命令：evidence/build/build_command_v18_kernel.txt。

### 2.4 boot_618_v18_ksu 镜像

- 输入 Image：上述 1164b6fd...；按 Phase 1 规范用 mkbootimg 生成 boot_618_v18_ksu.img，再写入 96 MiB AVB hash footer。
- 纯镜像：out_phase2_boot/phase2c_v18/boot_618_v18_ksu.img，44,081,152 B，sha256 b6187b934eacf48c979f698eca0fb8db528084e83d700520736b7bbd56b6925d。
- AVB 镜像：out_phase2_boot/boot_618_v18_ksu_avb.img，100,663,296 B，sha256 5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0。
- 头部：header_version=4，cmdline 空，ramdisk 0 B，kernel 44,075,520 B；与 v17 boot 对比，头部字段、cmdline、ramdisk、AVB 布局仅 kernel 大小/内容变化（头部页差异偏移为 9,10），内核偏移 4096，后部 1536 B 零填充保持。
- AVB：Algorithm=NONE，hash_algorithm=sha256，partition_size=100663296，partition_name=boot；原厂三项 AVB props 全部保留：os_version=15、fingerprint=Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys、security_patch=2026-11-01。avbtool verify_image PASS。
- v17 boot AVB 和纯镜像本轮未被改动；旧 boot 哈希校验通过。

## 3. 任务 B1：qcom-pon 与 reboot-mode（190 模块基线）

### 3.1 证据与构建

- 6.18 的 qcom-pon.c 在 probe 末尾调用 devm_of_platform_populate()，在 pon_hlos@1300 下创建 pmic_pwrkey / resin 子设备；v17 已有 pm8941-pwrkey.ko 和 pmic-pon-log.ko，但缺少 qcom-pon.ko 及依赖 reboot-mode.ko，因此没有 pmic_pwrkey 输入设备。
- 构建命令：在任务规定的同一组 Bazel 参数下构建以下目标：

~~~bash
//soc-repo:sun_perf/drivers/power/reset/qcom-pon
//soc-repo:sun_perf/drivers/power/reset/reboot-mode
//soc-repo:sun_perf/drivers/power/supply/qti_battery_charger
~~~

- 模块尝试 1（含 qti）构建失败；修正 qti 的 6.18 API 后，尝试 2 成功：BUILD_RC=0，Bazel elapsed 10.493 s，3 total actions。两次日志见 evidence/logs/phase2c_v18_module_build_attempt1_compile_failed.log 和 phase2c_v18_module_build_attempt2_success.log。
- reboot-mode.ko：16,296 B，sha256 0b374421b1164801095f787b6e89b6c295f0ebe5d8a52a084d64152c406c9e55；modinfo name=reboot_mode，depends 空，vermagic 正确。
- qcom-pon.ko：14,848 B，sha256 1c1b9b58a1db151a62500ccd8187fbc041f91957112a60113d05d8222fae7712；name=qcom_pon，depends=reboot-mode，10 条 OF alias（pm8916/pm8941/pms405/pm8998/pmk8350-pon），vermagic 正确。

### 3.2 vendor_boot 基线

- 从 v17 AVB 解包得到 195 文件/188 模块，验证与 v17 工作目录的 ramdisk 逐文件一致后，仅新增 reboot-mode.ko、qcom-pon.ko；模块总数 190，文件数 197。
- modules.load 与 modules.load.recovery：在第 37 行 pm8941-pwrkey.ko 之前插入 reboot-mode.ko（第 37 行）和 qcom-pon.ko（第 38 行），原有 188 模块相对顺序保持不变，reboot-mode 先于 qcom-pon，实际加载顺序满足。modules.load 与 modules.load.recovery 相同。
- modules.dep 新增 /lib/modules/reboot-mode.ko: 与 /lib/modules/qcom-pon.ko: /lib/modules/reboot-mode.ko。modules.alias 新增 10 条 qcom_pon OF alias。modules.softdep、modules.blocklist 与 v17 完全相同。
- 纯镜像：out_phase2_boot/phase2c_v18/vendor_boot_618_phase2c_v18.img，11,460,608 B，sha256 04ee1eebcada2ea79d6d3c00bbb2ed6ffb927d5bc34a83e5320edcdc8894ae70。
- AVB 镜像：out_phase2_boot/vendor_boot_618_phase2c_v18_avb.img，100,663,296 B，sha256 c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8；Algorithm=NONE、sha256、vendor_boot fingerprint prop 保留，verify_image PASS。
- 基线 DTB 仍为原厂 DTB（sha256 1117971e...）；bootconfig 7 行、末行 androidboot.selinux=permissive；fstab 与 v17 一致；没有 delay_sec=95。

### 3.3 基线验证

- 190 模块 standalone closure：UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0。
- 190 + vendor_dlkm_618_v7.img 的 3 个模块（qcom_q6v5_pas.ko、k90_dlkm_ready.ko、goodix_core.ko）合并 closure：193 模块，五项错误计数全 0。
- QEMU 6.18 smoke：190 PASS / 0 FAIL / 0 Kernel findings，VERDICT: PASS。KernelSU 内置日志 version 32680 出现；/proc/modules 中有 qcom_pon 和 reboot_mode。QEMU initramfs 的 190 个模块哈希与镜像 payload 一致，load.order 与镜像 modules.load 一致。
- 未做任何 DTB 改动；基线不启用 qti_battery_charger。

## 4. 任务 B2：qti_battery_charger 与电池候选

### 4.1 构建阻塞与最小 6.18 API 适配

- 尝试 1 在 6.18.39 编译失败，唯一错误是：

~~~text
qti_battery_charger.c:1452:10: error: no member named 'of_node' in 'struct power_supply_config'
~~~

- 6.18 的 struct power_supply_config 字段已变为 fwnode（common/include/linux/power_supply.h:246-261）；6.18 其他 power supply 驱动统一使用 dev_fwnode(dev)。因此构建过程在 battery_chg_init_psy() 中做了一行语义等价迁移：

~~~c
- psy_cfg.of_node = bcdev->dev->of_node;
+ psy_cfg.fwnode = dev_fwnode(bcdev->dev);
~~~

- 这是编译 API 适配，不修改充电策略、参数、阈值、电流、电压或任何初始化脚本；不是 MCA 兼容层。修改前源码 sha256 为 0bb267c2a4204bd342af25d5ec9c8c5999e3b63ce7fd8755db6aba8c276df3d1，修改后为 0cd50681db5831b06c8891357f37a284dd46e04553bb89f3b9dfe0b4a31e04fa；diff 在 evidence/battery/qti_battery_charger_6.18_fwnode_api_fix.diff。该源码改动未经用户批准，需与候选 DTB 一并审查。
- 尝试 2 构建成功：BUILD_RC=0，elapsed 10.493 s，3 total actions。

### 4.2 依赖与模块元数据

- 构建产物 qti_battery_charger.ko：73,784 B，sha256 8a18bf84002c493f26d253d78ee0c2fdfee85eba31c3fbf591c02d6b2be47854；name=qti_battery_charger；modinfo depends=panel_event_notifier,qti_pmic_glink；vermagic 为 6.18.39-android17-6-maybe-dirty-4k...；无 alias（源码没有 MODULE_DEVICE_TABLE），因此必须在 modules.load 中显式加载，不能依赖 modalias 自动加载。
- Bazel target 声明的 21 个构建依赖全部在 v17 的 188 模块集合中存在（missing_target_deps=0）；静态审计给出的 25 模块扩展闭包 missing=0。没有新缺失依赖，也没有为此新增任何模块。
- 候选 ramdisk 新增 qti_battery_charger.ko，module count=191，file count=198；modules.load 在末尾第 191 行显式加载它；modules.dep 新增 /lib/modules/qti_battery_charger.ko: /lib/modules/panel_event_notifier.ko /lib/modules/qti_pmic_glink.ko；modules.alias 不加 qti 条目（因为没有 alias）。packaging 过程未加入任何 init 脚本。

### 4.3 DTB 最小变更与候选镜像

- vendor_boot 的 DTB 是一个由 8 个 FDT 拼接的 payload。原厂 DTB 中 8 个 FDT 的 /soc/qcom,pmic_glink/qcom,battery_charger 都是 status="disabled"、compatible="qcom,battery-charger"。候选 DTB 对全部 8 个 FDT 只修改该节点的 status 为 "okay"。
- 结果：候选 DTB 4,112,976 B，sha256 1b4eaa5e1ff75c8113df46198191562eda2c7ba1d6cf9cc897f080fa2b21d284；原厂 4,113,008 B，sha256 1117971e...。dtc 解码 diff 共 96 行，每份 FDT 仅显示 status 的 disabled→okay 一行变化；其他节点、属性、phandle、display、thermal、时钟、电压等全部零变化。diff 保存在 evidence/dtb/dtb_battery_status.diff，逐 FDT 的修改前后哈希见 evidence/dtb/dtb_battery_status_verify.txt。
- 该修改在 8 个 FDT 上一致应用是为了覆盖该 vendor_boot DTB payload 的所有变体；基线和原厂 DTB 保持不动。DTBO（dtbo 分区）未修改。
- 电池候选纯镜像：out_phase2_boot/phase2c_v18/vendor_boot_618_phase2c_v18_battery_candidate.img，11,489,280 B，sha256 7501f3d880be5e9a7e1e02c3976182cde9c7b0164a2e662cd07d1d352ae9896a。
- 电池候选 AVB：out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img，100,663,296 B，sha256 5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec；AVB Algorithm=NONE、sha256、vendor_boot fingerprint prop 保留，verify_image PASS。
- 候选 gate 标记：REQUIRES_USER_APPROVAL_FOR_DTB_STATUS。候选当前未获用户批准，未被描述为已批准可刷镜像；基线镜像保持为不带电池 DTB 改动的版本。

### 4.4 qti_battery_charger 静态行为审计摘要

- 节点和依赖：父节点 qcom,pmic_glink 在 v17 中已由 UCSI supply 证明存活；无 reg、interrupt、child node、nvmem、ADC/IIO、UCSI、PD 或外部充电 IC 要求。21 个 Bazel deps 和 25 模块闭包存在；ADSP 所需的 qcom_q6v5_pas.ko 在 vendor_dlkm_618_v7.img 中。无需 reg/irq 等额外 DT 属性。
- 有效 DT 属性：原厂 DTBO 叠加后会给该节点增加 qcom,wireless-fw-name="idt9418.bin"、qcom,ship-mode-immediate、qcom,thermal-mitigation-step=500000、#cooling-cells=2 等可选属性。候选 DTB 没有修改 DTBO；这些属性来自原厂 DTBO，不是本轮新增。
- probe 行为：在离线静态审计中，probe 的唯一强制运行时前提是 ADSP charger-PD 固件对 BATT_CHG_CTRL_LIM_MAX 读取做出响应；若超时/无数据，probe 失败（-ETIMEDOUT 或 -ENODATA），不会创建 battery/usb/wireless supplies，也没有 fallback。
- probe 写入：静态审计列出的 probe 阶段写入只有一次 BC_SET_NOTIFY_REQ(0x04)；同时读取 BATT_CHG_CTRL_EN，并调度 USB-type 读取。没有在 probe 写充电电流、电压、OTG、快充或电荷泵参数，没有新增/启用快充，也没有写充电控制节点。
- 无线固件：probe 和启动阶段不会自动加载；仅有 /sys/class/qcom-battery/wireless_fw_update 或 wireless_fw_force_update 被显式写入时才会走 firmware_request_nowarn()。触发还需要 USB online 或 SOC≥50%、固件≥16 KiB、且 BC_WLS_FW_CHECK_UPDATE 返回 ret_code=1。候选没有加任何 init 触发；原厂 vendor_boot ramdisk 中未找到 idt9418.bin（vendor 分区是否包含未离线验证）。
- 充电/电源暴露：成功 probe 后会注册 qcom-battery class 和 battery cooling device，并让现有 USB PHY/EUD 及 battery 消费者看到新的 usb/battery supply；sysfs 会出现 ship_mode_en、restrict_chg、restrict_cur、charge thresholds 等可写控制。它们没有被本轮 init/probe 主动写入，但属于启用后的新风险面。
- 与 MCA 的关系：6.18 MCA 是 no-op；未恢复 MCA，未写 MCA 兼容层。若以后恢复 MCA，其 supply/class 名称可能与 qti 驱动冲突，届时需另行审计。
- 结论：静态上数据依赖和 probe 代码完整，但“probe 是否真的成功”仍是只能在真机 ADSP/charger PD 环境验证的运行时前提；QEMU 只验证了模块可加载，不验证 GLINK/ADSP RPC。详细审计报告：evidence/battery/qti_battery_charger_audit.md。

## 5. Goodix / xiaomi_touch 静态审计（只读，不改）

- v17 实机归档日志已证明触摸设备注册：v17_logcat.txt:9190-9191 的 TouchMonitorThread 打开 /dev/input/event1（name=goodix_ts）；6791-6792 行振动 HAL 枚举到 goodix_ts 和 gpio-keys。同次启动 /dev/input 只有 event0 和 event1，分别是 gpio-keys 与 goodix_ts；缺少的其他输入节点来自 qcom-pon/reboot_mode、qcom_hv_haptics、mi_fp 等 v17 未加载的驱动，而不是 goodix 未注册。
- 依赖：goodix_core -> xiaomi_touch -> panel_event_notifier；v17 已加载这三个模块。goodix_core.ko 不在 vendor_boot ramdisk，而在 vendor_dlkm_618_v7.img（sha256 2f3cfd89...）；xiaomi_touch.ko 在 vendor_boot ramdisk。两者依赖均满足，没有缺失模块。
- DT：原厂 base DTB 中 SPI 节点为 disabled，且没有 goodix@0/xiaomi-touch；原厂 dtbo_b.img 提供 goodix@0（fragment@67）和 /soc/xiaomi_touch（fragment@51），v17 触摸注册成功说明 DTBO 已被应用。所需 goodix 属性（panel-max-x/y/w、super-resolution、reset/irq GPIO、irq-flags、avdd/vdd、pinctrl、annibale 固件/配置名）存在。故本轮不把“缺 DT 节点”当作触摸问题。
- 差异（仅记录，不修复）：6.18 的 goodix 源码来自 K90 Ultra warsaw，归档的 stock 6.6 来自 p11；源码中 HTC_PROJECT_CFG_NAME 使用 warsaw_gtp_thp_config.ini，而 stock 6.6 dmesg 使用 annibale_gtp_thp_config.ini。可能影响 touchfeature/THP 用户态，但不影响输入注册。6.18 CONFIG_MIEV 未启用，所以 xiaomi_touch 的运行时依赖只有 panel_event_notifier；miev.ko 仍被加载。
- 没有修改 goodix_core.ko、xiaomi_touch.ko 或任何触摸 DT；v17 原有 xiaomi_touch.ko 在 v18 中哈希不变，vendor_dlkm 中的 goodix_core.ko 也未改变。完整报告：evidence/goodix/goodix_static_audit.md。

## 6. 离线验证汇总

### 6.1 模块清单和哈希

- v17 基线：195 文件 / 188 .ko；v18 基线：197 文件 / 190 .ko（+reboot-mode.ko、qcom-pon.ko）；电池候选：198 文件 / 191 .ko（另 +qti_battery_charger.ko）。
- v17 原有 188 个 .ko 在基线及候选中逐字节一致（哈希比对通过）。基线新增的两个 .ko 在候选中也保持不变。v17_modules.sha256 的文件 sha256 为 491856dace64dd7d3356d56186d7c2add674e5e79794040e9e6b291be484fa13。
- 候选模块文件哈希：qcom-pon.ko 1c1b9b58...、reboot-mode.ko 0b374421...、qti_battery_charger.ko 8a18bf84...；均保存在 evidence/new_modules_*.sha256 和 v18_modules_*.sha256。

### 6.2 closure

- 打包时使用 build artifact 运行：基线 standalone 190、merged 193；候选 standalone 191、merged 194；四项结果均为 UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0。
- 最终验证使用实际交付镜像内的模块字节重跑 closure。说明：KernelSU 内核构建重建了 common 的 zram.ko 与 zsmalloc.ko，使当前 Bazel artifact 与 v17 镜像原字节不同；按“v17 原有 188 个 .ko 逐字节不变”要求，镜像保留 v17 字节。为使 closure 对准实际交付内容，最终验证把 phase1 TSV 中这两项的 artifact 路径指向解包出的 v17 模块；其余模块使用最终镜像/构建 artifact。结果仍为 190/193/191/194，五项错误计数全 0，且 closure final_modules.tsv 与镜像模块哈希逐项一致。打包时的 artifact-based closure 也同样为全 0。QEMU 也证明这两个旧字节模块可被新 Image 加载。
- merged closure 包含 vendor_dlkm_618_v7.img 的 qcom_q6v5_pas.ko、k90_dlkm_ready.ko、goodix_core.ko，哈希与镜像提取一致。

### 6.3 QEMU 6.18 smoke

- 基线：190 PASS / 0 FAIL / 0 Kernel findings，VERDICT PASS；日志含 KernelSU: welcome to KernelSU version 32680；/proc/modules 含 qcom_pon、reboot_mode；initramfs 哈希 2d5c4e852506933cc5df3bfd8fde591135faf628d5dcca78a98d5906abc119c7。
- 候选：191 PASS / 0 FAIL / 0 Kernel findings，VERDICT PASS；同一 KSU 启动日志；/proc/modules 含 qcom_pon、reboot_mode、qti_battery_charger；initramfs 哈希 5ad9238960c59e43f590ee787e82bcb8e4c1c83cbc5da8579ba42cb2700f1447。
- 两份 QEMU initramfs 的模块哈希与各自镜像 payload 逐一相等，load.order 与镜像 modules.load 完全一致。QEMU 只验证模块加载和 KSU 初始化，不覆盖 PMIC GLINK、ADSP charger-PD、充电固件或真实电源行为。

### 6.4 AVB、历史镜像和源码/配置不变量

- boot AVB 与两个 vendor_boot AVB 均 avbtool verify_image PASS；三个 AVB 文件均为 96 MiB，Algorithm=NONE、sha256，props 符合各自原厂字段。
- boot 纯镜像/AVB 与 v17 boot 对比：header v4、空 cmdline、空 ramdisk；头部页仅 kernel 大小/内容改变，后部 1536 B 零填充不变。
- v18 三个主镜像（boot、vendor 基线、vendor 候选）的纯镜像与 AVB payload 前缀逐字节一致。
- 84 个 pre-v18 镜像全部通过 sha256sum 校验（0 FAILED）；其中包含 v17 AVB/纯镜像、boot_618_avb、vendor_dlkm_618_v7 和 82 个历史镜像。
- gki_defconfig 未改；GKI .config 只增加 KernelSU 块；sun_perf.config 也只增加 KernelSU 块（9 行新增、0 行删除）。
- 目标相关源码改动只有：KernelSU 接入文件（Makefile/Kconfig/sun_perf.bzl）、KernelSU Kbuild 的版本 pin，以及 qti_battery_charger.c 的一行 fwnode 编译适配。没有改 init 脚本、没有改 fstab/bootconfig、没有改 MCA、没有改触摸 DT 或驱动。

## 7. 构建命令汇总

~~~bash
# 1) KernelSU 内置 GKI Image
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //common:kernel_aarch64_dist

# 2) qcom-pon / reboot-mode / qti_battery_charger
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //soc-repo:sun_perf/drivers/power/reset/qcom-pon \
  //soc-repo:sun_perf/drivers/power/reset/reboot-mode \
  //soc-repo:sun_perf/drivers/power/supply/qti_battery_charger
~~~

## 8. 阻塞项、风险与待用户批准

1. 电池候选 DTB：8 个 FDT 的 qcom,battery_charger.status 从 disabled 改为 okay。当前没有用户批准。候选必须保持标记 REQUIRES_USER_APPROVAL_FOR_DTB_STATUS；未获批准前不得刷入，也不得当作已批准可刷镜像。
2. qti_battery_charger.c 的 fwnode 编译适配是构建过程中新增的源码改动（仅编译适配，无策略改动）。审计不批准该源码 delta；请用户同时确认是否接受。若不接受，应撤掉该改动及依赖它的电池候选，仅保留 190 模块基线。
3. 运行时前提未证实：ADSP charger-PD 对 BATT_CHG_CTRL_LIM_MAX 的响应无法在 QEMU 验证；失败时 probe 不创建任何供电节点。即使获批，也需真机 dmesg/供电节点检查。
4. 真机验证：KSU 的 stock ksuinit 是否正确识别内置 KSU 并跳过 6.6 kernelsu.ko、sensorservice/watchdog 在 v18 Image 上的表现、qcom-pon/power key、电池 probe 和 boot_completed 都待用户批准后由总控验证。
5. fastrpc 仍未纳入（v17 遗留项，本轮范围不包含）；不会因 v18 而消失。
6. v18 未加入 qcom_hv_haptics；本轮只补电源键所需 qcom-pon/reboot-mode，haptics 输入仍缺失。goodix 触摸 source 来源/配置文件名差异（warsaw 与 p11、warsaw_gtp_thp_config.ini 与 annibale_gtp_thp_config.ini）只记录，未修改。
7. 本轮没有对 qti_battery_charger 的无线固件文件是否存在、ADSP 固件版本、充电特性做真机验证；没有新增或修复 MCA/快充/电荷泵，也不能声称恢复原厂 6.6 充电行为。

## 9. 交付物与 SHA256 汇总

### 9.1 主镜像

| 交付物 | 大小 (B) | SHA256 |
|---|---:|---|
| out_phase2_boot/boot_618_v18_ksu_avb.img | 100663296 | 5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0 |
| out_phase2_boot/phase2c_v18/boot_618_v18_ksu.img | 44081152 | b6187b934eacf48c979f698eca0fb8db528084e83d700520736b7bbd56b6925d |
| out_phase2_boot/vendor_boot_618_phase2c_v18_avb.img | 100663296 | c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8 |
| out_phase2_boot/phase2c_v18/vendor_boot_618_phase2c_v18.img | 11460608 | 04ee1eebcada2ea79d6d3c00bbb2ed6ffb927d5bc34a83e5320edcdc8894ae70 |
| out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img | 100663296 | 5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec |
| out_phase2_boot/phase2c_v18/vendor_boot_618_phase2c_v18_battery_candidate.img | 11489280 | 7501f3d880be5e9a7e1e02c3976182cde9c7b0164a2e662cd07d1d352ae9896a |

### 9.2 补丁、diff 与验证/审计材料

| 文件 | SHA256 |
|---|---|
| out_phase2_boot/phase2c_v18/phase2c_v18_ksu_integration.patch | dad271eb3b6c39e878d860a04985fe68b651b71a24802c42a0b535d6b4db695f |
| out_phase2_boot/phase2c_v18/evidence/ksu/kernelsu_v3.3.1_version_pin.diff | a7e4f7f690c10e3e7d4773386f381be21b8d08a6594109f2fb65a0a0ebfaedab |
| out_phase2_boot/phase2c_v18/evidence/battery/qti_battery_charger_6.18_fwnode_api_fix.diff | 0bd9678b8a8e5a3ff1ed703cf5ae2987f2fc06ed154f821cdacd4b58a8815b53 |
| out_phase2_boot/phase2c_v18/evidence/dtb/dtb_battery_status.diff | 51a6aabc256c3eca553552785a817e537e6638088c411b6435337af8135a3770 |
| out_phase2_boot/phase2c_v18/evidence/ksu/kernelsu_v3.3.1_static_audit.md | 9bb9815e767199d6311e729278248a0fc7f1e198ccf87014c766f184f75f627c |
| out_phase2_boot/phase2c_v18/evidence/battery/qti_battery_charger_audit.md | 1c7dee7e644797008d49aa664e7d9291ae38a98545bd9eee83369cfe5d2e3e18 |
| out_phase2_boot/phase2c_v18/evidence/goodix/goodix_static_audit.md | bca24ee8844106b1fa11ae13fd80fca73a0ae52531b4c5c154ad3839d700ca03 |
| out_phase2_boot/phase2c_v18_build.log | 6a4a555a443b89a23a8891bf56e011804530bf77583622fa3d27d60eac71f0b0 |
| out_phase2_boot/phase2c_v18_module_build.log | dfed9c851c2e984e49186b30a653b5e67df656996ed2b85ffc196ef7700d635f |
| out_phase2_boot/phase2c_v18_boot_package.log | 6568e6e6969ab576a0f1a23abb7d7093122af24d861ac2e8681a920ac8bfb12c |
| out_phase2_boot/phase2c_v18_vendor_package.log | 5148f4dab1be7bb6086dc2d3e0beedd2d8ae56707e67430840c4fe38697d23a9 |
| out_phase2_boot/phase2c_v18/evidence/config/kernel_aarch64.config | 002ced95d9c3c5cd7d36adc5dcf7360ef1a1ebb93d2b002b6561e75df8964c9e |
| out_phase2_boot/phase2c_v18/evidence/config/sun_perf.config | 8c3ef37575cfd0686e2883f14785fb9262ee27ac449b5bfa2694155b1bac1f94 |
| out_phase2_boot/phase2c_v18/evidence/qemu/qemu_phase2c_v18_baseline_190.log | 120f2bbcb62d4b557143983a1464451f4618ec434134255bfaf666240d304c22 |
| out_phase2_boot/phase2c_v18/evidence/qemu/qemu_phase2c_v18_battery_candidate_191.log | b3b7b6c525ed78e5f74e7ff6db4254409f1af1515a2608f24b0e6267a39e0561 |

最终验证记录：out_phase2_boot/phase2c_v18/evidence/final_verification_phase2c_v18.txt（根目录副本 final_verification_phase2c_v18.txt），末尾输出 FINAL_VERIFICATION_V18=PASS。最终验证记录和最终验证脚本的 SHA256 在最终答复中给出。

## 10. 最终声明

- NO_DEVICE_ACCESS=yes；REAL_DEVICE_VALIDATION=PENDING。
- v18 基线（KernelSU 内置 Image + 190 模块 vendor_boot + stock DTB）已完成离线构建与验证，可提交审查；电池候选已完成，但当前明确处于 REQUIRES_USER_APPROVAL_FOR_DTB_STATUS 状态，未获用户批准，不能作为已批准可刷镜像，也不得自行刷机。
- 电池候选还包含 qti_battery_charger.c 的 fwnode 编译适配，须由用户单独确认。
- 没有在本轮进行任何真机验收；KSU 内置是否被 stock ksuinit 正确识别、sensorservice/watchdog 是否继续正常、电源键是否恢复、qti probe 是否成功、boot_completed 是否达成，都必须由下一轮真机验证确定。
