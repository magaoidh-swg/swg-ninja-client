// x87 precision-control model
// X87Precision.h
//
// (lives in sharedFoundation next to FloatingPointUnit so sharedRandom can use it; src/shared/math/X87Precision.h forwards here)
// The retail client runs with the x87 precision control at 24 bits (FloatingPointUnit::install sets (cw & 0xf0ff) | 0x3f and FloatingPointUnit::update
// re-applies it every frame), and the original clientGraphics code is x87 code whose intermediate results stay in 80-bit registers: every add,
// subtract, multiply and divide is rounded to the precision selected by the control word, loads of ints (fild) and floats are exact, and only the
// final fstp rounds to a float.  X87::Rounder models exactly that for code written with double arithmetic: `r(a * b)` rounds the double result to
// 24 bits when the control word says so and leaves it alone otherwise (53-bit, the project-wide test convention).  For float operands one double
// operation followed by a round to float is exactly the correctly rounded float operation (double rounding is innocuous for + - * / and
// operands of at most 24 bits), so the model is bit exact for the original sequences.
// PROJECT DECISION: the reconstruction runs at the precision the retail client runs at.  FloatingPointUnit::install selects 24
// bits; ClientMain opts the hardware application in (FloatingPointUnit::setHardwareApplyEnabled) and the per-frame FloatingPointUnit::update
// re-applies it.  Library code never forces a precision itself: Rounder only OBSERVES the control word, so every function is bit exact
// against the original at PC_24 (the retail setting) and at PC_53 (the setting of unit tests that call no FloatingPointUnit::install).
// Rounder reads the word once per function; a function that constructs it per call pays one fnstcw.
// With [ClientImprovements] fastFpuControl on, the main thread's reads come from an exact shadow instead (X87::shadow below).
// Transcendental instructions (fptan) are not affected by the precision control and are executed by the instruction itself (inline asm).
// x64: x64 code computes with SSE2 only and its C runtime has no x87 precision control
// (_controlfp_s refuses _MCW_PC there), so on x64 the control word is a SOFTWARE word: one per thread (X87::software::t_controlWord, starting as a Windows
// thread's hardware word does, 0x027f), loaded by X87::setControlWord (FloatingPointUnit::setHardwareControlWord on x64), read by
// X87::controlWord / hardwareControlWord, and normalised as the hardware normalises an fldcw (normalizeControlWord).  Rounder / Ext keep their arithmetic;
// only the place the word comes from differs.  On x86 everything is the hardware word.
#ifndef SWG_SHARED_MATH_X87PRECISION_H
#define SWG_SHARED_MATH_X87PRECISION_H

#include <float.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#if defined(_MSC_VER)
#include <intrin.h>   // __readfsdword, _ReturnAddress; __readgsqword
#endif

#if defined(_M_X64)
// X87::fpatanToFloat on x64 is the instruction sequence itself, an ml64 routine of X87Instructions_x64.asm (X87Instructions.h)
extern "C" float swg_x87_fpatan_to_float(double y, double x, unsigned controlWord);
#endif

namespace X87
{
    // ---- the fields of the word, the start word, the normalisation of a load (new code for the x64 software word) ------------------------------------------
    //
    // The x87 control word: bits 0-5 the exception masks (invalid, denormal, zero divide, overflow, underflow, precision), 8-9 the precision control (00 = 24 bit,
    // 01 reserved, 10 = 53 bit, 11 = 64 bit), 10-11 the rounding control (nearest, down, up, chop), 12 the infinity control; 6, 7 and 13-15 are reserved.
    constexpr unsigned short kPrecisionControlMask = 0x0300;
    constexpr unsigned short kRoundingControlMask = 0x0c00;
    // the word a Windows thread starts with (53 bit precision, round to nearest, every exception masked): the hardware's on x86 (measured by
    // tests/x87Precision for the main thread and new threads), the software word's on x64
    constexpr unsigned short kThreadStartControlWord = 0x027f;
    // what fnstcw reads after an fldcw of `word`: the reserved bits 7 and 13-15 read 0, the reserved bit 6 reads 1 (measured on the x86 build for every one of
    // the 65536 words: tests/x87Precision); the software word of x64 is normalised the same way
    constexpr unsigned short normalizeControlWord(unsigned short word) { return static_cast<unsigned short>((word & 0x1f3f) | 0x0040); }
    // `word` with its precision control replaced: `bits` 24, 53 or 64 (any other value selects 64, the field's remaining state)
    constexpr unsigned short withPrecisionBits(unsigned short word, int bits)
    {
        return static_cast<unsigned short>((word & ~kPrecisionControlMask) | (bits == 24 ? 0x0000 : (bits == 53 ? 0x0200 : 0x0300)));
    }

#if !defined(_M_IX86)
    namespace software
    {
        // the calling thread's x87 control word on x64: one per thread (and, as the shadow's variables below, one set per module: exe / DLL); written only by
        // X87::setControlWord.  Constant initialised, so a thread reads its start word without an initialisation guard.
        inline thread_local unsigned short t_controlWord = kThreadStartControlWord;
    }
#endif

