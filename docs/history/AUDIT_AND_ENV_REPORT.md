# K90 内核模块审计与 AOSP 6.18 编译环境报告

- 生成时间：2026-12-15（UTC）
- 工作目录：`/home/kokomi/projects/k90kernel`
- 设备数据：`k90_annibale_dump/`（离线、只读；未修改手机）
- 系统：WSL2 Debian 13；CPU 12 核；内存 9.7 GiB；Swap 3 GiB（未额外依赖/使用 Swap）

## 0. 结论摘要

1. **模块审计已完成**：914 个 `.ko` 文件归并为 **630 个唯一模块名**；运行态加载 **606 个**（含 1 个 KernelSU root 注入模块）；**24 个从未加载**，全部归入 B 类可删。
2. **606 个运行态模块四分类**：A 开源/可平替 **493**、B 可删/裁剪 **49**、C 空桩 **7**、D 需反编译 **57**。若排除 KernelSU（原厂 605 运行态模块口径）：A 493 / B 48 / C 7 / D 57。全部 630 个唯一模块口径为 A 493 / B 73 / C 7 / D 57。
3. **6.18 GKI Smoke Test 通过**：使用 `--host_jvm_args=-Xmx2g --lto=none --jobs=2` 构建成功，耗时 **870 秒（约 14.5 分钟）**，1386 个 Bazel action 全部完成；未触发 OOM，**不需要**关闭 DEBUG_INFO/DWARF。
4. **GKI 产物**：`~/kernel_work/dist_android17_618/` 下有 `Image`（42 MiB）、`Image.gz/lz4/lzma/zst`、`boot.img` 和 **111 个 GKI 模块 `.ko`**；内核 release 为 `6.18.39-android17-6-maybe-dirty-4k`。
5. **原厂镜像解包/重打包验证完成**：boot/init_boot/vendor_boot/dtbo 的 payload 重打包后与原厂**逐字节一致**（AVB 之外）；vendor_dlkm 的 EROFS 可完整解包并重建，395 个文件内容哈希一致。详见 `audit/stock_image_layout.txt`。
6. **Phase 1 准备度（2026-12-15 更新）**：审计、工具链、GKI Image、模块分类、镜像布局与基础桩已就绪。**99 个 `sun_perf` first-stage A 目标已全部编译成功（99/99）**；first-stage 5 个 C 类桩与 `plat_common` 过渡桩、`boottime` 也已编译成功。first-stage 150 个模块构成为 A 120 + B 24 + C 5 + D 1，其中 A 类仍有 **21 个不在 `sun_perf` 目标集合中**（14 个 tuna/kera/niobe SoC 变体、2 个 GKI 模块、5 个 6.18 无目标/待评估项），已逐项记录，未静默丢弃。**当前尚未打包最终 boot/vendor_boot/vbmeta，也没有刷机或上机验证**；需用户决策的闭源取舍见第 7 节。

## 1. 审计口径与方法

### 1.1 914 / 630 / 606 的关系

| 口径 | 数量 | 说明 |
|---|---|---:|---|
| `.ko` 文件数 | 914 | dump 中所有分区/路径下的 `.ko` 文件，含重复副本 |
| 唯一模块名 | 630 | 按模块名归并；914 - 630 = 284 个重复副本（主要来自 vendor_boot/vendor_dlkm/system_dlkm 等多个分区） |
| 运行态加载 | 606 | `/proc/modules` 与 `lsmod` 中的模块（含 `kernelsu`） |
| 运行态（原厂口径） | 605 | 排除仅在 root 状态存在的 `kernelsu` |
| 从未加载 | 24 | 均归入 B 类；其中 6 个在 second-stage 加载清单中但未加载，其余为测试/工具类 |

### 1.2 依赖与符号

- 依赖图已按 **`/proc/modules` 第 4 列为 used-by（被谁使用）** 修正方向；再与 `modules.dep`/modinfo 合并，避免把“被使用”误当“依赖”。
- 导出/未定义符号来自各 `.ko` 的符号表（`audit/data/symbols.json`），同时保留模块大小、vermagic、license、author、description。
- 源码匹配：小米开源树 `kernel/` 中匹配到 **421** 个模块；A 类中 MiCode 来源 322 个、CLO/CAF 85 个、第三方/主线 8 个、AOSP GKI（且 MiCode 同源）78 个。
- 分类优先级（已写入 `audit/build_classification.py`）：B（可删）优先于源码可用性（测试模块即归 B）→ C（闭源且适合写桩）→ D（闭源、不可删、需反编译/重实现）→ 其余有源码/可平替的归 A。
- dmesg 线索按**精确模块名**匹配（避免 `mca` 泛匹配虚高）；MCA 子系统另有聚合统计，见 `4_need_decompile.md` 第 4.3 节。

