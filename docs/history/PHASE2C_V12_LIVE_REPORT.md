# Phase 2C-v12 live 报告：非 root 只读 `/proc/k90_kmsg` 日志导出模块

日期：2026-12-16  
项目目录：`/home/kokomi/projects/k90kernel`  
6.18 构建树：`/home/kokomi/kernel_work/android17-6.18`  
目标：在 v12 187 模块基础上只追加 `k90_kmsg_ro.ko`，提供 root 之外的 UID 2000 可直接读取的只读内核日志接口 `/proc/k90_kmsg`，从而让开机后的 live dmesg 采集不再依赖 95 秒 capture panic 流程。

> **范围声明**：本阶段全程离线。没有连接设备，没有运行 `adb`/`fastboot`，没有刷机。所有结论来自 Module.symvers 审计、离线构建、闭包/AVB/镜像解包分析和 QEMU 6.18 实测。**新镜像尚未在真机上验证；真机的 14 秒时序、adb shell 与 SELinux 尚未测试。本轮结束即停止，等待审查。**

## 1. 结论摘要

- 6.18 `Module.symvers` 已导出首选路径的全部符号：`kmsg_dump_rewind`、`kmsg_dump_get_line`、`kmsg_dump_get_buffer`（EXPORT_SYMBOL_GPL），以及 `proc_create`、`proc_remove`、`seq_open`、`seq_read`、`seq_release`、`seq_lseek`、`seq_write`（EXPORT_SYMBOL）。因此采用 **kmsg_dump + procfs + seq_file** 首选实现，没有使用 `register_console` 后备环形缓冲区。
- 新增 `k90/stubs/k90_kmsg_ro.c` 与 Bazel target `//k90/stubs:k90_kmsg_ro`。模块大小 16520 字节，SHA256 `03a5a51a350d7e5d495be18c9e1792dcb956fde704fe730071d2991b5ac973f3`；`.modinfo` 为 `license=GPL`、`depends=`，无新增模块依赖。
- `/proc/k90_kmsg` 以 `proc_create("k90_kmsg", 0444, NULL, ...)` 创建；只实现 open/read/lseek/release，不实现 write；模块退出时 `proc_remove()`。每次 open 使用独立 `kmsg_dump_iter`，从 printk 环中最早保留的记录开始顺序读出到当前最新记录。
- 新镜像 `/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v12_live_avb.img`：96 MiB，AVB `Algorithm=NONE`，SHA256 `365f59e95d7278d5825bb2d0a55f35a2a012c936245e4e9248ace4303244d308`。共 188 个模块，`k90_kmsg_ro.ko` 在 `modules.load` 第一行；相对 v12 仅追加该模块，并同步到 `modules.load.recovery`、`modules.dep`；`modules.alias`/`modules.softdep` 不变。
- 没有生成新 capture 镜像；`vendor_dlkm_618_v7.img` 未修改（SHA256 `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`）。v12 原镜像及更早的 25 个镜像全部 `sha256sum -c` OK，v12 原镜像未被覆盖。
- 离线验证通过：standalone 闭包 188、merged 闭包（含 vendor_dlkm 3 模块）191，均为 0 unresolved / 0 CRC mismatch / 0 bad vermagic / 0 undef-without-version / 0 duplicate exports；AVB `verify_image` PASS；DTB 与 stock 一致；fstab、7 行 bootconfig 与 v12 一致。
- QEMU 6.18 实测通过（使用最终镜像解包出的 188 个模块）：`Modules PASS : 188`、`Modules FAIL : 0`、`Kernel findings : 0`、`VERDICT: PASS`；UID 2000 的 bash 实际执行了 `ls -l /proc/k90_kmsg` 和 `cat /proc/k90_kmsg | head`，权限为 `-r--r--r--`；同一 UID 2000 的完整 `cat` 读出 22422 字节 / 300 行，首行为 `Booting Linux`，包含 `Linux version` 和模块初始化行；写入尝试被拒绝，模块卸载后 `/proc/k90_kmsg` 消失。
- **未连接设备、未刷机、未真机验证。** QEMU 测试只能证明离线内核行为、DAC 权限和读取逻辑，不能代替真机 14 秒时序、`adb shell`、SELinux 和实际日志缓冲压力测试。

