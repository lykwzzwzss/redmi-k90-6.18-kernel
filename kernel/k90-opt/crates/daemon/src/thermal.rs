//! 温控与功耗联合仲裁引擎：多温区读取 + 带死区/滞回/斜率限制的 PID 精细温控。
//!
//! 安全原则：配置的阈值会被 sanitize（拒绝 95°C 以上 SoC / 48°C 以上电池的暴力策略），
//! 超过安全上限时直接强制最大降载；充电时优先降低充电电流（throttle_charge_first）。

use std::fs;

use k90_common::config::OptConfig;
use k90_common::state::{SystemSnapshot, ThermalLevel};
use k90_common::sysfs::SysFs;

const SKIN_KEYWORDS: &[&str] = &["skin", "shell", "back"];

#[derive(Debug, Clone)]
pub struct ThermalBudget {
    pub perf_max_khz: u32,
    pub prime_max_khz: u32,
    /// GPU 温控封顶频点（kHz）；None 表示不封顶。FAS/GPU 引擎会在其基础上继续取 min。
    pub gpu_max_khz: Option<u32>,
    pub charge_current_limit_ua: Option<u32>,
    pub aggressive_freeze: bool,
    pub throttle: f32,
}

impl ThermalBudget {
    pub fn unthrottled(perf_max_khz: u32, prime_max_khz: u32) -> Self {
        Self {
            perf_max_khz,
            prime_max_khz,
            gpu_max_khz: None,
            charge_current_limit_ua: None,
            aggressive_freeze: false,
            throttle: 0.0,
        }
    }
}

/// 以温度误差（摄氏度）为输入的 PID + 抗积分饱和 + 输出斜率限制控制器。
pub struct PidController {
    kp: f32,
    ki: f32,
    kd: f32,
    deadband_c: f32,
    max_rate_per_s: f32,
    integral: f32,
    prev_error: Option<f32>,
    output: f32,
}

impl PidController {
    pub fn new(kp: f32, ki: f32, kd: f32, deadband_c: f32, max_rate_per_s: f32) -> Self {
        Self {
            kp,
            ki,
            kd,
            deadband_c: deadband_c.max(0.0),
            max_rate_per_s: max_rate_per_s.max(0.0),
            integral: 0.0,
            prev_error: None,
            output: 0.0,
        }
    }

    pub fn output(&self) -> f32 {
        self.output
    }

    /// 误差 = 当前温度 - 目标温度（摄氏度，正数表示过热需要降载）。
    pub fn update(&mut self, error_c: f32, dt_s: f32) -> f32 {
        let dt = dt_s.clamp(0.05, 5.0);
        let mut error = error_c;
        if error.abs() <= self.deadband_c {
            error = 0.0;
        }
        let proportional = self.kp * error;
        let derivative = match self.prev_error {
            Some(prev) => self.kd * (error - prev) / dt,
            None => 0.0,
        };
        let mut integral = (self.integral + error * dt).max(0.0);
        let mut raw = proportional + derivative + self.ki * integral;
        // 抗积分饱和：正向饱和时不再累加积分
        if raw > 1.0 && error > 0.0 {
            integral = self.integral;
            raw = proportional + derivative + self.ki * integral;
        }
        if raw < 0.0 {
            raw = 0.0;
        }
        let target = raw.clamp(0.0, 1.0);
        let max_delta = self.max_rate_per_s * dt;
        let next = if target > self.output {
            (self.output + max_delta).min(target)
        } else {
            (self.output - max_delta).max(target)
        };
        self.integral = integral;
        self.prev_error = Some(error);
        self.output = next.clamp(0.0, 1.0);
        self.output
    }

    /// 安全上限触发时直接拉满输出，并清除积分与微分历史。
    pub fn force(&mut self, output: f32) {
        self.output = output.clamp(0.0, 1.0);
        self.integral = 0.0;
        self.prev_error = None;
    }

    pub fn reset(&mut self) {
        self.integral = 0.0;
        self.prev_error = None;
        self.output = 0.0;
    }
}

pub struct ThermalEngine {
    cfg: OptConfig,
    sys: SysFs,
    pid: PidController,
    last_update_ms: Option<u64>,
    level: ThermalLevel,
    last_throttle: f32,
    charge_original_ua: Option<String>,
    charge_limited: bool,
    warned_no_zones: bool,
}

