# Phase 2C-v18 static audit — qti_battery_charger (REDMI K90 / annibale, 6.18)

- Date: 2026-12-17 CST
- Scope: offline, read-only static audit. No device was connected; no adb/fastboot was run;
  nothing was flashed; no driver, DTB, module, image, init script, sysfs or device state was changed.
- Status: static audit completed; post-audit build/package/QEMU evidence was incorporated by
  2026-12-17 16:47 CST — see §0.1 and §8.1.
- Gate label for any image that enables the DT node: **REQUIRES_USER_APPROVAL_FOR_DTB_STATUS**
- This report is not approval to flash and does not assert REAL_DEVICE_VALIDATION.

## 0. Sources and shorthand

| Ref | Path | Identity |
|---|---|---|
| SRC | `/home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/power/supply/qti_battery_charger.c` | 2660 lines; sha256 `0bb267c2a4204bd342af25d5ec9c8c5999e3b63ce7fd8755db6aba8c276df3d1` |
| SRC-NOW | `/home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/power/supply/qti_battery_charger.c` | 2665 lines; 70,407 bytes; sha256 `0cd50681db5831b06c8891357f37a284dd46e04553bb89f3b9dfe0b4a31e04fa`; current tree after build-process fwnode migration (§8.1) |
| BZL | `/home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/power/supply/modules.bzl` | target and 21 build deps |
| PMIC | `/home/kokomi/kernel_work/android17-6.18/soc-repo/drivers/soc/qcom/qti_pmic_glink.c` | parent PMIC Glink driver |
| DTB | `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v7/_stock_vendor/dtb` | 8 concatenated FDTs; sha256 `1117971e13be5617d36c91d25d1cea9db90a65eca3e2df2925b61b646de04924` |
| DTBO | `/home/kokomi/projects/k90kernel/rom/extracted_imgs/dtbo.img` | 1 overlay; sha256 `515e9eb906724f40adb74023b23bc92ece5ae29dd44ec5843c0381814b05bf0e` |
| V17MOD | `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v17/evidence/v17_modules.sha256` | 188 vendor_boot modules |
| CFG | `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18/evidence/pre_v18/sun_perf.config` | generated 6.18 sun_perf config snapshot |

**Line-number convention:** citations use SRC (stock sha256 `0bb267c2...`, 2660 lines). The
build process later applied a net 5-line fwnode migration at old SRC:1452; for SRC-NOW add
5 to every cited line >1451. The migration is only a compile API fix (§8.1); the driver
logic is otherwise unchanged. Reverse-applying the diff to SRC-NOW reproduces the stock hash
exactly. This audit did not modify the source.

Supporting evidence files in this directory:
`source_and_input_hashes.txt`, `dt_battery_charger_nodes.txt`,
`v17_runtime_and_module_evidence.txt`, `qti_battery_charger_dependency_closure.txt`,
`qti_battery_charger_write_paths.tsv`, `qti_compile_error_attempt1.txt`,
`qti_battery_charger_6.18_fwnode_api_fix.diff` (the last two are build-process evidence,
not produced by this audit).

## 0.1 Current build/package state (post-audit addendum, 2026-12-17 16:47 CST)

This section records the current post-build state and supersedes earlier draft status
wording. The build/package work was performed by the build process/lead; this audit only
verified the resulting hashes and evidence.

- **Source state:** stock source `0bb267c2...` (the line-number reference) was patched by the
  build process with the compile-only 6.18 API migration `psy_cfg.of_node` ->
  `psy_cfg.fwnode = dev_fwnode(bcdev->dev)` in `battery_chg_init_psy`. Current source sha256
  `0cd50681...` (70,407 bytes). Reverse-applying
  `qti_battery_charger_6.18_fwnode_api_fix.diff` reproduces the stock hash exactly. Build
  attempt 1 failed at old SRC:1452 because 6.18 `struct power_supply_config`
  (`common/include/linux/power_supply.h:246-261`) has `fwnode` and no `of_node`; attempt 2
  succeeded (`BUILD_RC=0`; log `logs/phase2c_v18_module_build_attempt2_success.log`).
- **Built module:**
  `/home/kokomi/kernel_work/android17-6.18/bazel-bin/soc-repo/sun_perf/drivers/power/supply/qti_battery_charger/qti_battery_charger.ko`,
  sha256 `8a18bf84002c493f26d253d78ee0c2fdfee85eba31c3fbf591c02d6b2be47854` (byte-identical
  in the candidate ramdisk). `modinfo`: `name=qti_battery_charger`,
  `depends=panel_event_notifier,qti_pmic_glink`, vermagic
  `6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`; **no
  alias** (the driver has no `MODULE_DEVICE_TABLE`), so it requires an explicit
  `modules.load` entry.
- **Candidate package:** 191 vendor_boot modules = v17 188 + `qcom-pon.ko` +
  `reboot-mode.ko` + `qti_battery_charger.ko`; the original 188 are byte-identical; qti is
  at `modules.load:191`, and `modules.dep` gives its direct deps as `panel_event_notifier.ko`
  + `qti_pmic_glink.ko`. QEMU 6.18 module-load smoke: **191 PASS / 0 FAIL**, qti present.
  Standalone closure 191 and merged closure 194 both report `UNRESOLVED=0`, `CRC_MISMATCH=0`,
  `BAD_VERMAGIC=0`, `UNDEF_NO_VERSION=0`, `DUPLICATE_EXPORTS=0`. **QEMU exercises module
  loading only, not GLINK/ADSP probe or the firmware RPC.**
- **Candidate images:** `out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img`
  sha256 `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec`; pure payload
  `out_phase2_boot/phase2c_v18/vendor_boot_618_phase2c_v18_battery_candidate.img` sha256
  `7501f3d880be5e9a7e1e02c3976182cde9c7b0164a2e662cd07d1d352ae9896a`; AVB verification PASS.
  Baseline 190 image `out_phase2_boot/vendor_boot_618_phase2c_v18_avb.img` sha256
  `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8`.
