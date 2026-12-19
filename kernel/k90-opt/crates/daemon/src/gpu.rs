//! Adreno 830 (kgsl) GPU 上限联动引擎。
//!
//! 只通过 kgsl max_pwrlevel（首选）或 devfreq/max_freq（回退）做"封顶"，
//! 绝不改写 msm-adreno-tz / gpubw_mon / GMU 等原厂频率调节器。
//! 三个输入：
//!  - thermal PID 给出的 gpu_max_khz：高温线性降档；
//!  - FAS 满帧富余：锁定甜点档节省功耗；
//!  - gpu_busy_percentage 高且帧时间吃紧：立即放开 FAS 上限，保证帧率。
//! 退出/--once 时恢复启动时读到的原厂上限（max_pwrlevel 或 max_freq）。

use k90_common::config::OptConfig;
use k90_common::sysfs::SysFs;

use crate::fas::FasOutput;
use crate::thermal::ThermalBudget;

#[derive(Debug, Clone, Default)]
pub struct GpuReport {
    pub active: bool,
    pub method: String,
    pub available_khz: Vec<u32>,
    pub max_khz: u32,
    pub original_max_khz: u32,
    pub thermal_cap_khz: Option<u32>,
    pub sweet_applied: bool,
    pub busy_pct: f32,
    pub frame_tight: bool,
    pub applied: bool,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum Method {
    None,
    MaxPwrLevel,
    DevFreq,
}

impl Method {
    fn as_str(self) -> &'static str {
        match self {
            Method::None => "none",
            Method::MaxPwrLevel => "max_pwrlevel",
            Method::DevFreq => "devfreq_max_freq",
        }
    }
}

pub struct GpuEngine {
    cfg: OptConfig,
    sys: SysFs,
    method: Method,
    /// kgsl 档位顺序（由快到慢），或 devfreq 升序。
    freqs_khz: Vec<u32>,
    orig_level: Option<u32>,
    orig_max_freq_hz: Option<u64>,
    current_level: Option<u32>,
    current_max_freq_hz: Option<u64>,
    orig_max_khz: u32,
    applied: bool,
    last_fas_windows: u64,
    surplus_streak: u32,
}

fn join(base: &str, file: &str) -> String {
    format!("{}/{}", base.trim_end_matches('/'), file)
}

fn parse_percent(text: &str) -> Option<f32> {
    text.trim().trim_end_matches('%').trim().parse::<f32>().ok()
}

fn parse_khz_list(text: &str) -> Vec<u32> {
    text.split_whitespace()
        .filter_map(|v| v.parse::<u32>().ok())
        .collect()
}

fn parse_hz_list_khz(text: &str) -> Vec<u32> {
    text.split_whitespace()
        .filter_map(|v| v.parse::<u64>().ok())
        .map(|v| (v / 1000) as u32)
        .collect()
}

impl GpuEngine {
    pub fn new(cfg: &OptConfig, sys: SysFs) -> Self {
        let mut engine = Self {
            cfg: cfg.clone(),
            sys,
            method: Method::None,
            freqs_khz: Vec::new(),
            orig_level: None,
            orig_max_freq_hz: None,
            current_level: None,
            current_max_freq_hz: None,
            orig_max_khz: 0,
            applied: false,
            last_fas_windows: 0,
            surplus_streak: 0,
        };
        engine.detect();
        engine
    }

    pub fn method(&self) -> &str {
        self.method.as_str()
    }

    pub fn original_max_khz(&self) -> u32 {
        self.orig_max_khz
    }

    pub fn available_khz(&self) -> &[u32] {
        &self.freqs_khz
    }

