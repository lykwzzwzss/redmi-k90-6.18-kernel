# Phase 2C-v2 修复报告：msm_kgsl UBWC ERR_PTR 判空

- 日期：2026-12-15
- 约束：全程离线；**未连接设备、未执行 fastboot、未刷机**。
- 结论：按真机 `rawdump_phase2c.txt` 的崩溃点完成源码修复，只重编 `msm_kgsl.ko`，并生成两份 Phase 2C-v2 96 MiB AVB 镜像；旧 v1 镜像保留。v2 尚未上机验证。

## 1. 真机日志证据与根因

日志：`out_phase2_boot/phase2c/rawdump_phase2c.txt`（摘录见 `out_phase2_boot/phase2c_v2/evidence/rawdump_phase2c_fix_evidence.txt`）。

### 1.1 smcinvoke 已与真机 QTEE 握手成功

- `0.699063s` 加载 `smcinvoke_dlkm.ko`，`0.703172s` 加载完成。
- `0.713604s` 至 `0.714824s`：`root`（op 5）、`qtee-2`（op 0）、`qtee-3`（op 1）三次 `do_invoke` 全部 `returned with 0`。
- 这是 v1 镜像的真机日志；v2 仅替换 `msm_kgsl.ko`，`smcinvoke_dlkm.ko` 字节未变，但 v2 自身尚未重新上机。

### 1.2 msm_kgsl 崩溃

- `1.171888s`（CPU6，`init`）：`Unable to handle kernel paging request at virtual address ffffffffffffffa1`；`1.171916s` Oops。
- `pc : adreno_init_ubwc+0x20/0x22c [msm_kgsl]`，`x8 = ffffffffffffffa1`；调用栈：`adreno_init_ubwc` → `adreno_device_probe` → `gen8_probe_common` → `gen8_hwsched_probe` → `adreno_bind` → `adreno_probe`。
- 机器为 `Annibale based on SM8750`，走 gen8 GPU 路径。
- 根因：当前构建中 `qcom_ubwc_config_get_data()` 走 `include/linux/soc/qcom/ubwc.h` 的未启用配置 stub，返回 `ERR_PTR(-EOPNOTSUPP)`（地址即 `...ffa1`）；旧 `kgsl/adreno.c:2067` 使用 `cfg ? cfg->ubwc_enc_version >> 28 : ...`，只判 NULL 不判 `ERR_PTR`，直接解引用该错误指针。
- 旧 `.ko` 反汇编在函数入口执行 `mov x8, #0xffffffffffffffa1; ldr w9, [x8]`，与崩溃地址和 pc 完全对应；新 `.ko` 不再加载 `-95`，而是先清零 `ubwc_cfg_data` 后读取 `gpucore->ubwc_mode`（legacy 路径）。对比见 `out_phase2_boot/phase2c_v2/evidence/kgsl_adreno_init_ubwc_disasm_before_after.txt`。

## 2. 修复内容与全仓排查

### 2.1 补丁

补丁文件：`out_phase2_boot/phase2c_v2/evidence/phase2c_v2_kgsl_ubwc_err_ptr.patch`
SHA256：`69a3e63f6f7065772ca318f56ff6d10a8c31fafe0db29f72ccd96f33b4e79f44`

修改文件（均在 `kgsl/`，只影响 `msm_kgsl.ko`）：

| 文件 | 修改 |
|---|---|
| `kgsl/adreno.c` | `adreno_init_ubwc()` 将 `cfg ?` 改为 `!IS_ERR_OR_NULL(cfg)`；回退 legacy 时显式 `adreno_dev->ubwc_cfg_data = NULL`；`adreno_init_mal()` 的 7.1+ 分支同样改为 `!IS_ERR_OR_NULL(cfg)` |
| `kgsl/adreno_a6xx.c` | `a6xx_calc_ubwc_config()` 的 7.3+ 与 6.17+ 两个分支，`if (!cfg)` 改为 `if (IS_ERR_OR_NULL(cfg))` |
| `kgsl/adreno_gen7.c` | `gen7_calc_ubwc_config()` 的 6.17+ 分支改为 `IS_ERR_OR_NULL(cfg)` |
| `kgsl/adreno_gen8.c` | `gen8_calc_ubwc_config()` 的 6.19+ 分支改为 `IS_ERR_OR_NULL(cfg)`（6.18 走 `#else` legacy，修改作为同类防御） |

修复后的行为：`cfg` 为 NULL 或 `ERR_PTR` 时，`adreno_init_ubwc()` 不读取 `cfg`，走 `adreno_init_ubwc_legacy()`；`ubwc_cfg_data` 保持/清为 NULL，后续 `a6xx/gen7/gen8` 的 calc 函数若遇到 NULL 继续走 legacy；`adreno_init_mal()` 同样不会解引用错误指针（该分支在当前 6.18 不编译，6.18 直接走 `adreno_init_mal_legacy()`）。

### 2.2 `qcom_ubwc_config_get_data()` / `ubwc_cfg_data` 全仓排查

