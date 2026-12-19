# K90-Opt 内核能力核对（Linux 6.18.39 / SM8750 真实构建产物）

- 核对对象（只读）：`/home/kokomi/kernel_work/android17-6.18/common`
- 内核版本：6.18.39（源码树 VERSION 6 / PATCHLEVEL 18 / SUBLEVEL 39）；实际 `.config` 中 `CONFIG_LOCALVERSION="-4k"`。
- 实际构建配置：`/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64_config/out_dir/.config`
- 实际 vmlinux：`.../bin/kernel_aarch64/vmlinux`（约 217 MB，含 `.BTF`）。
- 编译器：`CONFIG_CC_VERSION_TEXT="Android (15682573, +pgo, +bolt, +lto, +mlgo, based on r596125) clang version 22.0.2 ..."`。
- 核对方式：只读 `grep`、`readelf`、`bpftool btf dump`；未运行 Bazel、未连接设备、未写入内核树。

## 1. 结论

实际构建 `.config` 已找到，Round 1 报告中“未找到实际 `.config`/`vmlinux`”的结论已纠正。以下能力在本构建中均显式为 `=y`：

- sched_ext 及依赖：`SCHED_CLASS_EXT`、`BPF_SYSCALL`、`BPF_JIT`、`DEBUG_INFO_BTF`。
- Binder tracepoint：`BPF_EVENTS`、`PERF_EVENTS`、`FTRACE`、`KPROBE_EVENTS`、`UPROBE_EVENTS`。
- 用户态控制面：`CGROUPS`、`CGROUP_FREEZER`、`MEMCG`、`LRU_GEN`、`LRU_GEN_ENABLED`、`PSI`、`UCLAMP_TASK`、`UCLAMP_TASK_GROUP`、`CFS_BANDWIDTH`、`ENERGY_MODEL`。

因此该 6.18.39 构建具备加载 `scx_sm8750.bpf.o`（struct_ops）和 `binder_monitor.bpf.o`（tracepoint/ringbuf）的配置前提。运行时仍需真机验证 verifier、attach 与 Android root 权限。

## 2. 实际 `.config` 证据

```sh
CFG=/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64_config/out_dir/.config
grep -E '^CONFIG_(LOCALVERSION|SCHED_CLASS_EXT|BPF_SYSCALL|BPF_JIT|DEBUG_INFO_BTF|BPF_EVENTS|KPROBE_EVENTS|UPROBE_EVENTS|PERF_EVENTS|FTRACE|CGROUPS|CGROUP_FREEZER|MEMCG|LRU_GEN|LRU_GEN_ENABLED|PSI|UCLAMP_TASK|UCLAMP_TASK_GROUP|CFS_BANDWIDTH|ENERGY_MODEL)=' "$CFG"
```

实际输出（节选）：

```text
CONFIG_LOCALVERSION="-4k"
CONFIG_BPF_SYSCALL=y
CONFIG_BPF_JIT=y
CONFIG_SCHED_CLASS_EXT=y
CONFIG_PSI=y
CONFIG_UCLAMP_TASK=y
CONFIG_CGROUPS=y
CONFIG_MEMCG=y
CONFIG_CFS_BANDWIDTH=y
CONFIG_UCLAMP_TASK_GROUP=y
CONFIG_CGROUP_FREEZER=y
CONFIG_PERF_EVENTS=y
CONFIG_ENERGY_MODEL=y
CONFIG_LRU_GEN=y
CONFIG_LRU_GEN_ENABLED=y
CONFIG_DEBUG_INFO_BTF=y
CONFIG_FTRACE=y
CONFIG_KPROBE_EVENTS=y
CONFIG_UPROBE_EVENTS=y
CONFIG_BPF_EVENTS=y
```

`CONFIG_BPF` 由 `CONFIG_BPF_SYSCALL=y` 通过 Kconfig `select BPF` 保证；Round 1 中需要按实际配置复核的 `BPF_EVENTS/PERF_EVENTS/KPROBE_EVENTS/UPROBE_EVENTS/FTRACE` 现已全部确认 `=y`。

