#!/usr/bin/env python3
# 在 dts_index.json 的基础上做查询：phandle 反查、节点源码导出、关键词过滤。
# 用法: python3 dtsq.py phandle 0x696 [0x697 ...]
#       python3 dtsq.py node /soc/mitee [--tree]
#       python3 dtsq.py find <regex>
import json, re, sys

D = json.load(open('dts_index.json'))
SRC = '/home/kokomi/projects/k90kernel/k90_annibale_dump/info/fdt.dts'
LINES = open(SRC, encoding='utf-8').read().splitlines()

def ph2num(v):
    if v is None: return None
    m = re.fullmatch(r'<\s*(0x[0-9a-fA-F]+|\d+)\s*>', v.strip())
    if not m: return None
    return int(m.group(1), 0)

BYPH = {}
for n in D['nodes']:
    p = ph2num(n['props'].get('phandle', {}).get('value'))
    if p is not None: BYPH[p] = n

if sys.argv[1] == 'phandle':
    for a in sys.argv[2:]:
        p = int(a, 0)
        n = BYPH.get(p)
        if not n: print(f'{hex(p)}: NOT FOUND'); continue
        print(f"{hex(p)} -> {n['path']}  lines {n['start']}-{n['end']}  compatible={n['props'].get('compatible',{}).get('value')}")
        print('  props: ' + '; '.join(f'{k}={v["value"]}' for k,v in n['props'].items() if k != 'phandle'))
        span = n['end'] - n['start'] + 1
        if span > 60:
            print(f'  (节点共 {span} 行，仅列前 12 行；完整内容用 node 命令)')
            rng = range(n['start'], n['start']+12)
        else:
            rng = range(n['start'], n['end']+1)
        for i in rng:
            print('  ' + LINES[i-1])
elif sys.argv[1] == 'node':
    want = sys.argv[2]
    for n in D['nodes']:
        if n['path'] == want:
            for i in range(n['start'], n['end']+1): print(LINES[i-1])
            break
    else: print('NOT FOUND'); sys.exit(1)
elif sys.argv[1] == 'find':
    rx = re.compile(sys.argv[2])
    for n in D['nodes']:
        blob = n['path'] + ' ' + json.dumps(n['props'], ensure_ascii=False)
        if rx.search(blob):
            print(f"{n['start']}-{n['end']} {n['path']} compatible={n['props'].get('compatible',{}).get('value')} phandle={n['props'].get('phandle',{}).get('value')}")
elif sys.argv[1] == 'children':
    want = sys.argv[2].rstrip('/')
    for n in D['nodes']:
        if (n['parent'] or '').rstrip('/') == want:
            print(f"{n['start']}-{n['end']} {n['path']} compatible={n['props'].get('compatible',{}).get('value')}")
else:
    print('unknown command'); sys.exit(1)