检索范围为整个 `/home/kokomi/kernel_work/android17-6.18`（含 `kgsl/` 与 `common/drivers/gpu/drm/msm` 显示/DRM 目录）。调用点与使用点结论：

| 位置 | 用法 | 结论 |
|---|---|---|
| `kgsl/adreno.c` | `qcom_ubwc_config_get_data()` + `adreno_dev->ubwc_cfg_data` | 已修复，错误指针走 legacy |
| `kgsl/adreno_a6xx.c` | `ubwc_cfg_data`（2 个 calc 分支） | 已改为 `IS_ERR_OR_NULL` 回退 legacy |
| `kgsl/adreno_gen7.c` | `ubwc_cfg_data` | 已改为 `IS_ERR_OR_NULL` 回退 legacy |
| `kgsl/adreno_gen8.c` | `ubwc_cfg_data` | 已改为 `IS_ERR_OR_NULL` 回退 legacy（6.19+ 分支） |
| `common/drivers/gpu/drm/msm/msm_mdss.c:411` | `mdss_data = qcom_ubwc_config_get_data()` | `IS_ERR()` 后直接向上返回错误；不会解引用 ERR_PTR；无 legacy 回退 |
| `common/drivers/gpu/drm/msm/disp/dpu1/dpu_kms.c:1192` | `dpu_kms->mdss = qcom_ubwc_config_get_data()` | `IS_ERR()` + NULL 检查后返回错误；不会解引用；无 legacy 回退 |
| `common/drivers/gpu/drm/msm/adreno/a5xx_gpu.c:1797` | `common_cfg = qcom_ubwc_config_get_data()` | `IS_ERR()` 后 `ERR_CAST` 返回；不会解引用；无 legacy 回退 |
| `common/drivers/gpu/drm/msm/adreno/a6xx_gpu.c:708` | `common_cfg = qcom_ubwc_config_get_data()` | `IS_ERR()` 后返回错误；不会解引用；无 legacy 回退 |
| `common/include/linux/soc/qcom/ubwc.h:60` | 配置未启用时的 stub | 返回 `ERR_PTR(-EOPNOTSUPP)`，是本次 `-95` 的来源；本轮未改 provider/config |

未发现其他 `qcom_ubwc_config_get_data()` 调用点；`ubwc_cfg_data` 的其余引用仅出现在上述文件及 `adreno.h` 的结构体/注释。DRM 内部字段（`mdss_data`/`mdss`）会先接收返回值，但紧接着用 `IS_ERR` 判错并在解引用前返回错误。

**注意**：DRM/display 调用点虽不会解引用 `ERR_PTR`，但没有 KGSL 的 legacy 回退；在 `CONFIG_QCOM_UBWC_CONFIG` 仍不可用时，显示相关 probe 可能直接返回错误。本轮按“仅重编 msm_kgsl.ko”的要求未重建 `msm_drm.ko` 等模块，未修改 display 代码。

当前构建未启用 UBWC provider（stub 生效，`.config` 中未见 `CONFIG_QCOM_UBWC_CONFIG`），因此 v2 在 K90 上会使用 KGSL legacy UBWC 参数；修复目标是避免错误指针导致 Oops。

## 3. 构建

仅构建 `//kgsl:sun_perf_msm_kgsl`，没有清理或重建其他模块：

```bash
cd /home/kokomi/kernel_work/android17-6.18
timeout 600 tools/bazel --host_jvm_args=-Xmx2g build //kgsl:sun_perf_msm_kgsl \
  --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group
```

说明：`--host_jvm_args=-Xmx2g` 是 Bazel startup 参数，必须放在 `build` 之前；`--lto=none`、`--jobs=2` 与项目既有的两个 DDK unsafe-header 参数放在 `build` 之后。构建过程保留了两份未完成的尝试日志：`phase2c_v2_kgsl_build_attempt1.log`（缺少 DDK 头参数导致 `debug-regulator` 缺头文件）与 `phase2c_v2_kgsl_build_attempt2_cancelled.log`（工具超时取消）；最终成功日志：`out_phase2_boot/evidence/build/phase2c_v2_kgsl_build.log`。

```text
Target //kgsl:sun_perf_msm_kgsl up-to-date:
  bazel-bin/kgsl/sun_perf_msm_kgsl/msm_kgsl.ko
INFO: Build completed successfully, 4 total actions
```

模块哈希：

| 版本 | 大小 | SHA256 |
|---|---|---|
| v1 `msm_kgsl.ko` | 3398296 B | `1dd78ec99062b57ce834a355d64900b5b2f49ca7b9bfcd5e29e94401b72cd7f2` |
| v2 `msm_kgsl.ko` | 3398296 B | `5e2ef92b1be19ea44b3555a64690e9d13760689fd2edf667bbe4d41f26f5955f` |

打包后逐模块比较：normal 184 与 capture 185 均 `changed=1 added=0 removed=0`，唯一变化是 `msm_kgsl.ko`。证据：`out_phase2_boot/phase2c_v2/evidence/module_diff_vs_v1.txt`。

## 4. v2 镜像与验证

### 4.1 新镜像（均为 96 MiB = 100663296 B，AVB Algorithm NONE、sha256）

