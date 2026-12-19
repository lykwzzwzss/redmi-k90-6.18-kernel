//! 离线端到端集成测试：基于 mock sysfs/cgroup 目录驱动完整 Daemon 控制回路。
//!
//! 覆盖：场景切换与 uclamp/cpuset、FAS 闭环、墓碑冻结/宽限/前后台/屏幕/异常退出、
//! PID 温控收敛与充电联动、PSI + MGLRU 自适应与冻结联动回收、dry-run 与 CLI 入口。

use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

use k90_common::config::OptConfig;
use k90_common::state::SceneMode;
use k90_common::sysfs::SysFs;
use k90_optd::ebpf::BinderEvent;
use k90_optd::freezer::FreezerEngine;
use k90_optd::memory::PressureBand;
use k90_optd::runtime::Daemon;

const PERF_FREQS: &str = "556800 768000 1017600 1190400 1497600 1785600 1996800 2054400 2323200 2515200 2745600 2918400 3072000 3321600";
const PRIME_FREQS: &str = "1017600 1190400 1555200 1785600 2054400 2323200 2438400 2611200 2918400 3187200 3283200 3513600 3801600 4089600 4320000";

struct MockEnv {
    root: PathBuf,
    cfg: OptConfig,
    games: Vec<String>,
}

impl MockEnv {
    fn new(name: &str) -> Self {
        let root = std::env::temp_dir().join(format!(
            "k90-e2e-{}-{}-{}",
            name,
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let env = Self {
            root,
            cfg: base_cfg(),
            games: vec!["com.example.game".to_string()],
        };
        env.install_fixture();
        env
    }

    fn write(&self, rel: &str, content: &str) {
        let path = self.root.join(rel);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, content).unwrap();
    }

    fn read(&self, rel: &str) -> String {
        fs::read_to_string(self.root.join(rel)).unwrap_or_default()
    }

    fn rel_cgroup(&self, uid: u32, pid: u32) -> String {
        format!("sys/fs/cgroup/uid_{}/pid_{}", uid, pid)
    }

    fn install_fixture(&self) {
        self.write("sys/devices/system/cpu/possible", "0-7\n");
        for cpu in 0..8u32 {
            let cap = if cpu >= 6 { 1024 } else { 800 };
            self.write(&format!("sys/devices/system/cpu/cpu{}/cpu_capacity", cpu), &format!("{}\n", cap));
        }
        for (policy, related, freqs, initial) in [
            ("policy0", "0 1 2 3 4 5", PERF_FREQS, "556800"),
            ("policy6", "6 7", PRIME_FREQS, "1017600"),
        ] {
            let base = format!("sys/devices/system/cpu/cpufreq/{}", policy);
            self.write(&format!("{}/related_cpus", base), &format!("{}\n", related));
            self.write(&format!("{}/scaling_available_frequencies", base), &format!("{}\n", freqs));
            self.write(&format!("{}/scaling_max_freq", base), &format!("{}\n", initial));
        }

        self.write("sys/fs/cgroup/top-app/cpu.uclamp.min", "0.00");
        self.write("sys/fs/cgroup/top-app/uid_10300/pid_300/cgroup.procs", "300\n");
        self.write("sys/fs/cgroup/background/cpu.uclamp.max", "100.00");
        self.write("sys/fs/cgroup/background/memory.reclaim", "");
        for (uid, pid) in [(10201u32, 201u32), (10202, 202), (10203, 203), (1000, 1000)] {
            let base = self.rel_cgroup(uid, pid);
            self.write(&format!("{}/cgroup.procs", base), &format!("{}\n", pid));
            self.write(&format!("{}/cgroup.freeze", base), "0\n");
            self.write(&format!("{}/memory.reclaim", base), "");
        }
        self.write(
            "data/system/packages.list",
            "com.example.game 10300 0 /data/user/0/com.example.game default\n\
             com.example.app1 10201 0 /data/user/0/com.example.app1 default\n\
             com.example.app2 10202 0 /data/user/0/com.example.app2 default\n\
             com.whitelisted.app 10203 0 /data/user/0/com.whitelisted.app default\n\
             com.android.systemui 1000 1000 /data/system default\n",
        );

        self.write("sys/class/leds/lcd-backlight/brightness", "120\n");
        self.write("sys/class/power_supply/battery/temp", "350\n");
        self.write("sys/class/power_supply/battery/status", "Discharging\n");
        self.write("sys/class/power_supply/battery/constant_charge_current_max", "3000000\n");
        self.write("sys/class/thermal/thermal_zone0/type", "cpu-0-0-0\n");
        self.write("sys/class/thermal/thermal_zone0/temp", "60000\n");
        self.write("sys/class/thermal/thermal_zone1/type", "battery\n");
        self.write("sys/class/thermal/thermal_zone1/temp", "35000\n");
        self.write("sys/class/thermal/thermal_zone2/type", "skin-therm\n");
        self.write("sys/class/thermal/thermal_zone2/temp", "38000\n");

        self.write("sys/kernel/mm/lru_gen/enabled", "0x0007\n");
        self.write("sys/kernel/mm/lru_gen/min_ttl_ms", "999\n");
        self.set_psi(1.0);
        self.write("proc/meminfo", "MemTotal: 8000000 kB\nMemAvailable: 4000000 kB\n");
        self.write("dev/cpuset/background/cpus", "0-5\n");
        self.write("dev/cpuset/top-app/cpus", "0-7\n");
    }

    fn set_psi(&self, some_avg10: f32) {
        self.write(
            "proc/pressure/memory",
            &format!(
                "some avg10={:.2} avg60={:.2} avg300=0.10 total=12345\nfull avg10={:.2} avg60=0.20 avg300=0.10 total=5000\n",
                some_avg10, some_avg10, some_avg10
            ),
        );
    }

    fn set_screen(&self, on: bool) {
        self.write("sys/class/leds/lcd-backlight/brightness", if on { "120\n" } else { "0\n" });
    }

    fn set_soc_temp(&self, temp_mc: i32) {
        self.write("sys/class/thermal/thermal_zone0/temp", &format!("{}\n", temp_mc));
    }

    fn set_battery_charging(&self, charging: bool) {
        self.write(
            "sys/class/power_supply/battery/status",
            if charging { "Charging\n" } else { "Discharging\n" },
        );
    }

    fn set_cgroup_freeze(&self, uid: u32, pid: u32, value: &str) {
        self.write(&format!("{}/cgroup.freeze", self.rel_cgroup(uid, pid)), &format!("{}\n", value));
    }

    fn set_foreground_uid(&self, uid: Option<u32>) {
        let top_app = self.root.join("sys/fs/cgroup/top-app");
        if let Ok(entries) = fs::read_dir(&top_app) {
            for entry in entries.flatten() {
                let name = entry.file_name().to_string_lossy().to_string();
                if name.starts_with("uid_") {
                    let _ = fs::remove_dir_all(entry.path());
                }
            }
        }
        if let Some(uid) = uid {
            let dir = top_app.join(format!("uid_{}/pid_1", uid));
            fs::create_dir_all(&dir).unwrap();
            fs::write(dir.join("cgroup.procs"), "1\n").unwrap();
        }
    }

    fn daemon(&self, dry_run: bool) -> Daemon {
        Daemon::new(self.cfg.clone(), SysFs::new(&self.root, dry_run), self.games.clone())
    }
}

impl Drop for MockEnv {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.root);
    }
}

