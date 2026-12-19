# REDMI K90 (`annibale` / SM8750) GKI 6.18 移植项目接手文档

> 更新时间：2026-12-16 16:35 (+08:00)  
> 适用对象：接手本项目的总控 / 架构审查 / 实机刷机调试 Agent

---

## 1. 项目全景与设备信息

- **目标设备**：REDMI K90（代号 `annibale`，型号 `2510DRK44C`，SoC Qualcomm SM8750 / `sun`，序列号 `14d4136e`，**活动槽位 `_b`**）
- **原厂系统**：HyperOS `OS4.0.7.0.XPKCNXM`（Android 17），原厂内核 `6.6.118-android15-8-4k`
- **目标内核**：Android GKI `6.18.39-android17-6-maybe-dirty-4k`（已验证真实 `.config` 中 `SCHED_CLASS_EXT`、`BPF_SYSCALL`、`BPF_JIT`、`DEBUG_INFO_BTF`、`BPF_EVENTS`、`PERF_EVENTS`、`FTRACE`、`CGROUP_FREEZER`、`LRU_GEN`、`PSI`、`UCLAMP_TASK` 均为 `=y`）
- **宿主机环境**：
  - Windows + PowerShell 5.1（**严禁使用 `&&`/`||`**，仅用 `;` 和 `$LASTEXITCODE`）
  - WSL2 发行版：`Debian-13`（约 9.7 GiB 内存、**无 Swap**）
  - **分工模式**：本总控负责架构决策、日志/证据审查、独立校验产物、实机 `adb`/`fastboot` 刷机与回滚、向外部构建 Agent 下发精准提示词；外部构建 Agent 在 WSL2 离线编译内核模块与 `k90-opt`。
- **手机当前状态**：已干净刷回 100% 原厂 6.6.118（`boot_b` + `vendor_boot_b` + `vendor_dlkm_b`），正常开机在 HyperOS 4 桌面。

---

## 2. 必须严格遵守的操作铁律

### 2.1 Fastboot 与硬件安全铁律
1. **绝对禁止触碰底层分区**：严禁刷写或擦除 `abl`、`xbl*`、`tz`、`aop*`、`modem`、`dsp`、`devcfg`、`persist`、`gpt`、`dtbo`、`init_boot`、`vbmeta*`。
2. **严禁回锁 Bootloader**；**严禁未经用户明确批准执行刷机**。
3. **仅操作 `_b` 高层分区**：每次刷机前必须先检查 `fastboot -s 14d4136e getvar current-slot` 确认为 `b`。
4. **刷入 6.18 顺序**（当前在原厂系统时）：
   - `adb reboot fastboot` 进入 `fastbootd`（确认 `is-userspace: yes`）→ 刷 `vendor_dlkm_b`；
   - `fastboot reboot bootloader`（确认 `is-userspace: no`）→ 刷 `boot_b` 和 `vendor_boot_b` → `fastboot reboot`。
5. **从 6.18 刷回原厂的正确顺序（血泪教训）**：
   - 6.18 内核下直接 `fastboot reboot fastboot` 进不了 `fastbootd`！
   - **必须**先在 `bootloader` 下刷回原厂 `boot_b.img` 和 `vendor_boot_b.img`，再 `fastboot reboot fastboot`（用原厂 6.6 内核进 `fastbootd`）刷回原厂 `vendor_dlkm_b.img`，最后 `fastboot reboot`。
6. **PowerShell ADB 环境变量铁律**：
   - 宿主机系统变量把 ADB 指向了死的 `tcp:127.0.0.1:5038`，**每次调用 `adb` 必须先执行**：
     ```powershell
     $env:ADB_SERVER_SOCKET = ''; $env:ANDROID_ADB_SERVER_PORT = ''
     ```
   - 每次工具命令退出会清理子进程 `adb.exe`，建议先 `adb start-server; Start-Sleep -Seconds 1` 再执行 `adb -s 14d4136e ...`。
   - PowerShell 重定向 `>` 默认输出 UTF-16 LE，保存日志请用 `| Out-File -Encoding utf8`。
7. **K90 崩溃日志位置**：
   - 内核 panic 现场存储在 `/dev/block/by-name/rawdump`（不是 `/sys/fs/pstore/`）。
   - 回原厂后通过 `su` 拉取前 64 MiB：
     `adb -s 14d4136e shell "su -c 'dd if=/dev/block/by-name/rawdump of=/data/local/tmp/rawdump_vXX.bin bs=1M count=64 && chmod 644 /data/local/tmp/rawdump_vXX.bin'"` 再 `adb pull` 并删除临时文件。

### 2.2 WSL2 低内存构建红线（发给构建 Agent 的提示词必带）
所有 Bazel/Kleaf 构建**必须**携带：
```text
--host_jvm_args=-Xmx2g --lto=none --jobs=2 --//build/kernel/kleaf:allow_ddk_unsafe_headers --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group
```
且外部构建 Agent 必须全程离线（禁止连设备/运行 `adb`/`fastboot`/刷机），禁止覆盖历史镜像。

