//! 守护进程运行时：场景采集、引擎编排、信号/异常兜底与离线仿真入口。

use std::collections::HashSet;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::thread;
use std::time::{Duration, Instant};

use k90_common::config::{load_games_list, OptConfig};
use k90_common::state::{SceneMode, SystemSnapshot, ThermalLevel};
use k90_common::sysfs::SysFs;
use k90_common::topology::{self, Topology, TopologySource};

use crate::cli::Cli;
use crate::clock::Clock;
use crate::ebpf::{self, BinderEvent};
use crate::fas::{FasEngine, FasOutput, FileFrameSampler};
use crate::foreground;
use crate::freezer::{self, FreezerEngine};
use crate::gpu::{GpuEngine, GpuReport};
use crate::memory::MemoryEngine;
use crate::sched::{SchedEngine, SchedReport};
use crate::thermal::{ThermalBudget, ThermalEngine};
use crate::touch;

static SHUTDOWN: AtomicBool = AtomicBool::new(false);

extern "C" fn on_signal(_sig: i32) {
    SHUTDOWN.store(true, Ordering::SeqCst);
}

extern "C" {
    fn signal(signum: i32, handler: usize) -> usize;
}

fn install_signal_handlers() {
    unsafe {
        let handler = on_signal as *const () as usize;
        signal(2, handler); // SIGINT
        signal(15, handler); // SIGTERM
        signal(1, handler); // SIGHUP
    }
}

fn sleep_interruptible(ms: u64, wake: Option<&AtomicBool>) {
    let deadline = Instant::now() + Duration::from_millis(ms);
    while Instant::now() < deadline {
        if SHUTDOWN.load(Ordering::Relaxed) {
            break;
        }
        if wake.map(|w| w.load(Ordering::Relaxed)).unwrap_or(false) {
            break;
        }
        let remaining = deadline.saturating_duration_since(Instant::now());
        thread::sleep(remaining.min(Duration::from_millis(50)));
    }
}

#[derive(Debug, Clone)]
pub struct TickReport {
    pub scene: SceneMode,
    pub thermal_level: ThermalLevel,
    pub throttle: f32,
    pub perf_max_khz: u32,
    pub prime_max_khz: u32,
    pub soc_temp_mc: i32,
    pub battery_temp_mc: i32,
    pub psi_mem_some_avg10: f32,
    pub foreground_pkg: String,
    pub screen_on: bool,
    pub frozen: Vec<String>,
    pub fas: FasOutput,
    pub gpu: GpuReport,
    pub budget: ThermalBudget,
    pub sched: SchedReport,
}

pub struct Daemon {
    pub cfg: OptConfig,
    sys: SysFs,
    games: HashSet<String>,
    topo: Topology,
    pub thermal: ThermalEngine,
    pub sched: SchedEngine,
    pub fas: FasEngine,
    pub gpu: GpuEngine,
    pub freezer: FreezerEngine,
    pub memory: MemoryEngine,
    pub snap: SystemSnapshot,
}

impl Daemon {
    pub fn new(cfg: OptConfig, sys: SysFs, games: Vec<String>) -> Self {
        let topo = topology::detect(&sys, &cfg.topology);
        let thermal = ThermalEngine::new(&cfg, sys.clone());
        let sched = SchedEngine::new(&cfg, sys.clone(), topo.clone());
        let fas = FasEngine::new(&cfg);
        let gpu = GpuEngine::new(&cfg, sys.clone());
        let freezer = FreezerEngine::new(&cfg, sys.clone());
        let memory = MemoryEngine::new(&cfg, sys.clone());
        let games = games.into_iter().collect();
        Self {
            cfg,
            sys,
            games,
            topo,
            thermal,
            sched,
            fas,
            gpu,
            freezer,
            memory,
            snap: SystemSnapshot::default(),
        }
    }

    pub fn sys(&self) -> &SysFs {
        &self.sys
    }

    pub fn topology(&self) -> &Topology {
        &self.topo
    }

    pub fn snapshot(&self) -> &SystemSnapshot {
        &self.snap
    }

