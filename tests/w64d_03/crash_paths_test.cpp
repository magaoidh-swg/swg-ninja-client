// w64d_03_crash_paths -- the crash paths of the x64 port no other test reaches.  Expectations are derived by hand from the MSVC linker map layout
// (x86: "0001:00011280  ?name@@YAXXZ  00412280 f  file.obj"; x64: the address column is 16 digits, preferred base 0000000140000000) and from
// RtlCaptureStackBackTrace (the system's own unwinder), not from CrashCapture's output.
#include "CrashCapture.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    int g_failures = 0;
    void check(bool ok, char const *what)
    {
        if (!ok)
        {
            std::printf("FAIL: %s\n", what);
            ++g_failures;
        }
    }

    // ---- the linker map
    std::string mapText(bool wide)
    {
        std::string t;
        t += " SwgClient_r\n\n Timestamp is 5a5a5a5a (Mon Jan 01 00:00:00 2018)\n\n";
        t += wide ? " Preferred load address is 0000000140000000\n\n" : " Preferred load address is 00400000\n\n";
        t += " Start         Length     Name                   Class\n 0001:00000000 00001000H .text$mn                CODE\n\n";
        t += "  Address         Publics by Value              Rva+Base               Lib:Object\n\n";
        if (wide)
        {
            t += " 0000:00000000       __AbsoluteZero             0000000000000000     <absolute>\n";
            t += " 0001:00019730       ??2@YAPEAX_K@Z             000000014001a730 f   MemoryManagerOperatorNew.cpp.obj\n";
            t += " 0001:00019760       ??2@YAPEAX_KAEBUnothrow_t@std@@@Z 000000014001a760 f   MemoryManagerOperatorNew.cpp.obj\n";
            t += " 0001:00020000       ?data@@3HA                 000000014002b000     main.cpp.obj\n";              // no 'f': a variable
            t += " 0001:00021000       short_address              00412280 f   old.obj\n";                          // 8 digits on x64: refused
            t += " 0001:00022000       ?below_base@@YAXXZ         000000013fff0000 f   odd.obj\n";                  // under the preferred base: refused
            t += " 0001:00023000       ?last@@YAXXZ               0000000140123456 f   z.obj\n";
        }
        else
        {
            t += " 0000:00000000       __AbsoluteZero             00000000     <absolute>\n";
            t += " 0001:00011280       ?name@@YAXXZ               00412280 f   file.obj\n";
            t += " 0001:00011300       _data                      00412300     file.obj\n";                          // no 'f'
            t += " 0001:00011400       wide_address               0000000000412400 f   odd.obj\n";                  // 16 digits on x86: refused
            t += " 0001:00011500       _last                      00423456 f   z.obj\n";
        }
        return t;
    }

    void testMap(bool wide)
    {
        std::string const text = mapText(wide);
        CrashCapture::Testing::MapFunction found[16];
        size_t const count = CrashCapture::Testing::parseMap(text.data(), text.size(), found, 16);
        if (wide)
        {
            check(count == 3, "x64 map: __AbsoluteZero, the data symbol, the 8 digit address and the address under the base are not functions: 3 found");
            check(count >= 1 && found[0].rva == 0x1a730 && std::strcmp(found[0].name, "??2@YAPEAX_K@Z") == 0, "x64 map: first function, rva = 0x14001a730 - 0x140000000");
            check(count >= 2 && found[1].rva == 0x1a760 && std::strcmp(found[1].name, "??2@YAPEAX_KAEBUnothrow_t@std@@@Z") == 0, "x64 map: a long name that leaves one space before the address");
            check(count >= 3 && found[2].rva == 0x123456 && std::strcmp(found[2].name, "?last@@YAXXZ") == 0, "x64 map: the last function, rva 0x123456");
        }
        else
        {
            check(count == 2, "x86 map: the data symbol and the 16 digit address are not functions: 2 found");
            check(count >= 1 && found[0].rva == 0x12280 && std::strcmp(found[0].name, "?name@@YAXXZ") == 0, "x86 map: rva = 0x412280 - 0x400000");
            check(count >= 2 && found[1].rva == 0x23456 && std::strcmp(found[1].name, "_last") == 0, "x86 map: second function");
        }
        // a text without the publics header finds nothing
        std::string const headerless = " 0001:00019730       f      000000014001a730 f   x.obj\n";
        check(CrashCapture::Testing::parseMap(headerless.data(), headerless.size(), found, 16) == 0, "a map without 'Publics by Value' yields nothing");
        check(CrashCapture::Testing::parseMap("", 0, found, 16) == 0, "an empty map yields nothing");
    }

    // ---- the access violation text
    void testExceptionText()
    {
        EXCEPTION_RECORD record;
        std::memset(&record, 0, sizeof(record));
        record.ExceptionCode = 0xC0000005ul;
        record.NumberParameters = 2;
        char text[256];
#if defined(_M_X64)
        record.ExceptionAddress = reinterpret_cast<PVOID>(0x00007FF612345678ull);
        record.ExceptionInformation[0] = 1;
        record.ExceptionInformation[1] = static_cast<ULONG_PTR>(0xFFFFF8A012345678ull);
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strcmp(text, "Exception 0xC0000005 (EXCEPTION_ACCESS_VIOLATION) at 0x00007FF612345678, writing 0xFFFFF8A012345678") == 0,
              "x64: both addresses print 16 digits, the high half included");
        char const *w = std::strstr(text, ", writing 0x");
        check(w && std::strlen(w + 12) == 16, "x64: ', writing 0x' is followed by exactly 16 digits");
        record.ExceptionInformation[0] = 0;
        record.ExceptionInformation[1] = 0x10;
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strstr(text, ", reading 0x0000000000000010") != nullptr, "x64: a small access address is zero padded to 16 digits");
        record.ExceptionInformation[0] = 8;
        record.ExceptionInformation[1] = static_cast<ULONG_PTR>(0x00007FF600000000ull);
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strstr(text, ", executing 0x00007FF600000000") != nullptr, "x64: a data execution prevention fault");
#else
        record.ExceptionAddress = reinterpret_cast<PVOID>(static_cast<uintptr_t>(0x7F123456u));
        record.ExceptionInformation[0] = 1;
        record.ExceptionInformation[1] = 0xFFFF8A01u;
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strcmp(text, "Exception 0xC0000005 (EXCEPTION_ACCESS_VIOLATION) at 0x7F123456, writing 0xFFFF8A01") == 0, "x86: both addresses print 8 digits");
#endif
        // a record with the code of another exception has no access part
        record.ExceptionCode = 0xC0000094ul;
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strstr(text, "EXCEPTION_INT_DIVIDE_BY_ZERO") != nullptr && !std::strstr(text, "reading") && !std::strstr(text, "writing"), "no access part for a divide by zero");
    }

    // ---- the RtlVirtualUnwind fallback walker (x64)
    struct Probe
    {
        unsigned long long pcs[64];
        void *backTrace[64];
        int mine;
        int system;
    };
    typedef void (*ProbeFn)(Probe *);
    __declspec(noinline) void probeLeaf(Probe *p)
    {
        p->mine = CrashCapture::Testing::unwindWithFallback(p->pcs, 64);
        // the system's unwinder from the same place: the frames above this function must be the same
        p->system = static_cast<int>(RtlCaptureStackBackTrace(0, 64, p->backTrace, nullptr));
    }
    __declspec(noinline) void probeMiddle(Probe *p)
    {
        volatile ProbeFn fn = &probeLeaf;
        fn(p);
        p->pcs[63] = p->pcs[63];
    }
    __declspec(noinline) void probeOuter(Probe *p)
    {
        volatile ProbeFn fn = &probeMiddle;
        fn(p);
        p->pcs[63] = p->pcs[63];
    }

    HMODULE moduleOf(unsigned long long address)
    {
        HMODULE owner = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(address)), &owner);
        return owner;
    }

    void testFallbackWalker()
    {
        unsigned long long first[1] = {};
        if (CrashCapture::Testing::unwindWithFallback(first, 1) < 0)
        {
            std::printf("fallback walker: x86 has none (RtlVirtualUnwind is x64 only), skipped\n");
            return;
        }
        static Probe probe;
        std::memset(&probe, 0, sizeof(probe));
        probeOuter(&probe);
        std::printf("fallback walker: %d frames, system unwinder %d frames\n", probe.mine, probe.system);
        check(probe.mine >= 4 && probe.system >= 4, "at least probeLeaf, probeMiddle, probeOuter and main are on the stack");

        // ours[0] is inside the capture function, ours[1] the return into probeLeaf, ours[2] the return into probeMiddle ...; the system's [0] is the return
        // into probeLeaf from RtlCaptureStackBackTrace, [1] into probeMiddle ...: from probeMiddle on the frames must be equal, address for address.
        int equal = 0, compared = 0;
        for (int i = 2, j = 1; i < probe.mine && j < probe.system; ++i, ++j)
        {
            ++compared;
            if (probe.pcs[i] == reinterpret_cast<unsigned long long>(probe.backTrace[j]))
                ++equal;
            else
                std::printf("  frame %d: fallback 0x%llx, system %p\n", i, probe.pcs[i], probe.backTrace[j]);
        }
        check(compared >= 3 && equal == compared, "every frame above probeLeaf equals the system's (RtlCaptureStackBackTrace) frame");
        check(probe.mine == probe.system + 1, "the fallback walk has one frame more than the system's (its own capture function)");

        // the walk ends at the thread start: the last frame lies in ntdll (RtlUserThreadStart)
        check(moduleOf(probe.pcs[probe.mine - 1]) == GetModuleHandleA("ntdll.dll"), "the last frame of the walk is in ntdll (RtlUserThreadStart)");
        check(moduleOf(probe.pcs[2]) == GetModuleHandleA(nullptr), "the frame of probeMiddle lies in this exe");
    }
}

int main()
{
    testMap(sizeof(void *) == 8);   // the address column has the width of the build's pointer; the other format is the other build's
    testExceptionText();
    testFallbackWalker();
    if (g_failures)
    {
        std::printf("w64d_03_crash_paths: %d FAILED\n", g_failures);
        return 1;
    }
    std::printf("w64d_03_crash_paths: PASS (%s)\n", sizeof(void *) == 8 ? "x64" : "x86");
    return 0;
}
