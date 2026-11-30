// w34_04_x87_shadow_test.cpp -- [ClientImprovements] fastFpuControl, the shadow of the main thread's x87 control word.
//
// Checks, on the real x87 unit:
//   * off (never installed, or M_off): X87::controlWord is the hardware read at every precision; FloatingPointUnit's sets are all made;
//   * fast: after every set of the exe's writers (FloatingPointUnit::setPrecision / setRounding / setException / installFromControlWord / update, the original's
//     precision sequence of CollisionWorld::update) the shadow equals the hardware word; an fldcw of the word in force is left out and only that one;
//   * other threads always read the hardware (a worker at 53 bits while the main thread's shadow says 24 bits, and the other way round);
//   * a DLL loaded or unloaded on the main thread switches the shadow off (w34_04_fpu_dll.dll sets 64 bit precision in its DllMain: the next read is the
//     hardware's 64 bit word), the next resync switches it on again; a DLL loaded on another thread changes nothing;
//   * verify mode: the reads are the hardware's, compared with the shadow; a change the shadow was not told about is found (mismatch and its code address);
//   * the same results: Vector::normalize, Plane::findIntersection and Vector::inPolygon over 200,000 random inputs give the same bits with the shadow on and off,
//     at 24 and at 53 bits;
//   * prints the cost of a Rounder's read (hardware / shadow) and of the three functions both ways (not checked: timings depend on the machine).
#include "FloatingPointUnit.h"
#include "Plane.h"
#include "Vector.h"
#include "X87ControlWordShadow.h"
#include "X87Precision.h"

