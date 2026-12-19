//! 配置数据结构与零依赖 TOML 子集解析器（对应 config/sm8750_k90.toml）。
//!
//! 只支持本项目配置文件所需的 TOML 子集：表头、注释、字符串、布尔、整数、
//! 浮点、内联数组。未知字段会记录到 warnings 而不是静默忽略。

use std::fmt;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

use crate::state::SceneMode;

#[derive(Debug)]
pub enum ConfigError {
    Io(io::Error),
    Parse { line: usize, message: String },
}

impl fmt::Display for ConfigError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            ConfigError::Io(e) => write!(f, "config io error: {}", e),
            ConfigError::Parse { line, message } => write!(f, "config parse error at line {}: {}", line, message),
        }
    }
}

impl std::error::Error for ConfigError {}

impl From<io::Error> for ConfigError {
    fn from(e: io::Error) -> Self {
        ConfigError::Io(e)
    }
}

#[derive(Debug, Clone)]
pub struct DeviceConfig {
    pub codename: String,
    pub soc: String,
    pub kernel_min: String,
    pub touch_refresh_rate: bool,
}

impl Default for DeviceConfig {
    fn default() -> Self {
        Self {
            codename: "annibale".to_string(),
            soc: "sm8750".to_string(),
            kernel_min: "6.18".to_string(),
            touch_refresh_rate: false,
        }
    }
}

#[derive(Debug, Clone)]
pub struct TopologyConfig {
    pub perf_cpus: Vec<u32>,
    pub prime_cpus: Vec<u32>,
    pub bg_cpuset: String,
    pub fg_cpuset: String,
}

impl Default for TopologyConfig {
    fn default() -> Self {
        Self {
            perf_cpus: vec![0, 1, 2, 3, 4, 5],
            prime_cpus: vec![6, 7],
            bg_cpuset: "0-3".to_string(),
            fg_cpuset: "0-7".to_string(),
        }
    }
}

#[derive(Debug, Clone)]
pub struct FreqProfiles {
    pub perf_min_real: u32,
    pub prime_min_real: u32,
    pub powersave_perf_max: u32,
    pub powersave_prime_max: u32,
    pub balance_perf_max: u32,
    pub balance_prime_max: u32,
    pub performance_perf_max: u32,
    pub performance_prime_max: u32,
    pub fast_perf_max: u32,
    pub fast_prime_max: u32,
    pub pedestal_perf_max: u32,
    pub pedestal_prime_max: u32,
}

impl Default for FreqProfiles {
    fn default() -> Self {
        Self {
            perf_min_real: 556_800,
            prime_min_real: 1_017_600,
            powersave_perf_max: 1_996_800,
            powersave_prime_max: 2_438_400,
            balance_perf_max: 2_745_600,
            balance_prime_max: 3_283_200,
            performance_perf_max: 2_918_400,
            performance_prime_max: 3_513_600,
            fast_perf_max: 3_072_000,
            fast_prime_max: 4_089_600,
            pedestal_perf_max: 3_321_600,
            pedestal_prime_max: 4_320_000,
        }
    }
}

#[derive(Debug, Clone)]
pub struct UclampConfig {
    pub daily_touch_boost: bool,
    pub game_touch_boost: bool,
    pub touch_boost_ms: u64,
    pub touch_boost_min: u32,
    pub background_max: u32,
    pub game_top_min: u32,
    pub idle_top_min: u32,
}

impl Default for UclampConfig {
    fn default() -> Self {
        Self {
            daily_touch_boost: false,
            game_touch_boost: true,
            touch_boost_ms: 80,
            touch_boost_min: 256,
            background_max: 128,
            game_top_min: 256,
            idle_top_min: 0,
        }
    }
}

#[derive(Debug, Clone)]
pub struct FasConfig {
    pub enabled: bool,
    pub games_list_file: String,
    pub target_fps_default: u32,
    pub min_power_w: f32,
    pub max_power_w: f32,
    pub fast_down_always: bool,
    pub variance_adjust: bool,
    pub control_interval_ms: u64,
    pub frame_time_file: Option<String>,
    pub initial_scale: f32,
    pub up_threshold_pct: f32,
    pub down_threshold_pct: f32,
    pub up_confirm: u32,
    pub down_confirm: u32,
    pub step_up: f32,
    pub step_down: f32,
    pub min_scale: f32,
    pub max_scale: f32,
    pub jank_ratio_trigger: f32,
    pub idle_decay_per_sec: f32,
}

impl Default for FasConfig {
    fn default() -> Self {
        Self {
            enabled: true,
            games_list_file: "config/games.list".to_string(),
            target_fps_default: 60,
            min_power_w: 6.2,
            max_power_w: 9.0,
            fast_down_always: true,
            variance_adjust: true,
            control_interval_ms: 100,
            frame_time_file: None,
            initial_scale: 0.80,
            up_threshold_pct: 5.0,
            down_threshold_pct: 15.0,
            up_confirm: 2,
            down_confirm: 8,
            step_up: 0.12,
            step_down: 0.04,
            min_scale: 0.30,
            max_scale: 1.0,
            jank_ratio_trigger: 0.10,
            idle_decay_per_sec: 0.02,
        }
    }
}

#[derive(Debug, Clone)]
pub struct GpuConfig {
    pub enabled: bool,
    /// "auto" | "max_pwrlevel" | "devfreq"
    pub cap_method: String,
    pub kgsl_path: String,
    pub devfreq_path: String,
    /// 可用频点（kHz），默认按 1100->160 MHz 由快到慢排列；实际运行会优先读取 sysfs。
    pub freqs_khz: Vec<u32>,
    pub sweet_spot_khz: u32,
    pub thermal_start_throttle: f32,
    pub thermal_max_khz: u32,
    pub thermal_min_khz: u32,
    pub fas_surplus_pct: f32,
    pub fas_confirm_windows: u32,
    pub fas_jank_max: f32,
    pub busy_high_pct: f32,
    pub frame_tight_pct: f32,
    pub restore_on_exit: bool,
}

