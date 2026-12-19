//! 游戏帧率感知稳帧引擎 (Frame-Aware Scheduling, V2 闭环控制器框架)。
//!
//! 控制器输入为帧时间样本（us），输出 0..1 的功率/频率缩放系数 scale：
//! - 帧时间高于目标预算或抖动明显 -> 连续确认后快速升档（scale 增大，放宽频率上限）
//! - 帧时间显著低于预算 -> 降档省电；fast_down_always 时单窗口即可降档
//! - 帧时间在滞回区间内 -> 保持当前档位，避免来回抖动
//!
//! 真实帧时间采样源（eBPF / SurfaceFlinger / ADPF）在 6.18 进桌面后接入；
//! 离线阶段通过 submit_frame_time_us() 或 FileFrameSampler 注入。

use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::path::PathBuf;

use k90_common::config::{FasConfig, OptConfig};
use k90_common::state::{SceneMode, SystemSnapshot};

use crate::thermal::ThermalBudget;

const VARIANCE_TRIGGER: f32 = 0.25;
const JANK_FRAME_FACTOR: f32 = 1.5;
const MAX_SAMPLES: usize = 1024;

#[derive(Debug, Clone)]
pub struct FasOutput {
    pub active: bool,
    pub target_fps: u32,
    pub scale: f32,
    pub avg_frame_us: f32,
    pub jank_ratio: f32,
    pub power_budget_w: f32,
    pub windows: u64,
}

impl Default for FasOutput {
    fn default() -> Self {
        Self {
            active: false,
            target_fps: 60,
            scale: 1.0,
            avg_frame_us: 0.0,
            jank_ratio: 0.0,
            power_budget_w: 0.0,
            windows: 0,
        }
    }
}

pub struct FasEngine {
    cfg: FasConfig,
    target_fps: u32,
    scale: f32,
    active: bool,
    samples: Vec<u32>,
    last_window_ms: Option<u64>,
    up_streak: u32,
    down_streak: u32,
    out: FasOutput,
}

impl FasEngine {
    pub fn new(cfg: &OptConfig) -> Self {
        let fas = cfg.fas.clone();
        let target_fps = fas.target_fps_default.max(1);
        let scale = fas.initial_scale.clamp(fas.min_scale, fas.max_scale);
        Self {
            out: FasOutput {
                active: false,
                target_fps,
                scale,
                avg_frame_us: 0.0,
                jank_ratio: 0.0,
                power_budget_w: fas.max_power_w,
                windows: 0,
            },
            cfg: fas,
            target_fps,
            scale,
            active: false,
            samples: Vec::new(),
            last_window_ms: None,
            up_streak: 0,
            down_streak: 0,
        }
    }

    pub fn target_fps(&self) -> u32 {
        self.target_fps
    }

    pub fn set_target_fps(&mut self, fps: u32) {
        if (24..=240).contains(&fps) {
            self.target_fps = fps;
        }
    }

    pub fn scale(&self) -> f32 {
        self.scale
    }

    pub fn push_sample(&mut self, frame_time_us: u32) {
        if frame_time_us == 0 || frame_time_us > 1_000_000 {
            return;
        }
        if self.samples.len() >= MAX_SAMPLES {
            self.samples.remove(0);
        }
        self.samples.push(frame_time_us);
    }

    pub fn pending_samples(&self) -> usize {
        self.samples.len()
    }

    pub fn output(&self) -> &FasOutput {
        &self.out
    }

    fn power_budget_w(&self) -> f32 {
        self.cfg.min_power_w + self.scale * (self.cfg.max_power_w - self.cfg.min_power_w)
    }