    fn detect(&mut self) {
        let cfg = &self.cfg.gpu;
        if !cfg.enabled {
            return;
        }
        let requested = cfg.cap_method.as_str();
        let pwrlevel_path = join(&cfg.kgsl_path, "max_pwrlevel");
        let devfreq_path = join(&cfg.devfreq_path, "max_freq");
        let use_pwr = match requested {
            "max_pwrlevel" => self.sys.exists(&pwrlevel_path),
            "devfreq" => false,
            _ => self.sys.exists(&pwrlevel_path),
        };
        if use_pwr {
            self.method = Method::MaxPwrLevel;
        } else if self.sys.exists(&devfreq_path) {
            self.method = Method::DevFreq;
        } else {
            return;
        }

        match self.method {
            Method::MaxPwrLevel => {
                if let Ok(v) = self.sys.read_i64(&pwrlevel_path) {
                    self.orig_level = Some(v.max(0) as u32);
                }
                let mut freqs = self
                    .sys
                    .read_trimmed(&join(&cfg.kgsl_path, "gpu_available_frequencies"))
                    .map(|t| parse_khz_list(&t))
                    .unwrap_or_default();
                if freqs.is_empty() {
                    freqs = self
                        .sys
                        .read_trimmed(&join(&cfg.devfreq_path, "available_frequencies"))
                        .map(|t| parse_hz_list_khz(&t))
                        .unwrap_or_default();
                }
                if freqs.is_empty() {
                    freqs = cfg.freqs_khz.clone();
                }
                freqs.sort_by(|a, b| b.cmp(a));
                freqs.dedup();
                if freqs.is_empty() {
                    self.method = Method::None;
                    return;
                }
                let orig = self.orig_level.unwrap_or(0).min(freqs.len() as u32 - 1);
                self.orig_level = Some(orig);
                self.current_level = Some(orig);
                self.orig_max_khz = freqs[orig as usize];
                self.freqs_khz = freqs;
            }
            Method::DevFreq => {
                let mut freqs = self
                    .sys
                    .read_trimmed(&join(&cfg.devfreq_path, "available_frequencies"))
                    .map(|t| parse_hz_list_khz(&t))
                    .unwrap_or_default();
                if freqs.is_empty() {
                    freqs = cfg.freqs_khz.clone();
                }
                freqs.sort_unstable();
                freqs.dedup();
                if freqs.is_empty() {
                    self.method = Method::None;
                    return;
                }
                let orig = self
                    .sys
                    .read_i64(&devfreq_path)
                    .ok()
                    .filter(|v| *v > 0)
                    .map(|v| v as u64)
                    .unwrap_or((freqs[freqs.len() - 1] as u64) * 1000);
                self.orig_max_freq_hz = Some(orig);
                self.current_max_freq_hz = Some(orig);
                self.orig_max_khz = (orig / 1000) as u32;
                self.freqs_khz = freqs;
            }
            Method::None => {}
        }
    }

    fn read_busy_pct(&self) -> f32 {
        self.sys
            .read_trimmed(&join(&self.cfg.gpu.kgsl_path, "gpu_busy_percentage"))
            .ok()
            .and_then(|t| parse_percent(&t))
            .unwrap_or(0.0)
    }

    fn target_level(&self, cap_khz: u32) -> Option<u32> {
        let orig = self.orig_level? as usize;
        if self.freqs_khz.is_empty() {
            return None;
        }
        if cap_khz >= self.freqs_khz[orig] {
            return Some(orig as u32);
        }
        for (idx, khz) in self.freqs_khz.iter().enumerate().skip(orig) {
            if *khz <= cap_khz {
                return Some(idx as u32);
            }
        }
        Some((self.freqs_khz.len() - 1) as u32)
    }

    fn target_freq_hz(&self, cap_khz: u32) -> Option<u64> {
        let orig = self.orig_max_freq_hz?;
        let desired = (cap_khz as u64) * 1000;
        if desired >= orig {
            return Some(orig);
        }
        let mut best = self.freqs_khz.first().map(|v| (*v as u64) * 1000)?;
        for khz in &self.freqs_khz {
            let hz = (*khz as u64) * 1000;
            if hz <= desired && hz <= orig {
                best = hz;
            } else if hz > desired {
                break;
            }
        }
        Some(best)
    }

