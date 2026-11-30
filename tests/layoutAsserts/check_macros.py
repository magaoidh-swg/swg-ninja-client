#!/usr/bin/env python3
"""w64a_02_macros: SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT (src/shared/foundation/LayoutAssert.h) compiled by real compilers.

Every case is a small translation unit checked with 'cl /nologo /Zs /std:c++17 /W4 /WX' (syntax and semantics, no object file, so no
.pdb and no mspdbsrv): by the tree's own compiler (--cl) and, when it exists, by its sibling for the other architecture
(bin/Host*/x86/cl.exe <-> bin/Host*/x64/cl.exe; the headers are the same, so the INCLUDE of the configure serves both).  The architecture
of a compiler is read from its banner ("... for x86" / "... for x64").

Expected: SWG_ORIGINAL_LAYOUT is a static_assert on x86 (a false one fails with its own message) and nothing elsewhere (a false one, or
one that only holds with 4-byte pointers, compiles); SWG_PORTABLE_LAYOUT is a static_assert on both; both work at namespace, class,
function and template scope, with commas in the condition and without a message.  Exit 0 when every case behaves, 1 otherwise, 77 when
no compiler can run.
"""
import argparse
import os
import re
import subprocess
import sys

PRELUDE = '#include <cstddef>\n#include <type_traits>\n#include "LayoutAssert.h"\n'

CASES = {
    # name: (source, {arch: expect 'ok' | 'error'}, marker the error must name)
    'ok_scopes': ('''
struct Pair { int a; float b; };
SWG_ORIGINAL_LAYOUT(sizeof(Pair) == 8, "namespace scope");
SWG_PORTABLE_LAYOUT(offsetof(Pair, b) == 4, "namespace scope");
SWG_PORTABLE_LAYOUT(std::is_same<int, int>::value && sizeof(Pair) == 2 * sizeof(int));
namespace inner { SWG_ORIGINAL_LAYOUT(offsetof(Pair, a) == 0); }
struct Holder
{
    int x;
    SWG_ORIGINAL_LAYOUT(sizeof(int) == 4, "class scope");
    SWG_PORTABLE_LAYOUT(sizeof(Pair) == 8, "class scope");
};
template <typename T> struct Wrap
{
    T value;
    SWG_ORIGINAL_LAYOUT(sizeof(T) >= 1, "template scope");
    SWG_PORTABLE_LAYOUT(std::is_same<T, T>::value, "template scope, a comma in the condition");
};
inline int user()
{
    SWG_ORIGINAL_LAYOUT(sizeof(Holder) == 4, "function scope");
    SWG_PORTABLE_LAYOUT(sizeof(Wrap<short>) == 2, "function scope");
    return Wrap<int>{3}.value;
}
static_assert(SWG_LAYOUT_ORIGINAL_ARCH == (sizeof(void *) == 4 ? 1 : 0), "SWG_LAYOUT_ORIGINAL_ARCH follows the pointer size");
''', {'x86': 'ok', 'x64': 'ok'}, None),
    'original_false': ('SWG_ORIGINAL_LAYOUT(sizeof(int) == 3, "w64a02 marker original false");\n',
                       {'x86': 'error', 'x64': 'ok'}, 'w64a02 marker original false'),
    'portable_false': ('SWG_PORTABLE_LAYOUT(sizeof(int) == 3, "w64a02 marker portable false");\n',
                       {'x86': 'error', 'x64': 'error'}, 'w64a02 marker portable false'),
    'original_pointer': ('struct P { void *p; int i; };\nSWG_ORIGINAL_LAYOUT(sizeof(P) == 8 && offsetof(P, i) == 4, "w64a02 marker original pointer");\n',
                         {'x86': 'ok', 'x64': 'ok'}, None),
    'portable_pointer': ('struct P { void *p; int i; };\nSWG_PORTABLE_LAYOUT(sizeof(P) == 8, "w64a02 marker portable pointer");\n',
                         {'x86': 'ok', 'x64': 'error'}, 'w64a02 marker portable pointer'),
    'original_class_false': ('struct C { int a; SWG_ORIGINAL_LAYOUT(sizeof(int) == 2, "w64a02 marker class"); };\n',
                             {'x86': 'error', 'x64': 'ok'}, 'w64a02 marker class'),
}


def compiler_arch(cl, env):
    try:
        p = subprocess.run([cl], capture_output=True, text=True, env=env, timeout=60)
    except (OSError, subprocess.TimeoutExpired):
        return None
    m = re.search(r'for (x86|x64)\b', p.stdout + p.stderr)
    return m.group(1) if m else None


def sibling(cl, arch):
    d = os.path.dirname(os.path.abspath(cl))
    other = 'x64' if arch == 'x86' else 'x86'
    cand = os.path.join(os.path.dirname(d), other, os.path.basename(cl))
    return cand if os.path.isfile(cand) else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cl', required=True)
    ap.add_argument('--include-file', required=True)
    ap.add_argument('--header-dir', required=True)
    ap.add_argument('--work', required=True)
    args = ap.parse_args()
    env = dict(os.environ)
    with open(args.include_file, encoding='utf-8') as f:
        inc = f.read().strip()
    if inc:
        env['INCLUDE'] = inc
    os.makedirs(args.work, exist_ok=True)
    compilers = []
    arch = compiler_arch(args.cl, env)
    if arch:
        compilers.append((arch, args.cl))
        sib = sibling(args.cl, arch)
        if sib:
            sarch = compiler_arch(sib, env)
            if sarch and sarch != arch:
                compilers.append((sarch, sib))
    if not compilers:
        print('SKIP: %s does not run or names no architecture' % args.cl)
        return 77
    print('compilers: ' + ', '.join('%s %s' % c for c in compilers))
    bad = 0
    for name, (body, expect, marker) in sorted(CASES.items()):
        src = os.path.join(args.work, name + '.cpp')
        with open(src, 'w', encoding='utf-8', newline='\n') as f:
            f.write(PRELUDE + body)
        for arch, cl in compilers:
            p = subprocess.run([cl, '/nologo', '/Zs', '/std:c++17', '/W4', '/WX', '/EHsc', '/I' + args.header_dir, src],
                               capture_output=True, text=True, env=env, cwd=args.work, timeout=120)
            out = (p.stdout + p.stderr).strip()
            got = 'ok' if p.returncode == 0 else 'error'
            fine = got == expect[arch]
            if fine and got == 'error':
                # the failure must be the static assertion with the case's own message, not some other error
                fine = bool(re.search(r'\b(C2338|C2607)\b', out)) and marker in out
            print('%-4s %-22s %s expected %-5s got %-5s %s' % ('ok' if fine else 'BAD', name, arch, expect[arch], got,
                                                               '' if fine else '| ' + out.replace('\n', ' | ')[:400]))
            bad += 0 if fine else 1
    print('FAIL' if bad else 'OK (%d cases, %d compilers)' % (len(CASES), len(compilers)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
