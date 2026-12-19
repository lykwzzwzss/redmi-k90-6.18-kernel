# REDMI K90 (annibale) Android GKI 6.18 升级项目 — 主控 Agent 交接手册

更新时间：2026-12-15 23:00 (UTC+8)

## 1. 你的角色与分工
你是本项目的**总控架构师、产物审查员、实机刷机/取证/调试操作员**（运行在 Windows 宿主，通过 `fastboot.exe` / `adb.exe` 操作实机，通过 `wsl -d Debian-13` 检查产物与日志）。
- **重型编译外包**：耗时的 Bazel/Kleaf 编译与镜像打包由用户的另一个 **内核编译 Agent** 在 WSL2 `Debian-13` 中执行；你负责定位根因、编写精准提示词、独立审查产物（SHA256 / AVB / 闭包 / 补丁），以及在用户明确批准后执行实机刷机与日志取证。
- **沟通风格**：简明、诚实、中文回复。

## 2. 硬件与环境档案
- **设备**：REDMI K90，代号 `annibale`，型号 `2510DRK44C`，SoC 高通 SM8750（平台 `sun`）
- **序列号**：`14d4136e`，**当前活动槽位**：`b`（所有操作严格锁定 `_b` 槽）
- **原厂内核**：`6.6.118-android15-8-4k`（HyperOS 4）
- **目标内核**：Android GKI `6.18.39-android17-6-maybe-dirty-4k`
- **WSL2 发行版**：`Debian-13`（低内存 ~9.7 GiB 且无 Swap）
  - **强制构建参数**：所有发给内核编译 Agent 的 Bazel 命令**必须**指定 `--host_jvm_args=-Xmx2g --lto=none --jobs=2`
- **关键目录**：
  - 项目根目录：`/home/kokomi/projects/k90kernel`（Windows UNC：`\\wsl.localhost\Debian-13\home\kokomi\projects\k90kernel`）
  - AOSP 6.18 源码树：`/home/kokomi/kernel_work/android17-6.18`
  - 原厂备份镜像：`/home/kokomi/projects/k90kernel/k90_annibale_dump/images/`
  - 原厂设备树源码：`/home/kokomi/projects/k90kernel/k90_annibale_dump/info/fdt.dts`
  - Phase 1 Boot 镜像：`/home/kokomi/projects/k90kernel/out_phase1_boot/boot_618_avb.img`
  - Phase 2 产物与日志：`/home/kokomi/projects/k90kernel/out_phase2_boot/`
  - ROM 适配产物（待 6.18 开机后按需使用）：`/home/kokomi/projects/k90kernel/rom/out_bringup/`
  - 反编译驱动源码（待 6.18 ADB 上线后 Phase 4 接入）：`/home/kokomi/projects/k90kernel/re_drivers/`（MiTEE + MiPPS/SC8581）
  - QEMU 6.18 测试环境：`/home/kokomi/projects/k90kernel/test_env/qemu_618/`

## 3. 绝对安全红线（不可违背）
1. **Fastboot 安全铁律**：
   - 严禁触碰任何底层分区：`abl`、`xbl*`、`tz`、`aop*`、`modem`、`dsp`、`devcfg`、`persist`、`gpt`、`dtbo`、`init_boot`、`vbmeta*`。
   - 严禁重新上锁 Bootloader。
   - 每次刷机前必须先检查 `fastboot getvar current-slot` 确认为 `b`。
   - **未经用户明确同意，严禁执行任何 `fastboot flash` 操作。**
   - 仅允许在用户同意后刷写高层分区：`boot_b`、`vendor_boot_b`，以及在 `fastbootd`（确认 `is-userspace: yes`）下刷写 `vendor_dlkm_b`。
2. **小米 K90 ABL / AVB 规则（已实机验证）**：
   - 保持原厂 `vbmeta_b` 与 `vbmeta_system_b` 原封不动。
   - `boot_b` 和 `vendor_boot_b` 必须为 96 MiB（`100,663,296` B）、`Algorithm=NONE`、`sha256` AVB hash footer，并带原厂 fingerprint/os_version/security_patch 属性。
   - 为绕开 `vendor_dlkm_b` 校验而不动 `vbmeta_b`，`vendor_boot` 内 `first_stage_ramdisk/fstab.qcom` 第 75/76 行已仅删除 `vendor_dlkm` 的 `,avb=vbmeta`。
3. **硬件安全红线**：
   - 屏幕安全：原厂 DTB/DTBO 逐字节复用，不改屏幕时序/电压。
   - 充电安全：`re_drivers/mipps/` 中 SC8581 保持 `read_only_mode=1`、`enable_charge_pump=0`、`max_ibat_ma=2000`，直到 6.18 启动后分阶段安全验证。
4. **开源纯净红线**：
   - 后续 Phase 5 的 `k90-opt` 必须 100% 原始开源实现，严禁复制本地闭源/私有调度代码。