### 1.3 阶段分布

| 阶段 | 总数 | A | B | C | D | 运行态已加载 |
|---|---:|---:|---:|---:|---:|---:|
| first-stage（vendor_boot/modules.load） | 150 | 120 | 24 | 5 | 1 | 150 |
| second-stage（vendor_dlkm/system_dlkm 加载清单） | 461 | 373 | 30 | 2 | 56 | 455 |
| 未列入加载清单 / init_boot | 19 | 0 | 19 | 0 | 0 | 1（kernelsu） |
| **合计** | **630** | **493** | **73** | **7** | **57** | **606** |

说明：second-stage 共 461 个，其中 6 个未加载（`dump_binder`、`icnss2`、`ipclite_test`、`llcc_perfmon`、`ptp_kvm`、`ufs_ffu`）；另有 18 个测试模块不在任何加载清单中；`kernelsu` 位于 init_boot 且只在 root 状态加载。first-stage 的 150 个全部加载。

## 2. 四分类结果与 D 类名单

| 分类 | 全部唯一模块（630） | 运行态（606，含 KernelSU） | first-stage | second-stage |
|---|---:|---:|---:|---:|
| A 开源/可平替 | 493 | 493 | 120 | 373 |
| B 可删/裁剪 | 73 | 49 | 24 | 30 |
| C 只需空桩 | 7 | 7 | 5 | 2 |
| D 需反编译 | 57 | 57 | 1 | 56 |
| **合计** | **630** | **606** | **150** | **461** |

- A 类清单、来源/源码路径与 P0–P3 优先级：[1_opensource_or_replaceable.md](audit/1_opensource_or_replaceable.md)
- B 类分组、依赖影响与需剥离符号：[2_safe_to_drop.md](audit/2_safe_to_drop.md)
- C 类导出符号、依赖者与桩模板：[3_stub_only.md](audit/3_stub_only.md)
- D 类画像、风险分级、dmesg 与降级方案：[4_need_decompile.md](audit/4_need_decompile.md)
- D 类归档（57 个 `.ko` + 索引）：[to_decompile/README.md](audit/to_decompile/README.md)

### 2.1 D 类 57 个模块（真正落入 `audit/to_decompile/`）

**🔴 RED（52 个）**：`charger_partition`、`hl7603`、`mca_adsp_glink`、`mca_basic_wireless`、`mca_bmd`、`mca_buckchg_jeita`、`mca_business_battery_comp`、`mca_business_charger_comp`、`mca_business_misc_comp`、`mca_charge_interface`、`mca_charge_mievent`、`mca_charger_thermal`、`mca_common`、`mca_connector_antiburn`、`mca_event`、`mca_ibat_ocp_monitor`、`mca_lpd_detect`、`mca_parse_dts`、`mca_path_control`、`mca_pd_auth`、`mca_platform_base`、`mca_platform_bc12_class`、`mca_platform_buckchg_class`、`mca_platform_cp_class`、`mca_platform_fg_ic_ops`、`mca_platform_loadsw_class`、`mca_platform_wireless_class`、`mca_protocol_class`、`mca_protocol_pd_class`、`mca_protocol_qc_class`、`mca_pwm_fan`、`mca_qcom_panel`、`mca_qcom_smem`、`mca_qcom_subpmic_proxy`、`mca_qcom_sysfs`、`mca_quick_wireless`、`mca_smart_charge`、`mca_soc_limit`、`mca_strategy_buckchg`、`mca_strategy_class`、`mca_strategy_fg_class`、`mca_strategy_fg_comp`、`mca_strategy_quickchg`、`mca_sysfs`、`mca_vbat_ovp_monitor`、`mca_wireless_revchg`、`mca_workqueue`、`mitee_dlkm`、`nuvolta_1652`、`qcom_adsp_pd_protocol`、`sc8581_sy6541`、`sc96281_comp`。

**🟡 YELLOW（3 个）**：`goodix_core`、`plat_common`、`xiaomi_touch`。

**🟢 GREEN（2 个）**：`mi_cam`、`radio_i2c_rtc6226_qca`。