impl Default for GpuConfig {
    fn default() -> Self {
        Self {
            enabled: true,
            cap_method: "auto".to_string(),
            kgsl_path: "/sys/class/kgsl/kgsl-3d0".to_string(),
            devfreq_path: "/sys/class/devfreq/3d00000.qcom,kgsl-3d0".to_string(),
            // Adreno 830 公开 OPP 档位（160--1100 MHz，14 档），真实频表以 sysfs 为准。
            freqs_khz: vec![
                1_100_000, 920_000, 840_000, 780_000, 720_000, 660_000, 607_000, 550_000,
                484_000, 422_000, 354_000, 274_000, 202_000, 160_000,
            ],
            sweet_spot_khz: 550_000,
            thermal_start_throttle: 0.10,
            thermal_max_khz: 1_100_000,
            thermal_min_khz: 160_000,
            fas_surplus_pct: 20.0,
            fas_confirm_windows: 2,
            fas_jank_max: 0.02,
            busy_high_pct: 85.0,
            frame_tight_pct: 5.0,
            restore_on_exit: true,
        }
    }
}

#[derive(Debug, Clone)]
pub struct EbpfConfig {
    pub enabled: bool,
    pub scx_object: String,
    pub binder_object: String,
    pub btf_path: String,
    pub sched_ext_root: String,
    pub vip_include_ui: bool,
    pub ui_packages: Vec<String>,
    pub binder_unfreeze_grace_ms: u64,
    pub binder_refreeze_grace_ms: u64,
    pub binder_debounce_ms: u64,
    pub vip_refresh_ms: u64,
}

impl Default for EbpfConfig {
    fn default() -> Self {
        Self {
            enabled: false,
            scx_object: "ebpf/scx_sm8750.bpf.o".to_string(),
            binder_object: "ebpf/binder_monitor.bpf.o".to_string(),
            btf_path: "/sys/kernel/btf/vmlinux".to_string(),
            sched_ext_root: "/sys/kernel/sched_ext".to_string(),
            vip_include_ui: true,
            ui_packages: vec!["com.android.systemui".to_string()],
            binder_unfreeze_grace_ms: 3_000,
            binder_refreeze_grace_ms: 2_000,
            binder_debounce_ms: 250,
            vip_refresh_ms: 1_000,
        }
    }
}

#[derive(Debug, Clone)]
pub struct FreezerConfig {
    pub enabled: bool,
    pub freeze_delay_sec: u64,
    pub screen_off_grace_sec: u64,
    pub cgroup_root: String,
    pub whitelist: Vec<String>,
    pub max_freeze_per_tick: u32,
    pub aggressive_grace_sec: u64,
    pub min_freezable_uid: u32,
}

impl Default for FreezerConfig {
    fn default() -> Self {
        Self {
            enabled: true,
            freeze_delay_sec: 30,
            screen_off_grace_sec: 8,
            cgroup_root: "/sys/fs/cgroup".to_string(),
            whitelist: vec![
                "com.android.systemui".to_string(),
                "com.android.phone".to_string(),
                "com.tencent.mm".to_string(),
            ],
            max_freeze_per_tick: 16,
            aggressive_grace_sec: 2,
            min_freezable_uid: 10_000,
        }
    }
}

#[derive(Debug, Clone)]
pub struct MemoryConfig {
    pub enabled: bool,
    pub reclaim_on_freeze_mb: u32,
    pub psi_some_avg10_trigger: f32,
    pub psi_release_avg10: f32,
    pub psi_low_avg10: f32,
    pub reclaim_per_trigger_mb: u32,
    pub psi_cooldown_sec: u64,
    pub mglru_min_ttl_low_ms: u32,
    pub mglru_min_ttl_mid_ms: u32,
    pub mglru_min_ttl_high_ms: u32,
}

impl Default for MemoryConfig {
    fn default() -> Self {
        Self {
            enabled: true,
            reclaim_on_freeze_mb: 32,
            psi_some_avg10_trigger: 15.0,
            psi_release_avg10: 8.0,
            psi_low_avg10: 4.0,
            reclaim_per_trigger_mb: 16,
            psi_cooldown_sec: 5,
            mglru_min_ttl_low_ms: 1000,
            mglru_min_ttl_mid_ms: 200,
            mglru_min_ttl_high_ms: 0,
        }
    }
}

#[derive(Debug, Clone)]
pub struct ThermalConfig {
    pub enabled: bool,
    pub bat_temp_warn_mc: i32,
    pub bat_temp_max_mc: i32,
    pub soc_temp_warn_mc: i32,
    pub soc_temp_max_mc: i32,
    pub throttle_charge_first: bool,
    pub pid_kp: f32,
    pub pid_ki: f32,
    pub pid_kd: f32,
    pub deadband_mc: i32,
    pub pid_max_rate_per_s: f32,
    pub charge_offset_mc: i32,
    pub charge_throttle_start: f32,
    pub charge_limit_hot_ua: u32,
    pub charge_limit_critical_ua: u32,
    pub min_perf_khz: u32,
    pub min_prime_khz: u32,
    pub safety_soc_mc: i32,
    pub safety_bat_mc: i32,
    pub soc_zone_keywords: Vec<String>,
    pub battery_zone_keywords: Vec<String>,
}