- **DTB candidate:** sha256 `1b4eaa5e1ff75c8113df46198191562eda2c7ba1d6cf9cc897f080fa2b21d284`;
  all 8 FDT blobs changed only `battery_charger` `status` `disabled` -> `okay` (semantic
  diff PASS in `dtb/dtb_battery_status_verify.txt`); the DTB unpacked from the candidate
  vendor_boot image is byte-identical (status `okay`) and the baseline image's DTB equals
  stock. It remains gated:
  **REQUIRES_USER_APPROVAL_FOR_DTB_STATUS**.
- **Still not verified offline:** real probe against the ADSP charger-PD firmware
  (mandatory `BATT_CHG_CTRL_LIM_MAX` RPC) and real-device behavior. Real-device validation
  remains PENDING.

## 1. Verdict

1. **DT and module prerequisites are statically present.** The node exists with
   `compatible = "qcom,battery-charger"` under an enabled `qcom,pmic_glink` parent. The
   PMIC Glink parent is proven live in v17 (the `ucsi-source-psy-soc:qcom,pmic_glink:qcom,ucsi1`
   supply exists), all 21 declared module deps and their 25-module closure are present in v17,
   and the driver needs no reg/interrupt/nvmem/ADC/UCSI/PD/external-charger-IC.
2. **One runtime prerequisite cannot be proven offline:** the ADSP charger-PD firmware must
   answer the mandatory `BATT_CHG_CTRL_LIM_MAX` read at probe. If it does not, probe fails
   (-ETIMEDOUT or -ENODATA) and no `battery`/`usb`/`wireless` supply is created. The driver
   has no fallback and does not defer in that case.
3. **Probe-time write surface is minimal:** the only probe-time write is the notification
   subscription (`BC_SET_NOTIFY_REQ`, 0x04). Probe sends no charge current, voltage, OTG,
   fast-charge, charge-pump, or wireless-firmware write.
4. **No wireless firmware is loaded at probe or automatically.** `firmware_request_nowarn()`
   is reachable only from two sysfs class attributes. The effective DT names `idt9418.bin`,
   but nothing in the driver, DT, or v17/v18 init artifacts triggers an update.
5. **Dependency gaps:** none found. The target was built after the static audit (attempt 2
   succeeded); `modinfo` confirms `depends=panel_event_notifier,qti_pmic_glink`, matching the
   static prediction. Keep `qcom_q6v5_pas.ko` in the merged image even though it sits outside
   the 190-module vendor_boot count — it is required for the ADSP/PMIC Glink channel that makes
   this driver probe.
6. **Buildability required a one-line source API migration (new finding).** The stock 6.18
   source does not compile: `struct power_supply_config` has no `of_node` member (it now has
   `fwnode`; `common/include/linux/power_supply.h:246-261`), so build attempt 1 failed at old
   SRC:1452. The build process applied `psy_cfg.fwnode = dev_fwnode(bcdev->dev)`; build
   attempt 2 succeeded and produced a .ko with sha256 `8a18bf84...`. This audit did not make
   that source change; it is a documented build-process delta (§0.1, §8.1).
7. **The DT status change remains gated:** **REQUIRES_USER_APPROVAL_FOR_DTB_STATUS**.

## 2. Probe requirements and what happens when something is absent

### 2.1 Required / present

| Requirement | Evidence | Status in 6.18/DT |
|---|---|---|
| OF match `qcom,battery-charger` | SRC:2644-2647 | Present in all 8 stock base blobs; status `disabled` in all 8 |
| Parent DT node `qcom,pmic_glink` | DTB:10874-10893 | `compatible = "qcom,qti-pmic-glink"`; channel `PMIC_RTR_ADSP_APPS`; `subsys-name = "lpass"`; PDR `"tms/servreg", "msm/adsp/charger_pd"`; no `status` (enabled) |
| Parent driver binds and instantiates children | PMIC:517-535, 578-600, 621-743 | v17 UCSI supply proves the parent and its RPMSG channel are live; `of_platform_populate()` creates enabled children |
| Platform device creation | PMIC:595 (`of_platform_populate`); DT status | Requires `status = "okay"` (or absent) on `/soc/qcom,pmic_glink/qcom,battery_charger` |
| PMIC Glink client registration | SRC:2531-2544; PMIC:300-366 | Requires `dev->parent` pgdev (else `-ENODEV`) and `pgdev->state != 0` (else `-EPROBE_DEFER`); id 32778 (`MSG_OWNER_BC`) |
| Kernel config | CFG; BZL Kconfig | `CONFIG_QTI_BATTERY_CHARGER=m`, `CONFIG_QTI_PMIC_GLINK=m`; target exists; module not in v17, built/packaged in the v18 candidate (§0.1) |
| Buildability | stock SRC:1452; CFG; build evidence | Stock source fails: `power_supply_config.of_node` was removed in 6.18 (the field is now `fwnode`). The build process applied the fwnode migration; attempt 2 built `.ko` sha256 `8a18bf84...` with `depends=panel_event_notifier,qti_pmic_glink`. Source delta is not approved by this audit. |
| Module symbol dependencies | BZL:14-35; dependency closure file | All 21 build deps present in v17 188; 25-module closure present; direct module calls only to `panel_event_notifier` and `qti_pmic_glink` |
| ADSP / Glink runtime chain | v17 live `/proc/modules`; v17 UCSI supply | `qcom_q6v5_pas.ko` (vendor_dlkm extra) + qcom_q6v5, mdt_loader, qcom_sysmon, qcom_pil_info, qcom_ramdump, glink_probe, qcom_glink_smem/smd, etc. all loaded in v17 |
| Mandatory firmware RPC | SRC:2264-2269 (`BATT_CHG_CTRL_LIM_MAX`, opcode 0x30) | **Unverified offline**; required before any `power_supply` is registered |
| Child nodes / reg / interrupts | SRC:2478-2620 (no `platform_get_irq`, no reg parsing) | Not required; node is a leaf with only compatible/status/phandle |
| nvmem / ADC / IIO / UCSI / PD / external charger IC | SRC (none requested); dependency closure | Not required by this driver |
| `qcom,display-panels` | SRC:2392-2439 | Absent from effective DT; notifier registration is skipped (no defer) |
| Optional DT properties | SRC:2256-2340; DTB/DTBO evidence | `qcom,wireless-fw-name="idt9418.bin"`, `qcom,ship-mode-immediate`, `qcom,thermal-mitigation-step=500000`, `#cooling-cells=2` added by stock DTBO; `qcom,shutdown-voltage`, `qcom,display-panels`, `qcom,thermal-mitigation` absent |

