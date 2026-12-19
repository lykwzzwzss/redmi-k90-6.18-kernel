# K90-Opt 离线构建与验证报告（Round 2）

本报告记录 **SM8750（骁龙 8 Elite）+ Linux 6.18** 联合优化项目在无设备、无 Bazel 条件下的 Round 2 实现与验证。工作目录：`/home/kokomi/projects/k90kernel/k90-opt`。

## 0. 交付物与产物哈希

| 产物 | 路径 | 大小 (bytes) | SHA256 |
|---|---|---|---|
| aarch64 守护进程 | `target/aarch64-unknown-linux-musl/release/k90-optd` | 922728 | `0df029b96f23638a47f244591c939e16e47244819b859854e6b5d778d7c150c4` |
| sched_ext 调度器 | `ebpf/scx_sm8750.bpf.o` | 27360 | `343eb4c3b4f91fc53ecb69b0efc20a18591d11c013100fa766031172f0e0ccc1` |
| Binder 跟踪器 | `ebpf/binder_monitor.bpf.o` | 10312 | `ce352d62d94431f76a930febcbe1e5d36b8731cf43ad9baf58ae0d850ac43cbb` |
| KernelSU 模块包 | `dist/k90-opt-ksu-v0.3.0.zip` | 527987 | `7135fa7b084b591575bf36df20f567ce0b83fcb40920db9e487b0a3515e3591a` |
| 内核能力核对 | `K90_OPT_KERNEL_CAPS.md` | — | — |
| 本报告 | `K90_OPT_OFFLINE_REPORT.md` | — | — |
| 使用说明 | `README.md` | — | — |

校准脚本均随模块打包（权限 0755）：

| 脚本 | 大小 (bytes) | SHA256 |
|---|---|---|
| `scripts/calibration/01_cpu_freq_sweep.sh` | 6180 | `d060c1974fef9ad8333ac9d68b9e194c5d12dd3147d780086f29d25cb26b8aeb` |
| `scripts/calibration/02_thermal_step_pid.sh` | 8559 | `1c5aa6e6d84654c0d98a7a7fde4bfc1e2029d028cedaae1f9995e8a846593f6f` |
| `scripts/calibration/03_fps_power_ab.sh` | 8205 | `0e53d75a614c82e8b58cfaae12e14e23750983cc1a50ce95384176a61abf57b5` |
| `scripts/calibration/04_cgroup_freezer_mglru.sh` | 8871 | `b1a23208b47381f2472893ac8859a5503bc7a634e50786fae3c6128e8d02fa98` |
| `scripts/calibration/05_gpu_energy_curve.sh` | 10330 | `b7e25613d82b93c78f2c2b5fc72bea2a278a938d0fc8615013d12e98b5b4035f` |
| `scripts/calibration/run_all_calib.sh` | 6156 | `643e1303cace2f39fed52d7e4d721513ec8afb4046adb45041fb3abee32c19bf` |

## 1. 约束遵循情况

- 仅在 `/home/kokomi/projects/k90kernel/k90-opt` 内创建/修改项目文件。
- **未连接任何设备**：未使用 `adb`、`fastboot`、`fastbootd`，未刷机、未重启设备。
- **未运行 Bazel**：Rust 使用 `cargo`，eBPF 使用系统 `clang`，KSU 模块使用 `zip`。
- `/home/kokomi/kernel_work/` 及 `out_phase*` **只读**：仅用 `grep`/`ls`/`bpftool btf dump` 读取构建产物；未写入、未构建内核。
- 100% 纯开源原创实现：调度器、守护进程、GPU 引擎、eBPF loader、校准脚本均为自写；仅引用 Linux 6.18 主线 API 和公开设计思想。第三方 Rust crates 使用 crates.io 开源版本（`aya 0.16`、`aya-obj 0.6`、`object 0.40`、`libc 0.2`）。
- 低内存约束：全程 `CARGO_BUILD_JOBS=2`；未请求 sandbox escalation。

## 2. 内核能力与真实构建证据