impl Default for ThermalConfig {
    fn default() -> Self {
        Self {
            enabled: true,
            bat_temp_warn_mc: 40_000,
            bat_temp_max_mc: 46_000,
            soc_temp_warn_mc: 70_000,
            soc_temp_max_mc: 87_000,
            throttle_charge_first: true,
            pid_kp: 0.08,
            pid_ki: 0.02,
            pid_kd: 0.30,
            deadband_mc: 300,
            pid_max_rate_per_s: 0.25,
            charge_offset_mc: 1_500,
            charge_throttle_start: 0.20,
            charge_limit_hot_ua: 1_000_000,
            charge_limit_critical_ua: 500_000,
            min_perf_khz: 1_100_000,
            min_prime_khz: 1_800_000,
            safety_soc_mc: 95_000,
            safety_bat_mc: 48_000,
            soc_zone_keywords: vec![
                "cpu".to_string(),
                "soc".to_string(),
                "gpu".to_string(),
                "cluster".to_string(),
                "core".to_string(),
                "pmic".to_string(),
            ],
            battery_zone_keywords: vec!["batt".to_string()],
        }
    }
}

impl ThermalConfig {
    /// 安全上限校验：拒绝 105°C 这类暴力策略，把阈值收敛到硬件安全区间内。
    pub fn sanitize(&mut self, warnings: &mut Vec<String>) {
        if self.safety_soc_mc > 95_000 {
            warnings.push(format!(
                "thermal.safety_soc_mc={} too high, clamped to 95000 mC",
                self.safety_soc_mc
            ));
            self.safety_soc_mc = 95_000;
        }
        if self.safety_soc_mc < 80_000 {
            warnings.push(format!(
                "thermal.safety_soc_mc={} too low, raised to 80000 mC",
                self.safety_soc_mc
            ));
            self.safety_soc_mc = 80_000;
        }
        if self.safety_bat_mc > 48_000 {
            warnings.push(format!(
                "thermal.safety_bat_mc={} too high, clamped to 48000 mC",
                self.safety_bat_mc
            ));
            self.safety_bat_mc = 48_000;
        }
        if self.safety_bat_mc < 44_000 {
            self.safety_bat_mc = 44_000;
        }
        if self.soc_temp_max_mc > self.safety_soc_mc {
            warnings.push(format!(
                "thermal.soc_temp_max_mc={} exceeds safety ceiling {} mC; aggressive high-temp policies (e.g. 105C) are rejected and clamped",
                self.soc_temp_max_mc, self.safety_soc_mc
            ));
            self.soc_temp_max_mc = self.safety_soc_mc;
        }
        if self.bat_temp_max_mc > self.safety_bat_mc {
            warnings.push(format!(
                "thermal.bat_temp_max_mc={} exceeds safety ceiling {} mC, clamped",
                self.bat_temp_max_mc, self.safety_bat_mc
            ));
            self.bat_temp_max_mc = self.safety_bat_mc;
        }
        if self.soc_temp_warn_mc < 40_000 {
            self.soc_temp_warn_mc = 40_000;
        }
        if self.bat_temp_warn_mc < 32_000 {
            self.bat_temp_warn_mc = 32_000;
        }
        if self.soc_temp_warn_mc >= self.soc_temp_max_mc {
            warnings.push("thermal.soc_temp_warn_mc >= soc_temp_max_mc, lowered".to_string());
            self.soc_temp_warn_mc = self.soc_temp_max_mc - 5_000;
        }
        if self.bat_temp_warn_mc >= self.bat_temp_max_mc {
            warnings.push("thermal.bat_temp_warn_mc >= bat_temp_max_mc, lowered".to_string());
            self.bat_temp_warn_mc = self.bat_temp_max_mc - 2_000;
        }
        if self.deadband_mc < 0 {
            self.deadband_mc = 0;
        }
        if self.charge_limit_critical_ua > self.charge_limit_hot_ua {
            self.charge_limit_critical_ua = self.charge_limit_hot_ua;
        }
        if self.charge_limit_hot_ua < 100_000 || self.charge_limit_hot_ua > 3_000_000 {
            warnings.push(format!(
                "thermal.charge_limit_hot_ua={} out of range, clamped to 1000000",
                self.charge_limit_hot_ua
            ));
            self.charge_limit_hot_ua = 1_000_000;
            if self.charge_limit_critical_ua > self.charge_limit_hot_ua {
                self.charge_limit_critical_ua = self.charge_limit_hot_ua;
            }
        }
    }
}

#[derive(Debug, Clone)]
pub struct PathsConfig {
    pub cpu_root: String,
    pub cgroup_root: String,
    pub cpuset_root: String,
    pub battery_supply: String,
    pub thermal_root: String,
    pub psi_memory: String,
    pub lru_gen_root: String,
    pub packages_list: String,
    pub screen_brightness: String,
    pub input_root: String,
    pub meminfo: String,
}

impl Default for PathsConfig {
    fn default() -> Self {
        Self {
            cpu_root: "/sys/devices/system/cpu".to_string(),
            cgroup_root: "/sys/fs/cgroup".to_string(),
            cpuset_root: "/dev/cpuset".to_string(),
            battery_supply: "/sys/class/power_supply/battery".to_string(),
            thermal_root: "/sys/class/thermal".to_string(),
            psi_memory: "/proc/pressure/memory".to_string(),
            lru_gen_root: "/sys/kernel/mm/lru_gen".to_string(),
            packages_list: "/data/system/packages.list".to_string(),
            screen_brightness: "/sys/class/leds/lcd-backlight/brightness".to_string(),
            input_root: "/dev/input".to_string(),
            meminfo: "/proc/meminfo".to_string(),
        }
    }
}