## 2. 导出符号审计与实现路径

审计对象：`.../common/kernel_aarch64/Module.symvers`，SHA256 `69ef3ea815c4b4cd72a46815ee2974a56ee461c107fa006de5fbb796c0c32f30`；完整记录见 `out_phase2_boot/phase2c_v12_live/evidence/symbol_audit.txt`。

| 符号 | 导出类型 | 用途 |
|---|---|---|
| `kmsg_dump_rewind` | `EXPORT_SYMBOL_GPL` | 每个 open 将迭代器重置到最早可用记录 |
| `kmsg_dump_get_line` | `EXPORT_SYMBOL_GPL` | 顺序读取一条记录 |
| `kmsg_dump_get_buffer` | `EXPORT_SYMBOL_GPL` | 已导出但未使用 |
| `proc_create` | `EXPORT_SYMBOL` | 创建 `/proc/k90_kmsg` |
| `proc_remove` | `EXPORT_SYMBOL` | 模块退出清理 |
| `seq_open`、`seq_read`、`seq_release`、`seq_lseek`、`seq_write` | `EXPORT_SYMBOL` | 实现 `/proc/k90_kmsg` 的流式只读输出 |
| `register_console`、`unregister_console` | `EXPORT_SYMBOL` | 可用，但未使用；不需要 console 后备环形缓冲区 |

相关配置（`kernel_aarch64_dot_config`）：`CONFIG_PRINTK=y`、`CONFIG_PRINTK_TIME=y`、`CONFIG_PRINTK_CALLER=y`、`CONFIG_PROC_FS=y`、`CONFIG_MODULE_UNLOAD=y`、`CONFIG_SECURITY_DMESG_RESTRICT` 未设置。模块使用 `MODULE_LICENSE("GPL")` 以满足 `kmsg_dump_*` 的 GPL 导出要求。

为什么选择 `kmsg_dump_get_line`：`kmsg_dump_rewind` 之后的 `get_line` 按从旧到新逐条返回，适合 `cat` / `head` 这类顺序读取；`kmsg_dump_get_buffer` 的文档语义是从最新记录开始分块，不适合作为“从开机第一条开始”的简单顺序文件。

`kmsg_dump_get_line` 调用时使用 `syslog=false`，因此输出为 dmesg 风格文本（包含 `CONFIG_PRINTK_TIME`/`CONFIG_PRINTK_CALLER` 格式的时间戳和线程信息，不附加 `<level>` 优先级前缀）。

## 3. 模块实现

源码：`k90/stubs/k90_kmsg_ro.c`（构建树内），补丁文件 `phase2c_v12_live_kmsg_ro.patch`。

- 模块只做三件事：注册 `/proc/k90_kmsg`；在被打开时创建一个 `seq_file` 状态，用 `kmsg_dump_rewind` 从环中最早记录开始，用 `kmsg_dump_get_line` 逐条输出；卸载时 `proc_remove` 并释放所有状态。
- 文件权限由 `proc_create("k90_kmsg", 0444, NULL, &proc_ops)` 固定为 `0444`；`proc_ops` 只设置 `proc_open`、`proc_read`、`proc_lseek`、`proc_release`，没有 `proc_write`。
- 每个 open 的私有状态包含 `struct kmsg_dump_iter` 和一个 64 KiB 行缓冲区；每条记录最大 1024 字节文本，但多行记录会按行加前缀，64 KiB 覆盖最坏情况。行缓冲区和 `seq_file` 输出缓冲都只在打开时分配，不是全局环形缓冲区；多个读者互不干扰。
- 模块不调用 `register_console`，不截获 console，不修改 `dmesg_restrict`、sysctl、GKI Image 或 DTB，也不包含 panic 触发路径。
- 模块退出函数总是调用 `proc_remove()`；QEMU 已通过 `delete_module()` 验证 `/proc/k90_kmsg` 被删除。
- 模块初始化/退出各打印一条 `pr_info`，因此该模块自身也会出现在 `/proc/k90_kmsg` 的内容中，可用于确认日志已覆盖到模块加载时刻。