#include <float.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    int s_checks = 0;
    int s_failures = 0;

    void check(bool ok, const std::string &what)
    {
        ++s_checks;
        if (!ok)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    void setPrecisionBits(unsigned pc)   // _PC_24 / _PC_53 / _PC_64 directly (a writer the shadow is NOT told about)
    {
        unsigned ignored = 0;
        _controlfp_s(&ignored, pc, _MCW_PC);
    }

    std::string hex(unsigned v)
    {
        char text[16];
        std::snprintf(text, sizeof(text), "0x%04x", v);
        return text;
    }

    // every read agrees with the hardware
    void expectExact(const char *where)
    {
        check(X87::controlWord() == X87::hardwareControlWord(), std::string(where) + ": controlWord " + hex(X87::controlWord()) + " hardware " + hex(X87::hardwareControlWord()));
    }

    // ---- off ----------------------------------------------------------------------------------------------------------------------------------------------------
    void testOff()
    {
        X87ControlWordShadow::install(X87ControlWordShadow::M_off);
        const unsigned pcs[] = { _PC_24, _PC_53, _PC_64 };
        for (unsigned pc : pcs)
        {
            setPrecisionBits(pc);
            expectExact("off");
            check(X87::shadow::s_fastThread == 0, "off: no thread reads the shadow");
            check(X87::precision24() == (pc == _PC_24), "off: precision24 follows the hardware");
        }
        const X87ControlWordShadow::Statistics before = X87ControlWordShadow::getStatistics();
        FloatingPointUnit::setHardwareApplyEnabled(true);
        FloatingPointUnit::setHardwareControlWord(X87::hardwareControlWord());
        const X87ControlWordShadow::Statistics after = X87ControlWordShadow::getStatistics();
        check(after.setsSkipped == before.setsSkipped, "off: an fldcw of the word in force is still made");
        setPrecisionBits(_PC_53);
    }

    // ---- fast: the exe's writers keep the shadow exact ---------------------------------------------------------------------------------------------------------
    void testFastWriters()
    {
        setPrecisionBits(_PC_53);
        X87ControlWordShadow::install(X87ControlWordShadow::M_fast);
        check(X87ControlWordShadow::getMode() == X87ControlWordShadow::M_fast, "fast: installed (the DLL notification is available)");
        check(X87::shadow::s_fastThread == GetCurrentThreadId(), "fast: this thread reads the shadow");
        expectExact("fast, installed");

        FloatingPointUnit::setHardwareApplyEnabled(true);
        FloatingPointUnit::installFromControlWord(X87::hardwareControlWord());   // 24 bit, every exception masked
        expectExact("fast, FloatingPointUnit::install");
        check(X87::precision24(), "fast: install selects 24 bits");
        // the original's precision sequence of CollisionWorld::update, frame after frame (the previous mode picks the bits: 24 in the update, 64 after it)
        for (int frame = 0; frame < 6; ++frame)
        {
            FloatingPointUnit::update();
            X87ControlWordShadow::resync();
            expectExact("fast, frame start");
            const int saved = FloatingPointUnit::getPrecisionMode();
            FloatingPointUnit::setPrecision(2);
            expectExact("fast, setPrecision(2)");
            FloatingPointUnit::setPrecision(saved);
            expectExact("fast, setPrecision(saved)");
        }
        for (int mode = 0; mode < 4; ++mode)
        {
            FloatingPointUnit::setRounding(mode);
            expectExact("fast, setRounding");
        }
        FloatingPointUnit::setRounding(0);
        for (int which = 0; which < 6; ++which)
        {
            FloatingPointUnit::setException(which, false);
            expectExact("fast, setException");
        }

        // the redundant set is left out, a different one is made
        const unsigned short inForce = X87::hardwareControlWord();
        X87ControlWordShadow::Statistics before = X87ControlWordShadow::getStatistics();
        FloatingPointUnit::setHardwareControlWord(inForce);
        X87ControlWordShadow::Statistics after = X87ControlWordShadow::getStatistics();
        check(after.setsSkipped == before.setsSkipped + 1, "fast: the fldcw of the word in force is left out");
        check(X87::hardwareControlWord() == inForce, "fast: the word in force stays");
        const unsigned short other = static_cast<unsigned short>((inForce & 0xfcff) | ((inForce & 0x0300) == 0 ? 0x0200 : 0x0000));
        before = after;
        FloatingPointUnit::setHardwareControlWord(other);
        after = X87ControlWordShadow::getStatistics();
        check(after.setsMade == before.setsMade + 1 && after.setsSkipped == before.setsSkipped, "fast: a different word is set");
        check(X87::hardwareControlWord() == other, "fast: the different word is in force");
        expectExact("fast, after a different set");

        // a writer that does not tell the shadow leaves it stale (why every writer of the exe notes its change) -- and a resync repairs it
        setPrecisionBits(_PC_53);
        X87::shadow::noteControlWordChanged();
        expectExact("fast, after noteControlWordChanged");
        const unsigned short told53 = X87::controlWord();
        setPrecisionBits(_PC_24);
        check(X87::controlWord() == told53 && X87::hardwareControlWord() != told53, "fast: an untold change is not seen (the documented contract)");
        X87ControlWordShadow::resync();
        expectExact("fast, after resync");

        // a set that RESTORES the word the shadow still holds after an untold change (Report.cpp: OutputDebugString under a debugger resets the
        // precision, then setHardwareControlWord(the word before); FloatingPointUnit::update after any untold change) must still be made -- the v1.0 path makes it
        FloatingPointUnit::installFromControlWord(X87::hardwareControlWord());
        FloatingPointUnit::update();
        X87ControlWordShadow::resync();
        const unsigned short wanted = FloatingPointUnit::getSavedControlWord();
        expectExact("fast, before the untold change");
        check(X87::hardwareControlWord() == wanted, "fast: the saved word is in force");
        setPrecisionBits((wanted & 0x0300) == 0x0300 ? _PC_53 : _PC_64);   // untold: the shadow still says `wanted`
        check(X87::hardwareControlWord() != wanted && X87::controlWord() == wanted, "fast: the untold change leaves the shadow stale");
        FloatingPointUnit::setHardwareControlWord(wanted);                 // the restore of Report.cpp
        check(X87::hardwareControlWord() == wanted, "fast: a restore to the stale shadow's word is made (" + hex(X87::hardwareControlWord()) + ")");
        expectExact("fast, after the restore");
        setPrecisionBits((wanted & 0x0300) == 0x0300 ? _PC_53 : _PC_64);   // untold again
        FloatingPointUnit::update();                                       // the hardware differs from the saved word, so the set is made
        check(X87::hardwareControlWord() == wanted, "fast: FloatingPointUnit::update re-applies the word after an untold change (" + hex(X87::hardwareControlWord()) + ")");
        X87ControlWordShadow::resync();
        expectExact("fast, after update and resync");

        setPrecisionBits(_PC_53);
        X87::shadow::noteControlWordChanged();
    }

    // ---- other threads -----------------------------------------------------------------------------------------------------------------------------------------
    struct WorkerResult
    {
        unsigned pc;
        bool exact24, exact53;
        bool shadowUntouched;
    };

    DWORD WINAPI worker(LPVOID parameter)
    {
        WorkerResult &r = *static_cast<WorkerResult *>(parameter);
        const unsigned short mainWord = X87::shadow::s_word;
        setPrecisionBits(_PC_53);
        r.exact53 = X87::controlWord() == X87::hardwareControlWord() && !X87::precision24();
        setPrecisionBits(_PC_24);
        X87::shadow::noteControlWordChanged();   // on this thread: must not touch the main thread's shadow
        r.exact24 = X87::controlWord() == X87::hardwareControlWord() && X87::precision24();
        r.shadowUntouched = X87::shadow::s_word == mainWord;
        return 0;
    }

    void testOtherThreads()
    {
        X87ControlWordShadow::install(X87ControlWordShadow::M_fast);
        for (unsigned mainPc : { static_cast<unsigned>(_PC_24), static_cast<unsigned>(_PC_53) })
        {
            setPrecisionBits(mainPc);
            X87ControlWordShadow::resync();
            WorkerResult r = {};
            HANDLE thread = CreateThread(nullptr, 0, &worker, &r, 0, nullptr);
            WaitForSingleObject(thread, INFINITE);
            CloseHandle(thread);
            check(r.exact53 && r.exact24, "another thread reads its own hardware word");
            check(r.shadowUntouched, "another thread's writes leave the main thread's shadow alone");
            expectExact("main thread after the worker");
            check(X87::precision24() == (mainPc == _PC_24), "main thread's precision after the worker");
        }
    }

    // ---- DLL loads -----------------------------------------------------------------------------------------------------------------------------------------------
    std::string s_dllPath;

    DWORD WINAPI loadOnWorker(LPVOID)
    {
        HMODULE module = LoadLibraryA(s_dllPath.c_str());
        if (module)
            FreeLibrary(module);
        return 0;
    }

    void testDllLoads()
    {
        if (GetFileAttributesA(s_dllPath.c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            check(false, "the test DLL " + s_dllPath + " exists");
            return;
        }
        X87ControlWordShadow::install(X87ControlWordShadow::M_fast);
        setPrecisionBits(_PC_24);
        X87ControlWordShadow::resync();
        check(X87::precision24() && X87::shadow::s_fastThread != 0, "dll: the shadow is on at 24 bits");
        const X87ControlWordShadow::Statistics before = X87ControlWordShadow::getStatistics();
        HMODULE module = LoadLibraryA(s_dllPath.c_str());
        check(module != nullptr, "dll: loaded");
        check((X87::hardwareControlWord() & 0x0300) == 0x0300, "dll: its DllMain set 64 bit precision (" + hex(X87::hardwareControlWord()) + ")");
        expectExact("dll: the read after LoadLibrary");
        check(!X87::precision24(), "dll: the 64 bit precision is seen");
        check(X87::shadow::s_fastThread == 0, "dll: the shadow is off after the load");
        check(X87ControlWordShadow::getStatistics().invalidations > before.invalidations, "dll: the load was noticed");
        X87ControlWordShadow::resync();
        check(X87::shadow::s_fastThread != 0, "dll: the next resync switches the shadow on");
        expectExact("dll: after the resync");
        const unsigned long long beforeUnload = X87ControlWordShadow::getStatistics().invalidations;
        if (module)
            FreeLibrary(module);
        check(X87ControlWordShadow::getStatistics().invalidations > beforeUnload, "dll: the unload was noticed");
        expectExact("dll: after FreeLibrary");
        // a load on another thread changes nothing here
        setPrecisionBits(_PC_24);
        X87ControlWordShadow::resync();
        const unsigned long long beforeWorker = X87ControlWordShadow::getStatistics().invalidations;
        HANDLE thread = CreateThread(nullptr, 0, &loadOnWorker, nullptr, 0, nullptr);
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
        check(X87ControlWordShadow::getStatistics().invalidations == beforeWorker, "dll: a load on another thread does not switch the shadow off");
        check(X87::shadow::s_fastThread != 0 && X87::precision24(), "dll: the main thread keeps its 24 bit shadow");
        expectExact("dll: after the worker's load");
        setPrecisionBits(_PC_53);
        X87::shadow::noteControlWordChanged();
    }

    // ---- verify mode ---------------------------------------------------------------------------------------------------------------------------------------------
    void testVerify()
    {
        setPrecisionBits(_PC_24);
        X87ControlWordShadow::install(X87ControlWordShadow::M_verify);
        check(X87::shadow::s_fastThread == 0, "verify: the shadow is not used");
        const X87ControlWordShadow::Statistics before = X87ControlWordShadow::getStatistics();
        for (int i = 0; i < 1000; ++i)
            (void)X87::precision24();
        X87ControlWordShadow::Statistics after = X87ControlWordShadow::getStatistics();
        check(after.verifiedReads == before.verifiedReads + 1000, "verify: 1000 reads compared");
        check(after.mismatches == before.mismatches, "verify: no mismatch while every writer tells the shadow");
        FloatingPointUnit::setHardwareApplyEnabled(true);
        FloatingPointUnit::setPrecision(1);
        FloatingPointUnit::setPrecision(0);   // a 53 bit word (the previous mode's bits): the shadow follows
        (void)X87::precision24();
        after = X87ControlWordShadow::getStatistics();
        check(after.mismatches == before.mismatches, "verify: FloatingPointUnit's sets keep the shadow exact");
        setPrecisionBits(_PC_64);                   // untold
        const bool pc24 = X87::precision24();
        after = X87ControlWordShadow::getStatistics();
        check(!pc24, "verify: the reads are the hardware's");
        check(after.mismatches == before.mismatches + 1 && after.mismatchSites >= 1, "verify: the untold change is found with its code address");
        X87ControlWordShadow::resync();
        setPrecisionBits(_PC_53);
        X87::shadow::noteControlWordChanged();
        X87ControlWordShadow::install(X87ControlWordShadow::M_off);
    }

    // ---- the same results ---------------------------------------------------------------------------------------------------------------------------------------
    struct Lcg
    {
        uint32_t s = 12345u;
        float next(float lo, float hi)
        {
            s = s * 1664525u + 1013904223u;
            return lo + (hi - lo) * static_cast<float>(s >> 8) / 16777216.0f;
        }
    };

    uint32_t bits(float f)
    {
        uint32_t b;
        std::memcpy(&b, &f, sizeof(b));
        return b;
    }

    // a digest of the three functions' results over `count` inputs (the bits of every float and every bool)
    uint64_t digest(int count)
    {
        Lcg g;
        uint64_t h = 1469598103934665603ull;
        const auto mix = [&h](uint32_t v) { h = (h ^ v) * 1099511628211ull; };
        for (int i = 0; i < count; ++i)
        {
            Vector v(g.next(-500.f, 500.f), g.next(-500.f, 500.f), g.next(-500.f, 500.f));
            mix(v.normalize() ? 1u : 0u);
            mix(bits(v.x)); mix(bits(v.y)); mix(bits(v.z));
            const Vector a(g.next(-50.f, 50.f), g.next(-50.f, 50.f), g.next(-50.f, 50.f));
            const Vector b(g.next(-50.f, 50.f), g.next(-50.f, 50.f), g.next(-50.f, 50.f));
            const Vector c(g.next(-50.f, 50.f), g.next(-50.f, 50.f), g.next(-50.f, 50.f));
            const Plane plane(a, b, c);
            const Vector p0(g.next(-80.f, 80.f), g.next(-80.f, 80.f), g.next(-80.f, 80.f));
            const Vector p1(g.next(-80.f, 80.f), g.next(-80.f, 80.f), g.next(-80.f, 80.f));
            Vector hit;
            float t = 0.0f;
            mix(plane.findIntersection(p0, p1, hit, t) ? 1u : 0u);
            mix(bits(hit.x)); mix(bits(hit.y)); mix(bits(hit.z)); mix(bits(t));
            mix(hit.inPolygon(a, b, c) ? 1u : 0u);
        }
        return h;
    }

    double millisecondsOf(void (*body)(int), int count)
    {
        LARGE_INTEGER f, t0, t1;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&t0);
        body(count);
        QueryPerformanceCounter(&t1);
        return static_cast<double>(t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
    }

    volatile int s_sink = 0;
    void readLoop(int count)
    {
        int n = 0;
        for (int i = 0; i < count; ++i)
            n += X87::precision24() ? 1 : 0;
        s_sink = n;
    }
    void digestLoop(int count) { s_sink = static_cast<int>(digest(count)); }

    void testSameResults()
    {
        const int count = 200000;
        for (unsigned pc : { static_cast<unsigned>(_PC_24), static_cast<unsigned>(_PC_53) })
        {
            setPrecisionBits(pc);
            X87ControlWordShadow::install(X87ControlWordShadow::M_off);
            const uint64_t off = digest(count);
            X87ControlWordShadow::install(X87ControlWordShadow::M_fast);
            const uint64_t fast = digest(count);
            X87ControlWordShadow::install(X87ControlWordShadow::M_verify);
            const X87ControlWordShadow::Statistics before = X87ControlWordShadow::getStatistics();
            const uint64_t verify = digest(count);
            const X87ControlWordShadow::Statistics s = X87ControlWordShadow::getStatistics();
            char text[200];
            std::snprintf(text, sizeof(text), "same results at %s bits: off %016llx fast %016llx verify %016llx (%llu reads compared, %llu mismatches)",
                          pc == _PC_24 ? "24" : "53", static_cast<unsigned long long>(off), static_cast<unsigned long long>(fast),
                          static_cast<unsigned long long>(verify), s.verifiedReads - before.verifiedReads, s.mismatches - before.mismatches);
            std::printf("  %s\n", text);
            check(off == fast && off == verify, text);
            check(s.mismatches == before.mismatches, "no mismatch over the digest");
            check(s.verifiedReads - before.verifiedReads >= static_cast<unsigned long long>(count) * 3, "the digest's reads were compared");
        }

        // the cost (printed, not checked)
        setPrecisionBits(_PC_24);
        const int reads = 20000000;
        X87ControlWordShadow::install(X87ControlWordShadow::M_off);
        const double hardwareRead = millisecondsOf(&readLoop, reads);
        const double hardwareDigest = millisecondsOf(&digestLoop, count);
        X87ControlWordShadow::install(X87ControlWordShadow::M_fast);
        const double shadowRead = millisecondsOf(&readLoop, reads);
        const double shadowDigest = millisecondsOf(&digestLoop, count);
        X87ControlWordShadow::install(X87ControlWordShadow::M_off);
        std::printf("  cost of a read (precision24): hardware %.2f ns, shadow %.2f ns; normalize + findIntersection + inPolygon x %d: hardware %.1f ms, shadow %.1f ms (%+.1f %%)\n",
                    hardwareRead * 1e6 / reads, shadowRead * 1e6 / reads, count, hardwareDigest, shadowDigest, 100.0 * (shadowDigest / hardwareDigest - 1.0));
        setPrecisionBits(_PC_53);
    }
}

int main(int argc, char **argv)
{
#if defined(_M_X64)
    // the shadow is of the x86 hardware control word (fnstcw / fldcw); the x64 build has a software word (tests/x87Precision)
    std::printf("w34_04_x87_shadow_test: SKIPPED on x64 (the x87 control word is a software word there; see w64b_01_)\n");
    return 77;
#endif
    char modulePath[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, modulePath, MAX_PATH);
    std::string directory(modulePath);
    directory.resize(directory.find_last_of("\\/") + 1);
    s_dllPath = argc > 1 ? argv[1] : directory + "w34_04_fpu_dll.dll";

    std::printf("w34_04_x87_shadow_test\n");
    testOff();
    testFastWriters();
    testOtherThreads();
    testDllLoads();
    testVerify();
    testSameResults();
    X87ControlWordShadow::install(X87ControlWordShadow::M_off);
    std::printf("w34_04_x87_shadow_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
