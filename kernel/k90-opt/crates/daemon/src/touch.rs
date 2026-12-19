//! 触控事件监听（/dev/input/event*，非阻塞 evdev 读取）。
//!
//! 任何一次触摸按下都会更新共享的 last_touch_ms，调度引擎据此在 touch_boost_ms
//! 窗口内抬升 top-app 的 uclamp.min。离线环境没有 /dev/input 时自动跳过。

use std::fs::{self, File, OpenOptions};
use std::io::Read;
use std::os::unix::fs::OpenOptionsExt;
use std::path::Path;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Arc;
use std::thread::{self, JoinHandle};
use std::time::Duration;

use crate::clock::Clock;

const O_NONBLOCK: i32 = 0o4000;
const EV_KEY: u16 = 1;
const EV_ABS: u16 = 3;
const BTN_TOUCH: u16 = 0x14a;
const BTN_TOOL_FINGER: u16 = 0x145;
const ABS_MT_TRACKING_ID: u16 = 0x39;

pub struct TouchState {
    clock: Clock,
    last_touch_ms: AtomicU64,
}

impl TouchState {
    pub fn new(clock: Clock) -> Arc<Self> {
        Arc::new(Self {
            clock,
            last_touch_ms: AtomicU64::new(0),
        })
    }

    pub fn mark_touch(&self) {
        self.last_touch_ms.store(self.clock.now_ms(), Ordering::Relaxed);
    }

    pub fn last_touch_ms(&self) -> u64 {
        self.last_touch_ms.load(Ordering::Relaxed)
    }
}

/// 解析一条 24 字节 input_event（aarch64/x86_64 64 位 timeval 布局）。
fn is_touch_event(event: &[u8]) -> bool {
    if event.len() < 24 {
        return false;
    }
    let ev_type = u16::from_le_bytes([event[16], event[17]]);
    let code = u16::from_le_bytes([event[18], event[19]]);
    let value = i32::from_le_bytes([event[20], event[21], event[22], event[23]]);
    (ev_type == EV_KEY && (code == BTN_TOUCH || code == BTN_TOOL_FINGER) && value == 1)
        || (ev_type == EV_ABS && code == ABS_MT_TRACKING_ID && value >= 0)
}

fn open_devices(input_dir: &Path) -> Vec<File> {
    let mut files = Vec::new();
    if let Ok(entries) = fs::read_dir(input_dir) {
        for entry in entries.flatten() {
            let name = entry.file_name().to_string_lossy().to_string();
            if !name.starts_with("event") {
                continue;
            }
            if let Ok(file) = OpenOptions::new()
                .read(true)
                .custom_flags(O_NONBLOCK)
                .open(entry.path())
            {
                files.push(file);
            }
        }
    }
    files
}

/// 启动触控监听线程。input_dir 为已经映射到真实文件系统的路径。
pub fn spawn_watcher(state: Arc<TouchState>, input_dir: &Path) -> Option<JoinHandle<()>> {
    let files = open_devices(input_dir);
    if files.is_empty() {
        return None;
    }
    Some(thread::spawn(move || {
        let mut files = files;
        let mut buf = [0u8; 24 * 64];
        loop {
            for file in files.iter_mut() {
                loop {
                    match file.read(&mut buf) {
                        Ok(0) => break,
                        Ok(n) => {
                            for event in buf[..n].chunks_exact(24) {
                                if is_touch_event(event) {
                                    state.mark_touch();
                                }
                            }
                        }
                        Err(e) if e.kind() == std::io::ErrorKind::WouldBlock => break,
                        Err(_) => break,
                    }
                }
            }
            thread::sleep(Duration::from_millis(20));
        }
    }))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_touch_event_bytes() {
        let mut ev = [0u8; 24];
        ev[16..18].copy_from_slice(&EV_KEY.to_le_bytes());
        ev[18..20].copy_from_slice(&BTN_TOUCH.to_le_bytes());
        ev[20..24].copy_from_slice(&1i32.to_le_bytes());
        assert!(is_touch_event(&ev));
        let mut abs_ev = [0u8; 24];
        abs_ev[16..18].copy_from_slice(&EV_ABS.to_le_bytes());
        abs_ev[18..20].copy_from_slice(&ABS_MT_TRACKING_ID.to_le_bytes());
        abs_ev[20..24].copy_from_slice(&5i32.to_le_bytes());
        assert!(is_touch_event(&abs_ev));
        let mut release = abs_ev;
        release[20..24].copy_from_slice(&(-1i32).to_le_bytes());
        assert!(!is_touch_event(&release));
        assert!(!is_touch_event(&[0u8; 8]));
    }
}