#[derive(Debug, Clone)]
pub struct OptConfig {
    pub device: DeviceConfig,
    pub topology: TopologyConfig,
    pub freq_profiles: FreqProfiles,
    pub uclamp: UclampConfig,
    pub fas: FasConfig,
    pub gpu: GpuConfig,
    pub ebpf: EbpfConfig,
    pub freezer: FreezerConfig,
    pub memory: MemoryConfig,
    pub thermal: ThermalConfig,
    pub paths: PathsConfig,
}

impl Default for OptConfig {
    fn default() -> Self {
        Self {
            device: DeviceConfig::default(),
            topology: TopologyConfig::default(),
            freq_profiles: FreqProfiles::default(),
            uclamp: UclampConfig::default(),
            fas: FasConfig::default(),
            gpu: GpuConfig::default(),
            ebpf: EbpfConfig::default(),
            freezer: FreezerConfig::default(),
            memory: MemoryConfig::default(),
            thermal: ThermalConfig::default(),
            paths: PathsConfig::default(),
        }
    }
}

#[derive(Debug)]
struct Entry {
    line: usize,
    section: String,
    key: String,
    value: String,
}

fn strip_comment(line: &str) -> &str {
    let mut in_string = false;
    let mut escape = false;
    for (i, b) in line.bytes().enumerate() {
        if in_string {
            if escape {
                escape = false;
            } else if b == b'\\' {
                escape = true;
            } else if b == b'"' {
                in_string = false;
            }
        } else if b == b'"' {
            in_string = true;
        } else if b == b'#' {
            return &line[..i];
        }
    }
    line
}

fn find_equals(line: &str) -> Option<usize> {
    let mut in_string = false;
    let mut escape = false;
    for (i, b) in line.bytes().enumerate() {
        if in_string {
            if escape {
                escape = false;
            } else if b == b'\\' {
                escape = true;
            } else if b == b'"' {
                in_string = false;
            }
        } else if b == b'"' {
            in_string = true;
        } else if b == b'=' {
            return Some(i);
        }
    }
    None
}

fn bracket_balance(text: &str) -> i32 {
    let mut balance = 0i32;
    let mut in_string = false;
    let mut escape = false;
    for b in text.bytes() {
        if in_string {
            if escape {
                escape = false;
            } else if b == b'\\' {
                escape = true;
            } else if b == b'"' {
                in_string = false;
            }
        } else if b == b'"' {
            in_string = true;
        } else if b == b'[' {
            balance += 1;
        } else if b == b']' {
            balance -= 1;
        }
    }
    balance
}

fn parse_entries(src: &str) -> Result<Vec<Entry>, ConfigError> {
    let mut entries = Vec::new();
    let mut section = String::new();
    let lines: Vec<&str> = src.lines().collect();
    let mut idx = 0usize;
    while idx < lines.len() {
        let line_no = idx + 1;
        let line = strip_comment(lines[idx]).trim();
        idx += 1;
        if line.is_empty() {
            continue;
        }
        if line.starts_with('[') {
            if !line.ends_with(']') {
                return Err(ConfigError::Parse {
                    line: line_no,
                    message: "unterminated table header".to_string(),
                });
            }
            section = line[1..line.len() - 1].trim().to_string();
            if section.is_empty() {
                return Err(ConfigError::Parse {
                    line: line_no,
                    message: "empty table header".to_string(),
                });
            }
            continue;
        }
        let eq = find_equals(line).ok_or_else(|| ConfigError::Parse {
            line: line_no,
            message: "expected key = value".to_string(),
        })?;
        let key = line[..eq].trim().to_string();
        let mut value = line[eq + 1..].trim().to_string();
        if section.is_empty() || key.is_empty() || value.is_empty() {
            return Err(ConfigError::Parse {
                line: line_no,
                message: "missing section, key or value".to_string(),
            });
        }
        // 支持跨行内联数组：持续拼接后续行，直到方括号闭合。
        let mut balance = bracket_balance(&value);
        while balance > 0 {
            if idx >= lines.len() {
                return Err(ConfigError::Parse {
                    line: line_no,
                    message: "unterminated array".to_string(),
                });
            }
            let next = strip_comment(lines[idx]).trim();
            idx += 1;
            if next.is_empty() {
                continue;
            }
            value.push(' ');
            value.push_str(next);
            balance = bracket_balance(&value);
        }
        entries.push(Entry {
            line: line_no,
            section: section.clone(),
            key,
            value,
        });
    }
    Ok(entries)
}

fn unquote(raw: &str) -> Result<String, String> {
    let s = raw.trim();
    if s.len() < 2 || !s.starts_with('"') || !s.ends_with('"') {
        return Err(format!("expected quoted string, got {}", s));
    }
    let inner = &s[1..s.len() - 1];
    let mut out = String::new();
    let mut chars = inner.chars();
    while let Some(c) = chars.next() {
        if c == '\\' {
            match chars.next() {
                Some('n') => out.push('\n'),
                Some('t') => out.push('\t'),
                Some('"') => out.push('"'),
                Some('\\') => out.push('\\'),
                Some(other) => {
                    out.push('\\');
                    out.push(other);
                }
                None => return Err("dangling escape in string".to_string()),
            }
        } else {
            out.push(c);
        }
    }
    Ok(out)
}

fn parse_bool(raw: &str) -> Result<bool, String> {
    match raw.trim() {
        "true" => Ok(true),
        "false" => Ok(false),
        other => Err(format!("expected bool, got {}", other)),
    }
}

fn parse_i64(raw: &str) -> Result<i64, String> {
    raw.trim()
        .replace('_', "")
        .parse::<i64>()
        .map_err(|_| format!("expected integer, got {}", raw.trim()))
}

fn parse_u32(raw: &str) -> Result<u32, String> {
    let v = parse_i64(raw)?;
    if v < 0 || v > u32::MAX as i64 {
        return Err(format!("integer out of u32 range: {}", v));
    }
    Ok(v as u32)
}