fn base_cfg() -> OptConfig {
    let mut cfg = OptConfig::default();
    cfg.fas.initial_scale = 0.80;
    cfg.uclamp.daily_touch_boost = true;
    cfg.freezer.freeze_delay_sec = 5;
    cfg.freezer.screen_off_grace_sec = 2;
    cfg.freezer.aggressive_grace_sec = 1;
    cfg.freezer.whitelist.push("com.whitelisted.app".to_string());
    cfg.memory.psi_cooldown_sec = 5;
    cfg
}

#[test]
fn scene_switching_uclamp_and_fas_closed_loop() {
    let env = MockEnv::new("scene");
    let mut daemon = env.daemon(false);

    let r0 = daemon.tick(0, 0);
    assert_eq!(r0.scene, SceneMode::Gaming);
    assert!(r0.fas.active);
    assert!(r0.perf_max_khz >= 556_800 && r0.perf_max_khz <= 3_072_000);
    assert_eq!(r0.sched.top_uclamp_min, 256);
    assert_eq!(env.read("sys/fs/cgroup/top-app/cpu.uclamp.min"), "25.00");
    assert_eq!(env.read("sys/fs/cgroup/background/cpu.uclamp.max"), "12.50");
    assert_eq!(env.read("dev/cpuset/background/cpus").trim(), "0-3");
    assert_eq!(env.read("dev/cpuset/top-app/cpus").trim(), "0-7");

    // FAS：连续 2 个控制窗口高帧时间 -> 升档
    let initial_scale = r0.fas.scale;
    for _ in 0..20 {
        daemon.fas.push_sample(25_000);
    }
    daemon.tick(100, 0);
    for _ in 0..20 {
        daemon.fas.push_sample(25_000);
    }
    let r_jank = daemon.tick(200, 0);
    assert!(r_jank.fas.scale > initial_scale, "scale {} vs {}", r_jank.fas.scale, initial_scale);

    // 切到普通前台应用 -> Interactive，FAS 退出，频率上限回落到均衡档
    env.set_foreground_uid(Some(10201));
    let r_int = daemon.tick(300, 0);
    assert_eq!(r_int.scene, SceneMode::Interactive);
    assert!(!r_int.fas.active);
    assert!(r_int.perf_max_khz <= 2_745_600);
    assert_eq!(env.read("sys/fs/cgroup/top-app/cpu.uclamp.min"), "0.00");

    // 触控 boost 窗口内抬升 uclamp.min，窗口外恢复
    let r_touch = daemon.tick(1_000, 950);
    assert!(r_touch.sched.touch_boosted);
    assert_eq!(env.read("sys/fs/cgroup/top-app/cpu.uclamp.min"), "25.00");
    let r_after = daemon.tick(1_200, 950);
    assert!(!r_after.sched.touch_boosted);
    assert_eq!(env.read("sys/fs/cgroup/top-app/cpu.uclamp.min"), "0.00");

    // 息屏 -> ScreenOff，使用 powersave 频率上限，top-app uclamp 清零
    env.set_screen(false);
    let r_off = daemon.tick(1_300, 950);
    assert_eq!(r_off.scene, SceneMode::ScreenOff);
    assert_eq!(r_off.perf_max_khz, 1_996_800);
    assert_eq!(r_off.prime_max_khz, 2_438_400);
    assert_eq!(env.read("sys/fs/cgroup/top-app/cpu.uclamp.min"), "0.00");
}