Round 1 报告“未找到实际构建 `.config`/`vmlinux`”的结论已纠正。实际产物位于 Bazel 输出树：

- `.config`：`/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64_config/out_dir/.config`
- `vmlinux`：同层 `kernel_aarch64/vmlinux`（约 217 MB，含 `.BTF`）。
- 内核 6.18.39，`CONFIG_LOCALVERSION="-4k"`，clang 22.0.2（PGO/BOLT/LTO）。

真实 `.config` 中确认 `=y` 的关键项：`SCHED_CLASS_EXT`、`BPF_SYSCALL`、`BPF_JIT`、`DEBUG_INFO_BTF`、`BPF_EVENTS`、`PERF_EVENTS`、`FTRACE`、`KPROBE_EVENTS`、`UPROBE_EVENTS`、`CGROUPS`、`CGROUP_FREEZER`、`MEMCG`、`LRU_GEN`、`LRU_GEN_ENABLED`、`PSI`、`UCLAMP_TASK`、`UCLAMP_TASK_GROUP`、`CFS_BANDWIDTH`、`ENERGY_MODEL`。

BTF 布局核对：`sched_ext_ops` = 448 字节/42 成员（首 `select_cpu`，末 `priv`）；`bpf_struct_ops_sched_ext_ops` = 512 字节/2 成员（`data` 偏移 64）；`task_struct` = 4736 字节；`scx_bpf_*` kfunc 的 BTF ID 已离线用于补丁验证。完整命令与表格见 [K90_OPT_KERNEL_CAPS.md](./K90_OPT_KERNEL_CAPS.md)。

## 3. 任务 1：Rust 守护进程 k90-optd

### 3.1 测试与构建结果

工具链：`rustc 1.100.1`、`cargo 1.100.1`、`clang 19.1.7`、`aarch64-linux-gnu-gcc 14.2.0`。

```sh
export PATH="$HOME/.cargo/bin:$PATH"
CARGO_BUILD_JOBS=2 cargo test --workspace
```

结果：**42 passed, 0 failed, 0 ignored**，构建与测试输出 0 warning。

- `crates/common`：7 passed
- `crates/daemon` 单元测试：26 passed（其中 eBPF/BTF 7 项、GPU 5 项）
- `crates/daemon/tests/e2e.rs`：9 passed

e2e 覆盖：场景/uclamp/FAS、freezer 宽限与异常解冻、PID 温控、充电限流、PSI/MGLRU、dry-run、CLI 真实 `--once`；Round 2 新增：

1. `binder_event_temporarily_thaws_only_frozen_target` — 精准临时解冻、去抖、宽限回收，`frozen_tgids` 排除临时解冻目标。
2. `gpu_fas_sweet_spot_release_and_shutdown_restore` — FAS 锁甜点、busy 高且帧紧释放、`Daemon::shutdown()` 恢复原厂 `max_pwrlevel`。

交叉编译：

```sh
CARGO_BUILD_JOBS=2 cargo build --release --target aarch64-unknown-linux-musl --bin k90-optd
```

- 产物 **922728 bytes**，SHA256 见第 0 节。
- `readelf -l` 检查 **无 `PT_INTERP`**，为完全静态 aarch64 musl ELF。
- `.cargo/config.toml` 使用 `aarch64-unknown-linux-gnu-gcc` 作为 musl target 的链接器，产物仍自包含 musl 静态库。

### 3.2 eBPF 用户态加载与联动

新增 `crates/daemon/src/ebpf/`，并已接入 `runtime.rs` 主循环：