    // The x87 control word of the executing thread (fnstcw): bits 8-9 are the precision control (00 = 24 bit, 10 = 53 bit, 11 = 64 bit).
    // One instruction instead of the CRT's _controlfp_s (which also reads and merges the SSE control register and is a full call chain):
    // Rounder is constructed in hot paths such as Vector::normalize (project decision, see below).
    // Not inlined on purpose: MSVC compiles a function containing __asm without optimisation, and inlining this one would do that to every caller.
    // (controlWord below makes this read unless the calling thread's word is shadowed.)
    // On x64 this is the thread's software word.
#if defined(_M_IX86)
    __declspec(noinline)
#endif
    inline unsigned short hardwareControlWord()
    {
#if defined(_M_IX86)
        unsigned short cw = 0;
        __asm { fnstcw cw }
        return cw;
#else
        return software::t_controlWord;
#endif
    }

    // ---- [ClientImprovements] fastFpuControl: the shadow of the main thread's control word ------------------------------------------------------------------
    //
    // ORIGINAL DESIGN (no original counterpart: the original's x87 code never reads the word, the hardware applies it).  Every Rounder construction reads the
    // word, millions of times a second in the collision code of a space scene, where the fnstcw call is a measurable share of the main thread's time.  With
    // the key on, the exe keeps a copy of its MAIN thread's word that is exact at every read: X87ControlWordShadow (src/shared/foundation) re-reads the
    // hardware at the start of every frame (after FloatingPointUnit::update) and after the message pump, every writer of the exe's code updates it after its
    // fldcw / _controlfp_s (noteControlWordChanged), and a DLL load on the main thread (whose C runtime start-up may set the word) switches it off until the
    // next re-read.  Reads of every other thread, of every module that never switches it on (the graphics plugin, the tests), and every read while it is
    // off are hardware reads.  The variables are C++17 inline variables: one set per module (exe / DLL).
    // Verify mode (SWG_W34_04_VERIFY=1, test support): the shadow is kept but not used; every hardware read of the thread is compared with it (s_mismatches).
    namespace shadow
    {
        inline unsigned long s_fastThread = 0;      // reads of this thread return s_word (0: none; a thread id is never 0)
        inline unsigned short s_word = 0;           // the word of s_validThread, exactly
        inline unsigned long s_validThread = 0;     // the thread whose word s_word is (0: not known) -- kept in verify mode too
        inline unsigned long s_verifyThread = 0;    // verify mode: the hardware reads of this thread are compared with s_word
        inline unsigned long long s_verifiedReads = 0;
        inline unsigned long long s_mismatches = 0;
        inline void *s_mismatchSites[8] = {};       // the first distinct code addresses whose read disagreed (the function that constructed the Rounder)
        inline unsigned s_mismatchSiteCount = 0;

#if defined(_M_IX86)
        inline unsigned long currentThread() { return __readfsdword(0x24); }   // TEB ClientId.UniqueThread (what GetCurrentThreadId returns)
#elif defined(_M_X64)
        // the 64-bit TEB's ClientId.UniqueThread (gs:[0x48], what GetCurrentThreadId returns there); thread ids fit 32 bits (GetCurrentThreadId's DWORD)
        inline unsigned long currentThread() { return static_cast<unsigned long>(__readgsqword(0x48)); }
#else
        inline unsigned long currentThread() { return 0; }
#endif

