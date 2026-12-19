//! 命令行参数解析（零依赖）。

use std::path::PathBuf;

pub const USAGE: &str = "k90-optd - Redmi K90 (SM8750 / Linux 6.18) unified optimizer daemon\n\n\
USAGE:\n\
    k90-optd [OPTIONS]\n\n\
OPTIONS:\n\
    --config <toml>       配置文件路径（默认 config/sm8750_k90.toml）\n\
    --dry-run             只读观测，打印拟执行动作但不写入任何 sysfs/cgroup\n\
    --mock-sysfs <dir>    使用离线仿真根目录替代 /，用于无设备测试\n\
    --once                只执行一个控制周期后退出（离线验收用）\n\
    --interval-ms <ms>    主循环周期（默认 500ms）\n\
    -h, --help            显示帮助\n\
    -V, --version         显示版本\n";

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Cli {
    pub config: PathBuf,
    pub dry_run: bool,
    pub mock_sysfs: Option<PathBuf>,
    pub once: bool,
    pub interval_ms: Option<u64>,
    pub help: bool,
    pub version: bool,
}

impl Default for Cli {
    fn default() -> Self {
        Self {
            config: PathBuf::from("config/sm8750_k90.toml"),
            dry_run: false,
            mock_sysfs: None,
            once: false,
            interval_ms: None,
            help: false,
            version: false,
        }
    }
}

fn take_value<I: Iterator<Item = String>>(
    iter: &mut I,
    inline_value: &Option<String>,
    flag: &str,
) -> Result<String, String> {
    if let Some(v) = inline_value.clone() {
        Ok(v)
    } else {
        iter.next().ok_or_else(|| format!("{} requires a value", flag))
    }
}

pub fn parse_args<I>(args: I) -> Result<Cli, String>
where
    I: IntoIterator<Item = String>,
{
    let mut cli = Cli::default();
    let mut iter = args.into_iter();
    while let Some(arg) = iter.next() {
        let (name, inline_value) = match arg.split_once('=') {
            Some((n, v)) if n.starts_with("--") => (n.to_string(), Some(v.to_string())),
            _ => (arg.clone(), None),
        };
        match name.as_str() {
            "--config" => cli.config = PathBuf::from(take_value(&mut iter, &inline_value, "--config")?),
            "--dry-run" => cli.dry_run = true,
            "--mock-sysfs" => {
                cli.mock_sysfs = Some(PathBuf::from(take_value(
                    &mut iter,
                    &inline_value,
                    "--mock-sysfs",
                )?))
            }
            "--once" => cli.once = true,
            "--interval-ms" => {
                let raw = take_value(&mut iter, &inline_value, "--interval-ms")?;
                let ms = raw
                    .parse::<u64>()
                    .map_err(|_| format!("invalid --interval-ms value: {}", raw))?;
                if !(20..=60_000).contains(&ms) {
                    return Err(format!("--interval-ms out of range (20..60000): {}", ms));
                }
                cli.interval_ms = Some(ms);
            }
            "-h" | "--help" => cli.help = true,
            "-V" | "--version" => cli.version = true,
            other => return Err(format!("unknown argument: {}", other)),
        }
    }
    Ok(cli)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn args(items: &[&str]) -> Vec<String> {
        items.iter().map(|s| s.to_string()).collect()
    }

    #[test]
    fn parses_required_flags() {
        let cli = parse_args(args(&[
            "--config",
            "/tmp/a.toml",
            "--dry-run",
            "--mock-sysfs=/tmp/mock",
            "--once",
            "--interval-ms",
            "250",
        ]))
        .unwrap();
        assert_eq!(cli.config, PathBuf::from("/tmp/a.toml"));
        assert!(cli.dry_run);
        assert_eq!(cli.mock_sysfs, Some(PathBuf::from("/tmp/mock")));
        assert!(cli.once);
        assert_eq!(cli.interval_ms, Some(250));
    }

    #[test]
    fn rejects_unknown_and_missing_values() {
        assert!(parse_args(args(&["--bogus"])).is_err());
        assert!(parse_args(args(&["--config"])).is_err());
        assert!(parse_args(args(&["--interval-ms", "1"])).is_err());
    }
}
