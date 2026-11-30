// X87Math.h -- helpers that model the x87 expression evaluation of the original client inside the object dynamics code.
//
// The original (MSVC 6, /Op-less release build) keeps intermediate results of a float expression in x87 registers and only the
// stores to float locals / members round to single precision.  The retail client runs with the precision control at 24 bits
// (FloatingPointUnit::install, see src/shared/math/X87Precision.h); like the other libraries this one models the project-wide
// 53-bit test convention (the differential test runs the original at PC_53), so every intermediate is a double; fsin/fcos are the hardware
// instructions (their results differ from the C runtime in the last bits).  Reconstruction rule used by this library: d() widens a float
// load, f() is a "fstp dword" store.
#ifndef SWG_SHARED_OBJECTDYNAMICS_X87MATH_H
#define SWG_SHARED_OBJECTDYNAMICS_X87MATH_H

#include <cmath>

#if defined(_M_X64) && defined(_MSC_VER)
#include "X87Instructions.h"   // x64 only: fsin as an ml64 routine of sharedFoundation
#endif

namespace X87Math
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // `fsin` (st0 = sin(st0)); only valid for |v| < 2^63 like the instruction
    inline double sin(double v)
    {
#if defined(_M_X64) && defined(_MSC_VER)
        // x64 only: the same instruction (X87Instructions_x64.asm) under the calling thread's software x87 control word
        return X87::Instr::fsin(v);
#else
        return std::sin(v);
#endif
    }
}

#endif
