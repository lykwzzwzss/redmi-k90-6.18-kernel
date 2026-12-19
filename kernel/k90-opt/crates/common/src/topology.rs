//! SM8750 2+6 拓扑自动探测与 cpufreq policy 解析。

use std::collections::BTreeSet;
use std::fs;

use crate::config::TopologyConfig;
use crate::sysfs::SysFs;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum TopologySource {
    Detected,
    ConfigFallback,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ClusterInfo {
    pub policy: String,
    pub cpus: Vec<u32>,
    pub available_freqs: Vec<u32>,
}

impl ClusterInfo {
    /// 将目标频率向下对齐到硬件可用离散频点，并保证不低于 min_khz。
    pub fn clamp_freq(&self, target_khz: u32, min_khz: u32) -> u32 {
        let target = target_khz.max(min_khz);
        if self.available_freqs.is_empty() {
            return target;
        }
        let mut chosen = *self.available_freqs.first().unwrap();
        for f in &self.available_freqs {
            if *f <= target {
                chosen = *f;
            } else {
                break;
            }
        }
        chosen
    }
}

#[derive(Debug, Clone)]
pub struct Topology {
    pub perf: ClusterInfo,
    pub prime: ClusterInfo,
    pub source: TopologySource,
    pub warnings: Vec<String>,
}

pub fn parse_cpu_list(text: &str) -> Vec<u32> {
    let mut set = BTreeSet::new();
    for part in text.split(|c: char| c == ',' || c.is_whitespace()) {
        let part = part.trim();
        if part.is_empty() {
            continue;
        }
        if let Some((a, b)) = part.split_once('-') {
            if let (Ok(a), Ok(b)) = (a.trim().parse::<u32>(), b.trim().parse::<u32>()) {
                for cpu in a..=b {
                    set.insert(cpu);
                }
            }
        } else if let Ok(v) = part.parse::<u32>() {
            set.insert(v);
        }
    }
    set.into_iter().collect()
}

pub fn parse_freq_list(text: &str) -> Vec<u32> {
    let mut freqs: Vec<u32> = text
        .split_whitespace()
        .filter_map(|tok| tok.parse::<u32>().ok())
        .collect();
    freqs.sort_unstable();
    freqs.dedup();
    freqs
}

fn read_cpu_metric(sys: &SysFs, cpu_root: &str, cpu: u32) -> Option<u64> {
    let cap = format!("{}/cpu{}/cpu_capacity", cpu_root, cpu);
    if let Ok(v) = sys.read_i64(&cap) {
        if v > 0 {
            return Some(v as u64);
        }
    }
    let freq = format!("{}/cpu{}/cpufreq/cpuinfo_max_freq", cpu_root, cpu);
    sys.read_i64(&freq).ok().filter(|v| *v > 0).map(|v| v as u64)
}

fn find_policy(sys: &SysFs, cpu_root: &str, target_cpus: &[u32], fallback: &str) -> String {
    let cpufreq_dir = sys.host_path(&format!("{}/cpufreq", cpu_root));
    if let Ok(entries) = fs::read_dir(&cpufreq_dir) {
        let mut names: Vec<String> = entries
            .flatten()
            .map(|e| e.file_name().to_string_lossy().to_string())
            .filter(|n| n.starts_with("policy"))
            .collect();
        names.sort();
        for name in names {
            let base = format!("{}/cpufreq/{}", cpu_root, name);
            let related = sys
                .read_trimmed(&format!("{}/related_cpus", base))
                .or_else(|_| sys.read_trimmed(&format!("{}/affected_cpus", base)))
                .unwrap_or_default();
            let cpus = parse_cpu_list(&related);
            if !cpus.is_empty() && target_cpus.iter().all(|c| cpus.contains(c)) {
                return name;
            }
        }
    }
    fallback.to_string()
}

fn read_available_freqs(sys: &SysFs, cpu_root: &str, policy: &str) -> Vec<u32> {
    let base = format!("{}/cpufreq/{}", cpu_root, policy);
    if let Ok(text) = sys.read_trimmed(&format!("{}/scaling_available_frequencies", base)) {
        let freqs = parse_freq_list(&text);
        if !freqs.is_empty() {
            return freqs;
        }
    }
    if let Ok(text) = sys.read_trimmed(&format!("{}/stats/time_in_state", base)) {
        let mut freqs: Vec<u32> = text
            .lines()
            .filter_map(|line| line.split_whitespace().next())
            .filter_map(|tok| tok.parse::<u32>().ok())
            .collect();
        freqs.sort_unstable();
        freqs.dedup();
        return freqs;
    }
    Vec::new()
}

/// 自动探测 2+6 拓扑：容量/最高频率最高的 2 个 CPU 为 Prime，其余为 Perf。
/// 探测失败或形状不符合预期时回退到配置并给出 warnings。
pub fn detect(sys: &SysFs, cfg: &TopologyConfig) -> Topology {
    let cpu_root = "/sys/devices/system/cpu";
    let mut warnings = Vec::new();
    let possible_text = sys.read_trimmed(&format!("{}/possible", cpu_root)).unwrap_or_default();
    let mut cpus = parse_cpu_list(&possible_text);
    if cpus.is_empty() {
        let set: BTreeSet<u32> = cfg.perf_cpus.iter().chain(cfg.prime_cpus.iter()).copied().collect();
        cpus = set.into_iter().collect();
    }

    let mut detected_prime: Vec<u32> = Vec::new();
    let mut metrics: Vec<(u32, u64)> = Vec::new();
    for cpu in &cpus {
        if let Some(metric) = read_cpu_metric(sys, cpu_root, *cpu) {
            metrics.push((*cpu, metric));
        }
    }
    if let Some(max_metric) = metrics.iter().map(|(_, m)| *m).max() {
        let max_group: Vec<u32> = metrics.iter().filter(|(_, m)| *m == max_metric).map(|(c, _)| *c).collect();
        if max_group.len() == 2 && cpus.len() >= 4 && max_group.len() < cpus.len() {
            detected_prime = max_group;
        } else if !metrics.is_empty() {
            warnings.push(format!(
                "cpu capacity detection produced {} prime candidates (expected 2), fallback to config",
                max_group.len()
            ));
        }
    }

    let (perf_cpus, prime_cpus, source) = if detected_prime.len() == 2 {
        let perf: Vec<u32> = cpus.iter().filter(|c| !detected_prime.contains(c)).copied().collect();
        let detected = (perf, detected_prime);
        let config_match = detected.0 == cfg.perf_cpus && detected.1 == cfg.prime_cpus;
        if !config_match {
            warnings.push(format!(
                "detected topology {}|{} differs from config {}|{}, using detected",
                fmt_cpus(&detected.0),
                fmt_cpus(&detected.1),
                fmt_cpus(&cfg.perf_cpus),
                fmt_cpus(&cfg.prime_cpus)
            ));
        }
        (detected.0, detected.1, TopologySource::Detected)
    } else {
        warnings.push("topology detection unavailable, using config fallback".to_string());
        (
            cfg.perf_cpus.clone(),
            cfg.prime_cpus.clone(),
            TopologySource::ConfigFallback,
        )
    };

    let perf_policy = find_policy(sys, cpu_root, &perf_cpus, "policy0");
    let prime_policy = find_policy(sys, cpu_root, &prime_cpus, "policy6");
    let perf = ClusterInfo {
        available_freqs: read_available_freqs(sys, cpu_root, &perf_policy),
        policy: perf_policy,
        cpus: perf_cpus,
    };
    let prime = ClusterInfo {
        available_freqs: read_available_freqs(sys, cpu_root, &prime_policy),
        policy: prime_policy,
        cpus: prime_cpus,
    };

    Topology {
        perf,
        prime,
        source,
        warnings,
    }
}

fn fmt_cpus(cpus: &[u32]) -> String {
    cpus.iter().map(|c| c.to_string()).collect::<Vec<_>>().join(",")
}

#[cfg(test)]
mod tests {
    use super::*;

    fn setup_mock(name: &str) -> (SysFs, std::path::PathBuf) {
        let root = std::env::temp_dir().join(format!(
            "k90-topo-{}-{}-{}",
            name,
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let cpu = root.join("sys/devices/system/cpu");
        fs::create_dir_all(cpu.join("cpufreq/policy0")).unwrap();
        fs::create_dir_all(cpu.join("cpufreq/policy6")).unwrap();
        fs::write(cpu.join("possible"), "0-7\n").unwrap();
        for c in 0..8 {
            let dir = cpu.join(format!("cpu{}", c));
            fs::create_dir_all(&dir).unwrap();
            let cap = if c >= 6 { 1024 } else { 800 };
            fs::write(dir.join("cpu_capacity"), format!("{}\n", cap)).unwrap();
        }
        let policy0 = cpu.join("cpufreq/policy0");
        let policy6 = cpu.join("cpufreq/policy6");
        fs::write(policy0.join("related_cpus"), "0 1 2 3 4 5\n").unwrap();
        fs::write(policy6.join("related_cpus"), "6 7\n").unwrap();
        fs::write(
            policy0.join("scaling_available_frequencies"),
            "556800 1996800 2745600 2918400 3072000 3321600\n",
        )
        .unwrap();
        fs::write(
            policy6.join("scaling_available_frequencies"),
            "1017600 2438400 3283200 3513600 4089600 4320000\n",
        )
        .unwrap();
        (SysFs::new(&root, false), root)
    }

    #[test]
    fn detects_2_plus_6_and_policies() {
        let (sys, root) = setup_mock("detect");
        let mut cfg = TopologyConfig::default();
        cfg.perf_cpus = vec![0, 1, 2, 3, 4, 5];
        cfg.prime_cpus = vec![6, 7];
        let topo = detect(&sys, &cfg);
        assert_eq!(topo.source, TopologySource::Detected);
        assert_eq!(topo.perf.cpus, vec![0, 1, 2, 3, 4, 5]);
        assert_eq!(topo.prime.cpus, vec![6, 7]);
        assert_eq!(topo.perf.policy, "policy0");
        assert_eq!(topo.prime.policy, "policy6");
        assert_eq!(topo.perf.clamp_freq(3_000_000, 556_800), 2_918_400);
        assert_eq!(topo.prime.clamp_freq(4_000_000, 1_017_600), 3_513_600);
        assert_eq!(topo.prime.clamp_freq(100_000, 1_017_600), 1_017_600);
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn parses_cpu_lists() {
        assert_eq!(parse_cpu_list("0-3,6-7"), vec![0, 1, 2, 3, 6, 7]);
        assert_eq!(parse_cpu_list("0 1 2"), vec![0, 1, 2]);
        assert_eq!(parse_freq_list("3000 1000 2000 1000"), vec![1000, 2000, 3000]);
    }
}