---

## 3. 当前实机进度（Phase 2C 已打通至第二屏开机动画 + `system_server`！）

### 已 100% 实机跑通的链路
- **6.18 内核启动、UFS、加密、`odsign`、`gatekeeperd`、QTEE (`smcinvoke`)**：✅
- **两阶段模块加载**：`vendor_boot`（187 模块）+ 纯 EROFS `vendor_dlkm_618_v7.img`（`k90_dlkm_ready.ko`、`qcom_q6v5_pas.ko`、`goodix_core.ko`），ADSP/CDSP/SOCCP 固件与触摸屏 (`xiaomi_touch`) 加载成功：✅
- **USB + 6.18 ADB**：✅（v12 实机稳定在线，已抓取 3.1 MB `v12_live_msc.log`；注：原厂 user build 强行保持 SELinux `Enforcing`）
- **Adreno 830 GPU（v8→v12 彻底解决）**：✅（`v12_live_msc.log` 实证 `PFP: 0x01500081, ME: 0x01500022`、`Adreno (TM) 830`、`OpenGL ES 3.2`、`SkiaGLRenderEngine` 全部初始化成功！**严禁再改动 `msm_kgsl.ko`**）
- **`msm_drm` + `DRMMaster`（v13 修复）**：✅（补上 6.18 要求的 `.fop_flags = FOP_UNSIGNED_OFFSET`，`composer-service` 成功打开 `/dev/dri/card0`）
- **首帧 SMMU 映射 + DMA-BUF vmid（v14 修复）**：✅
  - 根因 A：用 `msm_smmu_bind()` 置位 `priv->has_smmu` 替换 4 处误判父设备的 `device_iommu_mapped(dev->dev)`，`msm_smmu_fault_handler` (`iova=0xe9128000..0xe91b8000`) 100% 消失；
  - 根因 B：补齐 `CONFIG_QCOM_MEM_BUF_DEV` 与 `mem_buf_dev` 依赖，`get vmid list failure, ret:-22` 100% 消失；
  - **v14 实机现象**：背光（`858`/`919`）、ESD IRQ、Dimming 全部开启，**历史性首次进入第二屏 HyperOS 开机动画**，且 **`system_server` (pid 1053)、`rild`、`xiaomi_touch`、`mediacodeclist` 全部拉起！**

### 当前唯一待解决的开机卡点（Phase 2C-v15 进行中）
- **实机现象**：v14 进入第二屏开机动画后卡住一小会儿自动重启。
- **现场证据**（`/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v14/rawdump_v14.bin` 及 `rawdump_v14_strings.txt` 第 32493~32711 行）：
  - `[drm:_sde_encoder_phys_cmd_handle_wr_ptr_timeout:2208] [sde error]enc33 intf1 wr_ptr_irq wait failed, switch_te:0`
  - `[drm:_sde_encoder_phys_cmd_handle_framedone_timeout:934] [sde error]enc33 intf1 pp:0 kickoff timed out ctl 0 koff_cnt 1`
  - `xin halt:0xffffffff, pnd err:0x0, src err:0x0`（零 SMMU/总线错误）→ `Kernel panic - not syncing: _sde_encoder_phys_cmd_handle_framedone_timeout`
- **当前动作**：已向外部 Kernel Build Agent 下发 **Phase 2C-v15** 调查与修复提示词，正在从 `rawdump_v14.bin` 的 `sde_dbg_dump` 寄存器快照和原厂 6.6 `msm_drm.ko` 差分中定位 `wr_ptr_irq` / TE 超时根因。
- **接手后的第一步**：
  1. 等待用户贴回 Agent 的 **Phase 2C-v15** 报告；
  2. 独立核对 `vendor_boot_618_phase2c_v15_avb.img` 的 SHA256、大小（100,663,296 B）、`phase2c_v15_delta_from_v14.patch`、`final_verification_phase2c_v15.txt`（确认 `msm_kgsl.ko` 未变、保留 v13 fops 和 v14 SMMU/mem_buf 修复、闭包 0 错、AVB PASS、QEMU 187 PASS）；
  3. 获用户明确批准后刷入 `v15`（`vendor_dlkm_618_v7.img` + `boot_618_avb.img` + `vendor_boot_618_phase2c_v15_avb.img`），监控开机动画、ADB 与 `sys.boot_completed=1`！

---

## 4. 关键目录、镜像与校验哈希速查