`battery_chg_parse_dt()` reads the optional properties, then requires the
`BATT_CHG_CTRL_LIM_MAX` firmware read to succeed. With the stock DTBO's
`qcom,thermal-mitigation-step = <0x7a120>` (500000 uA), that value must be > 500000 uA and
the step is validated against it (SRC:2271-2295). If the read succeeds but the firmware max is
not greater than 500000 uA, probe fails with `-EINVAL`; a failed read itself fails earlier with
`-ETIMEDOUT`/`-ENODATA`.

### 2.2 Absent-component behavior

| Condition | Behavior |
|---|---|
| `/soc/qcom,pmic_glink/qcom,battery_charger` absent or `status="disabled"` | `of_platform_populate()` skips it; no platform device; `qti_battery_charger.ko` may load but never probes; no supplies. |
| `qti_pmic_glink.ko` absent / unresolved symbols | `qti_battery_charger.ko` cannot resolve `pmic_glink_*`; insmod fails. Not a probe defer. |
| `qcom,pmic_glink` parent disabled, ADSP not up, or RPMSG channel never probes | Children are never populated (`pmic_glink_init_work` never runs, PMIC:532/578-600); no probe. |
| Parent pgdev exists but PMIC Glink state is down | `pmic_glink_register_client()` returns `-EPROBE_DEFER` (PMIC:320-325); driver core retries. |
| Parent device is not a recognized PMIC Glink child | `pmic_glink_register_client()` returns `-ENODEV` (PMIC:307-318); probe fails. |
| Same PMIC Glink client id 32778 already allocated on this pgdev | `idr_alloc()` fails -> probe fails. No such client exists on the `PMIC_RTR_ADSP_APPS` pgdev in the v17 baseline. |
| `BATT_CHG_CTRL_LIM_MAX` RPC times out | `battery_chg_write()` returns `-ETIMEDOUT` (SRC:421-425) after ~1 s; probe fails (SRC:2264-2269, 2560-2564); no supplies. |
| Firmware answers with a non-zero ret_code | `validate_message()` sets error propagation and `battery_chg_write()` returns `-ENODATA` (SRC:418-439, 609-627); probe fails. |
| Invalid `BATT_CHG_CTRL_LIM_MAX` vs 500000 step | `-EINVAL` at SRC:2281-2284; probe fails. |
| `qcom,display-panels` present but active panel not found | `-EPROBE_DEFER` (SRC:2417-2421); not applicable now (property absent). |
| `battery`/`usb`/`wireless` power_supply name already registered | `devm_power_supply_register()` fails (SRC:1453-1479); probe aborts. No such names in v17. |
| `class_register("qcom-battery")` or thermal cooling registration fails | Probe aborts and unregisters client (SRC:2573-2590); no other `qcom-battery` class registrant in the 6.18 tree. |
| Notification enable at probe fails | Logs only; probe succeeds (SRC:519-536, 2595). |
| `qcom,wireless-fw-name` absent | Probe succeeds; fw updates return `-EINVAL` (SRC:1619-1622). |
| `qcom,shutdown-voltage` absent | Probe succeeds; `shutdown_volt_mv=0`; emergency power-off work is never scheduled (SRC:2259-2260, 888-889). |
| `qcom,thermal-mitigation` and step both absent | Probe succeeds; `num_thermal_levels=0` (SRC:2271-2279). |
| Module loaded before its dependencies | Unknown-symbol insmod failure; packaging/load-order issue, not a probe defer. |

## 3. DT decoded evidence

All 8 stock base FDTs contain:

```dts
qcom,battery_charger {
    compatible = "qcom,battery-charger";
    status = "disabled";
    phandle = <0x453>;
};
```

Properties in every blob: `compatible status phandle`. The parent `qcom,pmic_glink` has no
`status` (enabled). The bootloader applies the stock DTBO, whose fragment@21 targets the
`battery_charger` symbol and adds the properties below (it does **not** enable the node):

```dts
fragment@21 {
    target = <0xffffffff>;
    __overlay__ {
        qcom,thermal-mitigation-step = <0x7a120>;  /* 500000 uA */
        #cooling-cells = <0x02>;
        qcom,wireless-fw-name = "idt9418.bin";
        qcom,ship-mode-immediate;
    };
};
battery_charger = "/fragment@21:target:0";
```

Effective node after overlay (stock status still disabled):

```dts
qcom,battery_charger {
    qcom,ship-mode-immediate;
    qcom,wireless-fw-name = "idt9418.bin";
    #cooling-cells = <0x02>;
    qcom,thermal-mitigation-step = <0x7a120>;
    compatible = "qcom,battery-charger";
    status = "disabled";
    phandle = <0x453>;
};
```

`fdtoverlay` merged all 8 stock base blobs with the stock DTBO successfully. The
existing work-tree candidate DTB (`phase2c_v18/work/dtb/dtb_battery_candidate`, sha256
`1b4eaa5e1ff75c8113df46198191562eda2c7ba1d6cf9cc897f080fa2b21d284`; already present when this
audit ran, not produced by this audit) sets `status="okay"` in all 8 blobs; blob7's decompiled
diff is exactly the one status line. Applying the stock DTBO to candidate blob7 still returns
rc=0 and yields the same effective node with `status="okay"`.

