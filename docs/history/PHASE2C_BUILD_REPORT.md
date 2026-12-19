# REDMI K90 (annibale) Android 17 / 6.18 Phase 2C 构建报告

生成日期：2026-12-15（本地构建环境时间）

## 1. 结论摘要

- **securemsm-kernel 已离线拉取并完成 6.18 适配编译**：分支 `sec-kernel.lnx.14.17.r2-rel`，commit `e89df50dc23c754b22759aefe6c22dafc13f130b`（官方开源仓 `https://git.codelinaro.org/clo/la/platform/vendor/qcom/opensource/securemsm-kernel.git`）。
- **最高优先级 `smcinvoke_dlkm` 已编入**：`.modinfo` 中 modalias 包含 `of:N*T*Cqcom,smcinvoke`；驱动 `of_match_table` 为 `qcom,smcinvoke`，`probe` 中调用 `class_create`/`device_create` 创建 `/dev/smcinvoke`（源码注释 “Create '/dev/smcinvoke'”）。原厂主 DTB 存在 `compatible = "qcom,smcinvoke"` 节点。
- **正常启动版（184 模块，无 dumper）**：`out_phase2_boot/vendor_boot_618_phase2c_avb.img`
  - 大小 `100663296` 字节（96 MiB）
  - SHA256 `466638d43acd1ecff1660fe6d50a44efc22b0877aa4c76366bd15fa256202af0`
- **备用抓日志版（185 模块，dumper 第 1 行，cmdline `k90_boot_dumper.delay_sec=35`）**：`out_phase2_boot/vendor_boot_618_phase2c_capture_avb.img`
  - 大小 `100663296` 字节（96 MiB）
  - SHA256 `7f282badc5b7ed0b67ff912c71d64dd46f44bf024019c1152ffdee1abb16f94d`
- **模块闭包（两份镜像）**：`UNRESOLVED=0`、`CRC_MISMATCH=0`、`BAD_VERMAGIC=0`、`UNDEF_NO_VERSION=0`、`DUPLICATE_EXPORTS=0`。
- **AVB**：两份镜像均为 96 MiB hash footer、`Algorithm=NONE`、sha256、分区 `vendor_boot`、原厂 fingerprint prop，`avbtool verify_image` 通过。
- **DTB / bootconfig / cmdline**：原厂主 DTB 逐字节一致（含 `qcom,smcinvoke` 节点）；原厂 6 行 bootconfig + `androidboot.selinux=permissive`；原厂 ramoops cmdline 完整保留。
- **QEMU 烟雾测试（正常版 184 模块）**：`184 PASS / 0 FAIL / 0 kernel findings`，`VERDICT: PASS`。
- **补充 QEMU probe（合成同一 compatible 的 `qcom,smcinvoke` DT 节点）**：`smcinvoke_probe` 执行，`/proc/devices` 出现 `502 smcinvoke`，`/sys/class/smcinvoke/smcinvoke/{dev,uevent}` 生成（`502:0` / `DEVNAME=smcinvoke`）；QEMU initramfs 无 devtmpfs/ueventd，故 `/dev/smcinvoke` 节点由 Android ueventd 创建，真机节点仍需验证。详见 3.5/5.3 与 `qemu_phase2c_184_smcinvoke_probe.log`。
- **新增 10 个模块**：`smcinvoke_dlkm`、`qce50_dlkm`、`qcedev-mod_dlkm`、`qcrypto-msm_dlkm`、`tz_log_dlkm`、`tmecom-intf_dlkm`、`hdcp_qseecom_dlkm`、`qrng_dlkm`、`smmu_proxy_dlkm`、`sps_drv`。
- **TEE 缺口**：`spcom`、`spss_utils` 源码不在 securemsm-kernel 仓库，6.18 树中也未找到；`qseecom_dlkm` 编译成功但 **未纳入镜像**（原厂主 DTB 与 DTBO overlay 均无 `compatible = "qcom,qseecom"`，stock vendor_dlkm 也不含 `qseecom_dlkm.ko`）。因此 `/dev/qseecom` 仍没有驱动提供。
- **未在真实设备上验证**：本轮全程未连接设备、未 fastboot、未刷机。`/dev/smcinvoke` 的实际 probe、`tz_log` 的 LEND 内存语义必须留待设备验证。