    pub fn tick(&mut self, now_ms: u64, snap: &SystemSnapshot, _budget: &ThermalBudget) -> FasOutput {
        let gaming = self.cfg.enabled && snap.scene == SceneMode::Gaming;
        if !gaming {
            if self.active {
                self.active = false;
                self.samples.clear();
                self.last_window_ms = None;
                self.up_streak = 0;
                self.down_streak = 0;
                self.scale = self.cfg.initial_scale.clamp(self.cfg.min_scale, self.cfg.max_scale);
            }
            self.out = FasOutput {
                active: false,
                target_fps: self.target_fps,
                scale: 1.0,
                avg_frame_us: 0.0,
                jank_ratio: 0.0,
                power_budget_w: self.cfg.max_power_w,
                windows: self.out.windows,
            };
            return self.out.clone();
        }

        if !self.active {
            self.active = true;
            self.scale = self.cfg.initial_scale.clamp(self.cfg.min_scale, self.cfg.max_scale);
            self.samples.clear();
            self.last_window_ms = Some(now_ms);
            self.up_streak = 0;
            self.down_streak = 0;
            self.out.windows = 0;
        }
        self.out.active = true;
        self.out.target_fps = self.target_fps;
        self.out.scale = self.scale;
        self.out.power_budget_w = self.power_budget_w();

        let interval = self.cfg.control_interval_ms.max(20);
        let due = match self.last_window_ms {
            Some(last) => now_ms >= last && now_ms - last >= interval,
            None => true,
        };
        if !due {
            return self.out.clone();
        }
        let dt_ms = self
            .last_window_ms
            .map(|last| now_ms.saturating_sub(last))
            .unwrap_or(interval);
        self.last_window_ms = Some(now_ms);

        let mut avg_frame_us = 0.0f32;
        let mut jank_ratio = 0.0f32;
        if self.samples.is_empty() {
            let dt_s = dt_ms as f32 / 1000.0;
            self.scale = (self.scale - self.cfg.idle_decay_per_sec * dt_s).max(self.cfg.min_scale);
            self.up_streak = 0;
            self.down_streak = 0;
        } else {
            let n = self.samples.len() as f32;
            let sum: f32 = self.samples.iter().map(|v| *v as f32).sum();
            avg_frame_us = sum / n;
            let budget_us = 1_000_000.0 / self.target_fps as f32;
            let jank_count = self
                .samples
                .iter()
                .filter(|v| **v as f32 > budget_us * JANK_FRAME_FACTOR)
                .count();
            jank_ratio = jank_count as f32 / n;
            let variance = self
                .samples
                .iter()
                .map(|v| {
                    let d = *v as f32 - avg_frame_us;
                    d * d
                })
                .sum::<f32>()
                / n;
            let cv = variance.sqrt() / avg_frame_us.max(1.0);
            let error_pct = (avg_frame_us - budget_us) / budget_us * 100.0;
            let boost = error_pct > self.cfg.up_threshold_pct
                || (self.cfg.variance_adjust
                    && (jank_ratio > self.cfg.jank_ratio_trigger || cv > VARIANCE_TRIGGER));
            if boost {
                self.up_streak = self.up_streak.saturating_add(1);
                self.down_streak = 0;
                if self.up_streak >= self.cfg.up_confirm.max(1) {
                    self.scale = (self.scale + self.cfg.step_up).min(self.cfg.max_scale);
                    self.up_streak = 0;
                }
            } else if error_pct < -self.cfg.down_threshold_pct {
                self.down_streak = self.down_streak.saturating_add(1);
                self.up_streak = 0;
                let confirm = if self.cfg.fast_down_always {
                    1
                } else {
                    self.cfg.down_confirm.max(1)
                };
                if self.down_streak >= confirm {
                    self.scale = (self.scale - self.cfg.step_down).max(self.cfg.min_scale);
                    self.down_streak = 0;
                }
            } else {
                self.up_streak = 0;
                self.down_streak = 0;
            }
            self.samples.clear();
        }
        self.out.windows = self.out.windows.saturating_add(1);
        self.out.target_fps = self.target_fps;
        self.out.scale = self.scale;
        self.out.avg_frame_us = avg_frame_us;
        self.out.jank_ratio = jank_ratio;
        self.out.power_budget_w = self.power_budget_w();
        self.out.clone()
    }
}

/// 从追加写的 CSV 文件读取帧时间样本：每行 "<timestamp_ms>,<frame_time_us>"。
pub struct FileFrameSampler {
    path: PathBuf,
    offset: u64,
}

impl FileFrameSampler {
    pub fn new(path: PathBuf) -> Self {
        Self { path, offset: 0 }
    }

