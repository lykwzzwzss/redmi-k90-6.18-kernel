# k90-opt — 面向骁龙 8 Elite (SM8750) + Linux 6.18 的纯开源联合优化系统

100% 纯开源、零闭源黑盒，专为 **Linux 6.18 + 骁龙 8 Elite（2+6 Oryon 全大核）** 设计的统一调度、游戏稳帧、墓碑冻结、内存温控与 GPU 上限联合优化框架。

## 当前状态（Round 2 离线交付）

- **Rust 守护进程 `k90-optd`**：场景状态机、uclamp/sched、FAS 帧率闭环、cgroup v2 freezer、PSI/MGLRU 回收联动、PID 温控与充电限流均已实现。
- **GPU 温控/FAS 联动**：Adreno 830（kgsl）14 档 160–1100 MHz；只写 `max_pwrlevel` 或 `devfreq/max_freq`；满帧富余锁甜点、busy 高且帧紧立即放开、退出恢复原厂上限。
- **eBPF 用户态加载**：纯 Rust（aya/aya-obj）加载 `scx_sm8750.bpf.o`（struct_ops）和 `binder_monitor.bpf.o`（tracepoint）；维护 VIP/frozen tgid map，异步消费 ringbuf，冻结目标 binder 事务触发 freezer 临时解冻；能力不足自动降级。
- **校准套件**：`scripts/calibration/` 下 6 个 Toybox/sh 脚本（CPU 扫频、热阶跃/PID、FPS A/B、freezer/MGLRU、GPU 14 档、`run_all_calib.sh`），全部支持 `--dry-run`/`--mock-sysfs`。
- **KernelSU 模块**：`v0.3.0` 已重打包；首启默认 `DRY_RUN=1` 且 `ebpf.enabled=false`；包内包含校准脚本。
- **离线验证**：`cargo test --workspace` **42 项通过**、0 warning；aarch64 musl 交叉编译通过；eBPF 编译 0 warning；模块 zip 权限/清单/SHA256 校验通过；`sh scripts/calibration/run_all_calib.sh --dry-run` 通过。
- 详细报告：[K90_OPT_OFFLINE_REPORT.md](./K90_OPT_OFFLINE_REPORT.md)；内核开关与 BTF 证据：[K90_OPT_KERNEL_CAPS.md](./K90_OPT_KERNEL_CAPS.md)。

## 核心设计原则

1. **统一控制大脑**：单一守护进程统筹调度、游戏、墓碑、内存、温控与 GPU 上限，共享同一份热预算与场景状态。
2. **原生利用 Linux 6.18**：不写侵入式闭源 `.ko`，使用 `sched_ext`、`cgroup v2 freezer`、MGLRU、PSI、uclamp 与 kgsl 公开节点。
3. **贴合 8E 2+6 拓扑**：CPU 0–5 为 6×Performance，CPU 6–7 为 2×Prime；减少跨集群迁移与 L2 miss。
4. **安全可回退**：默认 dry-run、首启 eBPF 关闭、能力检测失败自动降级；退出时先卸 struct_ops 再全量解冻，并恢复 GPU/充电/频率原值。

## 目录结构

- `config/sm8750_k90.toml`：SM8750 拓扑、FAS、freezer、热控、`[gpu]` 与 `[ebpf]` 配置
- `config/games.list`：默认游戏白名单
- `config/kernel_618_fragment.config`：Linux 6.18 内核开关片段
- `crates/common/`：公共配置解析、场景状态机、拓扑探测、sysfs/cgroup 安全读写封装
- `crates/daemon/`：统一守护进程；`gpu.rs` 为 GPU 上限引擎，`ebpf/` 为纯 Rust BTF/struct_ops/binder 加载与 map 同步
- `crates/daemon/tests/e2e.rs`：mock sysfs 端到端测试
- `ebpf/`：eBPF 程序（`scx_sm8750` + `binder_monitor`）、最小 `vmlinux.h`、对象与校验 Makefile
- `scripts/calibration/`：01–05 标定脚本与 `run_all_calib.sh`
- `ksu_module/`：KernelSU 模块模板、服务脚本与 WebUI
- `scripts/package_ksu.sh`：打包与权限/清单/SHA256 校验
- `dist/`：KernelSU zip 输出

## 构建与离线验证

依赖：Rust 工具链（含 `aarch64-unknown-linux-musl` target）、`clang/llvm`、`libbpf-dev`、`gcc-aarch64-linux-gnu`、`zip/unzip`。低内存环境保持 `CARGO_BUILD_JOBS=2`。

