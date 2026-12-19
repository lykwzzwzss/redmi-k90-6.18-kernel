//! eBPF 用户态管理：能力检测/降级、scx struct_ops、binder tracepoint/ringbuf、map 同步。

pub mod binder;
pub mod btf;
pub mod scx;

use std::collections::BTreeSet;
use std::fs;
use std::path::Path;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};

use k90_common::config::{EbpfConfig, OptConfig};
use k90_common::sysfs::SysFs;

use crate::packages::read_packages;

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct BinderEvent {
    pub ts_ns: u64,
    pub from_tgid: u32,
    pub from_tid: u32,
    pub to_pid: u32,
    pub to_tid: u32,
    pub code: u32,
    pub flags: u32,
    pub reply: u8,
    pub kind: u8,
}

impl BinderEvent {
    pub const KIND_FROZEN_TARGET: u8 = 0x1;
    pub const KIND_VIP_SOURCE: u8 = 0x2;

    pub fn parse(bytes: &[u8]) -> Option<Self> {
        if bytes.len() < 36 { return None; }
        let u32_at = |off: usize| u32::from_le_bytes([bytes[off], bytes[off+1], bytes[off+2], bytes[off+3]]);
        let u64_at = |off: usize| u64::from_le_bytes([bytes[off], bytes[off+1], bytes[off+2], bytes[off+3], bytes[off+4], bytes[off+5], bytes[off+6], bytes[off+7]]);
        Some(Self {
            ts_ns: u64_at(0),
            from_tgid: u32_at(8),
            from_tid: u32_at(12),
            to_pid: u32_at(16),
            to_tid: u32_at(20),
            code: u32_at(24),
            flags: u32_at(28),
            reply: bytes[32],
            kind: bytes[33],
        })
    }

    pub fn targets_frozen(&self) -> bool { self.kind & Self::KIND_FROZEN_TARGET != 0 }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Capability {
    Ready,
    Disabled(String),
}

/// 纯决策的能力检测，便于单测；由启动流程传入实际文件是否存在。
pub fn detect_capability(enabled: bool, dry_run: bool, mock_sysfs: bool, btf_present: bool, sched_ext_present: bool) -> Capability {
    if !enabled { return Capability::Disabled("ebpf.enabled=false".to_string()); }
    if dry_run { return Capability::Disabled("dry-run".to_string()); }
    if mock_sysfs { return Capability::Disabled("mock-sysfs".to_string()); }
    if !btf_present { return Capability::Disabled("missing /sys/kernel/btf/vmlinux".to_string()); }
    if !sched_ext_present { return Capability::Disabled("missing /sys/kernel/sched_ext/".to_string()); }
    Capability::Ready
}

#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct EbpfSyncReport {
    pub vip_desired: usize,
    pub vip_added: usize,
    pub vip_removed: usize,
    pub frozen_desired: usize,
    pub frozen_added: usize,
    pub frozen_removed: usize,
}

fn apply_set_delta<F>(
    applied: &mut BTreeSet<u32>,
    desired: &BTreeSet<u32>,
    mut apply: F,
) -> (usize, usize)
where
    F: FnMut(u32, bool) -> Result<(), String>,
{
    let mut added = 0usize;
    let mut removed = 0usize;
    let to_add: Vec<u32> = desired.difference(applied).copied().collect();
    for key in to_add {
        match apply(key, true) {
            Ok(()) => { applied.insert(key); added += 1; }
            Err(e) => eprintln!("[k90-optd] ebpf: map add {} failed: {}", key, e),
        }
    }
    let to_remove: Vec<u32> = applied.difference(desired).copied().collect();
    for key in to_remove {
        match apply(key, false) {
            Ok(()) => { applied.remove(&key); removed += 1; }
            Err(e) => eprintln!("[k90-optd] ebpf: map remove {} failed: {}", key, e),
        }
    }
    (added, removed)
}