    pub fn poll(&mut self, engine: &mut FasEngine) -> usize {
        let mut file = match File::open(&self.path) {
            Ok(f) => f,
            Err(_) => return 0,
        };
        let len = file.metadata().map(|m| m.len()).unwrap_or(0);
        if len < self.offset {
            self.offset = 0;
        }
        if len == self.offset {
            return 0;
        }
        if file.seek(SeekFrom::Start(self.offset)).is_err() {
            return 0;
        }
        let mut data = Vec::new();
        if file.read_to_end(&mut data).is_err() {
            return 0;
        }
        let text = String::from_utf8_lossy(&data);
        let mut consumed = 0usize;
        let mut fed = 0usize;
        for line in text.split_inclusive('\n') {
            if !line.ends_with('\n') {
                break;
            }
            consumed += line.len();
            let line = line.trim();
            if line.is_empty() || line.starts_with('#') {
                continue;
            }
            let frame = line.rsplit(',').next().unwrap_or(line).trim();
            if let Ok(us) = frame.parse::<u32>() {
                engine.push_sample(us);
                fed += 1;
            }
        }
        self.offset += consumed as u64;
        fed
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use k90_common::state::SystemSnapshot;

    fn gaming_snap() -> SystemSnapshot {
        let mut snap = SystemSnapshot::default();
        snap.scene = SceneMode::Gaming;
        snap
    }

    #[test]
    fn raises_scale_on_jank_and_lowers_when_comfortable() {
        let cfg = OptConfig::default();
        let budget = ThermalBudget::unthrottled(3_072_000, 4_089_600);
        let mut fas = FasEngine::new(&cfg);
        let snap = gaming_snap();
        let initial = cfg.fas.initial_scale;

        let out = fas.tick(0, &snap, &budget);
        assert!(out.active);
        assert!((out.scale - initial).abs() < 1e-6);

        // 注入超过 60fps 预算的帧时间（25ms vs 16.67ms）
        for ms in (100..=400).step_by(100) {
            for _ in 0..10 {
                fas.push_sample(25_000);
            }
            let out = fas.tick(ms, &snap, &budget);
            if ms >= 200 {
                assert!(out.scale > initial, "scale should rise at ms={}", ms);
            }
        }
        let raised = fas.scale();

        // 注入非常宽裕的帧时间，fast_down_always=true 时单窗口降档
        for _ in 0..10 {
            fas.push_sample(8_000);
        }
        let out = fas.tick(500, &snap, &budget);
        assert!(out.scale < raised, "scale should drop: {} -> {}", raised, out.scale);
        assert!(out.power_budget_w >= cfg.fas.min_power_w && out.power_budget_w <= cfg.fas.max_power_w);
    }

    #[test]
    fn holds_hysteresis_band_and_resets_outside_gaming() {
        let cfg = OptConfig::default();
        let budget = ThermalBudget::unthrottled(3_072_000, 4_089_600);
        let mut fas = FasEngine::new(&cfg);
        let snap = gaming_snap();
        fas.tick(0, &snap, &budget);
        let scale0 = fas.scale();
        // 帧时间接近预算（误差在 up/down 阈值之间）不应改变 scale
        for ms in (100..=600).step_by(100) {
            for _ in 0..10 {
                fas.push_sample(16_000);
            }
            fas.tick(ms, &snap, &budget);
        }
        assert!((fas.scale() - scale0).abs() < 1e-6);

        let mut idle = SystemSnapshot::default();
        idle.scene = SceneMode::Interactive;
        let out = fas.tick(700, &idle, &budget);
        assert!(!out.active);
        assert_eq!(out.scale, 1.0);
        assert_eq!(fas.pending_samples(), 0);
    }

    #[test]
    fn file_sampler_reads_appended_frames() {
        let path = std::env::temp_dir().join(format!(
            "k90-fas-{}-{}.csv",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        std::fs::write(&path, "0,25000\n1,26000\n2,24000\n").unwrap();
        let mut sampler = FileFrameSampler::new(path.clone());
        let mut fas = FasEngine::new(&OptConfig::default());
        assert_eq!(sampler.poll(&mut fas), 3);
        assert_eq!(fas.pending_samples(), 3);
        // 不完整行不会消费 offset
        let mut file = std::fs::OpenOptions::new().append(true).open(&path).unwrap();
        use std::io::Write;
        write!(file, "3,22").unwrap();
        assert_eq!(sampler.poll(&mut fas), 0);
        std::fs::remove_file(path).unwrap();
    }
}
