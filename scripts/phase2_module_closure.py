#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""Phase 2 6.18 module closure: Phase 1 vendor_boot + Phase 2 vendor_dlkm."""
import argparse
import hashlib
import heapq
import json
import os
import shutil
import struct
import subprocess
import sys
from collections import defaultdict

VMLINUX_SYMVERS = 'bazel-out/k8-fastbuild/bin/common/kernel_aarch64/Module.symvers'
EXPECTED_VERMAGIC = '6.18.39-android17-6-maybe-dirty-4k SMP preempt mod_unload modversions aarch64'
EXCLUDED_REAL_WALT = '//soc-repo:sun_perf/kernel/sched/walt/sched-walt'


def run(cmd):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if p.returncode != 0:
        raise RuntimeError('command failed: %s\n%s' % (' '.join(cmd), p.stderr))
    return p.stdout


def read_sections(path):
    data = open(path, 'rb').read()
    if data[:4] != b'\x7fELF' or data[4] != 2:
        raise RuntimeError('not ELF64: ' + path)
    e_shoff = struct.unpack_from('<Q', data, 0x28)[0]
    e_shentsize = struct.unpack_from('<H', data, 0x3a)[0]
    e_shnum = struct.unpack_from('<H', data, 0x3c)[0]
    e_shstrndx = struct.unpack_from('<H', data, 0x3e)[0]
    secs = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        sh = struct.unpack_from('<IIQQQQIIQQ', data, off)
        secs.append({'name_off': sh[0], 'type': sh[1], 'flags': sh[2],
                     'addr': sh[3], 'offset': sh[4], 'size': sh[5],
                     'link': sh[6], 'info': sh[7], 'align': sh[8], 'entsize': sh[9]})
    shstr = secs[e_shstrndx]
    shstr_data = data[shstr['offset']:shstr['offset'] + shstr['size']]
    for s in secs:
        end = shstr_data.find(b'\x00', s['name_off'])
        s['name'] = shstr_data[s['name_off']:end].decode(errors='replace')
    return data, secs


def section_data(data, secs, name):
    for s in secs:
        if s['name'] == name:
            return data[s['offset']:s['offset'] + s['size']]
    return None


def parse_modinfo(path):
    data, secs = read_sections(path)
    raw = section_data(data, secs, '.modinfo') or b''
    info = {}
    for item in raw.split(b'\x00'):
        if not item:
            continue
        text = item.decode('utf-8', errors='replace')
        if '=' in text:
            k, v = text.split('=', 1)
            info.setdefault(k, []).append(v)
    return info


def parse_versions(path):
    data, secs = read_sections(path)
    raw = section_data(data, secs, '__versions') or b''
    entries = []
    if len(raw) % 64 != 0:
        raise RuntimeError('bad __versions size in ' + path)
    for off in range(0, len(raw), 64):
        crc = struct.unpack_from('<Q', raw, off)[0]
        name = raw[off + 8:off + 64].split(b'\x00', 1)[0].decode(errors='replace')
        entries.append((name, crc))
    return entries