fn parse_u64(raw: &str) -> Result<u64, String> {
    let v = parse_i64(raw)?;
    if v < 0 {
        return Err(format!("negative u64: {}", v));
    }
    Ok(v as u64)
}

fn parse_i32(raw: &str) -> Result<i32, String> {
    let v = parse_i64(raw)?;
    if v < i32::MIN as i64 || v > i32::MAX as i64 {
        return Err(format!("integer out of i32 range: {}", v));
    }
    Ok(v as i32)
}

fn parse_f32(raw: &str) -> Result<f32, String> {
    raw.trim()
        .replace('_', "")
        .parse::<f32>()
        .map_err(|_| format!("expected float, got {}", raw.trim()))
}

fn split_array(raw: &str) -> Result<Vec<String>, String> {
    let s = raw.trim();
    if !s.starts_with('[') || !s.ends_with(']') {
        return Err(format!("expected array, got {}", s));
    }
    let inner = &s[1..s.len() - 1];
    let mut items = Vec::new();
    let mut current = String::new();
    let mut in_string = false;
    let mut escape = false;
    for c in inner.chars() {
        if in_string {
            current.push(c);
            if escape {
                escape = false;
            } else if c == '\\' {
                escape = true;
            } else if c == '"' {
                in_string = false;
            }
        } else if c == '"' {
            current.push(c);
            in_string = true;
        } else if c == ',' {
            if !current.trim().is_empty() {
                items.push(current.trim().to_string());
            }
            current.clear();
        } else {
            current.push(c);
        }
    }
    if !current.trim().is_empty() {
        items.push(current.trim().to_string());
    }
    Ok(items)
}

fn parse_u32_array(raw: &str) -> Result<Vec<u32>, String> {
    split_array(raw)?
        .iter()
        .map(|item| parse_u32(item))
        .collect::<Result<Vec<u32>, String>>()
}

fn parse_string_array(raw: &str) -> Result<Vec<String>, String> {
    split_array(raw)?
        .iter()
        .map(|item| unquote(item))
        .collect::<Result<Vec<String>, String>>()
}

