# REDMI K90 (annibale) Android 17 / 6.18 Phase 2B 构建报告

生成日期：2026-12-15（本地构建环境时间）

## 1. 结论摘要

- **正常启动版（174 模块，无 dumper）**：`out_phase2_boot/vendor_boot_618_phase2b_avb.img`
  - 大小 `100663296` 字节（96 MiB）
  - SHA256 `cb7f951bc85b756efb025a73640b1d1997e2b1979490464fcab0e05cfd1bb8a5`
- **备用抓日志版（175 模块，dumper 第 1 行，cmdline `k90_boot_dumper.delay_sec=35`）**：`out_phase2_boot/vendor_boot_618_phase2b_capture_avb.img`
  - 大小 `100663296` 字节（96 MiB）
  - SHA256 `5615767c4b338a9a7e577cbc5ef4fdf8b9046401e08bd343f273f9dfc000a1f1`
- **模块闭包（两份镜像）**：`UNRESOLVED=0`、`CRC_MISMATCH=0`、`BAD_VERMAGIC=0`、`UNDEF_NO_VERSION=0`、`DUPLICATE_EXPORTS=0`。
- **AVB**：两份镜像均为 96 MiB hash footer、`Algorithm=NONE`、sha256、分区 `vendor_boot`、原厂 fingerprint prop，`avbtool verify_image` 通过。
- **DTB / bootconfig / cmdline**：原厂 DTB 逐字节一致；原厂 6 行 bootconfig + `androidboot.selinux=permissive`；原厂 ramoops cmdline 完整保留。
- **QEMU 烟雾测试（正常版 174 模块）**：`174 PASS / 0 FAIL / 0 kernel findings`，`VERDICT: PASS`。
- **TEE 组未能完整闭合**：`smcinvoke_dlkm`、`qce50_dlkm`、`qcedev-mod_dlkm`、`qcrypto-msm_dlkm`、`tz_log_dlkm`、`spcom`、`spss_utils` 在 6.18 AOSP 源码树中**没有源码**；stock 只有 6.6.57 预编译 `.ko`，vermagic 不兼容，不能直接加载。已纳入的 TEE 部分为基础层 `si_core_module`、`mem_object`、`qseecom_proxy`。**因此 keystore2 与 `/data` 挂载预计仍不能恢复**，详见第 7 节。
- **未连接设备、未 fastboot、未刷机**。

## 2. 交付物

| 交付物 | 路径 |
|---|---|
| 正常启动版 AVB | `out_phase2_boot/vendor_boot_618_phase2b_avb.img` |
| 抓日志版 AVB | `out_phase2_boot/vendor_boot_618_phase2b_capture_avb.img` |
| 正常版纯镜像 | `out_phase2_boot/vendor_boot_618_phase2b.img`（11026432 B / `41dd7a2feafc7a7f5536ecb8784a24646f65e8df2ef78db01bef2566663691c6`） |
| 抓日志版纯镜像 | `out_phase2_boot/vendor_boot_618_phase2b_capture.img`（11030528 B / `6c07e44cfa241b7f13d9d755c629378bcd22d78e0db7b8571d10eeca4503c91d`） |
| 新增模块清单（15 个） | `out_phase2_boot/evidence/p2b_new_modules.tsv` |
| 新增模块大小/SHA256 | `out_phase2_boot/phase2b/normal/evidence/p2b_new_modules_sha256.tsv` |
| 正常版闭包/模块证据 | `out_phase2_boot/phase2b/normal/evidence/` |
| 抓日志版闭包/模块证据 | `out_phase2_boot/phase2b/capture/evidence/` |
| 汇总校验 | `out_phase2_boot/phase2b/evidence/final_verification_phase2b.txt` |
| DTB compatible 核对 | `out_phase2_boot/phase2b/evidence/phase2b_dtb_compat.txt` |
| TEE 缺失项证据 | `out_phase2_boot/phase2b/evidence/phase2b_missing_modules.txt` |
| QEMU 日志 / 判定 | `out_phase2_boot/phase2b/normal/evidence/qemu_phase2b_174.log` / `qemu_phase2b_174_parse.txt` |
| 打包脚本 | `out_phase2_boot/scripts/package_phase2b.sh` |
| 闭包脚本 | `out_phase2_boot/scripts/phase2_module_closure.py` |