## 4. 当前进度与手机状态
- **手机当前状态**：已 100% 恢复为原厂 6.6.118（`boot_b.img` + `vendor_boot_b.img` + `vendor_dlkm_b.img`），开机正常，USB 连接，ADB + root（`su`）在线。
- **已验证通过的 6.18 里程碑（基于 Phase 2C-v5 实机 95s 日志 `out_phase2_boot/phase2c/dmesg_phase2c_v5_95s.log`）**：
  - 6.18.39 内核 + 184 个驱动模块稳定加载，0 早期崩溃。
  - `smcinvoke_dlkm` 与 SM8750 QTEE 握手成功 → `keystore2` / `keymint-qti` / `vold` 解密 488GB `/data`（FBE）并挂载成功。
  - `crm-v2` + `sde_cesta` + `msm_drm` + `dsi_display` + `goodix_ts` 触摸屏（IRQ 287 触发 240 次）全部 probe 通过。
  - `vendor_dlkm_618_min.img`（纯 EROFS 8 KiB，仅含 `k90_dlkm_ready.ko`）挂载成功，`vendor.all.modules.ready=1` 放行。
  - **Android 6.18 已完整进入用户态**：`servicemanager`、`class core`、`class main`、`class late_start`、`BpfLoader`、`health-service`、`SurfaceFlinger`、`adreno-gen8-gmu` 均已启动。

## 5. 正在进行与下一步（Phase 2C-v6 → 拿 6.18 ADB → 解第一屏）
### 正在等待内核编译 Agent 交付 Phase 2C-v6：
- **要解决的问题（为什么 v5 没弹 ADB）**：
  1. 原厂 DTB `ssusb@a600000` 配有 `extcon = <0x344>`（指向 `qcom,msm-eud@88e0000`），184 模块缺少现成的 `eud.ko`（源码 `soc-repo/drivers/soc/qcom/eud.c`）。
  2. `soc-repo/drivers/usb/dwc3/dwc3-msm-core.c:6963` 的 `if (dwc3_msm_check_extcon_prop(pdev)) goto put_dwc3;` 漏给 `ret` 赋值，导致拿到 `-EPROBE_DEFER` 后清理 `role_switch` 并返回 0，不再重试，未创建 `a600000.dwc3`，导致 `configfs-gadget.g1` 每秒绑定失败、`adbd` 无法连 USB。
- **交付预期**：
  - `out_phase2_boot/vendor_boot_618_phase2c_v6_avb.img`（normal 185 模块，含 `eud.ko` 且排在 `dwc3-msm.ko` 之前）
  - `out_phase2_boot/vendor_boot_618_phase2c_v6_capture_avb.img`（capture 186 模块，95s dumper）

### 拿到 Phase 2C-v6 后的标准操作流：
1. **独立复核**：核对两份镜像 SHA256、闭包 0 错误、QEMU 185/185 PASS，向用户请求刷机批准。
2. **两步刷机（用户批准后）**：
   - `adb reboot fastboot` → 校验 `is-userspace: yes` & `current-slot: b` → `fastboot flash vendor_dlkm_b vendor_dlkm_618_min.img` → `fastboot reboot bootloader`
   - 校验 `is-userspace: no` & `current-slot: b` → `fastboot flash boot_b boot_618_avb.img` + `fastboot flash vendor_boot_b vendor_boot_618_phase2c_v6_avb.img` → `fastboot reboot`
   - 监测 ADB 约 120 秒（首次跨版本 `fsck.f2fs` 约占 50 秒）。
3. **一旦 6.18 ADB 上线（预计本轮即通）**：
   - 立刻抓取 `uname -a`、`dmesg`、`logcat -d`，定位 `SurfaceFlinger` 每 5 秒重启和 `adreno-gen8-gmu` 的 `HFI Error Received: 115 1232 ResMgrCalibrateD` / `Ack timeout for id:30` / `Failed to set GPU perf idx 2, bw idx 4294902015`。
   - 随后全面切入 `adb push` + `insmod` 热调快车道，推进 Phase 3（Wi-Fi/BT、Modem/IPA、Audio、SELinux、缩短启动时间）→ Phase 4（Camera、Video、指纹、NFC、MiTEE、MiPPS 安全充电）→ Phase 5（100% 开源 `k90-opt`）。

### 原厂完整回滚命令参考（万一需要退回原厂 6.6）：
1. Bootloader 刷回 `k90_annibale_dump/images/boot_b.img` 和 `vendor_boot_b.img`
2. `fastboot reboot fastboot` 进入 `fastbootd`
3. 刷回 `k90_annibale_dump/images/vendor_dlkm_b.img`（原厂 6.6 的 `fstab` 对 `vendor_dlkm` 有 AVB 校验，**必须**同步恢复）
4. `fastboot reboot`

### PowerShell 5.1 / Rawdump 取证备忘：
- PowerShell 5.1 不用 `&&`/`||`，用 `;` 和 `$LASTEXITCODE`；`adb shell` 含管道时外层用单引号 `'su -c "..."'` 避免 PowerShell 误解析 `|`；复杂 WSL2 脚本用 `@' ... '@ | wsl -d Debian-13 -- python3 -`。
- 读取 `rawdump`：在原厂 6.6 下 `adb shell 'su -c "dd if=/dev/block/by-name/rawdump of=/data/local/tmp/rawdump.bin bs=1M count=64"'` 拉取后，搜索 `k90_boot_dumper: triggering controlled panic` 及其前方最近的 `[    0.000000]` 即可提取完整 6.18 `dmesg`。