impl OptConfig {
    pub fn from_toml_str(src: &str) -> Result<(Self, Vec<String>), ConfigError> {
        let entries = parse_entries(src)?;
        let mut cfg = OptConfig::default();
        let mut warnings = Vec::new();
        for e in &entries {
            let err = |msg: String| ConfigError::Parse {
                line: e.line,
                message: format!("{}.{}: {}", e.section, e.key, msg),
            };
            match (e.section.as_str(), e.key.as_str()) {
                ("device", "codename") => cfg.device.codename = unquote(&e.value).map_err(err)?,
                ("device", "soc") => cfg.device.soc = unquote(&e.value).map_err(err)?,
                ("device", "kernel_min") => cfg.device.kernel_min = unquote(&e.value).map_err(err)?,
                ("device", "touch_refresh_rate") => cfg.device.touch_refresh_rate = parse_bool(&e.value).map_err(err)?,
                ("topology", "perf_cpus") => cfg.topology.perf_cpus = parse_u32_array(&e.value).map_err(err)?,
                ("topology", "prime_cpus") => cfg.topology.prime_cpus = parse_u32_array(&e.value).map_err(err)?,
                ("topology", "bg_cpuset") => cfg.topology.bg_cpuset = unquote(&e.value).map_err(err)?,
                ("topology", "fg_cpuset") => cfg.topology.fg_cpuset = unquote(&e.value).map_err(err)?,
                ("freq_profiles_khz", "perf_min_real") => cfg.freq_profiles.perf_min_real = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "prime_min_real") => cfg.freq_profiles.prime_min_real = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "powersave_perf_max") => cfg.freq_profiles.powersave_perf_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "powersave_prime_max") => cfg.freq_profiles.powersave_prime_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "balance_perf_max") => cfg.freq_profiles.balance_perf_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "balance_prime_max") => cfg.freq_profiles.balance_prime_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "performance_perf_max") => cfg.freq_profiles.performance_perf_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "performance_prime_max") => cfg.freq_profiles.performance_prime_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "fast_perf_max") => cfg.freq_profiles.fast_perf_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "fast_prime_max") => cfg.freq_profiles.fast_prime_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "pedestal_perf_max") => cfg.freq_profiles.pedestal_perf_max = parse_u32(&e.value).map_err(err)?,
                ("freq_profiles_khz", "pedestal_prime_max") => cfg.freq_profiles.pedestal_prime_max = parse_u32(&e.value).map_err(err)?,
                ("uclamp", "daily_touch_boost") => cfg.uclamp.daily_touch_boost = parse_bool(&e.value).map_err(err)?,
                ("uclamp", "game_touch_boost") => cfg.uclamp.game_touch_boost = parse_bool(&e.value).map_err(err)?,
                ("uclamp", "touch_boost_ms") => cfg.uclamp.touch_boost_ms = parse_u64(&e.value).map_err(err)?,
                ("uclamp", "touch_boost_min") => cfg.uclamp.touch_boost_min = parse_u32(&e.value).map_err(err)?,
                ("uclamp", "background_max") => cfg.uclamp.background_max = parse_u32(&e.value).map_err(err)?,
                ("uclamp", "game_top_min") => cfg.uclamp.game_top_min = parse_u32(&e.value).map_err(err)?,
                ("uclamp", "idle_top_min") => cfg.uclamp.idle_top_min = parse_u32(&e.value).map_err(err)?,
                ("fas", "enabled") => cfg.fas.enabled = parse_bool(&e.value).map_err(err)?,
                ("fas", "games_list_file") => cfg.fas.games_list_file = unquote(&e.value).map_err(err)?,
                ("fas", "target_fps_default") => cfg.fas.target_fps_default = parse_u32(&e.value).map_err(err)?,
                ("fas", "min_power_w") => cfg.fas.min_power_w = parse_f32(&e.value).map_err(err)?,
                ("fas", "max_power_w") => cfg.fas.max_power_w = parse_f32(&e.value).map_err(err)?,
                ("fas", "fast_down_always") => cfg.fas.fast_down_always = parse_bool(&e.value).map_err(err)?,
                ("fas", "variance_adjust") => cfg.fas.variance_adjust = parse_bool(&e.value).map_err(err)?,
                ("fas", "control_interval_ms") => cfg.fas.control_interval_ms = parse_u64(&e.value).map_err(err)?,
                ("fas", "frame_time_file") => {
                    let v = unquote(&e.value).map_err(err)?;
                    cfg.fas.frame_time_file = if v.is_empty() { None } else { Some(v) };
                }
                ("fas", "initial_scale") => cfg.fas.initial_scale = parse_f32(&e.value).map_err(err)?,
                ("fas", "up_threshold_pct") => cfg.fas.up_threshold_pct = parse_f32(&e.value).map_err(err)?,
                ("fas", "down_threshold_pct") => cfg.fas.down_threshold_pct = parse_f32(&e.value).map_err(err)?,
                ("fas", "up_confirm") => cfg.fas.up_confirm = parse_u32(&e.value).map_err(err)?,
                ("fas", "down_confirm") => cfg.fas.down_confirm = parse_u32(&e.value).map_err(err)?,
                ("fas", "step_up") => cfg.fas.step_up = parse_f32(&e.value).map_err(err)?,
                ("fas", "step_down") => cfg.fas.step_down = parse_f32(&e.value).map_err(err)?,
                ("fas", "min_scale") => cfg.fas.min_scale = parse_f32(&e.value).map_err(err)?,
                ("fas", "max_scale") => cfg.fas.max_scale = parse_f32(&e.value).map_err(err)?,
                ("fas", "jank_ratio_trigger") => cfg.fas.jank_ratio_trigger = parse_f32(&e.value).map_err(err)?,
                ("fas", "idle_decay_per_sec") => cfg.fas.idle_decay_per_sec = parse_f32(&e.value).map_err(err)?,
                ("gpu", "enabled") => cfg.gpu.enabled = parse_bool(&e.value).map_err(err)?,
                ("gpu", "cap_method") => cfg.gpu.cap_method = unquote(&e.value).map_err(err)?,
                ("gpu", "kgsl_path") => cfg.gpu.kgsl_path = unquote(&e.value).map_err(err)?,
                ("gpu", "devfreq_path") => cfg.gpu.devfreq_path = unquote(&e.value).map_err(err)?,
                ("gpu", "freqs_khz") => cfg.gpu.freqs_khz = parse_u32_array(&e.value).map_err(err)?,
                ("gpu", "sweet_spot_khz") => cfg.gpu.sweet_spot_khz = parse_u32(&e.value).map_err(err)?,
                ("gpu", "thermal_start_throttle") => cfg.gpu.thermal_start_throttle = parse_f32(&e.value).map_err(err)?,
                ("gpu", "thermal_max_khz") => cfg.gpu.thermal_max_khz = parse_u32(&e.value).map_err(err)?,
                ("gpu", "thermal_min_khz") => cfg.gpu.thermal_min_khz = parse_u32(&e.value).map_err(err)?,
                ("gpu", "fas_surplus_pct") => cfg.gpu.fas_surplus_pct = parse_f32(&e.value).map_err(err)?,
                ("gpu", "fas_confirm_windows") => cfg.gpu.fas_confirm_windows = parse_u32(&e.value).map_err(err)?,
                ("gpu", "fas_jank_max") => cfg.gpu.fas_jank_max = parse_f32(&e.value).map_err(err)?,
                ("gpu", "busy_high_pct") => cfg.gpu.busy_high_pct = parse_f32(&e.value).map_err(err)?,
                ("gpu", "frame_tight_pct") => cfg.gpu.frame_tight_pct = parse_f32(&e.value).map_err(err)?,
                ("gpu", "restore_on_exit") => cfg.gpu.restore_on_exit = parse_bool(&e.value).map_err(err)?,
                ("ebpf", "enabled") => cfg.ebpf.enabled = parse_bool(&e.value).map_err(err)?,
                ("ebpf", "scx_object") => cfg.ebpf.scx_object = unquote(&e.value).map_err(err)?,
                ("ebpf", "binder_object") => cfg.ebpf.binder_object = unquote(&e.value).map_err(err)?,
                ("ebpf", "btf_path") => cfg.ebpf.btf_path = unquote(&e.value).map_err(err)?,
                ("ebpf", "sched_ext_root") => cfg.ebpf.sched_ext_root = unquote(&e.value).map_err(err)?,
                ("ebpf", "vip_include_ui") => cfg.ebpf.vip_include_ui = parse_bool(&e.value).map_err(err)?,
                ("ebpf", "ui_packages") => cfg.ebpf.ui_packages = parse_string_array(&e.value).map_err(err)?,
                ("ebpf", "binder_unfreeze_grace_ms") => cfg.ebpf.binder_unfreeze_grace_ms = parse_u64(&e.value).map_err(err)?,
                ("ebpf", "binder_refreeze_grace_ms") => cfg.ebpf.binder_refreeze_grace_ms = parse_u64(&e.value).map_err(err)?,
                ("ebpf", "binder_debounce_ms") => cfg.ebpf.binder_debounce_ms = parse_u64(&e.value).map_err(err)?,
                ("ebpf", "vip_refresh_ms") => cfg.ebpf.vip_refresh_ms = parse_u64(&e.value).map_err(err)?,
                ("freezer", "enabled") => cfg.freezer.enabled = parse_bool(&e.value).map_err(err)?,
                ("freezer", "freeze_delay_sec") => cfg.freezer.freeze_delay_sec = parse_u64(&e.value).map_err(err)?,
                ("freezer", "screen_off_grace_sec") => cfg.freezer.screen_off_grace_sec = parse_u64(&e.value).map_err(err)?,
                ("freezer", "cgroup_root") => cfg.freezer.cgroup_root = unquote(&e.value).map_err(err)?,
                ("freezer", "whitelist") => cfg.freezer.whitelist = parse_string_array(&e.value).map_err(err)?,
                ("freezer", "max_freeze_per_tick") => cfg.freezer.max_freeze_per_tick = parse_u32(&e.value).map_err(err)?,
                ("freezer", "aggressive_grace_sec") => cfg.freezer.aggressive_grace_sec = parse_u64(&e.value).map_err(err)?,
                ("freezer", "min_freezable_uid") => cfg.freezer.min_freezable_uid = parse_u32(&e.value).map_err(err)?,
                ("memory", "enabled") => cfg.memory.enabled = parse_bool(&e.value).map_err(err)?,
                ("memory", "reclaim_on_freeze_mb") => cfg.memory.reclaim_on_freeze_mb = parse_u32(&e.value).map_err(err)?,
                ("memory", "psi_some_avg10_trigger") => cfg.memory.psi_some_avg10_trigger = parse_f32(&e.value).map_err(err)?,
                ("memory", "psi_release_avg10") => cfg.memory.psi_release_avg10 = parse_f32(&e.value).map_err(err)?,
                ("memory", "psi_low_avg10") => cfg.memory.psi_low_avg10 = parse_f32(&e.value).map_err(err)?,
                ("memory", "reclaim_per_trigger_mb") => cfg.memory.reclaim_per_trigger_mb = parse_u32(&e.value).map_err(err)?,
                ("memory", "psi_cooldown_sec") => cfg.memory.psi_cooldown_sec = parse_u64(&e.value).map_err(err)?,
                ("memory", "mglru_min_ttl_low_ms") => cfg.memory.mglru_min_ttl_low_ms = parse_u32(&e.value).map_err(err)?,
                ("memory", "mglru_min_ttl_mid_ms") => cfg.memory.mglru_min_ttl_mid_ms = parse_u32(&e.value).map_err(err)?,
                ("memory", "mglru_min_ttl_high_ms") => cfg.memory.mglru_min_ttl_high_ms = parse_u32(&e.value).map_err(err)?,
                ("thermal", "enabled") => cfg.thermal.enabled = parse_bool(&e.value).map_err(err)?,
                ("thermal", "bat_temp_warn_mc") => cfg.thermal.bat_temp_warn_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "bat_temp_max_mc") => cfg.thermal.bat_temp_max_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "soc_temp_warn_mc") => cfg.thermal.soc_temp_warn_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "soc_temp_max_mc") => cfg.thermal.soc_temp_max_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "throttle_charge_first") => cfg.thermal.throttle_charge_first = parse_bool(&e.value).map_err(err)?,
                ("thermal", "pid_kp") => cfg.thermal.pid_kp = parse_f32(&e.value).map_err(err)?,
                ("thermal", "pid_ki") => cfg.thermal.pid_ki = parse_f32(&e.value).map_err(err)?,
                ("thermal", "pid_kd") => cfg.thermal.pid_kd = parse_f32(&e.value).map_err(err)?,
                ("thermal", "deadband_mc") => cfg.thermal.deadband_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "pid_max_rate_per_s") => cfg.thermal.pid_max_rate_per_s = parse_f32(&e.value).map_err(err)?,
                ("thermal", "charge_offset_mc") => cfg.thermal.charge_offset_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "charge_throttle_start") => cfg.thermal.charge_throttle_start = parse_f32(&e.value).map_err(err)?,
                ("thermal", "charge_limit_hot_ua") => cfg.thermal.charge_limit_hot_ua = parse_u32(&e.value).map_err(err)?,
                ("thermal", "charge_limit_critical_ua") => cfg.thermal.charge_limit_critical_ua = parse_u32(&e.value).map_err(err)?,
                ("thermal", "min_perf_khz") => cfg.thermal.min_perf_khz = parse_u32(&e.value).map_err(err)?,
                ("thermal", "min_prime_khz") => cfg.thermal.min_prime_khz = parse_u32(&e.value).map_err(err)?,
                ("thermal", "safety_soc_mc") => cfg.thermal.safety_soc_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "safety_bat_mc") => cfg.thermal.safety_bat_mc = parse_i32(&e.value).map_err(err)?,
                ("thermal", "soc_zone_keywords") => cfg.thermal.soc_zone_keywords = parse_string_array(&e.value).map_err(err)?,
                ("thermal", "battery_zone_keywords") => cfg.thermal.battery_zone_keywords = parse_string_array(&e.value).map_err(err)?,
                ("paths", "cpu_root") => cfg.paths.cpu_root = unquote(&e.value).map_err(err)?,
                ("paths", "cgroup_root") => cfg.paths.cgroup_root = unquote(&e.value).map_err(err)?,
                ("paths", "cpuset_root") => cfg.paths.cpuset_root = unquote(&e.value).map_err(err)?,
                ("paths", "battery_supply") => cfg.paths.battery_supply = unquote(&e.value).map_err(err)?,
                ("paths", "thermal_root") => cfg.paths.thermal_root = unquote(&e.value).map_err(err)?,
                ("paths", "psi_memory") => cfg.paths.psi_memory = unquote(&e.value).map_err(err)?,
                ("paths", "lru_gen_root") => cfg.paths.lru_gen_root = unquote(&e.value).map_err(err)?,
                ("paths", "packages_list") => cfg.paths.packages_list = unquote(&e.value).map_err(err)?,
                ("paths", "screen_brightness") => cfg.paths.screen_brightness = unquote(&e.value).map_err(err)?,
                ("paths", "input_root") => cfg.paths.input_root = unquote(&e.value).map_err(err)?,
                ("paths", "meminfo") => cfg.paths.meminfo = unquote(&e.value).map_err(err)?,
                (section, key) => warnings.push(format!("line {}: unknown option {}.{}", e.line, section, key)),
            }
        }
        cfg.thermal.sanitize(&mut warnings);
        Ok((cfg, warnings))
    }

    pub fn load_file(path: &Path) -> Result<(Self, Vec<String>), ConfigError> {
        let src = fs::read_to_string(path)?;
        let (cfg, mut warnings) = Self::from_toml_str(&src)?;
        warnings = warnings
            .into_iter()
            .map(|w| format!("{}: {}", path.display(), w))
            .collect();
        Ok((cfg, warnings))
    }

    pub fn profile_for_scene(&self, scene: SceneMode) -> (u32, u32) {
        match scene {
            SceneMode::ScreenOff => (
                self.freq_profiles.powersave_perf_max,
                self.freq_profiles.powersave_prime_max,
            ),
            SceneMode::DailyIdle | SceneMode::Interactive => (
                self.freq_profiles.balance_perf_max,
                self.freq_profiles.balance_prime_max,
            ),
            SceneMode::Gaming => {
                if self.fas.enabled {
                    (
                        self.freq_profiles.fast_perf_max,
                        self.freq_profiles.fast_prime_max,
                    )
                } else {
                    (
                        self.freq_profiles.performance_perf_max,
                        self.freq_profiles.performance_prime_max,
                    )
                }
            }
        }
    }
}

