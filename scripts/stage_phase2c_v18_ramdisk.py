#!/usr/bin/env python3
"""Stage Phase 2C-v18 vendor ramdisk modules and minimal load metadata.

Baseline: v17 188 modules + reboot-mode.ko + qcom-pon.ko = 190.
Battery candidate: baseline additions + qti_battery_charger.ko = 191.

Only new .ko files and modules.load / modules.load.recovery / modules.dep /
modules.alias are changed.  modules.softdep is only touched if a new module
declares a soft dependency; modules.blocklist is never touched.  No MCA code.
"""
import argparse
import hashlib
import os
import shutil
import struct
import sys
from pathlib import Path

EXPECTED_VERMAGIC = "6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64"
BASE_MODULE_COUNT = 188
ANCHOR = "pm8941-pwrkey.ko"
PRE_ANCHOR = ["reboot-mode.ko", "qcom-pon.ko"]
CANDIDATE_APPEND = "qti_battery_charger.ko"


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read_elf_sections(path):
    data = Path(path).read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 2:
        raise RuntimeError(f"not ELF64: {path}")
    shoff = struct.unpack_from("<Q", data, 0x28)[0]
    shentsize = struct.unpack_from("<H", data, 0x3A)[0]
    shnum = struct.unpack_from("<H", data, 0x3C)[0]
    shstrndx = struct.unpack_from("<H", data, 0x3E)[0]
    sections = []
    for i in range(shnum):
        off = shoff + i * shentsize
        sh = struct.unpack_from("<IIQQQQIIQQ", data, off)
        sections.append({
            "name_off": sh[0], "type": sh[1], "flags": sh[2], "addr": sh[3],
            "offset": sh[4], "size": sh[5], "link": sh[6], "info": sh[7],
            "align": sh[8], "entsize": sh[9],
        })
    shstr = sections[shstrndx]
    shstr_data = data[shstr["offset"]:shstr["offset"] + shstr["size"]]
    for s in sections:
        end = shstr_data.find(b"\x00", s["name_off"])
        s["name"] = shstr_data[s["name_off"]:end].decode(errors="replace")
    return data, sections


def parse_modinfo(path):
    data, sections = read_elf_sections(path)
    raw = None
    for s in sections:
        if s["name"] == ".modinfo":
            raw = data[s["offset"]:s["offset"] + s["size"]]
            break
    info = {}
    for item in (raw or b"").split(b"\x00"):
        if not item:
            continue
        text = item.decode("utf-8", errors="replace")
        if "=" not in text:
            continue
        key, value = text.split("=", 1)
        info.setdefault(key, []).append(value)
    return info


def split_lines(path):
    return Path(path).read_text().splitlines()


