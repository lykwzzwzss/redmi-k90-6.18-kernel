# KernelSU v3.3.1 static compatibility audit — Android 17 GKI 6.18.39 built-in

- Audit ID: `phase2c-v18/ksu-static-audit`
- Date: 2026-12-17 (CST)
- Requested by: lead
- Auditor: ksu-audit
- Constraints honored: read-only on KernelSU and kernel sources; this audit performed no build, no adb/fastboot/flash, no device access, and no network access.
- Build-artifact note: the lead's v18 build completed at `2026-12-17T16:35:29+08:00` with `BUILD_RC=0`. This audit inspected its outputs read-only; it did not create them.
- Abbreviations used below:
  - `[KSU]` = `/home/kokomi/kernel_work/KernelSU-v3.3.1-src`
  - `[KERNEL]` = `/home/kokomi/kernel_work/android17-6.18`
  - `[BUILD]` = `[KERNEL]/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64`
  - `[EVID]` = `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18/evidence/ksu`

**Result: PASS (static audit).** No compile blocker found and no new compatibility source fix required. The only local KernelSU source deviation is the already-applied `KSU_VERSION` fallback pin to `32680` (section 2).

## 0. Executive summary

1. **Source identity is correct.** HEAD is tag `v3.3.1`, commit `0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d`; the clone is shallow with exactly one commit. The upstream tree is clean and the copied tree is byte-identical to it except for the single `Kbuild` version pin (section 1).
2. **Version encoding is `30000 + git rev-list --count HEAD`,** in the kernel Kbuild, in ksud, and in the manager. The shallow clone would produce `30001`, while upstream's no-git fallback would produce `16`; neither matches the stock v3.3.1 kernel. Pinning `32680` is correct: the stock v3.3.1 LKM reports `32680`, stock userspace is `3.3.1` with `uapi: 5`, and the completed v18 `Image` reports version `32680` (section 2).
3. **Kconfig dependencies are satisfied:** `CONFIG_KPROBES=y` and `CONFIG_EXT4_FS=y`; the additional symbols KSU code conditionally uses (`KRETPROBES`, `KALLSYMS_ALL`, SELinux, seccomp, syscall tracepoints) are also enabled. `CONFIG_KSU` is a tristate with `default y`, so `CONFIG_KSU=y` appears automatically in the generated config. No `gki_defconfig` edit is needed, and adding one would break `check_defconfig=minimized` (section 6).
4. **All 6.12/6.14/6.15/6.18 compatibility hazards reviewed have matching 6.18.39 APIs.** The integrated build compiled and linked successfully with zero errors; the v18 `vmlinux` contains 268 symbols whose names start with `ksu_`/`kernelsu_`, including the expected init, supercall, LSM, syscall-hook, and su-compat symbols (sections 4 and 5).
5. **KernelSU is built-in only.** `CONFIG_KSU=y`; no `kernelsu.ko` was produced; `modules.builtin` lists the built-in object as metadata. Do not switch to `CONFIG_KSU=m` (section 6).
6. **`ksu_install_rc_hook` is not a usable verification symbol.** It is `static` in source and was inlined away; it is absent from System.map. Use the global symbols listed in section 5 instead.
7. **Built-in runtime mode is `built-in`.** `KSU_GET_INFO_FLAG_LKM` and `KSU_GET_INFO_FLAG_BUNDLED` are compiled out for `!MODULE`; `ksu_late_loaded` is false; module scripts therefore receive `KSU_RUNTIME_MODE=built-in` (section 7).
8. **Package/signature/UAPI defaults match v3.3.1 userspace:** package `me.weishu.kernelsu`, expected certificate size `0x033b`, expected hash `c371061b...`, and `KERNEL_SU_UAPI_VERSION=5`. Both the package name and hash are present in the built Image (section 7).

## 1. Source identity, copy integrity, and tree state

| Item | Value |
|---|---|
| KernelSU repository | `/home/kokomi/kernel_work/KernelSU-v3.3.1-src` |
| Tag at HEAD | `v3.3.1` |
| Commit | `0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d` |
| Commit date | 2026-10-12 09:53:41 +0800 |
| Shallow state | `.git/shallow` contains the HEAD commit; `git rev-list --count HEAD` = 1 |
| Upstream worktree | clean (`git status --short` empty) |
| Source manifest | `[EVID]/kernelsu_v3.3.1_source.sha256`, 94 regular files, sha256 `4f858ca50b5f5d1a2aa42c7706d4eaa201f722703e3e3bc3e9e368d3ef01e3eb` |
| Copy location | `[KERNEL]/common/drivers/kernelsu` (real directory, not symlink) |
| Copied-tree manifest | `[EVID]/kernelsu_copied_tree.sha256`, 100 files, sha256 `2c056f14ae6e09a43cdb31e1395a6db2c27a3845c9db06e78ed975a9523ba97e` |
| Copy vs upstream | `diff -qr` reports only `Kbuild` differs. Upstream Kbuild sha256 `5057b4c4...`; copy Kbuild sha256 `d4216359...`; this is exactly the version pin in section 2. |
| Kconfig identity | upstream and copy both sha256 `411ed68b70d4757fd8ee8cd74769942ae92dda4699d78247ed1f526506cdca73` |
| Copy hygiene | no symlinks and no `.git` directory under `common/drivers/kernelsu` |
| Baseline `gki_defconfig` | sha256 `887059725669bb5a8abe54386a3ed2d92438e94515b9132ce47f0883f4f10563`, byte-identical to `[EVID]/../pre_v18/gki_defconfig` |

Integration changes present in the kernel tree:

- `[KERNEL]/common/drivers/Kconfig:254` adds `source "drivers/kernelsu/Kconfig"`.
- `[KERNEL]/common/drivers/Makefile:200` adds `obj-$(CONFIG_KSU) += kernelsu/`.
- `[KERNEL]/common/arch/arm64/configs/gki_defconfig` is unchanged.
- `[KERNEL]/soc-repo/configs/sun_perf.bzl:81` contains `"CONFIG_KSU": "y"` (DDK fragment; see section 6).
- `[KERNEL]/common/bazel/modules.bzl` has a pre-existing local modification dated 2026-12-15 13:56:57 (exposes `get_gki_modules_superset`). It is not required by, and not part of, the KernelSU integration; treat it as a separate local delta.

Notes:

- Upstream `[KSU]/kernel/include/uapi` is a symlink to `../../uapi`; its content is identical to the top-level `[KSU]/uapi`. The copy dereferenced this symlink into six regular files (hashes `dffad173...`, `173db5f7...`, `0fd450a0...`, `965766f2...`, `a84726fb...`, `9ec7d551...`). This is the correct copy mode: a preserved relative symlink would point to `common/drivers/uapi` inside the kernel tree and break compilation.
- The 100-vs-94 file count in the manifests is fully explained by those six materialized uapi files; `diff -r` of the copied `include/uapi` against upstream is empty.
- `Kbuild` has no `.git` in the current integration, so its fallback branch is taken; this is why the pin is effective. Do not copy `[KSU]/.git` into `common/drivers/kernelsu`.

## 2. Version encoding and why `32680` is the correct pin

### 2.1 Upstream encoding

- Kernel: `[KSU]/kernel/Kbuild:109` sets `KSU_GIT_VERSION := $(shell cd $(GIT_ROOT) && $(GIT) rev-list --count HEAD ...)`, and `[KSU]/kernel/Kbuild:120-122` computes `KSU_VERSION = 30000 + $(KSU_GIT_VERSION)`.
- Userspace ksud: `[KSU]/userspace/ksud/build.rs:12-33` uses `git rev-list --count HEAD`, adds `30000`, and names the build via `git describe --tags --always`.
- Manager: `[KSU]/manager/build.gradle.kts:18-34` uses the same `30000 + git rev-list --count HEAD` formula for `versionCode` and `git describe` for `versionName`.
- `KSU_VERSION` is compiled into the kernel as `KERNEL_SU_VERSION` (`[KSU]/kernel/include/ksu.h:8`) and returned by `KSU_IOCTL_GET_INFO` (`[KSU]/kernel/supercall/dispatch.c:39-42`) and printed at boot (`[KSU]/kernel/core/init.c:95`).

### 2.2 Observed offline evidence for `32680`

| Evidence | Value |
|---|---|
| Shallow clone count | `git rev-list --count HEAD` = 1 → would produce `30001` |
| Upstream no-git fallback | `-DKSU_VERSION=16` (`[KSU]/kernel/Kbuild:125-129`) |
| Stock v3.3.1 LKM string | `KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu` (`strings [stock kernelsu.ko]`, sha256 `e57ce23d...`, size 330664) |
| Stock boot log (actual device) | `[phase1 mtdoops.md:10179]` `<6>[0.714033][T1] KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu` |
| Stock userspace | `su -v` = `3.3.1:KernelSU`; `ksud --version` = `ksud 3.3.1 (uapi: 5)` (`out_phase2_boot/phase2c_v18_readiness/stock_ksu_modules.txt`) |
| Built v18 `Image` string | `6KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu` (read-only inspection of `[BUILD]/Image`, sha256 `1164b6fd...`) |

The numeric relationship is `30000 + 2680 = 32680`. The `2680` cannot be recomputed from the shallow depth-1 clone, so the audit does not claim independent historical verification of that count. What is verified is that the stock v3.3.1 LKM and the stock userspace pairing use version `32680`, and that the pinned value reproduces that kernel version in the v18 Image.

As an additional consistency check, the stock LKM embeds the same default manager-signature hash `c371061b...` that v3.3.1's Kbuild uses (`[KSU]/kernel/Kbuild:140-141`), and the stock LKM's package name is `me.weishu.kernelsu`. The dump's LKM has vermagic `6.6.127-4k-g46a034eca005-dirty`, whereas the current readiness device kernel is `6.6.118-android15-8-g0908354dac1b` (`out_phase2_boot/phase2c_v18_readiness/READINESS_REPORT.md`); the version/package/hash evidence is therefore taken from both the dump LKM and the separate actual boot log, not from a claim that this particular 6.6.127 .ko matches the current 6.6.118 kernel.

### 2.3 Kbuild git-history assumptions and the applied pin

`[KSU]/kernel/Kbuild:101-129` has these relevant behaviors:

- It computes `GIT_ROOT` from the directory containing `Kbuild` and `KERNEL_GIT_ROOT` from `srctree`.
- If both are non-empty and different, it runs `[ -f .git/shallow ] && git fetch --unshallow` (line 108). This is a network operation and must not be relied upon in an offline build.
- It then sets `KSU_GIT_VERSION` from `rev-list` and marks it valid (lines 109-110).
- If no valid git version exists, it uses the fallback (lines 125-129).

In the present integration the copy sits inside the kernel git repository (`common`), has no nested `.git`, and `GIT_ROOT`/`KERNEL_GIT_ROOT` are therefore either equal or unavailable; the fallback branch is taken and no fetch happens. The completed build's `Image` proves the resulting value is `32680`.

Exact local patch (already applied; also stored at `[EVID]/kernelsu_v3.3.1_version_pin.diff`):

```diff
--- a/kernel/Kbuild
+++ b/kernel/Kbuild
@@ -123,9 +123,11 @@
 $(info -- KernelSU version: $(KSU_VERSION))
 ccflags-y += -DKSU_VERSION=$(KSU_VERSION)
 else
-# If there is no .git directory, use default version
-$(warning "KSU_GIT_VERSION not defined! It is better to make KernelSU a git repository!")
-ccflags-y += -DKSU_VERSION=16
+# Phase 2C-v18 offline build of tag v3.3.1 (0c0fdb960178fa12d80d6cbcfdcb6ad8be6a865d).
+# The exported kernel tree has no full KernelSU git history, so pin the version
+# code that the v3.3.1 manager and stock v3.3.1 LKM report: 30000 + 2680 = 32680.
+$(warning "KSU_GIT_VERSION not defined; using pinned v3.3.1 KSU_VERSION=32680")
+ccflags-y += -DKSU_VERSION=32680
 endif

 KSU_NEW_DCACHE_FLUSH := $(shell grep -q __flush_dcache_area $(srctree)/arch/arm64/include/asm/cacheflush.h ; echo $$?)
```

### 2.4 Is there a better way?

- The authoritative upstream way is to build from a full git clone at `v3.3.1` so line 109 computes the count. That history is not present offline (depth 1; one commit), and the task forbids using the network. The pin reconstructs the observed stock value.
- Passing `KSU_VERSION=32680` as a make variable is not a substitute for patching: the no-git fallback line hardcodes `-DKSU_VERSION=16`, and Kleaf exposes no generic make-variable passthrough for this target. Patching the fallback is simpler and deterministic.
- Adding a new Kconfig symbol or changing the `default y` would be a larger, non-upstream change and would interact with the Kconfig/defconfig flow; it is not recommended.
- **Recommendation:** keep this pin, record it as the one local KernelSU source patch, and ensure `common/drivers/kernelsu/.git` never exists. If an exact-history build becomes possible later, reverting this single hunk restores upstream behavior.

