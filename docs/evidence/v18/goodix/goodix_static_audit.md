# Phase 2C-v18 static audit: `goodix_core` and `xiaomi_touch`

- Device: REDMI K90 `annibale` (SM8750)
- Target kernel: `6.18.39-android17-6-maybe-dirty-4k`
- Date: 2026-12-17 (CST)
- Mode: offline and read-only on source, DTB/DTBO, modules and images. No device connection, no `adb`, no `fastboot`, no flashing, no driver/DTB/module/init change. No code or DT change is proposed below.
- Evidence type: static source/config/DT inspection plus archived v17 and stock captures; no v18 runtime, QEMU, or newly captured device evidence is used here.
- Evidence directory: `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18/evidence/goodix/`

## 0. Verdict summary

1. **The v17 touch input device is registered.** The v17 userspace log at `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v17_capture/live_adb/v17_logcat.txt:9190` says `TouchMonitorThread: [readyToRun] get /dev/input/event1 name=goodix_ts`. That is the SurfaceFlinger touch monitor reading the registered input device, not a kernel probe message.
2. **The observation of only two input event nodes does not contradict that.** At the same boot the vibrator HAL enumerated input devices and reported `device is goodix_ts` and `device is gpio-keys` (`v17_logcat.txt:6791-6792`), while the later `/dev/input` listing has exactly `event0` and `event1` (`v17_lit.txt`, decoded excerpt in `v17_touch_log_excerpt.txt`). The missing stock input nodes belong to unrelated drivers that v17 did not load (`qcom_pon`/`reboot_mode`, `qcom_hv_haptics`, `mi_fp`).
3. **No module dependency is missing for the touch path.** `goodix_core` depends on `xiaomi_touch`; `xiaomi_touch` depends on `panel_event_notifier`. All three are loaded in v17 (`v17_modules_first.txt:1,83,135`). `goodix_core.ko` is delivered by the vendor_dlkm image, not by the v17 vendor_boot ramdisk; this explains why `v17_modules.sha256` has no goodix entry.
4. **No DT node or property needed by the driver is missing in the live boot path.** Both touch nodes are supplied by the stock DTBO overlay (`dtbo_b.img`), not by the vendor_boot base DTB. The base DTB in v17 is byte-identical to the stock base DTB and has `spi@a88000` disabled and no touch child; the stock DTBO fragment adds `goodix@0` and enables that SPI node. v17 registration proves that the overlay was applied.
5. **The goodix module is not the stock annibale-p11 build.** The v17 6.18 module was compiled from the `warsaw` (REDMI K90 Ultra) vendor driver source, while the stock 6.6 module identifies its source path as `p11`. This is a real source-provenance difference, recorded below, not a missing dependency for input registration.
6. **One config-string difference may matter to the touch feature userspace, not to touch registration.** The 6.18 source hard-codes `warsaw_gtp_thp_config.ini`; the stock 6.6 driver reported `annibale_gtp_thp_config.ini`, and only annibale firmware files exist under `/odm/firmware`. This is recorded only; no change is proposed.

## 1. Source, build targets, config and module inventory

### 1.1 Exact source and build paths

- Driver package root: `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver`
- goodix source: `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/warsaw/goodix_9916k/`
  - main source: `goodix_ts_core.c` (4600 lines), `goodix_brl_spi.c`, `goodix_brl_i2c.c`, `goodix_brl_hw.c`, `goodix_brl_fwupdate.c`, `goodix_cfg_bin.c`, `goodix_ts_utils.c`, `goodix_ts_gesture.c`, `goodix_ts_inspect.c`, `goodix_ts_tools.c`, `goodix_brl_normalize_coeffi_update.c`
  - headers: `goodix_ts_core.h`, `goodix_brl_normalize_coeffi.h`, `touch_trace.h`
- xiaomi_touch source: `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/warsaw/xiaomi/`
  - `xiaomi_touch_core.c`, `xiaomi_touch_device.c`, `xiaomi_touch_evdev.c`, `xiaomi_touch_mode.c`, `xiaomi_touch_operations.c`, `xiaomi_touch_proc.c`, `xiaomi_touch_sys.c`, `xiaomi_touch_knock_data.c`
- Shared config headers: `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/warsaw/config/xiaomi_touch.h`, `xiaomi_touch.conf`, `xiaomi_touch_factory.h`
- Build file: `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/BUILD.bazel`
  - target `sun_perf_xiaomi_touch` -> `xiaomi_touch.ko` (lines 26-42)
  - target `sun_perf_goodix_core` -> `goodix_core.ko` (lines 44-63)
  - common local defines: `TOUCH_THP_SUPPORT`, `TOUCH_FOD_SUPPORT`, `THP_V4_ENABLE`, `TOUCH_SPI_CS_CLK_DELAY`, `CONFIG_TRUSTED_TOUCH` (lines 18-24)
- Generated base-kernel configs used by those DDK targets:
  - `/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/vendor/xiaomi/proprietary/touch/driver/sun_perf_goodix_core_config/out_dir/.config`
  - `/home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/vendor/xiaomi/proprietary/touch/driver/sun_perf_xiaomi_touch_config/out_dir/.config`
  - the two files are byte-identical (9606 lines each).