def write_lines(path, lines):
    Path(path).write_text("\n".join(lines) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base-ramdisk", required=True)
    ap.add_argument("--out-ramdisk", required=True)
    ap.add_argument("--reboot-mode", required=True)
    ap.add_argument("--qcom-pon", required=True)
    ap.add_argument("--qti-battery-charger")
    ap.add_argument("--evidence-dir", required=True)
    ap.add_argument("--variant", choices=["baseline", "candidate"], required=True)
    args = ap.parse_args()

    base = Path(args.base_ramdisk)
    out = Path(args.out_ramdisk)
    evid = Path(args.evidence_dir)
    evid.mkdir(parents=True, exist_ok=True)
    if out.exists():
        shutil.rmtree(out)
    shutil.copytree(base, out, symlinks=True)
    for root, dirs, files in os.walk(out):
        for d in dirs:
            os.chmod(os.path.join(root, d), 0o755)
        for f in files:
            os.chmod(os.path.join(root, f), 0o644)

    mods_dir = out / "lib" / "modules"
    base_mods = sorted(p.name for p in (base / "lib" / "modules").glob("*.ko"))
    if len(base_mods) != BASE_MODULE_COUNT:
        raise SystemExit(f"base module count {len(base_mods)} != {BASE_MODULE_COUNT}")

    additions = PRE_ANCHOR + ([CANDIDATE_APPEND] if args.variant == "candidate" else [])
    if args.variant == "baseline" and args.qti_battery_charger:
        raise SystemExit("baseline variant must not receive qti_battery_charger")
    if args.variant == "candidate" and not args.qti_battery_charger:
        raise SystemExit("candidate variant requires qti_battery_charger")
    source_for = {
        "reboot-mode.ko": args.reboot_mode,
        "qcom-pon.ko": args.qcom_pon,
        "qti_battery_charger.ko": args.qti_battery_charger,
    }
    for filename in additions:
        src = Path(source_for[filename])
        if not src.is_file():
            raise SystemExit(f"missing new module: {src}")
        if (mods_dir / filename).exists():
            raise SystemExit(f"{filename} already exists in base ramdisk")
        shutil.copy2(src, mods_dir / filename)
        os.chmod(mods_dir / filename, 0o644)

    final_mods = sorted(p.name for p in mods_dir.glob("*.ko"))
    expected_count = 190 if args.variant == "baseline" else 191
    if len(final_mods) != expected_count:
        raise SystemExit(f"final module count {len(final_mods)} != {expected_count}")
    if set(final_mods) != set(base_mods) | set(additions):
        raise SystemExit("unexpected final module set")

    info = {}
    name_to_file = {}
    for name in final_mods:
        md = parse_modinfo(mods_dir / name)
        info[name] = md
        modname = md.get("name", [""])[0]
        if not modname:
            raise SystemExit(f"missing name in {name}")
        # modpost may spell a dependency with a hyphen (e.g. reboot-mode)
        # while the module name uses an underscore (reboot_mode).  Index both
        # spellings and the file stem so dependency lookup is unambiguous.
        for key in {modname, modname.replace("-", "_"), Path(name).stem, Path(name).stem.replace("-", "_")}:
            if key in name_to_file and name_to_file[key] != name:
                raise SystemExit(f"module name collision for {key}: {name_to_file[key]} vs {name}")
            name_to_file[key] = name

    direct_deps = {}
    for filename in additions:
        deps = []
        for field in info[filename].get("depends", []):
            for dep in field.split(","):
                dep = dep.strip()
                if dep:
                    deps.append(dep)
        files = []
        for dep in deps:
            key = dep.replace("-", "_")
            if key not in name_to_file:
                raise SystemExit(f"UNMET_DEP: {filename} depends on {dep}, no module in set")
            files.append(name_to_file[key])
        direct_deps[filename] = sorted(set(files))
        if info[filename].get("vermagic", [""])[0] != EXPECTED_VERMAGIC:
            raise SystemExit(f"bad vermagic in {filename}: {info[filename].get('vermagic')}")

    # modules.load / modules.load.recovery
    base_load = split_lines(base / "lib" / "modules" / "modules.load")
    base_recovery = split_lines(base / "lib" / "modules" / "modules.load.recovery")
    if base_load != base_recovery:
        raise SystemExit("base modules.load and modules.load.recovery differ")
    if len(base_load) != BASE_MODULE_COUNT or len(set(base_load)) != BASE_MODULE_COUNT:
        raise SystemExit("base modules.load is not a unique list of 188 modules")
    if set(base_load) != set(base_mods):
        raise SystemExit("base modules.load set != base .ko set")

    load = list(base_load)
    anchor_index = load.index(ANCHOR)
    for offset, filename in enumerate(PRE_ANCHOR):
        load.insert(anchor_index + offset, filename)
    if args.variant == "candidate":
        load.append(CANDIDATE_APPEND)
    if len(load) != expected_count or len(set(load)) != expected_count:
        raise SystemExit("final modules.load length/uniqueness mismatch")
    if [x for x in load if x in base_load] != base_load:
        raise SystemExit("existing 188 module relative order changed")
    for name in additions:
        pos = load.index(name)
        for dep in direct_deps[name]:
            if load.index(dep) >= pos:
                raise SystemExit(f"load order violation: {name} before dep {dep}")
    write_lines(mods_dir / "modules.load", load)
    write_lines(mods_dir / "modules.load.recovery", load)

    # modules.dep: preserve existing lines, append one direct-dependency line per
    # new module. New-module dependencies are verified against the final set.
    dep_lines = split_lines(base / "lib" / "modules" / "modules.dep")
    existing_dep_keys = {line.split(":", 1)[0] for line in dep_lines}
    added_dep_lines = []
    for filename in additions:
        key = f"/lib/modules/{filename}"
        if key in existing_dep_keys:
            raise SystemExit(f"modules.dep already has {key}")
        deps = " ".join(f"/lib/modules/{d}" for d in direct_deps[filename])
        line = key + ":" + ((" " + deps) if deps else "")
        added_dep_lines.append(line)
        dep_lines.append(line)
    write_lines(mods_dir / "modules.dep", dep_lines)

    # modules.alias: append aliases declared by the new modules.
    alias_lines = split_lines(base / "lib" / "modules" / "modules.alias")
    existing_aliases = set(alias_lines)
    added_alias_lines = []
    for filename in additions:
        modname = info[filename]["name"][0]
        for alias in info[filename].get("alias", []):
            line = f"alias {alias} {modname}"
            if line in existing_aliases:
                raise SystemExit(f"duplicate modules.alias line: {line}")
            alias_lines.append(line)
            existing_aliases.add(line)
            added_alias_lines.append(line)
    write_lines(mods_dir / "modules.alias", alias_lines)

    # Soft dependencies: append only if a new module declares one.
    softdep_lines = split_lines(base / "lib" / "modules" / "modules.softdep")
    original_softdep = (base / "lib" / "modules" / "modules.softdep").read_bytes()
    added_softdep_lines = []
    for filename in additions:
        modname = info[filename]["name"][0]
        for value in info[filename].get("softdep", []):
            line = f"softdep {modname} {value}"
            if line not in softdep_lines:
                softdep_lines.append(line)
                added_softdep_lines.append(line)
    if added_softdep_lines:
        write_lines(mods_dir / "modules.softdep", softdep_lines)

    # No other file may change except new .ko files and metadata files.
    expected_changed = {
        "lib/modules/modules.load", "lib/modules/modules.load.recovery",
        "lib/modules/modules.dep", "lib/modules/modules.alias",
    }
    if added_softdep_lines:
        expected_changed.add("lib/modules/modules.softdep")
    expected_added = {f"lib/modules/{x}" for x in additions}

    def hashes(root):
        result = {}
        for p in Path(root).rglob("*"):
            if p.is_file():
                result[str(p.relative_to(root))] = hashlib.sha256(p.read_bytes()).hexdigest()
        return result

    old = hashes(base)
    new = hashes(out)
    added = sorted(set(new) - set(old))
    removed = sorted(set(old) - set(new))
    changed = sorted(k for k in old if new[k] != old[k])
    if set(added) != expected_added:
        raise SystemExit(f"unexpected added files: {sorted(set(added) ^ expected_added)}")
    if removed:
        raise SystemExit(f"unexpected removed files: {removed}")
    if set(changed) != expected_changed:
        raise SystemExit(f"unexpected changed files: {sorted(set(changed) ^ expected_changed)}")
    if not all(old[k] == new[k] for k in old if k.endswith(".ko")):
        raise SystemExit("a base .ko changed byte content")
    if (base / "lib" / "modules" / "modules.blocklist").read_bytes() != (mods_dir / "modules.blocklist").read_bytes():
        raise SystemExit("modules.blocklist changed")
    if not added_softdep_lines and original_softdep != (mods_dir / "modules.softdep").read_bytes():
        raise SystemExit("modules.softdep changed without declared softdep")

    # Evidence
    primary = "PHASE2C_V18_BASELINE" if args.variant == "baseline" else "PHASE2C_V18_BATTERY_CANDIDATE"
    with open(evid / f"stage_{args.variant}.txt", "w") as f:
        f.write(f"variant={args.variant}\n")
        f.write(f"ramdisk_base={base}\n")
        f.write(f"ramdisk_out={out}\n")
        f.write(f"base_modules={BASE_MODULE_COUNT}\n")
        f.write(f"final_modules={len(final_mods)}\n")
        f.write(f"new_modules={','.join(additions)}\n")
        f.write(f"files_base={len(old)}\n")
        f.write(f"files_final={len(new)}\n")
        f.write(f"ramdisk_size_bytes={sum(p.stat().st_size for p in out.rglob('*') if p.is_file())}\n")
        f.write(f"modules_load_anchor_before={ANCHOR}\n")
        f.write(f"load_insert_order={','.join(PRE_ANCHOR)}\n")
        if args.variant == "candidate":
            f.write("load_append=qti_battery_charger.ko\n")
        f.write("base_188_relative_order_preserved=PASS\n")
        f.write("base_188_ko_byte_identical=PASS\n")
        f.write("all_new_module_direct_deps_precede_module_in_load=PASS\n")
        f.write(f"changed_files={','.join(changed)}\n")
        f.write(f"added_files={','.join(added)}\n")
        f.write("removed_files=0\n")
        for line in added_dep_lines:
            f.write("modules_dep_added=" + line + "\n")
        for line in added_alias_lines:
            f.write("modules_alias_added=" + line + "\n")
        for line in added_softdep_lines:
            f.write("modules_softdep_added=" + line + "\n")
        f.write("modules_softdep_unchanged=" + ("no" if added_softdep_lines else "yes") + "\n")
        f.write("modules_blocklist_unchanged=yes\n")

    with open(evid / f"new_modules_{args.variant}.txt", "w") as f:
        for filename in additions:
            path = mods_dir / filename
            md = info[filename]
            f.write(f"file={filename}\n")
            f.write(f"sha256={sha256(path)}\n")
            f.write(f"size={path.stat().st_size}\n")
            f.write(f"name={md.get('name', [''])[0]}\n")
            f.write(f"depends={','.join(md.get('depends', []))}\n")
            f.write(f"direct_dependency_files={','.join(direct_deps[filename])}\n")
            f.write(f"vermagic={md.get('vermagic', [''])[0]}\n")
            f.write(f"license={md.get('license', [''])[0]}\n")
            for alias in md.get("alias", []):
                f.write(f"alias={alias}\n")
            for softdep in md.get("softdep", []):
                f.write(f"softdep={softdep}\n")
            f.write(f"load_index={load.index(filename)}\n")

    print((evid / f"stage_{args.variant}.txt").read_text(), end="")
    print((evid / f"new_modules_{args.variant}.txt").read_text(), end="")
    print(f"{primary}_STAGE=PASS")


if __name__ == "__main__":
    main()