## 3. Kconfig, object list, and compile flags

### 3.1 Kconfig

`[KSU]/kernel/Kconfig:5-9`:

- `config KSU` is a `tristate` with `depends on KPROBES && EXT4_FS` and `default y`.
- The Kconfig help notes that `EXT4_FS` is needed for `ext4_unregister_sysfs`; the direct call is at `[KSU]/kernel/runtime/boot_event.c:39,57`, reached from `[KSU]/kernel/supercall/dispatch.c:525-552`.
- `KSU_DEBUG` (bool, default n), `KSU_DISABLE_MANAGER` (bool, default n), `KSU_DISABLE_POLICY` (bool, default n), and `KSU_X86_PATCH_SYSCALL_DISPATCHER` (X86_64-only, default n) are the remaining options.

Generated v18 config (`[BUILD]/kernel_aarch64_dot_config`):

```text
7582:CONFIG_KSU=y
7583:# CONFIG_KSU_DEBUG is not set
7584:# CONFIG_KSU_DISABLE_MANAGER is not set
7585:# CONFIG_KSU_DISABLE_POLICY is not set
```

Supporting symbols in the generated config: `CONFIG_KPROBES=y` (773), `CONFIG_KRETPROBES=y` (778), `CONFIG_EXT4_FS=y` (7599), `CONFIG_KALLSYMS=y` / `CONFIG_KALLSYMS_ALL=y` (298/300), `CONFIG_MODULES=y` (920), `CONFIG_SECCOMP=y` / `CONFIG_SECCOMP_FILTER=y` (820/821), `CONFIG_SECURITY_SELINUX=y` / `CONFIG_SECURITY_SELINUX_DEVELOP=y` (7851/7853), `CONFIG_HAVE_SYSCALL_TRACEPOINTS=y` (8582), `CONFIG_KPROBE_EVENTS=y` (8610).

### 3.2 Objects

`[KSU]/kernel/Kbuild:1-57` defines 36 objects for the default arm64 configuration. The list is:

- Always: `core/init.o`; `feature/kernel_umount.o`, `module_blacklist.o`, `sulog.o`, `sucompat.o`; `hook/lsm_hook.o`, `setuid_hook.o`, `syscall_event_bridge.o`, `syscall_hook_manager.o`, `tp_marker.o`; arm64 `hook/arm64/patch_memory.o` and `hook/arm64/syscall_hook.o` (selected by architecture at lines 13-22); `infra/file_wrapper.o`, `event_queue.o`, `seccomp_cache.o`, `su_mount_ns.o`, `symbol_resolver.o`.
- Manager objects (lines 30-34): `manager/apk_sign.o`, `pkg_observer.o`, `throne_tracker.o` (compiled because `CONFIG_KSU_DISABLE_MANAGER` is not set).
- Policy, runtime, SELinux, sulog, supercall: `policy/allowlist.o`, `app_profile.o`, `feature.o`; `runtime/boot_event.o`, `ksud_integration.o`; `selinux/selinux.o`, `rules.o`, `sepolicy.o`; `sulog/event.o`, `fd.o`; `supercall/dispatch.o`, `perm.o`, `supercall.o`.
- Features: `feature/adb_root.o`, `selinux_hide.o`, `shell_su_adb_only.o`.

`[KSU]/kernel/Kbuild:93` emits `obj-$(CONFIG_KSU) += kernelsu.o`, producing the composite object `drivers/kernelsu/kernelsu.o` when `CONFIG_KSU=y`.

### 3.3 Flags

- In-tree include paths: `-I$(srctree)/security/selinux`, `-I$(srctree)/security/selinux/include`, `-I$(objtree)/security/selinux`, and `-include $(srctree)/include/uapi/asm-generic/errno.h` (`[KSU]/kernel/Kbuild:74-75`).
- Header root: for in-tree builds, `KSU_KERNEL_DIR` resolves to `$(srctree)/$(src)` (lines 83-89); `-I$(KSU_KERNEL_DIR)` and `-I$(KSU_KERNEL_DIR)/include` are added (line 91).
- Version/package/signature defines: `-DKSU_VERSION=$(KSU_VERSION)`, `-DKSU_PACKAGE_NAME=\"$(KSU_PACKAGE_NAME)\"`, `-DEXPECTED_SIZE=$(KSU_EXPECTED_SIZE)`, `-DEXPECTED_HASH=\"$(KSU_EXPECTED_HASH)\"`, `-DKSU_IS_PR_BUILD=$(KSU_IS_PR_BUILD)`, and `-DKSU_NEW_DCACHE_FLUSH=$(KSU_NEW_DCACHE_FLUSH)` (`[KSU]/kernel/Kbuild:148-153`).
- `KSU_NEW_DCACHE_FLUSH` is the exit status of `grep -q __flush_dcache_area $(srctree)/arch/arm64/include/asm/cacheflush.h` (`[KSU]/kernel/Kbuild:131-132`). The name is counter-intuitive: 1 means the old helper is absent. In 6.18 the header has no `__flush_dcache_area`, so the value is 1 and `[KSU]/kernel/hook/arm64/patch_memory.c:92-103` uses `dcache_clean_inval_poc()` and `caches_clean_inval_pou()`.
- Warning suppressions added to the KSU object build: `-Wno-strict-prototypes -Wno-int-conversion -Wno-gcc-compat -Wno-missing-prototypes -Wno-declaration-after-statement -Wno-unused-function` (`[KSU]/kernel/Kbuild:155-156`). The kernel global flags include `-fsanitize=kcfi`, `-Werror`, and the usual `-Wmissing-declarations`; the build still compiled without warnings-as-errors in the KSU directory.
- The `KBUILD_EXTMOD` block (`[KSU]/kernel/Kbuild:59-72`) only matters for standalone module builds; it was not used for this in-tree build. For built-in mode the Kconfig values are supplied by the kernel's generated `autoconf.h`.

## 4. GKI 6.18.39 compatibility audit

Target identification: `[KERNEL]/common/Makefile:2-5` is `VERSION=6`, `PATCHLEVEL=18`, `SUBLEVEL=39`; the built `Image` release string is `Linux version 6.18.39-android17-6-maybe-dirty-4k`.