        // verify mode: a hardware read of s_verifyThread (not inlined: the rare path stays out of the callers)
#if defined(_M_IX86)
        __declspec(noinline)
#endif
        inline void noteHardwareRead(unsigned short word)
        {
            ++s_verifiedReads;
            if (s_validThread == currentThread() && word != s_word)
            {
                ++s_mismatches;
#if defined(_MSC_VER)
                void *const site = _ReturnAddress();
                bool known = false;
                for (unsigned i = 0; i < s_mismatchSiteCount; ++i)
                    known = known || s_mismatchSites[i] == site;
                if (!known && s_mismatchSiteCount < 8)
                    s_mismatchSites[s_mismatchSiteCount++] = site;
#endif
            }
        }

        // the calling thread's word is read again: s_word becomes exact for it (fast: its reads use it from now on)
        inline void resyncCurrentThread(bool fast)
        {
            const unsigned long thread = currentThread();
            s_fastThread = 0;
            s_word = hardwareControlWord();
            s_validThread = thread;
            if (fast)
                s_fastThread = thread;
        }

        // nothing is known any more (reads are hardware reads until the next resync)
        inline void invalidate()
        {
            s_fastThread = 0;
            s_validThread = 0;
        }

        // for code that changed the calling thread's word itself (fldcw, _controlfp_s): the shadow follows it.  Nothing happens on any other thread.
        inline void noteControlWordChanged()
        {
            if (s_validThread != 0 && s_validThread == currentThread())
                s_word = hardwareControlWord();
        }
    }

    // The x87 control word of the executing thread.  Default path: the hardware read.  With fastFpuControl on: the main thread's exact shadow.
    // On x64 it is the thread's software word itself -- the shadow is the value there (a thread-local read costs no more than the shadow's test), so neither
    // the fast nor the verify mode of X87ControlWordShadow changes a read on x64.
    inline unsigned short controlWord()
    {
#if defined(_M_IX86)
        const unsigned long thread = shadow::currentThread();
        if (shadow::s_fastThread == thread)
            return shadow::s_word;
        const unsigned short word = hardwareControlWord();
        if (shadow::s_verifyThread == thread)
            shadow::noteHardwareRead(word);
        return word;
#else
        return software::t_controlWord;
#endif
    }

    inline bool precision24() { return (controlWord() & 0x0300) == 0x0000; }

    // ---- loading the word, selecting a precision, the C runtime's encoding (new code, portable across x86 and x64) -----------------------------------------
    //
    // X87::setControlWord loads the calling thread's word: fldcw on x86 (not inlined: see hardwareControlWord), the software word on x64 (normalised as the
    // hardware normalises the load).  The shadow follows (noteControlWordChanged: nothing unless the calling thread's word is shadowed).  The portable form of
    // `fldcw` for code that runs on both architectures; FloatingPointUnit::setHardwareControlWord uses it on x64.
#if defined(_M_IX86)
    __declspec(noinline) inline void setControlWord(unsigned short newWord)
    {
        __asm { fldcw newWord }
        shadow::noteControlWordChanged();
    }
#else
    inline void setControlWord(unsigned short newWord)
    {
        software::t_controlWord = normalizeControlWord(newWord);
        shadow::noteControlWordChanged();
    }
#endif

