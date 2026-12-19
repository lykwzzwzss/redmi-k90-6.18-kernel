//! k90-optd — Redmi K90 (SM8750 / 8E) + Linux 6.18 统一优化控制大脑

fn main() {
    let args = std::env::args().skip(1);
    let cli = match k90_optd::cli::parse_args(args) {
        Ok(cli) => cli,
        Err(err) => {
            eprintln!("error: {}\n\n{}", err, k90_optd::cli::USAGE);
            std::process::exit(2);
        }
    };
    if cli.help {
        print!("{}", k90_optd::cli::USAGE);
        return;
    }
    if cli.version {
        println!("k90-optd {}", env!("CARGO_PKG_VERSION"));
        return;
    }
    if let Err(err) = k90_optd::runtime::run(cli) {
        eprintln!("[k90-optd] fatal: {}", err);
        std::process::exit(1);
    }
}