旧镜像均未覆盖：`vendor_boot_618_allinone_avb.img` 仍为 `ff8f1a451c9e187f0f60a4156808d6b96a7c7777d167cc3320a8399adba4d7b8`，`vendor_boot_618_allinone_capture_avb.img` 仍为 `db919ecf4c17490f086272cd6b0812209f1be4341821071c04d2aa1636889b69`。

## 3. 任务 A：新增模块编译结果

构建命令均遵守 `--host_jvm_args=-Xmx2g --lto=none --jobs=2`，并沿用 Phase 1 的 Kleaf 内部头开关：

```
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  <targets>
```

最终成功批次：`phase2b_batch6_rc.txt`（13 个目标，`BUILD_RC=0`）、`phase2b_msm_gpi_rc.txt`（`BUILD_RC=0`）、`phase2b_vadc_common_rc.txt`（`BUILD_RC=0`）。日志均在 `out_phase2_boot/evidence/build/`。

| 组 | 模块 | 目标 | 结果 | 大小 (B) | SHA256 |
|---|---|---|---|---:|---|
| NVMEM | `nvmem_qfprom.ko` | `//soc-repo:sun_perf/drivers/nvmem/nvmem_qfprom` | 已编入 | 29840 | `cb3627f72103f79af537d03d924c0b67076b2ac52db32af0a804b775df3a2cf9` |
| SMP2P | `smp2p.ko` | `//soc-repo:sun_perf/drivers/soc/qcom/smp2p` | 已编入 | 38568 | `2763d12747d9e20c37b92f7c052b5654662391cc2422625e2000a17a3186bc53` |
| SMP2P | `smp2p_sleepstate.ko` | `//soc-repo:sun_perf/drivers/soc/qcom/smp2p_sleepstate` | 已编入 | 15896 | `1dc6c78f0fe76f348cbc2f0accc84b2f43cc0035bf1db720cdcd0360e5b4601b` |
| SPMI pinctrl | `pinctrl-spmi-gpio.ko` | `//soc-repo:sun_perf/drivers/pinctrl/qcom/pinctrl-spmi-gpio` | 已编入 | 64904 | `df9c01a1d7dbe2cc7f8ccadf3daa131684afbc015250c3c3b6999a71bd1f4115` |
| SPMI pinctrl | `pinctrl-spmi-mpp.ko` | `//soc-repo:sun_perf/drivers/pinctrl/qcom/pinctrl-spmi-mpp` | 已编入（本板无 MPP 节点） | 36704 | `01fc68b1db3f7a8086b0071745af11dd3ef964c4e13878cca0f8747d968f36e9` |
| GENI | `i2c-msm-geni.ko` | `//soc-repo:sun_perf/drivers/i2c/busses/i2c-msm-geni` | 已编入 | 139176 | `e038a23d1d0c7dff4fb5821f283eb1dfde402b1cc0f25028421e36ef5d3af590` |
| GENI | `spi-msm-geni.ko` | `//soc-repo:sun_perf/drivers/spi/spi-msm-geni` | 已编入 | 122488 | `d330a7d9ea87eecd8b922b83bcc175b82879c901762755c1888703647fc3419a` |
| GENI 依赖 | `msm_gpi.ko` | `//soc-repo:sun_perf/drivers/dma/qcom/msm_gpi` | 已编入 | 158368 | `b89ef03a13ddb25e759ecb470ff4c4c16cf8003cbc33cac8e68425e204f21af4` |
| TEE 基础 | `qcom_spss.ko` | `//soc-repo:sun_perf/drivers/remoteproc/qcom_spss` | 已编入 | 45808 | `d7cda89a145efaf6973a76759bb31f401b5c1e686a5c5be2266de375e27cfef0` |
| TEE 基础 | `qseecom_proxy.ko` | `//soc-repo:sun_perf/drivers/misc/qseecom_proxy` | 已编入（仅函数代理） | 15568 | `0998bf4355809875dc44b10ef95587b7a3ac474efa9da77e9b3911bb3179c29d` |
| TEE 基础 | `si_core_module.ko` | `//soc-repo:sun_perf/drivers/firmware/qcom/si_core/si_core_module` | 已编入（无平台设备绑定） | 84256 | `2db75f9531bd16db75bc9d222a4147d9d9f4103406c439bfd622367ea31afa67` |
| TEE 基础 | `mem_object.ko` | `//soc-repo:sun_perf/drivers/firmware/qcom/si_core/mem_object` | 已编入 | 30944 | `0fc58002d29245034a6bf27f5b1f8af8e52ad5529aa75e39c7c5f93ee94a214f` |
| 可选 | `qcom-vadc-common.ko` | `//soc-repo:sun_perf/drivers/iio/adc/qcom-vadc-common` | 已编入（adc5-gen3 依赖） | 34440 | `3e586ad0f489cdacf8fd1aa88ab351e0948a2cb477f3b3f3a02a53cc06f0b1d3` |
| 可选 | `qcom-spmi-adc5-gen3.ko` | `//soc-repo:sun_perf/drivers/iio/adc/qcom-spmi-adc5-gen3` | 已编入 | 66664 | `5571e167f5852cb61fb90c545960f4650f98b2f28b64fb4524afbb12e9b15c0` |
| 可选 | `qcom-spmi-temp-alarm.ko` | `//soc-repo:sun_perf/drivers/thermal/qcom/qcom-spmi-temp-alarm` | 已编入 | 26920 | `64c70fc5586314a697d848c8a6c0b9f3f94df291f67cd32245d22d248fe616e9` |