    // The x87 half of the C runtime's control word encoding (float.h: the _EM_ masks, _MCW_RC, _MCW_PC, _MCW_IC; what __control87_2 reports for the x87 and
    // _control87 returns on x86).  crtFromControlWord is the CRT's translation of a hardware word (the reserved precision 01 reports as _PC_64);
    // controlWordFromCrt the reverse that _control87 loads (an undefined precision field 0x30000 loads as 24 bits; reserved bits stay 0, the load sets bit 6).
    // On x64 they give the x87 half the CRT does not report (Direct3d9ShaderBuild's state key); the x86 build checks both against the CRT itself.
    constexpr unsigned int crtFromControlWord(unsigned short word)
    {
        return ((word & 0x0001) ? static_cast<unsigned int>(_EM_INVALID) : 0u) | ((word & 0x0002) ? static_cast<unsigned int>(_EM_DENORMAL) : 0u) |
               ((word & 0x0004) ? static_cast<unsigned int>(_EM_ZERODIVIDE) : 0u) | ((word & 0x0008) ? static_cast<unsigned int>(_EM_OVERFLOW) : 0u) |
               ((word & 0x0010) ? static_cast<unsigned int>(_EM_UNDERFLOW) : 0u) | ((word & 0x0020) ? static_cast<unsigned int>(_EM_INEXACT) : 0u) |
               ((word & 0x0c00) == 0x0400 ? static_cast<unsigned int>(_RC_DOWN)
                                          : (word & 0x0c00) == 0x0800 ? static_cast<unsigned int>(_RC_UP)
                                                                      : (word & 0x0c00) == 0x0c00 ? static_cast<unsigned int>(_RC_CHOP) : 0u) |
               ((word & 0x0300) == 0x0000 ? static_cast<unsigned int>(_PC_24) : (word & 0x0300) == 0x0200 ? static_cast<unsigned int>(_PC_53) : 0u) |
               ((word & 0x1000) ? static_cast<unsigned int>(_IC_AFFINE) : 0u);
    }
    constexpr unsigned short controlWordFromCrt(unsigned int crt)
    {
        return static_cast<unsigned short>(
            ((crt & _EM_INVALID) ? 0x0001 : 0) | ((crt & _EM_DENORMAL) ? 0x0002 : 0) | ((crt & _EM_ZERODIVIDE) ? 0x0004 : 0) | ((crt & _EM_OVERFLOW) ? 0x0008 : 0) |
            ((crt & _EM_UNDERFLOW) ? 0x0010 : 0) | ((crt & _EM_INEXACT) ? 0x0020 : 0) |
            ((crt & _MCW_RC) == _RC_DOWN ? 0x0400 : (crt & _MCW_RC) == _RC_UP ? 0x0800 : (crt & _MCW_RC) == _RC_CHOP ? 0x0c00 : 0) |
            ((crt & _MCW_PC) == _PC_53 ? 0x0200 : (crt & _MCW_PC) == _PC_64 ? 0x0300 : 0) | ((crt & _MCW_IC) == _IC_AFFINE ? 0x1000 : 0));
    }
    // the word the x86 C runtime leaves after _control87(value, mask) / _controlfp_s(&, value, mask) from `current` (its x87 half): the new encoding is
    // (value & mask) | (encoding of current & ~mask), and the C runtime loads it only when it differs from the current one -- otherwise the word is left as it
    // is, which is visible only for the reserved precision 01 (it reports as _PC_64: selecting _PC_64 keeps the 01).  Measured on x86 (tests/x87Precision).
    constexpr unsigned short crtControlLoad(unsigned short current, unsigned int value, unsigned int mask)
    {
        return ((value & mask) | (crtFromControlWord(current) & ~mask)) == crtFromControlWord(current)
                   ? current
                   : normalizeControlWord(controlWordFromCrt((value & mask) | (crtFromControlWord(current) & ~mask)));
    }

    // selects 24, 53 or 64 bit precision for the calling thread (the precision field; the rest of the word is kept) and returns the previous word: the portable
    // form of _controlfp_s(&, _PC_24 / _PC_53 / _PC_64, _MCW_PC), which the x64 C runtime refuses (the x86 build checks the two give the same word, the
    // reserved precision 01 included)
    inline unsigned short setPrecision(int bits)
    {
        const unsigned short previous = hardwareControlWord();
        const unsigned short next =
            crtControlLoad(previous, bits == 24 ? static_cast<unsigned int>(_PC_24) : (bits == 53 ? static_cast<unsigned int>(_PC_53) : static_cast<unsigned int>(_PC_64)),
                           static_cast<unsigned int>(_MCW_PC));
        if (next != previous)
            setControlWord(next);
        return previous;
    }

    // a precision for the extent of a scope; the end restores the previous precision and keeps the rest of the word as it then is -- the guards of the
    // terrain generator and the particle emitter, _controlfp_s(&old, 0, 0) / (_PC_xx, _MCW_PC) ... (old, _MCW_PC), in portable form (the same words, checked on x86)
    class PrecisionScope
    {
    public:
        explicit PrecisionScope(int bits) : m_previous(setPrecision(bits)) {}
        ~PrecisionScope()
        {
            const unsigned short current = hardwareControlWord();
            const unsigned short restored = crtControlLoad(current, crtFromControlWord(m_previous), static_cast<unsigned int>(_MCW_PC));
            if (restored != current)
                setControlWord(restored);
        }
        PrecisionScope(const PrecisionScope &) = delete;
        PrecisionScope &operator=(const PrecisionScope &) = delete;
        unsigned short previousWord() const { return m_previous; }