#[test]
fn freezer_grace_whitelist_foreground_screen_and_crash_thaw() {
    let env = MockEnv::new("freezer");
    let mut daemon = env.daemon(false);

    // 亮屏 + 前台游戏：后台 app1/app2 进入 5s 宽限期
    daemon.tick(0, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    daemon.tick(4_999, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    let r = daemon.tick(5_000, 0);
    assert_eq!(r.frozen.len(), 2, "expected app1+app2 frozen, got {:?}", r.frozen);
    for uid in [10201u32, 10202] {
        assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(uid, 200 + uid - 10200))).trim(), "1");
    }
    // 白名单与系统应用永不冻结
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10203, 203))).trim(), "0");
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(1000, 1000))).trim(), "0");
    // 冻结联动回收
    assert_eq!(
        env.read(&format!("{}/memory.reclaim", env.rel_cgroup(10201, 201))),
        "33554432"
    );

    // 切到 app1 为前台：立即解冻 app1，app2 保持冻结
    env.set_foreground_uid(Some(10201));
    daemon.tick(5_100, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "1");

    // 息屏：app1 在 2s 息屏宽限后冻结
    env.set_screen(false);
    daemon.tick(5_200, 0);
    daemon.tick(7_199, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    daemon.tick(7_200, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "1");

    // 亮屏：所有冻结 cgroup 立即解冻
    env.set_screen(true);
    let r_on = daemon.tick(7_300, 0);
    assert!(r_on.frozen.is_empty());
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "0");

    // 亮屏但前台未知：保守地不冻结任何应用
    env.set_foreground_uid(None);
    daemon.tick(8_000, 0);
    daemon.tick(20_000, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "0");

    // 回到前台 app1，app2 需重新等待完整宽限期后冻结
    env.set_foreground_uid(Some(10201));
    daemon.tick(20_000, 0);
    daemon.tick(25_000, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "1");

    // 异常退出兜底：解冻所有应用 cgroup
    let thawed = daemon.emergency_thaw();
    assert!(thawed >= 1);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "0");

    // 启动恢复：上一次异常遗留的冻结状态会被清理
    env.set_cgroup_freeze(10202, 202, "1");
    let mut engine = FreezerEngine::new(&daemon.cfg, daemon.sys().clone());
    let recovered = engine.recover_on_start();
    assert!(recovered >= 1);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "0");
}