```sh
export PATH="$HOME/.cargo/bin:$PATH"

# 1) 单元 + e2e 测试（42 项）
CARGO_BUILD_JOBS=2 cargo test --workspace

# 2) aarch64 musl 静态交叉编译
CARGO_BUILD_JOBS=2 cargo build --release --target aarch64-unknown-linux-musl
# 产物：target/aarch64-unknown-linux-musl/release/k90-optd

# 3) eBPF 离线编译（clang -target bpf）
make -C ebpf
make -C ebpf verify

# 4) 校准脚本语法与 dry-run
for f in scripts/calibration/*.sh; do sh -n "$f" && bash -n "$f" || exit 1; done
sh scripts/calibration/run_all_calib.sh --dry-run

# 5) KernelSU 模块打包（需先完成 2 和 3）
bash scripts/package_ksu.sh
```

说明：配置解析器为自建 TOML 子集实现；守护进程使用 crates.io 开源依赖 `aya 0.16`、`aya-obj 0.6`、`object 0.40`、`libc 0.2`，不依赖闭源库或设备端 `bpftool`。

## 运行模式与 CLI

`k90-optd` 必须由 root 运行（写入 sysfs/cgroup）。

```sh
k90-optd --config config/sm8750_k90.toml
k90-optd --config config/sm8750_k90.toml --dry-run
k90-optd --config config/sm8750_k90.toml --mock-sysfs DIR
k90-optd --config config/sm8750_k90.toml --once
k90-optd --config config/sm8750_k90.toml --interval-ms 500
```

安全行为：

- `--dry-run` 只记录不写；`--mock-sysfs` 离线演练；两者都会禁用真实 eBPF 加载。
- SIGTERM/SIGINT/SIGHUP 和正常退出：先卸载 struct_ops 并停止 binder ringbuf，再全量解冻 cgroup、恢复 GPU 原厂上限。
- panic hook 与启动恢复会解冻遗留 cgroup；GPU `Drop` 和小节流路径都会恢复原值。
- `ebpf.enabled=true` 时仍需 BTF、`/sys/kernel/sched_ext` 与 root；任一缺失会记录原因并降级，scx 与 binder 可部分独立失败。

## GPU 温控/FAS 联动

`[gpu]` 默认启用，频点表为 14 档 `1100000 … 160000` kHz。实现位于 `crates/daemon/src/gpu.rs`：

- `cap_method=auto` 优先 kgsl `max_pwrlevel`，否则回退 `devfreq/max_freq`；`gpu_available_frequencies` 缺失时回退配置频点表。
- FAS 连续窗口满帧富余（平均帧时间低于预算 20% 且 jank 低）达到确认窗口后锁 `sweet_spot_khz`（默认 550 MHz）。
- `gpu_busy_percentage >= busy_high_pct` 且帧时间紧/jank 升高时立即放开甜点，回到热预算上限或原厂上限。
- 热 PID 输出 `gpu_max_khz` 时按可用 OPP 向下量化；`thermal_start_throttle` 以下不封顶。
- `--dry-run` 不写节点；退出/`--once` 通过 `Daemon::shutdown()` 恢复启动时读到的原厂 `max_pwrlevel`/`max_freq`。

## eBPF 用户态加载

- 4 个模块位于 `crates/daemon/src/ebpf/`：`btf.rs`（最小 BTF 解析器）、`scx.rs`（struct_ops 原始 `bpf(2)` 加载）、`binder.rs`（aya tracepoint/ringbuf）、`mod.rs`（能力检测、map 同步、事件解析与降级）。
- `scx` 路径：解析对象/内核 BTF → 校验 `sched_ext_ops` 布局（size 448/42 成员）→ 段名改写以复用 aya-obj CO-RE → kfunc BTF ID 补丁 → 创建 `.bss`/`vip_tgids` map → 更新 `BPF_MAP_TYPE_STRUCT_OPS` 触发注册。
- `binder` 路径：aya 加载 `k90_binder_transaction` tracepoint，后台线程消费 `events` ringbuf；维护 `vip_tgids`/`frozen_tgids`。
- VIP 集合 = 前台应用 + `ui_packages`（默认 `com.android.systemui`）；frozen 集合由 freezer 实际 `Frozen` 状态同步。
- ringbuf 命中冻结目标时，仅对目标 cgroup 做去抖临时解冻，随后在 `binder_unfreeze_grace_ms + binder_refreeze_grace_ms` 后重新回收；不误伤其他冻结应用。
- **尚未在真机验证**真实 `bpf(2)` 加载、verifier、struct_ops 注册/卸载、tracepoint attach 与 ringbuf 事件；离线已用对象 BTF/真实 vmlinux BTF 验证解析、重定位与回退路径。

