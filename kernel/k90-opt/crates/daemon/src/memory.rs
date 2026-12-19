//! 内存引擎：PSI 内存压力监听 + MGLRU 自适应调优 + 冻结联动 cgroup v2 memory.reclaim。

use k90_common::config::OptConfig;
use k90_common::state::SystemSnapshot;
use k90_common::sysfs::{SysFs, WriteResult};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PressureBand {
    Low,
    Mid,
    High,
}

pub struct MemoryEngine {
    cfg: OptConfig,
    sys: SysFs,
    band: PressureBand,
    last_reclaim_ms: Option<u64>,
    reclaim_count: u64,
}

impl MemoryEngine {
    pub fn new(cfg: &OptConfig, sys: SysFs) -> Self {
        Self {
            cfg: cfg.clone(),
            sys,
            band: PressureBand::Low,
            last_reclaim_ms: None,
            reclaim_count: 0,
        }
    }

    pub fn band(&self) -> PressureBand {
        self.band
    }

    pub fn reclaim_count(&self) -> u64 {
        self.reclaim_count
    }

    fn usable(result: &Result<WriteResult, std::io::Error>) -> bool {
        matches!(
            result,
            Ok(WriteResult::Written) | Ok(WriteResult::DryRun) | Ok(WriteResult::Unchanged)
        )
    }

    pub fn sample(&mut self, snap: &mut SystemSnapshot) {
        if let Ok(text) = self.sys.read_trimmed(&self.cfg.paths.psi_memory) {
            for line in text.lines() {
                let mut fields = line.split_whitespace();
                let kind = fields.next().unwrap_or("");
                let target = match kind {
                    "some" => Some(&mut snap.psi_mem_some_avg10),
                    "full" => Some(&mut snap.psi_mem_full_avg10),
                    _ => None,
                };
                if let Some(target) = target {
                    for tok in fields {
                        if let Some(raw) = tok.strip_prefix("avg10=") {
                            if let Ok(v) = raw.parse::<f32>() {
                                *target = v;
                            }
                        }
                    }
                }
            }
        }
        if let Ok(text) = self.sys.read_trimmed(&self.cfg.paths.meminfo) {
            for line in text.lines() {
                if let Some(rest) = line.strip_prefix("MemAvailable:") {
                    if let Some(kb) = rest.split_whitespace().next().and_then(|v| v.parse::<u64>().ok()) {
                        snap.mem_available_kb = kb;
                    }
                }
            }
        }
    }

    fn update_band(&mut self, psi: f32) {
        let cfg = &self.cfg.memory;
        self.band = match self.band {
            PressureBand::High => {
                if psi < cfg.psi_release_avg10 {
                    if psi <= cfg.psi_low_avg10 {
                        PressureBand::Low
                    } else {
                        PressureBand::Mid
                    }
                } else {
                    PressureBand::High
                }
            }
            PressureBand::Low => {
                if psi >= cfg.psi_some_avg10_trigger {
                    PressureBand::High
                } else if psi > cfg.psi_low_avg10 {
                    PressureBand::Mid
                } else {
                    PressureBand::Low
                }
            }
            PressureBand::Mid => {
                if psi >= cfg.psi_some_avg10_trigger {
                    PressureBand::High
                } else if psi <= cfg.psi_low_avg10 {
                    PressureBand::Low
                } else {
                    PressureBand::Mid
                }
            }
        };
    }

    /// 冻结后温和压入冷内存（memory.reclaim 单位字节）。
    pub fn on_frozen(&mut self, frozen_paths: &[String]) -> usize {
        if !self.cfg.memory.enabled {
            return 0;
        }
        let bytes = self.cfg.memory.reclaim_on_freeze_mb as u64 * 1024 * 1024;
        let mut count = 0;
        for cg in frozen_paths {
            let path = format!("{}/memory.reclaim", cg.trim_end_matches('/'));
            if !self.sys.exists(&path) {
                continue;
            }
            let result = self.sys.write(&path, &bytes.to_string());
            if Self::usable(&result) {
                count += 1;
            }
        }
        count
    }

    pub fn tick(&mut self, now_ms: u64, snap: &SystemSnapshot, frozen_paths: &[String]) {
        if !self.cfg.memory.enabled {
            return;
        }
        self.update_band(snap.psi_mem_some_avg10);

        let m = &self.cfg.memory;
        let (ttl_ms, ttl_path) = (
            match self.band {
                PressureBand::Low => m.mglru_min_ttl_low_ms,
                PressureBand::Mid => m.mglru_min_ttl_mid_ms,
                PressureBand::High => m.mglru_min_ttl_high_ms,
            },
            format!("{}/min_ttl_ms", self.cfg.paths.lru_gen_root.trim_end_matches('/')),
        );
        let enabled_path = format!("{}/enabled", self.cfg.paths.lru_gen_root.trim_end_matches('/'));
        if self.sys.exists(&ttl_path) && self.sys.exists(&enabled_path) {
            let _ = self.sys.write_if_changed(&ttl_path, &ttl_ms.to_string());
        }

        if self.band == PressureBand::High {
            let cooldown_ms = m.psi_cooldown_sec.saturating_mul(1000);
            let due = match self.last_reclaim_ms {
                Some(last) => now_ms.saturating_sub(last) >= cooldown_ms,
                None => true,
            };
            if due {
                let bytes = m.reclaim_per_trigger_mb as u64 * 1024 * 1024;
                let mut targets: Vec<String> = frozen_paths.to_vec();
                let bg = format!("{}/background", self.cfg.paths.cgroup_root);
                if self.sys.exists(&format!("{}/memory.reclaim", bg)) {
                    targets.push(bg);
                }
                let mut reclaimed = 0u64;
                for cg in targets.iter().take(8) {
                    let path = format!("{}/memory.reclaim", cg.trim_end_matches('/'));
                    if !self.sys.exists(&path) {
                        continue;
                    }
                    let result = self.sys.write(&path, &bytes.to_string());
                    if Self::usable(&result) {
                        reclaimed += 1;
                    }
                }
                if reclaimed > 0 {
                    self.last_reclaim_ms = Some(now_ms);
                    self.reclaim_count = self.reclaim_count.saturating_add(reclaimed);
                }
            }
        }
    }
}