    private:
        unsigned short m_previous;
    };

    // ---- rounding a double to the 24 bit mantissa of PC_24 -------------------------------------------------------------------------------------
    //
    // round24Float: a cast to float and back.  Exactly the x87 result for every value in the normal float range (1.18e-38 <= |v| <= 3.4e38) -- round to
    // nearest even at 24 bits -- and the model Rounder uses: the operands of the hot paths (Vector::normalize, the Plane / Transform / Quaternion
    // chains) are floats and their intermediates stay in that range.  Outside it the x87 keeps its extended exponent range (24 bit mantissa, 15 bit
    // exponent) where the cast overflows to infinity or denormalises.
    inline double round24Float(double v) { return static_cast<double>(static_cast<float>(v)); }

    // round24: the same rounding with the extended exponent range, for expressions over arbitrary doubles (X87::Ext: PolySolver, whose operands are not
    // floats).  Inside the float range it is the cast; a value in 1e-60 .. 1.18e-38 or 3.4e38 .. 1e60 is scaled by an exact power of two into the float
    // range, rounded there and scaled back; zero, infinity and NaN are returned unchanged.  Values beyond 1e+-60 do occur (the
    // contacts of Contact3d at the time -REAL_MAX square coordinates of 1e37): their mantissa is rounded through frexp / ldexp (round24Wide).
    // The result is assigned first and fixed afterwards because MSVC otherwise merges the two paths through a stack
    // slot, which doubles the cost of every operation.
    inline double round24Wide(double v)
    {
        int exponent = 0;
        const double mantissa = std::frexp(v, &exponent);                                    // 0.5 <= |mantissa| < 1: inside the float range
        return std::ldexp(static_cast<double>(static_cast<float>(mantissa)), exponent);      // 24-bit round to nearest even, then the exponent back
    }
    inline double round24(double v)
    {
        double r = static_cast<double>(static_cast<float>(v));
        const double a = v < 0.0 ? -v : v;
        if (!(a >= 1.1754943508222875e-38 && a <= 3.4e38))
        {
            if (a < 1.1754943508222875e-38)
                r = a >= 1e-60 ? static_cast<double>(static_cast<float>(v * 1.6069380442589903e+60)) * 6.223015277861142e-61   // 2^200, 2^-200
                               : (a > 0.0 ? round24Wide(v) : v);
            else
                r = a <= 1e60 ? static_cast<double>(static_cast<float>(v * 6.223015277861142e-61)) * 1.6069380442589903e+60
                              : (a <= 1.7976931348623157e+308 ? round24Wide(v) : v);                                  // infinity and NaN unchanged
        }
        return r;
    }

    // ---- single rounding to 24 bits for operands WIDER than 24 bits --------------------------------------------------------------------------------
    //
    // round24(a op b) is the x87 PC_24 result only when the exact result of `a op b` survives the double operation unrounded or the double rounding
    // is innocuous -- true for + - * / sqrt of operands of at most 24 bits (floats, earlier PC_24 results, small ints).  With a wider operand -- an
    // fild of an int with more than 24 significant bits (Random draws), an fld qword / fmul qword of a double (PolySolver's coefficients, 0.8,
    // 1/3) -- the 53 bit rounding now and then (about 2^-29 per operation) lands exactly on a 24 bit tie the exact result was not on, and rounding
    // that tie again goes the wrong way (e.g. 1396930451 * 5.3513922691345215f: 7475522560 instead of the x87's 7475523072).  These helpers obtain
    // the exact error of the double operation (error-free transformations, exact under SSE2 / fp:precise unless the error term under- or
    // overflows), round to odd at 53 bits and then to 24 bits: 53 >= 24 + 2, so that is the single correctly rounded result the x87 computes.
    namespace detail
    {
        // v = RN53(exact), `err` has the sign of exact - v (0: v is exact).  Round to odd: an inexact v with an even last bit moves one ulp
        // towards the exact value (the exact value lies strictly between v and that neighbour).
        inline double toOdd(double v, double err)
        {
            if (!(err > 0.0 || err < 0.0) || v == 0.0 || !(v - v == 0.0))   // exact, zero, infinite or NaN (a NaN error: out of range)
                return v;
            uint64_t bits;
            std::memcpy(&bits, &v, sizeof(bits));
            if ((bits & 1u) == 0u)
            {
                if ((err > 0.0) == (v > 0.0))
                    ++bits;
                else
                    --bits;
                std::memcpy(&v, &bits, sizeof(bits));
            }
            return v;
        }
        // exact a * b - p for p = RN53(a * b) (Dekker / Veltkamp split)
        inline double productError(double a, double b, double p)
        {
            const double ca = 134217729.0 * a, cb = 134217729.0 * b;   // 2^27 + 1
            const double ah = ca - (ca - a), al = a - ah;
            const double bh = cb - (cb - b), bl = b - bh;
            return (((ah * bh - p) + ah * bl) + al * bh) + al * bl;
        }
    }