fn vip_packages(ebpf: &EbpfConfig, screen_on: bool, foreground_pkg: &str) -> BTreeSet<String> {
    let mut pkgs = BTreeSet::new();
    if screen_on && !foreground_pkg.is_empty() { pkgs.insert(foreground_pkg.to_string()); }
    if ebpf.vip_include_ui {
        for p in &ebpf.ui_packages {
            if !p.is_empty() { pkgs.insert(p.clone()); }
        }
    }
    pkgs
}

fn parse_proc_status(text: &str) -> Option<(u32, u32)> {
    let mut tgid = None;
    let mut uid = None;
    for line in text.lines() {
        let mut parts = line.split_whitespace();
        let Some(key) = parts.next() else { continue; };
        let Some(val) = parts.next() else { continue; };
        match key {
            "Tgid:" => tgid = val.parse::<u32>().ok(),
            "Uid:" => uid = val.parse::<u32>().ok(),
            _ => {}
        }
    }
    Some((tgid?, uid?))
}

/// 扫描 /proc，把目标包（前台/UI）的进程 tgid 收集为 VIP 集合。
pub fn collect_vip_tgids(sys: &SysFs, cfg: &OptConfig, screen_on: bool, foreground_pkg: &str) -> BTreeSet<u32> {
    let mut out = BTreeSet::new();
    let targets = vip_packages(&cfg.ebpf, screen_on, foreground_pkg);
    if targets.is_empty() { return out; }
    let packages = read_packages(sys, &cfg.paths.packages_list);
    let mut uids = BTreeSet::new();
    for (uid, pkg) in &packages {
        if targets.contains(pkg) { uids.insert(*uid); }
    }
    if uids.is_empty() { return out; }
    let Ok(entries) = fs::read_dir(sys.host_path("/proc")) else { return out; };
    for entry in entries.flatten() {
        let name = entry.file_name();
        let name = name.to_string_lossy();
        if name.is_empty() || !name.chars().all(|c| c.is_ascii_digit()) { continue; }
        let Ok(status) = sys.read_trimmed(&format!("/proc/{}/status", name)) else { continue; };
        if let Some((tgid, uid)) = parse_proc_status(&status) {
            if tgid > 0 && uids.contains(&uid) { out.insert(tgid); }
        }
    }
    out
}

pub struct EbpfManager {
    cfg: OptConfig,
    sys: SysFs,
    scx: Option<scx::ScxAttachment>,
    binder: Option<binder::BinderAttachment>,
    events: Arc<Mutex<Vec<BinderEvent>>>,
    wake: Arc<AtomicBool>,
    scx_vip_applied: BTreeSet<u32>,
    binder_vip_applied: BTreeSet<u32>,
    binder_frozen_applied: BTreeSet<u32>,
    vip_cache: BTreeSet<u32>,
    vip_cache_packages: BTreeSet<String>,
    last_vip_scan_ms: Option<u64>,
    disabled_reason: Option<String>,
    scx_error: Option<String>,
    binder_error: Option<String>,
    events_seen: u64,
    thaws: u64,
    shutdown_done: bool,
}