- **能力检测与降级**：`detect_capability()` 依次检查 `ebpf.enabled`、`--dry-run`、`--mock-sysfs`、`/sys/kernel/btf/vmlinux`、`/sys/kernel/sched_ext`；失败时记录原因并完全不加载 BPF。
- **scx struct_ops**：纯 Rust 实现，不依赖 libbpf/bpftool 运行时。用 `aya-obj` 解析并补丁 CO-RE；自研 BTF 解析器校验对象/内核 `sched_ext_ops` 布局（size 448/42 成员）；解析 kfunc BTF ID；创建 `.bss` 与 `vip_tgids` map；通过原始 `bpf(2)` 加载 `BPF_PROG_TYPE_STRUCT_OPS` 并更新 `BPF_MAP_TYPE_STRUCT_OPS` map 触发 `reg` 注册。
- **binder tracepoint/ringbuf**：aya 加载 `k90_binder_transaction`，attach 到 `binder/binder_transaction`；后台线程轮询 `events` ringbuf 并解析事件，唤醒主循环。
- **map 同步**：`vip_tgids` = 亮屏前台包 + `ui_packages`（默认 `com.android.systemui`）；`frozen_tgids` 由 freezer 实际 `Frozen` 状态同步；增量 diff 更新，失败不记入 applied 以便重试。
- **binder 临时解冻**：ringbuf 命中冻结目标后，`FreezerEngine::on_binder_event()` 写 `cgroup.freeze=0` 并进入 `TempThaw`；去抖 `binder_debounce_ms`；在 `binder_unfreeze_grace_ms` 后，再过 `binder_refreeze_grace_ms` 回收；其他冻结应用不受影响；`frozen_tgids()` 立即移除临时解冻目标。
- **退出顺序**：`EbpfManager::shutdown()` 先 `BPF_MAP_DELETE_ELEM` 卸 struct_ops、停 ringbuf；随后 `Daemon::shutdown()` 恢复 GPU 原厂上限并全量解冻；`--once` 走同一路径。
- **日志**：每轮输出 GPU 上限/busy/帧紧/甜点与 `ebpf=[...]` 摘要、VIP map 增量。

### 3.3 GPU 温控/FAS 引擎

新增 `crates/daemon/src/gpu.rs`，并接入 `TickReport`/`Daemon`：

- 14 档 160–1100 MHz（可由 kgsl `gpu_available_frequencies` 或 devfreq `available_frequencies` 覆盖）；默认 `cap_method=auto`，优先 kgsl `max_pwrlevel`，回退 `devfreq/max_freq`。
- 运行时**只写** `max_pwrlevel` 或 `max_freq`，不触碰 governor、min 节点、GPU 带宽或 GMU。
- FAS 连续满帧富余达到 `fas_confirm_windows` 后锁 `sweet_spot_khz`（默认 550 MHz）；`gpu_busy_percentage >= busy_high_pct` 且帧时间紧/jank 升高时立即放开甜点，回到热预算上限/原厂上限。
- 热 PID 的 `gpu_max_khz` 按 OPP 向下量化；`thermal_start_throttle` 以下不封顶。
- `--dry-run` 记录动作但不写；退出/`--once`/`Drop` 恢复启动时读到的原厂 `max_pwrlevel`/`max_freq`。
- 配置：`[gpu]` 段（`enabled`、`cap_method`、`kgsl_path`、`devfreq_path`、`freqs_khz`、`sweet_spot_khz` 等）。

### 3.4 未验证范围

- 未在 Android 真机上以 root 运行，未验证真实 Android cgroup 路径、厂商 kgsl/devfreq 节点、权限与 SELinux。
- 未在真机执行 `bpf(2)` 加载、verifier、struct_ops 注册/卸载、tracepoint attach 和 ringbuf 事件；离线已验证 BTF 布局解析、aya-obj CO-RE 重定位、map 重定位、kfunc 补丁与降级单测。
- 真实 struct_ops 对内核/对象 BTF 完全匹配；若真机内核 BTF 不同，scx 会失败并记录的 `scx_error`，binder/其他用户态功能继续。

## 4. 任务 2：校准脚本套件

`scripts/calibration/` 共 6 个 POSIX/Toybox sh 脚本，全部 `chmod 0755`，支持 `--dry-run`、`--mock-sysfs DIR`、`--out DIR` 与 trap 恢复：

