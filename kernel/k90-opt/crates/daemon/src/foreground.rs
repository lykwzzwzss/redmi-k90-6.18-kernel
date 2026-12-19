//! 屏幕亮灭与前台包名探测（基于 cgroup top-app + packages.list）。
//!
//! 探测不到前台时保守地保持"屏幕亮"语义，Freezer 在屏幕亮且前台未知时不会冻结任何应用。

use std::fs;
use std::path::Path;

use k90_common::config::OptConfig;
use k90_common::sysfs::SysFs;

use crate::packages::read_packages;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ForegroundInfo {
    pub screen_on: bool,
    pub package: String,
    pub uid: Option<u32>,
}

pub fn screen_is_on(sys: &SysFs, brightness_path: &str) -> bool {
    match sys.read_i64(brightness_path) {
        Ok(v) => v > 0,
        Err(_) => true,
    }
}

fn has_pid_child(path: &Path) -> bool {
    match fs::read_dir(path) {
        Ok(entries) => entries.flatten().any(|e| {
            e.file_name().to_string_lossy().starts_with("pid_")
                && e.file_type().map(|t| t.is_dir()).unwrap_or(false)
        }),
        Err(_) => false,
    }
}

fn find_uid_in_tree(path: &Path, depth: usize) -> Option<u32> {
    if depth > 4 {
        return None;
    }
    let entries = fs::read_dir(path).ok()?;
    for entry in entries.flatten() {
        if !entry.file_type().map(|t| t.is_dir()).unwrap_or(false) {
            continue;
        }
        let name = entry.file_name().to_string_lossy().to_string();
        let child = entry.path();
        if let Some(uid_text) = name.strip_prefix("uid_") {
            if let Ok(uid) = uid_text.parse::<u32>() {
                if has_pid_child(&child) {
                    return Some(uid);
                }
            }
        }
        if let Some(uid) = find_uid_in_tree(&child, depth + 1) {
            return Some(uid);
        }
    }
    None
}

fn find_any_procs_file(path: &Path, depth: usize) -> Option<std::path::PathBuf> {
    if depth > 4 {
        return None;
    }
    if let Ok(entries) = fs::read_dir(path) {
        for entry in entries.flatten() {
            if !entry.file_type().map(|t| t.is_dir()).unwrap_or(false) {
                continue;
            }
            if let Some(found) = find_any_procs_file(&entry.path(), depth + 1) {
                return Some(found);
            }
        }
    }
    let procs = path.join("cgroup.procs");
    if procs.exists() {
        return Some(procs);
    }
    None
}

fn uid_from_proc(sys: &SysFs, pid: u32) -> Option<u32> {
    let text = sys.read_trimmed(&format!("/proc/{}/status", pid)).ok()?;
    for line in text.lines() {
        if let Some(rest) = line.strip_prefix("Uid:") {
            return rest.split_whitespace().next().and_then(|v| v.parse::<u32>().ok());
        }
    }
    None
}

fn detect_uid(sys: &SysFs, cfg: &OptConfig) -> Option<u32> {
    let top_app = format!("{}/top-app", cfg.paths.cgroup_root);
    let host = sys.host_path(&top_app);
    if !host.is_dir() {
        return None;
    }
    if let Some(uid) = find_uid_in_tree(&host, 0) {
        return Some(uid);
    }
    // top-app 自身为叶子 cgroup 时读取 cgroup.procs 中的 pid 再反查 /proc/<pid>/status
    if let Some(procs) = find_any_procs_file(&host, 0) {
        if let Ok(text) = fs::read_to_string(procs) {
            let pid = text.split_whitespace().next().and_then(|v| v.parse::<u32>().ok())?;
            return uid_from_proc(sys, pid);
        }
    }
    None
}

pub fn detect(sys: &SysFs, cfg: &OptConfig) -> ForegroundInfo {
    let screen_on = screen_is_on(sys, &cfg.paths.screen_brightness);
    let packages = read_packages(sys, &cfg.paths.packages_list);
    let uid = detect_uid(sys, cfg);
    let package = uid.and_then(|u| packages.get(&u).cloned()).unwrap_or_default();
    ForegroundInfo {
        screen_on,
        package,
        uid,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn detects_screen_and_top_app() {
        let root = std::env::temp_dir().join(format!(
            "k90-fg-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let top_app = root.join("sys/fs/cgroup/top-app/uid_10200/pid_999");
        fs::create_dir_all(&top_app).unwrap();
        fs::write(top_app.join("cgroup.procs"), "999\n").unwrap();
        let data = root.join("data/system");
        fs::create_dir_all(&data).unwrap();
        fs::write(
            data.join("packages.list"),
            "com.example.game 10200 0 /data/user/0/com.example.game default\n",
        )
        .unwrap();
        let leds = root.join("sys/class/leds/lcd-backlight");
        fs::create_dir_all(&leds).unwrap();
        fs::write(leds.join("brightness"), "120\n").unwrap();
        let sys = SysFs::new(&root, false);
        let cfg = OptConfig::default();
        let info = detect(&sys, &cfg);
        assert!(info.screen_on);
        assert_eq!(info.package, "com.example.game");
        assert_eq!(info.uid, Some(10200));
        fs::write(leds.join("brightness"), "0\n").unwrap();
        let info = detect(&sys, &cfg);
        assert!(!info.screen_on);
        std::fs::remove_dir_all(&root).unwrap();
    }
}
