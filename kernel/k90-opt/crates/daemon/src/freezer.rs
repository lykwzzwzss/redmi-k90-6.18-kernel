//! cgroup v2 墓碑冻结引擎（白名单 + 宽限期 + 屏幕/前后台响应 + 异常退出全量解冻兜底）。

use std::collections::BTreeMap;
use std::fs;
use std::path::Path;

use k90_common::config::OptConfig;
use k90_common::state::SystemSnapshot;
use k90_common::sysfs::{SysFs, WriteResult};

use crate::packages::read_packages;
use crate::thermal::ThermalBudget;

const SKIP_SUBTREES: &[&str] = &[
    "top-app", "foreground", "system", "system-background", "restricted", "launcher", "user", "init",
    "vendor", "devel",
];

/// 内置永不冻结名单：Android 核心进程与桌面，配置白名单是在此之上的额外保护。
const CRITICAL_PACKAGES: &[&str] = &[
    "android",
    "com.android.systemui",
    "com.android.phone",
    "com.android.networkstack",
    "com.android.networkstack.process",
    "com.android.bluetooth",
    "com.android.se",
    "com.android.shell",
    "com.android.providers.telephony",
    "com.android.providers.settings",
    "com.android.launcher3",
    "com.miui.home",
];

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct CgroupCandidate {
    pub path: String,
    pub uid: u32,
    pub pid: u32,
}

#[derive(Debug, Clone, PartialEq, Eq)]
enum CgState {
    Running,
    Grace { since_ms: u64 },
    Frozen { since_ms: u64 },
    /// binder 同步事务命中后精准临时解冻；在 until_ms + refreeze grace 后回收冻结。
    TempThaw { until_ms: u64 },
}

#[derive(Debug, Clone)]
struct Entry {
    uid: u32,
    pid: u32,
    state: CgState,
    last_binder_ms: Option<u64>,
}

#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct BinderThaw {
    pub matched: usize,
    pub thawed: usize,
    pub debounced: usize,
}

pub struct FreezerEngine {
    cfg: OptConfig,
    sys: SysFs,
    entries: BTreeMap<String, Entry>,
    was_screen_on: Option<bool>,
    emergency_done: bool,
}

fn read_uid_from_proc(sys: &SysFs, pid: u32) -> Option<u32> {
    let text = sys.read_trimmed(&format!("/proc/{}/status", pid)).ok()?;
    for line in text.lines() {
        if let Some(rest) = line.strip_prefix("Uid:") {
            return rest.split_whitespace().next().and_then(|v| v.parse::<u32>().ok());
        }
    }
    None
}

fn walk(
    sys: &SysFs,
    logical: &str,
    host: &Path,
    depth: usize,
    current_uid: Option<u32>,
    out: &mut Vec<CgroupCandidate>,
) {
    if depth > 4 {
        return;
    }
    let entries = match fs::read_dir(host) {
        Ok(e) => e,
        Err(_) => return,
    };
    for entry in entries.flatten() {
        if !entry.file_type().map(|t| t.is_dir()).unwrap_or(false) {
            continue;
        }
        let name = entry.file_name().to_string_lossy().to_string();
        let child_logical = format!("{}/{}", logical.trim_end_matches('/'), name);
        if name.starts_with("pid_") {
            if !sys.exists(&format!("{}/cgroup.freeze", child_logical)) {
                continue;
            }
            let procs = sys.read_trimmed(&format!("{}/cgroup.procs", child_logical)).unwrap_or_default();
            if procs.trim().is_empty() {
                continue;
            }
            let pid = name.strip_prefix("pid_").and_then(|v| v.parse::<u32>().ok()).unwrap_or(0);
            let mut uid = current_uid;
            if uid.is_none() {
                if let Some(first) = procs.split_whitespace().next() {
                    if let Ok(p) = first.parse::<u32>() {
                        uid = read_uid_from_proc(sys, p);
                    }
                }
            }
            if let Some(uid) = uid {
                out.push(CgroupCandidate {
                    path: child_logical,
                    uid,
                    pid,
                });
            }
            continue;
        }
        if SKIP_SUBTREES.contains(&name.as_str()) {
            continue;
        }
        let next_uid = name
            .strip_prefix("uid_")
            .and_then(|v| v.parse::<u32>().ok())
            .or(current_uid);
        walk(sys, &child_logical, &entry.path(), depth + 1, next_uid, out);
    }
}