## 2. 交付物

| 交付物 | 路径 |
|---|---|
| 正常启动版 AVB | `out_phase2_boot/vendor_boot_618_phase2c_avb.img` |
| 抓日志版 AVB | `out_phase2_boot/vendor_boot_618_phase2c_capture_avb.img` |
| 正常版纯镜像 | `out_phase2_boot/vendor_boot_618_phase2c.img`（11563008 B / `5b0681e62ae847f60745b0675fca2edffd1c3bc0c75f2df332db78d98f15d62c`） |
| 抓日志版纯镜像 | `out_phase2_boot/vendor_boot_618_phase2c_capture.img`（11567104 B / `5af4aa7ebe767481b57ce4d3ee763030329f1bb596c64273cd75422220b64d39`） |
| Phase 2C 新增模块清单（10 个） | `out_phase2_boot/evidence/p2c_new_modules.tsv` |
| 闭包实际使用的合并 extra TSV（25/26 条） | `out_phase2_boot/phase2c/normal/evidence/p2c_extra.tsv`、`out_phase2_boot/phase2c/capture/evidence/p2c_extra.tsv` |
| 正常版闭包/模块证据 | `out_phase2_boot/phase2c/normal/evidence/` |
| 抓日志版闭包/模块证据 | `out_phase2_boot/phase2c/capture/evidence/` |
| 汇总校验 | `final_verification_phase2c.txt`（同内容：`out_phase2_boot/phase2c/evidence/final_verification_phase2c.txt`） |
| 6.18 适配补丁（securemsm） | `out_phase2_boot/phase2c/evidence/phase2c_securemsm_build_adapt.patch` |
| 6.18 适配补丁（soc-repo） | `out_phase2_boot/phase2c/evidence/phase2c_soc_repo_si_core.patch` |
| QEMU 日志 / 判定 | `out_phase2_boot/phase2c/normal/evidence/qemu_phase2c_184.log` / `qemu_phase2c_184.parse.txt` |
| 补充 QEMU `smcinvoke` probe 证据 | `out_phase2_boot/phase2c/normal/evidence/qemu_phase2c_184_smcinvoke_probe.log` / `qemu_phase2c_184_smcinvoke_probe_summary.txt` |
| 打包脚本 | `out_phase2_boot/scripts/package_phase2c.sh` |
| 汇总脚本 | `out_phase2_boot/scripts/final_verification_phase2c.sh` |
| 闭包脚本（复用） | `out_phase2_boot/scripts/phase2_module_closure.py` |
| securemsm 独立克隆（未修改） | `/home/kokomi/kernel_work/securemsm-kernel` |

旧镜像均未覆盖：

- `vendor_boot_618_allinone_avb.img` = `ff8f1a451c9e187f0f60a4156808d6b96a7c7777d167cc3320a8399adba4d7b8`
- `vendor_boot_618_allinone_capture_avb.img` = `db919ecf4c17490f086272cd6b0812209f1be4341821071c04d2aa1636889b69`
- `vendor_boot_618_phase2b_avb.img` = `cb7f951bc85b756efb025a73640b1d1997e2b1979490464fcab0e05cfd1bb8a5`
- `vendor_boot_618_phase2b_capture_avb.img` = `5615767c4b338a9a7e577cbc5ef4fdf8b9046401e08bd343f273f9dfc000a1f1`

## 3. 任务 A：securemsm-kernel 拉取与编译结果

### 3.1 仓库与集成方式