Gated status change (not approved):

```diff
-    status = "disabled";
+    status = "okay";
```

No cooling-map in the overlay references the `battery_charger` symbol; only the fragment@21
target does. The `#cooling-cells` property therefore does not create an automatic DT thermal
throttling path by itself.

## 4. Expected probe behavior (ordered)

1. PMIC Glink RPMSG probe schedules `pmic_glink_init_work`; `of_platform_populate()` creates
   the `qcom,battery_charger` platform device (PMIC:527-535, 578-600).
2. `qti_battery_charger` binds on `qcom,battery-charger` (SRC:2644-2647). Allocations and
   psy-model setup occur (SRC:2487-2525).
3. `battery_chg_register_panel_notifier()` sees no `qcom,display-panels` and returns 0
   (SRC:2392-2402). No panel deferral.
4. `pmic_glink_register_client()` registers id 32778, name `battery_charger` (SRC:2531-2544).
   With the v17-proven live parent this succeeds; otherwise see §2.2.
5. Driver sets internal state UP/initialized, registers the reboot notifier, then runs
   `battery_chg_parse_dt()` (SRC:2546-2564). The mandatory firmware read of
   `BATT_CHG_CTRL_LIM_MAX` happens here (SRC:2264-2269), with a ~1 s timeout.
6. With the stock DTBO, parse_dt computes `num_thermal_levels` from the firmware max and the
   500000 uA step; `thermal_fcc_ua` becomes the firmware max (SRC:2281-2295, 2337-2338).
   It does **not** write FCC or ICL.
7. `battery_chg_init_psy()` registers `usb`, then `wireless`, then `battery` (SRC:1446-1482).
   `class_register("qcom-battery")` and a thermal cooling device named `battery` follow
   (SRC:2573-2590).
8. Probe sets `wls_fw_update_time_ms=1000`, creates debugfs `battery_charger/block_tx`, enables
   notifications (`BC_SET_NOTIFY_REQ`, 0x04 — the **only** probe-time write; SRC:2592-2595),
   marks wakeup, schedules the USB-type read, and reads `BATT_CHG_CTRL_EN` (SRC:2596-2601).
   Notification/USB-type/CHG_CTRL_EN failures are logged but do not fail probe.
9. Success is silent apart from normal driver-core binding. Verification is via
   `/sys/class/power_supply/{battery,usb,wireless}` and `/sys/class/qcom-battery/`.
   A failed mandatory RPC appears in dmesg as `BATTERY_CHG: battery_chg_parse_dt: Failed to read
   prop BATT_CHG_CTRL_LIM_MAX, rc=-110` (or `Failed to parse dt rc=-110`), or a ret-code error.

Probe-time RPC summary: one write (notify enable); reads of `BATT_CHG_CTRL_LIM_MAX` (sync),
`USB_ADAP_TYPE` (async work), and `BATT_CHG_CTRL_EN` (sync). No battery-status normal reads
until userspace asks.

## 5. Write / control paths (function names and source lines)

Full structured version: `qti_battery_charger_write_paths.tsv` in this directory.

The driver has no regmap/MMIO register access and no direct charger-register writes; all
hardware interaction is PMIC Glink RPC through `battery_chg_write()`/`battery_chg_fw_write()`
and `read_property_id()`/`write_property_id()` (SRC:363-482). Probe-time object and state setup
(allocations 2487-2525, `power_supply` registration 1446-1482, class/cooling registration
2573-2590, debugfs 2228-2244) creates kernel objects only and performs no charger write.

### 5.1 At probe

- `battery_chg_notify_enable()` — SRC:519-536 (called at 2595) — sends
  `BC_SET_NOTIFY_REQ` 0x04. This is a notification subscription, not a charging parameter.

### 5.2 Later, user/sysfs-triggered

| Function | Lines | Firmware opcode / property | Trigger |
|---|---|---|---|
| `battery_chg_notify_disable` / `_enable` | 500-517 / 519-536 | 0x05 / 0x04 | panel BLANK/UNBLANK; dead now because `qcom,display-panels` is absent |
| `usb_psy_set_icl` | 1027-1070 (write 1061) | `BC_USB_STATUS_SET` 0x33, `USB_INPUT_CURR_LIMIT` | usb `power_supply` set_property from kernel consumers (1097-1118); re-applied after subsys up (1507-1513) |
| `__battery_psy_set_charge_current` | 1270-1290 (write 1280-1281) | `BC_BATTERY_STATUS_SET` 0x31, `BATT_CHG_CTRL_LIM` (FCC) | `restrict_chg`/`restrict_cur` (1911-1966), thermal cooling set (2463-2470 -> 1292-1325), subsys up re-apply if cached (1499-1505) |
| `battery_psy_set_charge_threshold` | 1170-1196 (write 1189) | `BC_CHG_CTRL_LIMIT_EN` 0x48 (enable=1, target_soc, delta_soc) | battery `charge_control_start_threshold`/`end_threshold` sysfs (1373-1391, 1198-1253), only if firmware `chg_ctrl_en` was true (1176-1177, 1255-1268) |
| `charge_control_en_store` | 1835-1860 (write 1850) | 0x31, `BATT_CHG_CTRL_EN` | `/sys/class/qcom-battery/charge_control_en` |
| `restrict_chg_store` | 1947-1966 | calls FCC path | `/sys/class/qcom-battery/restrict_chg` |
| `restrict_cur_store` | 1911-1934 | calls FCC path if enabled | `/sys/class/qcom-battery/restrict_cur` |
| `wireless_boost_en_store` | 2011-2029 (write 2023) | 0x35, `WLS_BOOST_EN` | `/sys/class/qcom-battery/wireless_boost_en` |
| `moisture_detection_en_store` | 2048-2066 (write 2060) | 0x33, `USB_MOISTURE_DET_EN` | `/sys/class/qcom-battery/moisture_detection_en` |
| `battery_chg_ship_mode` | 2137-2152 (write 2147) | `BC_SHIP_MODE_REQ_SET` 0x36 (SHIP_MODE_PMIC) | `/sys/class/qcom-battery/ship_mode_en`; DT sets `qcom,ship-mode-immediate`, so writing 1 sends it immediately (SRC:2165-2169) |
| `wireless_fw_update` | 1612-1713 (request_firmware_nowarn 1648) | 0x40 check, 0x41 push, handles 0x42/0x43 | `/sys/class/qcom-battery/wireless_fw_update` (1798-1816) and `wireless_fw_force_update` (1778-1796) only |
| `wireless_fw_version_show` | 1755-1776 (write 1768) | `BC_WLS_FW_GET_VERSION` 0x44 | read of `/sys/class/qcom-battery/wireless_fw_version` |
| `fake_soc_store` | 1979-1998 | none (RAM only) | `/sys/class/qcom-battery/fake_soc`; capacity override branch is compiled out because `CONFIG_QTI_PMIC_GLINK_CLIENT_DEBUG` is not set (1358-1360) |

