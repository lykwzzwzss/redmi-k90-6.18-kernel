#!/usr/bin/env python3
# 解析 dtc 输出的 fdt.dts：构建节点树索引，便于按名称/phandle 搜索与子树导出。
# 用法: python3 dts_index.py <fdt.dts> <out.json>
#       python3 dts_index.py <fdt.dts> --find <regex>
# 仅用于只读分析；不修改输入文件。
import json, re, sys, hashlib

def parse(path):
    lines = open(path, encoding='utf-8', errors='replace').read().splitlines()
    nodes = []
    stack = []
    cur_prop = None
    for i, line in enumerate(lines, 1):
        s = line.strip()
        if not s or s.startswith('//'):
            continue
        if s.startswith('/dts-v1/') or s.startswith('/memreserve/'):
            continue
        # 属性跨行续写：正在收集属性，直到遇到 ';'
        if cur_prop is not None:
            cur_prop['value_lines'].append(line)
            if ';' in s:
                cur_prop['end'] = i
                cur_prop['value'] = ' '.join(x.strip() for x in cur_prop['value_lines']).rstrip(';').strip()
                cur_prop = None
            continue
        if s == '};':
            if not stack:
                print(f'line {i}: 多余的 }}', file=sys.stderr); sys.exit(1)
            n = stack.pop(); n['end'] = i
            continue
        # 节点行
        if s.endswith('{') or s == '{':
            head = s[:-1].strip()
            # 去掉标签 (label:)
            head = re.sub(r'^[A-Za-z0-9_]+:\s*', '', head)
            if not head:
                print(f'line {i}: 无法解析节点名: {line!r}', file=sys.stderr); sys.exit(1)
            n = {'name': head, 'start': i, 'end': None, 'parent': stack[-1]['path'] if stack else None,
                 'path': (stack[-1]['path'].rstrip('/') + '/' + head) if stack else (head if head == '/' else '/' + head),
                 'props': {}}
            nodes.append(n); stack.append(n)
            continue
        # 属性（值可能跨多行）
        m = re.match(r'^([^=\s]+)\s*(?:=\s*(.*))?$', s)
        if m and stack:
            pname, val = m.group(1), m.group(2)
            if val is not None and val.endswith(';'):
                stack[-1]['props'][pname] = {'value': val[:-1].strip(), 'line': i}
            elif val is None and s.endswith(';'):
                stack[-1]['props'][pname] = {'value': None, 'line': i}
            else:
                cur_prop = {'name': pname, 'line': i, 'value_lines': [val or '']}
                stack[-1]['props'].setdefault('__pending__', cur_prop)
                # 将属性挂到节点，后续统一由独立数组维护
                stack[-1].setdefault('_plist', []).append(cur_prop)
            continue
        if stack and '=' in s:
            # 兜底：形如 'name = value;' 但属性名含特殊字符
            pname, _, val = s.partition('=')
            stack[-1]['props'][pname.strip()] = {'value': val.strip().rstrip(';').strip(), 'line': i}
            continue
        print(f'line {i}: 未识别: {s!r}', file=sys.stderr)
    # 收尾：把跨行属性并入 props
    for n in nodes:
        for p in n.pop('_plist', []):
            n['props'][p['name']] = {'value': p.get('value'), 'line': p['line']}
    if stack:
        print('未闭合节点:', [n['path'] for n in stack], file=sys.stderr); sys.exit(1)
    return lines, nodes

def main():
    path = sys.argv[1]
    lines, nodes = parse(path)
    if len(sys.argv) > 2 and sys.argv[2] == '--find':
        rx = re.compile(sys.argv[3])
        for n in nodes:
            blob = n['path'] + ' ' + json.dumps(n['props'], ensure_ascii=False)
            if rx.search(blob):
                print(f"{n['start']}-{n['end']} {n['path']}  compatible={n['props'].get('compatible',{}).get('value')}  phandle={n['props'].get('phandle',{}).get('value')}")
        return
    out = {'src': path, 'sha256': hashlib.sha256(open(path,'rb').read()).hexdigest(), 'nodes': nodes}
    with open(sys.argv[2], 'w', encoding='utf-8') as f:
        json.dump(out, f, ensure_ascii=False, indent=1)
    # 摘要
    print(f'节点数: {len(nodes)}; 根: {[n["path"] for n in nodes if n["parent"] is None]}')

if __name__ == '__main__':
    main()