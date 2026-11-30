#!/usr/bin/env python3
"""port/tools/folded.py -- the names JSRF/aliases.asm gives to folded bodies, for our build.

The original's linker folded identical functions, and the decomp's aliases.asm names the one
body that is compiled for each extra name (MSVC-mangled). Our objects are mangled the Itanium way
(MinGW), so this finds each alias's two names among the symbols our objects use and define, by
their demangled qualified name and argument count, and writes port/src/folded.c: one
/alternatename linker directive per alias, which lld honours as MSVC's link did.

usage: folded.py <probe out dir> <aliases.asm> <output .c>"""
import re, subprocess, sys

out_dir, asm, dst = sys.argv[1:4]
used = open(f"{out_dir}/used.txt").read().split()
defined = set(open(f"{out_dir}/defined.txt").read().split())
missing = [s for s in used if s not in defined]

def demangle_itanium(names):
    # strip the i386 decorations (_ prefix, @N suffix, @ fastcall prefix) for c++filt
    core = []
    for n in names:
        m = re.sub(r'@\d+$', '', n)
        m = m.lstrip('@')
        if m.startswith('__Z'): m = m[1:]
        core.append(m)
    r = subprocess.run(['llvm-cxxfilt'], input='\n'.join(core), capture_output=True, text=True).stdout.split('\n')
    return dict(zip(names, r))

def key_itanium(d):
    m = re.match(r'^(.*?)\((.*)\)', d)
    if not m: return (d, None)
    args = m.group(2).strip()
    n = 0 if args in ('', 'void') else len(split_args(args))
    return (m.group(1), n)

def split_args(a):
    depth, cur, out = 0, '', []
    for ch in a:
        if ch in '<(': depth += 1
        if ch in '>)': depth -= 1
        if ch == ',' and depth == 0: out.append(cur); cur = ''
        else: cur += ch
    out.append(cur)
    return out

def key_msvc(name):
    d = subprocess.run(['llvm-undname', name], capture_output=True, text=True).stdout.strip().split('\n')[-1]
    m = re.search(r'(\S+)\((.*)\)', d)
    if not m: return (name.strip('_'), None)
    qn = re.sub(r'^.*\b__\w+\s+', '', m.group(1))
    args = m.group(2).strip()
    n = 0 if args in ('', 'void') else len(split_args(args))
    return (qn.split(' ')[-1], n)

dem = demangle_itanium(missing + sorted(defined))
def find(key, pool):
    hits = [s for s in pool if key_itanium(dem[s]) == key]
    if not hits and key[1] is None:
        hits = [s for s in pool if re.sub(r'@\d+$', '', s).lstrip('_') == key[0]]
    return hits

lines, unresolved = [], []
for m in re.finditer(r'^ALIAS <([^>]+)> = <([^>]+)>', open(asm).read(), re.M):
    new, old = m.group(1), m.group(2)
    kn, ko = key_msvc(new), key_msvc(old)
    a = find(kn, missing)
    if not a: continue  # nobody uses this name in our build
    b = find(ko, sorted(defined))
    if len(a) > 1:   # the same name in two calling conventions: MSVC's YI/QI is __fastcall ("@" in ours)
        fast = re.match(r'^\?[^@]+@[^@]*@@[YQ]I', new) is not None
        a = [s for s in a if s.startswith('@') == fast]
    if len(a) != 1 or len(b) != 1:
        unresolved.append(f"{new} -> {old}: {a} {b}")
        continue
    lines.append(f'#pragma comment(linker, "/alternatename:{a[0]}={b[0]}")   /* {dem[a[0]]} = {dem[b[0]]} */')

with open(dst, 'w') as f:
    f.write("/* port/src/folded.c -- written by port/tools/folded.py from JSRF/aliases.asm: the names the original's\n"
            "   linker folded onto one body, given to our linker as alternate names. Do not edit. */\n")
    f.write('\n'.join(lines) + '\n')
print(f"{len(lines)} aliases written")
for u in unresolved: print("unresolved:", u)