```bash
cd /home/kokomi/kernel_work
git clone --depth 1 -b sec-kernel.lnx.14.17.r2-rel \
  https://git.codelinaro.org/clo/la/platform/vendor/qcom/opensource/securemsm-kernel.git \
  securemsm-kernel
```

- 独立克隆位于 `/home/kokomi/kernel_work/securemsm-kernel`（2.7 MB，`git status` 干净）；
- 为接入现有 AOSP/Kleaf 主仓库，复制到 `/home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/securemsm-kernel` 进行最小构建适配（补丁见第 4 节）；
- 该分支自带 Kleaf `BUILD.bazel`/`securemsm_kernel.bzl`，其 `sun` 目标直接指向 `//soc-repo:sun_perf_base_kernel`，因此复用现有 `soc-repo` 构建；
- `CONFIG_QCOM_SI_CORE` 在 `sun` 目标中开启，因此 `smcinvoke_dlkm` 编译的是 `smcinvoke/si_core_xts/` 路径（不是 `compat/` 路径）。

### 3.2 构建命令

全部遵守 `--host_jvm_args=-Xmx2g --lto=none --jobs=2`，并沿用 Phase 1 的内部头开关：

```bash
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  <targets>
```

成功日志：`out_phase2_boot/evidence/build/phase2c_build_smcinvoke3.log`、`phase2c_build_others.log`；打包日志：`phase2c_package_normal.log`、`phase2c_package_capture.log`。

### 3.3 编入镜像的 10 个模块

| 模块 | 目标 | 大小 (B) | SHA256 | modinfo 依赖 | 结果 |
|---|---|---:|---|---|---|
| `smcinvoke_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_smcinvoke_dlkm` | 135120 | `8a7fa58bae0126709afb4d2004ac37b0e662119bd1062ccd62f4242192bee8ec` | `qseecom_proxy,qcom-scm,si_core_module,mem_object`（softdep `si_core_module`） | 已编入 |
| `qce50_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_qce50_dlkm` | 139520 | `b438de0cb3c2f1edd666bd3d46bf9aa5801ceab755d1666c0ef2283b6f06c76b` | `sps_drv` | 已编入 |
| `qcedev-mod_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_qcedev-mod_dlkm` | 199992 | `89d20e548c2bd09fb54b21eee32a282f815cc9d4247775e32b4fcae8c7c615c6` | `qce50_dlkm,mem_buf_dev` | 已编入 |
| `qcrypto-msm_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_qcrypto-msm_dlkm` | 146440 | `3abb8f612c3cdab53bc5e866a151bbb044f86b9600eecd80f1af59a09e3a8cea` | `qce50_dlkm` | 已编入 |
| `tz_log_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_tz_log_dlkm` | 65184 | `542e4c64dddfb48d976b91b9384b0c074cf643dc0252624544f2fa7120eb81af` | `tmecom-intf_dlkm,qcom-scm` | 已编入 |
| `tmecom-intf_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_tmecom-intf_dlkm` | 33472 | `3f6551bdefaa011c3a46206caf9348363f521bf849b1c5d99045cc9c843af29f` | 无 | 已编入（tz_log 依赖） |
| `hdcp_qseecom_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_hdcp_qseecom_dlkm` | 96160 | `904e76db20bfc1c428f471b2df83d2ae9b6ec08aaa47fbddd611b9d509f311cf` | `qseecom_proxy,smcinvoke_dlkm,qcom-scm` | 已编入（stock 也有） |
| `qrng_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_qrng_dlkm` | 30640 | `17ce8a3612a042c7287b59036f59e9a69ba8ad28898300a974420edf3053d395` | 无 | 已编入（stock 也有） |
| `smmu_proxy_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_smmu_proxy_dlkm` | 38968 | `41cb774d1467120f997187c2d8d0815d190c72eeeb1e9adc68d47651d33194f7` | `smcinvoke_dlkm,gh_msgq,qcom_dma_heaps,mem_buf_dev` | 已编入（stock 也有） |
| `sps_drv.ko` | `//soc-repo:sun_perf/drivers/soc/qcom/sps/sps_drv` | 475544 | `66978f3c81e4a49a41b031c1866da7607449ad695cf9f65b84630a0979a0be25` | 无 | 已编入（qce50 依赖） |

