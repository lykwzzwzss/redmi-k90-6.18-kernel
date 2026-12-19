#!/system/bin/sh
# 骁龙 8 Elite (SM8750) 2+6 集群逐频点真实能效曲线采集脚本（需 Root 在实机运行）
# 配合 bq27z561 电量计实时电流*电压（或外接 RK012 功率计对照）

set -eu

OUT="${1:-/data/local/tmp/sm8750_energy_curve.csv}"
echo "cluster,freq_khz,voltage_uv,current_ua,power_mw,temp_mc" > "$OUT"

measure_policy() {
    POLICY="$1"
    NAME="$2"
    AVAIL="/sys/devices/system/cpu/cpufreq/${POLICY}/scaling_available_frequencies"
    [ -r "$AVAIL" ] || return 0

    for F in $(cat "$AVAIL"); do
        echo "$F" > "/sys/devices/system/cpu/cpufreq/${POLICY}/scaling_max_freq" 2>/dev/null || continue
        echo "$F" > "/sys/devices/system/cpu/cpufreq/${POLICY}/scaling_min_freq" 2>/dev/null || continue
        sleep 2
        V=$(cat /sys/class/power_supply/battery/voltage_now 2>/dev/null || echo 0)
        I=$(cat /sys/class/power_supply/battery/current_now 2>/dev/null || echo 0)
        T=$(cat /sys/class/power_supply/battery/temp 2>/dev/null || echo 0)
        # 粗略功率 mW（后续在 PC 端结合负载分数与 RK012 精确拟合）
        P=$(( (V / 1000) * (I / 1000) / 1000 ))
        echo "${NAME},${F},${V},${I},${P},$((T * 100))" >> "$OUT"
    done
}

echo "[*] 导出当前内核 Energy Model（如存在）..."
if [ -d /sys/kernel/debug/energy_model ]; then
    grep -R . /sys/kernel/debug/energy_model > "${OUT%.csv}_em.txt" 2>/dev/null || true
fi

echo "[*] 请在恒定负载（如单核/多核固定计算压测）下运行本脚本，输出：$OUT"
# 取消注释以执行实际扫频：
# measure_policy policy0 perf_0_5
# measure_policy policy6 prime_6_7
