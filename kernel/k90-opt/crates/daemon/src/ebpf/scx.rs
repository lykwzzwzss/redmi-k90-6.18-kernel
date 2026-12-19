//! 纯 Rust 的 sched_ext struct_ops 加载器。
//! aya-obj 负责 ELF/BTF/CO-RE 重定位；程序以 BPF_PROG_TYPE_STRUCT_OPS 原始 bpf(2) 加载，
//! kfunc extern 调用按内核 BTF FUNC ID 补丁；struct_ops map 走传统注册路径（非 BPF_F_LINK），
//! map delete/close 时内核 unreg 并自动回退 EEVDF。不依赖 libbpf/C 库。

use std::collections::HashSet;
use std::fs;
use std::io;
use std::os::fd::{AsRawFd, FromRawFd, OwnedFd};
use std::path::Path;
use std::thread;
use std::time::Duration;

use aya_obj::btf::{Btf, BtfKind};
use aya_obj::generated::{bpf_attr, bpf_cmd, bpf_map_type, bpf_prog_type, BPF_F_SLEEPABLE};
use aya_obj::Object;
use object::{Object as _, ObjectSection as _, ObjectSymbol as _, RelocationTarget};

use super::btf::RawBtf;

const BPF_CALL_INSN: u8 = 0x85;
const BPF_PSEUDO_KFUNC_CALL: u32 = 2;

pub struct ScxAttachment {
    struct_ops_map: Option<OwnedFd>,
    program_fds: Vec<OwnedFd>,
    bss_fd: Option<OwnedFd>,
    vip_fd: Option<OwnedFd>,
    unloaded: bool,
}

impl ScxAttachment {
    pub fn vip_insert(&self, tgid: u32) -> Result<(), String> {
        let fd = self.vip_fd.as_ref().ok_or_else(|| "vip_tgids map closed".to_string())?;
        raw_map_update_u32(fd.as_raw_fd(), tgid, 1).map_err(|e| format!("vip_tgids update: {}", e))
    }

    pub fn vip_remove(&self, tgid: u32) -> Result<(), String> {
        let fd = self.vip_fd.as_ref().ok_or_else(|| "vip_tgids map closed".to_string())?;
        match raw_map_delete_u32(fd.as_raw_fd(), tgid) {
            Ok(()) => Ok(()),
            Err(e) if e.raw_os_error() == Some(libc::ENOENT) => Ok(()),
            Err(e) => Err(format!("vip_tgids delete: {}", e)),
        }
    }

    pub fn unload(&mut self) {
        if self.unloaded { return; }
        self.unloaded = true;
        if let Some(fd) = self.struct_ops_map.take() {
            let raw = fd.as_raw_fd();
            let mut last_err = None;
            for _ in 0..20 {
                match raw_map_delete_u32(raw, 0) {
                    Ok(()) => { last_err = None; break; }
                    Err(e) if e.raw_os_error() == Some(libc::ENOENT) => { last_err = None; break; }
                    Err(e) => { last_err = Some(e); thread::sleep(Duration::from_millis(10)); }
                }
            }
            if let Some(e) = last_err {
                eprintln!("[k90-optd] ebpf: struct_ops map delete failed: {}", e);
            }
            drop(fd);
        }
        self.program_fds.clear();
        self.bss_fd.take();
        self.vip_fd.take();
    }
}

impl Drop for ScxAttachment {
    fn drop(&mut self) { self.unload(); }
}

fn sys_bpf(cmd: bpf_cmd, attr: &mut bpf_attr) -> io::Result<i64> {
    let ret = unsafe { libc::syscall(libc::SYS_bpf, cmd as u32 as libc::c_long, attr as *mut bpf_attr, std::mem::size_of::<bpf_attr>() as libc::c_ulong) };
    if ret < 0 { Err(io::Error::last_os_error()) } else { Ok(ret) }
}

fn write_name(dst: &mut [std::ffi::c_char; 16], name: &str) {
    for (i, b) in name.as_bytes().iter().take(15).enumerate() { dst[i] = *b as std::ffi::c_char; }
}

fn create_map(map_type: u32, key_size: u32, value_size: u32, max_entries: u32, map_flags: u32, name: &str, wrapper_btf_id: Option<u32>) -> io::Result<OwnedFd> {
    let mut attr: bpf_attr = unsafe { std::mem::zeroed() };
    let u = unsafe { &mut attr.__bindgen_anon_1 };
    u.map_type = map_type;
    u.key_size = key_size;
    u.value_size = value_size;
    u.max_entries = max_entries;
    u.map_flags = map_flags;
    write_name(&mut u.map_name, name);
    if let Some(id) = wrapper_btf_id { u.btf_vmlinux_value_type_id = id; }
    let fd = sys_bpf(bpf_cmd::BPF_MAP_CREATE, &mut attr)?;
    Ok(unsafe { OwnedFd::from_raw_fd(fd as i32) })
}

