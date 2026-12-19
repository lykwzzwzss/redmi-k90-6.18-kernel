//! Binder tracepoint + ringbuf 的 aya 用户态封装。
//! 只负责加载 binder_monitor.bpf.o、挂 tracepoint、后台线程异步消费 ringbuf、同步两张 tgid map。

use std::fs;
use std::path::Path;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::thread::{self, JoinHandle};
use std::time::Duration;

use aya::programs::TracePoint;
use aya::EbpfLoader;

use super::BinderEvent;

pub struct BinderAttachment {
    ebpf: aya::Ebpf,
    thread: Option<JoinHandle<()>>,
    stop: Arc<AtomicBool>,
}

impl BinderAttachment {
    pub fn load(
        path: &Path,
        events: Arc<Mutex<Vec<BinderEvent>>>,
        wake: Arc<AtomicBool>,
        stop: Arc<AtomicBool>,
    ) -> Result<Self, String> {
        let data = fs::read(path).map_err(|e| format!("read binder object {}: {}", path.display(), e))?;
        let mut ebpf = EbpfLoader::new().load(&data).map_err(|e| format!("load binder object: {}", e))?;
        {
            let program: &mut TracePoint = ebpf
                .program_mut("k90_binder_transaction")
                .ok_or_else(|| "binder object missing k90_binder_transaction".to_string())?
                .try_into()
                .map_err(|e| format!("binder program type: {}", e))?;
            program.attach("binder", "binder_transaction").map_err(|e| format!("attach binder tracepoint: {}", e))?;
        }
        let ring_map = ebpf.take_map("events").ok_or_else(|| "binder object missing events map".to_string())?;
        let mut ring = aya::maps::RingBuf::try_from(ring_map).map_err(|e| format!("ringbuf map: {}", e))?;
        let stop_for_thread = stop.clone();
        let handle = thread::Builder::new()
            .name("k90-ebpf-ringbuf".to_string())
            .spawn(move || {
                while !stop_for_thread.load(Ordering::Relaxed) {
                    let mut got = false;
                    while let Some(item) = ring.next() {
                        if let Some(ev) = BinderEvent::parse(&item) {
                            events.lock().unwrap_or_else(|e| e.into_inner()).push(ev);
                            got = true;
                        }
                    }
                    if got { wake.store(true, Ordering::SeqCst); }
                    thread::sleep(Duration::from_millis(20));
                }
            })
            .map_err(|e| format!("spawn ringbuf thread: {}", e))?;
        Ok(Self { ebpf, thread: Some(handle), stop })
    }

    fn update_map(&mut self, map_name: &str, key: u32) -> Result<(), String> {
        let map = self.ebpf.map_mut(map_name).ok_or_else(|| format!("missing map {}", map_name))?;
        let mut hm: aya::maps::HashMap<_, u32, u32> = aya::maps::HashMap::try_from(map)
            .map_err(|e| format!("map {} type: {}", map_name, e))?;
        hm.insert(&key, &1u32, 0).map_err(|e| format!("map {} insert {}: {}", map_name, key, e))
    }

    fn remove_map(&mut self, map_name: &str, key: u32) -> Result<(), String> {
        let map = self.ebpf.map_mut(map_name).ok_or_else(|| format!("missing map {}", map_name))?;
        let mut hm: aya::maps::HashMap<_, u32, u32> = aya::maps::HashMap::try_from(map)
            .map_err(|e| format!("map {} type: {}", map_name, e))?;
        hm.remove(&key).map_err(|e| format!("map {} remove {}: {}", map_name, key, e))
    }

    pub fn vip_insert(&mut self, tgid: u32) -> Result<(), String> { self.update_map("vip_tgids", tgid) }
    pub fn vip_remove(&mut self, tgid: u32) -> Result<(), String> { self.remove_map("vip_tgids", tgid) }
    pub fn frozen_insert(&mut self, tgid: u32) -> Result<(), String> { self.update_map("frozen_tgids", tgid) }
    pub fn frozen_remove(&mut self, tgid: u32) -> Result<(), String> { self.remove_map("frozen_tgids", tgid) }

    /// 停止后台 ringbuf 消费线程；binder 程序/链接在对象 drop 时由 aya 卸载。
    pub fn shutdown(&mut self) {
        self.stop.store(true, Ordering::SeqCst);
        if let Some(handle) = self.thread.take() {
            let _ = handle.join();
        }
    }
}

impl Drop for BinderAttachment {
    fn drop(&mut self) { self.shutdown(); }
}
