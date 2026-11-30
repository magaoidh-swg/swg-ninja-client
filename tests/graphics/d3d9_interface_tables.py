"""d3d9_interface_tables.py -- the Direct3D 9 interface tables read from d3d9.h, used by gen_mock_d3d9.py (the recording mock of tests/graphics).

load(path_to_d3d9_h) -> (parents, methods): parents[name] = name of the parent interface; methods[name] = [(return type, method name, [(type, 'a<i>'), ...]), ...]
(d3d9.h re-lists every inherited method in each interface body, so the own list is complete).  The text of a type is the one of the header, so 'CONST RECT*' stays.
"""
import re


def parse_args(s):
    s = s.strip()
    if s.startswith('THIS_'):
        s = s[5:]
    elif s.startswith('THIS'):
        s = s[4:]
    s = s.strip()
    if not s:
        return []
    out, depth, cur = [], 0, ''
    for ch in s:
        if ch == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            if ch in '(<[':
                depth += 1
            if ch in ')>]':
                depth -= 1
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def load(path, quiet=False):
    import sys
    src = open(path, encoding='utf-8', errors='replace').read()
    parents = {}
    methods = {}
    for m in re.finditer(r'DECLARE_INTERFACE_\((\w+),\s*(\w+)\)\s*\{(.*?)\n\};', src, re.S):
        name, parent, body = m.group(1), m.group(2), m.group(3)
        parents[name] = parent
        lst = []
        for mm in re.finditer(r'STDMETHOD(_?)\(([^)]*)\)\s*\(([^;]*?)\)\s*PURE;', body, re.S):
            decl, rest = mm.group(2), mm.group(3)
            if mm.group(1) == '_':
                ret, mname = [x.strip() for x in decl.split(',', 1)]
            else:
                ret, mname = 'HRESULT', decl.strip()
            args = []
            for i, a in enumerate(parse_args(rest)):
                a = re.sub(r'\s+', ' ', a)
                # split "type name"
                mt = re.match(r'(.*?)(\w+)(\[\d*\])?$', a)
                if not mt:
                    if not quiet:
                        print('BAD ARG', repr(a), file=sys.stderr)
                    ty = a
                else:
                    ty = mt.group(1).strip()
                    if mt.group(3):
                        ty += '*'
                    if not ty:
                        ty = a   # unnamed parameter (type only)
                args.append((ty, 'a%d' % i))
            lst.append((ret, mname, args))
        methods[name] = lst
    return parents, methods