impl EbpfManager {
    pub fn start(cfg: &OptConfig, sys: &SysFs, scx_object: &Path, binder_object: &Path) -> Self {
        let events = Arc::new(Mutex::new(Vec::new()));
        let wake = Arc::new(AtomicBool::new(false));
        let stop = Arc::new(AtomicBool::new(false));
        let mut manager = Self {
            cfg: cfg.clone(),
            sys: sys.clone(),
            scx: None,
            binder: None,
            events,
            wake,
            scx_vip_applied: BTreeSet::new(),
            binder_vip_applied: BTreeSet::new(),
            binder_frozen_applied: BTreeSet::new(),
            vip_cache: BTreeSet::new(),
            vip_cache_packages: BTreeSet::new(),
            last_vip_scan_ms: None,
            disabled_reason: None,
            scx_error: None,
            binder_error: None,
            events_seen: 0,
            thaws: 0,
            shutdown_done: false,
        };
        let mock = sys.root() != Path::new("/");
        let btf_present = sys.exists(&cfg.ebpf.btf_path);
        let sched_ext_present = sys.host_path(&cfg.ebpf.sched_ext_root).is_dir();
        let cap = detect_capability(cfg.ebpf.enabled, sys.dry_run(), mock, btf_present, sched_ext_present);
        if let Capability::Disabled(reason) = cap {
            eprintln!("[k90-optd] ebpf: disabled ({}), falling back to pure user-space engines", reason);
            manager.disabled_reason = Some(reason);
            return manager;
        }
        let btf_host = sys.host_path(&cfg.ebpf.btf_path);
        if scx_object.exists() {
            match scx::load(scx_object, &btf_host) {
                Ok(att) => {
                    manager.scx = Some(att);
                    eprintln!("[k90-optd] ebpf: loaded sched_ext struct_ops scx_sm8750 (vip_tgids ready)");
                }
                Err(e) => {
                    eprintln!("[k90-optd] ebpf: scx load failed, continuing without sched_ext: {}", e);
                    manager.scx_error = Some(e);
                }
            }
        } else {
            let e = format!("scx object missing: {}", scx_object.display());
            eprintln!("[k90-optd] ebpf: {}", e);
            manager.scx_error = Some(e);
        }
        if binder_object.exists() {
            match binder::BinderAttachment::load(binder_object, manager.events.clone(), manager.wake.clone(), stop.clone()) {
                Ok(att) => {
                    manager.binder = Some(att);
                    eprintln!("[k90-optd] ebpf: attached binder tracepoint + ringbuf consumer");
                }
                Err(e) => {
                    eprintln!("[k90-optd] ebpf: binder load failed, continuing without ringbuf: {}", e);
                    manager.binder_error = Some(e);
                }
            }
        } else {
            let e = format!("binder object missing: {}", binder_object.display());
            eprintln!("[k90-optd] ebpf: {}", e);
            manager.binder_error = Some(e);
        }
        manager
    }

    pub fn disabled_reason(&self) -> Option<&str> { self.disabled_reason.as_deref() }
    pub fn scx_error(&self) -> Option<&str> { self.scx_error.as_deref() }
    pub fn binder_error(&self) -> Option<&str> { self.binder_error.as_deref() }
    pub fn scx_loaded(&self) -> bool { self.scx.is_some() }
    pub fn binder_loaded(&self) -> bool { self.binder.is_some() }
    pub fn is_active(&self) -> bool { self.scx.is_some() || self.binder.is_some() }
    pub fn events_seen(&self) -> u64 { self.events_seen }
    pub fn thaws(&self) -> u64 { self.thaws }
    pub fn note_thaws(&mut self, n: usize) { self.thaws += n as u64; }
    pub fn wake_flag(&self) -> Arc<AtomicBool> { self.wake.clone() }

    pub fn take_events(&mut self) -> Vec<BinderEvent> {
        let mut guard = self.events.lock().unwrap_or_else(|e| e.into_inner());
        let out = std::mem::take(&mut *guard);
        self.wake.store(false, Ordering::SeqCst);
        self.events_seen += out.len() as u64;
        out
    }