补充说明：
- `mca_hwid`、`mca_log` 已归 C 类空桩（不属于 D）；`mca_ut_test` 归 B 类测试可删。
- `plat_common` 是 57 个 D 类中唯一的 first-stage 模块，也是 first-stage 最小启动必须先处理的一个（当前已按用户决策编写默认返回值过渡桩，见第 6 节）。
- 音频功放经 DTB + dmesg 确认为 TFA98xx；`fs19xx_dlkm`、`sia91xx_dlkm`、`sia91xx_tuning_dlkm` 已从 D 类改归 B 类（冗余音频功放，硬件未使用），因此 D 类由 60 降为 57。
- `binder_gki` 归 A 类（可用 AOSP binder 替换），但它依赖 B 类 `millet_core`；删除 `millet_core` 时需同时去除 `millet_binder_switch`/`millet_debug` 调用。
- 17 个 B 类模块也出现在 AOSP GKI dist（例如测试类模块）；如果直接使用 GKI dist，需要在加载清单中排除这些模块，避免“GKI 又带回来”。C/D 类与 GKI dist 无重名。
- `kernelsu` 归 B 类（“可选/未加载/非原厂”组），仅 root 状态存在；原厂 6.18 移植不包含它。

## 3. 审计交付物

| 交付物 | 路径 | 说明 |
|---|---|---|
| A 类报告 | [1_opensource_or_replaceable.md](audit/1_opensource_or_replaceable.md) | 493 个模块，来源、源码路径、P0–P3 优先级、参考链接 |
| B 类报告 | [2_safe_to_drop.md](audit/2_safe_to_drop.md) | 73 个模块，分组理由；6 个模块与保留模块的 32 组依赖/符号剥离表 |
| C 类报告 | [3_stub_only.md](audit/3_stub_only.md) | 7 个模块的完整导出符号、依赖者、调用符号与桩模板 |
| D 类报告 | [4_need_decompile.md](audit/4_need_decompile.md) | 57 个模块的画像、风险分级、dmesg 线索、功能降级方案 |
| 反编译归档 | [to_decompile/README.md](audit/to_decompile/README.md) | 57 个 `.ko`（保留原名）、[profiles.tsv](audit/to_decompile/profiles.tsv)、[SHA256SUMS](audit/to_decompile/SHA256SUMS) |
| 镜像布局 | [stock_image_layout.txt](audit/stock_image_layout.txt) | boot/init_boot/vendor_boot/dtbo/vendor_dlkm 的参数与重打包验证 |
| 分类数据 | [classification.tsv](audit/data/classification.tsv) | 630 行 × 类别/阶段/优先级/风险/来源/符号数等 |
| 依赖/符号/影响 | [module_graph.json](audit/data/module_graph.json)、[symbols.json](audit/data/symbols.json)、[drop_impact.tsv](audit/data/drop_impact.tsv)、[stub_impact.tsv](audit/data/stub_impact.tsv) | 可程序化复查 |
| 源码路径 | [source_paths.tsv](audit/data/source_paths.tsv) | MiCode 421 个匹配模块的 Makefile/源文件路径 |
| 生成脚本 | `audit/build_classification.py`、`audit/gen_audit_docs.py`、`audit/scan_sources.py`、`audit/analyze_modules.py` | 可重跑 |

## 4. AOSP 6.18 编译环境与 Smoke Test

- 源码树：`/home/kokomi/kernel_work/android17-6.18`（`repo sync` 成功；同步后约 34 GiB，构建后约 42 GiB）。
- 分支/提交：`common-android17-6.18`；`common` HEAD `0021d4ae8a30ec37cb8c6387556274a82767ee9f`；manifest 分支 `common-android17-6.18`。
- 构建命令（严格按用户低内存参数）：

```bash
cd ~/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 //common:kernel_aarch64_dist
```

- 结果：**成功**（BUILD_DONE rc=0）。Bazel 报告 1386 actions 全部完成；耗时 **870 秒**（Bazel Elapsed time 866.719s，Critical Path 765.28s）。
- 内存：采样 29 个点，最低可用内存 **5334 MiB**，构建进程最高 top RSS **1188 MiB**（java）；`dmesg` 中未发现 OOM/kill 记录；未触发“链接内存不足”，因此**没有关闭 DEBUG_INFO/DWARF**，构建参数保持原样。
- 关于 Swap：未额外添加/配置 swap，构建未依赖 swap 调优；目标机器原有 3 GiB swap（本报告不声称其绝对零使用，只记录构建期间无 OOM、内存余量充足）。
- kernel release：`6.18.39-android17-6-maybe-dirty-4k`（来自 `gki-info.txt`）。
- 产物与分发：
  - `bazel-bin/common/kernel_aarch64/Image`（直接构建产物）
  - `bazel-bin/common/kernel_aarch64_gki_artifacts/boot.img` 等 GKI boot 产物
  - **dist 目录**：`/home/kokomi/kernel_work/dist_android17_618/`（需运行安装器生成；见下）