## 4. 构建结果

构建命令（Bazel 参数按用户要求保留，并保留 Kleaf unsafe headers 配置）：

```bash
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //k90/stubs:k90_kmsg_ro
```

结果：

- 构建日志：`out_phase2_boot/phase2c_v12_live_build.log`，`Build completed successfully, 11 total actions`。
- `k90_kmsg_ro.ko`：16520 字节，SHA256 `03a5a51a350d7e5d495be18c9e1792dcb956fde704fe730071d2991b5ac973f3`。
- `.modinfo`：`license=GPL`、`name=k90_kmsg_ro`、`depends=` 空、vermagic `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`。
- 未定义符号全部在 6.18 符号表中解析或由 vmlinux 提供；闭包 188 验证为 `UNRESOLVED=0`。
- 源码补丁：`phase2c_v12_live_kmsg_ro.patch`，217 行 / 5217 字节，SHA256 `1d5797273103fee342350ce13f6c9be89467d656fe97e422651fc53be9153be8`；仅涉及新增 `k90/stubs/k90_kmsg_ro.c` 和 `k90/stubs/BUILD.bazel` 增加 target。已在 v12 基线副本上 `patch -p1` dry-run 并实际应用，与构建源码逐字节一致（`PATCH_APPLY=PASS`）。

本阶段没有修改 GKI 6.18 Image、原厂 DTB、v12 KGSL 修复或任何既有模块源码。

## 5. 镜像打包

打包脚本：`out_phase2_boot/scripts/package_phase2c_v12_live.sh`。以 v12 normal 的 187 个模块 ramdisk 为基础：

- 只新增 `k90_kmsg_ro.ko`，其余 187 个 `.ko` 全部逐字节不变；
- `modules.load` 与 `modules.load.recovery` 在首行插入 `k90_kmsg_ro.ko`，共 188 行，其余顺序与 v12 完全一致；
- `modules.dep` 在 `ipclite.ko` 与 `llcc-qcom.ko` 之间插入 `/lib/modules/k90_kmsg_ro.ko:`，共 188 行，其余 187 行完全一致；
- `modules.alias`、`modules.softdep` 与 v12 逐字节一致（新模块没有 alias/softdep）；
- capture 专属的 `k90_boot_dumper.ko` 不存在于该 normal 镜像，vendor cmdline 中没有 `k90_boot_dumper.delay_sec=95`；
- DTB 与 stock 逐字节一致；fstab 与 v12 逐字节一致；bootconfig 与 v12 逐字节一致，7 行，末行 `androidboot.selinux=permissive`；
- RAMDISK 回读哈希与打包前全部 195 个文件一致。

镜像信息：

| 产物 | 大小 | SHA256 |
|---|---:|---|
| `out_phase2_boot/vendor_boot_618_phase2c_v12_live_avb.img` | 100663296 | `365f59e95d7278d5825bb2d0a55f35a2a012c936245e4e9248ace4303244d308` |
| `out_phase2_boot/vendor_dlkm_618_v7.img` | 270336 | `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`（未修改，继续复用） |

AVB：`Algorithm=NONE`、`Image size=100663296 bytes`、partition `vendor_boot`、`verify_image` PASS。未加 footer 的纯 vendor_boot 大小 11395072 字节，SHA256 `80bbc39794d9933afa440cf1e07257c8c1a486f4c1b65155d3f3315478737eee`。

`prior_images.sha256` 含 25 个 v12 及更早镜像；打包前后及最终验证时全部 `sha256sum -c` OK。新镜像没有覆盖 v12 normal/capture 原镜像。