说明：`tmecom-intf_dlkm.ko` 的模块名与 stock 6.6 的 `tmecom-intf.ko` 不同（14.17 源码已改名）；`tz_log_dlkm` 的 `depends` 已指向新名字。

### 3.4 已评估但未纳入的模块

| 模块 | 目标 | 结果 | 原因/证据 |
|---|---|---|---|
| `qseecom_dlkm.ko` | `//vendor/qcom/opensource/securemsm-kernel:sun_perf_qseecom_dlkm` | 编译成功（348912 B / `3e742c04e3af18a51749051919b10c82a04420acda53ce046d5ca9f46fa30493`），**未纳入** | 驱动匹配 `compatible = "qcom,qseecom"`；原厂主 DTB（`fdt.dts`）没有该 compatible，DTBO overlay（`dtbo_b.img` 解出的 1 个 overlay）也没有；stock 6.6 vendor_dlkm 中不存在 `qseecom_dlkm.ko`。纳入只会加载成空闲模块，不能创建 `/dev/qseecom`。 |
| `spcom` | 无 | 未构建 | securemsm-kernel 仓库无源码，6.18 AOSP 树中也未找到。 |
| `spss_utils` | 无 | 未构建 | 同上；原厂 DTB 有 `compatible = "qcom,spss-utils"` 节点，stock `spss_utils.ko` 为 6.6.57 模块，vermagic 不兼容，不能直接加载。Phase 2B 已纳入基础 `qcom_spss.ko`。 |

`qseecom_proxy`（Phase 2B 已纳入）仅导出代理函数，不创建 `/dev/qseecom`；因此本镜像仍不提供 `/dev/qseecom` 节点。

### 3.5 `smcinvoke_dlkm` 绑定与 `/dev/smcinvoke` 证据

- 编译路径：`CONFIG_QCOM_SI_CORE=y` → `smcinvoke/si_core_xts/smci.c`；`of_match` 为 `{ .compatible = "qcom,smcinvoke" }`（第 1800 行），`probe` 为 `smcinvoke_probe`（第 1739 行）。
- `smcinvoke_probe` 中依次执行 `alloc_chrdev_region`、`class_create("smcinvoke")`、`cdev_init/add`、`device_create(..., "smcinvoke")`，源码注释明确为 `Create '/dev/smcinvoke'`（第 1773 行）。
- `.modinfo` 实际内容（`readelf -p .modinfo`）：

```text
depends=qseecom_proxy,qcom-scm,si_core_module,mem_object
alias=of:N*T*Cqcom,smcinvoke
alias=of:N*T*Cqcom,smcinvokeC*
vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64
```

- 原厂主 DTB 第 72 行为 `compatible = "qcom,smcinvoke"`，DTBO overlay 未改写该节点。
- **补充 QEMU probe 验证**：在 QEMU `virt` DTB 中追加一个顶层节点 `{ compatible = "qcom,smcinvoke"; }`（与原厂 compatible 相同，仅用于触发 probe，非原厂 DTB），运行正常版 184 模块 initramfs：
  - `/proc/devices` 出现 `502 smcinvoke`；
  - `/sys/class/smcinvoke/smcinvoke/dev` 内容为 `502:0`，`uevent` 内容包含 `MAJOR=502`、`MINOR=0`、`DEVNAME=smcinvoke`；
  - `smcinvoke_dlkm.ko` 加载 `PASS`，`SMOKE_DONE pass=184 fail=0`；
  - QEMU GKI 内核无 devtmpfs（日志 `request_module fs-devtmpfs succeeded, but still no fs?`）且 initramfs 无 ueventd，因此 `/dev/smcinvoke` 节点在 initramfs 中不存在；Android 真机由 ueventd 根据该 uevent 创建 `/dev/smcinvoke`。