```bash
# kernel_aarch64_dist 是 Kleaf 的安装器，bazel build 只构建它，不会自动铺开 dist 目录
tools/bazel --host_jvm_args=-Xmx2g run --lto=none --jobs=2 //common:kernel_aarch64_dist -- \
  --destdir=$HOME/kernel_work/dist_android17_618 --wipe_destdir
```

  - dist 内容：`Image`（42 MiB）、`Image.gz`（18 MiB）、`Image.lz4/lzma/zst`、`boot.img`（42 MiB）、`gki-info.txt`、**111 个 GKI `.ko`**；目录总计 805 MiB。
  - GKI 模块清单：[aosp_gki_modules.txt](audit/data/aosp_gki_modules.txt)（111 个；其中 78 个同时是 A 类模块）。
- 日志：[构建日志](/home/kokomi/kernel_work/build_android17_618.log)、[内存采样日志](/home/kokomi/kernel_work/build_mem.log)、[dist 日志](/home/kokomi/kernel_work/dist_android17_618.log)。
- 说明：A 类只表示“源码可获得/可平替”，**并不表示这些 vendor 模块已经在 6.18 下编译通过**；本次 Smoke Test 验证的是 AOSP common/GKI 自身可构建。MiCode/CLO/第三方 vendor 模块仍需在 Phase 1 另外集成编译。

## 5. 原厂镜像解包/重打包验证

详细参数、命令与哈希见 [stock_image_layout.txt](audit/stock_image_layout.txt)。摘要：

| 镜像 | 原文件大小 | payload/内容 | 验证结果 |
|---|---:|---|---|
| boot_b.img | 96 MiB | kernel 36,801,024 B；header v4 | 重打包 payload 36,806,656 B，与原厂前缀逐字节一致；差异为 AVB/分区填充 |
| init_boot_b.img | 8 MiB | ramdisk 3,062,825 B（LZ4） | 重打包 payload 3,067,904 B，前缀逐字节一致 |
| vendor_boot_b.img | 96 MiB | ramdisk 36,265,947 B；dtb 4,113,008 B；bootconfig 204 B | 重打包 payload 40,394,752 B，前缀逐字节一致；ramdisk 含 442 个 cpio 条目（432 个 `.ko`） |
| dtbo_b.img | 24 MiB | 1 个 dt entry，506,373 B；total_size 506,437 | 重建 payload 506,437 B，逐字节一致 |
| vendor_dlkm_b.img | 55,922,688 B | EROFS：395 个文件、116,782,374 B 未压缩 | 解包无报错；重建 54,796,288 B（13,378 blocks），二次解包 395 个文件 SHA256 全部一致；非字节级一致（xattr_filter/checksum 差异） |
| system_dlkm_b.img | 15,294,464 B | EROFS：285 inode，14,925,824 B | 仅记录布局/AVB 信息，未单独做重打包验证 |

- 原厂分区在 payload 后都有 AVB footer/vbmeta/零填充；dump 不含签名私钥。本报告中的重打包产物是**未签名 payload**，不能直接刷入启用 AVB 的设备；需要 avbtool 重新签名，或解锁/关闭 AVB+verity。
- vendor_dlkm 重建使用 `mkfs.erofs -z lz4hc,9 -b 4096 -T 1230768000 --preserve-mtime -U <原UUID>`；原厂 `xattr_filter` 特性在当前 `mkfs.erofs 1.8.6` 下无法复现，但文件内容/数量/块数与原镜像一致，fsck 通过。

## 6. 进入 Phase 1（最小化 6.18 启动）的准备情况

### 6.1 已就绪

