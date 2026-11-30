// SwgTestPrecision.h -- the x87 precision control for tests that call _controlfp_s(&, _PC_24 / _PC_53, _MCW_PC).
//
// On x86 swgTestControlfp is _controlfp_s itself.  The x64 C runtime refuses _MCW_PC, and the x64 build
// keeps the x87 control word as a SOFTWARE word (src/shared/foundation/X87Precision.h), so there the same call changes that word with the C
// runtime's x86 rules (X87::crtControlLoad) and reports the new word in the C runtime's encoding.
#ifndef SWG_TESTS_COMMON_SWGTESTPRECISION_H
#define SWG_TESTS_COMMON_SWGTESTPRECISION_H

#include <float.h>

#if defined(_M_X64)
#include "X87Precision.h"

inline errno_t swgTestControlfp(unsigned int *old, unsigned int value, unsigned int mask)
{
    const unsigned short current = X87::hardwareControlWord();
    const unsigned short next = X87::crtControlLoad(current, value, mask);
    if (next != current)
        X87::setControlWord(next);
    if (old)
        *old = X87::crtFromControlWord(X87::hardwareControlWord());
    return 0;
}
#else
inline errno_t swgTestControlfp(unsigned int *old, unsigned int value, unsigned int mask) { return _controlfp_s(old, value, mask); }
#endif

#endif