- 结论：**DT 绑定、`QCOM_SI_CORE` 路径、`probe` 的 char device/class device 注册均已通过编译与 QEMU 合成节点验证**；真机 TZ 通信、节点权限与 `open/ioctl` 仍需上机验证（本轮禁止连接设备）。

### 3.6 其他模块的 DT 匹配情况（评估信息）

| 模块 | 原厂 DTB / DTBO | 驱动 binding |
|---|---|---|
| `smcinvoke_dlkm` | `qcom,smcinvoke`（fdt.dts:72） | platform `of_match` + modalias，`probe` 创建 `/dev/smcinvoke` |
| `qcedev-mod_dlkm` | `qcom,qcedev`（10551）、`qcom,qcedev,context-bank`（10577/10584） | modalias 已生成，匹配 |
| `tz_log_dlkm` | `qcom,tz-log`（1227） | platform 匹配；无 `MODULE_DEVICE_TABLE`，靠手动加载后的 platform match |
| `tmecom-intf_dlkm` | `qcom,tmecom-qmp-client`（923） | platform 匹配 |
| `hdcp_qseecom_dlkm` | `qcom,hdcp`（7848） | 使用 `of_find_compatible_node(NULL, NULL, "qcom,hdcp")`，创建 `/dev/hdcp_driver` |
| `smmu_proxy_dlkm` | `smmu-proxy-sender`（7853） | 本板 `CONFIG_ARCH_QTI_VM` 未开，走 `qti-smmu-proxy-pvm.c` 路径 |
| `sps_drv` | `qcom,msm-sps-4k`（10663） | platform 匹配 |
| `qce50_dlkm` | 无 DT 节点（库） | 由 `qcedev-mod`/`qcrypto-msm` 依赖 |
| `qcrypto-msm_dlkm` | 原厂主 DTB 与 DTBO 均无 `qcom,qcrypto` | 驱动有 `of_match`，当前 DTB 下不会 probe；按用户要求仍编入 |
| `qrng_dlkm` | 原厂主 DTB 只有 `qcom,trng`（10594），无 `qcom,msm-rng` | 驱动 `of_match` 为 `qcom,msm-rng`，当前 DTB 下不会 probe；按 stock 清单仍编入 |
| `qseecom_dlkm`（未纳入） | 无 `compatible = "qcom,qseecom"`；仅有 dma-heap 节点名 `qcom,qseecom` | 不会 probe，不能提供 `/dev/qseecom` |

DTBO 检查方法：`dtbo_b.img` 头部为 Android DT table（magic `d7b7ab1e`，1 个 entry，dt_size=506373，dt_offset=64），`dd` 提取后 `dtc -I dtb -O dts`，其中没有 securemsm 相关 compatible；仅有 `qseecom_mem`/`qseecom_ta_mem` 的 memory-region 引用。

## 4. 6.18 API / 构建适配（最小侵入）

完整 diff 见：

- `out_phase2_boot/phase2c/evidence/phase2c_securemsm_build_adapt.patch`（3 个文件）
- `out_phase2_boot/phase2c/evidence/phase2c_soc_repo_si_core.patch`（2 个文件）

