//! 调度引擎：SM8750 2+6 集群频率上限、uclamp 前台/触控/游戏分流与跨集群迁移约束。

use k90_common::config::OptConfig;
use k90_common::state::{SceneMode, SystemSnapshot};
use k90_common::sysfs::SysFs;
use k90_common::topology::Topology;

use crate::fas::FasOutput;
use crate::thermal::ThermalBudget;

#[derive(Debug, Clone)]
pub struct SchedReport {
    pub scene: SceneMode,
    pub perf_max_khz: u32,
    pub prime_max_khz: u32,
    pub top_uclamp_min: u32,
    pub background_uclamp_max: u32,
    pub touch_boosted: bool,
}

pub struct SchedEngine {
    cfg: OptConfig,
    sys: SysFs,
    topo: Topology,
    report: SchedReport,
}

impl SchedEngine {
    pub fn new(cfg: &OptConfig, sys: SysFs, topo: Topology) -> Self {
        Self {
            cfg: cfg.clone(),
            sys,
            topo,
            report: SchedReport {
                scene: SceneMode::DailyIdle,
                perf_max_khz: 0,
                prime_max_khz: 0,
                top_uclamp_min: 0,
                background_uclamp_max: 0,
                touch_boosted: false,
            },
        }
    }

    pub fn report(&self) -> &SchedReport {
        &self.report
    }

    fn touch_boosted(&self, now_ms: u64, scene: SceneMode, touch_last_ms: u64) -> bool {
        let enabled = match scene {
            SceneMode::Gaming => self.cfg.uclamp.game_touch_boost,
            SceneMode::DailyIdle | SceneMode::Interactive => self.cfg.uclamp.daily_touch_boost,
            SceneMode::ScreenOff => false,
        };
        let active = touch_last_ms > 0
            && now_ms >= touch_last_ms
            && now_ms - touch_last_ms < self.cfg.uclamp.touch_boost_ms;
        enabled && active
    }

    pub fn apply(
        &mut self,
        now_ms: u64,
        snap: &SystemSnapshot,
        budget: &ThermalBudget,
        fas: &FasOutput,
        touch_last_ms: u64,
    ) -> SchedReport {
        let (scene_perf, scene_prime) = self.cfg.profile_for_scene(snap.scene);
        let (mut base_perf, mut base_prime) = (scene_perf, scene_prime);
        if snap.scene == SceneMode::Gaming && fas.active {
            let scale = fas.scale.clamp(0.0, 1.0);
            let perf_floor = self.cfg.freq_profiles.perf_min_real;
            let prime_floor = self.cfg.freq_profiles.prime_min_real;
            base_perf = perf_floor + ((scene_perf.saturating_sub(perf_floor)) as f32 * scale) as u32;
            base_prime = prime_floor + ((scene_prime.saturating_sub(prime_floor)) as f32 * scale) as u32;
        }

        // 与热预算取较小值，FAS/温控/场景配置任一方都能收紧上限
        let target_perf = base_perf.min(budget.perf_max_khz);
        let target_prime = base_prime.min(budget.prime_max_khz);
        let perf_final = self
            .topo
            .perf
            .clamp_freq(target_perf, self.cfg.freq_profiles.perf_min_real);
        let prime_final = self
            .topo
            .prime
            .clamp_freq(target_prime, self.cfg.freq_profiles.prime_min_real);

        let perf_path = format!(
            "{}/cpufreq/{}/scaling_max_freq",
            self.cfg.paths.cpu_root, self.topo.perf.policy
        );
        let prime_path = format!(
            "{}/cpufreq/{}/scaling_max_freq",
            self.cfg.paths.cpu_root, self.topo.prime.policy
        );
        let _ = self.sys.write_if_changed(&perf_path, &perf_final.to_string());
        let _ = self.sys.write_if_changed(&prime_path, &prime_final.to_string());

        // uclamp 前台/触控/游戏分流
        let boosted = self.touch_boosted(now_ms, snap.scene, touch_last_ms);
        let mut top_min = match snap.scene {
            SceneMode::ScreenOff | SceneMode::DailyIdle => 0,
            SceneMode::Interactive => self.cfg.uclamp.idle_top_min,
            SceneMode::Gaming => self.cfg.uclamp.game_top_min,
        };
        if boosted {
            top_min = top_min.max(self.cfg.uclamp.touch_boost_min);
        }
        let top_min = top_min.min(1024);
        let background_max = self.cfg.uclamp.background_max.min(1024);
        let top_path = format!("{}/top-app/cpu.uclamp.min", self.cfg.paths.cgroup_root);
        let bg_path = format!("{}/background/cpu.uclamp.max", self.cfg.paths.cgroup_root);
        let _ = self.sys.write_if_changed(&top_path, &uclamp_percent(top_min));
        let _ = self.sys.write_if_changed(&bg_path, &uclamp_percent(background_max));

        // 防跨集群迁移：后台进程限制在 Perf 核子集，top-app 允许全部核心
        let bg_cpus = format!("{}/background/cpus", self.cfg.paths.cpuset_root);
        let fg_cpus = format!("{}/top-app/cpus", self.cfg.paths.cpuset_root);
        let _ = self.sys.write_if_changed(&bg_cpus, &self.cfg.topology.bg_cpuset);
        let _ = self.sys.write_if_changed(&fg_cpus, &self.cfg.topology.fg_cpuset);

        self.report = SchedReport {
            scene: snap.scene,
            perf_max_khz: perf_final,
            prime_max_khz: prime_final,
            top_uclamp_min: top_min,
            background_uclamp_max: background_max,
            touch_boosted: boosted,
        };
        self.report.clone()
    }
}

/// cgroup v2 cpu.uclamp.* 使用 0..100 百分比，内核内部映射到 0..1024。
fn uclamp_percent(value_1024: u32) -> String {
    let pct = (value_1024.min(1024) as f32) * 100.0 / 1024.0;
    format!("{:.2}", pct)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn uclamp_percent_format() {
        assert_eq!(uclamp_percent(0), "0.00");
        assert_eq!(uclamp_percent(256), "25.00");
        assert_eq!(uclamp_percent(128), "12.50");
        assert_eq!(uclamp_percent(1024), "100.00");
        assert_eq!(uclamp_percent(4096), "100.00");
    }
}