### 5.3 Automatic / lifecycle

| Function | Lines | Behavior |
|---|---|---|
| `battery_chg_reboot_notify` | 2343-2366 (write 2355) | Sends `BC_SHUTDOWN_NOTIFY` 0x47 on **every** reboot event. If `ship_mode_en` and `SYS_POWER_OFF` and **not** immediate, sends ship mode (SRC:2359-2363). With DT `qcom,ship-mode-immediate`, the poweroff ship-mode branch is not taken. |
| `battery_chg_subsys_up_work` | 1484-1514 | On PMIC Glink state UP: notify enable; re-applies cached `last_fcc_ua`/`usb_icl_ua` **only if non-zero**. Initial caches are zero, so no probe/initial write. |
| `battery_chg_check_status_work` | 809-861 | Reads status/capacity/voltage; may call `kernel_power_off()` if SOC=0 and voltage below threshold. Inactive: `qcom,shutdown-voltage` absent, so `shutdown_volt_mv=0` and the work is not scheduled (SRC:888-889). |
| `battery_chg_update_usb_type_work` | 751-807 | Reads `USB_ADAP_TYPE`; adjusts `usb_psy_desc.type`. A read, not a charger write. |
| `battery_chg_parse_dt` | 2249-2341 | Reads `BATT_CHG_CTRL_LIM_MAX` and optional DT props; no writes. |
| property getters | 941-962, 1072-1095, 1327-1371 | Read RPCs only. |

### 5.4 Explicit negative findings

- **No OTG control**, no charge-pump control, no direct fast-charge/QC/PD negotiation, no
  charge-enable opcode, and no voltage-set call exists in this driver. It reports firmware
  state and can only limit FCC / USB input current / charge thresholds (when triggered).
- **No forced charging parameters at probe.** `restrict_fcc_ua` is initialized to 1,000,000 uA
  (SRC:2566) but `restrict_chg_en` defaults false and no write is issued. If root later writes
  `restrict_chg=1` without setting `restrict_cur`, it would request 1 A FCC; this is a
  user-triggered path, not a probe default.
- **No init script** in the stock/v17 vendor ramdisk references `qcom-battery`, `ship_mode`,
  `wireless_fw_update`, `charge_control_en`, or `restrict_chg` (grep count 0). This audit added
  none.
- The only firmware-loading call is `firmware_request_nowarn()` for the wireless firmware
  (SRC:1648). It is unreachable from probe, notifications, panel events, or reboot.

## 6. Wireless charging firmware

- Firmware name comes from DT `qcom,wireless-fw-name` (SRC:2256-2257). Effective stock DT sets
  it to **`idt9418.bin`** via DTBO fragment@21. Without the overlay it is unset.
- `firmware_request_nowarn(&fw, bcdev->wls_fw_name, ...)` is at SRC:1648 inside
  `wireless_fw_update()` (SRC:1612-1713).
- Callers are only the write-only class attributes `/sys/class/qcom-battery/wireless_fw_update`
  (normal, SRC:1798-1816) and `/sys/class/qcom-battery/wireless_fw_force_update` (force,
  SRC:1778-1796). `wireless_fw_version` only sends a version read (0x44).
- Conditions before the request: name non-null; USB online, otherwise battery SOC >= 50%;
  firmware size >= 16 KiB; then `BC_WLS_FW_CHECK_UPDATE` 0x40 must return ret_code==1 before
  any `BC_WLS_FW_PUSH_BUF_REQ` 0x41 chunks are sent (SRC:1619-1685).
- **At probe: no attempt.** Under the stock DT (effective): the name is configured, but nothing
  loads it. A manual sysfs write would attempt `idt9418.bin`; no such file was found in the
  stock vendor_boot ramdisk (its availability in the vendor partition was not verified offline).
  The task adds no init trigger.

## 7. power_supply / sysfs exposure and conflicts

- `battery_chg_init_psy()` registers, in order, `usb`, `wireless`, `battery` (SRC:1446-1482;
  descriptors at 987-995, 1144-1162, 1436-1444). Names are hardcoded, not DT-configurable.
- Class `/sys/class/qcom-battery/` with attributes (SRC:2204-2225): `soh`, `resistance`,
  `moisture_detection_status`, `moisture_detection_en`, `wireless_boost_en`, `fake_soc`,
  `wireless_fw_update`, `wireless_fw_force_update`, `wireless_fw_version`, `wireless_fw_crc`,
  `wireless_fw_update_time_ms`, `wireless_type`, `ship_mode_en`, `restrict_chg`, `restrict_cur`,
  `usb_real_type`, `usb_typec_compliant`, `charge_control_en`, `battery_parallel_cell_count`.