    fn apply_level(&mut self, level: u32, orig: u32) -> bool {
        let path = join(&self.cfg.gpu.kgsl_path, "max_pwrlevel");
        let ok = matches!(
            self.sys.write_if_changed(&path, &level.to_string()),
            Ok(k90_common::sysfs::WriteResult::Written)
                | Ok(k90_common::sysfs::WriteResult::Unchanged)
                | Ok(k90_common::sysfs::WriteResult::DryRun)
        );
        if ok {
            self.current_level = Some(level);
            self.applied = level != orig;
        }
        ok
    }

    fn apply_freq_hz(&mut self, hz: u64, orig_hz: u64) -> bool {
        let path = join(&self.cfg.gpu.devfreq_path, "max_freq");
        let ok = matches!(
            self.sys.write_if_changed(&path, &hz.to_string()),
            Ok(k90_common::sysfs::WriteResult::Written)
                | Ok(k90_common::sysfs::WriteResult::Unchanged)
                | Ok(k90_common::sysfs::WriteResult::DryRun)
        );
        if ok {
            self.current_max_freq_hz = Some(hz);
            self.applied = hz != orig_hz;
        }
        ok
    }

    /// 主 tick：返回本轮 GPU 上限决策；不修改 governor、不写原生调频节点。
    pub fn tick(&mut self, fas: &FasOutput, budget: &ThermalBudget) -> GpuReport {
        let busy_pct = self.read_busy_pct();
        let mut report = GpuReport {
            active: self.method != Method::None,
            method: self.method.as_str().to_string(),
            available_khz: self.freqs_khz.clone(),
            max_khz: self.current_allowed_khz(),
            original_max_khz: self.orig_max_khz,
            thermal_cap_khz: budget.gpu_max_khz,
            sweet_applied: false,
            busy_pct,
            frame_tight: false,
            applied: self.applied,
        };
        if self.method == Method::None {
            return report;
        }

        let g = &self.cfg.gpu;
        let budget_us = 1_000_000.0 / fas.target_fps.max(1) as f32;
        let avg = fas.avg_frame_us;
        let frame_tight = fas.active
            && avg > 0.0
            && (avg >= budget_us * (1.0 - g.frame_tight_pct.clamp(0.0, 99.0) / 100.0)
                || fas.jank_ratio > 0.10);
        report.frame_tight = frame_tight;
        let surplus = fas.active
            && avg > 0.0
            && avg < budget_us * (1.0 - g.fas_surplus_pct.clamp(0.0, 99.0) / 100.0)
            && fas.jank_ratio <= g.fas_jank_max;
        if fas.active && fas.windows != self.last_fas_windows {
            self.last_fas_windows = fas.windows;
            if surplus {
                self.surplus_streak = self.surplus_streak.saturating_add(1);
            } else {
                self.surplus_streak = 0;
            }
        } else if !fas.active {
            self.surplus_streak = 0;
            self.last_fas_windows = fas.windows;
        }
        let confirmed = surplus && self.surplus_streak >= g.fas_confirm_windows.max(1);
        let busy_tight = busy_pct >= g.busy_high_pct && frame_tight;
        let base_cap = match budget.gpu_max_khz {
            Some(cap) => cap.min(self.orig_max_khz),
            None => self.orig_max_khz,
        };
        let sweet_ok = confirmed && !busy_tight && g.sweet_spot_khz > 0;
        let mut target_khz = if sweet_ok {
            base_cap.min(g.sweet_spot_khz)
        } else {
            base_cap
        };
        if target_khz == 0 {
            target_khz = self.orig_max_khz;
        }
        report.sweet_applied = sweet_ok && target_khz < base_cap;
        if let Some(thermal) = budget.gpu_max_khz {
            report.thermal_cap_khz = Some(thermal);
        }

        match self.method {
            Method::MaxPwrLevel => {
                if let (Some(orig), Some(level)) = (self.orig_level, self.target_level(target_khz)) {
                    let ok = self.apply_level(level, orig);
                    if ok {
                        report.max_khz = self.current_allowed_khz();
                        report.applied = self.applied;
                    } else {
                        report.active = false;
                    }
                }
            }
            Method::DevFreq => {
                if let (Some(orig), Some(hz)) =
                    (self.orig_max_freq_hz, self.target_freq_hz(target_khz))
                {
                    let ok = self.apply_freq_hz(hz, orig);
                    if ok {
                        report.max_khz = self.current_allowed_khz();
                        report.applied = self.applied;
                    } else {
                        report.active = false;
                    }
                }
            }
            Method::None => {}
        }
        report
    }