### 1.2 Config state (=m/y question)

These two drivers are not selected by `CONFIG_TOUCHSCREEN_*` entries in the generated `.config`; they are unconditional DDK (`ddk_module`) targets with no `config` attribute in `BUILD.bazel`. The Kconfig symbols exist only in the driver package (`Kconfig` under `warsaw/goodix_9916k`, `warsaw/xiaomi`, and `xiaomi`) and are not referenced by the Bazel build. In the generated `.config` both touch Kconfig symbols are absent:

- `CONFIG_TOUCHSCREEN_GOODIX_BRL_9916R` -> absent
- `CONFIG_TOUCHSCREEN_XIAOMI_TOUCHFEATURE` -> absent

Relevant base-kernel symbols that are present in the same `.config`:

| Symbol | Value and line in `sun_perf_goodix_core_config/out_dir/.config` | Relevance |
|---|---|---|
| `CONFIG_SPI` | `y`, line 3336 | SPI core |
| `CONFIG_SPI_MSM_GENI` | `m`, line 9409 | parent `qcom,spi-geni` controller |
| `CONFIG_INPUT_EVDEV` | `y`, line 2919 | input event node / `evdev` |
| `CONFIG_PINCTRL_SUN` | `m`, line 9224 | `qcom,sun-tlmm` GPIO controller |
| `CONFIG_PINCTRL_MSM` | `m`, line 3448 | pinctrl core |
| `CONFIG_REGULATOR_FIXED_VOLTAGE` | `y`, line 4118 | `touch_avdd_vreg` |
| `CONFIG_QCOM_RPMH` | `m`, line 6896 | RPMh / PMIC LDO provider root |
| `CONFIG_DRM_MSM` | not set, line 4801 | display is a DDK module; `panel_event_notifier` is loaded separately |
| `CONFIG_MIEV` | absent | misight/miev events compiled out of both touch modules |

The touch-driver bus and features are source-selected, not config-selected:

- `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/warsaw/goodix_9916k/goodix_ts_core.h:84` has `#define CONFIG_TOUCHSCREEN_GOODIX_BRL_SPI`; the module therefore registers the SPI bus path, not the I2C path.
- `goodix_ts_core.h:72` has `#define GOODIX_XIAOMI_TOUCHFEATURE`, so the goodix driver uses the `touch` class created by `xiaomi_touch`.
- `TOUCH_TRUSTED_SUPPORT` is not defined in this build, so the `goodix,qts_en`/`goodix,touch-type` code paths and the QTS client are compiled out. `CONFIG_MIEV` is also absent, so the `IS_ENABLED(CONFIG_MIEV)` event-report branches are compiled out.

### 1.3 Module delivery and load evidence

**Important packaging nuance:** `goodix_core.ko` is not in the v17 vendor_boot ramdisk. The v17 vendor_boot ramdisk contains 188 `.ko` files and includes `xiaomi_touch.ko` but not `goodix_core.ko`. `goodix_core.ko` is in the `vendor_dlkm_618_v7.img` partition image, along with `k90_dlkm_ready.ko` and `qcom_q6v5_pas.ko`. The live v17 `lsmod` proves it was loaded.

- v17 vendor_boot ramdisk `/lib/modules/xiaomi_touch.ko` sha256: `2de73c22e00d7932ca8469a71f22b3d2a4de465746b1ae25ff7e99f30881d49a`
- `goodix_core.ko` sha256: `2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c`
- `vendor_dlkm_618_v7.img` sha256: `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`
- v17 `v17_modules.sha256` line 186: `2de73c22...  xiaomi_touch.ko`; there is no goodix entry in that file because it hashes only the vendor_boot ramdisk.
- v17 merged-closure evidence: `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v17/evidence/merged_closure_v17/evidence/final_modules.tsv:191` lists `goodix_core.ko` with sha256 `2f3cfd89...`; `dependency_edges.tsv:49` is `goodix_core.ko  xiaomi_touch.ko`; `load_order.txt:188-189` places `xiaomi_touch.ko` before `goodix_core.ko`; `module_inventory.tsv:191` gives vermagic `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`.
- v17 live `/proc/modules` equivalents (`v17_modules_first.txt`): line 1 `goodix_core 294912 0 ... (O)`; line 83 `xiaomi_touch 172032 2 goodix_core ... (O)`; line 135 `panel_event_notifier 20480 1 xiaomi_touch ... (O)`; also loaded: `spi_msm_geni` (line 12), `pinctrl_sun` (line 53), `rpmh_regulator` (line 75), `pinctrl_msm` (line 140), `miev` (line 128).
- v17 ramdisk `modules.dep` line 186: `/lib/modules/xiaomi_touch.ko: /lib/modules/panel_event_notifier.ko`.
- v17 vendor_dlkm `modules.dep` lists `goodix_core.ko:` with no in-image dependency (the `xiaomi_touch` dependency is satisfied across partitions). `modules.load` order in that image is `k90_dlkm_ready.ko`, `qcom_q6v5_pas.ko`, `goodix_core.ko`.

`modinfo` of the delivered modules (full text in `modinfo_v17_and_stock.txt`):