| Area | KernelSU v3.3.1 location | 6.18.39 target evidence | Compile blocker? |
|---|---|---|---|
| Kconfig dependencies | `[KSU]/kernel/Kconfig:5-9` | `CONFIG_KPROBES=y`, `CONFIG_EXT4_FS=y` in the generated config | No |
| 6.18 external-module source root | `[KSU]/kernel/Kbuild:77-89`; KMI special case `[KSU]/kernel/Makefile:4-10` | In-tree `KSU_KERNEL_DIR` path at Kbuild:83-89 used; Kbuild recognizes its own `srcroot` for LKM | No |
| `__flush_dcache_area` removal | `[KSU]/kernel/Kbuild:131-132`; `[KSU]/kernel/hook/arm64/patch_memory.c:92-103` | No `__flush_dcache_area` in `[KERNEL]/common/arch/arm64/include/asm/cacheflush.h`; `dcache_clean_inval_poc` and `caches_clean_inval_pou` are declared at lines 72-74 | No |
| arm64 text patching headers | `[KSU]/kernel/hook/patch_memory.h:13-19` | `[KERNEL]/common/arch/arm64/include/asm/text-patching.h` exists (6.13+ include path) | No |
| LSM static calls (6.12+) | `[KSU]/kernel/hook/lsm_hook.c:76-85,138-278`; `[KSU]/kernel/hook/lsm_hook.h:8-12` | `struct lsm_static_call` fields `key/trampoline/hl/active` at `[KERNEL]/common/include/linux/lsm_hooks.h:51-56`; table at 67-72; `static_calls_table` extern at 175; `lsm_active_cnt` at `[KERNEL]/common/security/security.c:329`; `__static_call_update` prototype at `[KERNEL]/common/include/linux/static_call.h:181` | No |
| LSM names resolved at runtime | `[KSU]/kernel/hook/lsm_hook.c:139-159` | `static_calls_table` and `lsm_active_cnt` exist in built System.map; `CONFIG_KALLSYMS_ALL=y` | No |
| SELinux cred structure (6.18) | `[KSU]/kernel/selinux/selinux.c:31-35,172-176`; `[KSU]/kernel/feature/selinux_hide.c:89-90` | `struct cred_security_struct` at `[KERNEL]/common/security/selinux/include/objsec.h:38-46`; `selinux_cred()` returns it at 177-180 | No |
| SELinux state and API signatures | `[KSU]/kernel/selinux/rules.c:24-41`; `[KSU]/kernel/selinux/selinux.c:94-111` | `selinux_state` at `[KERNEL]/common/security/selinux/include/security.h:94-110`; `avc_ss_reset(u32)` at `include/avc_ss.h:13`; `selinux_status_update_policyload(u32)` at `security.h:395`; `avc_has_perm(u32,u32,u16,u32,struct common_audit_data *)` at `include/avc.h:140`; `security_bounded_transition(u32,u32)` at `security.h:325`; `security_secid_to_secctx` / `security_secctx_to_secid` / `security_release_secctx` use `struct lsm_context` at `include/linux/security.h:233,570-574` (KSU's <6.14 wrapper is not used on 6.18) | No |
| SELinux policy internals | `[KSU]/kernel/selinux/sepolicy.c`; `[KSU]/kernel/selinux/rules.c`; `[KSU]/kernel/selinux/selinux.c:934-955` | `struct selinux_policy` at `[KERNEL]/common/security/selinux/ss/services.h:26-31`; `policydb` fields at `ss/policydb.h:236-320`; `policydb_read/write` at 328-329; `sidtab_context_to_sid` at `ss/sidtab.h:135`; the `android_netlink_*` policy-fixup block is correctly skipped for >=6.18 because those fields are absent from the 6.18 `policydb` | No |
| SELinux internal functions resolved by kallsyms | `[KSU]/kernel/feature/selinux_hide.c:66-74,396-410,541` | `security_dump_masked_av` and `context_struct_compute_av` exist as local text symbols in built System.map; their signatures match (`[KERNEL]/common/security/selinux/ss/services.c:91-95,458-464`). `write_op` and `sel_handle_status_ops` exist as local data symbols; `selinux_setprocattr` exists. `CONFIG_KALLSYMS_ALL=y` makes them available. | No |
| Syscall hook dispatch (arm64) | `[KSU]/kernel/hook/arm64/syscall_hook.c:145-166,200-220`; `[KSU]/kernel/hook/syscall_hook_manager.c:95-155` | `sys_call_table` is `extern const syscall_fn_t[]` at `[KERNEL]/common/arch/arm64/include/asm/syscall.h:14`, used at `arch/arm64/kernel/syscall.c:151`; `__arm64_sys_ni_syscall` at `arch/arm64/kernel/sys.c:41,61`; `sys_enter` tracepoint is `(struct pt_regs *, long)` at `include/trace/events/syscalls.h:18-38`; `register_trace_prio_sys_enter` is available; `syscall_regfunc`/`syscall_unregfunc` at `include/linux/tracepoint.h:135-136` | No |
| arm64 pt_regs and compat helpers | `[KSU]/kernel/hook/syscall_hook_manager.c:99-104`; `[KSU]/kernel/include/arch.h` | `pt_regs.syscallno` at `[KERNEL]/common/arch/arm64/include/asm/ptrace.h:166-168`; `is_compat_task()` at `asm/compat.h:89`; `set_task_syscall_work` / `SYSCALL_WORK_SYSCALL_TRACEPOINT` at `include/linux/thread_info.h:43,52,164,180` | No |
| File wrapper `file_operations` | `[KSU]/kernel/infra/file_wrapper.c:345-416` | 6.18 `struct file_operations` still has `read`, `write`, `read_iter`, `write_iter`, `iopoll`, `iterate_shared`, `get_unmapped_area`, `splice_eof`, `setlease`, `fop_flags` (`[KERNEL]/common/include/linux/fs.h:2277-2316`); `dentry_open_nonotify` exists at `fs.h:2895-2897`; `fops_put` at `fs.h:2761` | No |
| File ops required for 6.14+ | `[KSU]/kernel/include/util.h:63-81` | `dentry_open_nonotify` used for >=6.14; present in 6.18 | No |
| seccomp struct/cache layout | `[KSU]/kernel/infra/seccomp_cache.c:18-31`; `[KSU]/kernel/policy/app_profile.c:104` | `struct seccomp` with `filter_count` at `[KERNEL]/common/include/linux/seccomp_types.h:22-26`; 6.18 `struct seccomp_filter` layout matches KSU's local definition (`kernel/seccomp.c:224-236`: refs, users, log, wait_killable_recv, cache, prev, prog, notif, notify_lock, wqh); `seccomp_filter_release(struct task_struct *)` at `kernel/seccomp.c:570` and `include/linux/seccomp.h:76` | No |
| path_umount / ext4 | `[KSU]/kernel/feature/kernel_umount.c:44-68`; `[KSU]/kernel/runtime/boot_event.c:39,57` | `path_umount(const struct path *, int)` at `[KERNEL]/common/fs/namespace.c:2036`; `ext4_unregister_sysfs(struct super_block *)` at `fs/ext4/ext4.h:3752` and `fs/ext4/sysfs.c:604`; both are direct calls valid for built-in use | No |
| kallsyms helpers | `[KSU]/kernel/infra/symbol_resolver.c:57-76,141-173` | `kallsyms_on_each_symbol`, `kallsyms_on_each_match_symbol`, `kallsyms_lookup_name`, `kallsyms_lookup_size_offset` declared at `[KERNEL]/common/include/linux/kallsyms.h:72-80`; present in built System.map. For built-in, direct references link even where not exported. | No |
| module APIs | `[KSU]/kernel/core/init.c:13-15,204-240`; `[KSU]/kernel/supercall/dispatch.c:44-50` | KSU's only module-conditional paths are under `#ifdef MODULE`; built-in link is unaffected. `THIS_MODULE` is not dereferenced outside `#ifdef MODULE`; `kobject_del` at `core/init.c:196-199` is module-only. | No |
| KCFI / CFI | `[KSU]/kernel/hook/arm64/syscall_hook.c:145`; `[KSU]/kernel/feature/selinux_hide.c:1211`; compile flags | Kernel has `CONFIG_CFI=y` (`kernel_aarch64_dot_config:839`) and compiled with `-fsanitize=kcfi`; KSU's `__nocfi` annotations are present; build succeeded | No |

**Compile-blocker verdict: none.** No KernelSU source change is required for 6.18.39 compatibility beyond the version pin. The lead's build completed successfully with `BUILD_RC=0`; the resulting Image/vmlinux contain all reviewed symbols and version 32680. The build had `CONFIG_LTO_NONE=y` and `CONFIG_CFI=y`.

### 4.1 KMI generation 6 / 6.18.65 note

- Local facts: `[KERNEL]/common/build.config.constants:1-2` has `BRANCH="android17-6.18"` and `KMI_GENERATION=6`; the built release is `6.18.39-android17-6-maybe-dirty-4k`. So this 6.18.39 tree already carries the Android 17 KMI-generation-6 build metadata.
- `[KSU]/kernel/Makefile:4-10` special-cases `android17-6.18` for its external-module `M=`/`MO=` invocation, and `[KSU]/kernel/Kbuild:77-89` handles the 6.18 `srcroot` variable. These are the v3.3.1 source's 6.18 compatibility accommodations.
- The task brief's claim about post-v3.3.1 upstream work for a 6.18.65 KMI-generation-6 split (issue #4060 / PR #4079) could not be independently verified offline; the target tree is 6.18.39 and contains no such split. There is no basis in this tree to move off tag v3.3.1.
- For this task KSU is built into vmlinux. It does not use module KMI generation, vermagic, or the GKI module load path, so KMI-generation module splitting is moot. Additionally, KSU defines no `EXPORT_SYMBOL` and therefore adds no entries to the KMI symbol surface; the build ran with `kmi_symbol_list_strict_mode = True` and `trim_nonlisted_kmi = True` and completed successfully.

## 5. Verification symbols and boot signature

All symbols below were verified in `[BUILD]/System.map` from the completed v18 build. Addresses are examples from this build and will move with any rebuild; names, linkage, and roles are the stable checks.

### 5.1 Recommended global symbols (type `T`)

| Symbol | Source definition | Observed in v18 System.map | Role |
|---|---|---|---|
| `kernelsu_init` | `[KSU]/kernel/core/init.c:93` (`int __init`) | `ffffffc08231d534 T` | Built-in module entry; prints the version line and installs all hooks |
| `ksu_ksud_init` | `[KSU]/kernel/runtime/ksud_integration.c:653` (`void __init`) | `ffffffc08231dcf8 T` | Registers the `read`/`fstat` syscall hooks and `input_event` kprobe |
| `ksu_supercalls_init` | `[KSU]/kernel/supercall/supercall.c:147` (`void __init`) | `ffffffc08231de68 T` | Registers the legacy-supercall `__arm64_sys_reboot` kprobe |
| `ksu_supercall_handle_ioctl` | `[KSU]/kernel/supercall/dispatch.c:874` | `ffffffc0810c03b0 T` | Supercall ioctl dispatcher |
| `ksu_install_fd` | `[KSU]/kernel/supercall/supercall.c:84` | `ffffffc0810c3c10 T` | Installs the `[ksu_driver]` anon-inode fd; used by the legacy probe |
| `ksu_install_su_fd` | `[KSU]/kernel/supercall/supercall.c:89` | `ffffffc0810c3d68 T` | Installs the su-session fd |
| `ksu_handle_execveat_ksud` | `[KSU]/kernel/runtime/ksud_integration.c:150` | `ffffffc0810bb3a4 T` | `/system/bin/init` second-stage and zygote exec hook |
| `ksu_handle_setresuid` | `[KSU]/kernel/hook/setuid_hook.c:24` | `ffffffc08009eef4 T` | setresuid hook; manager fd/seccomp/umount handling |
| `ksu_syscall_hook_manager_init` | `[KSU]/kernel/hook/syscall_hook_manager.c:128` (`void __init`) | `ffffffc08231d884 T` | Registers syscall hooks and the `sys_enter` tracepoint |
| `ksu_syscall_hook_init` | `[KSU]/kernel/hook/arm64/syscall_hook.c:200` (`void __init`) | `ffffffc08231d97c T` | Resolves `sys_call_table` and installs the dispatcher in an `ni_syscall` slot |
| `ksu_lsm_hook` | `[KSU]/kernel/hook/lsm_hook.c:87` | `ffffffc0810b3268 T` | Runtime LSM static-call patch helper |
| `ksu_handle_execve_sucompat` | `[KSU]/kernel/feature/sucompat.c:259` | `ffffffc0810b2d80 T` | execve su compatibility |
| `ksu_handle_execveat_sucompat` | `[KSU]/kernel/feature/sucompat.c:265` | `ffffffc0810b3088 T` | execveat su compatibility |
| `ksu_handle_faccessat_sucompat` | `[KSU]/kernel/feature/sucompat.c:91` | `ffffffc0810b2a60 T` | faccessat su redirection |
| `ksu_handle_stat_sucompat` | `[KSU]/kernel/feature/sucompat.c:126` | `ffffffc0810b2bf0 T` | stat/newfstatat su redirection |
| `ksu_handle_umount` | `[KSU]/kernel/feature/kernel_umount.c:75` | `ffffffc0810b2760 T` | Kernel umount hook |
| `ksu_syscall_table_hook` | `[KSU]/kernel/hook/arm64/syscall_hook.c:51` | `ffffffc0810b4f64 T` | Patches one syscall table entry |
| `kernelsu_exit` | `[KSU]/kernel/core/init.c:204` (`void __exit`) | `ffffffc082336c14 T` | Module exit; only relevant to the exit path |

### 5.2 Static/local symbols and data

| Symbol | Source | Observed in v18 System.map | Notes |
|---|---|---|---|
| `ksu_syscall_dispatcher` | `[KSU]/kernel/hook/arm64/syscall_hook.c:145` (`static long __nocfi`) | `ffffffc0810b566c t` | Present; internal dispatcher |
| `ksu_install_rc_hook` | `[KSU]/kernel/runtime/ksud_integration.c:426` (`static void`) | **absent** | Inlined into `ksu_handle_sys_read`; do not use for verification |
| `ksu_syscall_table` | `[KSU]/kernel/hook/arm64/syscall_hook.c:13` | `ffffffc082a92478 B` | Global data; resolved `sys_call_table` pointer |
| `ksu_dispatcher_nr` | `[KSU]/kernel/hook/arm64/syscall_hook.c:14` | `ffffffc082947818 D` | Global data; stolen `ni_syscall` slot |
| `backup_sepolicy` | `[KSU]/kernel/selinux/rules.c:18` | `ffffffc082a940f0 B` | Global data; SELinux backup policy |
| `ksu_cred` | `[KSU]/kernel/core/init.c:75` | `ffffffc082a922c0 B` | Global data; KSU credentials |
| `ksu_late_loaded` | `[KSU]/kernel/core/init.c:76` | `ffffffc082a922bc B` | Global data; false for built-in |

### 5.3 Boot signature

- Source: `[KSU]/kernel/core/init.c:95` — `pr_info("welcome to KernelSU version " __stringify(KERNEL_SU_VERSION) ", package name " KSU_PACKAGE_NAME "\n");`.
- The `pr_fmt` prefix `KernelSU: ` comes from `[KSU]/kernel/include/klog.h:8`.
- Expected dmesg content: `KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu`.
- Observed in `[BUILD]/Image` and `[BUILD]/vmlinux`: `6KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu` (the leading `6` is the printk level token in the string section; dmesg renders `<6>[time][T1] KernelSU: welcome...`).
- `module_init(kernelsu_init)` is at `[KSU]/kernel/core/init.c:238`; for built-in it becomes a device initcall, so the line appears during kernel init, before user-space `/init`. The early `kernelsu_init_early` wrapper is only for the module/stack-protector case (`[KSU]/kernel/core/init.c:34-72,235-239`).
- Runtime mode is built-in; see section 7.

### 5.4 Symbols already verified as present (for hook resolution)

The following names are looked up by KSU at runtime via `kallsyms` and all exist in the built System.map (type and address shown in `[EVID]/kernelsu_v18_build_evidence.txt`): `static_calls_table` (D), `lsm_active_cnt` (D), `security_dump_masked_av` (t), `context_struct_compute_av` (t), `write_op` (d), `sel_handle_status_ops` (d), `selinux_setprocattr` (t), `syscall_regfunc` (T), `syscall_unregfunc` (T), `__arm64_sys_ni_syscall` (T), `sys_call_table` (D), `__arm64_sys_reboot` (T), `input_event` (T), `seccomp_filter_release` (T), `path_umount` (T), `ext4_unregister_sysfs` (T), `kallsyms_on_each_match_symbol` (T), `kallsyms_lookup_name` (T).

The reliance on these symbols is covered by `CONFIG_KALLSYMS_ALL=y` (`[BUILD]/kernel_aarch64_dot_config:300`).

Suggested verification commands after any rebuild:

```bash
B=/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64
grep -n '^CONFIG_KSU=' "$B/kernel_aarch64_dot_config"
grep -n 'kernelsu' "$B/modules.builtin"
grep -E ' (kernelsu_init|ksu_ksud_init|ksu_supercalls_init|ksu_handle_execveat_ksud|ksu_handle_setresuid|ksu_supercall_handle_ioctl|ksu_install_fd|ksu_lsm_hook|ksu_syscall_hook_manager_init|ksu_syscall_hook_init)$' "$B/System.map"
strings -a "$B/Image" | grep -m1 'welcome to KernelSU'
find "$B/.." -name 'kernelsu.ko'
```

## 6. Config verification, check_defconfig, and built-in vs module

### 6.1 Config difference and where `CONFIG_KSU=y` comes from

Comparing `[EVID]/../pre_v18/kernel_aarch64.config` (pre-KSU baseline) with `[BUILD]/kernel_aarch64_dot_config` yields only the KernelSU menu block: `CONFIG_KSU=y`, `# CONFIG_KSU_DEBUG is not set`, `# CONFIG_KSU_DISABLE_MANAGER is not set`, and `# CONFIG_KSU_DISABLE_POLICY is not set` (normal diff = 10 lines: one add-range header plus 9 added lines consisting of a blank line, the menu header/footer, and the four KSU values). No other option changed. `gki_defconfig` is byte-identical to the pre-KSU baseline.

`CONFIG_KSU` is not written in `gki_defconfig`; it becomes `y` because `[KERNEL]/common/drivers/Kconfig:254` sources the KernelSU Kconfig and `[KSU]/kernel/Kconfig:5-7` has `default y` with satisfied `KPROBES && EXT4_FS` dependencies. The `soc-repo/configs/sun_perf.bzl` `CONFIG_KSU: "y"` entry is a DDK config fragment; it does not drive `//common:kernel_aarch64_dist`, and the generated v18 GKI config proves KSU is enabled independently of it (the target uses `defconfig = arch/arm64/configs/gki_defconfig` at `[KERNEL]/common/BUILD.bazel:240-267`).

### 6.2 `check_defconfig=minimized`

- `common_kernels.bzl:191-193` selects `check_defconfig = "minimized"` for `kernel_aarch64` when no pre-defconfig fragments are used and the GKI build-config-fragment flag is unset (the case here).
- The minimized check runs `make savedefconfig` and diffs the result against the source defconfig (`[KERNEL]/build/kernel/kleaf/impl/kernel_config.bzl:63-123`; shell implementation `[KERNEL]/build/kernel/_setup_env.sh:254-266`).
- Because `CONFIG_KSU=y` is the Kconfig default, adding `CONFIG_KSU=y` to `gki_defconfig` would not change the resulting `.config`; `savedefconfig` would omit the default-valued symbol, and the diff against the edited defconfig would fail. The current untouched `gki_defconfig` passes, as evidenced by the successful config action and full build.
- **Recommendation:** do not add `CONFIG_KSU=y` to `gki_defconfig` (and do not add a pre-defconfig fragment). Rely on the Kconfig default, verify `CONFIG_KSU=y` in the generated config, and record that verification. A post-defconfig fragment could make the selection explicit but is unnecessary and adds Bazel churn.

### 6.3 Built-in vs module artifacts

| Check | v18 result |
|---|---|
| `CONFIG_KSU` | `y` |
| `kernelsu.ko` under the common kernel build output | **not present** (`find ... -name kernelsu.ko` is empty) |
| `modules.builtin` | line 456: `kernel/drivers/kernelsu/kernelsu.ko` |
| `modules.builtin.modinfo` | `kernelsu.file=drivers/kernelsu/kernelsu`, `kernelsu.license=GPL`, `kernelsu.author=weishu`, `kernelsu.description=Android KernelSU`, `kernelsu.parmtype=allow_shell:bool`, `kernelsu.parmtype=norc:bool`, `kernelsu.import_ns=VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver` |
| Module install tree | no `kernelsu.ko` under `common/kernel_aarch64_modules_install` or elsewhere in the common target output; `modules.order` is not retained in this target output |
| Symbol visibility | `kernelsu_init`, `ksu_ksud_init`, `ksu_supercalls_init`, etc. are in System.map as `T` |

The `modules.builtin` line can be misread as a module artifact. It is the kernel's manifest of built-in module objects; the path ends in `.ko` by naming convention, but there is no loadable file. This is expected for a built-in composite object with `MODULE_LICENSE`/`MODULE_AUTHOR`/`MODULE_DESCRIPTION` and module parameters. A `CONFIG_KSU=m` build would instead produce `drivers/kernelsu/kernelsu.ko`, place it in `modules.order` and the module install tree/ramdisk, and emit a `modinfo`-readable `.ko` with a 6.18 vermagic. The v18 build did none of that.

## 7. Package name, signature defaults, UAPI, and `KSU_RUNTIME_MODE`

- Build defaults in `[KSU]/kernel/Kbuild:134-151`: `KSU_IS_PR_BUILD ?= 0`, `KSU_PACKAGE_NAME ?= me.weishu.kernelsu`, `KSU_EXPECTED_SIZE ?= 0x033b`, `KSU_EXPECTED_HASH ?= c371061b19d8c7d7d6133c6a9bafe198fa944e50c1b31c9d8daa8d7f1fc2d2d6`. With `KSU_IS_PR_BUILD=0`, the package is `me.weishu.kernelsu` (not the `.pr` variant).
- Observed in `[BUILD]/Image`: the expected-hash string `c371061b...` and package `me.weishu.kernelsu` are both present; the boot string includes the package name. The stock v3.3.1 LKM also embeds the same hash string, consistent with matching userspace.
- UAPI: kernel `[KSU]/uapi/supercall.h:13` defines `KERNEL_SU_UAPI_VERSION = 5`; the stock device reports `ksud 3.3.1 (uapi: 5)`. Kernel-side `do_get_info` returns `KERNEL_SU_UAPI_VERSION` (`[KSU]/kernel/supercall/dispatch.c:39-62`); userspace `ensure_uapi_version_matched()` rejects a mismatch (`[KSU]/userspace/ksud/src/ksucalls.rs:202-210`).
- Built-in runtime flags: in `[KSU]/kernel/supercall/dispatch.c:44-50` and 75-81, `KSU_GET_INFO_FLAG_LKM` and `KSU_GET_INFO_FLAG_BUNDLED` are inside `#ifdef MODULE`. They are absent in the built-in build. `ksu_late_loaded` is set `false` for non-module builds (`[KSU]/kernel/core/init.c:112-116`), so `KSU_GET_INFO_FLAG_LATE_LOAD` is also clear, and `KSU_IS_PR_BUILD` is 0. `modules.builtin.modinfo` has no `bundled` parameter, consistent with built-in.
- Resulting userspace view: `ksucalls::runtime_mode()` returns `built-in` when neither late-load nor LKM is set (`[KSU]/userspace/ksud/src/ksucalls.rs:192-200`); `KSU_RUNTIME_MODE` is set to that value for module scripts (`[KSU]/userspace/ksud/src/module.rs:71`). The manager's `is_lkm()`/`is_lkm_bundled()` similarly see built-in.

## 8. Residual risks and recommendations

1. **Keep built-in (`CONFIG_KSU=y`).** Do not switch to `m`. Besides avoiding the module KMI/vermagic path, built-in links direct references to non-exported symbols (`path_umount`, `ext4_unregister_sysfs`, `kallsyms_lookup_name`, `seccomp_filter_release`, SELinux internals) that work in vmlinux but would need modpost/LKM treatment. The built-in modinfo also records `import_ns=VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver`, while 6.18 exports `dentry_open` under namespace `ANDROID_GKI_VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver` (`[KERNEL]/common/fs/open.c:1130`); this is irrelevant for built-in linkage but is another reason not to flip to `=m` without a dedicated LKM review.
2. **Keep `CONFIG_KALLSYMS_ALL=y`.** KSU resolves several static/internal symbols by name (`static_calls_table`, `lsm_active_cnt`, `security_dump_masked_av`, `context_struct_compute_av`, `write_op`, `sel_handle_status_ops`, `selinux_setprocattr`, `syscall_regfunc`, `syscall_unregfunc`). All exist and are listed in `[EVID]/kernelsu_v18_build_evidence.txt`. Removing `KALLSYMS_ALL` would compile but could break runtime hook installation.
3. **Keep the copy free of `.git`.** The version pin is only in the no-git fallback. A nested `.git` would trigger the `git fetch --unshallow` path in `[KSU]/kernel/Kbuild:108` (network) and could compute the shallow count 1 (`30001`) if the fetch fails. Current state has no `.git`; no fetch occurred, and the Image shows 32680.
4. **Do not add `CONFIG_KSU=y` to `gki_defconfig` while `check_defconfig=minimized` is active.** It would be dropped by `savedefconfig` and fail the check. The Kconfig default is sufficient and was verified in the actual build.
5. **`sun_perf.bzl` is not the GKI Image enabler.** It is a DDK config fragment; the GKI target uses `gki_defconfig`. The current `sun_perf.bzl:81` addition can be kept for DDK config consistency or dropped as unnecessary for the Image; it is not what produced `CONFIG_KSU=y` in `[BUILD]/kernel_aarch64_dot_config`.
6. **Side effect on other targets.** Because `CONFIG_KSU` is global `default y`, any other config sourcing `drivers/Kconfig` and satisfying `KPROBES && EXT4_FS` (for example an x86_64 GKI build) will also enable KSU. On x86_64, `[KSU]/kernel/core/init.c:34-36` has a compile-time `#error` unless `X86_FEATURE_INDIRECT_SAFE` is available or `CONFIG_KSU_X86_PATCH_SYSCALL_DISPATCHER` is enabled. This does not affect the requested arm64 target (build succeeded), but if the same tree later builds x86_64 targets, expect KSU to turn on and budget for that check.
7. **Preexisting unrelated local delta.** `[KERNEL]/common/bazel/modules.bzl` is modified (dated 2026-12-15) and did not originate from this KernelSU work. If the final deliverable claims a minimal diff, document or separately review it; it is not needed for the KSU built-in build.
8. **Runtime validation is still pending on real hardware.** This audit is static plus build-artifact inspection; it did not connect to a device. After booting v18, verify: (a) dmesg contains `KernelSU: welcome to KernelSU version 32680, package name me.weishu.kernelsu`; (b) `su`, manager detection, and supercalls work; (c) the stock init_boot's `ksuinit` legacy probe reports the built-in KSU and prints its skip path instead of trying to load the 6.6 `kernelsu.ko`. The built-in KSU registers the legacy `__arm64_sys_reboot` kprobe from `ksu_supercalls_init` during initcall time, and `do_get_info` reports 32680; the symbol is present in System.map, but the actual `ksuinit` message and boot behavior remain to be confirmed on the target. The stock boot log shows the contrasting LKM path (`ksuinit` loading `kernelsu.ko`, then version 32680 at `[phase1 mtdoops.md:10169-10179]`).
9. **Version pin is an inference on the commit count.** The stock value 32680 is solid; the decomposition `30000 + 2680` is inferred and cannot be verified offline from the depth-1 history. Keep the pin and the evidence; if full history becomes available, the upstream formula can be used to confirm.

## 9. Evidence index and hashes

| Artifact | Path | SHA256 |
|---|---|---|
| Audit report | `[EVID]/kernelsu_v3.3.1_static_audit.md` | in `[EVID]/kernelsu_v3.3.1_static_audit.md.sha256` (written after this file) |
| Stock version evidence | `[EVID]/kernelsu_v3.3.1_stock_version_evidence.txt` | `ea1825902b8d7efcc19356323db128de5a52bf2b637a8ceb5b0bf94a88a49c9b` |
| Build evidence | `[EVID]/kernelsu_v18_build_evidence.txt` | `a19bb22db3773c19825c7658fba83bac03c3722da6f6c03ee03199350b85fd81` |
| Version pin diff | `[EVID]/kernelsu_v3.3.1_version_pin.diff` | `a7e4f7f690c10e3e7d4773386f381be21b8d08a6594109f2fb65a0a0ebfaedab` |
| Source manifest | `[EVID]/kernelsu_v3.3.1_source.sha256` | `4f858ca50b5f5d1a2aa42c7706d4eaa201f722703e3e3bc3e9e368d3ef01e3eb` |
| Copied-tree manifest | `[EVID]/kernelsu_copied_tree.sha256` | `2c056f14ae6e09a43cdb31e1395a6db2c27a3845c9db06e78ed975a9523ba97e` |
| Git state record | `[EVID]/kernelsu_git_state.txt` | `8048f1fe0fe722bfa6bb39afed672ed4903f3e6a4d8e1a0dea911cd72ecf7781` |
| Build log | `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18_build.log` | `6a4a555a443b89a23a8891bf56e011804530bf77583622fa3d27d60eac71f0b0` |
| Built `Image` | `[BUILD]/Image` | `1164b6fd0ba31fb363b62af95b41a671f5f7f1be8efc9a4bf55b2172cab6c123` |
| Built `vmlinux` | `[BUILD]/vmlinux` | `ed096363ca6aee84a5b5cfb781c07622e233a9942d6118208158daa93d137dd6` |
| Built `System.map` | `[BUILD]/System.map` | `12b8043fcb0211e4886353c44c8364f8ab03e5e4f5288614154174701d39c75b` |
| Generated config (copy) | `[BUILD]/kernel_aarch64_dot_config` | `002ced95d9c3c5cd7d36adc5dcf7360ef1a1ebb93d2b002b6561e75df8964c9e` |
| Stock 6.6 LKM | `/home/kokomi/projects/k90kernel/k90_annibale_dump/modules/init_boot/kernelsu.ko` | `e57ce23de951be6b0dee5030f6724322fed126aa4af71828994437bfb0bb61ad` |

Build command (from `out_phase2_boot/phase2c_v18/evidence/build/build_command_v18_kernel.txt`):

```text
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 --//build/kernel/kleaf:allow_ddk_unsafe_headers --//build/kernel/kleaf:user_ddk_unsafe_headers=//soc-repo:unsafe_headers_qcom_group //common:kernel_aarch64_dist
```

Build result: `BUILD_RC=0`, elapsed 845.400s, `2026-12-17T16:35:29+08:00`.

Static audit conclusion: no required compile fix and no additional config edit. The integration already present is compatible with GKI 6.18.39; the only local KernelSU source change is the documented version pin, and the built-in image has been verified to contain version 32680 and no loadable `kernelsu.ko`.

KSU_AUDIT_RESULT=PASS