    inline double add24(double a, double b)
    {
        const double s = a + b;
        const double bb = s - a;
        return round24(detail::toOdd(s, (a - (s - bb)) + (b - bb)));   // TwoSum error
    }
    inline double sub24(double a, double b) { return add24(a, -b); }
    inline double mul24(double a, double b)
    {
        const double p = a * b;
        if (!(p - p == 0.0))
            return round24(p);
        return round24(detail::toOdd(p, detail::productError(a, b, p)));
    }
    inline double div24(double a, double b)
    {
        const double q = a / b;
        if (q == 0.0 || !(q - q == 0.0))
            return round24(q);
        const double p = q * b;
        const double r = (a - p) - detail::productError(q, b, p);           // the exact remainder a - q*b (representable for a correctly rounded q)
        return round24(detail::toOdd(q, b > 0.0 ? r : -r));
    }
    inline double sqrt24(double a)
    {
        const double s = std::sqrt(a);
        if (!(s > 0.0) || !(s - s == 0.0))
            return round24(s);
        const double p = s * s;
        return round24(detail::toOdd(s, (a - p) - detail::productError(s, s, p)));
    }

    // An x87 register value: a double that rounds to the precision control after every + - * / (the flag is the Rounder's, copied from operand to
    // result).  Lets a function replay a machine-code expression with its association unchanged -- `q.e(a) * b + q.e(c) * d` rounds the two
    // products and the sum exactly as the fmul / fmul / faddp chain does -- instead of wrapping every operation in r(...).  At PC_24 every
    // operation is the single rounding of the exact result (add24 .. div24), so operands wider than 24 bits (PolySolver's doubles) are exact too.
    struct Ext
    {
        double v;
        bool   pc24;
        double round(double x) const { return pc24 ? round24(x) : x; }
        Ext   make(double x) const { Ext r = { round(x), pc24 }; return r; }
        Ext   add(double x, double y) const { Ext r = { pc24 ? add24(x, y) : x + y, pc24 }; return r; }
        Ext   sub(double x, double y) const { Ext r = { pc24 ? sub24(x, y) : x - y, pc24 }; return r; }
        Ext   mul(double x, double y) const { Ext r = { pc24 ? mul24(x, y) : x * y, pc24 }; return r; }
        Ext   div(double x, double y) const { Ext r = { pc24 ? div24(x, y) : x / y, pc24 }; return r; }
        float toFloat() const { return static_cast<float>(v); }          // fstp dword
        Ext   operator-() const { Ext r = { -v, pc24 }; return r; }       // fchs (exact)
    };
    inline Ext operator+(const Ext &a, const Ext &b) { return a.add(a.v, b.v); }
    inline Ext operator-(const Ext &a, const Ext &b) { return a.sub(a.v, b.v); }
    inline Ext operator*(const Ext &a, const Ext &b) { return a.mul(a.v, b.v); }
    inline Ext operator/(const Ext &a, const Ext &b) { return a.div(a.v, b.v); }
    inline Ext operator+(const Ext &a, double b) { return a.add(a.v, b); }
    inline Ext operator-(const Ext &a, double b) { return a.sub(a.v, b); }
    inline Ext operator*(const Ext &a, double b) { return a.mul(a.v, b); }
    inline Ext operator/(const Ext &a, double b) { return a.div(a.v, b); }
    inline Ext operator+(double a, const Ext &b) { return b.add(a, b.v); }
    inline Ext operator-(double a, const Ext &b) { return b.sub(a, b.v); }
    inline Ext operator*(double a, const Ext &b) { return b.mul(a, b.v); }
    inline Ext operator/(double a, const Ext &b) { return b.div(a, b.v); }
    inline bool operator<(const Ext &a, double b) { return a.v < b; }
    inline bool operator>(const Ext &a, double b) { return a.v > b; }
    inline bool operator<=(const Ext &a, double b) { return a.v <= b; }
    inline bool operator>=(const Ext &a, double b) { return a.v >= b; }
    inline bool operator<(const Ext &a, const Ext &b) { return a.v < b.v; }
    inline bool operator>(const Ext &a, const Ext &b) { return a.v > b.v; }
    inline bool operator<=(const Ext &a, const Ext &b) { return a.v <= b.v; }
    inline bool operator>=(const Ext &a, const Ext &b) { return a.v >= b.v; }
    inline float toFloat(const Ext &a) { return a.toFloat(); }