未纳入：

- `qfprom-sys`：6.18 源码存在，但 `sun_perf.bzl` 未启用 `CONFIG_QCOM_QFPROM_SYS`，且原厂 DTB **没有** `qcom,qfprom-sys` 节点（`grep -c` = 0），非 GPU/Display 所必需。为它临时开启配置会触发整套 `sun_perf` 配置重建，本轮未纳入。已做的 6.18 `bin_attribute.read` const 适配保留在源码中，未完成最终编译验证。
- `pinctrl-spmi-mpp` 无 DT 节点（`grep -c mpp` = 0），模块可加载但无设备可绑定。

## 4. 6.18 API/构建适配（最小侵入）

| 文件 | 适配 | 原因 |
|---|---|---|
| `soc-repo/drivers/pinctrl/qcom/pinctrl-spmi-gpio.c` | `pmic_gpio_set` 由 `void` 改为 `int`，返回 `pmic_gpio_config_set()` 结果 | 6.18 `struct gpio_chip.set` 返回 `int` |
| `soc-repo/drivers/pinctrl/qcom/pinctrl-spmi-mpp.c` | `pmic_mpp_set` 由 `void` 改为 `int`，返回 `pmic_mpp_config_set()` 结果 | 同上 |
| `soc-repo/drivers/spi/spi-msm-geni.c` | `SPI_CS_CNT_MAX` → `SPI_DEVICE_CS_CNT_MAX` | 6.18 中宏已改名（4） |
| `soc-repo/drivers/soc/qcom/qfprom-sys.c` | `bin_attribute.read` 回调参数改为 `const struct bin_attribute *` | 6.18 sysfs 签名（该模块本轮未纳入） |

未修改最终 `configs/sun_perf.bzl`（没有新增配置项）；未改动内核公共代码；6.18 GKI Image 中未启用这些 QCOM 驱动（`k90_aarch64` 的 `.config` 中均为 `not set`），因此不存在与内置驱动的重复冲突。`qtee_shmbridge` 已包含在现有 `qcom-scm.ko` 中（DTB `qcom,tee-shared-memory-bridge` 节点可匹配）。

## 5. DTB compatible 核对

| 模块 | 原厂 DTB 节点/compatible | 驱动匹配结果 |
|---|---|---|
| `nvmem_qfprom` | `qfprom@221c8000` = `qcom,sun-qfprom`, `qcom,qfprom` | 匹配 `qcom,sun-qfprom`；解决 GPU `gpu_speed_bin` / Display `ssip_config` supplier |
| `smp2p` | 4 个节点，`compatible = qcom,smp2p` | 匹配；解决 ADSP/Modem/CDSP/SOCCP remoteproc 等待 `slave-kernel` |
| `smp2p_sleepstate` | 1 个 `qcom,smp2p-sleepstate` 节点 | 匹配 |
| `pinctrl-spmi-gpio` | `qcom,pm8550-gpio` | 匹配；解决 gpio_keys / dwc3 的 pinctrl supplier |
| `pinctrl-spmi-mpp` | 无 MPP 节点 | 无设备节点可绑定；模块可加载但处于空闲状态 |
| `i2c-msm-geni` | 24 个 `qcom,i2c-geni` 节点 | 匹配；覆盖触摸/板载 I2C |
| `spi-msm-geni` | 14 个 `qcom,spi-geni` 节点 | 匹配 |
| `qcom_spss` | `remoteproc-spss@1880000` = `qcom,sun-spss-pas` | 匹配 |
| `qcom-spmi-adc5-gen3` | `compatible = qcom,spmi-adc5-gen3`（1 个） | 匹配 |
| `qcom-spmi-temp-alarm` | `compatible = qcom,spmi-temp-alarm`（17 个） | 匹配 |
| `mem_object` | `compatible = qcom,mem-object` | 匹配 |
| `si_core_module` | 无 `of_match`，无平台设备 | 仅函数库；DTB `qcom,smcinvoke` 节点没有驱动绑定，这是 `smcinvoke_dlkm` 缺失的直接证据 |
| `qseecom_proxy` | 无 `of_match` / platform driver / misc device | 仅导出 `qseecom_*` 代理函数；**不创建 `/dev/qseecom`** |
| `msm_gpi`、`qcom-vadc-common` | 无 DT 节点 | 库/依赖模块 |