pub fn parse_games_list(src: &str) -> Vec<String> {
    let mut games = Vec::new();
    for line in src.lines() {
        let line = line.split('#').next().unwrap_or("").trim();
        if line.is_empty() {
            continue;
        }
        if !games.iter().any(|g: &String| g == line) {
            games.push(line.to_string());
        }
    }
    games
}

pub fn load_games_list(path: &Path) -> io::Result<Vec<String>> {
    Ok(parse_games_list(&fs::read_to_string(path)?))
}

/// 把相对路径按配置文件所在目录解析；绝对路径保持原样。
pub fn resolve_relative(base_config: &Path, value: &str) -> PathBuf {
    let p = Path::new(value);
    if p.is_absolute() {
        p.to_path_buf()
    } else {
        base_config
            .parent()
            .unwrap_or_else(|| Path::new("."))
            .join(p)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_shipped_config() {
        let path = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../config/sm8750_k90.toml");
        let (cfg, warnings) = OptConfig::load_file(&path).expect("shipped config must parse");
        assert!(warnings.is_empty(), "unexpected warnings: {:?}", warnings);
        assert_eq!(cfg.device.codename, "annibale");
        assert_eq!(cfg.topology.perf_cpus, vec![0, 1, 2, 3, 4, 5]);
        assert_eq!(cfg.topology.prime_cpus, vec![6, 7]);
        assert_eq!(cfg.freq_profiles.fast_prime_max, 4_089_600);
        assert_eq!(cfg.uclamp.touch_boost_min, 256);
        assert_eq!(cfg.fas.target_fps_default, 60);
        assert!(cfg.fas.enabled);
        assert!(cfg.gpu.enabled);
        assert_eq!(cfg.gpu.freqs_khz.len(), 14);
        assert_eq!(cfg.gpu.sweet_spot_khz, 550_000);
        assert!(!cfg.ebpf.enabled, "eBPF must be opt-in and off by default");
        assert_eq!(cfg.ebpf.ui_packages, vec!["com.android.systemui".to_string()]);
        assert_eq!(cfg.freezer.freeze_delay_sec, 30);
        assert_eq!(cfg.freezer.whitelist.len(), 3);
        assert_eq!(cfg.memory.reclaim_on_freeze_mb, 32);
        assert_eq!(cfg.thermal.soc_temp_warn_mc, 70_000);
        assert!(cfg.thermal.throttle_charge_first);
        assert_eq!(cfg.profile_for_scene(SceneMode::Gaming), (3_072_000, 4_089_600));
        assert_eq!(cfg.profile_for_scene(SceneMode::ScreenOff), (1_996_800, 2_438_400));
    }

    #[test]
    fn rejects_malformed_and_clamps_105c_policy() {
        let bad = "[thermal]\nsoc_temp_max_mc = not_a_number\n";
        let err = OptConfig::from_toml_str(bad).unwrap_err();
        match err {
            ConfigError::Parse { line, .. } => assert_eq!(line, 2),
            other => panic!("unexpected error: {}", other),
        }

        let aggressive = "[thermal]\nsoc_temp_warn_mc = 100000\nsoc_temp_max_mc = 105000\n";
        let (cfg, warnings) = OptConfig::from_toml_str(aggressive).unwrap();
        assert_eq!(cfg.thermal.soc_temp_max_mc, 95_000);
        assert!(cfg.thermal.soc_temp_warn_mc < cfg.thermal.soc_temp_max_mc);
        assert!(warnings.iter().any(|w| w.contains("105C") || w.contains("safety ceiling")));
    }

    #[test]
    fn games_list_parser_skips_comments_and_dupes() {
        let games = parse_games_list("# x\ncom.a.b\n\ncom.a.b # dup\ncom.c.d\n");
        assert_eq!(games, vec!["com.a.b".to_string(), "com.c.d".to_string()]);
    }
}