pub fn scan_app_cgroups(sys: &SysFs, cgroup_root: &str) -> Vec<CgroupCandidate> {
    let host_root = sys.host_path(cgroup_root);
    let mut out = Vec::new();
    walk(sys, cgroup_root.trim_end_matches('/'), &host_root, 0, None, &mut out);
    out.sort_by(|a, b| a.path.cmp(&b.path));
    out
}

/// 扫描所有可冻结的应用 pid_* cgroup，把 cgroup.freeze 为 1 的全部解冻。
pub fn thaw_frozen_cgroups(sys: &SysFs, cgroup_root: &str) -> usize {
    let mut count = 0;
    for cand in scan_app_cgroups(sys, cgroup_root) {
        let freeze_path = format!("{}/cgroup.freeze", cand.path);
        match sys.read_trimmed(&freeze_path) {
            Ok(v) if v == "1" => {
                if let Ok(WriteResult::Written) | Ok(WriteResult::DryRun) = sys.write(&freeze_path, "0") {
                    count += 1;
                }
            }
            _ => {}
        }
    }
    count
}

impl FreezerEngine {
    pub fn new(cfg: &OptConfig, sys: SysFs) -> Self {
        Self {
            cfg: cfg.clone(),
            sys,
            entries: BTreeMap::new(),
            was_screen_on: None,
            emergency_done: false,
        }
    }

    /// 进程启动时清理上次异常退出遗留的冻结状态。
    pub fn recover_on_start(&mut self) -> usize {
        let count = thaw_frozen_cgroups(&self.sys, &self.cfg.freezer.cgroup_root);
        self.entries.clear();
        count
    }

    pub fn frozen_paths(&self) -> Vec<String> {
        self.entries
            .iter()
            .filter(|(_, e)| matches!(e.state, CgState::Frozen { .. }))
            .map(|(p, _)| p.clone())
            .collect()
    }

    pub fn frozen_count(&self) -> usize {
        self.entries
            .values()
            .filter(|e| matches!(e.state, CgState::Frozen { .. }))
            .count()
    }

    /// 当前处于"真正冻结"状态的 tgid 集合，用于同步到 binder frozen_tgids。
    pub fn frozen_tgids(&self) -> Vec<u32> {
        self.entries
            .values()
            .filter(|e| matches!(e.state, CgState::Frozen { .. }) && e.pid > 0)
            .map(|e| e.pid)
            .collect()
    }

    /// binder ringbuf 命中冻结目标：去抖后写 cgroup.freeze=0，并在宽限期后允许重新回收。
    pub fn on_binder_event(&mut self, now_ms: u64, to_tgid: u32) -> BinderThaw {
        let mut out = BinderThaw::default();
        let keys: Vec<String> = self
            .entries
            .iter()
            .filter(|(_, e)| e.pid == to_tgid)
            .map(|(p, _)| p.clone())
            .collect();
        for path in keys {
            out.matched += 1;
            let state = match self.entries.get(&path) {
                Some(e) => e.state.clone(),
                None => continue,
            };
            if !matches!(state, CgState::Frozen { .. } | CgState::TempThaw { .. }) {
                continue;
            }
            let debounce_ms = self.cfg.ebpf.binder_debounce_ms;
            if let Some(last) = self.entries.get(&path).and_then(|e| e.last_binder_ms) {
                if now_ms.saturating_sub(last) < debounce_ms {
                    out.debounced += 1;
                    continue;
                }
            }
            self.thaw_path(&path);
            let until_ms = now_ms.saturating_add(self.cfg.ebpf.binder_unfreeze_grace_ms);
            if let Some(entry) = self.entries.get_mut(&path) {
                entry.state = CgState::TempThaw { until_ms };
                entry.last_binder_ms = Some(now_ms);
                out.thawed += 1;
            }
        }
        out
    }