    struct Rounder
    {
        Rounder() : m_pc24(precision24()) {}
        double operator()(double v) const { return m_pc24 ? round24Float(v) : v; }
        // the same rounding with the x87's exponent range (round24): for float-sized operands whose results may leave the float range (the squares of
        // large components, their reciprocals); operator() overflows to infinity / denormalises there
        double full(double v) const { return m_pc24 ? round24(v) : v; }
        bool pc24() const { return m_pc24; }
        // an exact load (fld dword / fild) as an x87 register value
        Ext e(double v) const { Ext r = { v, m_pc24 }; return r; }
        Ext sqrt(const Ext &a) const { Ext r = { m_pc24 ? sqrt24(a.v) : std::sqrt(a.v), m_pc24 }; return r; }   // fsqrt rounds to the precision control
        // one multiply with an operand wider than 24 bits (fild of a 31 bit Random draw, fmul qword), rounded once like the x87 does;
        // operator() suffices when both operands have at most 24 bits
        double mul(double a, double b) const { return m_pc24 ? mul24(a, b) : a * b; }
        // ((a1*b1 + a2*b2) + a3*b3) with every multiply and add rounded, in the machine code's order (the usual fmul / faddp chain)
        double dot3(double a1, double b1, double a2, double b2, double a3, double b3) const
        {
            return (*this)((*this)((*this)(a1 * b1) + (*this)(a2 * b2)) + (*this)(a3 * b3));
        }
    private:
        bool m_pc24;
    };

    // The MSVC 6 CRT acos (_CIacos): acos(x) = fpatan(sqrt((1 + x) * (1 - x)), x).  The sum, difference, product and square root are
    // rounded to the precision control (so the result is a 24 bit accurate angle in the retail client), fpatan itself is not.  |x| > 1 and NaN
    // give the x87 indefinite NaN (the CRT's domain error handler returns it as well).
    inline double acos(const Rounder &q, double x)
    {
        if (!(x >= -1.0 && x <= 1.0))
            return std::numeric_limits<double>::quiet_NaN();
        if (x == 1.0)
            return 0.0;
        if (x == -1.0)
            return 3.14159265358979323846;
        return std::atan2(q(std::sqrt(q(q(1.0 + x) * q(1.0 - x)))), x);
    }

    // (float)fpatan(y, x) = atan2(y, x) as the original's `fld y; fld x; fpatan; fstp dword` (ST1 = y, ST0 = x): fpatan computes with the full 64 bit
    // mantissa whatever the precision control says, only the store rounds to a float.  The C library atan2 is a different approximation, so the
    // instruction itself is executed (inline assembly on x86, an ml64 routine on x64; the C library elsewhere).  This is the one body behind SkyMath::fpatan
    // (PlanetAppearance) and CombatActionMath::fpatanToFloat (FaceTargetAction::update).
#if defined(_M_IX86)
    __declspec(noinline) inline float fpatanToFloat(float y, float x)      // not inlined: see controlWord
    {
        float result;
        __asm {
            fld dword ptr [y]
            fld dword ptr [x]
            fpatan
            fstp dword ptr [result]
        }
        return result;
    }
#elif defined(_M_X64)
    // x64: the same instructions as an ml64 routine (X87Instructions_x64.asm) under the calling thread's software word; a float
    // operand loads exactly, so the widening to double changes nothing
    inline float fpatanToFloat(float y, float x) { return swg_x87_fpatan_to_float(static_cast<double>(y), static_cast<double>(x), controlWord()); }
#else
    inline float fpatanToFloat(float y, float x) { return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x))); }
#endif
}

#endif