| Module | `depends` | vermagic | Other |
|---|---|---|---|
| v17 `goodix_core` | `xiaomi_touch` | `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64` | aliases `of:*goodix,gt9897/gt9966/gt9916`, `i2c:gtx8_i2c`, `platform:goodix_ts`; `built_with=DDK` |
| v17 `xiaomi_touch` | `panel_event_notifier` | same 6.18.39 vermagic | `built_with=DDK` |
| v17 `panel_event_notifier` | (none) | same 6.18.39 vermagic | `built_with=DDK` |
| stock 6.6 `goodix_core` | `xiaomi_touch` | `6.6.57-4k-g285eafa240f9 SMP preempt mod_unload modversions aarch64` | same aliases |
| stock 6.6 `xiaomi_touch` | `panel_event_notifier,miev` | `6.6.57-4k-g285eafa240f9 ...` | 6.6 module had a `miev` dependency; 6.18 module does not |

Note on the 6.6 baseline: the archived stock module files have vermagic `6.6.57`, while the live readiness kernel is `6.6.118-android15-8-g0908354dac1b-ab16143355-4k`. The live stock `/proc/bus/input/devices` and dmesg are from 6.6.118; the exact 6.6.118 `goodix_core.ko` is not archived separately. This does not change the registration or DT conclusions, and the live 6.6 dmesg is used for the runtime comparison.

## 2. `goodix_core`: probe, input registration and DT dependencies

### 2.1 Registration path

- The goodix module init registers the SPI driver (and the synthetic platform driver `goodix_ts`):
  - `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/warsaw/goodix_9916k/goodix_brl_spi.c:235` `goodix_spi_probe`; match table at lines 329-332 is `xiaomi,touch-spi`; `goodix_spi_bus_init` at lines 351-355.
  - `goodix_ts_core.c:4571-4580`: with `CONFIG_TOUCHSCREEN_GOODIX_BRL_SPI`, `goodix_spi_bus_init()` is called, then `platform_driver_register(&goodix_ts_driver)`. `late_initcall(goodix_ts_core_init)` is at line 4594.
  - The SPI probe allocates a platform device named `GOODIX_CORE_DRIVER_NAME` (`goodix_ts`), sets its `platform_data` to the SPI bus info, and registers it (`goodix_brl_spi.c:289-307`).
- The platform probe reads DT from the SPI device node, not from the synthetic platform device:
  - `goodix_ts_core.c:4341-4346` obtains `platform_data`; `goodix_ts_core.c:4356-4370` calls `goodix_parse_dt(bus_interface->dev->of_node, &core_data->board_data)`.
  - After DT parse: GPIO setup at line 4386, regulator setup at 4395, pinctrl at 4406, power-on at 4415, `dev_confirm` at 4425, probe success at 4453, `goodix_start_later_init` at 4456.
- Input device is allocated, configured and registered by `goodix_ts_input_dev_config` (`goodix_ts_core.c:2007-2069`):

```c
2019    core_data->input_dev = input_dev;
2020    input_set_drvdata(input_dev, core_data);
2022    input_dev->name = GOODIX_CORE_DRIVER_NAME;          /* "goodix_ts" */
2023    input_dev->phys = GOOIDX_INPUT_PHYS;
2024    input_dev->id.product = 0xDEAD;
2025    input_dev->id.vendor = 0xBEEF;
2026    input_dev->id.version = 10427;
2028    __set_bit(EV_SYN, input_dev->evbit);
2029    __set_bit(EV_KEY, input_dev->evbit);
2030    __set_bit(EV_ABS, input_dev->evbit);
2042    input_set_abs_params(input_dev, ABS_MT_POSITION_X, 0, ts_bdata->panel_max_x, 0, 0);
2064    r = input_register_device(input_dev);
```

- This is called from `goodix_ts_stage2_init` at `goodix_ts_core.c:3105`. IRQ setup follows at line 3119 (`goodix_ts_irq_setup`); if IRQ setup returns an error, the error path unregisters the input device at line 3171. Therefore the presence of an `event1` named `goodix_ts` after boot implies the IRQ request also succeeded. Stage2 is reached only from `goodix_start_later_init` at line 4210, after version, IC info and config handling, so registration also implies the chip communication path up to that point succeeded.
- The stock `/proc/bus/input/devices` block for `goodix_ts` matches these values: `N: Name="goodix_ts"`, `P: Phys=goodix_ts/input0`, `I: Bus=0000 Vendor=beef Product=dead Version=28bb` (10427), handlers `event7 cpufreq xiaomifp xiaomitouch kgsl` (`/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18_readiness/stock_input_devices.txt:111-120`).

### 2.2 Required DT properties and their actual stock values

The required-property checks are in `goodix_parse_dt` (`goodix_ts_core.c:1339-1480`) and `goodix_parse_dt_resolution` (`1283-1331`). Required (probe returns an error if absent): `goodix,panel-max-x`, `goodix,panel-max-y`, `goodix,support-super-resolution`, `goodix,panel-max-w`, `goodix,reset-gpio`, `goodix,irq-gpio`, `goodix,irq-flags`, and the resolution values. Optional: `goodix,avdd-gpio`/`goodix,iovdd-gpio` (the driver logs and uses regulator supplies when absent), `goodix,panel-max-p` (defaults to 4096), `goodix,avdd-name`/`goodix,iovdd-name`, firmware/config names, touch expert array, pen enable.