fn map_create_from_obj(map: &aya_obj::Map, name: &str, fallback_type: u32) -> io::Result<OwnedFd> {
    let ty = if map.map_type() == 0 { fallback_type } else { map.map_type() };
    create_map(ty, map.key_size(), map.value_size(), map.max_entries(), map.map_flags(), name, None)
}

fn raw_map_update_u32(fd: i32, key: u32, value: u32) -> io::Result<()> {
    let mut attr: bpf_attr = unsafe { std::mem::zeroed() };
    let u = unsafe { &mut attr.__bindgen_anon_2 };
    u.map_fd = fd as u32;
    u.key = (&key as *const u32) as u64;
    u.__bindgen_anon_1.value = (&value as *const u32) as u64;
    u.flags = 0;
    sys_bpf(bpf_cmd::BPF_MAP_UPDATE_ELEM, &mut attr).map(|_| ())
}

fn raw_map_delete_u32(fd: i32, key: u32) -> io::Result<()> {
    let mut attr: bpf_attr = unsafe { std::mem::zeroed() };
    let u = unsafe { &mut attr.__bindgen_anon_2 };
    u.map_fd = fd as u32;
    u.key = (&key as *const u32) as u64;
    sys_bpf(bpf_cmd::BPF_MAP_DELETE_ELEM, &mut attr).map(|_| ())
}

fn raw_map_update_bytes(fd: i32, key: u32, value: &[u8]) -> io::Result<()> {
    let mut attr: bpf_attr = unsafe { std::mem::zeroed() };
    let u = unsafe { &mut attr.__bindgen_anon_2 };
    u.map_fd = fd as u32;
    u.key = (&key as *const u32) as u64;
    u.__bindgen_anon_1.value = value.as_ptr() as u64;
    u.flags = 0;
    sys_bpf(bpf_cmd::BPF_MAP_UPDATE_ELEM, &mut attr).map(|_| ())
}

fn load_program(expected_attach_type: u32, attach_btf_id: u32, flags: u32, name: &str, insns: &[aya_obj::generated::bpf_insn], license: &std::ffi::CStr) -> Result<OwnedFd, String> {
    let mut attr: bpf_attr = unsafe { std::mem::zeroed() };
    let u = unsafe { &mut attr.__bindgen_anon_3 };
    u.prog_type = bpf_prog_type::BPF_PROG_TYPE_STRUCT_OPS as u32;
    u.insn_cnt = insns.len() as u32;
    u.insns = insns.as_ptr() as u64;
    u.license = license.as_ptr() as u64;
    u.expected_attach_type = expected_attach_type;
    u.attach_btf_id = attach_btf_id;
    u.prog_flags = flags;
    write_name(&mut u.prog_name, name);
    let mut log = vec![0u8; 128 * 1024];
    u.log_level = 1;
    u.log_size = log.len() as u32;
    u.log_buf = log.as_mut_ptr() as u64;
    match sys_bpf(bpf_cmd::BPF_PROG_LOAD, &mut attr) {
        Ok(fd) => Ok(unsafe { OwnedFd::from_raw_fd(fd as i32) }),
        Err(e) => {
            let end = log.iter().position(|b| *b == 0).unwrap_or(log.len());
            Err(format!("BPF_PROG_LOAD {} failed: {}; verifier: {}", name, e, String::from_utf8_lossy(&log[..end]).trim()))
        }
    }
}

fn patch_section_names(raw: &[u8]) -> Vec<u8> {
    let mut out = raw.to_vec();
    for (needle, repl) in [(&b"struct_ops.s/"[..], &b"uprobe.multi/"[..]), (&b"struct_ops/"[..], &b"tracepoint/"[..])] {
        let mut i = 0;
        while i + needle.len() <= out.len() {
            if &out[i..i + needle.len()] == needle {
                out[i..i + needle.len()].copy_from_slice(repl);
                i += needle.len();
            } else { i += 1; }
        }
    }
    out
}

