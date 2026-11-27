#!/usr/bin/env python3
"""Extracts translatable UI strings from the sources.

Finds T("...") calls (including adjacent literal concatenation) plus a few
tables of labels that are translated indirectly (categories, navigation,
optimizer texts, locator errors). Prints JSON {source: existing translation}
for the given dictionary, adding missing keys with "" and reporting stale ones.

Usage: extract_strings.py <src-dir> <dict.json> [--write]
"""
import json, os, re, sys

LIT = r'"(?:[^"\\]|\\.)*"'
SEQ = r'(' + LIT + r'(?:\s*' + LIT + r')*)'

def unescape(seq):
    parts = re.findall(LIT, seq)
    out = ''
    for p in parts:
        s = p[1:-1]
        s = s.replace('\\"', '"').replace('\\n', '\n').replace('\\t', '\t').replace('\\\\', '\\')
        out += s
    return out

def extract(src):
    found = []
    for root, _, files in os.walk(src):
        for f in files:
            if not f.endswith(('.cpp', '.h')): continue
            text = open(os.path.join(root, f), encoding='utf-8').read()
            for m in re.finditer(r'\bT\(\s*' + SEQ + r'\s*\)', text):
                found.append(unescape(m.group(1)))
            if f == 'ModTypes.cpp':
                found += [unescape(x) for x in re.findall(r'ModGroup::\w+,\s*(' + LIT + r')\}', text)]
            if f == 'MainWindow.cpp':
                for m in re.finditer(r'\{MainWindow::\w+,\s*' + LIT + r',\s*(' + LIT + r'),\s*(' + LIT + r'|nullptr)\}', text):
                    found.append(unescape(m.group(1)))
                    if m.group(2) != 'nullptr': found.append(unescape(m.group(2)))
            if f == 'Optimizer.cpp':
                found += [unescape(x) for x in re.findall(r'const char\* const k\w+ = (' + LIT + r');', text)]
                for m in re.finditer(r'\{QStringLiteral\("\w+"\),\s*(' + LIT + r'),\s*(' + LIT + r'),', text):
                    found += [unescape(m.group(1)), unescape(m.group(2))]
            if f == 'DotaLocator.cpp':
                found += [unescape(x) for x in re.findall(r'QStringLiteral\((' + LIT + r')\)', text)
                          if re.match(r'"(The selected folder|Steam installation|Dota 2 was not found)', x)]
            if f == 'HeroCatalog.cpp':
                found += [unescape(x) for x in re.findall(r'primaryAttribute = QStringLiteral\((' + LIT + r')\)', text)]
    seen, out = set(), []
    for s in found:
        if s and s not in seen:
            seen.add(s); out.append(s)
    return out

if __name__ == '__main__':
    src, dict_path = sys.argv[1], sys.argv[2]
    strings = extract(src)
    d = json.load(open(dict_path, encoding='utf-8')) if os.path.exists(dict_path) else {}
    missing = [s for s in strings if not d.get(s)]
    stale = [k for k in d if k not in strings]
    if '--write' in sys.argv:
        merged = {s: d.get(s, '') for s in strings}
        json.dump(merged, open(dict_path, 'w', encoding='utf-8'), ensure_ascii=False, indent=1)
    print(f'{len(strings)} strings, {len(missing)} missing, {len(stale)} stale', file=sys.stderr)
    if '--missing' in sys.argv:
        print(json.dumps(missing, ensure_ascii=False, indent=0))
    sys.exit(1 if missing else 0)