    fn current_allowed_khz(&self) -> u32 {
        match self.method {
            Method::MaxPwrLevel => self
                .current_level
                .and_then(|l| self.freqs_khz.get(l as usize))
                .copied()
                .unwrap_or(self.orig_max_khz),
            Method::DevFreq => self
                .current_max_freq_hz
                .map(|hz| (hz / 1000) as u32)
                .unwrap_or(self.orig_max_khz),
            Method::None => 0,
        }
    }

    /// 恢复启动时读到的原厂上限。仅在确实改写过且 restore_on_exit=true 时执行。
    pub fn restore(&mut self) {
        if !self.cfg.gpu.restore_on_exit {
            return;
        }
        if !self.applied {
            return;
        }
        match self.method {
            Method::MaxPwrLevel => {
                if let (Some(orig), Some(orig_freq)) = (self.orig_level, Some(self.orig_max_khz)) {
                    let _ = orig_freq;
                    let path = join(&self.cfg.gpu.kgsl_path, "max_pwrlevel");
                    let _ = self.sys.write_if_changed(&path, &orig.to_string());
                    self.current_level = Some(orig);
                }
            }
            Method::DevFreq => {
                if let Some(orig) = self.orig_max_freq_hz {
                    let path = join(&self.cfg.gpu.devfreq_path, "max_freq");
                    let _ = self.sys.write_if_changed(&path, &orig.to_string());
                    self.current_max_freq_hz = Some(orig);
                }
            }
            Method::None => {}
        }
        self.applied = false;
    }
}