fn read_target_btf(path: &Path) -> Result<(RawBtf, Btf), String> {
    let data = fs::read(path).map_err(|e| format!("read BTF {}: {}", path.display(), e))?;
    let btf_bytes = if data.starts_with(b"\x7fELF") {
        let file = object::File::parse(data.as_slice()).map_err(|e| format!("parse vmlinux ELF: {}", e))?;
        file.section_by_name(".BTF").ok_or_else(|| "vmlinux ELF has no .BTF".to_string())?.data().map_err(|e| format!("read .BTF: {}", e))?.to_vec()
    } else { data };
    let raw = RawBtf::parse(&btf_bytes).map_err(|e| format!("parse target BTF: {}", e))?;
    let btf = Btf::parse(&btf_bytes, object::Endianness::Little).map_err(|e| format!("aya-obj target BTF: {}", e))?;
    Ok((raw, btf))
}

fn layout(struct_: &super::btf::RawType) -> Vec<(String, u32)> {
    struct_.members.iter().map(|m| (m.name.clone(), m.bit_offset)).collect()
}

/// 加载 scx_sm8750.bpf.o；失败时调用方降级为纯用户态。
pub fn load(object_path: &Path, btf_path: &Path) -> Result<ScxAttachment, String> {
    let raw = fs::read(object_path).map_err(|e| format!("read scx object {}: {}", object_path.display(), e))?;
    let elf = object::File::parse(raw.as_slice()).map_err(|e| format!("parse scx ELF: {}", e))?;
    let (target_raw, target_btf) = read_target_btf(btf_path)?;
    let local_bbox = elf.section_by_name(".BTF").ok_or_else(|| "scx object has no .BTF".to_string())?.data().map_err(|e| format!("read object .BTF: {}", e))?;
    let local_raw = RawBtf::parse(local_bbox).map_err(|e| format!("parse object BTF: {}", e))?;
    let (_ops_id, local_ops) = local_raw.struct_by_name("sched_ext_ops").ok_or_else(|| "object BTF missing sched_ext_ops".to_string())?;
    let (target_ops_id, target_ops) = target_raw.struct_by_name("sched_ext_ops").ok_or_else(|| "kernel BTF missing sched_ext_ops".to_string())?;
    if target_ops.size_type != local_ops.size_type || layout(local_ops) != layout(target_ops) {
        return Err(format!("sched_ext_ops layout mismatch (object {} / kernel {}); rebuild eBPF", local_ops.size_type, target_ops.size_type));
    }
    let (wrapper_id, wrapper) = target_raw.struct_by_name("bpf_struct_ops_sched_ext_ops").ok_or_else(|| "kernel BTF missing bpf_struct_ops_sched_ext_ops".to_string())?;
    let data_member = wrapper.members.iter().find(|m| m.name == "data").ok_or_else(|| "struct_ops wrapper missing data".to_string())?;
    if data_member.bit_offset % 8 != 0 { return Err("struct_ops wrapper data not byte aligned".to_string()); }
    let data_off = (data_member.bit_offset / 8) as usize;
    let wrapper_size = wrapper.size_type as usize;
    if data_off + local_ops.size_type as usize > wrapper_size { return Err("struct_ops wrapper too small".to_string()); }

    let link_section = elf.section_by_name(".struct_ops.link").ok_or_else(|| "scx object missing .struct_ops.link".to_string())?;
    let link_data = link_section.data().map_err(|e| format!("read .struct_ops.link: {}", e))?.to_vec();
    if link_data.len() != local_ops.size_type as usize { return Err(".struct_ops.link size mismatch".to_string()); }

    let mut obj = Object::parse(&patch_section_names(&raw)).map_err(|e| format!("parse scx object: {}", e))?;
    obj.relocate_btf(&target_btf).map_err(|e| format!("CO-RE relocation: {}", e))?;

    let mut program_members: Vec<(String, u32, u32, bool)> = Vec::new();
    for (off, rel) in link_section.relocations() {
        let RelocationTarget::Symbol(sym_idx) = rel.target() else { continue; };
        let sym = elf.symbol_by_index(sym_idx).map_err(|e| format!("struct_ops reloc symbol: {}", e))?;
        let name = sym.name().map_err(|e| format!("struct_ops reloc symbol name: {}", e))?.to_string();
        if name.is_empty() { continue; }
        let local_member = local_ops.members.iter().position(|m| (m.bit_offset / 8) as u64 == off).ok_or_else(|| format!("no sched_ext_ops member at byte {}", off))?;
        let member_name = local_ops.members[local_member].name.clone();
        let target_member = target_ops.members.iter().position(|m| m.name == member_name).ok_or_else(|| format!("kernel sched_ext_ops missing {}", member_name))?;
        let prog = obj.programs.get(&name).ok_or_else(|| format!("program {} missing in object", name))?;
        let sec_name = elf.section_by_index(object::SectionIndex(prog.section_index)).ok().and_then(|s| s.name().ok()).unwrap_or("");
        let sleepable = sec_name.starts_with(".struct_ops.s/");
        program_members.push((name, off as u32, target_member as u32, sleepable));
    }
    if program_members.is_empty() { return Err("no struct_ops callbacks found".to_string()); }

    let bss_map = obj.maps.get(".bss").cloned().ok_or_else(|| "scx object missing .bss map".to_string())?;
    let vip_map = obj.maps.get("vip_tgids").cloned().ok_or_else(|| "scx object missing vip_tgids map".to_string())?;
    let bss_fd = map_create_from_obj(&bss_map, "k90_bss", 2).map_err(|e| format!("create .bss map: {}", e))?;
    let vip_fd = map_create_from_obj(&vip_map, "vip_tgids", 1).map_err(|e| format!("create vip_tgids map: {}", e))?;
    let text_sections: HashSet<usize> = obj.functions.keys().map(|(s, _)| *s).collect();
    obj.relocate_maps([("vip_tgids", vip_fd.as_raw_fd(), &vip_map), (".bss", bss_fd.as_raw_fd(), &bss_map)].into_iter(), &text_sections).map_err(|e| format!("map relocation: {}", e))?;

    let program_keys: Vec<((usize, u64), usize)> = obj.programs.values().map(|p| (p.function_key(), p.section_index)).collect();
    for (func_key, section_index) in &program_keys {
        let Some(section) = elf.section_by_index(object::SectionIndex(*section_index)).ok() else { continue; };
        for (off, rel) in section.relocations() {
            let RelocationTarget::Symbol(sym_idx) = rel.target() else { continue; };
            let sym = elf.symbol_by_index(sym_idx).map_err(|e| format!("program reloc symbol: {}", e))?;
            let sname = sym.name().unwrap_or("");
            if sname.is_empty() { continue; }
            let Ok(id) = target_btf.id_by_type_name_kind(sname, BtfKind::Func) else { continue; };
            let func = obj.functions.get_mut(func_key).ok_or_else(|| "missing function".to_string())?;
            let idx = ((off as usize) - (func.address as usize)) / 8;
            if idx >= func.instructions.len() { return Err("relocation offset out of range".to_string()); }
            let ins = &mut func.instructions[idx];
            if ins.code == BPF_CALL_INSN { ins.set_src_reg(BPF_PSEUDO_KFUNC_CALL as u8); ins.imm = id as i32; ins.off = 0; }
        }
    }

    let license = obj.license.as_c_str();
    let mut loaded: Vec<(OwnedFd, u32, u32)> = Vec::new();
    for (name, slot_off, member_idx, sleepable) in &program_members {
        let prog = obj.programs.get(name).ok_or_else(|| format!("program {} missing", name))?;
        let func = obj.functions.get(&prog.function_key()).ok_or_else(|| format!("function {} missing", name))?;
        let flags = if *sleepable { BPF_F_SLEEPABLE } else { 0 };
        let fd = load_program(*member_idx, target_ops_id, flags, name, &func.instructions, license)?;
        loaded.push((fd, *member_idx, *slot_off));
    }

    let struct_map = create_map(bpf_map_type::BPF_MAP_TYPE_STRUCT_OPS as u32, 4, wrapper_size as u32, 1, 0, "k90_scx_ops", Some(wrapper_id)).map_err(|e| format!("create struct_ops map: {}", e))?;
    let mut value = vec![0u8; wrapper_size];
    value[data_off..data_off + link_data.len()].copy_from_slice(&link_data);
    for (fd, _member_idx, slot_off) in &loaded {
        let at = data_off + *slot_off as usize;
        if at + 8 > value.len() { return Err("struct_ops program slot out of range".to_string()); }
        value[at..at + 8].copy_from_slice(&(fd.as_raw_fd() as i64 as u64).to_le_bytes());
    }
    raw_map_update_bytes(struct_map.as_raw_fd(), 0, &value).map_err(|e| format!("register struct_ops map: {}", e))?;

    Ok(ScxAttachment {
        struct_ops_map: Some(struct_map),
        program_fds: loaded.into_iter().map(|(fd, _, _)| fd).collect(),
        bss_fd: Some(bss_fd),
        vip_fd: Some(vip_fd),
        unloaded: false,
    })
}