| 文件 | 适配内容 | 原因 |
|---|---|---|
| `securemsm-kernel/BUILD.bazel` | 7 处 `glob(...)` 增加 `allow_empty = True`；`hdcp_qseecom_dlkm` 的 `hdrs` glob 删除非法项 `":smcinvoke_kernel_headers"` | 本树 Bazel 8 默认禁止空 glob；`glob` 不接受 target 名；否则整个 package 无法加载 |
| `securemsm-kernel/securemsm_kernel.bzl` | 把 `//build/qcom_build_extensions:qtisocrepo_true/false` 的 `select` 固定为 `//soc-repo` 分支；新增 `//soc-repo:.../si_core/mem_object` 依赖；模块源码 `native.glob` 加 `allow_empty = True` | AOSP 树无 `build/qcom_build_extensions` 包，且本构建确定使用 soc-repo；`mem_object.ko` 才是 `init_si_mem_object*` 的导出模块，需直接依赖以传递符号 |
| `securemsm-kernel/smcinvoke/si_core_xts/smci.c` | 在 `smcinvoke_match` 后增加 `MODULE_DEVICE_TABLE(of, smcinvoke_match);` | 原源码没有导出 OF modalias，无法满足 `of:N*T*Cqcom,smcinvoke*` 要求；此改动不改变 probe/内存逻辑 |
| `soc-repo/include/linux/firmware/qcom/si_core_xts.h` | 增加 `#include <linux/types.h>`、`struct dma_buf;`、`struct sg_table;` 前向声明；定义 `SI_CORE_MEM_OBJ_SHARE=0`/`SI_CORE_MEM_OBJ_LEND=1`；声明 `init_si_mem_object_sg()` | 6.18 Clang 报 `struct dma_buf` 可见性错误（`-Wvisibility`）；当前 si_core 已删除 securemsm 仍在使用的 `_sg` 接口和 flags 常量 |
| `soc-repo/drivers/firmware/qcom/si_core/xts/mem-object.c` | `struct mem_object` 增加 `u32 flags`；`init_si_mem_object_user`/`init_si_mem_object` 默认 `SHARE`；新增并导出 `init_si_mem_object_sg()`（要求单条连续 sgt，取 `sg_phys`/长度、页对齐校验、release/private 回调，重新加入 mo_list）；`make_shm_bridge_single_kernel` 对 `LEND` 把 HLOS vmid 的 NS 权限设为 0，TZ 权限保持 `QCOM_SCM_PERM_RW` | 保留 `qseecom.c` 与 `tz_log.c` 的内存对象映射路径，不删除 `USE_LOAD_FROM_REGION` 或 LEND 逻辑；这是本轮唯一改动到已有 `mem_object.ko` 的适配 |

未改动：内核公共代码、`soc-repo/configs/sun_perf.bzl`、`qcom-scm.ko`、`si_core_module.ko`、Phase 2B 镜像文件。

### 4.1 `_sg` / LEND 兼容实现说明（残余风险）

当前 6.18 `soc-repo` 的 si_core 只导出 `init_si_mem_object_user(dma_buf)` 和 `init_si_mem_object(paddr)`，而 14.17 securemsm 的 `smcinvoke/si_core_xts/qseecom.c` 和 `tz_log/tz_log.c` 仍调用 `init_si_mem_object_sg(sgt, version, flags, release, private)`，并使用 `SI_CORE_MEM_OBJ_SHARE/LEND`。本轮没有删除这些安全/内存映射逻辑，而是在 `mem-object.c` 中补回 `_sg` 兼容实现：

- `qsee_mo_init()` 使用单块连续页 `alloc_pages` + 一个 sgt entry，flags=0（SHARE）；
- `tz_log` 的共享日志缓冲区使用 `dma_alloc_coherent` + `dma_get_sgtable`，`LEND` 时 HLOS 不应直接读，`SHARE` 时允许；
- 兼容函数按 `tz_log.c` 注释把 `LEND` 映射为 HLOS vmid 权限 0，`SHARE` 映射为 HLOS `RW`；TZ 权限均为 `QCOM_SCM_PERM_RW`。

**限制**：原实现不在当前 6.18 si_core 中，flags 的旧实现细节无法从本树核对；该映射需要真实 QTEE/TZ 环境验证。若 `LEND` 下固件对 HLOS vmid 权限 0 的处理与预期不同，可能影响 `tz_log` 的加密/非明文日志路径。此项是本 Phase 最大的残余风险，不应视为已在设备上验证通过。