    fn is_whitelisted(&self, pkg: &str, uid: u32) -> bool {
        let uid_name = format!("uid_{}", uid);
        self.cfg
            .freezer
            .whitelist
            .iter()
            .any(|w| w == pkg || w == &uid_name)
    }

    fn is_protected(&self, uid: u32, pkg: &str) -> bool {
        uid < self.cfg.freezer.min_freezable_uid
            || pkg.is_empty()
            || CRITICAL_PACKAGES.contains(&pkg)
    }

    fn thaw_path(&self, path: &str) {
        let freeze_path = format!("{}/cgroup.freeze", path);
        if let Ok(v) = self.sys.read_trimmed(&freeze_path) {
            if v == "1" {
                let _ = self.sys.write(&freeze_path, "0");
            }
        }
    }

    fn freeze_path(&self, path: &str) -> Result<WriteResult, std::io::Error> {
        self.sys.write(&format!("{}/cgroup.freeze", path), "1")
    }

    /// 返回本轮新冻结的 cgroup 路径列表，供 MemoryEngine 联动回收冷内存。
    pub fn tick(&mut self, now_ms: u64, snap: &SystemSnapshot, budget: &ThermalBudget) -> Vec<String> {
        if !self.cfg.freezer.enabled {
            return Vec::new();
        }
        let candidates = scan_app_cgroups(&self.sys, &self.cfg.freezer.cgroup_root);
        let packages = read_packages(&self.sys, &self.cfg.paths.packages_list);

        // 屏幕从灭到亮：立即全量解冻并重启宽限期计时
        let screen_turned_on = self.was_screen_on == Some(false) && snap.screen_on;
        if screen_turned_on {
            let frozen: Vec<String> = self
                .entries
                .iter()
                .filter(|(_, e)| matches!(e.state, CgState::Frozen { .. }))
                .map(|(p, _)| p.clone())
                .collect();
            for path in frozen {
                self.thaw_path(&path);
            }
            for entry in self.entries.values_mut() {
                entry.state = CgState::Running;
            }
        }
        self.was_screen_on = Some(snap.screen_on);

        let present: std::collections::BTreeSet<String> = candidates.iter().map(|c| c.path.clone()).collect();
        self.entries.retain(|path, _| present.contains(path));

        let mut newly_frozen = Vec::new();
        let max_new = self.cfg.freezer.max_freeze_per_tick.max(1) as usize;
        let foreground = snap.foreground_pkg.as_str();
        for cand in &candidates {
            let pkg = packages.get(&cand.uid).cloned().unwrap_or_default();
            let protected = self.is_protected(cand.uid, &pkg);
            let whitelisted = self.is_whitelisted(&pkg, cand.uid);
            // 息屏时前台应用同样可以冻结（只受白名单/系统保护约束）
            let is_foreground = snap.screen_on && !foreground.is_empty() && pkg == foreground;
            // 屏幕亮但前台未知时保守地什么都不冻结，避免误冻当前使用中的应用
            let eligible = !protected
                && !whitelisted
                && !is_foreground
                && if snap.screen_on { !foreground.is_empty() } else { true };

            if !eligible {
                let was_frozen = self
                    .entries
                    .get(&cand.path)
                    .map(|e| matches!(e.state, CgState::Frozen { .. }))
                    .unwrap_or(false);
                if was_frozen {
                    self.thaw_path(&cand.path);
                }
                if let Some(entry) = self.entries.get_mut(&cand.path) {
                    entry.uid = cand.uid;
                    entry.pid = cand.pid;
                    // 一旦不再可冻结（回到前台/白名单/前台未知），立即重置宽限期计时
                    if !matches!(entry.state, CgState::Running) {
                        entry.state = CgState::Running;
                    }
                }
                continue;
            }

            let mut grace_sec = if snap.screen_on {
                self.cfg.freezer.freeze_delay_sec
            } else {
                self.cfg.freezer.screen_off_grace_sec
            };
            if budget.aggressive_freeze {
                grace_sec = grace_sec.min(self.cfg.freezer.aggressive_grace_sec);
            }
            let grace_ms = grace_sec.saturating_mul(1000);
            let state = self.entries.get(&cand.path).map(|e| e.state.clone());
            match state {
                None => {
                    self.entries.insert(
                        cand.path.clone(),
                        Entry {
                            uid: cand.uid,
                            pid: cand.pid,
                            state: CgState::Grace { since_ms: now_ms },
                            last_binder_ms: None,
                        },
                    );
                }
                Some(CgState::Running) => {
                    if let Some(e) = self.entries.get_mut(&cand.path) {
                        e.state = CgState::Grace { since_ms: now_ms };
                    }
                }
                Some(CgState::Grace { since_ms }) => {
                    if now_ms.saturating_sub(since_ms) < grace_ms {
                        continue;
                    }
                    if newly_frozen.len() >= max_new {
                        continue;
                    }
                    let freeze_file = format!("{}/cgroup.freeze", cand.path);
                    let already = self.sys.read_trimmed(&freeze_file).map(|v| v == "1").unwrap_or(false);
                    if already {
                        if let Some(e) = self.entries.get_mut(&cand.path) {
                            e.state = CgState::Frozen { since_ms: now_ms };
                        }
                        continue;
                    }
                    match self.freeze_path(&cand.path) {
                        Ok(WriteResult::Written) | Ok(WriteResult::DryRun) | Ok(WriteResult::Unchanged) => {
                            if let Some(e) = self.entries.get_mut(&cand.path) {
                                e.state = CgState::Frozen { since_ms: now_ms };
                            }
                            newly_frozen.push(cand.path.clone());
                        }
                        _ => {}
                    }
                }
                Some(CgState::Frozen { .. }) => {}
                Some(CgState::TempThaw { until_ms }) => {
                    let refreeze_grace =
                        self.cfg.ebpf.binder_refreeze_grace_ms;
                    if now_ms < until_ms.saturating_add(refreeze_grace) {
                        continue;
                    }
                    if newly_frozen.len() >= max_new {
                        continue;
                    }
                    let freeze_file = format!("{}/cgroup.freeze", cand.path);
                    let already =
                        self.sys.read_trimmed(&freeze_file).map(|v| v == "1").unwrap_or(false);
                    if already {
                        if let Some(e) = self.entries.get_mut(&cand.path) {
                            e.state = CgState::Frozen { since_ms: now_ms };
                        }
                        continue;
                    }
                    match self.freeze_path(&cand.path) {
                        Ok(WriteResult::Written)
                        | Ok(WriteResult::DryRun)
                        | Ok(WriteResult::Unchanged) => {
                            if let Some(e) = self.entries.get_mut(&cand.path) {
                                e.state = CgState::Frozen { since_ms: now_ms };
                            }
                            newly_frozen.push(cand.path.clone());
                        }
                        _ => {}
                    }
                }
            }
        }
        newly_frozen
    }

    /// 异常退出兜底：解冻所有应用 cgroup（由 Drop / panic hook / 启动恢复共用）。
    pub fn emergency_thaw_all(&mut self) -> usize {
        let count = thaw_frozen_cgroups(&self.sys, &self.cfg.freezer.cgroup_root);
        for entry in self.entries.values_mut() {
            entry.state = CgState::Running;
        }
        self.entries.clear();
        self.emergency_done = true;
        count
    }
}

impl Drop for FreezerEngine {
    fn drop(&mut self) {
        if self.emergency_done {
            return;
        }
        let count = self.emergency_thaw_all();
        if count > 0 {
            eprintln!("[k90-optd] freezer: emergency thaw {} cgroup(s) on exit", count);
        }
    }
}