## 6. 离线验证

执行 `out_phase2_boot/scripts/final_verification_phase2c_v12_live.sh`，输出见 `final_verification_phase2c_v12_live.txt`，最终标记 `PHASE2C_V12_LIVE_FINAL_VERIFICATION=PASS`。验证结果：

| 检查项 | 结果 |
|---|---|
| standalone 闭包 | 188 模块，0 unresolved / 0 CRC mismatch / 0 bad vermagic / 0 undef-without-version / 0 duplicate exports；最终集合等于镜像 payload |
| merged 闭包（+ vendor_dlkm 3 模块） | 191 模块，同上全 0 错误；最终集合等于镜像 payload + vendor_dlkm |
| AVB | `verify_image` PASS，embedded public key、NONE vbmeta |
| DTB | live 与 stock 逐字节一致 |
| fstab | live 与 v12 逐字节一致 |
| bootconfig | 与 v12 一致，7 行，末行 `androidboot.selinux=permissive` |
| 历史镜像 | 25 个 v12 及更早镜像全部 `OK` |
| QEMU parser | `Modules PASS : 188`、`Modules FAIL : 0`、`Kernel findings : 0`、`VERDICT: PASS` |

### 6.1 QEMU 实测

测试使用现有 6.18 Image `/home/kokomi/kernel_work/dist_android17_618/Image`（未修改，512 MiB RAM）和最终镜像解包出的 188 个模块、最终 `modules.load`。测试 initramfs 是测试专用最小 rootfs：静态测试 init 加载全部模块后，fork 一个子进程，降到 UID 2000，exec arm64 bash（配 prebuilt musl loader）；bash 再调用静态 toybox 的 `ls`/`cat`/`head`/`wc` 执行以下命令。toybox/bash 作为测试工具不进入交付镜像。

```sh
ls -l /proc/k90_kmsg
cat /proc/k90_kmsg | head
cat /proc/k90_kmsg > /tmp/kmsg.uid2000
```

QEMU 串口输出（`out_phase2_boot/phase2c_v12_live/evidence/qemu/qemu_kmsg_summary.txt`）关键部分：

```text
Smoke completed : True
Modules PASS    : 188
Modules FAIL    : 0
Kernel findings : 0
VERDICT: PASS

[K90_KMSG_STAT] mode=0444 uid=0 gid=0 size=0 regular=yes
[K90_KMSG_UID] UID=2000 EUID=2000
-r--r--r-- 1 root root 0 2026-12-16 05:51 /proc/k90_kmsg
[K90_KMSG_FIRST_LINE] [    0.000000][    T0] Booting Linux on physical CPU 0x0000000000 [0x414fd0b1]
[K90_KMSG_READ] bytes=22422 lines=300 boot_first=1 linux_marker=1 module_marker=1
[K90_KMSG_READ] PASS complete read as UID 2000
[K90_KMSG_UNLOAD] PASS /proc/k90_kmsg removed
[K90_KMSG_TEST] PASS
[SMOKE_DONE] pass=188 fail=0
QEMU_KMSG_RO_LIVE_TEST=PASS
```

`cat /proc/k90_kmsg | head` 的前 10 行（由 UID 2000 bash 实际执行）：

```text
[    0.000000][    T0] Booting Linux on physical CPU 0x0000000000 [0x414fd0b1]
[    0.000000][    T0] Linux version 6.18.39-android17-6-maybe-dirty-4k (kleaf@build-host) (Android (15682573, +pgo, +bolt, +lto, +mlgo, based on r596125) clang version 22.0.2 (https://android.googlesource.com/toolchain/llvm-project de03d430485c884861198b25459851f429cbdbad), LLD 22.0.2 (/mnt/disks/build-disk/src/googleplex-android/llvm-r596125-release/out/llvm-project/llvm de03d430485c884861198b25459851f429cbdbad)) #1 SMP PREEMPT Thu Jan  1 00:00:00 UTC 1970
[    0.000000][    T0] KASLR enabled
[    0.000000][    T0] random: crng init done
[    0.000000][    T0] Machine model: linux,dummy-virt
[    0.000000][    T0] KVM is not available. Ignoring kvm-arm.mode
[    0.000000][    T0] earlycon: pl11 at MMIO 0x0000000009000000 (options '')
[    0.000000][    T0] printk: legacy bootconsole [pl11] enabled
[    0.000000][    T0] Enabling dynamic shadow call stack
[    0.000000][    T0] efi: UEFI not found.
```