Actual values in the merged stock FDT (`/home/kokomi/projects/k90kernel/k90_annibale_dump/info/fdt.dts:24754-24799`):

| Property | Value | Notes |
|---|---|---|
| `compatible` | `xiaomi,touch-spi` | matches `goodix_spi_driver` (`goodix_brl_spi.c:329-332`) |
| `status` | `ok` | node active |
| `reg` | `0` | SPI chip select 0 |
| `spi-max-frequency` | `0xe4e1c0` (15 MHz) | child setting |
| parent `spi@a88000` | `qcom,spi-geni`, `status = ok`, `spi-max-frequency = 0x2faf080` (50 MHz) | `fdt.dts:24732-24752`; base DTB has it disabled |
| `interrupt-parent` / `interrupts` | `0x27` (TLMM) / `0xa2 0x2008` | the driver actually requests IRQ from `goodix,irq-gpio` via `gpio_to_irq` (`goodix_ts_core.c:1782`) |
| `goodix,irq-gpio` | `0x27 0xa2 0x2008` (TLMM GPIO 162; Linux GPIO 674 in stock dmesg) | required |
| `goodix,reset-gpio` | `0x27 0xa1 0x00` (TLMM GPIO 161; Linux GPIO 673) | required |
| `goodix,irq-flags` | `0x02` | used as `irq_flags \| IRQF_ONESHOT` at line 1792 |
| `goodix,panel-max-x` | `0x1c390` = 115600 | required |
| `goodix,panel-max-y` | `0x3d478` = 251000 | required |
| `goodix,support-super-resolution` | `0x64` = 100 | required |
| `goodix,panel-max-w` | `0xff` = 255 | required |
| `goodix,panel-max-p` | `0x1000` = 4096 | optional |
| `goodix,avdd-name` / `avdd-supply` | `avdd` / phandle `0x6ae` = `touch_avdd_vreg` (`regulator-fixed`, GPIO 114, enabled high) | `fdt.dts:34364-34370`; `devm_regulator_get` at line 1816 |
| `goodix,iovdd-name` / `vdd-supply` | `vdd` / phandle `0x3e` = `pm_humu_l12` (`regulator-pm-humu-l12`, 1.8 V) | `fdt.dts:8541-8548`; `devm_regulator_get` at line 1837 |
| `pinctrl-names` | `pmx_ts_active`, `pmx_ts_suspend` | driver lookup names at `goodix_ts_core.c:40-41` |
| `pinctrl-0` / `pinctrl-1` | active/suspend pin states | present in merged fdt (`fdt.dts:24762-24763`) |
| `goodix,firmware-name` | `goodix_firmware_annibale` | `.bin` appended at `goodix_ts_core.c:3222` |
| `goodix,config-name` | `goodix_cfg_group_annibale` | `.bin` appended at `goodix_ts_core.c:3218` |
| `goodix,touch-expert-array` | 12 u32 values | exact `GAME_ARRAY_LEN * GAME_ARRAY_SIZE` = 12, accepted at line 1437 |

Optional DT pin-controller state lookup is non-fatal: `goodix_ts_pinctrl_init` returns an error if a state is absent (`goodix_ts_core.c:1863-1903`), but the probe ignores the return (`4406-4412`) and continues. In the stock FDT the states are present. The GPIO controller is `pinctrl@f000000` with compatible `qcom,sun-tlmm` (`fdt.dts:1242-1252`), and the 6.18 config has `CONFIG_PINCTRL_SUN=m` with `pinctrl_sun` loaded.

The parent SPI controller also matters. Its node is `qcom,spi-geni` (`fdt.dts:24733`). The 6.18 driver `/home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/spi/spi-msm-geni.c` handles `qcom,la-vm` at line 2998, `qcom,rt` at line 3003, and advertises compatible `qcom,spi-geni` at line 3718. `qcom,la-vm` and `qcom,rt` are present in the merged FDT and in the DTBO fragment. `spi_msm_geni` is built (`CONFIG_SPI_MSM_GENI=m`, line 9409) and loaded in v17 (`v17_modules_first.txt:12`).

### 2.3 DT provenance: base DTB vs DTBO overlay

- The v17 vendor_boot DTB is byte-identical to the stock base DTB:
  - extracted v17 image DTB sha256: `1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924`
  - `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v7/_stock_vendor/dtb` sha256: `1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924`
- The base DTB does **not** contain `goodix@0` or `xiaomi-touch`; it has `spi@a88000` with `status = "disabled"` (`base DTS` lines 20535-20554, excerpt in `touch_dt_stock_excerpts.txt`). Base counts: `goodix@0` = 0, `xiaomi-touch` = 0.
- The stock DTBO image `/home/kokomi/projects/k90kernel/k90_annibale_dump/images/dtbo_b.img` (sha256 `ac24032d...`) contains the touch nodes:
  - `fragment@51` adds `/soc/xiaomi_touch` with `compatible = "xiaomi-touch"`, `status = "ok"`, `touch,name = "xiaomi-touch"` (`stock_dtbo.dts:4188-4192`).
  - `fragment@67` enables the SPI node (`status = "ok"`, adds `qcom,la-vm`, `qcom,rt`) and defines `goodix@0` (`stock_dtbo.dts:4822-4878`). Its `target` is an unresolved phandle in the overlay and is fixed up by the bootloader; the merged stock FDT places the node under `spi@a88000` (`fdt.dts:24732-24799`).
