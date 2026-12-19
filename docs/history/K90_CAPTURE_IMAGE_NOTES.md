# REDMI K90 (annibale) 6.18 controlled-panic capture image

This image is a **debug-only** variant of the 159-module all-in-one
`vendor_boot`. It adds `k90_boot_dumper.ko` so the kernel deliberately panics
after a delay and the Qualcomm rawdump mechanism can persist the boot dmesg.
It is not a boot fix and must not replace the normal 159-module image.

## Deliverables

| File | Size (bytes) | SHA256 |
| --- | ---: | --- |
| `out_phase2_boot/vendor_boot_618_allinone_capture_avb.img` | 100663296 | `db919ecf4c17490f086272cd6b0812209f1be4341821071c04d2aa1636889b69` |
| `out_phase2_boot/vendor_boot_618_allinone_capture.img` (pure) | 10674176 | `33c82b38a8f9ece288d0641a75fbe111da71eb9a2c82946f4bf0cc59062f2d4a` |
| `k90_boot_dumper.ko` | 14120 | `0bdcb5996b3f49f4d5464acd640f79e47ab7a3aaf6be7db5e933ee2e56e77299` |

The original 159-module image is untouched:
`vendor_boot_618_allinone_avb.img` SHA256 =
`ff8f1a451c9e187f0f60a4156808d6b96a7c7777d167cc3320a8399adba4d7b8`.

## Module

- Source: `/home/kokomi/kernel_work/android17-6.18/k90/stubs/k90_boot_dumper.c`
- Target: `//k90/stubs:k90_boot_dumper` (Kleaf `ddk_module`)
- Built with `tools/bazel --host_jvm_args=-Xmx2g build --lto=none --jobs=2 //k90/stubs:k90_boot_dumper`, `BUILD_RC=0`.
- `module_param(delay_sec, uint, 0444)`, default `20` seconds.
- init logs `k90_boot_dumper: armed for %u s` and schedules delayed work;
  the worker logs `k90_boot_dumper: triggering controlled panic for rawdump capture`
  then calls `panic("k90_boot_dumper_capture")`.
- exit calls `cancel_delayed_work_sync()`.
- To change the delay without rebuilding, override the read-only parameter on the
  kernel cmdline: `k90_boot_dumper.delay_sec=45`.

## Placement and validation

- Final module set: 160 modules. `modules.load` line 1 is `k90_boot_dumper.ko`,
  followed by the original 159-module order; `modules.load.recovery` matches.
- Closure: `UNRESOLVED=0`, `CRC_MISMATCH=0`, `BAD_VERMAGIC=0`,
  `UNDEF_NO_VERSION=0`, `DUPLICATE_EXPORTS=0` (160 modules, counts:
  phase1=109, phase2=50, extra=1).
- AVB: 96 MiB, `Algorithm: NONE`, sha256, partition `vendor_boot`, original
  fingerprint prop `Redmi/annibale/annibale:15/AQ3A.250226.002/OS4.0.7.0.XPKCN:user/release-keys`,
  `avbtool verify_image` PASS.
- Stock DTB, 7-line bootconfig (stock 6 + `androidboot.selinux=permissive`) and
  vendor cmdline (ramoops parameters retained) verified byte-identical to the
  staging inputs.
- QEMU was intentionally not run: the module would panic at 20 s.
- No device was connected, no fastboot, no flash.

## Scripts and evidence

- Pack: `out_phase2_boot/scripts/package_phase2_capture_allinone.sh`
- Verify: `out_phase2_boot/scripts/verify_phase2_capture.sh`
- Evidence: `out_phase2_boot/capture/evidence/`
  (`final_verification_capture.txt`, `summary.json`, `final_modules.tsv`,
  `allinone_validation.txt`, AVB info/verify logs).
- Build logs: `out_phase2_boot/evidence/build/capture_dumper_build.log`,
  `..._rc.txt` (`BUILD_RC=0`).

## Caveats

- The timer starts only after `k90_boot_dumper.ko` is successfully inserted.
  If init blocks before loading this module (or loading it fails), no panic and
  no rawdump are produced. It is first in `modules.load` to minimize that window.
- The 20 s delay is measured from module init, not from boot start.
- Panic delivery to rawdump depends on the device's normal crash/dump path.
- This image is only for capturing the 90 s boot log; it is expected to panic.
