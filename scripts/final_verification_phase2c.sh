#!/usr/bin/env bash
set -euo pipefail
P=/home/kokomi/projects/k90kernel
OUT=$P/out_phase2_boot
EV=$OUT/phase2c/evidence
mkdir -p "$EV"
F=$EV/final_verification_phase2c.txt
cd "$P"
{
  echo '=== Phase 2C final verification ==='
  echo
  echo '## securemsm source'
  echo 'branch=sec-kernel.lnx.14.17.r2-rel'
  echo "commit=$(git -C /home/kokomi/kernel_work/securemsm-kernel log -1 --format=%H)"
  echo 'clone=/home/kokomi/kernel_work/securemsm-kernel (clean, unmodified)'
  echo 'aosp_copy=/home/kokomi/kernel_work/android17-6.18/vendor/qcom/opensource/securemsm-kernel (build-adapted)'
  echo
  echo '## images (96MiB AVB)'
  sha256sum out_phase2_boot/vendor_boot_618_phase2c_avb.img out_phase2_boot/vendor_boot_618_phase2c_capture_avb.img
  stat -c '%s %n' out_phase2_boot/vendor_boot_618_phase2c_avb.img out_phase2_boot/vendor_boot_618_phase2c_capture_avb.img
  echo 'pure images:'
  sha256sum out_phase2_boot/vendor_boot_618_phase2c.img out_phase2_boot/vendor_boot_618_phase2c_capture.img
  stat -c '%s %n' out_phase2_boot/vendor_boot_618_phase2c.img out_phase2_boot/vendor_boot_618_phase2c_capture.img
  echo
  echo '## normal closure (184 modules)'
  cat out_phase2_boot/phase2c/normal/evidence/build/closure.log
  echo
  echo '## normal AVB verify'
  cat out_phase2_boot/phase2c/normal/evidence/avb.verify.txt
  echo
  echo '## smcinvoke modalias (readelf .modinfo)'
  readelf -p .modinfo out_phase2_boot/phase2c/normal/work/modules/smcinvoke_dlkm.ko | grep -E 'alias|vermagic|depends' | sed 's/^ *//'
  echo
  echo '## normal validation'
  cat out_phase2_boot/phase2c/normal/evidence/phase2c_validation.txt
  echo
  echo '## capture closure (185 modules)'
  cat out_phase2_boot/phase2c/capture/evidence/build/closure.log
  echo
  echo '## capture AVB verify'
  cat out_phase2_boot/phase2c/capture/evidence/avb.verify.txt
  echo
  echo '## capture validation'
  cat out_phase2_boot/phase2c/capture/evidence/phase2c_validation.txt
  echo
  echo '## QEMU smoke (normal 184 modules)'
  grep -E 'Smoke completed|Modules PASS|Modules FAIL|Kernel findings|VERDICT' out_phase2_boot/phase2c/normal/evidence/qemu_phase2c_184.parse.txt
  echo
  echo '## QEMU supplementary smcinvoke probe (synthetic DT node, same compatible)'
  cat out_phase2_boot/phase2c/normal/evidence/qemu_phase2c_184_smcinvoke_probe_summary.txt
  echo
  echo '## Phase 2B / Phase 2 all-in-one images unchanged'
  sha256sum out_phase2_boot/vendor_boot_618_allinone_avb.img out_phase2_boot/vendor_boot_618_allinone_capture_avb.img out_phase2_boot/vendor_boot_618_phase2b_avb.img out_phase2_boot/vendor_boot_618_phase2b_capture_avb.img
  echo
  echo '## existing modules changed vs Phase 2B normal'
  python3 - <<'PY'
import hashlib, os
old='out_phase2_boot/phase2b/normal/work/modules'
new='out_phase2_boot/phase2c/normal/work/modules'
changed=[]
for f in sorted(os.listdir(new)):
    if not f.endswith('.ko') or not os.path.exists(os.path.join(old,f)):
        continue
    a=hashlib.sha256(open(os.path.join(old,f),'rb').read()).hexdigest()
    b=hashlib.sha256(open(os.path.join(new,f),'rb').read()).hexdigest()
    if a!=b:
        changed.append((f,a,b))
print('changed_count=%d' % len(changed))
for f,a,b in changed:
    print('%s old=%s new=%s' % (f,a,b))
PY
  echo
  echo '## Phase 2C new modules (10)'
  for m in smcinvoke_dlkm qce50_dlkm qcedev-mod_dlkm qcrypto-msm_dlkm tz_log_dlkm tmecom-intf_dlkm hdcp_qseecom_dlkm qrng_dlkm smmu_proxy_dlkm sps_drv; do
    f=out_phase2_boot/phase2c/normal/work/modules/$m.ko
    echo "$(sha256sum "$f" | cut -d' ' -f1) $(stat -c%s "$f") $m.ko"
  done
} > "$F"
cp "$F" "$P/final_verification_phase2c.txt"
echo "wrote $F and $P/final_verification_phase2c.txt"