## 校准套件

6 个脚本统一支持 `--dry-run`、`--mock-sysfs DIR`、`--out DIR`，使用 POSIX/Toybox sh，原值由 trap 恢复：

| 脚本 | 作用 | 主要输出 |
|---|---|---|
| `01_cpu_freq_sweep.sh` | Perf/Prime 扫频，`dd` 负载吞吐 + 电池电流/电压实时功耗 | `cpu_sweep.csv`、`cpu_sweep.toml` |
| `02_thermal_step_pid.sh` | 热阶跃/PID 初值；硬熔断电池 >45.0°C 或 SoC >85.0°C，停载并恢复 CPU/GPU 基线 | `thermal_step.csv`、`thermal_pid.toml` |
| `03_fps_power_ab.sh` | SurfaceFlinger/gfxinfo 平均 FPS、1% Low、jank、功耗 A/B | `fps_power_ab.csv`、`fps_power_ab.md` |
| `04_cgroup_freezer_mglru.sh` | freezer 冻结/解冻延迟、白名单保活检查、PSI/MGLRU 与 `memory.reclaim` 留存率 | `freezer_mglru.csv`、`freezer_mglru.toml` |
| `05_gpu_energy_curve.sh` | GPU 14 档锁频/busy/功耗/甜点表（kgsl 或 devfreq） | `gpu_energy_curve.csv`、`.md`、`.toml` |
| `run_all_calib.sh` | `--suite 1..5/all/逗号列表`；保存并恢复 CPU/GPU 基线，INT/TERM/HUP trap | 汇总目录 |

```sh
sh scripts/calibration/run_all_calib.sh --dry-run
sh scripts/calibration/run_all_calib.sh --suite all --out /data/adb/k90_opt/calib
sh scripts/calibration/run_all_calib.sh --suite 2,5 --mock-sysfs /tmp/mock-root --dry-run
```

注意：`05_gpu_energy_curve.sh` 为测量真实 OPP，默认会临时写 `min_pwrlevel`（或 `min_freq`）与 `max_pwrlevel` 锁频，并在退出时恢复；守护进程 `gpu.rs` 只写 `max_pwrlevel`/`max_freq`，不写 min。

## KernelSU 模块

模块 zip：`dist/k90-opt-ksu-v0.3.0.zip`。

- 首次启动默认 `DRY_RUN=1`，且 `config/sm8750_k90.toml` 中 `[ebpf] enabled=false`；确认日志后再改 `daemon.conf` 的 `DRY_RUN=0`。
- 模块包包含 `bin/k90-optd`、配置、eBPF 对象、`service.sh`、WebUI 与 `scripts/calibration/`；脚本权限为 0755。
- 自定义配置可放到 `/data/adb/k90_opt/sm8750_k90.toml` 并在 `daemon.conf` 设置 `CONFIG_FILE`。
- WebUI 通过 KernelSU `ksu.exec` 读取运行模式与最近日志，支持切换 `DRY_RUN` 与重启服务。
- `service.sh` 等待 `sys.boot_completed`、清理旧实例、日志 1MB 轮转，并传递 `--config/--interval-ms` 与可选 `--dry-run`。

## 参考基石与路线

- 调度：`sched-ext/scx`（`scx_lavd` / `scx_bpfland`）、Linux 6.18 EEVDF + EAS
- 游戏帧率：Android ADPF、`shadow3aaa/fas-rs` 的公开思路
- 场景与墓碑：`yc9559/uperf`、`jark006/freezeit`
- 内存与能效：AOSP lmkd（PSI）、ARM Software LISA

- **V1**（已实现）：用户态 Rust 守护进程（uclamp/前台加速 + freezer + PID 温控/充电）
- **V2**（已实现）：FAS 游戏稳帧闭环 + PSI/MGLRU 冻结联动回收
- **V3**（Round 2，离线完成）：sched_ext 调度器 + Binder VIP/临时解冻 + eBPF loader + GPU 14 档 + 实机标定脚本；真机验证与标定待完成