| 脚本 | 功能 | 输出 |
|---|---|---|
| 01 | CPU Perf/Prime 扫频；`dd` 吞吐；电池电流/电压实时功耗 | `cpu_sweep.csv`、`cpu_sweep.toml` |
| 02 | 热阶跃、PID 初值；电池 >45.0°C 或 SoC >85.0°C 硬熔断，停载恢复 CPU/GPU 基线 | `thermal_step.csv`、`thermal_pid.toml` |
| 03 | gfxinfo 主路径、SurfaceFlinger `--latency` 回退；平均 FPS、1% Low、jank、功耗 A/B | `fps_power_ab.csv`、`fps_power_ab.md` |
| 04 | cgroup v2 冻结/解冻延迟、白名单冻结计数、PSI/MGLRU/`memory.reclaim` 留存率 | `freezer_mglru.csv`、`freezer_mglru.toml` |
| 05 | GPU 14 档锁频、busy、功耗、甜点表；kgsl/devfreq 双路径 | `gpu_energy_curve.csv`、`.md`、`.toml` |
| run_all | `--suite 1..5/all/逗号列表`；保存并恢复 CPU/GPU 基线；INT/TERM/HUP trap | 汇总目录 |

验证结果：

- `sh -n` 与 `bash -n` 对 6 个脚本全部通过。
- `sh scripts/calibration/run_all_calib.sh --dry-run` 全部 PASS（1–5），输出到 `/tmp/k90-calib-dry-run`；dry-run 不写任何 sysfs。
- 使用 `--mock-sysfs` 实测 02 的熔断与恢复路径：mock 电池 46.0°C 触发 `cutoff_battery`，CPU 最大频恢复原值、GPU `max_pwrlevel` 恢复 0；05 在 mock kgsl 节点上完成 14 档写入并在退出后恢复。
- 02 熔断阈值严格为电池 `temp > 450`（deci-°C，即 >45.0°C）或 SoC `temp > 85000`（mC，即 >85.0°C）。

注意：`05_gpu_energy_curve.sh` 为测量真实 OPP，默认临时写 `min_pwrlevel`/`min_freq` 与 `max_pwrlevel`/`max_freq` 锁频并退出恢复；守护进程 `gpu.rs` 本身只写 max 节点。

## 5. 任务 3：KernelSU 模块与打包

- 版本 `v0.3.0`（`versionCode=3`），id `k90_opt`。
- `bash scripts/package_ksu.sh` 输出 `dist/k90-opt-ksu-v0.3.0.zip`：**527987 bytes**，**23 个条目**，未压缩 **1023636 bytes**。
- 包内新增 `scripts/calibration/` 6 个 0755 脚本；`bin/k90-optd`、`service.sh` 为 0755；eBPF 对象与配置为 0644。
- 打包时用 `unzip -Z -l` 校验必需条目及 0755 权限，解包后用 `manifest.sha256` 执行 `sha256sum -c` 通过。
- 首启安全默认：`service.sh` 中 `DRY_RUN=1`，`config/daemon.conf` 为 `DRY_RUN=1`，`config/sm8750_k90.toml` 中 `[ebpf] enabled=false`。
- 未在真机安装，未验证 KernelSU 实际挂载、SELinux、`ksu.exec` API 与 Android `getprop` 行为。

## 6. 安全与可靠性核对

- 首启 eBPF 和写入均关闭，观测日志后再逐级启用。
- 正常退出/信号/panic：eBPF 先卸载 struct_ops，再停 ringbuf，再恢复 GPU 与全量解冻；启动恢复清理上次遗留冻结。
- GPU、充电电流、CPU 频率上限、校准中的 CPU/GPU 基线均保存原值并在退出路径恢复。
- 能力检测失败自动降级；`--mock-sysfs`/`--dry-run` 绝不加载真实 BPF；eBPF manager 单测断言 mock 模式不会尝试加载。
- 校准 02 硬熔断独立于 daemon，保护电池/SoC；05 仅用于标定并声明 min 节点写入。

## 7. 真机首跑步骤（用户执行，未在本轮连接设备）