- v17 did not produce or flash a DTBO image: there is no `dtbo` image under `out_phase2_boot`, and the v17 packaging script sets `DTB="$OUT/phase2c_v7/_stock_vendor/dtb"` and rebuilds only vendor_boot (`/home/kokomi/projects/k90kernel/out_phase2_boot/scripts/package_phase2c_v17.sh:22`). The v17 final verification also records `DTB matches stock and v16` (`final_verification_phase2c_v17.txt:217`). Therefore the live 6.18 DT in v17 is the stock base DTB plus the stock DTBO overlay. The goodix event in the v17 log demonstrates that the overlay was applied.
- The 6.18 source tree has no DTS/DTSI sources to diff: `find ... -name "*.dts" -o -name "*.dtsi"` under `soc-repo` and `vendor` returns 0; there is no `*annibale*` source file outside `out/`. The stock base DTB and stock DTBO are the effective DT. There is therefore no 6.18 touch-DT source change to compare.
- The v17 DTBO partition hash is not recorded in the v17 capture; the only DTBO evidence is the stock image hash and the fact that the stock `goodix_ts` device registered after boot. This is sufficient to rule out a missing touch node in the boot that produced the v17 log.

### 2.4 Stock 6.6 probe chain (for comparison)

The live stock 6.6.118 dmesg (`/home/kokomi/projects/k90kernel/k90_annibale_dump/dmesg_early_boot.log`) shows the same chain that the 6.18 driver uses:

- `goodix_spi_probe` -> `goodix_get_ic_type: ic type is BerlinD` (lines 2808-2809)
- DT parse: `get reset-gpio[673]`, `get irq-gpio[674]`, `avdd name from dt: avdd`, `iovdd name from dt: vdd`, `firmware name from dt: goodix_firmware_annibale`, `config name from dt: goodix_cfg_group_annibale`, resolutions (lines 2811-2819)
- `goodix_ts_probe` success (line 3150), `goodix_start_later_init` (line 3156), config and firmware request (`goodix_cfg_group_annibale.bin`, `goodix_firmware_annibale.bin`, lines 3163-3258), `input: goodix_ts as /devices/virtual/input/input7` (line 3280), `IRQ:367,flags:2` (line 3282), `success register irq` (line 3283), `finished` (line 3291), `register_touch_panel` with `config_file_name=annibale_gtp_thp_config.ini` (lines 3303-3304).

Firmware/config naming: the driver takes `goodix,firmware-name` and `goodix,config-name` from DT and appends `.bin` in `goodix_match_panel` (`goodix_ts_core.c:3218-3223`), then calls `request_firmware` (`goodix_brl_fwupdate.c:1251`, `goodix_cfg_bin.c:113`). The stock ODM files exist at `/home/kokomi/projects/k90kernel/rom/unpacked/odm/firmware/goodix_firmware_annibale.bin` (sha256 `7bbe8dcc...`) and `goodix_cfg_group_annibale.bin` (sha256 `b9b8d264...`). The v17 boot did not replace `/odm`, so these stock files remain available.

## 3. `xiaomi_touch`: registration interface, DT and dependencies

- Platform driver match is `compatible = "xiaomi-touch"` (`xiaomi_touch_core.c:1153-1156`), platform driver name `xiaomi-touch` (`1158-1165`), module init `platform_driver_register` (`1167-1170`).
- Its probe (`xiaomi_touch_core.c:1118-1133`) calls, in order, `xiaomi_touch_sys_init()` (creates class `touch` and device `touch_dev`: `xiaomi_touch_sys.c:638-661`), `xiaomi_touch_operation_init()` (creates misc device `/dev/xiaomi-touch`: `xiaomi_touch_operations.c:327-345`), power-supply event registration, netlink init, and `xiaomi_touch_evdev_init()` (registers the `xiaomi-touch` input handler, handle name `xiaomitouch`: `xiaomi_touch_evdev.c:279,334-340,374-391`).
- The DT node is in the stock DTBO (`/soc/xiaomi_touch`, `compatible = "xiaomi-touch"`, `status = "ok"`). It requires no other properties; `touch,name` is present. The driver reads the `mi_tp,*` arrays from the goodix SPI node later through `xiaomi_touch_init_touch_mode(touch_id, dev)`, called from `register_touch_panel` (`xiaomi_touch_core.c:532`); those arrays are present in the goodix DT node (`mi_tp,game-mode-array` through `mi_tp,expert-mode-array`), so this is not a missing-node issue.
- `goodix_core` registers itself with xiaomi_touch via `register_touch_panel(cd->bus->dev, TOUCH_ID, ...)` at `goodix_ts_core.c:4296`, and with the panel notifier at lines 4297-4298. `register_touch_panel` is exported at `xiaomi_touch_core.c:568`. This call copies the hardware parameters and creates `/proc` entries, workqueues and the temperature thread (`xiaomi_touch_core.c:416-568`).
- Module dependency chain: `goodix_core` -> `xiaomi_touch` -> `panel_event_notifier` (see modinfo table above). `xiaomi_touch.h` is included by goodix; goodix imports `register_touch_panel`, `get_xiaomi_touch_class`, `driver_update_touch_mode`, `get_raw_data_base`, etc. from xiaomi_touch. All of those symbols resolve because xiaomi_touch is loaded first.
- Difference from stock 6.6: the stock `xiaomi_touch` module depends on `panel_event_notifier,miev`; the 6.18 module depends only on `panel_event_notifier`, because `CONFIG_MIEV` is absent from the DDK config. `miev.ko` is nevertheless loaded in v17 (`v17_modules_first.txt:128`), so this is a compiled-out feature difference, not a missing runtime module.
- v17 userspace context: at 15:27:18.584 the touch feature service logged `TouchFeatureDevice: poll common data fd n = 1` (`v17_logcat.txt:6622`) and then registered with SurfaceFlinger (`v17_logcat.txt:9193-9195`). This is consistent with the `/dev/xiaomi-touch` misc device and class from xiaomi_touch being available. However, `/sys/class/touch/touch_dev`, `/proc/bus/input/devices` and kernel dmesg were not archived in the v17 capture. A check of the `init.svc.touchfeature-service` property shows `restarting` in v17 (`v17_props_first.txt:377`) while stock is `running` (`k90_annibale_dump/info/props.txt:479`); at 15:27:58 the framework reports that the touch feature service is not found (`v17_logcat_after_readd.txt:5958-5964`). The archived logs do not contain the crash/reason. This is a touch-feature/userspace observation separate from goodix input registration; it should be checked with dmesg/logcat in a future run and is not a reason to alter goodix or the touch DT now.

