//! Android packages.list 解析：uid -> 包名映射。

use std::collections::HashMap;

use k90_common::sysfs::SysFs;

pub fn parse_packages_list(text: &str) -> HashMap<u32, String> {
    let mut map = HashMap::new();
    for line in text.lines() {
        let mut fields = line.split_whitespace();
        let pkg = match fields.next() {
            Some(p) => p,
            None => continue,
        };
        let uid = match fields.next().and_then(|v| v.parse::<u32>().ok()) {
            Some(u) => u,
            None => continue,
        };
        map.entry(uid).or_insert_with(|| pkg.to_string());
    }
    map
}

pub fn read_packages(sys: &SysFs, packages_list: &str) -> HashMap<u32, String> {
    match sys.read_trimmed(packages_list) {
        Ok(text) => parse_packages_list(&text),
        Err(_) => HashMap::new(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_package_lines() {
        let text = "com.example.game 10200 0 /data/user/0/com.example.game default:targetSdkVersion=34\n\
                    com.android.systemui 1000 1000 /data/system default\n\
                    badline\n";
        let map = parse_packages_list(text);
        assert_eq!(map.get(&10200).map(String::as_str), Some("com.example.game"));
        assert_eq!(map.get(&1000).map(String::as_str), Some("com.android.systemui"));
        assert_eq!(map.len(), 2);
    }
}