## 3. vmlinux / BTF 布局证据

使用 `bpftool btf dump file <vmlinux> format raw` 核对到：

| BTF 类型 | 结果 | k90-opt 用途 |
|---|---|---|
| `sched_ext_ops` | size = 448，vlen = 42；首成员 `select_cpu`，末成员 `priv` | 离线对象 BTF 与内核布局逐成员比对；不匹配时 `scx` 加载失败并自动降级 |
| `bpf_struct_ops_sched_ext_ops` | size = 512，vlen = 2；`data` 成员偏移 64 字节 | 创建 `BPF_MAP_TYPE_STRUCT_OPS` 的 value template 与 data 拷贝位置 |
| `task_struct` | size = 4736 | binder/CO-RE 类型目标；BTF 解析器测试 |

已验证的 6.18 `scx_bpf_*` kfunc BTF ID 示例（linkage = static，需按 BTF ID 而不是 extern 名称解析）：`scx_bpf_create_dsq=148716`、`scx_bpf_dsq_insert=148720`、`scx_bpf_dsq_move_to_local=148725`、`scx_bpf_select_cpu_dfl=148751`。

`crates/daemon/src/ebpf/btf.rs` 的单元测试会读取 `ebpf/scx_sm8750.bpf.o` 的 `.BTF`，断言 `sched_ext_ops` 为 448 字节/42 成员；主机存在 `/sys/kernel/btf/vmlinux` 时也会解析 `task_struct`。

## 4. 加载路径与降级前提

- 设备侧 BTF 默认从 `/sys/kernel/btf/vmlinux` 读取；也支持 ELF `.BTF`（离线测试使用真实 vmlinux）。
- `scx_sm8750.bpf.o` 由纯 Rust 的 aya-obj + 原生 `bpf(2)` 加载：离线先改名 `.struct_ops*` 段以获得 CO-RE 解析能力，解析对象/kernel BTF，补丁 kfunc ID，创建 `.bss`/`vip_tgids` map，最后提交 `BPF_MAP_TYPE_STRUCT_OPS` value。
- 能力检测失败（`ebpf.enabled=false`、`--dry-run`、`--mock-sysfs`、无 BTF、无 `/sys/kernel/sched_ext`）会记录原因并完全不加载 BPF；scx 与 binder 任一部分加载失败时记录 `scx_error`/`binder_error` 并继续运行其余功能。
- struct_ops 对内核/对象 BTF 的 size/成员名要求严格；若真机内核 BTF 与离线 vmlinux 不一致，应优先重新生成 vmlinux.h 重编，而不是绕过检查。

## 5. 真机复核命令

```sh
# 需 root；Android 可能没有 bpftool，k90-optd 自带 BTF 解析器，不依赖 bpftool
ls -l /sys/kernel/btf/vmlinux
ls -l /sys/kernel/sched_ext
bpftool btf dump file /sys/kernel/btf/vmlinux format raw | grep -m1 sched_ext_ops

# 与离线 .config 对照（路径按实际构建输出调整）
grep -E '^CONFIG_(SCHED_CLASS_EXT|BPF_SYSCALL|BPF_JIT|DEBUG_INFO_BTF|BPF_EVENTS|PERF_EVENTS|FTRACE|CGROUPS|CGROUP_FREEZER|MEMCG|LRU_GEN|PSI|UCLAMP_TASK|UCLAMP_TASK_GROUP)=' <out>/.config
```

## 6. 仍未验证的部分

- 未连接真机，未执行实际 `bpf(2)` 加载、verifier 检查、struct_ops `reg`/`unreg`、tracepoint attach 与 ringbuf 消费。
- 真实设备可能是原厂 6.6 内核：该内核不具备本项目的 6.18 sched_ext/BTF 配置时，eBPF 必须保持关闭，仅使用纯用户态能力。
- Android 的 SELinux、KernelSU 挂载路径与 sysfs/cgroup 实际布局仍需在目标设备上验证。