- Writable power_supply properties: `usb/input_current_limit` (SRC:1120-1131),
  `battery/charge_control_start_threshold`, `battery/charge_control_end_threshold`
  (SRC:1393-1400). `wls_psy_set_prop` is a no-op (SRC:964-969).
- Debugfs: `/sys/kernel/debug/battery_charger/block_tx` (SRC:2228-2244, 2593).
- Thermal: one cooling device type/name `battery` (SRC:2581-2590). No DT cooling-map references
  it, so it is not automatically bound; userspace could still set its `cur_state`.
- **No conflict with the no-op MCA:** 6.18 `drivers/power/supply/mca/modules.bzl` is a no-op
  and the v17 set has no `mca_*` modules. The DTBO still has `mca_business_battery` and
  `mca_business_charger` `status="ok"`, but no driver binds them in 6.18. If MCA were ever
  restored, its supplies/classes would collide with this driver's hardcoded names.
- **No existing name conflict in v17/v18:** v17 power_supply contains only
  `ucsi-source-psy-soc:qcom,pmic_glink:qcom,ucsi1`; no `battery`/`usb`/`wireless`. The UCSI
  supply name is distinct. The driver's `qcom-battery` class is the only registrant in the
  6.18 tree.
- **Existing 6.18 consumers** will see the new supplies: USB PHY/EUD code looks up `usb`
  (e.g., `phy-msm-snps-eusb2.c`, `phy-msm-m31-eusb2.c`, `eud.c`), and `bcl_soc.c`,
  `leds-qcom-flash.c`, `leds-qti-flash.c`, `qcom-spmi-wled.c` look up `battery`. They may
  start reading/writing ICL or battery state after the supplies appear; this is normal
  consumer behavior, not a probe write by this driver, but it is a new interaction.
- **Userspace expectation:** v17 logs show Xiaomi `BattAntiAge` looking for
  `/sys/class/power_supply/battery/capacity` and `/sys/class/xm_power/charger/...`
  (v17_logcat.txt:5816). The former
  would appear if probe succeeds; the `xm_power` nodes still have no provider in 6.18. Full
  Xiaomi charging/anti-aging/fast-charge behavior is not supplied by this generic driver.

## 8. Dependency audit (21 declared + closure + ADSP runtime chain)

All of the following are recorded in `qti_battery_charger_dependency_closure.txt`:

- 21 build deps from BZL: panel_event_notifier, qti_pmic_glink, pdr_interface, qmi_helpers,
  rproc_qcom_common, qcom_smd, qcom_glink_smem, qcom_glink, qcom_ipc_logging, minidump, smem,
  debug_symbol, qcom_dma_heaps, msm_dma_iommu_mapping, mem_buf_dev, secure_buffer, qcom-scm,
  gh_rm_drv, gh_msgq, gh_dbl, gh_arm_drv.
- **All 21 are present in v17's 188-module set** (by filename and hash). The planned v18
  baseline vendor_boot set is v17 188 + `qcom-pon.ko` + `reboot-mode.ko` = 190; the battery
  candidate adds `qti_battery_charger.ko` = 191. The 21 remain present in both.
- Independent evidence `qti_target_dependencies_check.txt` (sha256
  `4023d82e75e311def1a83f83ba5421ed98694fa509aabde8cac12f5b43c868a2`) reports
  `bazel_target_deps=21`, `mapped_module_deps=21`, `missing_target_deps=0`, and
  `all_21_target_deps_present_in_v17=PASS`.
- Closure of the 21 via v17 `modules.dep` = 25 unique modules, missing = 0. Extras:
  `qcom_pdr_msg.ko`, `deferred-free-helper.ko`, `gh_mem_notifier.ko`, `qcom_tzmem.ko`.
- The target was built after the static audit: `qti_battery_charger.ko` sha256
  `8a18bf84...`; actual `modinfo` `depends=panel_event_notifier,qti_pmic_glink`, matching
  the static prediction (`of_drm_find_panel` is in built-in DRM, `CONFIG_DRM=y`; all other
  APIs are built-in). The other 19 targets are build-graph closure dependencies, not
  necessarily direct modinfo edges. See §8.1.
- ADSP/PMIC-Glink runtime prerequisites outside the 21: `qcom_q6v5_pas.ko` (in the v17
  vendor_dlkm extra set with `goodix_core.ko` and `k90_dlkm_ready.ko`; **not** among the 190
  vendor_boot modules), plus `qcom_q6v5.ko`, `mdt_loader.ko`, `qcom_sysmon.ko`,
  `qcom_pil_info.ko`, `qcom_ramdump.ko`, `glink_probe.ko`. All loaded in v17. Do not remove
  the vendor_dlkm extras.
- Not required and not present in v18: all `mca_*`, `bq27z561`, `sc8581_sy6541`,
  `qcom_i2c_pmic`, `qti_battery_debug`, `charger_ulog_glink`. Do not add them for this driver.
  (`charger_ulog_glink` uses owner 32778 too, but it is bound under the separate
  `qcom,pmic_glink_log` instance, which has its own client idr; it is not loaded in v17 in any
  case. No client-id collision exists on the target pgdev.)
- `MODINFO_VERIFICATION=VERIFIED` (see §8.1). The candidate package has 191 vendor_boot
  modules (190 + `qti_battery_charger.ko`), with qti at `modules.load:191`. The built module
  has no `alias=` (no `MODULE_DEVICE_TABLE`), so an explicit `modules.load` entry is required
  and the candidate provides it. No other module addition is indicated by this audit.

### 8.1 Build verification, source API migration, packaging and QEMU (post-audit)

- **Attempt 1 failed** at old SRC:1452: `error: no member named 'of_node' in 'struct
  power_supply_config'` (excerpt `qti_compile_error_attempt1.txt`; log
  `evidence/logs/phase2c_v18_module_build_attempt1_compile_failed.log`). In 6.18,
  `struct power_supply_config` (`common/include/linux/power_supply.h:246-261`) has
  `struct fwnode_handle *fwnode` and no `of_node`.