## 4. v17 runtime evidence and the two-event count

- v17 logcat (sha256 `b33c2158...`) contains:
  - line 6791: `device is goodix_ts` (vibrator HAL device enumeration)
  - line 6792: `device is gpio-keys`
  - line 9187: `TouchMonitorThread: [readyToRun] open /dev/input/event1`
  - line 9190: `TouchMonitorThread: [readyToRun] get /dev/input/event1 name=goodix_ts`
  - line 9191: `TouchMonitorThread: [readyToRun] touch_event_path = /dev/input/event1, goodix_ts`
- v17 input listing (UTF-16LE original; decoded in `v17_touch_log_excerpt.txt`) shows only `event0` and `event1` under `/dev/input`. Combined with lines 6791-6792, the two devices are `gpio-keys` and `goodix_ts`; goodix is confirmed as `event1`. There is no `/proc/bus/input/devices` or dmesg archive for v17, so the full handler list cannot be shown from v17.
- The stock 6.6 event enumeration is in `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18_readiness/READINESS_REPORT.md:46-49`: event0 `gpio-keys`, event1 `uinput-xiaomi`, event2-5 `pmic_pwrkey`/`pmic_resin`/bark variants, event6 `qcom-hv-haptics`, event7 `goodix_ts`, event8 Bluetooth mouse. The extra events are produced by other drivers: `mi_fp` creates `uinput-xiaomi` (stock dmesg line 1494 follows the `xiaomi-fp` probe at lines 1480-1493), `qcom_pon` creates the PON input children, and `qcom-hv-haptics` creates the haptics input. `mi_fp`, `qcom_pon`, `reboot_mode` and `qcom_hv_haptics` are absent from the v17 module list. This fully explains why goodix, which was event7 on stock, is event1 in v17.
- The v17 capture does not contain `v17_dmesg` (the `dmesg` files are empty or contain command errors) and does not contain `/proc/bus/input/devices`. The strongest available v17 runtime evidence is the userspace log above and the loaded-module list; no v17 claim about the full handler list or event delivery can be made from the archive.

## 5. Comparison: v17 6.18 module vs stock 6.6 module/source

| Item | v17 6.18 | stock 6.6 baseline |
|---|---|---|
| `goodix_core.ko` sha256 | `2f3cfd89c4c9a4681a7d2f0cfc56d9ad8c7e43c49711efe0775becb710f7636c` | `e6dddbf37b61031a3b1f69d5ce6b4a9384c8bd4b502dbf80972421d385d45b95` |
| `xiaomi_touch.ko` sha256 | `2de73c22e00d7932ca8469a71f22b3d2a4de465746b1ae25ff7e99f30881d49a` | `db01ae08149aa25c480a3b14975e1d148e8c97bef0d5d91b795a407b4d52c68d` |
| vermagic | `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64` | `6.6.57-4k-g285eafa240f9 SMP preempt mod_unload modversions aarch64` |
| `goodix_core` depends | `xiaomi_touch` | `xiaomi_touch` |
| `xiaomi_touch` depends | `panel_event_notifier` | `panel_event_notifier,miev` |
| compiled source path | `warsaw/goodix_9916k/...` | `../../vendor/xiaomi/proprietary/touch/touchfeature_v2/touch_driver/p11/goodix_9916k/...` |
| xiaomi_touch source path | `warsaw/xiaomi/...` | `.../p11/../xiaomi/...` |