def parse_exports(path):
    data, secs = read_sections(path)
    symtab = None
    for s in secs:
        if s['name'] == '.symtab':
            symtab = s
            break
    if symtab is None:
        return {}
    strtab = secs[symtab['link']]
    strdata = data[strtab['offset']:strtab['offset'] + strtab['size']]
    crcs = {}
    ksyms = set()
    for i in range(symtab['size'] // 24):
        off = symtab['offset'] + i * 24
        st_name, st_info, st_other, st_shndx, st_value, st_size = struct.unpack_from('<IBBHQQ', data, off)
        if not st_name or st_shndx == 0:
            continue
        end = strdata.find(b'\x00', st_name)
        name = strdata[st_name:end].decode(errors='replace')
        if name.startswith('__crc_'):
            sec = secs[st_shndx]
            if sec['offset'] + st_value + 4 <= len(data):
                crcs[name[6:]] = struct.unpack_from('<I', data, sec['offset'] + st_value)[0]
        elif name.startswith('__ksymtab_'):
            ksyms.add(name[9:])
    exports = {sym: crcs.get(sym) for sym in ksyms}
    for sym, crc in crcs.items():
        if sym not in exports:
            exports[sym] = crc
    return exports


def nm_undefined(path, nm):
    out = run([nm, '-u', path])
    syms = set()
    for line in out.splitlines():
        parts = line.split()
        if parts:
            syms.add(parts[-1])
    return syms


def parse_symvers(path):
    rows = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            parts = line.split('\t')
            if len(parts) < 2:
                parts = line.split()
            crc = int(parts[0], 16)
            sym = parts[1]
            mod = parts[2] if len(parts) > 2 else 'vmlinux'
            rows.append((sym, crc & 0xffffffff, mod))
    return rows


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--execroot', required=True)
    ap.add_argument('--phase1-tsv', required=True)
    ap.add_argument('--phase2-tsv', required=True)
    ap.add_argument('--extra-tsv',
                    help='optional capture/debug modules appended as phase 3 (filename, target, artifact)')
    ap.add_argument('--out', required=True)
    ap.add_argument('--modules-out')
    ap.add_argument('--gki-root', required=True)
    ap.add_argument('--nm', default='/usr/bin/nm')
    ap.add_argument('--allinone', action='store_true',
                    help='copy every module and write complete manifests for a vendor_boot ramdisk')
    args = ap.parse_args()

    execroot = os.path.abspath(args.execroot)
    gki_root = os.path.abspath(args.gki_root)
    outdir = os.path.abspath(args.out)
    evdir = os.path.join(outdir, 'evidence')
    os.makedirs(evdir, exist_ok=True)

    entries = []
    seen_filenames = {}
    with open(args.phase1_tsv) as f:
        for line in f:
            line = line.rstrip('\n')
            if not line or line.startswith('filename\t'):
                continue
            parts = line.split('\t')
            if len(parts) < 5:
                continue
            filename, group, target, artifact = parts[0], parts[1], parts[2], parts[3]
            if target == EXCLUDED_REAL_WALT:
                continue
            entries.append({'group': group, 'target': target, 'filename': filename,
                            'relpath': artifact, 'path': os.path.join(execroot, artifact),
                            'phase': 1})
    with open(args.phase2_tsv) as f:
        for line in f:
            line = line.rstrip('\n')
            if not line or line.startswith('filename\t'):
                continue
            parts = line.split('\t')
            if len(parts) < 3:
                continue
            filename, target, artifact = parts[0], parts[1], parts[2]
            entries.append({'group': 'sun_perf_p2', 'target': target, 'filename': filename,
                            'relpath': artifact, 'path': os.path.join(execroot, artifact),
                            'phase': 2})

    if args.extra_tsv:
        with open(args.extra_tsv) as f:
            for line in f:
                line = line.rstrip('\n')
                if not line or line.startswith('filename\t'):
                    continue
                parts = line.split('\t')
                if len(parts) < 3:
                    continue
                filename, target, artifact = parts[0], parts[1], parts[2]
                entries.append({'group': 'capture_extra', 'target': target, 'filename': filename,
                                'relpath': artifact, 'path': os.path.join(execroot, artifact),
                                'phase': 3})

    # A Phase 2 entry may replace a Phase 1 module of the same filename
    # (new arm_smmu.ko and the real synx ipclite.ko replacing the Phase 1 stub).
    phase2_filenames = {e['filename'] for e in entries if e['phase'] == 2}
    overrides = [{'filename': e['filename'], 'phase1_target': e['target'],
                  'phase2_target': next(x['target'] for x in entries if x['phase'] == 2 and x['filename'] == e['filename'])}
                 for e in entries if e['phase'] == 1 and e['filename'] in phase2_filenames]
    entries = [e for e in entries if not (e['phase'] == 1 and e['filename'] in phase2_filenames)]

    for e in entries:
        if e['group'] == 'gki':
            e['gki_field'] = os.path.relpath(e['path'], gki_root)
            if e['gki_field'].endswith('.ko'):
                e['gki_field'] = e['gki_field'][:-3]
        if not os.path.isfile(e['path']):
            raise RuntimeError('missing module: ' + e['path'])
        if e['filename'] in seen_filenames:
            raise RuntimeError('duplicate module filename %s: %s and %s' % (e['filename'], seen_filenames[e['filename']], e['target']))
        seen_filenames[e['filename']] = e['target']

    symvers_rows = parse_symvers(os.path.join(execroot, VMLINUX_SYMVERS))
    providers = defaultdict(list)
    symvers_gki = defaultdict(list)
    for sym, crc, mod in symvers_rows:
        if mod == 'vmlinux':
            providers[sym].append({'provider': 'vmlinux', 'kind': 'vmlinux', 'crc': crc})
        else:
            symvers_gki[sym].append({'field': mod, 'crc': crc, 'path': os.path.join(gki_root, mod + '.ko')})

    modules = []
    name_map = {}
    for e in entries:
        info = parse_modinfo(e['path'])
        m = {'entry': e, 'info': info, 'exports': parse_exports(e['path']), 'versions': parse_versions(e['path']), 'undef': nm_undefined(e['path'], args.nm)}
        m['name'] = (info.get('name') or [os.path.splitext(e['filename'])[0]])[0]
        m['vermagic'] = (info.get('vermagic') or [''])[0]
        m['meta_depends'] = []
        for d in info.get('depends', []):
            if d:
                m['meta_depends'].extend([x for x in d.split(',') if x])
        m['aliases'] = info.get('alias', [])
        m['softdeps'] = info.get('softdep', [])
        m['sha256'] = sha256(e['path'])
        modules.append(m)
        stem = os.path.splitext(e['filename'])[0]
        for alias_name in (m['name'], stem, stem.replace('-', '_'), stem.replace('_', '-')):
            if alias_name in name_map and name_map[alias_name] != e['filename']:
                raise RuntimeError('module name collision: ' + alias_name)
            name_map[alias_name] = e['filename']
        kind = 'gki_module' if e['group'] == 'gki' else 'module'
        for sym, crc in m['exports'].items():
            providers[sym].append({'provider': e['filename'], 'kind': kind, 'crc': crc})

    unresolved = []
    crc_mismatches = []
    undef_without_version = []
    missing_meta_deps = []
    duplicate_exports = []
    for sym, plist in sorted(providers.items()):
        mods = [p['provider'] for p in plist if p['kind'] != 'vmlinux']
        if len(mods) > 1 or (mods and any(p['kind'] == 'vmlinux' for p in plist)):
            duplicate_exports.append({'symbol': sym, 'providers': plist})

    edges = {}
    for m in modules:
        fname = m['entry']['filename']
        deps = set()
        for sym in sorted(m['undef']):
            cands = [p for p in providers.get(sym, []) if p['provider'] != fname]
            if not cands:
                gk = symvers_gki.get(sym, [])
                if gk:
                    for g in gk:
                        unresolved.append({'module': fname, 'symbol': sym, 'kind': 'missing-gki-module', 'gki_field': g['field'], 'gki_path': g['path']})
                else:
                    unresolved.append({'module': fname, 'symbol': sym, 'kind': 'undefined-without-provider'})
                continue
            for p in cands:
                if p['kind'] in ('module', 'gki_module'):
                    deps.add(p['provider'])
        for depname in m['meta_depends']:
            depfile = name_map.get(depname)
            if depfile is None:
                missing_meta_deps.append({'module': fname, 'depends': depname})
            elif depfile != fname:
                deps.add(depfile)
        edges[fname] = deps

        version_names = set()
        for sym, vcrc in m['versions']:
            version_names.add(sym)
            cands = providers.get(sym, [])
            if not cands:
                gk = symvers_gki.get(sym, [])
                if gk:
                    for g in gk:
                        unresolved.append({'module': fname, 'symbol': sym, 'kind': 'missing-gki-module', 'gki_field': g['field'], 'gki_path': g['path']})
                else:
                    unresolved.append({'module': fname, 'symbol': sym, 'kind': 'version-entry-without-provider'})
            elif not any((p['crc'] & 0xffffffff) == (vcrc & 0xffffffff) for p in cands):
                crc_mismatches.append({'module': fname, 'symbol': sym, 'version_crc': hex(vcrc & 0xffffffff), 'providers': [hex(p['crc'] & 0xffffffff) if p['crc'] is not None else None for p in cands]})
        for sym in sorted(m['undef']):
            if sym not in version_names:
                undef_without_version.append({'module': fname, 'symbol': sym})

    bad_vermagic = [m['entry']['filename'] for m in modules if m['vermagic'] != EXPECTED_VERMAGIC]

    # Topological order over final module set.
    indeg = {m['entry']['filename']: len(edges[m['entry']['filename']]) for m in modules}
    rev = defaultdict(set)
    for fname, deps in edges.items():
        for dep in deps:
            if dep not in indeg:
                unresolved.append({'module': fname, 'symbol': dep, 'kind': 'dependency-not-in-set'})
            else:
                rev[dep].add(fname)
    heap = [f for f, d in indeg.items() if d == 0]
    heapq.heapify(heap)
    load_order = []
    while heap:
        f = heapq.heappop(heap)
        load_order.append(f)
        for nxt in sorted(rev.get(f, [])):
            indeg[nxt] -= 1
            if indeg[nxt] == 0:
                heapq.heappush(heap, nxt)
    if len(load_order) != len(modules):
        raise RuntimeError('dependency cycle or missing node in topological sort')

    # GKI modules required by unresolved symbols, from the GKI Module.symvers.
    missing_gki = sorted({(u['gki_field'], u['gki_path']) for u in unresolved if u.get('gki_field')})
    with open(os.path.join(evdir, 'missing_gki_modules.txt'), 'w') as f:
        for field, path in missing_gki:
            f.write('%s\t%s\n' % (field, path))

    # Evidence files.
    with open(os.path.join(evdir, 'final_module_list.txt'), 'w') as f:
        for fname in sorted(edges):
            f.write(fname + '\n')
    with open(os.path.join(evdir, 'final_modules.tsv'), 'w') as f:
        f.write('filename\tgroup\ttarget\tsource_relpath\tsha256\n')
        for m in modules:
            e = m['entry']
            f.write('%s\t%s\t%s\t%s\t%s\n' % (e['filename'], e['group'], e['target'], e['relpath'], m['sha256']))
    with open(os.path.join(evdir, 'dependency_edges.tsv'), 'w') as f:
        f.write('module\tdependency\n')
        for fname in sorted(edges):
            for dep in sorted(edges[fname]):
                f.write('%s\t%s\n' % (fname, dep))
    with open(os.path.join(evdir, 'module_inventory.tsv'), 'w') as f:
        f.write('filename\tgroup\tmodule_name\tvermagic\texports\tundefined\tversions\tdependencies\tmeta_depends\n')
        for m in modules:
            e = m['entry']
            f.write('%s\t%s\t%s\t%s\t%d\t%d\t%d\t%s\t%s\n' % (e['filename'], e['group'], m['name'], m['vermagic'], len(m['exports']), len(m['undef']), len(m['versions']), ','.join(sorted(edges[e['filename']])), ','.join(m['meta_depends'])))
    with open(os.path.join(evdir, 'unresolved_symbols.txt'), 'w') as f:
        if not unresolved:
            f.write('# UNRESOLVED=0\n')
        for u in unresolved:
            f.write('%s\t%s\t%s\n' % (u['module'], u['symbol'], u['kind']))
    with open(os.path.join(evdir, 'crc_mismatches.txt'), 'w') as f:
        if not crc_mismatches:
            f.write('# none\n')
        for u in crc_mismatches:
            f.write('%s\t%s\tversion=%s\tproviders=%s\n' % (u['module'], u['symbol'], u['version_crc'], ','.join(str(x) for x in u['providers'])))
    with open(os.path.join(evdir, 'undef_without_version.txt'), 'w') as f:
        if not undef_without_version:
            f.write('# none\n')
        for u in undef_without_version:
            f.write('%s\t%s\n' % (u['module'], u['symbol']))
    with open(os.path.join(evdir, 'missing_meta_deps.txt'), 'w') as f:
        if not missing_meta_deps:
            f.write('# none\n')
        for u in missing_meta_deps:
            f.write('%s\t%s\n' % (u['module'], u['depends']))
    with open(os.path.join(evdir, 'duplicate_exports.txt'), 'w') as f:
        if not duplicate_exports:
            f.write('# none\n')
        for u in duplicate_exports:
            f.write('%s\t%s\n' % (u['symbol'], ', '.join('%s:%s' % (p['provider'], hex(p['crc']) if p['crc'] is not None else 'None') for p in u['providers'])))
    with open(os.path.join(evdir, 'vermagic.txt'), 'w') as f:
        f.write('expected=%s\n' % EXPECTED_VERMAGIC)
        f.write('modules=%d\n' % len(modules))
        f.write('distinct=%s\n' % ','.join(sorted({m['vermagic'] for m in modules})))
        f.write('bad_vermagic=%s\n' % ','.join(bad_vermagic))
    with open(os.path.join(evdir, 'load_order.txt'), 'w') as f:
        for fname in load_order:
            f.write(fname + '\n')

    summary = {
        'execroot': execroot,
        'phase1_tsv': os.path.abspath(args.phase1_tsv),
        'phase2_tsv': os.path.abspath(args.phase2_tsv),
        'expected_vermagic': EXPECTED_VERMAGIC,
        'module_counts': {
            'phase1': sum(1 for m in modules if m['entry'].get('phase') == 1),
            'phase2': sum(1 for m in modules if m['entry'].get('phase') == 2),
            'extra': sum(1 for m in modules if m['entry'].get('phase') == 3),
            'phase1_gki': sum(1 for m in modules if m['entry']['group'] == 'gki'),
            'total': len(modules),
        },
        'unresolved_count': len(unresolved),
        'unresolved': unresolved,
        'overrides': overrides,
        'crc_mismatch_count': len(crc_mismatches),
        'crc_mismatches': crc_mismatches,
        'undef_without_version_count': len(undef_without_version),
        'missing_meta_deps': missing_meta_deps,
        'bad_vermagic': bad_vermagic,
        'duplicate_exports_count': len(duplicate_exports),
        'load_order': load_order,
        'missing_gki_modules': [{'field': field, 'path': path} for field, path in missing_gki],
    }
    with open(os.path.join(evdir, 'summary.json'), 'w') as f:
        json.dump(summary, f, indent=2, sort_keys=True)
        f.write('\n')

    if args.modules_out:
        moddir = os.path.abspath(args.modules_out)
        os.makedirs(moddir, exist_ok=True)
        phase2_modules = [m for m in modules if m['entry'].get('phase') == 2]
        out_modules = modules if args.allinone else phase2_modules
        out_files = {m['entry']['filename'] for m in out_modules}
        for m in modules:
            if args.allinone or m['entry'].get('phase') == 2:
                dst = os.path.join(moddir, m['entry']['filename'])
                shutil.copy2(m['entry']['path'], dst)
        module_by_name = {m['name']: m for m in modules}
        with open(os.path.join(moddir, 'modules.dep'), 'w') as f:
            for m in sorted(out_modules, key=lambda x: x['entry']['filename']):
                fname = m['entry']['filename']
                if args.allinone:
                    deps = sorted(edges[fname] & out_files)
                else:
                    # Phase 1 vendor_boot dependencies are already loaded before
                    # vendor_dlkm; list only dependencies present in this image.
                    deps = sorted(edges[fname] & out_files)
                if deps:
                    f.write('/lib/modules/%s: %s\n' % (fname, ' '.join('/lib/modules/' + d for d in deps)))
                else:
                    f.write('/lib/modules/%s:\n' % fname)
        with open(os.path.join(moddir, 'modules.alias'), 'w') as f:
            f.write('# Aliases extracted from modules themselves.\n')
            rows = []
            for m in out_modules:
                modname = m['name']
                for alias in m['aliases']:
                    rows.append((alias, modname))
            for alias, modname in sorted(rows):
                f.write('alias %s %s\n' % (alias, modname))
        with open(os.path.join(moddir, 'modules.softdep'), 'w') as f:
            f.write('# Soft dependencies extracted from modules themselves.\n')
            rows = []
            for m in out_modules:
                for softdep in m['softdeps']:
                    rows.append((m['name'], softdep))
            for modname, softdep in sorted(rows):
                f.write('softdep %s %s\n' % (modname, softdep))
        with open(os.path.join(moddir, 'modules.load'), 'w') as f:
            for fname in load_order:
                if fname in out_files:
                    f.write(fname + '\n')

    print('modules=%d phase1=%d phase2=%d phase1_gki=%d' % (len(modules), summary['module_counts']['phase1'], summary['module_counts']['phase2'], summary['module_counts']['phase1_gki']))
    print('UNRESOLVED=%d CRC_MISMATCH=%d BAD_VERMAGIC=%d UNDEF_NO_VERSION=%d DUPLICATE_EXPORTS=%d' % (len(unresolved), len(crc_mismatches), len(bad_vermagic), len(undef_without_version), len(duplicate_exports)))
    for u in unresolved[:50]:
        print('UNRESOLVED %s: %s (%s)' % (u['module'], u['symbol'], u['kind']))
    if unresolved or crc_mismatches or bad_vermagic:
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