- 审计分类、D 类归档、C 类符号表、B 类移除影响表、源码路径/参考链接完成。
- AOSP 6.18 GKI Image + 111 个 GKI 模块已构建成功，构建参数/耗时/内存记录完整，可复现。
- 镜像工具链就绪：`unpack_bootimg`/`mkbootimg`、`mkdtboimg.py`、`simg2img`/`img2simg`、`fsck.erofs`/`mkfs.erofs`、`lz4`/`zstd`、`cpio`、`binutils-aarch64` 等。
- 原厂五类镜像的布局参数、解包与 payload 重打包验证完成；AVB/签名限制已明确。
- 6.18 源码树和 Kleaf 构建环境可重复使用（增量构建会快很多）。
- **first-stage C 类桩与 `plat_common` 过渡桩已落地并编译成功**：源码位于 `~/kernel_work/android17-6.18/k90/stubs/`，`//k90/stubs:k90_stubs` 构建通过；包含 `hwid`、`miev`、`perf_actuator`、`rtg`、`ipclite` 与 `plat_common` 共 6 个桩。
- **first-stage sun 模块编译**：`sun_perf` 真实目标中匹配到 99 个 first-stage A 目标，**99/99 构建成功**；目标清单见 [phase1_sun_targets.txt](audit/data/phase1_sun_targets.txt)，逐目标结果与产物路径见 [phase1_sun_build.tsv](audit/data/phase1_sun_build.tsv)，最终构建日志见 [phase1_sun_build.log](audit/data/phase1_sun_build.log)。
- **6.18 API 适配**：UFS、SDHCI、clk/pinctrl/IOMMU/timer/WALT 等已在 `soc-repo` 完成编译级适配；UFS quirk、WALT 与 DTB/DTBO 专项核查见第 10 节。

### 6.2 first-stage 最小启动集合（150 个原厂模块）

| 分类 | 数量 | Phase 1 处理 |
|---|---:|---|
| A 类 | 120 | 必须从 MiCode/CLO/第三方源码重新编译为 6.18 模块（或使用 GKI 中同名 A 类模块；78 个 A 类为 GKI 自带） |
| C 类 | 5 | `hwid`、`miev`、`rtg`、`perf_actuator`、`ipclite`：写空桩/极简桩，保证导出符号 |
| D 类 | 1 | `plat_common`（YELLOW）：建议先做“默认返回值”过渡桩/兼容层；完整反编译可延后 |
| B 类 | 24 | 直接不加载（先从 first-stage `modules.load` 删除） |

**本轮实际编译统计（2026-12-15）**：
- `sun_perf` first-stage A：识别出 **99 个**真实 `_kernel_module` 目标，**99/99 构建成功**，产物清单见 [phase1_sun_build.tsv](audit/data/phase1_sun_build.tsv)。
- 其余 **21 个 first-stage A** 未在 `sun_perf` 目标集合中：14 个 `tuna`/`kera`/`niobe` SoC 变体、2 个 GKI 模块（`zram`/`zsmalloc`）、5 个 6.18 无目标/待评估项；明细见 [phase1_missing_a.tsv](audit/data/phase1_missing_a.tsv)。因此 **99/99 不等于 120/120**。
- first-stage 5 个 C 类桩与 `plat_common` 过渡桩已构建成功；`boottime` 已单独构建成功。

因此 first-stage 的最小可启动尝试需要 **120 个 A 类 + 5 个 C 类桩 + 1 个 `plat_common` 过渡层 = 126 个模块**；其余 24 个 B 类删除。second-stage 461 个模块（A 373 / B 30 / C 2 / D 56）不建议在第一次启动就全部加载：建议先只保留 GKI + 最小显示/触控/存储/输入等启动必需项，验证进入早期用户态后再按子系统增量加入，避免因 D 类未实现导致模块加载失败过晚。

### 6.3 尚需完成（Phase 1 的实际工作）

1. **已完成（本批 99 个）**：`sun_perf` 99 个 A 类目标已编译；**未完成**：上述 21 个 first-stage A、全部 second-stage A 仍需处理。
2. **已完成**：C 类 5 个 first-stage 桩（`hwid`、`miev`、`rtg`、`perf_actuator`、`ipclite`）与 `plat_common` 过渡桩已编写并构建成功；后续仍需在完整加载清单中核对导出符号/CRC 与加载顺序。
3. **已完成**：`plat_common` 已用默认返回值过渡桩；`rtg`/`perf_actuator` 桩亦已构建。
4. **待完成**：生成 first-stage 加载清单（126 个目标模块，去掉 B 类），更新 `modules.dep/alias/softdep` 并重打包 vendor_boot；打包时**必须复用原厂 `dtb` 与 `dtbo_b.img`，不得使用编译 stub DTB**。
5. **待完成**：处理 AVB：用自己的密钥重新签名（推荐保留 AVB），或解锁设备后关闭 AVB/verity 做 bring-up；原厂 vbmeta 不能用于修改后的镜像。
6. **待完成**：设备启动验证（本任务严格离线、未刷机，尚未执行）。

## 7. 已确认的闭源取舍（Phase 1 执行口径）