#[test]
fn thermal_pid_converges_and_recovers() {
    let env = MockEnv::new("thermal");
    env.set_foreground_uid(Some(10201));
    let mut daemon = env.daemon(false);

    // 简化热模型：dT/dt = heat - cool * throttle
    let heat = 1.2f32;
    let cool = 10.0f32;
    let mut temp_mc = 60_000f32;
    env.set_soc_temp(temp_mc.round() as i32);
    let mut now = 0u64;
    let mut max_temp = temp_mc;
    let mut min_perf_cap = u32::MAX;
    for _ in 0..120 {
        now += 500;
        let r = daemon.tick(now, 0);
        temp_mc = (temp_mc + (heat - cool * r.throttle) * 0.5 * 1000.0).clamp(30_000.0, 120_000.0);
        env.set_soc_temp(temp_mc.round() as i32);
        max_temp = max_temp.max(temp_mc);
        min_perf_cap = min_perf_cap.min(r.perf_max_khz);
    }
    assert!(max_temp < 80_000.0, "PID failed to hold temperature, max={}", max_temp);
    assert!(temp_mc <= 76_000.0, "temperature did not converge: {}", temp_mc);
    assert!(temp_mc >= 64_000.0);
    assert!(min_perf_cap < 2_745_600, "throttle never reduced caps");

    // 去掉热源后 PID 应逐步释放，频率上限恢复到 Interactive 均衡档
    for _ in 0..160 {
        now += 500;
        let r = daemon.tick(now, 0);
        temp_mc = (temp_mc - cool * r.throttle * 0.5 * 1000.0).clamp(30_000.0, 120_000.0);
        env.set_soc_temp(temp_mc.round() as i32);
    }
    let r = daemon.tick(now + 500, 0);
    assert!(r.throttle < 0.1, "throttle did not release: {}", r.throttle);
    assert_eq!(r.perf_max_khz, 2_745_600);
    assert_eq!(r.prime_max_khz, 3_283_200);
    assert_eq!(r.thermal_level, k90_common::state::ThermalLevel::Normal);
}

#[test]
fn thermal_charge_current_limit_and_restore() {
    let env = MockEnv::new("charging");
    env.set_foreground_uid(Some(10201));
    env.set_soc_temp(86_000);
    env.set_battery_charging(true);
    let mut daemon = env.daemon(false);

    let mut last = None;
    for step in 0..10u64 {
        last = Some(daemon.tick(step * 500, 0));
    }
    let report = last.unwrap();
    assert!(report.budget.charge_current_limit_ua.is_some());
    assert!(report.throttle >= 0.7, "throttle={}", report.throttle);
    assert_eq!(
        env.read("sys/class/power_supply/battery/constant_charge_current_max").trim(),
        "500000"
    );

    // 拔电后恢复原始充电电流上限
    env.set_battery_charging(false);
    daemon.tick(6_000, 0);
    assert_eq!(
        env.read("sys/class/power_supply/battery/constant_charge_current_max").trim(),
        "3000000"
    );
}

