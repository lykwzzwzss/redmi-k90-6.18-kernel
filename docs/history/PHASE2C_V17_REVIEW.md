# Phase 2C-v17 离线交付审查

日期：2026-12-17（+08:00）
审查范围：`out_phase2_boot/phase2c_v17/` 中的 v17 离线交付及 `phase2c_v16_capture/live_adb/` 的 v16 实机归档。未刷 v17，未做 v17 真机验收。

## 审查结论

**离线审查通过，可以交给用户决定是否进行下一轮真机验收。** v17 是 v16 之上的最小增量：只新增 `qrtr-smd.ko` 与 4 个模块清单元数据，原始 187 个 `.ko` 逐字节未变；离线闭包、AVB 与 QEMU smoke 全部通过。

不能把离线通过写成真机修复成功：是否解除 sensorservice 阻塞、是否 boot_completed，仍需刷入后验证。

## 已独立复核的内容

- 核心哈希：AVB `edb7e4d8…`，纯镜像 `be83d493…`，`qrtr-smd.ko` `5dd9a91c…`，patch `4744a169…`，report `8b38283a…`，audit `58ed2f93…`；与交付消息一致。
- 独立运行 `final_verification_phase2c_v17.sh`，退出码 0，末尾 `FINAL_VERIFICATION_V17=PASS`：RAMDISK 188 模块、standalone/merged closure 188/191 五项错误计数为 0、AVB verify PASS、QEMU 188 PASS / 0 FAIL、82 个历史镜像与 v16 证据保持。
- 从脚本解包结果确认 `qrtr-smd.ko` 是唯一新增 `.ko`，188 个模块顺序中它的依赖都在它之前：qcom_glink.ko=124、qcom_smd.ko=135、qrtr.ko=139、qrtr-smd.ko=140；modules.dep 依赖 qrtr/qcom_glink/qcom_ipc_logging/minidump/debug_symbol/smem。
- patch 只有 4 个 `+` 行：modules.load、modules.load.recovery、modules.dep、modules.alias 各一行；无源码、Kconfig、Bazel 配置改动。
- v16 live_adb 八文件哈希与 manifest 一致；主日志能直接复现 PID 链 1061→5517→8399、sensorservice 等待、65 秒看门狗及 sensors QMI 超时。

## 非阻断备注

1. `qrtr_smd_fastrpc_audit.txt` 的 `V16_QRTR_AND_QRTR_GUNYAH_LOADED=yes` 证据等级偏强：脚本第 86 行是直接输出，实际 check 只验证了它们存在于 v16 的 `modules.load`；归档日志没有逐模块加载记录，也不能由 `qrtr_ns` 线程推出 `qrtr-gunyah` 已加载。应读作 “在 v16 镜像的 modules.load 中”，不影响“v16 缺 qrtr-smd.ko”的核心判断。
2. v16 捕获的 `v16_dmesg.txt` 是 `klogctl: Permission denied`，且 rawdump_v16.bin 与 v15 完全相同（旧 dump），因此本归档不能核验 DP PLL/DP display 绑定、`disp_cc-sun sync_state`、Cesta mode2 的验收点；v16 的结论依据是 live_adb 用户态日志。
3. `final_verification_phase2c_v17.sh` 的 `diff -u` 头含两份中间文件的 mtime，重跑会让 `final_verification_phase2c_v17.txt` 的这两行变化，从而改变文件哈希。本次重跑后已恢复原发布版字节，最终记录 SHA256 仍为 `40d195056bc6d39a3cf5b3f42a9b6ef125e78843f9605098b23b0fb61569c720`。后续如要长期复跑，建议用固定 label/时间以消除该非确定性。
4. FAST-RPC 继续留到 v18 的决定合理：同源 OOT dsp-kernel 源缺失，GKI 配置未启用，GKI 驱动缺少原厂 OOT 的 10 个函数和 2 个 DT 属性。v17 真机上 `/dev/fastrpc-*`、camera/VPP 相关错误仍可能出现，不能算作 v17 回归。

## 真机验收点（仍在 v17 报告第 6 节）

- qrtr_smd 出现在 /proc/modules、无加载错误；sensors-hal 不再 QMI 超时/FATAL；system_server 不再 65 秒看门狗；能到 boot_completed。
- 保持当前设备在可回滚状态：原厂 6.6.118、_b、sys.boot_completed=1；v17 尚未刷入。5038 adb 冲突已清理，目前只有 5037 server。