    pub fn sync(
        &mut self,
        now_ms: u64,
        screen_on: bool,
        foreground_pkg: &str,
        frozen_tgids: &[u32],
    ) -> EbpfSyncReport {
        let mut report = EbpfSyncReport::default();
        if !self.is_active() { return report; }
        let packages = vip_packages(&self.cfg.ebpf, screen_on, foreground_pkg);
        let refresh = self.cfg.ebpf.vip_refresh_ms;
        let stale = self.last_vip_scan_ms.map(|t| now_ms.saturating_sub(t) >= refresh).unwrap_or(true);
        if packages != self.vip_cache_packages || stale || self.last_vip_scan_ms.is_none() {
            self.vip_cache = collect_vip_tgids(&self.sys, &self.cfg, screen_on, foreground_pkg);
            self.vip_cache_packages = packages;
            self.last_vip_scan_ms = Some(now_ms);
        }
        let desired_vip = self.vip_cache.clone();
        let desired_frozen: BTreeSet<u32> = frozen_tgids.iter().copied().collect();
        report.vip_desired = desired_vip.len();
        report.frozen_desired = desired_frozen.len();
        if self.scx.is_some() {
            let mut applied = std::mem::take(&mut self.scx_vip_applied);
            let (added, removed) = if let Some(scx) = self.scx.as_mut() {
                apply_set_delta(&mut applied, &desired_vip, |k, add| if add { scx.vip_insert(k) } else { scx.vip_remove(k) })
            } else { (0, 0) };
            self.scx_vip_applied = applied;
            report.vip_added += added;
            report.vip_removed += removed;
        }
        if self.binder.is_some() {
            let mut vip_applied = std::mem::take(&mut self.binder_vip_applied);
            let mut frozen_applied = std::mem::take(&mut self.binder_frozen_applied);
            let (vip_added, vip_removed) = if let Some(binder) = self.binder.as_mut() {
                apply_set_delta(&mut vip_applied, &desired_vip, |k, add| if add { binder.vip_insert(k) } else { binder.vip_remove(k) })
            } else { (0, 0) };
            let (frozen_added, frozen_removed) = if let Some(binder) = self.binder.as_mut() {
                apply_set_delta(&mut frozen_applied, &desired_frozen, |k, add| if add { binder.frozen_insert(k) } else { binder.frozen_remove(k) })
            } else { (0, 0) };
            self.binder_vip_applied = vip_applied;
            self.binder_frozen_applied = frozen_applied;
            report.vip_added += vip_added;
            report.vip_removed += vip_removed;
            report.frozen_added += frozen_added;
            report.frozen_removed += frozen_removed;
        }
        report
    }

    pub fn summary(&self) -> String {
        let state = if let Some(reason) = &self.disabled_reason {
            format!("disabled({})", reason)
        } else if self.is_active() { "active".to_string() } else { "degraded".to_string() };
        format!(
            "ebpf={} scx={} binder={} vip={} frozen={} ev={} thaw={}",
            state,
            if self.scx_loaded() { 1 } else { 0 },
            if self.binder_loaded() { 1 } else { 0 },
            self.vip_cache.len(),
            self.binder_frozen_applied.len(),
            self.events_seen,
            self.thaws,
        )
    }

    /// 严格按顺序清理：先卸载 struct_ops（内核回退 EEVDF），再停 ringbuf/卸载 binder。
    /// 调用方随后再执行 freezer 全量解冻。
    pub fn shutdown(&mut self) {
        if self.shutdown_done { return; }
        self.shutdown_done = true;
        if let Some(mut scx) = self.scx.take() {
            scx.unload();
            eprintln!("[k90-optd] ebpf: struct_ops unloaded (sched_ext falls back to EEVDF)");
        }
        if let Some(mut binder) = self.binder.take() {
            binder.shutdown();
        }
        self.scx_vip_applied.clear();
        self.binder_vip_applied.clear();
        self.binder_frozen_applied.clear();
        self.wake.store(false, Ordering::SeqCst);
    }
}

impl Drop for EbpfManager {
    fn drop(&mut self) { self.shutdown(); }
}

#[cfg(test)]
mod tests {
    use super::*;
    use k90_common::config::OptConfig;

    #[test]
    fn parses_binder_ringbuf_event() {
        let mut b = vec![0u8; 40];
        b[0..8].copy_from_slice(&123u64.to_le_bytes());
        b[8..12].copy_from_slice(&101u32.to_le_bytes());
        b[12..16].copy_from_slice(&102u32.to_le_bytes());
        b[16..20].copy_from_slice(&201u32.to_le_bytes());
        b[20..24].copy_from_slice(&202u32.to_le_bytes());
        b[24..28].copy_from_slice(&7u32.to_le_bytes());
        b[28..32].copy_from_slice(&1u32.to_le_bytes());
        b[32] = 0;
        b[33] = 3;
        let ev = BinderEvent::parse(&b).unwrap();
        assert_eq!(ev.ts_ns, 123);
        assert_eq!(ev.from_tgid, 101);
        assert_eq!(ev.to_pid, 201);
        assert_eq!(ev.code, 7);
        assert_eq!(ev.kind, 3);
        assert!(ev.targets_frozen());
        assert!(BinderEvent::parse(&b[..20]).is_none());
    }