## 5. 任务 B/C：合体打包、闭包与 QEMU

### 5.1 正常启动版（184 模块）

- `modules=184`（phase1 109 + phase2 50 + extra 25 = Phase 2B 15 + Phase 2C 10）
- `modules.load` 184 行；`k90_boot_dumper.ko` 不存在、未列出；首行 `boottime.ko`
- 闭包：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`
- AVB verify：footer 与 NONE vbmeta 结构验证通过，sha256 hash 验证通过（image of 11563008 bytes）
- DTB cmp、bootconfig cmp、vendor ramdisk hash verify、pure 与 AVB 前缀 cmp 全部 PASS
- 新增 25 个模块（Phase 2B 15 + Phase 2C 10）均 `present` 且在 `modules.load` 中
- `modules.load` 关键顺序（依赖先于使用者）：`qcom-scm.ko`(57) → `qseecom_proxy.ko`(70) → `si_core_module.ko`(93) → `mem_object.ko`(94) → `smcinvoke_dlkm.ko`(95) → `hdcp_qseecom_dlkm.ko`(96)；`sps_drv.ko`(160) → `qce50_dlkm.ko`(161) → `qcedev-mod_dlkm.ko`(162)/`qcrypto-msm_dlkm.ko`(163)；`tmecom-intf_dlkm.ko`(169) → `tz_log_dlkm.ko`(170)

### 5.2 备用抓日志版（185 模块）

- `modules=185`（184 + `k90_boot_dumper.ko`）
- `modules.load` 第 1 行为 `k90_boot_dumper.ko`（仅 1 次）；dumper 仍为 14120 B / `0bdcb5996b3f49f4d5464acd640f79e47ab7a3aaf6be7db5e933ee2e56e77299`
- `vendor_cmdline` 在原厂字段与 ramoops 参数后追加 `k90_boot_dumper.delay_sec=35`
- 闭包指标同样全 0；AVB、DTB、bootconfig、ramdisk 校验全部 PASS
- `modules.load.recovery` 与 `modules.load` 一致

### 5.3 QEMU 烟雾测试

使用 `test_env/qemu_618/run_qemu_smoke.sh`，正常版 184 模块目录和 `modules.load`：

```bash
run_qemu_smoke.sh --image /home/kokomi/kernel_work/dist_android17_618/Image \
  --ko-dir out_phase2_boot/phase2c/normal/work/modules \
  --load-order out_phase2_boot/phase2c/normal/work/modules/modules.load \
  --timeout 90 --mem 512 --log out_phase2_boot/phase2c/normal/evidence/qemu_phase2c_184.log