impl ThermalEngine {
    pub fn new(cfg: &OptConfig, sys: SysFs) -> Self {
        let t = &cfg.thermal;
        Self {
            cfg: cfg.clone(),
            sys,
            pid: PidController::new(
                t.pid_kp,
                t.pid_ki,
                t.pid_kd,
                t.deadband_mc as f32 / 1000.0,
                t.pid_max_rate_per_s,
            ),
            last_update_ms: None,
            level: ThermalLevel::Normal,
            last_throttle: 0.0,
            charge_original_ua: None,
            charge_limited: false,
            warned_no_zones: false,
        }
    }

    pub fn throttle(&self) -> f32 {
        self.last_throttle
    }

    fn classify_zone(&self, zone_type: &str) -> Option<ZoneClass> {
        let lower = zone_type.to_ascii_lowercase();
        if self.cfg.thermal.battery_zone_keywords.iter().any(|k| lower.contains(&k.to_ascii_lowercase())) {
            return Some(ZoneClass::Battery);
        }
        if self.cfg.thermal.soc_zone_keywords.iter().any(|k| lower.contains(&k.to_ascii_lowercase())) {
            return Some(ZoneClass::Soc);
        }
        if SKIN_KEYWORDS.iter().any(|k| lower.contains(k)) {
            return Some(ZoneClass::Skin);
        }
        None
    }

    pub fn sample(&mut self, snap: &mut SystemSnapshot) {
        let battery_supply = self.cfg.paths.battery_supply.clone();
        let mut battery_mc = self
            .sys
            .read_i32(&format!("{}/temp", battery_supply))
            .ok()
            .map(|t| if t.abs() < 2_000 { t * 100 } else { t });

        let status_path = format!("{}/status", battery_supply);
        snap.is_charging = match self.sys.read_trimmed(&status_path) {
            Ok(status) => status.eq_ignore_ascii_case("Charging"),
            Err(_) => self
                .sys
                .read_i32(&format!("{}/current_now", battery_supply))
                .map(|v| v > 0)
                .unwrap_or(false),
        };

        let host = self.sys.host_path(&self.cfg.paths.thermal_root);
        let mut soc_max: Option<i32> = None;
        let mut battery_zone_max: Option<i32> = None;
        let mut skin_max: Option<i32> = None;
        let mut zone_count = 0usize;
        if let Ok(entries) = fs::read_dir(&host) {
            for entry in entries.flatten() {
                let name = entry.file_name().to_string_lossy().to_string();
                if !name.starts_with("thermal_zone") {
                    continue;
                }
                let base = format!("{}/{}", self.cfg.paths.thermal_root.trim_end_matches('/'), name);
                let zone_type = self.sys.read_trimmed(&format!("{}/type", base)).unwrap_or_default();
                let temp = match self.sys.read_i32(&format!("{}/temp", base)) {
                    Ok(v) if (-50_000..200_000).contains(&v) => v,
                    _ => continue,
                };
                zone_count += 1;
                match self.classify_zone(&zone_type) {
                    Some(ZoneClass::Soc) => soc_max = Some(soc_max.map_or(temp, |m| m.max(temp))),
                    Some(ZoneClass::Battery) => {
                        battery_zone_max = Some(battery_zone_max.map_or(temp, |m| m.max(temp)))
                    }
                    Some(ZoneClass::Skin) => skin_max = Some(skin_max.map_or(temp, |m| m.max(temp))),
                    None => {}
                }
            }
        }
        if battery_mc.is_none() {
            battery_mc = battery_zone_max;
        }
        if let Some(v) = battery_mc {
            snap.battery_temp_mc = v;
        }
        match soc_max {
            Some(v) => snap.soc_temp_mc = v,
            None => snap.soc_temp_mc = snap.battery_temp_mc,
        }
        snap.skin_temp_mc = skin_max.unwrap_or(snap.battery_temp_mc);
        if zone_count == 0 && !self.warned_no_zones {
            self.warned_no_zones = true;
            eprintln!("[k90-optd] warning: no readable thermal zones, falling back to battery temperature only");
        }
    }