以下 8 项已由用户确认，Phase 1 按此执行：

1. **MCA/充电栈**：Phase 1–3 全部放弃 MCA/充电 RED 模块，先使用高通开源标准充电 `qti_battery_charger` + `pmic_glink`，接受 18–27W 慢充、无无线充。Phase 4 接入开源 `bq27z561` 电量计；之后视情况做 `sc8581_sy6541` + 开源 `pd_policy_manager` 公版 PPS 专题。代价：快充、无线充、精确电量计/电池健康与定制温控暂不可用；上述闭源模块继续留在 D 类归档，不在 Phase 1 反编译。
2. **`mitee_dlkm`（TEE/TUI）**：Phase 1–3 放弃，不空桩、不反编译；Phase 4 作为独立反编译专题（`mitee_dlkm.ko` 123 KB）恢复依赖 TEE 的指纹支付能力。
3. **触控**：不盲目反编译。优先拉取官方仓库 `https://github.com/MiCode/vendor_xiaomi_proprietary_touch-driver`，参考 SM8750 的 `dada-v-oss` 及最新 `*-w-oss` 分支，对照 `fdt.dtb` 确认触控 IC 与总线，从官方源码移植到 6.18，只核对差异。
   - 已确认 DTB：`goodix@0`，`status="ok"`，`compatible="xiaomi,touch-spi"`，SPI 15 MHz，固件 `goodix_firmware_annibale`，带 QTS/TEE 配置。
   - 已克隆官方仓库到 `~/kernel_work/touch-warsaw`（`warsaw-w-oss`，2026-08-11）等分支；其 `Android.mk` 明确 `annibale` → `p11/Android.mk`，但 `p11` 目录未开源。当前最接近的官方源码是 `warsaw/goodix_9916k`（`goodix_brl_spi.c` 使用 `xiaomi,touch-spi`），后续基于它移植并核对 DTB 差异。
4. **音频功放**：DTB 同时存在 `sia91xx` 与 `tfa98xx` 节点，但 dmesg 只有 `tfa98xx 0-0036`、`tfa98xx 0-0034` 的 probe/profile/mute 日志；lsmod 显示 `tfa98xx_dlkm` 被 `machine_dlkm` 使用（used by 2），而 `fs19xx_dlkm`、`sia91xx_dlkm`、`sia91xx_tuning_dlkm`、`aw882xx_dlkm` 的 used by 均为 0。结论：硬件功放为 **TFA98xx**。
   - 已把 `fs19xx_dlkm`、`sia91xx_dlkm`、`sia91xx_tuning_dlkm` 改归 B 类“冗余音频功放（硬件未使用）”直接砍掉，无需反编译。
   - `tfa98xx_dlkm` 仍为 A 类，后续移植 NXP 官方驱动到 6.18；`aw882xx_dlkm` 仍为 A 类（未收到改为 B 类的明确指示）。
5. **`plat_common` / `rtg` / `perf_actuator`**：接受先写默认返回值桩，优先最小启动；性能/调度/游戏场景降级可接受。当前已编写源码（`k90/stubs/`）并随 `//k90/stubs:k90_stubs` 编译成功（连同 `hwid`/`miev`/`ipclite` 桩）。
6. **指纹 `mi_fp`**：属于 A 类（源码在 `annibale-w-oss`）；Phase 1–3 暂不依赖 TEE，接受指纹/支付暂时降级；Phase 4 配合 `mitee_dlkm` 恢复。
7. **KernelSU**：不移除。Phase 1 首次最小启动可以先不加载以排除干扰；Phase 2 为 6.18 重新编译适配 KernelSU/KernelSU-Next。
8. **GKI dist 中与 B 类重名的 17 个模块**：一并裁掉或不加载，尤其测试类；后续生成 first-stage/second-stage 加载清单时显式排除，避免 GKI dist 又把它们带回来。

仍待确认：first-stage 120 个 A 类中 **21 个不在 `sun_perf` 目标集合中**。其中 14 个为 `tuna`/`kera`/`niobe` SoC 变体（`phy_qcom_ufs_qmp_v4_niobe`、`pinctrl_tuna`、`pinctrl_kera`、`dispcc_tuna`、`gcc_kera`、`gcc_tuna`、`gpucc_tuna`、`gpucc_kera`、`cambistmclkcc_tuna`、`camcc_tuna`、`tcsrcc_tuna`、`camcc_kera`、`qnoc_kera`、`qnoc_tuna`），拟从 sun 加载清单排除；`zram`/`zsmalloc` 复用 6.18 GKI dist；其余 `sched_penalty`、`ntsync`、`qcom_cpufreq_hw`、`lz4asm`、`binder_gki` 为 6.18 无目标/待评估项。逐项见 [phase1_missing_a.tsv](audit/data/phase1_missing_a.tsv)，未静默丢弃。