| 类别 | WSL 路径 | 关键信息 / SHA256 |
|---|---|---|
| 内核构建树 | `/home/kokomi/kernel_work/android17-6.18` | GKI 6.18 + 高通 display/kgsl/soc-repo |
| 项目交付根目录 | `/home/kokomi/projects/k90kernel` | 报告、补丁、日志、脚本 |
| 原厂 `_b` 全套备份 | `/home/kokomi/projects/k90kernel/k90_annibale_dump/images/` | `boot_b.img`, `vendor_boot_b.img`, `vendor_dlkm_b.img` 等 |
| 原厂反编译 DTB | `/home/kokomi/projects/k90kernel/k90_annibale_dump/info/fdt.dts` | 6.18 逐字节复用原厂 DTB |
| 6.18 `boot` 镜像 | `/home/kokomi/projects/k90kernel/out_phase1_boot/boot_618_avb.img` | 96 MiB, `72e8a841b62fa3cd89be729ce772c1876e4a419c4be0137b82a801e6bcd062de` |
| 6.18 `vendor_dlkm` | `/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_dlkm_618_v7.img` | 270,336 B, `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` |
| 最新 `vendor_boot` (v14) | `/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v14_avb.img` | 96 MiB, `2ec5fa369ae682c09b11e7beb343218e72ba81eea98b5cd590c3061530f5b279` |
| v14 崩溃现场 | `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v14/rawdump_v14.bin` | 64 MiB（已提取 `rawdump_v14_strings.txt`） |
| v12 实机 logcat | `/home/kokomi/projects/k90kernel/v12_live_msc.log` | 3.1 MB，含 GPU 跑通与各 HAL 状态 |
| `k90-opt` 开源优化系统 | `/home/kokomi/projects/k90kernel/k90-opt/` | `k90-opt-ksu-v0.3.0.zip` (`7135fa7b...`), 42 tests PASS, 6 个校准脚本 |
| 开源重实现驱动 | `/home/kokomi/projects/k90kernel/re_drivers/` | `mitee/src/` (ABI PASS), `mipps/src/` (SC8581, 安全默认 `read_only_mode=1`) |
| ROM 精简与官改方案 | `/home/kokomi/projects/k90kernel/rom/` | `k90_debloat_list.txt`, `K90_ROM_MOD_PLAN.md` |

---

## 5. 进桌面后的完整路线图（Phase 3 → Phase 6）

1. **进桌面收尾（Phase 2C 完结）**：
   - 验证锁屏解锁（若依赖小米 TEE，接入 `re_drivers/mitee`）；顺手修复 `drm_bridge_attach` 的 `refcount_t: addition on 0` 警告；
   - 给 6.18 配上 KernelSU（修补 `boot_618` 或 `init_boot`）开启 `su` 与 `insmod` 热调试，大幅加速后续阶段。
2. **Phase 3（日用核心外设）**：
   - Wi-Fi / 蓝牙（`cnss2`、`qca_cld3_kiwi_v2`、`btpower`）、蜂窝数据（`dataipa`、`datarmnet`）、音频（`audio-kernel` + 功放）、充电（原厂链路或 `re_drivers/mipps` 五阶段安全限流实测）。
3. **Phase 4（进阶外设）**：
   - 相机（`annibale-w-oss`）、视频硬解（`msm_video`）、屏下指纹（`mi_fp`）、NFC / 线性马达 / 红外。
4. **Phase 5（`k90-opt` 实机标定与上线）**：
   - 先修一个已知细节：HyperOS 原生 Cached App Freezer 已冻结约 16 个 cgroup，`k90-optd` 启停时必须只解冻自己冻结的 PID；
   - 跑 `scripts/calibration/run_all_calib.sh`（SM8750 2+6 CPU、Adreno 830 14 档 GPU、温控 PID、帧率 A/B、MGLRU/Freezer），生成 `sm8750_k90.toml`，开启 `scx_sm8750.bpf.o` + `binder_monitor.bpf.o`，冻结 `com.xiaomi.joyose`。
5. **Phase 6（ROM 官改与第三方 ROM 规划）**：
   - 按 `rom/k90_debloat_list.txt` 与 `rom/K90_ROM_MOD_PLAN.md` 做自动化 OTA 适配脚本（`4.0.7.0 → 4.0.8.0+`），**原则：只做已有功能修改和无用精简，不吸收花哨新功能，绝不移除电池满充电压保护或设 105°C 暴力温度墙**；
   - 后续如单做第三方类原生 ROM，已确定以 **标准 LineageOS 设备树 (`device/xiaomi/annibale`)** 为底座，可无缝衍生 crDroid / Evolution X。

---

## 6. 给下一个 Agent 的开场接手指令（可直接复制）

> 你现在接手我的 REDMI K90 (`annibale`, SM8750, `_b` 槽位) 升级 Android GKI 6.18 内核与 `k90-opt` 项目。请先完整阅读接手文档 `/home/kokomi/projects/k90kernel/K90_618_HANDOFF.md`（Windows 路径也可直接读），严格遵守其中的 Fastboot 安全铁律、6.18 回滚原厂顺序、PowerShell ADB 环境变量清理和低内存 WSL2 构建红线。当前我们刚在 v14 历史性首次点亮第二屏开机动画并拉起 `system_server`，外部构建 Agent 正在查 `rawdump_v14.bin` 中的 `wr_ptr_irq` 超时并制作 v15。读完文档后简短确认你已了解当前状态和铁律，等我把 v15 报告贴给你审查。