impl Drop for GpuEngine {
    fn drop(&mut self) {
        if self.applied {
            self.restore();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use k90_common::config::OptConfig;
    use crate::fas::FasOutput;

    fn temp_root(name: &str) -> std::path::PathBuf {
        let dir = std::env::temp_dir().join(format!(
            "k90-gpu-{}-{}-{}",
            name,
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }

    fn write(root: &std::path::Path, rel: &str, value: &str) {
        let p = root.join(rel);
        std::fs::create_dir_all(p.parent().unwrap()).unwrap();
        std::fs::write(p, value).unwrap();
    }

    fn fas(avg_us: f32, windows: u64) -> FasOutput {
        FasOutput {
            active: true,
            target_fps: 60,
            scale: 0.8,
            avg_frame_us: avg_us,
            jank_ratio: 0.0,
            power_budget_w: 8.0,
            windows,
        }
    }

    fn cfg_pwrlevel() -> OptConfig {
        let mut cfg = OptConfig::default();
        cfg.gpu.cap_method = "max_pwrlevel".to_string();
        cfg.gpu.fas_confirm_windows = 1;
        cfg
    }

    #[test]
    fn sweet_spot_cap_and_busy_tight_release() {
        let root = temp_root("sweet");
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_available_frequencies",
              "1100000 920000 840000 780000 720000 660000 607000 550000 484000 422000 354000 274000 202000 160000\n");
        write(&root, "sys/class/kgsl/kgsl-3d0/max_pwrlevel", "0\n");
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "30 %\n");
        let cfg = cfg_pwrlevel();
        let sys = SysFs::new(&root, false);
        let mut gpu = GpuEngine::new(&cfg, sys);
        assert_eq!(gpu.method(), "max_pwrlevel");
        let budget = ThermalBudget::unthrottled(3_072_000, 4_089_600);
        let r = gpu.tick(&fas(8_000.0, 2), &budget);
        assert!(r.sweet_applied || r.applied);
        let level_path = root.join("sys/class/kgsl/kgsl-3d0/max_pwrlevel");
        assert_eq!(std::fs::read_to_string(&level_path).unwrap().trim(), "7");
        // 高 busy + 帧时间吃紧立即回到原厂上限
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "95 %\n");
        let r = gpu.tick(&fas(17_000.0, 3), &budget);
        assert!(r.frame_tight);
        assert_eq!(std::fs::read_to_string(&level_path).unwrap().trim(), "0");
        gpu.restore();
        assert_eq!(std::fs::read_to_string(&level_path).unwrap().trim(), "0");
        std::fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn thermal_cap_quantizes_to_available_opp() {
        let root = temp_root("thermal");
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_available_frequencies",
              "1100000 920000 840000 780000 720000 660000 607000 550000 484000 422000 354000 274000 202000 160000\n");
        write(&root, "sys/class/kgsl/kgsl-3d0/max_pwrlevel", "0\n");
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "20\n");
        let cfg = cfg_pwrlevel();
        let sys = SysFs::new(&root, false);
        let mut gpu = GpuEngine::new(&cfg, sys);
        let mut budget = ThermalBudget::unthrottled(3_072_000, 4_089_600);
        budget.gpu_max_khz = Some(600_000);
        let r = gpu.tick(&fas(0.0, 0), &budget);
        assert_eq!(r.max_khz, 550_000);
        assert_eq!(std::fs::read_to_string(root.join("sys/class/kgsl/kgsl-3d0/max_pwrlevel")).unwrap().trim(), "7");
        gpu.restore();
        std::fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn devfreq_fallback_caps_and_restores() {
        let root = temp_root("devfreq");
        write(&root, "sys/class/devfreq/3d00000.qcom,kgsl-3d0/available_frequencies",
              "160000000 202000000 274000000 354000000 422000000 484000000 550000000 607000000 660000000 720000000 780000000 840000000 920000000 1100000000\n");
        write(&root, "sys/class/devfreq/3d00000.qcom,kgsl-3d0/max_freq", "1100000000\n");
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "20\n");
        let mut cfg = OptConfig::default();
        cfg.gpu.cap_method = "auto".to_string();
        cfg.gpu.fas_confirm_windows = 1;
        let sys = SysFs::new(&root, false);
        let mut gpu = GpuEngine::new(&cfg, sys);
        assert_eq!(gpu.method(), "devfreq_max_freq");
        let budget = ThermalBudget::unthrottled(3_072_000, 4_089_600);
        let _ = gpu.tick(&fas(8_000.0, 1), &budget);
        let maxfreq = root.join("sys/class/devfreq/3d00000.qcom,kgsl-3d0/max_freq");
        assert_eq!(std::fs::read_to_string(&maxfreq).unwrap().trim(), "550000000");
        gpu.restore();
        assert_eq!(std::fs::read_to_string(&maxfreq).unwrap().trim(), "1100000000");
        std::fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn dry_run_does_not_write() {
        let root = temp_root("dry");
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_available_frequencies",
              "1100000 920000 840000 780000 720000 660000 607000 550000 484000 422000 354000 274000 202000 160000\n");
        write(&root, "sys/class/kgsl/kgsl-3d0/max_pwrlevel", "0\n");
        write(&root, "sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "20\n");
        let cfg = cfg_pwrlevel();
        let sys = SysFs::new(&root, true);
        let mut gpu = GpuEngine::new(&cfg, sys.clone());
        let _ = gpu.tick(&fas(8_000.0, 1), &ThermalBudget::unthrottled(3_072_000, 4_089_600));
        assert_eq!(std::fs::read_to_string(root.join("sys/class/kgsl/kgsl-3d0/max_pwrlevel")).unwrap().trim(), "0");
        assert!(!sys.actions().is_empty());
        assert!(sys.actions().iter().all(|a| a.dry_run));
        gpu.restore();
        std::fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn inactive_when_no_kgsl_nodes() {
        let root = temp_root("none");
        let mut cfg = OptConfig::default();
        cfg.gpu.cap_method = "auto".to_string();
        let gpu = GpuEngine::new(&cfg, SysFs::new(&root, false));
        assert_eq!(gpu.method(), "none");
        std::fs::remove_dir_all(&root).unwrap();
    }
}