1. **备份与前提核对**：确认设备 root、KernelSU 可安装模块；在 6.18 内核上检查 `ls -l /sys/kernel/btf/vmlinux` 与 `ls /sys/kernel/sched_ext`。原厂 6.6 内核不具备本项目 6.18 sched_ext 配置，只能运行纯用户态功能并保持 eBPF 关闭。
2. **安装模块首启**：安装 `k90-opt-ksu-v0.3.0.zip` 后重启；默认 `DRY_RUN=1`、`ebpf.enabled=false`；查看 `/data/adb/k90_opt/k90-optd.log`，确认每日场景、温控、GPU 节点识别正常且无权限错误。
3. **校准 dry-run**：`sh /data/adb/modules/k90_opt/scripts/calibration/run_all_calib.sh --dry-run`，确认 5 个 suite PASS 且输出目录有示例文件。
4. **逐项标定**：关闭其他后台负载，依次执行 `sh .../run_all_calib.sh --suite 1`、`--suite 2`（确认熔断路径）、`--suite 3 --package <前台游戏包名>`（需要 6.18/Android SurfaceFlinger，结果可按需设 `--b-package` 或 `--between-command`）、`--suite 4 --whitelist-uids <白名单uid>`、`--suite 5`。结果在 `/data/adb/k90_opt/calib/`，用于更新配置中的频点、FAS 阈值、PID 初值、sweet spot 与 freezer 参数。
5. **开启写入**：将 `daemon.conf` 的 `DRY_RUN` 改为 `0`，保持 `ebpf.enabled=false` 观察一轮真实日志；确认无回退、温度/帧率正常后再在模块配置（或自定义配置）中把 `[ebpf] enabled=true` 并重启。
6. **eBPF 开启后检查**：日志应出现 `ebpf=[...]` 摘要与 vip map 增量；若出现 `scx_error`/`binder_error`，保持 `enabled=false` 并回退，或按真机 BTF 重新生成 `ebpf/vmlinux.h` 后重编。
7. **退出验证**：停止服务或向 `k90-optd` 发 SIGTERM/SIGINT，确认日志出现 struct_ops 卸载/停止、GPU 原厂上限恢复与 cgroup 解冻；异常断电后重启会由启动恢复清理遗留冻结。

## 8. 复现命令

```sh
export PATH="$HOME/.cargo/bin:$PATH"
cd /home/kokomi/projects/k90kernel/k90-opt
CARGO_BUILD_JOBS=2 cargo test --workspace
CARGO_BUILD_JOBS=2 cargo build --release --target aarch64-unknown-linux-musl --bin k90-optd
make -C ebpf
make -C ebpf verify
for f in scripts/calibration/*.sh; do sh -n "$f" && bash -n "$f" || exit 1; done
sh scripts/calibration/run_all_calib.sh --dry-run
bash scripts/package_ksu.sh
readelf -l target/aarch64-unknown-linux-musl/release/k90-optd | grep PT_INTERP || echo no PT_INTERP
sha256sum target/aarch64-unknown-linux-musl/release/k90-optd ebpf/scx_sm8750.bpf.o ebpf/binder_monitor.bpf.o dist/k90-opt-ksu-v0.3.0.zip
```

## 9. 验收清单

- [x] eBPF loader/联动代码：纯 Rust aya/aya-obj、能力检测与降级、struct_ops、tracepoint/ringbuf、map 同步、临时解冻、去抖/宽限、退出顺序、单测/e2e。
- [x] GPU 温控/FAS：14 档、max_pwrlevel/devfreq、甜点/释放、dry-run、退出恢复、mock 测试。
- [x] 校准脚本 6 个：`sh -n`/`bash -n`、`--dry-run`/`--mock-sysfs`、run_all `--suite` 与 trap。
- [x] `cargo test --workspace` 42 项通过、0 warning；aarch64-musl 静态二进制无 `PT_INTERP`。
- [x] `k90-opt-ksu-v0.3.0.zip` 重打包，首启 `DRY_RUN=1`/`ebpf.enabled=false`，校准脚本与权限校验通过。
- [x] 报告、`K90_OPT_KERNEL_CAPS.md`、README 更新；真实 `.config`/BTF 证据记录。
- [x] 未连接设备、未刷机、未运行 Bazel、未写入内核树。