#[test]
fn memory_psi_mglru_and_freeze_reclaim() {
    let env = MockEnv::new("memory");
    env.set_screen(false);
    env.set_psi(20.0);
    let mut daemon = env.daemon(false);

    let r0 = daemon.tick(0, 0);
    assert_eq!(daemon.memory.band(), PressureBand::High);
    assert_eq!(env.read("sys/kernel/mm/lru_gen/min_ttl_ms"), "0");
    assert_eq!(env.read("sys/fs/cgroup/background/memory.reclaim"), "16777216");
    assert!(r0.frozen.is_empty());

    // 息屏宽限 2s 后冻结并联动回收 32MB
    let r1 = daemon.tick(2_000, 0);
    assert_eq!(r1.frozen.len(), 2);
    assert_eq!(env.read(&format!("{}/memory.reclaim", env.rel_cgroup(10201, 201))), "33554432");
    assert_eq!(env.read(&format!("{}/memory.reclaim", env.rel_cgroup(10202, 202))), "33554432");

    // PSI 回落后压力档位回退，MGLRU min_ttl_ms 调高以保护工作集
    env.set_psi(2.0);
    daemon.tick(7_000, 0);
    assert_eq!(daemon.memory.band(), PressureBand::Low);
    assert_eq!(env.read("sys/kernel/mm/lru_gen/min_ttl_ms"), "1000");
}

#[test]
fn dry_run_makes_no_changes_but_records_actions() {
    let env = MockEnv::new("dryrun");
    env.set_screen(false);
    env.set_psi(20.0);
    let before = env.read("sys/kernel/mm/lru_gen/min_ttl_ms");
    let before_freq = env.read("sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq");
    let mut daemon = env.daemon(true);
    let report = daemon.tick(0, 0);
    assert!(report.frozen.is_empty());
    assert_eq!(env.read("sys/kernel/mm/lru_gen/min_ttl_ms"), before);
    assert_eq!(env.read("sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq"), before_freq);
    assert_eq!(env.read("sys/fs/cgroup/background/memory.reclaim"), "");
    let actions = daemon.sys().actions();
    assert!(!actions.is_empty());
    assert!(actions.iter().all(|a| a.dry_run));
    assert!(actions.iter().any(|a| a.path.ends_with("scaling_max_freq")));
    assert!(actions.iter().any(|a| a.path.ends_with("min_ttl_ms")));
}

#[test]
fn cli_dry_run_once_and_real_once() {
    let env = MockEnv::new("cli");
    let config = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../config/sm8750_k90.toml");
    let freq_file = "sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq";
    let before = env.read(freq_file);

    let out = Command::new(env!("CARGO_BIN_EXE_k90-optd"))
        .arg("--config")
        .arg(&config)
        .arg("--mock-sysfs")
        .arg(&env.root)
        .arg("--dry-run")
        .arg("--once")
        .output()
        .unwrap();
    assert!(out.status.success(), "stderr: {}", String::from_utf8_lossy(&out.stderr));
    let stderr = String::from_utf8_lossy(&out.stderr);
    assert!(stderr.contains("dry-run"));
    assert_eq!(env.read(freq_file), before, "dry-run must not write");

    let out = Command::new(env!("CARGO_BIN_EXE_k90-optd"))
        .arg("--config")
        .arg(&config)
        .arg("--mock-sysfs")
        .arg(&env.root)
        .arg("--once")
        .output()
        .unwrap();
    assert!(out.status.success(), "stderr: {}", String::from_utf8_lossy(&out.stderr));
    assert_ne!(env.read(freq_file), before, "real run should update scaling_max_freq");
}