- **Applied migration (build process/lead, not this audit):**
  `psy_cfg.of_node = bcdev->dev->of_node;` -> `psy_cfg.fwnode = dev_fwnode(bcdev->dev);`
  (`qti_battery_charger_6.18_fwnode_api_fix.diff`). Current source sha256 `0cd50681...`;
  reverse-applying the diff reproduces stock `0bb267c2...` exactly. Net +5 lines at old line
  1452.
- **Attempt 2 succeeded** (BUILD_RC=0; targets qcom-pon, reboot-mode, qti_battery_charger;
  required low-memory flags). Built module (path above), sha256 `8a18bf84...`; readelf/modinfo:
  `name=qti_battery_charger`, `depends=panel_event_notifier,qti_pmic_glink`,
  `vermagic=6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64`,
  **no alias** (the driver has no `MODULE_DEVICE_TABLE`). Same build: qcom-pon.ko
  `depends=reboot-mode`; reboot-mode.ko `depends=` (none).
- **Packaging:** candidate vendor_boot has 191 modules (v17 188 + qcom-pon + reboot-mode +
  qti); the original 188 are byte-identical; qti is at `modules.load:191`; `modules.dep`
  gives its direct deps as `panel_event_notifier.ko` + `qti_pmic_glink.ko`; the .ko in the
  candidate ramdisk has the same sha256 `8a18bf84...`. QEMU 6.18 module-load smoke: **191
  PASS / 0 FAIL**, qti present; standalone closure 191 and merged closure 194 report
  `UNRESOLVED=0`, `CRC_MISMATCH=0`, `BAD_VERMAGIC=0`, `UNDEF_NO_VERSION=0`,
  `DUPLICATE_EXPORTS=0`. **QEMU exercises module loading only, not GLINK/ADSP probe or the
  firmware RPC.**
- **Candidate image:** `out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img`
  sha256 `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec`; pure payload
  sha256 `7501f3d880be5e9a7e1e02c3976182cde9c7b0164a2e662cd07d1d352ae9896a`; AVB verification
  PASS. Candidate DTB sha256 `1b4eaa5e...`; semantic diff over all 8 blobs shows only
  `battery_charger` status `disabled` -> `okay` (`dtb/dtb_battery_status_verify.txt`); still
  gated.
- **Source modification by this audit: none.** The one-line API migration is a documented
  build-process delta (compile-only, reverse-patch-verified) and should be disclosed in
  release notes; it is not part of the DTB status gate.

## 9. Risks (ranked)

| ID | Level | Finding / consequence |
|---|---|---|
| R1 | High (verification-gated) | Mandatory `BATT_CHG_CTRL_LIM_MAX` firmware RPC at probe is unverified offline. If the ADSP charger-PD firmware does not implement the QTI battery-charger protocol on this Xiaomi configuration, probe fails (-ETIMEDOUT/-ENODATA) and no supply is created. v17 UCSI proves the PMIC Glink channel is live, not that the battery-charger opcodes are supported. |
| R2 | Medium | This generic driver does not provide Xiaomi/MCA fast-charge, charge-pump, fuel-gauge (bq27z561), or Xiaomi anti-aging nodes. Even on successful probe, battery/USB reporting may be basic or partially correct; do not expect stock 6.6 charging behavior. |
| R3 | Medium | New root-writable control surfaces appear: `ship_mode_en` (with DT immediate mode) can send ship mode on write; `restrict_chg`/`restrict_cur` can force FCC (default 1 A if `restrict_chg=1` without a prior `restrict_cur`); `charge_control_en` + thresholds can program charge limits; `wireless_boost_en`, `moisture_detection_en`, and wireless firmware update are writable. None are triggered by probe or init scripts; accidental/userland writes remain a risk. |
| R4 | Low-Medium | The effective node's extra properties come from the stock DTBO, not the base DTB. If the overlay is not applied, probe can still succeed but wireless fw name/thermal step/ship-immediate/cooling-cells are absent. The candidate base changes status in all 8 FDT variants; if only one were changed, the bootloader-selected variant could still be disabled. |
| R5 | Low | With `qcom,thermal-mitigation-step=500000`, a cooling device with real thermal levels is registered. No DT cooling map references it, but any future/userspace thermal binding that sets `cur_state` will write FCC limits via `BATT_CHG_CTRL_LIM`. |
| R6 | Low | On success the reboot notifier sends `BC_SHUTDOWN_NOTIFY` on every reboot event (new behavior vs v17). A residual firmware that misinterprets it is a theoretical risk. |
| R7 | Low | After the supplies appear, existing USB PHY/EUD and battery-consuming drivers may issue ICL writes or read battery telemetry. These are normal consumers, but they are new interactions in v18. |
| R8 | Low (packaging) | Module is built, packaged (191 vendor_boot modules) and QEMU-load-verified. It has no `MODULE_DEVICE_TABLE`/alias, so it must remain listed explicitly in `modules.load` (candidate line 191). Keep `qcom_q6v5_pas.ko` in vendor_dlkm; otherwise the PMIC Glink channel disappears. QEMU does not exercise GLINK/ADSP probe. |
| R9 | Low (traceability) | The built `.ko` comes from source patched by the build process with the fwnode API migration; it differs from stock source. The change is compile-only and reverse-patch-verified; disclose the source delta in release notes. This audit did not modify source. |

## 10. Gate

**REQUIRES_USER_APPROVAL_FOR_DTB_STATUS**

The gate applies specifically to the one-property DT change from `disabled` to `okay` on
`/soc/qcom,pmic_glink/qcom,battery_charger` (with all 8 base variants currently changed in the
observed candidate). Loading `qti_battery_charger.ko` without that change has no effect;
enabling the node without the .ko also has no effect. No approval to flash is granted by this
audit. A separate explicit user decision is required before any image containing this DT
change is treated as flashable.

