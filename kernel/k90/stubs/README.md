# K90 first-stage transition stubs

These modules replace stock closed-source first-stage modules that must export
symbols before the real drivers are available. They are intentionally small and
only provide ABI-compatible defaults.

Build with the low-memory settings:

```bash
cd ~/kernel_work/android17-6.18
tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 //k90/stubs:k90_stubs
```

| Module | Symbols | Stock export | Prototype source | Semantics |
|---|---:|---|---|---|
| `hwid.ko` | 9 | `__ksymtab` (non-GPL) | stock disassembly + callers | 8 no-arg getters return 0; `product_name_get()` returns `"annibale"` |
| `miev.ko` | 5 | `__ksymtab_gpl` | exact `include/miev/mievent.h` in 6.11 byron-w | alloc returns NULL; add/write return `-ENODEV`; destroy no-op |
| `perf_actuator.ko` | 4 | `__ksymtab_gpl` | stock BTF arity (2/2/1/1 args, int return) | registration succeeds but stores no callbacks |
| `rtg.ko` | 5 | `__ksymtab_gpl` | stock BTF arity/return kinds | allow migration; no prefer-cpu/group/RTG state |
| `ipclite.ko` | 18 | `__ksymtab` (non-GPL) | stock disassembly (no BTF) | atomic init writes the value; all other calls are no-op defaults |
| `plat_common.ko` | 40 | `__ksymtab_gpl` | stock BTF arity/return + generic base-BTF forms | neutral defaults (false/0/NULL);`plat_find_idle_cpu_in_freq_domain` returns -1 |

## Prototype caveats

- `hwid`: the 8 getters are confirmed no-argument functions; actual stock
  values come from the hwid partition/DT. `product_name_get` is a no-argument
  string getter. Internal `hwid_*_show` sysfs callbacks are not exported and
  are not provided.
- `miev`: prototypes match the public header exactly:
  `struct misight_mievent *cdev_tevent_alloc(unsigned int)`,
  `int cdev_tevent_add_int(struct misight_mievent *, const char *, long)`,
  `int cdev_tevent_add_str(struct misight_mievent *, const char *, const char *)`,
  `int cdev_tevent_write(struct misight_mievent *)`,
  `void cdev_tevent_destroy(struct misight_mievent *)`.
- `perf_actuator`: BTF confirms `register_perf_actuator` and `register_xr_fbt`
  take two arguments, `unregister_*` take one, all return `int`. Argument
  pointee types are not encoded in the exported ABI; `void *` is used.
- `rtg`: BTF return kinds are bool/bool/u64/void/bool and arities are
  3/2/1/1/2. `os_cpu_can_migrate_task` returns true; `os_cpu_is_task_prefer_cpu`
  returns false; the remaining calls do not change state.
- `ipclite`: no BTF and no public header. Disassembly confirms
  `ipclite_atomic_init_i32/u32` write the second argument to `[x0]` and return
  void; arguments for `msg_send`/`register_client`/`register_test_client`/
  `test_msg_send` are conservative placeholders. All 18 exports are non-GPL as
  in stock.
- `plat_common`: 40 exports are all `__ksymtab_gpl` in stock. Functions with
  local BTF prototypes use the recovered arity and return kinds. Prototypes
  inherited from the GKI base BTF are compiled with a no-argument `long`
  definition; AArch64 ignores extra arguments, so this remains link/ABI-safe
  for callers that pass arguments, but such prototypes must be corrected once
  the matching 6.6 base BTF or public header is available.

No fastboot or on-device operation is performed by this directory.
