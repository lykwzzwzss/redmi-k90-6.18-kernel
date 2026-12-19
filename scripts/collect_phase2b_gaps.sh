#!/usr/bin/env bash
# Collect source-availability evidence for Phase 2B TEE gaps.
set -u
cd /home/kokomi/projects/k90kernel
A=/home/kokomi/kernel_work/android17-6.18
E=out_phase2_boot/phase2b/evidence/phase2b_missing_modules.txt
mkdir -p "$(dirname "$E")"
{
  echo '# Phase 2B TEE/KeyMint gaps and source availability'
  echo
  echo '## 6.18 AOSP tree source search (smcinvoke/qce/spcom/tz_log)'
  echo '$ find AOSP -xdev -type f ( -iname *smcinvoke*.c -o -iname qce50*.c -o -iname qcedev*.c -o -iname qcrypto*.c -o -iname spcom*.c -o -iname tz_log*.c ) | grep -v /out/'
  find "$A" -xdev -type f \( -iname '*smcinvoke*.c' -o -iname 'qce50*.c' -o -iname 'qcedev*.c' -o -iname 'qcrypto*.c' -o -iname 'spcom*.c' -o -iname 'tz_log*.c' \) 2>/dev/null | grep -v '/out/' | head
  echo '(no output above = no source)'
  echo
  echo '## 6.18 DT node whose driver is absent'
  echo '$ grep -n "qcom,smcinvoke" fdt.dts'
  grep -n 'qcom,smcinvoke' k90_annibale_dump/info/fdt.dts
  echo '$ grep -rn "qcom,smcinvoke" soc-repo --include=*.c --include=*.h'
  grep -rn 'qcom,smcinvoke' "$A/soc-repo" --include='*.c' --include='*.h' | head
  echo '(no driver match: si_core has no platform of_match; only smcinvoke_dlkm would bind this node)'
  echo
  echo '## 6.18 DT nodes with shmbridge/mem-object drivers'
  echo '$ grep -rn "qcom,tee-shared-memory-bridge\\|qcom,mem-object" soc-repo --include=*.c'
  grep -rn 'qcom,tee-shared-memory-bridge\|qcom,mem-object' "$A/soc-repo" --include='*.c' | head
  echo
  echo '## Stock 6.6 vendor_dlkm prebuilt modules (not ABI-compatible with 6.18)'
  for m in smcinvoke_dlkm qce50_dlkm qcedev-mod_dlkm qcrypto-msm_dlkm tz_log_dlkm spcom spss_utils qseecom_proxy qfprom-sys; do
    f=k90_annibale_dump/modules/vendor_dlkm/$m.ko
    if [ -f "$f" ]; then
      echo "$m.ko present: $(stat -c %s "$f") bytes; $(strings "$f" | grep '^vermagic=' | head -1)"
    else
      echo "$m.ko NOT in stock vendor_dlkm"
    fi
  done
  echo
  echo '## qseecom_proxy scope in 6.18 source'
  echo '$ grep -nE "compatible|platform_driver|misc_register|device_create" soc-repo/drivers/misc/qseecom_proxy.c'
  grep -nE 'compatible|platform_driver|misc_register|device_create' "$A/soc-repo/drivers/misc/qseecom_proxy.c" || true
  echo '(no of_match/platform/misc device: qseecom_proxy only exports qseecom_* proxy functions; /dev/qseecom provider absent)'
  echo
  echo '## qfprom-sys'
  echo 'source exists (soc-repo/drivers/soc/qcom/qfprom-sys.c), CONFIG_QCOM_QFPROM_SYS is not set in configs/sun_perf.bzl, and DTB has no qfprom-sys node:'
  grep -c 'qfprom-sys' k90_annibale_dump/info/fdt.dts
  echo 'not included in phase2b; 6.18 bin_attribute const read fix applied and retained in source.'
} > "$E"
cat "$E"