#[test]
fn binder_event_temporarily_thaws_only_frozen_target() {
    let env = MockEnv::new("binder");
    let mut daemon = env.daemon(false);

    // 亮屏游戏前台：两个后台应用完成 5s 宽限并冻结。
    daemon.tick(0, 0);
    let frozen = daemon.tick(5_000, 0);
    assert_eq!(frozen.frozen.len(), 2);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "1");
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "1");

    // 只命中 app1（tgid=201）；app2 保持冻结。
    let ev = BinderEvent {
        to_pid: 201,
        kind: BinderEvent::KIND_FROZEN_TARGET,
        ..Default::default()
    };
    let r = daemon.handle_binder_events(5_001, &[ev]);
    assert_eq!(r.matched, 1);
    assert_eq!(r.thawed, 1);
    assert_eq!(r.debounced, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10202, 202))).trim(), "1");
    let tgids = daemon.freezer.frozen_tgids();
    assert!(!tgids.contains(&201), "temp-thaw target must leave binder frozen map: {:?}", tgids);
    assert!(tgids.contains(&202));
    assert_eq!(daemon.freezer.frozen_count(), 1);

    // 去抖窗口内的重复事务不重复写 thaw，但仍报告 debounced。
    let r = daemon.handle_binder_events(5_100, &[ev]);
    assert_eq!(r.matched, 1);
    assert_eq!(r.thawed, 0);
    assert_eq!(r.debounced, 1);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");

    // 非冻结目标/VIP 事件不操作 cgroup。
    let vip = BinderEvent {
        to_pid: 201,
        kind: BinderEvent::KIND_VIP_SOURCE,
        ..Default::default()
    };
    let r = daemon.handle_binder_events(5_200, &[vip]);
    assert_eq!(r.matched, 0);
    assert_eq!(r.thawed, 0);

    // 宽限（3000ms）+ 回收宽限（2000ms）内保持解冻；到点后重新冻结。
    daemon.tick(8_000, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    daemon.tick(10_000, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "0");
    let r = daemon.tick(10_001, 0);
    assert_eq!(env.read(&format!("{}/cgroup.freeze", env.rel_cgroup(10201, 201))).trim(), "1");
    assert!(r.frozen.iter().any(|p| p.ends_with("pid_201")));
    assert!(daemon.freezer.frozen_tgids().contains(&201));
}

#[test]
fn gpu_fas_sweet_spot_release_and_shutdown_restore() {
    let env = MockEnv::new("gpu");
    env.write(
        "sys/class/kgsl/kgsl-3d0/gpu_available_frequencies",
        "1100000 920000 840000 780000 720000 660000 607000 550000 484000 422000 354000 274000 202000 160000\n",
    );
    env.write("sys/class/kgsl/kgsl-3d0/max_pwrlevel", "0\n");
    env.write("sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "20 %\n");
    let mut daemon = env.daemon(false);
    let r0 = daemon.tick(0, 0);
    assert!(r0.gpu.active);
    assert_eq!(r0.gpu.method, "max_pwrlevel");
    assert_eq!(r0.gpu.available_khz.len(), 14);

    // 连续两个控制窗口帧时间远低于 60fps 预算（<13.3ms）且 busy 不高 -> 锁 550MHz 甜点。
    for _ in 0..20 {
        daemon.fas.push_sample(8_000);
    }
    daemon.tick(100, 0);
    for _ in 0..20 {
        daemon.fas.push_sample(8_000);
    }
    let sweet = daemon.tick(200, 0);
    assert!(sweet.gpu.sweet_applied || sweet.gpu.applied, "sweet spot was not applied");
    assert_eq!(sweet.gpu.max_khz, 550_000);
    assert_eq!(env.read("sys/class/kgsl/kgsl-3d0/max_pwrlevel").trim(), "7");

    // busy 高且帧时间紧 -> 立即放开到原厂上限。
    env.write("sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "95 %\n");
    for _ in 0..20 {
        daemon.fas.push_sample(20_000);
    }
    let tight = daemon.tick(300, 0);
    assert!(tight.gpu.frame_tight);
    assert_eq!(tight.gpu.max_khz, 1_100_000);
    assert!(!tight.gpu.sweet_applied);
    assert_eq!(env.read("sys/class/kgsl/kgsl-3d0/max_pwrlevel").trim(), "0");

    // 再次锁甜点，然后模拟正常退出：恢复启动时读到的原厂上限。
    env.write("sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", "20 %\n");
    for _ in 0..20 {
        daemon.fas.push_sample(8_000);
    }
    daemon.tick(400, 0);
    for _ in 0..20 {
        daemon.fas.push_sample(8_000);
    }
    let sweet2 = daemon.tick(500, 0);
    assert!(sweet2.gpu.sweet_applied || sweet2.gpu.applied);
    assert_eq!(env.read("sys/class/kgsl/kgsl-3d0/max_pwrlevel").trim(), "7");
    daemon.shutdown();
    assert_eq!(env.read("sys/class/kgsl/kgsl-3d0/max_pwrlevel").trim(), "0");
}