    pub fn compute_budget(&mut self, now_ms: u64, snap: &mut SystemSnapshot) -> ThermalBudget {
        let (scene_perf, scene_prime) = self.cfg.profile_for_scene(snap.scene);
        if !self.cfg.thermal.enabled {
            snap.thermal_level = ThermalLevel::Normal;
            self.level = ThermalLevel::Normal;
            self.last_throttle = 0.0;
            return ThermalBudget::unthrottled(scene_perf, scene_prime);
        }

        let dt_s = match self.last_update_ms {
            Some(prev) if now_ms > prev => (now_ms - prev) as f32 / 1000.0,
            _ => 0.5,
        };
        self.last_update_ms = Some(now_ms);
        let t = &self.cfg.thermal;
        let charge_offset = if snap.is_charging { t.charge_offset_mc } else { 0 };
        let soc_error = snap.soc_temp_mc - t.soc_temp_warn_mc + charge_offset;
        let bat_error = snap.battery_temp_mc - t.bat_temp_warn_mc + charge_offset;
        let error_mc = soc_error.max(bat_error);
        let error_c = error_mc as f32 / 1000.0;

        let emergency = snap.soc_temp_mc >= t.safety_soc_mc || snap.battery_temp_mc >= t.safety_bat_mc;
        let throttle = if emergency {
            self.pid.force(1.0);
            1.0
        } else {
            self.pid.update(error_c, dt_s)
        };
        self.last_throttle = throttle;

        let perf_floor = t
            .min_perf_khz
            .max(self.cfg.freq_profiles.perf_min_real)
            .min(scene_perf);
        let prime_floor = t
            .min_prime_khz
            .max(self.cfg.freq_profiles.prime_min_real)
            .min(scene_prime);
        let perf_cap = scale_cap(scene_perf, perf_floor, throttle);
        let prime_cap = scale_cap(scene_prime, prime_floor, throttle);

        let charge_current_limit_ua = if snap.is_charging && t.throttle_charge_first && throttle >= t.charge_throttle_start {
            Some(if throttle >= 0.7 {
                t.charge_limit_critical_ua
            } else {
                t.charge_limit_hot_ua
            })
        } else {
            None
        };

        self.level = next_level(self.level, throttle);
        snap.thermal_level = self.level;

        let budget = ThermalBudget {
            perf_max_khz: perf_cap,
            prime_max_khz: prime_cap,
            gpu_max_khz: self.gpu_cap(throttle),
            charge_current_limit_ua,
            aggressive_freeze: throttle >= 0.25,
            throttle,
        };
        budget
    }

    /// 按热控 PID 油门线性计算 GPU 封顶频点；油门低于起始阈值时完全不干预 GPU。
    fn gpu_cap(&self, throttle: f32) -> Option<u32> {
        let g = &self.cfg.gpu;
        if !g.enabled || g.thermal_max_khz <= g.thermal_min_khz {
            return None;
        }
        let start = g.thermal_start_throttle.clamp(0.0, 0.99);
        if throttle <= start {
            return None;
        }
        let t = ((throttle - start) / (1.0 - start)).clamp(0.0, 1.0);
        let span = (g.thermal_max_khz - g.thermal_min_khz) as f32;
        Some(g.thermal_max_khz - (span * t) as u32)
    }

    /// 按热预算写入或恢复充电电流上限（constant_charge_current_max）。
    pub fn apply_charge_limit(&mut self, snap: &SystemSnapshot, budget: &ThermalBudget) {
        let path = format!("{}/constant_charge_current_max", self.cfg.paths.battery_supply);
        if let Some(limit) = budget.charge_current_limit_ua.filter(|_| snap.is_charging) {
            if self.charge_original_ua.is_none() {
                if let Ok(orig) = self.sys.read_trimmed(&path) {
                    if orig.parse::<u32>().is_ok() {
                        self.charge_original_ua = Some(orig);
                    }
                }
            }
            let target = match self.charge_original_ua.as_deref().and_then(|s| s.parse::<u32>().ok()) {
                Some(orig) => limit.min(orig),
                None => limit,
            };
            if self.sys.exists(&path) {
                let _ = self.sys.write_if_changed(&path, &target.to_string());
                self.charge_limited = true;
            }
        } else if self.charge_limited {
            if let Some(orig) = self.charge_original_ua.clone() {
                let _ = self.sys.write_if_changed(&path, &orig);
            }
            self.charge_limited = false;
        }
    }
}

enum ZoneClass {
    Soc,
    Battery,
    Skin,
}