    #[test]
    fn capability_degradation_reasons() {
        assert_eq!(detect_capability(false, false, false, true, true), Capability::Disabled("ebpf.enabled=false".into()));
        assert_eq!(detect_capability(true, true, false, true, true), Capability::Disabled("dry-run".into()));
        assert_eq!(detect_capability(true, false, true, true, true), Capability::Disabled("mock-sysfs".into()));
        assert!(matches!(detect_capability(true, false, false, false, true), Capability::Disabled(r) if r.contains("btf")));
        assert!(matches!(detect_capability(true, false, false, true, false), Capability::Disabled(r) if r.contains("sched_ext")));
        assert_eq!(detect_capability(true, false, false, true, true), Capability::Ready);
    }

    #[test]
    fn map_sync_delta_adds_and_removes_only_changes() {
        let mut applied = BTreeSet::from([1u32, 2]);
        let desired = BTreeSet::from([2u32, 3]);
        let mut added = Vec::new();
        let mut removed = Vec::new();
        let (a, r) = apply_set_delta(
            &mut applied,
            &desired,
            |k, add| { if add { added.push(k); } else { removed.push(k); } Ok(()) },
        );
        assert_eq!((a, r), (1, 1));
        assert_eq!(added, vec![3]);
        assert_eq!(removed, vec![1]);
        assert_eq!(applied, desired);
        // 失败不进入 applied，下一轮会重试。
        let mut applied = BTreeSet::new();
        let (a, _) = apply_set_delta(&mut applied, &BTreeSet::from([9u32]), |_, _| Err("boom".into()));
        assert_eq!(a, 0);
        assert!(applied.is_empty());
    }

    #[test]
    fn vip_scan_collects_foreground_and_ui_tgids() {
        let root = std::env::temp_dir().join(format!("k90-vip-{}-{}", std::process::id(), std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        std::fs::create_dir_all(root.join("data/system")).unwrap();
        std::fs::write(root.join("data/system/packages.list"), "com.example.game 10300 0 /data default\ncom.android.systemui 1000 1000 /system default\n").unwrap();
        for (pid, tgid, uid) in [(999u32, 999u32, 10300u32), (300, 300, 1000), (400, 400, 10400)] {
            let dir = root.join(format!("proc/{}", pid));
            std::fs::create_dir_all(&dir).unwrap();
            std::fs::write(dir.join("status"), format!("Name: x\nTgid:\t{}\nUid:\t{}\t{}\t{}\t{}\n", tgid, uid, uid, uid, uid)).unwrap();
        }
        let sys = SysFs::new(&root, false);
        let cfg = OptConfig::default();
        let vip = collect_vip_tgids(&sys, &cfg, true, "com.example.game");
        assert!(vip.contains(&999));
        assert!(vip.contains(&300));
        assert!(!vip.contains(&400));
        let vip_off = collect_vip_tgids(&sys, &cfg, false, "com.example.game");
        assert!(!vip_off.contains(&999));
        assert!(vip_off.contains(&300));
        std::fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn mock_sysfs_never_attempts_real_bpf() {
        let root = std::env::temp_dir().join(format!("k90-ebpf-mock-{}-{}", std::process::id(), std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        std::fs::create_dir_all(root.join("sys/kernel/btf")).unwrap();
        std::fs::write(root.join("sys/kernel/btf/vmlinux"), b"x").unwrap();
        std::fs::create_dir_all(root.join("sys/kernel/sched_ext")).unwrap();
        let mut cfg = OptConfig::default();
        cfg.ebpf.enabled = true;
        let sys = SysFs::new(&root, false);
        let mgr = EbpfManager::start(&cfg, &sys, Path::new("/nonexistent"), Path::new("/nonexistent"));
        assert!(mgr.disabled_reason().unwrap_or("").contains("mock-sysfs"));
        assert!(!mgr.is_active());
        std::fs::remove_dir_all(&root).unwrap();
    }
}
