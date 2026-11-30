// w64b_01_x87_word_test.cpp -- the x87 control word on x64, a software word (src/shared/foundation/X87Precision.h,
// FloatingPointUnit.cpp).
//
// On both architectures, with the same expectations (x86: the hardware word through fldcw / fnstcw; x64: the software word):
//   * the main thread and a new thread start with 0x027f (53 bit precision, round to nearest, every exception masked);
//   * X87::setControlWord / X87::controlWord / X87::hardwareControlWord: every one of the 65536 words reads back as X87::normalizeControlWord(word);
//   * the word is the thread's own: a worker starts with 0x027f whatever the main thread holds, its sets are not seen by the main thread, and a worker that
//     copies the main thread's word (the capture / apply of GroundLoadWork) rounds as the main thread does;
//   * X87::shadow::currentThread is GetCurrentThreadId (the TEB read: fs:[0x24] on x86, gs:[0x48] on x64);
//   * X87::setPrecision / X87::PrecisionScope / X87::withPrecisionBits, X87::precision24, X87::Rounder / X87::Ext at 24, 53 and 64 bits;
//   * FloatingPointUnit (install, update, setPrecision, setRounding, setException, the
//     word) sets the word and X87::controlWord reads it;
//   * X87ControlWordShadow in fast mode: X87::controlWord equals the thread's word after every writer;
//   * the C runtime's encoding: X87::crtFromControlWord / X87::controlWordFromCrt are inverse on every normalised word with a defined precision field.
// On x86 only, the model against the hardware and the C runtime themselves (what the x64 software word copies):
//   * fnstcw after a raw fldcw of every word equals X87::normalizeControlWord(word);
//   * X87::crtFromControlWord(word) equals the x87 half __control87_2 reports, for every normalised word;
//   * X87::crtControlLoad (controlWordFromCrt, and no load when the encoding does not change) equals what _control87(value, mask) leaves, for start words
//     x values x masks;
//   * X87::setPrecision equals _controlfp_s(&, _PC_24 / _PC_53 / _PC_64, _MCW_PC), X87::PrecisionScope's restore _controlfp_s(&, old, _MCW_PC).
#include "FloatingPointUnit.h"
#include "X87ControlWordShadow.h"
#include "X87Precision.h"

#include <float.h>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#if defined(_M_IX86)
#include <emmintrin.h>   // _mm_getcsr / _mm_setcsr: on x86 _control87 sets the SSE control register too
#endif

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
            if (s_failures <= 60)
                std::printf("FAIL: %s\n", what.c_str());
        }
    }

    std::string hex(unsigned v)
    {
        char text[16];
        std::snprintf(text, sizeof(text), "0x%04x", v);
        return text;
    }

    std::string hex8(unsigned v)
    {
        char text[16];
        std::snprintf(text, sizeof(text), "0x%08x", v);
        return text;
    }

    // the normalised words with every field value: the six exception masks x precision x rounding x infinity control (bit 6 reads 1)
    std::vector<unsigned short> normalisedWords()
    {
        std::vector<unsigned short> words;
        for (unsigned masks = 0; masks < 0x40; ++masks)
            for (unsigned pc = 0; pc < 4; ++pc)
                for (unsigned rc = 0; rc < 4; ++rc)
                    for (unsigned ic = 0; ic < 2; ++ic)
                        words.push_back(static_cast<unsigned short>(masks | 0x40 | (pc << 8) | (rc << 10) | (ic << 12)));
        return words;
    }

    // 1 + 2^-30, 2^130 (1 + 2^-24) (beyond the float range), a 31 bit Random draw and the float of the X87Precision.h example (1396930451 * 5.3513922691345215f)
    const double kNotA24BitNumber = 0x1.00000004p+0;
    const double kHuge = 0x1.000001p+130;
    const double kWide = 1396930451.0;
    const double kWideFactor = 5.3513922691345215;