## 8. 风险与限制

- 本任务没有连接设备、没有刷机，也没有做 on-device 启动验证；镜像/AVB 结论仅来自离线文件分析与重打包。
- 本轮已验证 AOSP GKI、99 个 `sun_perf` first-stage A 目标、6 个桩和 `boottime`；first-stage A 仍有 21 个未编译，全部 second-stage vendor 模块尚未在 6.18 下编译，A 类“有源码”不等于“已适配 6.18”。
- 原厂 `.ko` 为 6.6.57，不能直接加载到 6.18；D 类必须回源码重实现/重编译，C 类必须重新编译为 6.18 模块。
- 分类依据为符号、modinfo、字符串、dmesg 与源码匹配，未逐模块反汇编；D 类 RED 的“放弃/保留”决策需结合硬件安全验证。
- 构建期间未发生 OOM，未关闭 DEBUG_INFO；若后续并行编译 vendor 模块，仍需监控内存，遵循用户“严禁 OOM、必要时关闭 DEBUG_INFO”的约束。
- AVB 私钥不在 dump 中；不要将本文的未签名重打包镜像刷入启用 AVB 的生产设备。
- 17 个 B 类模块同时存在于 AOSP GKI dist；如果直接使用 dist，需要在加载/分发表中处理，不能按“vendor 侧删除”视为全局不存在。
- **DTB/DTBO**：`~/kernel_work/android17-6.18/qcom/opensource/devicetree/` 当前是空 stub，仅用于模块编译；Phase 1 打包必须复用原厂 `vendor_boot_b.img` 内 `dtb` 与 `dtbo_b.img`，不得使用该 stub DTB。
- **UFS quirk**：`UFS_DEVICE_QUIRK_PA_HIBER8TIME` 在 6.18 common 为 bit 12，vendor 原 bit 15 已删除；UFS 设备 quirk 的 bit 15 在 6.18 未占用，bit 16/17 未变，判定为同一 quirk 重编号而非位冲突；同时移除了 vendor/common 重复 +100us 应用。详见第 10.1 节。
- **WALT**：静态检查未发现 `sched_walt` 的 `module_init` 空指针路径，但 6.18 common 不含 WALT 调度实现，运行时效果仍需上机验证；3 个 first-stage 模块依赖其 6 个导出，不能直接删除加载。详见第 10.2 节。

## 9. 复现命令

```bash
# 审计分类与文档（离线）
cd /home/kokomi/projects/k90kernel
python3 audit/build_classification.py
python3 audit/gen_audit_docs.py

# 6.18 GKI 构建（本次成功：870s，1386 actions）
cd ~/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 //common:kernel_aarch64_dist
tools/bazel --host_jvm_args=-Xmx2g run --lto=none --jobs=2 //common:kernel_aarch64_dist -- \
  --destdir=$HOME/kernel_work/dist_android17_618 --wipe_destdir

# 镜像解包/重打包细节与命令见：
# audit/stock_image_layout.txt

# 99 个 first-stage sun 目标（本次成功，BUILD_RC=0）
cd ~/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  $(cat /home/kokomi/projects/k90kernel/audit/data/phase1_sun_targets.txt)

# first-stage C 类桩 / plat_common 过渡桩（成功）
tools.bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 //k90/stubs:k90_stubs
```

## 10. Phase 1 专项核查补记（2026-12-15）

### 10.1 UFS `PA_HIBER8TIME` bit 12 / bit 15 结论