fn scale_cap(scene_cap: u32, floor: u32, throttle: f32) -> u32 {
    if scene_cap <= floor {
        return scene_cap;
    }
    let span = (scene_cap - floor) as f32;
    floor + (span * (1.0 - throttle.clamp(0.0, 1.0))) as u32
}

fn next_level(current: ThermalLevel, throttle: f32) -> ThermalLevel {
    use ThermalLevel::*;
    match current {
        Normal => {
            if throttle >= 0.80 {
                Critical
            } else if throttle >= 0.40 {
                Hot
            } else if throttle >= 0.10 {
                Warm
            } else {
                Normal
            }
        }
        Warm => {
            if throttle >= 0.80 {
                Critical
            } else if throttle >= 0.40 {
                Hot
            } else if throttle < 0.05 {
                Normal
            } else {
                Warm
            }
        }
        Hot => {
            if throttle >= 0.80 {
                Critical
            } else if throttle < 0.35 {
                if throttle < 0.05 {
                    Normal
                } else {
                    Warm
                }
            } else {
                Hot
            }
        }
        Critical => {
            if throttle < 0.70 {
                if throttle < 0.35 {
                    if throttle < 0.05 {
                        Normal
                    } else {
                        Warm
                    }
                } else {
                    Hot
                }
            } else {
                Critical
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pid_saturates_and_releases_smoothly() {
        let mut pid = PidController::new(0.08, 0.02, 0.30, 0.3, 0.25);
        // 持续 5°C 过热，0.5s 步进：输出应上升但每步受斜率限制
        let first = pid.update(5.0, 0.5);
        assert!(first > 0.0 && first <= 0.125 + 1e-6, "first={}", first);
        for _ in 0..40 {
            pid.update(5.0, 0.5);
        }
        assert!(pid.output() > 0.6);
        for _ in 0..80 {
            pid.update(20.0, 0.5);
        }
        assert!((pid.output() - 1.0).abs() < 1e-4);
        // 温度低于目标 5°C，30 秒内应完全释放
        for _ in 0..60 {
            pid.update(-5.0, 0.5);
        }
        assert!(pid.output() < 0.05, "output={}", pid.output());
    }

    #[test]
    fn pid_deadband_ignores_small_errors() {
        let mut pid = PidController::new(0.08, 0.02, 0.30, 0.3, 0.25);
        for _ in 0..20 {
            assert_eq!(pid.update(0.2, 0.5), 0.0);
        }
        let mut pid2 = PidController::new(0.08, 0.02, 0.30, 0.3, 0.25);
        pid2.update(4.0, 0.5);
        pid2.update(4.0, 0.5);
        let before = pid2.output();
        pid2.update(4.2, 0.5);
        assert!(pid2.output() >= before);
    }

    #[test]
    fn safety_ceiling_rejects_105c() {
        let mut cfg = OptConfig::default();
        cfg.thermal.soc_temp_max_mc = 105_000;
        let mut warnings = Vec::new();
        cfg.thermal.sanitize(&mut warnings);
        assert_eq!(cfg.thermal.soc_temp_max_mc, 95_000);
        assert!(cfg.thermal.soc_temp_warn_mc < 95_000);
        assert!(!warnings.is_empty());
    }

    #[test]
    fn level_hysteresis() {
        assert_eq!(next_level(ThermalLevel::Warm, 0.39), ThermalLevel::Warm);
        assert_eq!(next_level(ThermalLevel::Warm, 0.40), ThermalLevel::Hot);
        assert_eq!(next_level(ThermalLevel::Hot, 0.36), ThermalLevel::Hot);
        assert_eq!(next_level(ThermalLevel::Hot, 0.34), ThermalLevel::Warm);
        assert_eq!(next_level(ThermalLevel::Critical, 0.71), ThermalLevel::Critical);
        assert_eq!(next_level(ThermalLevel::Critical, 0.69), ThermalLevel::Hot);
    }

    #[test]
    fn cap_scaling_endpoints() {
        assert_eq!(scale_cap(3_000_000, 1_000_000, 0.0), 3_000_000);
        assert_eq!(scale_cap(3_000_000, 1_000_000, 1.0), 1_000_000);
        assert_eq!(scale_cap(3_000_000, 1_000_000, 0.5), 2_000_000);
    }
}