#if defined(_M_IX86)
    // ---- the hardware itself, past X87::* -------------------------------------------------------------------------------------------------------------
    __declspec(noinline) unsigned short rawRead()
    {
        unsigned short cw = 0;
        __asm { fnstcw cw }
        return cw;
    }
    // fnclex first: an unmasked exception whose flag is pending would be raised by the next waiting x87 instruction
    __declspec(noinline) void rawLoad(unsigned short controlWord)
    {
        __asm { fnclex }
        __asm { fldcw controlWord }
    }

    unsigned crtPrecision(int bits) { return bits == 24 ? _PC_24 : (bits == 53 ? _PC_53 : _PC_64); }

    void hardwareChecks()
    {
        const unsigned short saved = rawRead();
        const unsigned int savedCsr = _mm_getcsr();

        // 1. the reserved bits: fnstcw after fldcw of every word
        int readBackMismatches = 0;
        unsigned short firstMismatch = 0, firstBack = 0;
        for (unsigned w = 0; w < 0x10000; ++w)
        {
            rawLoad(static_cast<unsigned short>(w));
            const unsigned short back = rawRead();
            rawLoad(saved);
            if (back != X87::normalizeControlWord(static_cast<unsigned short>(w)))
            {
                if (readBackMismatches++ == 0)
                {
                    firstMismatch = static_cast<unsigned short>(w);
                    firstBack = back;
                }
            }
        }
        check(readBackMismatches == 0, "x86 hardware: fnstcw after fldcw differs from normalizeControlWord for " + std::to_string(readBackMismatches) +
                                           " words (first " + hex(firstMismatch) + " reads " + hex(firstBack) + ")");

        // 2. X87::setControlWord is that fldcw, X87::hardwareControlWord / controlWord that fnstcw
        int setMismatches = 0;
        for (unsigned w = 0; w < 0x10000; ++w)
        {
            rawLoad(saved);
            X87::setControlWord(static_cast<unsigned short>(w));
            const unsigned short back = rawRead();
            const unsigned short viaRead = X87::hardwareControlWord();
            const unsigned short viaWord = X87::controlWord();
            rawLoad(saved);
            if (back != X87::normalizeControlWord(static_cast<unsigned short>(w)) || viaRead != back || viaWord != back)
                ++setMismatches;
        }
        check(setMismatches == 0, "x86: X87::setControlWord / hardwareControlWord / controlWord against fldcw / fnstcw: " + std::to_string(setMismatches) + " words differ");

        // 3. the C runtime's report of the x87 half
        int crtMismatches = 0;
        for (unsigned short w : normalisedWords())
        {
            rawLoad(w);
            unsigned int x87 = 0;
            __control87_2(0, 0, &x87, nullptr);
            rawLoad(saved);
            if (x87 != X87::crtFromControlWord(w))
            {
                if (crtMismatches++ < 8)
                    std::printf("  __control87_2 reports %s for %s, crtFromControlWord %s\n", hex8(x87).c_str(), hex(w).c_str(), hex8(X87::crtFromControlWord(w)).c_str());
            }
        }
        check(crtMismatches == 0, "x86: crtFromControlWord against __control87_2: " + std::to_string(crtMismatches) + " of " + std::to_string(normalisedWords().size()) + " words differ");

        // 4. what _control87(value, mask) loads
        const unsigned short starts[] = { 0x027f, 0x007f, 0x037f, 0x0f7f, 0x1b72, 0x0e40, 0x137b, 0x0a55, 0x017f, 0x1d40 };   // 0x017f / 0x1d40: precision 01
        const unsigned int masks[] = { _MCW_PC, _MCW_RC, _MCW_IC, _MCW_EM, _EM_INVALID, _EM_DENORMAL, _EM_ZERODIVIDE, _EM_OVERFLOW, _EM_UNDERFLOW, _EM_INEXACT,
                                       _MCW_PC | _MCW_RC, _MCW_EM | _MCW_PC, _MCW_EM | _MCW_RC | _MCW_PC | _MCW_IC, 0u };
        const unsigned int values[] = { 0u, _PC_24, _PC_53, _PC_64, 0x00030000u, _RC_DOWN, _RC_UP, _RC_CHOP, _IC_AFFINE, _MCW_EM, _EM_ZERODIVIDE | _EM_INEXACT,
                                        _PC_24 | _RC_CHOP | _IC_AFFINE, _MCW_EM | _MCW_RC | _MCW_PC | _MCW_IC, _EM_DENORMAL | _PC_53 | _RC_UP };
        int loadMismatches = 0, loadCases = 0;
        for (unsigned short start : starts)
            for (unsigned int mask : masks)
                for (unsigned int value : values)
                {
                    rawLoad(start);
                    _control87(value, mask);
                    const unsigned short actual = rawRead();
                    rawLoad(saved);
                    _mm_setcsr(savedCsr);
                    const unsigned short expected = X87::crtControlLoad(start, value, mask);
                    ++loadCases;
                    if (actual != expected)
                    {
                        if (loadMismatches++ < 8)
                            std::printf("  _control87(%s, %s) from %s loads %s, the model %s\n", hex8(value).c_str(), hex8(mask).c_str(), hex(start).c_str(), hex(actual).c_str(),
                                        hex(expected).c_str());
                    }
                }
        check(loadMismatches == 0, "x86: crtControlLoad against _control87: " + std::to_string(loadMismatches) + " of " + std::to_string(loadCases) + " cases differ");

        // 5. X87::setPrecision / PrecisionScope against _controlfp_s with _MCW_PC
        const int precisions[] = { 24, 53, 64 };
        for (unsigned short start : starts)
            for (int bits : precisions)
            {
                unsigned int ignored = 0;
                rawLoad(start);
                _controlfp_s(&ignored, crtPrecision(bits), _MCW_PC);
                const unsigned short viaCrt = rawRead();
                rawLoad(start);
                const unsigned short previous = X87::setPrecision(bits);
                const unsigned short viaModel = rawRead();
                check(viaCrt == viaModel && previous == X87::normalizeControlWord(start),
                      "x86: setPrecision(" + std::to_string(bits) + ") from " + hex(start) + ": " + hex(viaModel) + ", _controlfp_s " + hex(viaCrt));

                rawLoad(start);
                unsigned int old = 0;
                _controlfp_s(&old, 0, 0);
                _controlfp_s(&ignored, crtPrecision(bits), _MCW_PC);
                _controlfp_s(&ignored, old, _MCW_PC);
                const unsigned short restoredByCrt = rawRead();
                rawLoad(start);
                unsigned short inside = 0;
                {
                    const X87::PrecisionScope scope(bits);
                    inside = rawRead();
                }
                const unsigned short restoredByScope = rawRead();
                check(inside == viaCrt && restoredByScope == restoredByCrt,
                      "x86: PrecisionScope(" + std::to_string(bits) + ") from " + hex(start) + ": inside " + hex(inside) + ", after " + hex(restoredByScope) +
                          " (_controlfp_s: " + hex(viaCrt) + ", " + hex(restoredByCrt) + ")");
            }

        rawLoad(saved);
        _mm_setcsr(savedCsr);
        std::printf("x86 hardware / C runtime: 65536 read-backs, %u CRT reports, %d _control87 loads, %d precision selections compared\n",
                    static_cast<unsigned>(normalisedWords().size()), loadCases, static_cast<int>(sizeof(starts) / sizeof(starts[0]) * 3));
    }
