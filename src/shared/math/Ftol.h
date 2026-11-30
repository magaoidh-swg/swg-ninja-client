// model of the CRT float-to-integer helper __ftol
// Ftol.h
//
#ifndef SWG_SHARED_MATH_FTOL_H
#define SWG_SHARED_MATH_FTOL_H

#include <cstdint>

namespace SharedMath
{
    inline int ftolLow32(double value)
    {
        if (!(value > -9223372036854775808.0 && value < 9223372036854775808.0))
            return 0;
        return static_cast<int>(static_cast<uint32_t>(static_cast<uint64_t>(static_cast<int64_t>(value)) & 0xffffffffull));
    }
}

#endif
