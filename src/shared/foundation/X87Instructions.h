// X87Instructions.h -- the x87 instruction idioms of the original as callable routines on x86 AND x64.
//
//
// Why instructions and not the C library: fsin / fcos / fptan / fpatan / fyl2x / f2xm1 return a 64 bit mantissa that differs from the C library's 53 bit
// results in the last bits, and the following arithmetic of the sequence (fadd / fmul / fdiv / fsqrt) rounds to the precision control of the x87 control
// word (24 bit in the retail client, 53 in the unit tests).  Only the instructions themselves under the same control word give the original's bits.
//
// x86: the inline assembly below (the x86 product code keeps its own inline blocks; these give tests and new code the same routine on both architectures).
// x64: MSVC has no inline assembly there, so the same instructions are ml64 routines (X87Instructions_x64.asm, assembled into swg_shared_foundation_core
// on x64 only).  The x87 unit works in 64-bit mode; what x64 lacks is a control word that the compiled code keeps (hence the SOFTWARE word,
// X87::controlWord).  Every routine receives the calling thread's software word, loads it with fldcw, runs the instructions (the stores included, so
// their rounding control is the word's), and loads the caller's x87 word back before it returns (the x64 calling convention keeps the x87 control word
// across calls).  The x87 register stack is empty on return, as the convention requires.  Results are bit identical to the x86 routines under the same
// word: tests/golden/w64b_02a runs the same checks on x86 and on x64, at several control words.
#ifndef SWG_SHARED_FOUNDATION_X87INSTRUCTIONS_H
#define SWG_SHARED_FOUNDATION_X87INSTRUCTIONS_H

#include "X87Precision.h"

#if !defined(_MSC_VER) || !(defined(_M_IX86) || defined(_M_X64))
#error "X87Instructions.h: the x87 routines exist for MSVC x86 (inline assembly) and x64 (ml64) only"
#endif

// X87Instructions_x64.asm: the last argument is the x87 control word to compute under (X87::controlWord() of the caller)
extern "C"
{
    double swg_x87_fsin(double a, unsigned controlWord);
    float swg_x87_fsin_to_float(double a, unsigned controlWord);
    double swg_x87_fcos(double a, unsigned controlWord);
    float swg_x87_fcos_to_float(double a, unsigned controlWord);
    double swg_x87_fptan(double a, unsigned controlWord);
    double swg_x87_fpatan(double y, double x, unsigned controlWord);
    float swg_x87_fpatan_to_float(double y, double x, unsigned controlWord);
    double swg_x87_ln(double v, unsigned controlWord);
    double swg_x87_pow_positive(double base, double exponent, unsigned controlWord);
    float swg_x87_acos_to_float(double x, unsigned controlWord);
}

namespace X87
{
    namespace Instr
    {
        inline double fsin(double a) { return swg_x87_fsin(a, controlWord()); }
        inline float fsinToFloat(double a) { return swg_x87_fsin_to_float(a, controlWord()); }
        inline double fcos(double a) { return swg_x87_fcos(a, controlWord()); }
        inline float fcosToFloat(double a) { return swg_x87_fcos_to_float(a, controlWord()); }
        inline double fptan(double a) { return swg_x87_fptan(a, controlWord()); }
        inline double fpatan(double y, double x) { return swg_x87_fpatan(y, x, controlWord()); }
        inline float fpatanToFloat(double y, double x) { return swg_x87_fpatan_to_float(y, x, controlWord()); }
        inline double ln(double v) { return swg_x87_ln(v, controlWord()); }
        inline double powPositive(double base, double exponent) { return swg_x87_pow_positive(base, exponent, controlWord()); }
        inline float acosToFloat(double x) { return swg_x87_acos_to_float(x, controlWord()); }
    }
}

#endif