原始核对输出见 `phase2b_dtb_compat.txt`。

## 6. 任务 B/C：合体打包、闭包与 QEMU

### 6.1 正常启动版（174 模块）

- `modules=174`（phase1 109 + phase2 50 + extra 15）
- `modules.load` 174 行；`k90_boot_dumper.ko` 不存在、未列出；首行 `boottime.ko`
- 闭包：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`
- AVB verify：footer 与 NONE vbmeta 结构验证通过，sha256 hash 验证通过
- DTB cmp、bootconfig cmp、vendor ramdisk hash verify、pure 与 AVB 前缀 cmp 全部 PASS
- 新增 15 个模块均 `present` 且在 `modules.load` 中

### 6.2 备用抓日志版（175 模块）

- `modules=175`（159 + 15 + `k90_boot_dumper.ko`）
- `modules.load` 第 1 行为 `k90_boot_dumper.ko`（仅 1 次）
- `vendor_cmdline` 在原厂字段与 ramoops 参数后追加 `k90_boot_dumper.delay_sec=35`
- 闭包指标同样全 0；AVB、DTB、bootconfig、ramdisk 校验全部 PASS
- `k90_boot_dumper.ko` 仍为 14120 B / `0bdcb5996b3f49f4d5464acd640f79e47ab7a3aaf6be7db5e933ee2e56e77299`

### 6.3 QEMU 烟雾测试

使用 `test_env/qemu_618/run_qemu_smoke.sh`，正常版 174 模块目录和 `modules.load`：

```
run_qemu_smoke.sh --image /home/kokomi/kernel_work/dist_android17_618/Image \
  --ko-dir out_phase2_boot/phase2b/normal/work/modules \
  --load-order out_phase2_boot/phase2b/normal/work/modules/modules.load \
  --timeout 90 --mem 512 --log out_phase2_boot/phase2b/normal/evidence/qemu_phase2b_174.log
