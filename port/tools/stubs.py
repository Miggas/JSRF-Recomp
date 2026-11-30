#!/usr/bin/env python3
"""port/tools/stubs.py -- writes port/host/xbox_stubs.cpp: a body for every Xbox SDK function our
headers declare (Direct3D 8, DirectSound, XAPI, XGraphics) that port/host does not implement yet.
Each stub logs its name the first time it is called and returns 0 (FALSE, NULL), or E_FAIL for an
HRESULT so that the caller uses nothing it asked for; the game links and runs as far as it can.
port/host's real implementations take their names out of here.

usage: stubs.py <port dir>"""
import os, re, sys

port = sys.argv[1]
# Direct3D is the decompilation's library (src/XDK/D3D), built as it is: no stubs for it
headers = ['include/xbox/xdsound.h', 'include/xbox/xapi.h', 'include/xgraphics.h']
# ...and XGraphics' resource headers (src/XDK/XGraphics/header.cpp)
library = {'XGSetVertexBufferHeader', 'XGSetIndexBufferHeader', 'XGSetSurfaceHeader', 'XGSetTextureHeader'}
decl = re.compile(r'^\s*([A-Za-z_][\w \*]*?)\s+(WINAPI|D3DFASTCALL)\s+(\w+)\(([^;{}]*)\);', re.M)

# names implemented by hand in port/host (anything defined in a .cpp there except this file)
done = set()
for f in os.listdir(f'{port}/host'):
    if f.endswith(('.cpp', '.c')) and f != 'xbox_stubs.cpp':
        for m in re.finditer(r'\b(?:WINAPI|D3DFASTCALL)\s+(\w+)\s*\(', open(f'{port}/host/{f}').read()):
            done.add(m.group(1))

out = ['/* port/host/xbox_stubs.cpp -- written by port/tools/stubs.py. Do not edit: implement a function in',
       '   another file of port/host and run the script again. */',
       '#include <xtl.h>', '#include <xgraphics.h>', '#include "port_log.h"', '', 'extern "C" {']
n = 0
for h in headers:
    for m in decl.finditer(open(f'{port}/{h}').read()):
        ret, cc, name, params = m.group(1).strip(), m.group(2), m.group(3), m.group(4).strip()
        if name in done or name in library: continue
        body = f'PORT_STUB("{name}");'
        if ret == 'HRESULT':
            body += ' return E_FAIL;'   # a failure: the caller must not use what it asked for
        elif ret not in ('void', 'VOID'):
            body += f' return ({ret})0;'
        out.append(f'{ret} {cc} {name}({params}) {{ {body} }}')
        n += 1
out.append('}')
open(f'{port}/host/xbox_stubs.cpp', 'w').write('\n'.join(out) + '\n')
print(f'{n} stubs')