The modules are **not** byte-identical, and the source is not the stock 6.6 source. The compiled path strings are decisive: v17 `goodix_core.ko` contains `warsaw/goodix_9916k/goodix_ts_core.c`, while the stock 6.6 module contains `.../touchfeature_v2/touch_driver/p11/goodix_9916k/goodix_ts_core.c`; v17 `xiaomi_touch.ko` contains `warsaw/xiaomi/xiaomi_touch_core.c`, while the stock module contains `.../p11/../xiaomi/xiaomi_touch_core.c` (full strings in `source_provenance.txt`).

This is consistent with the build mapping: `/home/kokomi/kernel_work/android17-6.18/vendor/xiaomi/proprietary/touch/driver/Android.mk:52-55` maps `annibale` to `p11`, while the 6.18 tree contains only `warsaw` and `xiaomi` directories. The Bazel targets use `warsaw/xiaomi` and `warsaw/goodix_9916k` (`BUILD.bazel:30-32,47-53`). The MiCode source checkout available in `/home/kokomi/kernel_work/touch-warsaw` is branch `warsaw-w-oss` (commit `57d9a022...`), documented in `/home/kokomi/kernel_work/touch-main/README.md:12` as REDMI K90 Ultra/Android W; there is no `p11` or `annibale` source checkout in the workspace.

Source differences of the 6.18 tree vs the MiCode `warsaw` baseline (`goodix_source_diff_vs_micode_warsaw.patch`, `xiaomi_touch_source_diff_vs_micode_warsaw.patch`) are limited to 6.18 API compatibility and annibale defaults:

- `goodix_ts_core.h`: `<asm/unaligned.h>` -> `<linux/unaligned.h>`; default firmware/config names `goodix_firmware_warsaw.bin`/`goodix_cfg_group_warsaw.bin` -> `goodix_firmware_annibale.bin`/`goodix_cfg_group_annibale.bin`.
- `goodix_ts_core.c`: `goodix_ts_remove` return type changed from `int` to `void`; `MODULE_IMPORT_NS(...)` quoted string form.
- `goodix_brl_fwupdate.c`: `bin_attribute` callback gained `const`; `strlcpy` -> `strscpy`.
- `xiaomi_touch_core.c`: removed obsolete `netlink_cfg.cb_mutex`; `xiaomi_touch_remove` return type changed to `void`.
- `xiaomi_touch_operations.c`: `no_llseek` -> `noop_llseek`.

None of those edits touches the goodix input registration path or the DT dependency chain. The driver version string remains `gt9916-2025.8.19-01` (`goodix_ts_core.h:39`), and the xiaomi_touch version remains `2024.08.30-01` (`xiaomi_touch.h:37`), matching stock strings.

**Recorded behavioral difference (not fixed):** `goodix_ts_core.c:44` defines `HTC_PROJECT_CFG_NAME` as `warsaw_gtp_thp_config.ini`. It is copied into `hardware_param.config_file_name` at line 4250 and then passed to xiaomi_touch (printed by `register_touch_panel` at `xiaomi_touch_core.c:521-529`; the userspace library `/home/kokomi/projects/k90kernel/rom/unpacked/odm/lib64/libtouchreport_alg_2.so` contains `%s: config_file_name: %s`). The live stock 6.6 dmesg at line 3304 reports `config_file_name=annibale_gtp_thp_config.ini`. The stock `/odm/firmware` contains `annibale_gtp_thp_config.ini` and `annibale_gtp_thp_config_vendor.ini`, but no `warsaw_gtp_thp_config.ini`. This may affect the touch feature/THP userspace, and it is a candidate for the v17 `touchfeature-service` restart observation, but it cannot be confirmed without the device logs; it does not affect `goodix_ts` input registration. No code change is proposed here.

Other feature differences from the stock 6.6 build: `CONFIG_MIEV` is not set in the 6.18 DDK config, so the misight/miev event reporting paths are compiled out and `xiaomi_touch` no longer lists `miev` in `depends`; `TOUCH_TRUSTED_SUPPORT`/QTS is not built. `miev.ko` is loaded anyway in v17, so there is no missing module for the compiled code.

## 6. What is and is not missing on 6.18

- **Module closure:** complete for the touch path. `goodix_core` -> `xiaomi_touch` -> `panel_event_notifier`; all loaded in v17. `spi_msm_geni`, `pinctrl_sun`, `pinctrl_msm`, `rpmh_regulator` are also loaded. No unresolved symbols, CRC mismatch, bad vermagic or duplicate export for the 188/191-module closure in the v17 verification (`final_verification_phase2c_v17.txt` section 4).
- **DT nodes:** present in the live boot via the stock DTBO overlay (`goodix@0` under `spi@a88000` and `/soc/xiaomi_touch`). They are not in the vendor_boot base DTB, which is expected and unchanged.
- **DT properties:** all required properties are present with stock values; regulators and pinctrl states resolve; `spi@a88000` is enabled by the overlay and its `qcom,spi-geni` driver supports the parent properties.
- **Not missing but different:** source provenance is `warsaw` rather than `p11`/annibale; `HTC_PROJECT_CFG_NAME` is `warsaw_gtp_thp_config.ini` rather than `annibale_gtp_thp_config.ini`; `miev`/`CONFIG_MIEV` event reporting is compiled out; the stock 6.6 baseline module archive has vermagic 6.6.57 while the live reference kernel is 6.6.118.
- **Not a goodix touch problem:** the missing `pmic_pwrkey`/`pmic_resin`/`qcom-hv-haptics` input nodes and the missing `uinput-xiaomi` (mi_fp) node. These explain the v17 two-event count and should be tracked separately; the user conclusion that the touch input device is registered is supported by the log evidence.