```

结果：

```text
Smoke completed : True
Modules PASS    : 184
Modules FAIL    : 0
Kernel findings : 0
VERDICT: PASS
```

补充测试（不改动正常版镜像）：QEMU DTB 追加 `{ compatible = "qcom,smcinvoke"; }` 顶层节点后，`smcinvoke_dlkm` probe 成功，`/proc/devices` 注册 `502 smcinvoke`，`/sys/class/smcinvoke/smcinvoke/{dev,uevent}` 生成；initramfs 无 devtmpfs/ueventd，`/dev/smcinvoke` 留待 Android ueventd 创建。证据见 `qemu_phase2c_184_smcinvoke_probe.log` 与 `qemu_phase2c_184_smcinvoke_probe_summary.txt`。

### 5.4 与 Phase 2B 的差异

正常版 184 与 Phase 2B 正常版 174 对比：**已有模块中只有 `mem_object.ko` 发生变化**（30944 B / `0fc58002d29245034a6bf27f5b1f8af8e52ad5529aa75e39c7c5f93ee94a214f` → 33112 B / `1d236f7d4902c12c98615580aab40dab704d1c2bdb6a744f0f711c3a29d2852a`），原因是补回 `init_si_mem_object_sg` 并增加 flags 字段。新增 10 个 `.ko`。全量 184 模块闭包 CRC/符号校验仍全 0。

## 6. 缺口与残余风险

1. **`/dev/qseecom` 仍缺失**：`qseecom_dlkm` 缺 DT compatible（主 DTB 与 DTBO 均无 `qcom,qseecom`），stock 6.6 也不含该模块；未纳入。若要恢复 `/dev/qseecom`，需要设备树增加节点或在用户层改用 `/dev/smcinvoke` 路径；本轮未修改原厂 DTB。
2. **`/dev/smcinvoke` 未在真机验证**：编译路径、`of_match`、modalias、`probe` 的 char/class device 注册已通过 QEMU 合成节点验证（`/proc/devices` 502、sysfs `502:0`/`DEVNAME=smcinvoke`）；但本轮禁止连接设备，真机 ueventd 节点创建、`open/ioctl` 与 QTEE/TZ 通信仍未验证。
3. **`tz_log` LEND 语义**：见 4.1，属于补回的兼容逻辑，需设备验证。
4. **`qcrypto-msm_dlkm`、`qrng_dlkm` 当前 DTB 无匹配节点**：模块已按 stock/用户要求编入，但不会 probe；其中 `qrng` 期望 `qcom,msm-rng`，原厂 DTB 只有 `qcom,trng`。
5. **`spcom`/`spss_utils` 缺源码**：不在 securemsm-kernel 仓库；`spss_utils` 节点存在但没有 6.18 可编译源码；Phase 2B 只有基础 `qcom_spss.ko`。
6. **无设备验证结论**：本报告只能证明“离线编译、模块闭包、镜像封装、QEMU 加载”通过；不能证明 KeyMint/FBE/`/data` 在真机恢复正常。

## 7. 复现步骤

```bash
# 1) 独立克隆 securemsm-kernel（保持原始克隆不改）
git clone --depth 1 -b sec-kernel.lnx.14.17.r2-rel \
  https://git.codelinaro.org/clo/la/platform/vendor/qcom/opensource/securemsm-kernel.git \
  /home/kokomi/kernel_work/securemsm-kernel

# 2) 复制到 AOSP 树并应用构建适配补丁
cp -a /home/kokomi/kernel_work/securemsm-kernel/. \
  /home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/securemsm-kernel/
git -C /home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/securemsm-kernel \
  apply /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c/evidence/phase2c_securemsm_build_adapt.patch
# soc-repo 补丁适用于 Phase 2C 之前的 soc-repo 基线
# patch -p1 -d /home/kokomi/kernel_work/android17-6.18/soc-repo < .../phase2c_soc_repo_si_core.patch

# 3) 构建（始终带 --host_jvm_args=-Xmx2g --lto=none --jobs=2 和内部头开关）
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_smcinvoke_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_qce50_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_qcedev-mod_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_qcrypto-msm_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_tz_log_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_tmecom-intf_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_hdcp_qseecom_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_qrng_dlkm \
  //vendor/qcom/opensource/securemsm-kernel:sun_perf_smmu_proxy_dlkm \
  //soc-repo:sun_perf/drivers/firmware/qcom/si_core/mem_object \
  //soc-repo:sun_perf/drivers/soc/qcom/sps/sps_drv

# 4) 打包与汇总
cd /home/kokomi/projects/k90kernel
bash out_phase2_boot/scripts/package_phase2c.sh normal
bash out_phase2_boot/scripts/package_phase2c.sh capture
bash out_phase2_boot/scripts/final_verification_phase2c.sh
```

Phase 2C 新增模块 TSV：`out_phase2_boot/evidence/p2c_new_modules.tsv`。`package_phase2c.sh` 会自动把 Phase 2B 的 15 个模块与 Phase 2C 的 10 个模块合并为 `p2c_extra.tsv` 后交给闭包脚本；抓日志版再追加 `k90_boot_dumper.ko`。
