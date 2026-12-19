//! 极简 BTF 解析器：只解析类型/成员布局，用于核对 struct_ops 与内核 BTF 是否匹配。
//!
//! 完整的 CO-RE 重定位仍由 aya-obj 完成；这里仅需读取 struct 成员名/偏移、
//! wrapper 大小与数据偏移，避免依赖 bpftool 或 libbpf。

#[derive(Debug, Clone)]
pub struct RawMember {
    pub name: String,
    pub type_id: u32,
    pub bit_offset: u32,
}

#[derive(Debug, Clone)]
pub struct RawType {
    pub kind: u32,
    pub name: String,
    pub size_type: u32,
    pub vlen: u32,
    pub kind_flag: bool,
    pub members: Vec<RawMember>,
}

#[derive(Debug, Clone)]
pub struct RawBtf {
    types: Vec<RawType>,
}

const KIND_INT: u32 = 1;
const KIND_ARRAY: u32 = 3;
const KIND_STRUCT: u32 = 4;
const KIND_UNION: u32 = 5;
const KIND_ENUM: u32 = 6;
const KIND_FUNC_PROTO: u32 = 13;
const KIND_VAR: u32 = 14;
const KIND_DATASEC: u32 = 15;
const KIND_DECL_TAG: u32 = 17;
const KIND_ENUM64: u32 = 19;

fn read_u16(data: &[u8], off: usize) -> Option<u16> {
    data.get(off..off + 2)
        .map(|s| u16::from_le_bytes([s[0], s[1]]))
}

fn read_u32(data: &[u8], off: usize) -> Option<u32> {
    data.get(off..off + 4)
        .map(|s| u32::from_le_bytes([s[0], s[1], s[2], s[3]]))
}

impl RawBtf {
    pub fn parse(data: &[u8]) -> Result<Self, String> {
        if data.len() < 24 {
            return Err("BTF header too short".to_string());
        }
        let magic = read_u16(data, 0).ok_or_else(|| "BTF header truncated".to_string())?;
        if magic != 0xEB9F {
            return Err(format!("bad BTF magic 0x{:04x}", magic));
        }
        let hdr_len = read_u32(data, 4).unwrap_or(0) as usize;
        let type_off = read_u32(data, 8).unwrap_or(0) as usize;
        let type_len = read_u32(data, 12).unwrap_or(0) as usize;
        let str_off = read_u32(data, 16).unwrap_or(0) as usize;
        let str_len = read_u32(data, 20).unwrap_or(0) as usize;
        let type_start = hdr_len
            .checked_add(type_off)
            .ok_or_else(|| "BTF type offset overflow".to_string())?;
        let type_end = type_start
            .checked_add(type_len)
            .ok_or_else(|| "BTF type length overflow".to_string())?;
        let str_start = hdr_len
            .checked_add(str_off)
            .ok_or_else(|| "BTF string offset overflow".to_string())?;
        let str_end = str_start
            .checked_add(str_len)
            .ok_or_else(|| "BTF string length overflow".to_string())?;
        if type_end > data.len() || str_end > data.len() {
            return Err("BTF sections exceed file length".to_string());
        }
        let strings = data[str_start..str_end].to_vec();
        let mut types = Vec::new();
        let mut pos = type_start;
        while pos < type_end {
            if pos + 12 > type_end {
                return Err(format!("truncated BTF type at offset {}", pos));
            }
            let name_off = read_u32(data, pos).unwrap() as usize;
            let info = read_u32(data, pos + 4).unwrap();
            let size_type = read_u32(data, pos + 8).unwrap();
            pos += 12;
            let kind = (info >> 24) & 0x1f;
            let vlen = info & 0xffff;
            let kind_flag = (info >> 31) != 0;
            let mut members = Vec::new();
            let extra = match kind {
                KIND_INT => 4usize,
                KIND_ARRAY => 12,
                KIND_STRUCT | KIND_UNION => 12 * vlen as usize,
                KIND_ENUM => 8 * vlen as usize,
                KIND_FUNC_PROTO => 8 * vlen as usize,
                KIND_VAR => 4,
                KIND_DATASEC => 12 * vlen as usize,
                KIND_DECL_TAG => 4,
                KIND_ENUM64 => 12 * vlen as usize,
                _ => 0,
            };
            if pos + extra > type_end {
                return Err(format!("truncated BTF type body at offset {}", pos));
            }
            if kind == KIND_STRUCT || kind == KIND_UNION {
                for i in 0..vlen as usize {
                    let base = pos + i * 12;
                    let m_name_off = read_u32(data, base).unwrap() as usize;
                    let m_type = read_u32(data, base + 4).unwrap();
                    let raw_offset = read_u32(data, base + 8).unwrap();
                    let bit_offset = if kind_flag { raw_offset & 0x00ff_ffff } else { raw_offset };
                    members.push(RawMember {
                        name: Self::string_at(&strings, m_name_off),
                        type_id: m_type,
                        bit_offset,
                    });
                }
            }
            pos += extra;
            types.push(RawType {
                kind,
                name: Self::string_at(&strings, name_off),
                size_type,
                vlen,
                kind_flag,
                members,
            });
        }
        Ok(Self { types })
    }

    fn string_at(strings: &[u8], off: usize) -> String {
        if off >= strings.len() {
            return String::new();
        }
        let rest = &strings[off..];
        let end = rest.iter().position(|b| *b == 0).unwrap_or(rest.len());
        String::from_utf8_lossy(&rest[..end]).to_string()
    }

    pub fn struct_by_name(&self, name: &str) -> Option<(u32, &RawType)> {
        self.types
            .iter()
            .enumerate()
            .find(|(_, t)| (t.kind == KIND_STRUCT || t.kind == KIND_UNION) && t.name == name)
            .map(|(i, t)| ((i + 1) as u32, t))
    }

    pub fn type_by_id(&self, id: u32) -> Option<&RawType> {
        if id == 0 {
            return None;
        }
        self.types.get((id - 1) as usize)
    }

    pub fn type_name(&self, id: u32) -> Option<&str> {
        self.type_by_id(id).map(|t| t.name.as_str())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use object::Object as _;
    use object::ObjectSection as _;

    fn object_btf() -> Vec<u8> {
        let path = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../../ebpf/scx_sm8750.bpf.o");
        let data = std::fs::read(path).unwrap();
        let file = object::File::parse(data.as_slice()).unwrap();
        file.section_by_name(".BTF").unwrap().data().unwrap().to_vec()
    }

    #[test]
    fn parses_sched_ext_ops_layout_from_object() {
        let btf = RawBtf::parse(&object_btf()).unwrap();
        let (id, ops) = btf.struct_by_name("sched_ext_ops").expect("sched_ext_ops in object BTF");
        assert!(id > 0);
        assert_eq!(ops.size_type, 448);
        assert_eq!(ops.members.len(), 42);
        assert_eq!(ops.members[0].name, "select_cpu");
        assert_eq!(ops.members[0].bit_offset, 0);
        assert_eq!(ops.members[ops.members.len() - 1].name, "priv");
    }

    #[test]
    fn parses_host_btf_when_available() {
        let path = std::path::Path::new("/sys/kernel/btf/vmlinux");
        if !path.exists() {
            return;
        }
        let data = match std::fs::read(path) {
            Ok(d) => d,
            Err(_) => return,
        };
        let btf = RawBtf::parse(&data).unwrap();
        assert!(btf.struct_by_name("task_struct").is_some());
    }
}
