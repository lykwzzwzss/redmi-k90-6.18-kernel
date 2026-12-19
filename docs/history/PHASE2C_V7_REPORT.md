# Phase 2C-v7 纯重打包报告

## 1. 结论

Phase 2C-v7 已完成，全程离线，未连接设备，未执行 fastboot/adb，未刷机；本轮未调用 Bazel、未编译任何源码或模块，仅复用 v6 已有 `.ko` 产物并重新打包。

已将 `/vendor/firmware_mnt` 固件依赖的两个叶节点模块 `qcom_q6v5_pas.ko`、`goodix_core.ko` 从第一阶段 vendor_boot 移至第二阶段 vendor_dlkm，使 stock `init.qti.kernel.rc` 能先写入 `force_sysfs_fallback=1`，再由 vendor_modprobe 加载这两个模块。v1-v6 镜像均未覆盖；v6 的 fstab、7 行 permissive bootconfig、原厂 DTB、96 MiB AVB Algorithm=NONE footer 全部沿用。

最终校验：`PHASE2C_FINAL_VERIFICATION_V7=PASS`。

## 2. 根因与拆分依据

- v6 的 95s 日志显示：`eud.ko` 与 `dwc3-msm.ko` 修复已经生效，`a600000.ssusb` 在约 1.322s 完成 probe，但 USB 数据角色仍等待 `ucsi_qti_glink`/ADSP `pmic_glink` 下发 `USB_ROLE_DEVICE` 后才创建 `a600000.dwc3`。
- 同一日志中，约 1.13s 出现 `adsp.mdt`、`cdsp.mdt`、`soccp.mbn` 的 `Direct firmware load ... failed with error -2`，随后 `goodix_cfg_group_annibale.bin`、`goodix_firmware_annibale.bin` 同样 `-2`；这些失败发生在 `force_sysfs_fallback` 被置 1 与 ueventd 可用之前。
- 这两个模块在 v6 的 vendor_boot 中由第一阶段加载，过早触发固件请求；`modules.dep` 中没有任何模块反向依赖 `qcom_q6v5_pas.ko` 或 `goodix_core.ko`，因此适合作为叶节点后移。
- v7 将二者从 vendor_boot 移除；vendor_boot 保留它们的全部前置依赖，vendor_dlkm 仅在这两个模块及其 `k90_dlkm_ready.ko` 前置加载后加载。

## 3. 本轮变更

### 3.1 vendor_boot 拆分

- normal：185 -> **183** 个模块；capture：186 -> **184** 个模块。
- 两镜像均移除 `qcom_q6v5_pas.ko`、`goodix_core.ko`；其余模块哈希与 v6 逐项一致。
- 重新生成 `modules.load`、`modules.load.recovery`、`modules.dep`、`modules.alias`、`modules.softdep`，仅保留 183/184 个模块内部依赖；无任何残留的已移除模块路径或 alias/softdep 引用。
- `eud.ko` 仍在 `dwc3-msm.ko` 之前：normal 第 58 / 178 行，capture 第 59 / 179 行。capture 仍以 `k90_boot_dumper.ko` 为首行，cmdline 保留 `k90_boot_dumper.delay_sec=95`。
- 继续使用 v6 的 `fstab.qcom`（相对 stock 仅第 75、76 行 vendor_dlkm 去掉 `,avb=vbmeta`）、v6 的 7 行 bootconfig（末行 `androidboot.selinux=permissive`）、原厂 DTB。

### 3.2 新增第二阶段 vendor_dlkm

- 镜像为纯 EROFS（无 AVB footer），路径 `/lib/modules/` 下仅包含：
  - `k90_dlkm_ready.ko`（SHA256 `dc0ba0eddea238aff6f6fc6016869af4f06f25e723555b40e3353f86d785e0ab`）
  - `qcom_q6v5_pas.ko`（SHA256 `c5ca5f2588153be3813e8fc906f2074d44a6625f208d6f854d2a0fca6940bc41`）
  - `goodix_core.ko`（SHA256 `2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c`）
- `modules.load` 严格 3 行顺序：

  ```text
  k90_dlkm_ready.ko
  qcom_q6v5_pas.ko
  goodix_core.ko
  ```

- `modules.dep` 严格为 `k90_dlkm_ready.ko:`、`qcom_q6v5_pas.ko:`、`goodix_core.ko:`，冒号后为空，避免 Android modprobe 追到 vendor_boot 中的跨分区 .ko 路径。
- `modules.alias` 仅保留三个目录内模块的 172 条 alias；`modules.softdep` 仅保留头注释、无跨模块项。
- 使用 stock `vendor_dlkm_fs_config` / `vendor_dlkm_file_contexts` 生成，镜像内 7 个文件均为 `0644`、`0:0`、SELinux `u:object_r:vendor_file:s0`；EROFS 参数继续使用 v5 规范：lz4hc、4096 字节块、UUID `dcb3819c-a714-58d0-b489-c9bffff30c3f`、时间戳 2009-01-01 08:00:00。