    pub fn tick(&mut self, now_ms: u64, touch_last_ms: u64) -> TickReport {
        let fg = foreground::detect(&self.sys, &self.cfg);
        self.snap.screen_on = fg.screen_on;
        self.snap.foreground_pkg = fg.package.clone();
        self.snap.scene = if !fg.screen_on {
            SceneMode::ScreenOff
        } else if self.games.contains(&fg.package) {
            SceneMode::Gaming
        } else if !fg.package.is_empty() {
            SceneMode::Interactive
        } else {
            SceneMode::DailyIdle
        };

        self.thermal.sample(&mut self.snap);
        self.memory.sample(&mut self.snap);
        let budget = self.thermal.compute_budget(now_ms, &mut self.snap);
        self.thermal.apply_charge_limit(&self.snap, &budget);
        let fas = self.fas.tick(now_ms, &self.snap, &budget);
        let gpu = self.gpu.tick(&fas, &budget);
        let sched = self.sched.apply(now_ms, &self.snap, &budget, &fas, touch_last_ms);
        let frozen = self.freezer.tick(now_ms, &self.snap, &budget);
        self.memory.on_frozen(&frozen);
        let frozen_paths = self.freezer.frozen_paths();
        self.memory.tick(now_ms, &self.snap, &frozen_paths);

        TickReport {
            scene: self.snap.scene,
            thermal_level: self.snap.thermal_level,
            throttle: budget.throttle,
            perf_max_khz: sched.perf_max_khz,
            prime_max_khz: sched.prime_max_khz,
            soc_temp_mc: self.snap.soc_temp_mc,
            battery_temp_mc: self.snap.battery_temp_mc,
            psi_mem_some_avg10: self.snap.psi_mem_some_avg10,
            foreground_pkg: self.snap.foreground_pkg.clone(),
            screen_on: self.snap.screen_on,
            frozen,
            fas,
            gpu,
            budget,
            sched,
        }
    }

    pub fn emergency_thaw(&mut self) -> usize {
        self.freezer.emergency_thaw_all()
    }

    /// 消费 binder ringbuf 事件：冻结目标同步事务命中时由 freezer 精准临时解冻。
    pub fn handle_binder_events(&mut self, now_ms: u64, events: &[BinderEvent]) -> freezer::BinderThaw {
        let mut total = freezer::BinderThaw::default();
        for ev in events {
            if !ev.targets_frozen() {
                continue;
            }
            let r = self.freezer.on_binder_event(now_ms, ev.to_pid);
            total.matched += r.matched;
            total.thawed += r.thawed;
            total.debounced += r.debounced;
        }
        total
    }

    /// 正常退出/--once：先恢复 GPU 原厂上限，再全量解冻 cgroup。eBPF 卸载由 runtime 先执行。
    pub fn shutdown(&mut self) -> usize {
        self.gpu.restore();
        self.emergency_thaw()
    }
}

fn resolve_asset(config_path: &Path, value: &str) -> PathBuf {
    let raw = Path::new(value);
    if raw.is_absolute() {
        return raw.to_path_buf();
    }
    let mut candidates = Vec::new();
    if let Some(dir) = config_path.parent() {
        candidates.push(dir.join(raw));
        if let Some(parent) = dir.parent() {
            candidates.push(parent.join(raw));
        }
    }
    candidates.push(raw.to_path_buf());
    candidates
        .iter()
        .find(|p| p.exists())
        .cloned()
        .unwrap_or_else(|| candidates.first().cloned().unwrap_or_else(|| raw.to_path_buf()))
}

