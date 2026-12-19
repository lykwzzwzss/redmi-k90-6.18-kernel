//! 安全的 sysfs / procfs / cgroup v2 读写封装。
//!
//! 所有路径都以"逻辑绝对路径"（如 /sys/class/thermal/thermal_zone0/temp）描述，
//! 通过 SysFs.root 映射到真实根目录或 --mock-sysfs 指定的离线仿真目录。
//! 写入前必须确认目标文件已存在，绝不自动创建内核节点。

use std::collections::HashMap;
use std::fs::OpenOptions;
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};

/// 一次拟执行或已执行的写入动作，供 dry-run 审计与测试断言。
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct WriteAction {
    pub path: String,
    pub value: String,
    pub dry_run: bool,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum WriteResult {
    Written,
    Unchanged,
    DryRun,
    Missing,
}

#[derive(Clone)]
pub struct SysFs {
    root: Arc<PathBuf>,
    dry_run: bool,
    actions: Arc<Mutex<Vec<WriteAction>>>,
    cache: Arc<Mutex<HashMap<String, String>>>,
}

impl SysFs {
    pub fn new(root: impl Into<PathBuf>, dry_run: bool) -> Self {
        Self {
            root: Arc::new(root.into()),
            dry_run,
            actions: Arc::new(Mutex::new(Vec::new())),
            cache: Arc::new(Mutex::new(HashMap::new())),
        }
    }

    pub fn dry_run(&self) -> bool {
        self.dry_run
    }

    pub fn root(&self) -> &Path {
        self.root.as_path()
    }

    /// 将逻辑绝对路径映射到宿主/mock 根目录下的实际路径。
    pub fn host_path(&self, logical: &str) -> PathBuf {
        if self.root.as_path() == Path::new("/") {
            PathBuf::from(logical)
        } else {
            self.root.join(logical.trim_start_matches('/'))
        }
    }

    pub fn exists(&self, logical: &str) -> bool {
        self.host_path(logical).exists()
    }

    pub fn read_trimmed(&self, logical: &str) -> io::Result<String> {
        Ok(std::fs::read_to_string(self.host_path(logical))?.trim().to_string())
    }

    pub fn read_f32(&self, logical: &str) -> io::Result<f32> {
        self.read_trimmed(logical)?
            .parse::<f32>()
            .map_err(|e| io::Error::new(io::ErrorKind::InvalidData, e))
    }

    pub fn read_i64(&self, logical: &str) -> io::Result<i64> {
        self.read_trimmed(logical)?
            .parse::<i64>()
            .map_err(|e| io::Error::new(io::ErrorKind::InvalidData, e))
    }

    pub fn read_i32(&self, logical: &str) -> io::Result<i32> {
        self.read_trimmed(logical)?
            .parse::<i32>()
            .map_err(|e| io::Error::new(io::ErrorKind::InvalidData, e))
    }

    /// 直接写入（每次调用都会真正写一次），用于 memory.reclaim / cgroup.freeze 等专用文件。
    /// memory.reclaim 需要重复写入才能持续触发回收，因此这里绝不能按相同值去重。
    pub fn write(&self, logical: &str, value: &str) -> io::Result<WriteResult> {
        let host = self.host_path(logical);
        if !host.exists() {
            return Ok(WriteResult::Missing);
        }
        if self.dry_run {
            self.record(logical, value, true);
            self.cache
                .lock()
                .unwrap()
                .insert(logical.to_string(), value.to_string());
            eprintln!("[k90-optd][dry-run] write {} <- {}", logical, value.trim());
            return Ok(WriteResult::DryRun);
        }
        // 真实 sysfs 不支持 truncate，写入偏移 0 即可；mock 普通文件则截断，模拟内核文件的读写一致性。
        let is_mock = self.root.as_path() != Path::new("/");
        let mut options = OpenOptions::new();
        options.write(true).truncate(is_mock);
        let mut file = options.open(&host)?;
        file.write_all(value.as_bytes())?;
        self.record(logical, value, false);
        self.cache
            .lock()
            .unwrap()
            .insert(logical.to_string(), value.to_string());
        Ok(WriteResult::Written)
    }

    /// 先读回当前值，仅在不同的时候写入，避免对 sysfs 做无意义重复写。
    /// dry-run 下用写入目标缓存模拟"已经写过"，避免每轮重复打印同一调优动作。
    pub fn write_if_changed(&self, logical: &str, value: &str) -> io::Result<WriteResult> {
        let host = self.host_path(logical);
        if !host.exists() {
            return Ok(WriteResult::Missing);
        }
        if self.dry_run {
            let same = self
                .cache
                .lock()
                .unwrap()
                .get(logical)
                .map(|v| v.trim() == value.trim())
                .unwrap_or(false);
            if same {
                return Ok(WriteResult::Unchanged);
            }
            return self.write(logical, value);
        }
        if let Ok(current) = self.read_trimmed(logical) {
            if current == value.trim() {
                self.cache
                    .lock()
                    .unwrap()
                    .insert(logical.to_string(), value.to_string());
                return Ok(WriteResult::Unchanged);
            }
        }
        self.write(logical, value)
    }

    fn record(&self, path: &str, value: &str, dry_run: bool) {
        let mut actions = self.actions.lock().unwrap();
        if actions.last().map(|a| a.path == path && a.value == value.trim()).unwrap_or(false) {
            return;
        }
        actions.push(WriteAction {
            path: path.to_string(),
            value: value.trim().to_string(),
            dry_run,
        });
    }

    pub fn actions(&self) -> Vec<WriteAction> {
        self.actions.lock().unwrap().clone()
    }

    pub fn take_actions(&self) -> Vec<WriteAction> {
        std::mem::take(&mut *self.actions.lock().unwrap())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp_root(name: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!(
            "k90-sysfs-{}-{}-{}",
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

    #[test]
    fn read_write_and_dedup() {
        let root = temp_root("rw");
        let file = root.join("sys/test/value");
        std::fs::create_dir_all(file.parent().unwrap()).unwrap();
        std::fs::write(&file, "10\n").unwrap();
        let sys = SysFs::new(&root, false);
        assert_eq!(sys.read_i32("/sys/test/value").unwrap(), 10);
        assert_eq!(sys.write_if_changed("/sys/test/value", "20").unwrap(), WriteResult::Written);
        assert_eq!(sys.read_trimmed("/sys/test/value").unwrap(), "20");
        assert_eq!(sys.write_if_changed("/sys/test/value", "20").unwrap(), WriteResult::Unchanged);
        assert_eq!(sys.write("/sys/test/absent", "1").unwrap(), WriteResult::Missing);
    }

    #[test]
    fn dry_run_never_touches_files() {
        let root = temp_root("dry");
        let file = root.join("sys/test/value");
        std::fs::create_dir_all(file.parent().unwrap()).unwrap();
        std::fs::write(&file, "10\n").unwrap();
        let sys = SysFs::new(&root, true);
        assert_eq!(sys.write_if_changed("/sys/test/value", "20").unwrap(), WriteResult::DryRun);
        assert_eq!(std::fs::read_to_string(&file).unwrap(), "10\n");
        let actions = sys.actions();
        assert_eq!(actions.len(), 1);
        assert!(actions[0].dry_run);
        // 第二次相同目标值在 dry-run 下也被缓存去重
        assert_eq!(sys.write_if_changed("/sys/test/value", "20").unwrap(), WriteResult::Unchanged);
        std::fs::remove_dir_all(root).unwrap();
    }
}