```

结果：

```
Smoke completed : True
Modules PASS    : 174
Modules FAIL    : 0
Kernel findings : 0
VERDICT: PASS
```

## 7. TEE / KeyMint / FBE 缺口（重要阻塞）

### 7.1 已编入的 TEE 基础模块

`si_core_module.ko`（SI-CORE / QTEE 内核通信，`CONFIG_QCOM_SI_CORE`）、`mem_object.ko`（`qcom,mem-object`）、`qseecom_proxy.ko`、`qcom_spss.ko`。这些模块只提供基础/代理能力，没有创建 `/dev/smcinvoke` 或 `/dev/qseecom`。

### 7.2 6.18 源码树中缺失、无法重编的模块

已在 6.18 AOSP（`common`、`soc-repo`、`vendor`、`qcom`）和 stock 6.6 源码树中搜索 `smcinvoke*.c`、`qce50*.c`、`qcedev*.c`、`qcrypto*.c`、`spcom*.c`、`tz_log*.c`：**均无源码**（`phase2b_missing_modules.txt`）。stock `vendor_dlkm` 中这些 `.ko` 存在，但 vermagic 为 `6.6.57`（`android15-8` 或 `4k-g285...`），不能加载到 6.18。

| 缺失模块 | 6.18 源码 | stock 6.6 | 影响 |
|---|---|---|---|
| `smcinvoke_dlkm.ko` | 无 | 有 | DTB `qcom,smcinvoke` 节点无驱动绑定；**无 `/dev/smcinvoke`**，keystore2 不可用 |
| `qce50_dlkm.ko` | 无 | 有 | QCE 硬件加密引擎不可用 |
| `qcedev-mod_dlkm.ko` | 无 | 有 | `/dev/qcedev` 不可用；FBE 加密通道缺失 |
| `qcrypto-msm_dlkm.ko` | 无 | 有 | qcrypto 算法/设备缺失 |
| `tz_log_dlkm.ko` | 无 | 有 | TZ 日志不采集（非挂载必需） |
| `spcom.ko` | 无 | 有 | SPSS/ADSP 共享内存 IPC 能力缺失 |
| `spss_utils.ko` | 无 | 有 | DTB `qcom,spss-utils` 节点无驱动；SPSS 固件控制/sysfs 缺失，可能影响 `qcom_spss` 固件加载 |

另外：stock `vendor_dlkm` 中**没有** `qseecom_dlkm.ko`，只有 `qseecom_proxy.ko`；而 6.18 的 `qseecom_proxy.c` 只是函数代理（无 misc 设备/平台驱动），所以 `/dev/qseecom` 的真实提供者同样缺失。`qseecom_proxy` 本身加载无害，但无法代表 keystore2 的 qseecom 通道。

### 7.3 对启动的影响

- 本轮已补齐：QFPROM（GPU/Display supplier）、SMP2P（四个 remoteproc 及 PMIC GLINK/UCSI 链路）、SPMI GPIO（gpio_keys/dwc3）、GENI I2C/SPI（触摸总线）、TEE 基础层。
- **未补齐**：`smcinvoke_dlkm` 及 QCE/qcedev/qcrypto/spcom/spss_utils。由于 `/dev/smcinvoke`（以及 `/dev/qseecom`）仍不存在，**keystore2 仍无法启动，`/data` 挂载仍可能停在 vold 等待**。这属于源码层面的缺口，不能通过编译参数或模块顺序解决。
- 需要提供 6.18 版本的上述 TEE 模块源码（高通 CodeLinaro / 厂商 BSP），或提供与 6.18.39-android17-6-maybe-dirty-4k 完全匹配的预编译模块，才能闭合该组。

## 8. 复现步骤

```bash
# 1) 构建 15 个新模块（带 Phase 1 的内部头开关）
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //soc-repo:sun_perf/drivers/nvmem/nvmem_qfprom \
  //soc-repo:sun_perf/drivers/soc/qcom/smp2p \
  //soc-repo:sun_perf/drivers/soc/qcom/smp2p_sleepstate \
  //soc-repo:sun_perf/drivers/pinctrl/qcom/pinctrl-spmi-gpio \
  //soc-repo:sun_perf/drivers/pinctrl/qcom/pinctrl-spmi-mpp \
  //soc-repo:sun_perf/drivers/i2c/busses/i2c-msm-geni \
  //soc-repo:sun_perf/drivers/spi/spi-msm-geni \
  //soc-repo:sun_perf/drivers/dma/qcom/msm_gpi \
  //soc-repo:sun_perf/drivers/remoteproc/qcom_spss \
  //soc-repo:sun_perf/drivers/misc/qseecom_proxy \
  //soc-repo:sun_perf/drivers/iio/adc/qcom-vadc-common \
  //soc-repo:sun_perf/drivers/iio/adc/qcom-spmi-adc5-gen3 \
  //soc-repo:sun_perf/drivers/thermal/qcom/qcom-spmi-temp-alarm \
  //soc-repo:sun_perf/drivers/firmware/qcom/si_core/si_core_module \
  //soc-repo:sun_perf/drivers/firmware/qcom/si_core/mem_object

# 2) 打两个镜像
cd /home/kokomi/projects/k90kernel
bash out_phase2_boot/scripts/package_phase2b.sh normal
bash out_phase2_boot/scripts/package_phase2b.sh capture
```

## 9. 风险与后续

- TEE 缺口是当前最高优先级阻塞，需先补齐 6.18 的 `smcinvoke_dlkm`、`qce50_dlkm`、`qcedev-mod_dlkm`、`qcrypto-msm_dlkm`、`spcom`、`spss_utils`、以及 `/dev/qseecom` 提供者。
- `qcom_spss` 已加载，但 `spss_utils` 缺失可能影响 SPSS 固件启动；若 SPSS/QSEE 仍异常，需优先核对。
- `qseecom_proxy`、`si_core_module` 的加载不代表 TEE 可用。
- 本轮只做了离线构建、闭包校验与 QEMU 加载验证；未做真机验证，未连接设备。
- 修复后的 `pinctrl-spmi-gpio`、`pinctrl-spmi-mpp`、`spi-msm-geni` 属于源码级 API 适配，需真机确认 probe。