- `common/include/ufs/ufs_quirks.h` 中 `UFS_DEVICE_QUIRK_PA_HIBER8TIME` 定义为 `(1 << 12)`；6.18 该头文件中 `UFS_DEVICE_QUIRK_*` 只使用 bit 2、4、6、7、8、9、10、12、13，**没有其他设备 quirk 占用 bit 15**。
- `common/include/ufs/ufshcd.h` 中 bit 15 的 `UFSHCD_QUIRK_BROKEN_UIC_CMD` 属于另一套 `hba->quirks` 位图，不是 `hba->dev_quirks`，不构成位冲突。
- vendor 原 `soc-repo/drivers/ufs/host/ufs-qcom.h` 的 `UFS_DEVICE_QUIRK_PA_HIBER8TIME (1 << 15)` 已删除，厂商代码现统一使用 common 的 bit 12；`UFS_DEVICE_QUIRK_PA_TX_HSG1_SYNC_LENGTH`（bit 16）与 `UFS_DEVICE_QUIRK_PA_TX_DEEMPHASIS_TUNING`（bit 17）未变。**结论：同一 quirk 在 6.18 中由 bit 15 重编号为 bit 12，不是两个 quirk 的位冲突。**
- 追加发现：6.18 common 的 `ufshcd_tune_unipro_params()` 已统一处理 `PA_HIBER8TIME`（+100us），vendor `ufs_qcom_apply_dev_quirks()` 原先也会调用 `ufs_qcom_override_pa_h8time()`，会造成同一延迟被应用两次。已移除 vendor 侧调用（旧函数保留并标为 `__maybe_unused`），只保留 common 的单一处理路径；修改后 99 目标重新构建成功。
- 6.18 没有 `UFS_DEVICE_QUIRK_DELAY_AFTER_LPM`；厂商 Toshiba fixup 已映射到 `UFS_DEVICE_QUIRK_DELAY_BEFORE_LPM`，延迟发生阶段与原 6.11 不同，属于已记录的行为降级，不涉及位冲突。

### 10.2 `sched_walt` 的 `module_init` 与 UFS 符号依赖

- `sched-walt.ko` 编译成功，全部 672 个导出符号可用；`module_init` 路径（`walt_module_init`）只做编译期 `BUILD_BUG_ON`、注册 `android_vh_update_topology_flags_workfn`、在 `topology_update_done` 为真时调度 `walt_init_work`、注册 cycle counter 驱动，然后返回；该路径不调用或解引用任何由 hook 填充的函数指针/数据。
- `walt_disabled` 从模块加载起为 `true`，直到 `walt_init` 的 stop-machine 处理末尾才置 `false`；导出的 WALT 辅助函数及抽样 hook 回调均以 `walt_disabled` 守卫。`topology_update_done` 由 6.18 `drivers/base/arch_topology.c` 导出并在拓扑更新末尾置位；common 6.18 会调用 `trace_android_vh_update_topology_flags_workfn` 与 `trace_android_vh_scheduler_tick`，后者负责完成 `walt_init` 的 tick 等待。所有 WALT 引用的 hook tracepoint 在 6.18 链接阶段均能解析。**静态检查未发现 `module_init` 因缺少 hooks 产生空指针 Panic 的路径。** 但 6.18 common 不含 WALT 调度器实现，WALT 运行时行为仍必须上机验证。
- 以 `sched-walt.ko` 的完整导出集合与 99 个 `sun_perf` 产物未定义符号求精确交集：共 3 个模块、6 个符号：
  - `cpucp_fast` → `sched_walt_oscillate`
  - `thermal_pause` → `walt_pause_cpus`、`walt_resume_cpus`
  - `ufs-qcom` → `sched_set_boost`、`walt_set_enforce_high_irq_cpus`、`walt_unset_enforce_high_irq_cpus`
- `ufs-qcom` 的调用位于 `#if IS_ENABLED(CONFIG_SCHED_WALT)` 内，返回值未被使用，属于可选 IRQ 亲和性/存储 boost 提示。但若直接从 first-stage 加载清单删除 `sched-walt`，上述 3 个模块会因未知符号无法加载。Phase 1 建议保留 `sched-walt`（或另做导出这 6 个符号的空桩并验证 second-stage 依赖）；本轮未切换为“不加载 WALT”方案。

### 10.3 DTB/DTBO 复用约束

- `~/kernel_work/android17-6.18/qcom/opensource/devicetree/` 与 `soc-repo/arch/arm64/boot/dts/vendor` 当前仅为编译 stub，`get_dtb_list`/`get_dtbo_list` 返回空；严禁用于最终镜像。
- Phase 1 打包必须复用 `k90_annibale_dump/images/vendor_boot_b.img` 内的原厂 `dtb` 与 `k90_annibale_dump/images/dtbo_b.img`；本地 devicetree 目录与 MiCode `kernel_devicetree` 的 `annibale-w-oss` 分支可用于核对，但不得用编译 stub 覆盖原厂 DTB/DTBO。

---
**最终备注**：A 类 493 个中 78 个是本次 6.18 GKI 构建产物、415 个为 MiCode/CLO/第三方 source-port 候选；D 类 57 个已全部归档到 `audit/to_decompile/`，其中 RED 52 个不建议在 Phase 1 抢先反编译。