pub fn run(cli: Cli) -> Result<(), String> {
    let (cfg, warnings) = OptConfig::load_file(&cli.config).map_err(|e| e.to_string())?;
    for warning in &warnings {
        eprintln!("[k90-optd] config warning: {}", warning);
    }

    let root = match &cli.mock_sysfs {
        Some(dir) => {
            if !dir.is_dir() {
                return Err(format!("--mock-sysfs directory not found: {}", dir.display()));
            }
            dir.clone()
        }
        None => PathBuf::from("/"),
    };
    let sys = SysFs::new(root, cli.dry_run);

    let games_path = resolve_asset(&cli.config, &cfg.fas.games_list_file);
    let games = match load_games_list(&games_path) {
        Ok(games) => games,
        Err(e) => {
            eprintln!(
                "[k90-optd] warning: cannot read games list {}: {}",
                games_path.display(),
                e
            );
            Vec::new()
        }
    };

    let mut daemon = Daemon::new(cfg, sys, games);
    let topo = daemon.topology().clone();
    eprintln!(
        "[k90-optd] topology {:?}: perf cpus {:?} via {}, prime cpus {:?} via {}",
        topo.source, topo.perf.cpus, topo.perf.policy, topo.prime.cpus, topo.prime.policy
    );
    for warning in &topo.warnings {
        eprintln!("[k90-optd] topology warning: {}", warning);
    }
    if topo.source == TopologySource::ConfigFallback {
        eprintln!("[k90-optd] warning: topology auto-detection unavailable, using config fallback");
    }

    let recovered = daemon.freezer.recover_on_start();
    if recovered > 0 {
        eprintln!(
            "[k90-optd] recovered and thawed {} cgroup(s) frozen by a previous run",
            recovered
        );
    }

    install_signal_handlers();
    let hook_sys = daemon.sys().clone();
    let hook_root = daemon.cfg.freezer.cgroup_root.clone();
    std::panic::set_hook(Box::new(move |info| {
        eprintln!("[k90-optd] panic: {}", info);
        let n = freezer::thaw_frozen_cgroups(&hook_sys, &hook_root);
        if n > 0 {
            eprintln!("[k90-optd] emergency thaw {} cgroup(s) after panic", n);
        }
    }));

    let clock = Clock::new();
    let touch_state = touch::TouchState::new(clock);
    let input_dir = daemon.sys().host_path(&daemon.cfg.paths.input_root);
    let _touch_thread = touch::spawn_watcher(touch_state.clone(), &input_dir);

    let mut frame_sampler = daemon
        .cfg
        .fas
        .frame_time_file
        .as_ref()
        .map(|p| FileFrameSampler::new(PathBuf::from(p)));
    let interval = cli.interval_ms.unwrap_or(500);

    let scx_path = resolve_asset(&cli.config, &daemon.cfg.ebpf.scx_object);
    let binder_path = resolve_asset(&cli.config, &daemon.cfg.ebpf.binder_object);
    let mut ebpf = ebpf::EbpfManager::start(&daemon.cfg, daemon.sys(), &scx_path, &binder_path);
    let ebpf_wake = ebpf.wake_flag();

    if cli.dry_run {
        eprintln!("[k90-optd] dry-run mode: no sysfs/cgroup writes will be performed");
    }
    if let Some(mock) = &cli.mock_sysfs {
        eprintln!("[k90-optd] mock sysfs root: {}", mock.display());
    }

    loop {
        let now_ms = clock.now_ms();
        let events = ebpf.take_events();
        if !events.is_empty() {
            let thaw = daemon.handle_binder_events(now_ms, &events);
            if thaw.thawed > 0 || thaw.debounced > 0 {
                eprintln!(
                    "[k90-optd] binder: events={} matched={} temp_thaw={} debounced={}",
                    events.len(), thaw.matched, thaw.thawed, thaw.debounced
                );
            }
            ebpf.note_thaws(thaw.thawed);
        }
        if let Some(sampler) = frame_sampler.as_mut() {
            sampler.poll(&mut daemon.fas);
        }
        let report = daemon.tick(now_ms, touch_state.last_touch_ms());
        let frozen_tgids = daemon.freezer.frozen_tgids();
        let sync = ebpf.sync(
            now_ms,
            report.screen_on,
            &report.foreground_pkg,
            &frozen_tgids,
        );
        eprintln!(
            "[k90-optd] t={}ms scene={} fg={} screen={} soc={}mC bat={}mC psi={:.2} throttle={:.2} perf_max={} prime_max={} frozen_new={} frozen={} fas_active={} fas_scale={:.2} gpu_max={} gpu_busy={:.0} gpu_tight={} gpu_sweet={} ebpf=[{}] vip={} map_delta=+{}/-{} actions={}",
            now_ms,
            report.scene.as_str(),
            if report.foreground_pkg.is_empty() { "-" } else { report.foreground_pkg.as_str() },
            report.screen_on,
            report.soc_temp_mc,
            report.battery_temp_mc,
            report.psi_mem_some_avg10,
            report.throttle,
            report.perf_max_khz,
            report.prime_max_khz,
            report.frozen.len(),
            daemon.freezer.frozen_count(),
            report.fas.active,
            report.fas.scale,
            report.gpu.max_khz,
            report.gpu.busy_pct,
            report.gpu.frame_tight,
            report.gpu.sweet_applied,
            ebpf.summary(),
            report.gpu.available_khz.len(),
            sync.vip_added,
            sync.vip_removed,
            daemon.sys().actions().len()
        );
        if cli.once || SHUTDOWN.load(Ordering::Relaxed) {
            break;
        }
        sleep_interruptible(interval, Some(&ebpf_wake));
        if SHUTDOWN.load(Ordering::Relaxed) {
            break;
        }
    }

    // 先卸载 struct_ops（内核回退 EEVDF）并停 ringbuf，再恢复 GPU/全量解冻 cgroup。
    ebpf.shutdown();
    let thawed = daemon.shutdown();
    if thawed > 0 {
        eprintln!("[k90-optd] emergency thaw {} cgroup(s) on shutdown", thawed);
    }
    eprintln!("[k90-optd] stopped");
    Ok(())
}