## 4. 三份交付镜像

| 镜像 | 大小 | SHA256 |
|---|---:|---|
| `out_phase2_boot/vendor_boot_618_phase2c_v7_avb.img` | 100,663,296 | `eb76c88341449a8dcc2389a4ee91ec2a59fc396e193645a101b588760d95380f` |
| `out_phase2_boot/vendor_boot_618_phase2c_v7_capture_avb.img` | 100,663,296 | `03c9ecafa25669675653e0bc430ab81bc6620d4ef82451645765eda0deb4624a` |
| `out_phase2_boot/vendor_dlkm_618_v7.img` | 270,336 | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb` |

两份 vendor_boot 均为 96 MiB、Algorithm=NONE / sha256 AVB footer；vendor_dlkm 为纯 EROFS，不附带 AVB footer。

## 5. 离线校验结果

### 5.1 镜像与打包约束

- `vendor_boot` normal/capture AVB `verify_image` 均 PASS：NONE vbmeta + vendor_boot sha256 均验证成功。
- 镜像中 DTB 与 stock DTB `cmp` 逐字节一致。
- 镜像中 fstab、bootconfig 与 v6 `cmp` 一致；bootconfig 7 行，末行 permissive。
- 打包前后 v5、v6 镜像及 `vendor_dlkm_618_min.img` 的 SHA256 全部保持原值，未覆盖旧镜像。
- vendor_dlkm 通过 `fsck.erofs`，解包后 7 个文件与打包源文件 SHA256 完全一致；3 个 `.ko` 哈希与 v6 复用产物一致。
- 通过 EROFS 原始 xattr 解析确认 7 个文件的 `security.selinux` 均为 `u:object_r:vendor_file:s0`；7 个 inode 均为 `0644`、`0:0`、共享 xattr 16 字节。

### 5.2 模块闭包

- 合并集合：vendor_boot 183 + vendor_dlkm 3 = **186**，集合与 SHA256 完全等于 `v6 normal 185 + k90_dlkm_ready.ko`；capture 合并 184 + 3 = 187，亦等于 `v6 capture 186 + k90`。
- 合并集合 ELF 闭包：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`。
- vendor_boot 183 模块自身独立 ELF 闭包：`UNRESOLVED=0 CRC_MISMATCH=0 BAD_VERMAGIC=0 UNDEF_NO_VERSION=0 DUPLICATE_EXPORTS=0`，且闭包模块集合与镜像 payload 100% 一致。
- 与 v6 的模块差量：normal 仅删除 `qcom_q6v5_pas.ko`、`goodix_core.ko`，其余 183 个哈希不变；capture 仅删除同样两个，其余 184 个哈希不变。

### 5.3 QEMU

- test_env 6.18 QEMU smoke（normal，183 模块）：
  - `Smoke completed : True`
  - `Modules PASS : 183`
  - `Modules FAIL : 0`
  - `Kernel findings : 0`
  - `VERDICT: PASS`

## 6. 残余风险与真机检查项

本轮未做真机验证。下一次启动应重点确认：

1. `force_sysfs_fallback=1` 在 vendor_modprobe 前成功写入，且 `/vendor_dlkm` 已挂载。
2. `vendor_modprobe` 不再因跨分区依赖路径报错，三条 `k90_dlkm_ready.ko` / `qcom_q6v5_pas.ko` / `goodix_core.ko` 加载成功。
3. `qcom_q6v5_pas` 加载后不再出现 `adsp.mdt`、`cdsp.mdt`、`soccp.mbn` 的 `-2`；`goodix_core` 的 `goodix_cfg_group_annibale.bin` / `goodix_firmware_annibale.bin` 不再 `-2`。
4. ADSP/SOCCP 起来后，检查 `pmic_glink` -> `ucsi_qti_glink` -> USB_ROLE_DEVICE -> `a600000.dwc3`，以及 ADB 是否上线；同时确认 `eud.ko` 仍先于 `dwc3-msm.ko` 加载。

若出现 `vendor_dlkm` 挂载或 modprobe 新问题，应回到本轮新增的 vendor_dlkm 镜像与 `vendor_modprobe` 日志定位；本轮未改动任何驱动源码或 `eud.c`。

## 7. 复现与证据

- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v7.sh`
- 最终校验脚本：`out_phase2_boot/scripts/final_verification_phase2c_v7.sh`
- EROFS SELinux xattr 校验器：`out_phase2_boot/scripts/erofs_selinux_check.py`
- 打包日志：`out_phase2_boot/phase2c_v7_package.log`
- 最终校验：`final_verification_phase2c_v7.txt` 与 `out_phase2_boot/phase2c_v7/evidence/final_verification_phase2c_v7.txt`
- 证据目录：`out_phase2_boot/phase2c_v7/evidence/`、`out_phase2_boot/phase2c_v7/{normal,capture,vendor_dlkm}/evidence/`
- QEMU 日志：`out_phase2_boot/phase2c_v7/evidence/qemu_phase2c_v7_183.log`