说明与检查：

- UID 2000 对 `/proc/k90_kmsg` 的 DAC 读权限成立；同 UID 2000 的写入尝试返回失败，输出 `[K90_KMSG_WRITE] DENIED`。
- 权限由 `ls -l` 实证为 `-r--r--r--`；父进程的 `stat` 也独立确认 `mode=0444`、`uid=0`、`gid=0`、普通文件、size 0。
- 完整 `cat` 由 UID 2000 执行，结果是 22422 字节 / 300 行；第一行为开机日志 `Booting Linux`，并包含 `Linux version` 和 `k90_kmsg_ro: /proc/k90_kmsg ready` 标记，说明范围覆盖从最早记录到模块加载时刻。
- 测试 init 在给出 PASS 前，还验证了全部 188 个模块加载成功（`[SMOKE_DONE] pass=188 fail=0`），并以 0 退出；QEMU rc=0。
- 测试在结束后用 `delete_module` 卸载 `k90_kmsg_ro`，确认 `/proc/k90_kmsg` 被移除，证明模块清理路径有效。
- 标准 `parse_boot_log.py` 输出 `Modules FAIL : 0`、`Kernel findings : 0`、`VERDICT: PASS`；QEMU 日志中没有 panic/oops/BUG/unknown symbol/vermagic 错误。
- 完整 QEMU 日志：`out_phase2_boot/phase2c_v12_live/evidence/qemu/qemu_kmsg_live.log`；摘要：`qemu_kmsg_summary.txt`；本次运行输出：`out_phase2_boot/phase2c_v12_live/evidence/qemu_kmsg_live_run.txt`。

## 7. 限制、安全权衡与真机验收

1. **新镜像尚未真机验证。** 本阶段没有连接设备，没有运行 `adb shell` / `fastboot`，没有刷机。QEMU 中的 UID 2000 是测试 init 通过 `setuid(2000)` 模拟的，不是 Android adb shell 路径；真实 14 秒时序、adb 启动、SELinux 和 vendor 分区挂载尚未实测。
2. `/proc/k90_kmsg` 为 0444、没有 write 方法，是当前调试构建刻意放宽的内核日志访问面。它不依赖 `dmesg_restrict`；若生产环境启用 SELinux enforcing 或要求限制内核日志访问，应为其配置额外的 SELinux label/策略或移除该模块。当前 live bootconfig 仍为 `androidboot.selinux=permissive`，与 v12 相同。
3. 日志内容受内核 printk 环形缓冲区容量约束。本机 6.18 构建配置为 `CONFIG_LOG_BUF_SHIFT=17`（QEMU 启动时 `printk: log buffer data + meta data: 131072 + 458752`，QEMU 测试日志为 22422 字节）；v11 真机 dmesg 记录的是 `2097152 + 7340032 = 9437184 bytes`，即真机 data ring 约 2 MiB。模块从 `kmsg_dump_rewind` 的最早保留记录开始读，**已被环回绕覆盖的记录无法由任何模块恢复**；若真机 14 秒前日志超过该环容量，“从开机第一条”会被内核自身丢弃。真机 14 秒时应以实际读到的首行时间戳确认。
4. 该模块只解决 live boot dmesg 的读取，不提供 panic 后保存；95 秒 capture 流程及其中断现场/rawdump 能力没有被删除，也不应由本模块替代用于崩溃转储。对于正常到 14 秒仍未发生 panic 的启动日志采集，本次新镜像已提供无需 panic 的 live 读取路径。
5. 测试用 toybox/bash/测试 init 只存在于 QEMU initramfs，不属于交付镜像；镜像中的模块集仍严格为 v12 的 187 个模块加 `k90_kmsg_ro.ko`。
6. 可回退路径完整：v12 normal/capture 原镜像与全部历史镜像未被覆盖，`vendor_dlkm_618_v7.img` 未修改。