The candidate vendor image (`out_phase2_boot/vendor_boot_618_phase2c_v18_battery_candidate_avb.img`,
sha256 `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec`) is built with this
DT change and carries the gate; it is a candidate, not an approved image. The build-process
source API migration is documented in §0.1/§8.1 and is not part of the DTB status label.
This audit does not approve flashing.

Recommended read-only on-device checks after approval (not performed here):
- dmesg for `BATTERY_CHG:` errors; absence of the `Failed to read prop BATT_CHG_CTRL_LIM_MAX`
  timeout and successful `qti_battery_charger` bind.
- `/sys/class/power_supply/` shows `battery`, `usb`, `wireless`; `/sys/class/qcom-battery/` exists.
- Read `battery/present`, `status`, `capacity`, `voltage_now`, `current_now` and
  `usb/online`, `usb/voltage_now`; check `dumpsys battery` consistency.
- Do not write `wireless_fw_update`, `wireless_fw_force_update`, `ship_mode_en`, `restrict_chg`,
  or `charge_control_en` during first validation.

## 11. Evidence files and hashes

Evidence directory: `/home/kokomi/projects/k90kernel/out_phase2_boot/phase2c_v18/evidence/`.
Hashes are current as of 2026-12-17 16:47 CST.

| File (in `battery/`) | sha256 |
|---|---|
| `source_and_input_hashes.txt` | `32801cb5b617b08b82a963ceaef075fe6882f599ee5522607fb427fe44adf242` |
| `dt_battery_charger_nodes.txt` | `bb2b53e57870e40fc873b9b498cfca1f48fb93684dd693e40ff88ae69639bf57` |
| `v17_runtime_and_module_evidence.txt` | `484f7d718d8b96d61820e9b8c99ab0c290be85a040632b9648625561efb255be` |
| `qti_battery_charger_dependency_closure.txt` | `d3fd11cc98d743e26b197039867a04ef8916bca87eb3161a4e92937afc1e3a56` |
| `qti_battery_charger_write_paths.tsv` | `dfff943e8cb39927afee6a4e0310ae9e7e1c30429db14617aec377e5efdac239` |
| `qti_compile_error_attempt1.txt` | `3c37fa1019807d68c11283533a7cb4e8519c0783229fdaced009868314e03510` |
| `qti_battery_charger_6.18_fwnode_api_fix.diff` | `0bd9678b8a8e5a3ff1ed703cf5ae2987f2fc06ed154f821cdacd4b58a8815b53` |
| `qti_target_dependencies_check.txt` | `4023d82e75e311def1a83f83ba5421ed98694fa509aabde8cac12f5b43c868a2` |

Build/package/smoke evidence (relative to the evidence directory above):

| File | sha256 |
|---|---|
| `modules/qti_battery_charger.ko.modinfo.txt` | `ba5d48026861c77cadee393c25d6c4f1cb86c6d03c8c59b3544e3e7aa4ec4bba` |
| `modules/new_modules_modinfo_attempt2.txt` | `edc3ea48339e89d974e5ff18561614b171c65e1bd95e15e60845d75acb9eb1aa` |
| `build/build_command_v18_modules.txt` | `37b3da8be2346f8c51db8359618de08752e04975cb7b6f77535921e73389fdce` |
| `logs/phase2c_v18_module_build_attempt1_compile_failed.log` | `53a5178aa860a92ab36905ebef32312ea42751963b6a2d270ceab3d61ee45054` |
| `logs/phase2c_v18_module_build_attempt2_success.log` | `dfed9c851c2e984e49186b30a653b5e67df656996ed2b85ffc196ef7700d635f` |
| `logs/phase2c_v18_module_build_attempt2.rc` | `9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa` |
| `qemu/qemu_phase2c_v18_battery_candidate_191.log.validation.txt` | `593d7ddbb47ed07ee6c82fd54b83ecbc706f220b1c008bd8ec9357960f5b2b0a` |
| `v18_modules_battery_candidate.sha256` | `49ec0f498df10673fe0b0a4ab4c2ea56017e5dc31d94d2dd974acb2042f9eedc` |
| `module_delta_v17_to_v18_candidate.txt` | `96109110092d3a130f0e1773009b1b132444154fd509d081a13277c653fc0f5f` |
| `dtb/dtb_battery_status_verify.txt` | `d490f9b47a83bf5a0289222abb587485ae49a99b2f8b6ccecbcdb3a800d4928a` |
| `dtb/dtb_battery_status.diff` | `51a6aabc256c3eca553552785a817e537e6638088c411b6435337af8135a3770` |
| `phase2c_v18_validation.txt` | `fb26d39b0b82768001f57a4e311ec747fd73f20c025c297dd53c3074f9de76ed` |

Key current identities: stock source `0bb267c2...`; current patched source `0cd50681...`;
built `.ko` `8a18bf84...` (identical in candidate ramdisk); candidate DTB `1b4eaa5e...`
(8 blobs, only `status`); candidate vendor_boot AVB `5bf70ccc...`; pure payload `7501f3d8...`;
baseline 190 vendor_boot AVB `c3dbc92b...`; stock DTB `1117971e...`; stock DTBO `515e9eb9...`;
v17 module list `491856da...`. Full values in `source_and_input_hashes.txt`.

Audit completion: static audit finished; post-audit build/package/QEMU evidence incorporated
(§0.1, §8.1). Verified: patched source hash, built `.ko` hash and modinfo, 191-module candidate
packaging, QEMU 191 PASS, AVB verification, DTB semantic diff. Residual verification items:
real ADSP charger-PD firmware RPC support at probe and real-device validation (PENDING). The
DTB change remains gated by REQUIRES_USER_APPROVAL_FOR_DTB_STATUS; this report is not approval
to flash.

BATTERY_AUDIT_RESULT=PASS