#endif

    // ---- both architectures ----------------------------------------------------------------------------------------------------------------------------
    void wordChecks()
    {
        const unsigned short saved = X87::controlWord();
        int mismatches = 0;
        for (unsigned w = 0; w < 0x10000; ++w)
        {
            _clearfp();   // no pending flag for a word that unmasks an exception (x86)
            X87::setControlWord(static_cast<unsigned short>(w));
            const unsigned short back = X87::controlWord();
            const unsigned short hardware = X87::hardwareControlWord();
            const bool pc24 = X87::precision24();
            X87::setControlWord(saved);
            if (back != X87::normalizeControlWord(static_cast<unsigned short>(w)) || hardware != back || pc24 != ((w & 0x0300) == 0))
                ++mismatches;
        }
        check(mismatches == 0, "setControlWord -> controlWord / hardwareControlWord / precision24: " + std::to_string(mismatches) + " of 65536 words differ");
        check(X87::controlWord() == saved, "the word is restored after the sweep");

        check(X87::normalizeControlWord(0x027f) == 0x027f && X87::normalizeControlWord(0x007f) == 0x007f && X87::normalizeControlWord(0x037f) == 0x037f,
              "the usual words are normalised");
        check(X87::withPrecisionBits(0x0f7f, 24) == 0x0c7f && X87::withPrecisionBits(0x0c7f, 53) == 0x0e7f && X87::withPrecisionBits(0x0c7f, 64) == 0x0f7f,
              "withPrecisionBits replaces the precision field only");
    }

    void threadChecks()
    {
        check(X87::shadow::currentThread() == GetCurrentThreadId(), "X87::shadow::currentThread is GetCurrentThreadId (main thread)");
        const unsigned short saved = X87::controlWord();
        X87::setControlWord(0x007f);   // the main thread at 24 bits
        unsigned short workerStart = 0, workerAfter = 0, copiedWord = 0;
        unsigned long workerThread = 0, workerId = 0;
        double workerRounded = 0.0, copiedRounded = 0.0;
        std::thread fresh([&] {
            workerStart = X87::controlWord();
            workerThread = X87::shadow::currentThread();
            workerId = GetCurrentThreadId();
            const X87::Rounder q;
            workerRounded = q(kNotA24BitNumber);
            X87::setControlWord(0x037f);
            workerAfter = X87::controlWord();
        });
        fresh.join();
        check(workerStart == X87::kThreadStartControlWord, "a new thread starts with 0x027f, not the main thread's word (reads " + hex(workerStart) + ")");
        check(workerRounded == kNotA24BitNumber, "a new thread's Rounder does not round (53 bits)");
        check(workerAfter == 0x037f, "the worker's own set reads back");
        check(workerThread == workerId, "X87::shadow::currentThread is GetCurrentThreadId (worker)");
        check(X87::controlWord() == 0x007f, "the worker's set is not seen by the main thread (reads " + hex(X87::controlWord()) + ")");

        // GroundLoadWork's pattern: the main thread's word captured, applied on the worker
        const unsigned short captured = X87::controlWord();
        std::thread copying([&] {
            X87::setControlWord(captured);
            copiedWord = X87::controlWord();
            const X87::Rounder q;
            copiedRounded = q(kNotA24BitNumber);
        });
        copying.join();
        check(copiedWord == 0x007f && copiedRounded == 1.0, "a worker given the main thread's word rounds to 24 bits as the main thread does");

        const X87::Rounder mainRounder;
        check(mainRounder.pc24() && mainRounder(kNotA24BitNumber) == 1.0, "the main thread's Rounder rounds to 24 bits");
        X87::setControlWord(saved);
    }

    void precisionChecks()
    {
        const unsigned short saved = X87::controlWord();
        X87::setControlWord(X87::kThreadStartControlWord);

        const unsigned short previous = X87::setPrecision(24);
        check(previous == 0x027f && X87::controlWord() == 0x007f && X87::precision24(), "setPrecision(24) from 0x027f");
        {
            const X87::Rounder q;
            check(q.pc24() && q(kNotA24BitNumber) == 1.0 && q.full(kHuge) == 0x1p+130, "Rounder at 24 bits rounds (and keeps the x87 exponent range)");
            check(q.mul(kWide, kWideFactor) == 7475523072.0, "Rounder::mul at 24 bits is the x87's single rounding (7475523072)");
            const X87::Ext chain = q.e(kNotA24BitNumber) * 3.0 + q.e(1.0) * 0x1p-26;
            check(chain.v == 3.0, "Ext at 24 bits rounds every operation");
        }
        {
            const X87::PrecisionScope scope(53);
            check(X87::controlWord() == 0x027f && !X87::precision24(), "PrecisionScope(53) inside a 24 bit word");
            const X87::Rounder q;
            check(!q.pc24() && q(kNotA24BitNumber) == kNotA24BitNumber && q.mul(kWide, kWideFactor) == kWide * kWideFactor, "Rounder at 53 bits leaves the double");
            {
                const X87::PrecisionScope inner(64);
                check(X87::controlWord() == 0x037f && !X87::precision24(), "PrecisionScope(64) nested");
            }
            check(X87::controlWord() == 0x027f, "the nested scope restored 53 bits");
            X87::setControlWord(0x0e7f);   // the rounding control changed inside the scope: kept by the restore
        }
        check(X87::controlWord() == 0x0c7f, "PrecisionScope restores the precision field only (reads " + hex(X87::controlWord()) + ")");
        X87::setControlWord(saved);
    }

    void floatingPointUnitChecks()
    {
        const unsigned short saved = X87::controlWord();
        X87::setControlWord(X87::kThreadStartControlWord);
        FloatingPointUnit::setHardwareApplyEnabled(true);
        FloatingPointUnit::installFromControlWord(FloatingPointUnit::getControlWord());   // (0x027f & 0xf0ff) | 0x3f
        check(FloatingPointUnit::getSavedControlWord() == 0x007f && X87::controlWord() == 0x007f && FloatingPointUnit::getControlWord() == 0x007f,
              "FloatingPointUnit::install selects 24 bits and X87::controlWord reads it (" + hex(X87::controlWord()) + ")");
        FloatingPointUnit::setPrecision(2);   // the bits of the PREVIOUS mode (0): still 24 bits
        check(X87::controlWord() == 0x007f, "setPrecision(2) after mode 0 keeps 24 bits (the original's order)");
        FloatingPointUnit::setPrecision(0);   // previous mode 2 -> 0x300
        check(X87::controlWord() == 0x037f, "setPrecision(0) after mode 2 selects 64 bits (" + hex(X87::controlWord()) + ")");
        FloatingPointUnit::setRounding(1);    // chop
        check(X87::controlWord() == 0x0f7f, "setRounding(1) selects chop (" + hex(X87::controlWord()) + ")");
        FloatingPointUnit::setException(FloatingPointUnit::E_zeroDivide, true);
        const unsigned short unmasked = X87::controlWord();
        FloatingPointUnit::setException(FloatingPointUnit::E_zeroDivide, false);
        check(unmasked == 0x0f7b && X87::controlWord() == 0x0f7f, "setException unmasks / masks zero divide (" + hex(unmasked) + ")");
        X87::setControlWord(0x027f);          // a change FloatingPointUnit was not told about
        const int updates = FloatingPointUnit::getUpdateCount();
        FloatingPointUnit::update();          // the saved word again
        check(X87::controlWord() == 0x0f7f && FloatingPointUnit::getUpdateCount() == updates + 1, "FloatingPointUnit::update re-applies its word");
        FloatingPointUnit::setRounding(0);
        FloatingPointUnit::setPrecision(1);   // previous mode 0 -> 24 bits
        check(X87::controlWord() == 0x007f, "back to the retail word");
        FloatingPointUnit::setHardwareApplyEnabled(false);
        FloatingPointUnit::setPrecision(2);   // not applied
        check(X87::controlWord() == 0x007f, "with the application off FloatingPointUnit leaves the word alone");
        X87::setControlWord(saved);
    }

    void shadowChecks()
    {
        const unsigned short saved = X87::controlWord();
        X87ControlWordShadow::install(X87ControlWordShadow::M_fast);
        if (X87ControlWordShadow::getMode() != X87ControlWordShadow::M_fast)
        {
            std::printf("note: X87ControlWordShadow fast mode not available (no DLL load notification): shadow checks skipped\n");
            return;
        }
        const unsigned short words[] = { 0x007f, 0x027f, 0x037f, 0x0c7f, 0x1f7f };
        for (unsigned short w : words)
        {
            X87::setControlWord(w);
            check(X87::controlWord() == w && X87::hardwareControlWord() == w, "fast mode: X87::setControlWord(" + hex(w) + ") is read back exactly");
        }
        X87::setPrecision(24);
        check(X87::controlWord() == X87::hardwareControlWord() && X87::precision24(), "fast mode: setPrecision(24)");
        {
            const X87::PrecisionScope scope(53);
            check(X87::controlWord() == X87::hardwareControlWord() && !X87::precision24(), "fast mode: PrecisionScope(53)");
        }
        check(X87::controlWord() == X87::hardwareControlWord() && X87::precision24(), "fast mode: after the scope");
        FloatingPointUnit::setHardwareApplyEnabled(true);
        FloatingPointUnit::installFromControlWord(0x027f);
        check(X87::controlWord() == 0x007f && X87::hardwareControlWord() == 0x007f, "fast mode: FloatingPointUnit::install");
        FloatingPointUnit::setHardwareApplyEnabled(false);
        X87ControlWordShadow::remove();
        X87::setControlWord(saved);
    }

    void encodingChecks()
    {
        int roundTrip = 0;
        for (unsigned short w : normalisedWords())
        {
            const unsigned short expected = (w & 0x0300) == 0x0100 ? static_cast<unsigned short>(w | 0x0300) : w;   // the reserved precision 01 reads as 64 bits
            if (X87::normalizeControlWord(X87::controlWordFromCrt(X87::crtFromControlWord(w))) != expected)
                ++roundTrip;
        }
        check(roundTrip == 0, "controlWordFromCrt(crtFromControlWord(w)) == w: " + std::to_string(roundTrip) + " words differ");
        check(X87::crtFromControlWord(0x027f) == (_MCW_EM | _PC_53), "0x027f is _MCW_EM | _PC_53 (" + hex8(X87::crtFromControlWord(0x027f)) + ")");
        check(X87::crtFromControlWord(0x007f) == (_MCW_EM | _PC_24), "0x007f is _MCW_EM | _PC_24");
        check(X87::crtFromControlWord(0x1f40) == (_PC_64 | _RC_CHOP | _IC_AFFINE), "0x1f40 is _PC_64 | _RC_CHOP | _IC_AFFINE, no exception masked");
        check(X87::controlWordFromCrt(_MCW_EM | _PC_24 | _RC_DOWN) == 0x043f && X87::controlWordFromCrt(_MCW_EM | _PC_53 | _RC_UP) == 0x0a3f,
              "controlWordFromCrt of the rounding modes");
        check(X87::crtControlLoad(0x017f, _PC_64, _MCW_PC) == 0x017f && X87::crtControlLoad(0x017f, _PC_53, _MCW_PC) == 0x027f &&
                  X87::crtControlLoad(0x027f, _PC_53, _MCW_PC) == 0x027f && X87::crtControlLoad(0x007f, 0x00030000u, _MCW_PC) == 0x007f,
              "crtControlLoad: no load when the encoding does not change (the reserved precision 01 stays), an undefined precision field is 24 bits");
        const unsigned short saved = X87::controlWord();
        X87::setControlWord(0x017f);
        X87::setPrecision(64);
        const unsigned short kept = X87::controlWord();
        X87::setControlWord(saved);
        check(kept == 0x017f, "setPrecision(64) keeps the reserved precision 01, as _controlfp_s(&, _PC_64, _MCW_PC) does (" + hex(kept) + ")");
    }
}

int main()
{
    // the very first read of the process: the word the main thread starts with
    const unsigned short startWord = X87::controlWord();
    check(startWord == X87::kThreadStartControlWord, "the main thread starts with 0x027f (reads " + hex(startWord) + ")");
#if defined(_M_IX86)
    const char *arch = "x86 (the hardware word)";
#elif defined(_M_X64)
    const char *arch = "x64 (the software word)";
#else
    const char *arch = "other (the software word)";
#endif
    std::printf("w64b_01_x87_word_test: %s\n", arch);

    wordChecks();
    threadChecks();
    precisionChecks();
    floatingPointUnitChecks();
    shadowChecks();
    encodingChecks();
#if defined(_M_IX86)
    hardwareChecks();
#endif
    check(X87::controlWord() == startWord, "the main thread's word is restored at the end");

    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    if (s_failures != 0)
    {
        std::printf("FAILED\n");
        return 1;
    }
    std::printf("PASSED\n");
    return 0;
}