## 7. Evidence files written under this directory

All paths are under `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18/evidence/goodix/`:

- `goodix_static_audit.md` (this report)
- `modinfo_v17_and_stock.txt` - modinfo for v17 goodix_core, xiaomi_touch, panel_event_notifier and stock 6.6 modules
- `v17_module_load_evidence.txt` - v17 ramdisk/vendor_dlkm module placement, load metadata, live lsmod lines, closure lines
- `v17_touch_log_excerpt.txt` - v17 logcat lines 6788-6792 and 9184-9196, decoded v17 input listing, touch service property state, framework messages
- `stock_6_6_dmesg_touch_excerpt.txt` - stock 6.6 dmesg probe, firmware, input registration and xiaomi_touch registration excerpts
- `touch_dt_stock_excerpts.txt` - base DTB, stock DTBO and merged stock FDT excerpts with original line numbers
- `stock_dtbo.dts` and `stock_dtbo_0.dtb` - full decompiled stock DTBO and the carved empty-entry DTBO FDT from `dtbo_b.img`
- `goodix_source_diff_vs_micode_warsaw.patch` and `xiaomi_touch_source_diff_vs_micode_warsaw.patch` - source diff against the MiCode warsaw baseline
- `source_provenance.txt` - compiled source path strings, MiCode branch, Android.mk mapping, tree DTS absence
- `sha256sums.txt` - complete hash manifest for inputs and extracted evidence files

## 8. Limitations

- The source 6.6 p11 tree is not present, so the source-level diff against the exact stock annibale driver cannot be produced; the comparison uses the archived stock module, its compiled path strings, the live stock 6.6 dmesg, and the MiCode warsaw baseline.
- The exact 6.6.118 stock `goodix_core.ko` file is not archived separately; the archived module and dmesg baseline are 6.6.57-build artifacts, while the readiness input-device evidence is from the live 6.6.118 device.
- v17 has no captured dmesg or `/proc/bus/input/devices`; the touch registration proof is the userspace `TouchMonitorThread` log and the module list.
- The v17 run did not archive the applied DTBO hash; the presence of the goodix event proves that a valid touch overlay was applied at that boot.

## Next-step questions for real-device dmesg

1. Can a future v18 boot capture `dmesg` (or `logcat -b kernel`) with at least the lines matching `goodix`, `xiaomi_touch`, `xiaomi-touch`, `spi_geni a88000`, `pinctrl`, and `regulator`?
2. Do the expected goodix lines appear: `goodix spi probe in`, `goodix_get_ic_type: ic type is BerlinD`, `get reset-gpio[673]`, `get irq-gpio[674]`, `goodix_ts_core probe success`, `input: goodix_ts as ...`, `IRQ:367,flags:2`, `success register irq`, `finished`, and `register_touch_panel` with `current panel_register_mask is 1`? If not, what is the first `[GTP_E]` or `[DIS-TF-TOUCH]` line before the failure?
3. Do `xiaomi_touch_probe`, `xiaomi_touch_sys_init`, `xiaomi_touch_evdev_init`, `xiaomi_touch_init_touch_mode` and `register_touch_panel` appear, and does `/sys/class/touch/touch_dev` exist with `/dev/xiaomi-touch` present?
4. What does `/proc/bus/input/devices` show for `goodix_ts` (event number, bus/vendor/product/version, `Handlers` including `xiaomitouch`, and ABS capability)? This would confirm both goodix registration and the xiaomi_touch input-handler attach.
5. If `goodix_ts` is registered but no touch events arrive, do `getevent -l /dev/input/eventN` and `grep xiaomi_tp /proc/interrupts` show interrupt activity, and does dmesg contain `event_handler failed`, `invalid fw version`, `invalid ic info` or `failed set irq`?
6. Does the touch feature service still restart, and what is the first crash/abort reason in `logcat -b crash` and dmesg? Does dmesg report `config_file_name=warsaw_gtp_thp_config.ini` or `annibale_gtp_thp_config.ini`, and does userspace try to open a missing `/odm/firmware/warsaw_gtp_thp_config.ini`?
7. Are `/proc/device-tree/soc/qcom,qupv3_1_geni_se@ac0000/spi@a88000/goodix@0` and `/proc/device-tree/soc/xiaomi_touch` present, with `status = "ok"`, confirming the DTBO was applied at runtime?
8. Does `request_firmware` succeed for `goodix_firmware_annibale.bin` and `goodix_cfg_group_annibale.bin` from `/odm/firmware`, or is there a firmware load failure in dmesg?
9. Are `spi_msm_geni`, `pinctrl_sun`, `rpmh_regulator`, `xiaomi_touch`, `panel_event_notifier` and `goodix_core` all loaded, and is there any regulator/pinctrl/GPIO lookup error in dmesg?

GOODIX_AUDIT_RESULT=PASS
