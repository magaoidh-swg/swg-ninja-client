"""vkd_01_binary_<arch>: the setup program carries the Vulkan renderer choice only where it belongs.

usage: check_vkd_01_binary.py <SwgClientSetup_r.exe> <x86|x64>

x86: the executable contains none of the renderer choice -- not the key and section the setup writes (ClientImprovements, renderer=vulkan), not the Vulkan rows of the
     Information page, not the radio button, not the Vulkan check (vulkan-1.dll).  The strings are looked for as ASCII and as UTF-16.
x64: the same strings are all there (a positive control: the search itself finds them), so a pass on x86 means something.
"""
import struct
import sys


def both(text):
    return [text.encode("ascii"), text.encode("utf-16-le")]


NEEDLES = ["ClientImprovements", "renderer=vulkan", "Vulkan Driver", "DXVK Library", "Direct3D 9", "vulkan-1.dll", "Vulkan (DXVK)",
           "Vulkan is not available", "SWG_SETUP_VULKAN_LIBRARY"]


def machine(data):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    return struct.unpack_from("<H", data, pe + 4)[0]


def main():
    path, arch = sys.argv[1], sys.argv[2]
    data = open(path, "rb").read()
    m = machine(data)
    want = {"x86": 0x14C, "x64": 0x8664}[arch]
    if m != want:
        print("FAIL: %s is machine 0x%x, expected 0x%x for %s" % (path, m, want, arch))
        return 1
    found = {}
    for n in NEEDLES:
        found[n] = any(b in data for b in both(n))
    for n in NEEDLES:
        print("%-30s %s" % (n, "present" if found[n] else "absent"))
    if arch == "x86":
        # "Direct3D 9" is not in the list of what must be absent: the original's own strings may contain it
        bad = [n for n in NEEDLES if n != "Direct3D 9" and found[n]]
        if bad:
            print("FAIL: the x86 setup contains: " + ", ".join(bad))
            return 1
        print("OK: the x86 setup has no renderer choice")
        return 0
    missing = [n for n in NEEDLES if n != "Direct3D 9" and not found[n]]
    if missing:
        print("FAIL: the x64 setup lacks: " + ", ".join(missing))
        return 1
    print("OK: the x64 setup has the renderer choice")
    return 0


sys.exit(main())