## 8. 交付物

- 报告：`/home/kokomi/projects/k90kernel/PHASE2C_V12_LIVE_REPORT.md`（证据副本 `out_phase2_boot/phase2c_v12_live/evidence/PHASE2C_V12_LIVE_REPORT.md`）
- 新镜像：`/home/kokomi/projects/k90kernel/out_phase2_boot/vendor_boot_618_phase2c_v12_live_avb.img`
- 源码补丁：`/home/kokomi/projects/k90kernel/phase2c_v12_live_kmsg_ro.patch`（证据副本同上目录）
- 模块源码：`out_phase2_boot/phase2c_v12_live/evidence/k90_kmsg_ro.c`
- 模块 `.modinfo` / 未定义符号：`out_phase2_boot/phase2c_v12_live/evidence/k90_kmsg_ro_modinfo.txt`、`k90_kmsg_ro_undef_symbols.txt`
- 符号审计：`out_phase2_boot/phase2c_v12_live/evidence/symbol_audit.txt`
- 最终验证：`/home/kokomi/projects/k90kernel/final_verification_phase2c_v12_live.txt`（证据副本同上目录）
- QEMU 输出：`out_phase2_boot/phase2c_v12_live/evidence/qemu/qemu_kmsg_summary.txt`、`qemu_kmsg_live.log`、`out_phase2_boot/phase2c_v12_live/evidence/qemu_kmsg_live_run.txt`
- 打包脚本：`out_phase2_boot/scripts/package_phase2c_v12_live.sh`
- 最终验证脚本：`out_phase2_boot/scripts/final_verification_phase2c_v12_live.sh`
- QEMU 测试脚本与资源：`out_phase2_boot/scripts/run_qemu_kmsg_live.sh`、`test_env/qemu_618/init_kmsg.c`、`out_phase2_boot/phase2c_v12_live/evidence/qemu_test/`
- 证据目录：`/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v12_live/evidence/`
- 构建日志：`/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v12_live_build.log`
- 打包日志：`/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v12_live_package.log`

## 9. 复现命令

```bash
# 1) 编译模块（保留用户 Bazel 参数与 Kleaf unsafe-header 配置）
cd /home/kokomi/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 \
  --//build/kernel/kleaf:allow_ddk_unsafe_headers \
  --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group \
  //k90/stubs:k90_kmsg_ro

# 2) 基于 v12 187 模块重新打包 live 镜像（不覆盖 v12/历史镜像）
cd /home/kokomi/projects/k90kernel
bash out_phase2_boot/scripts/package_phase2c_v12_live.sh

# 3) 全量离线验证（闭包、AVB、镜像内容、QEMU 188 模块 UID 2000 实测）
bash out_phase2_boot/scripts/final_verification_phase2c_v12_live.sh

# 4) 在 v12 基线源码树上检查补丁（从 kernel 树根执行）
cd /home/kokomi/kernel_work/android17-6.18
patch -p1 --dry-run < /home/kokomi/projects/k90kernel/phase2c_v12_live_kmsg_ro.patch
```

QEMU 测试可单独复现（对最终镜像内容解包后的模块目录）：

```bash
bash out_phase2_boot/scripts/run_qemu_kmsg_live.sh \
  --ko-dir /tmp/phase2c_v12_live_verify/live/ramdisk/lib/modules \
  --load-order /tmp/phase2c_v12_live_verify/live/ramdisk/lib/modules/modules.load \
  --out-dir /home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v12_live/evidence/qemu \
  --expected-modules 188 --timeout 180
```