| 变体 | 模块数 | AVB 镜像 | 大小 | SHA256 |
|---|---|---|---|---|
| 正常启动版 | 184 | `out_phase2_boot/vendor_boot_618_phase2c_v2_avb.img` | 100663296 B | `3364524f54212c7e53315d1c267ec4deac29cb956f8a5fa7f7b0a3ea41711c7d` |
| 抓日志版 | 185 | `out_phase2_boot/vendor_boot_618_phase2c_v2_capture_avb.img` | 100663296 B | `515fd553bb5a2ddba3b30b853d0a6dbf2ceb0efa9789d79b6c36dbaa5b98be52` |

未带 AVB 的 raw 镜像同时保留：

- `vendor_boot_618_phase2c_v2.img`（11563008 B，SHA256 `6d28e9a3cb86a31c40b1a9525758196aa89dff3624f3d99df9066103e6329a07`）
- `vendor_boot_618_phase2c_v2_capture.img`（11567104 B，SHA256 `e0f077893acc1e16168d08012613bfb90341c490a68f40f15ac953aeaff0bd57`）

旧 v1 镜像未被覆盖：

- `vendor_boot_618_phase2c_avb.img`：`466638d43acd1ecff1660fe6d50a44efc22b0877aa4c76366bd15fa256202af0`
- `vendor_boot_618_phase2c_capture_avb.img`：`7f282badc5b7ed0b67ff912c71d64dd46f44bf024019c1152ffdee1abb16f94d`

### 4.2 校验结果

- 闭包（normal / capture）：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
- AVB `verify_image`：normal 与 capture 均 `Successfully verified footer and NONE vbmeta struct`，并验证 11563008/11567104 B 的 sha256 hash。
- AVB 信息：96 MiB、`Algorithm: NONE`、`sha256`、`vendor_boot`，fingerprint 保持 `Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`。
- normal：184 模块，`modules.load` 首行 `boottime.ko`，不含 dumper；capture：185 模块，首行 `k90_boot_dumper.ko` 且只出现 1 次，cmdline 含 `k90_boot_dumper.delay_sec=35`。
- 两份镜像 bootconfig 均为 7 行，末行 `androidboot.selinux=permissive`。
- QEMU 正常版 smoke：`Smoke completed: True`，`Modules PASS: 184`，`Modules FAIL: 0`，`Kernel findings: 0`，`VERDICT: PASS`；`msm_kgsl.ko` 加载判定 `PASS`。

QEMU 回归的边界：QEMU `virt` 没有 K90 的 GPU/UBWC provider 节点，不会执行 `adreno_init_ubwc()`，因此 v2 的这次 QEMU 测试只证明 184 模块加载闭包与既有 smoke 行为正常，**不能替代上机验证 `adreno_init_ubwc` 修复**。

证据文件：

- `out_phase2_boot/phase2c_v2/normal/evidence/`、`.../capture/evidence/`：closure、AVB verify/info、bootconfig、模块清单、校验日志。
- `out_phase2_boot/phase2c_v2/normal/evidence/qemu_phase2c_v2_184.log` 与 `qemu_phase2c_v2_184.run.txt`。
- 汇总记录：`final_verification_phase2c_v2.txt`（根目录与 `out_phase2_boot/phase2c_v2/evidence/` 各一份）。
- 打包日志：`out_phase2_boot/evidence/build/phase2c_v2_package_normal.log`、`phase2c_v2_package_capture.log`。

## 5. 残余风险与未验证项

1. **修复后未上机验证**：本轮禁止连接设备；v2 在 K90 上是否顺利通过 `adreno_init_ubwc` 并继续 `gen8_hwsched_probe`，需要下一次上机确认。
2. **display/DRM 无 legacy 回退**：`msm_mdss`/`dpu_kms`/DRM adreno 调用点已有 `IS_ERR` 判错、不会解引用错误指针，但在无 UBWC provider 时可能令显示 probe 失败；本轮按限定只重编 `msm_kgsl.ko`，未重建这些模块。
3. **UBWC provider 仍未启用**：v2 走 legacy UBWC 参数；若后续希望使用 `qcom_ubwc_cfg_data` 数据，需要单独评估启用 `CONFIG_QCOM_UBWC_CONFIG` / 设备树根 compatible 匹配，并重建相应模块。
4. **其他 Phase 2C 风险不变**：`/dev/qseecom` 缺失、`spcom`/`spss_utils` 缺源码、`qcrypto`/`qrng` 当前 DTB 无匹配节点、`tz_log` LEND 语义需真机验证。
5. **smcinvoke**：v1 真机日志已显示握手返回 0；v2 未重新上机。

## 6. 交付与下一步

- 修复补丁：`out_phase2_boot/phase2c_v2/evidence/phase2c_v2_kgsl_ubwc_err_ptr.patch`。
- 新镜像（两份）：见 4.1。
- 下一步：请审查本报告与补丁；审查通过后如需上机，使用 v2 正常版镜像验证 GPU probe 与显示路径。本轮未执行任何设备操作，现已停止等待审查。
