// CombatActionMath.h -- the x87 pieces of the combat playback actions that the precision control does not cover.
//
#ifndef SWG_CLIENT_GAME_COMBAT_COMBATACTIONMATH_H
#define SWG_CLIENT_GAME_COMBAT_COMBATACTIONMATH_H

#include "X87Precision.h"

namespace CombatActionMath
{
    // (float)fpatan(y, x) = atan2(y, x): ST1 = y, ST0 = x.  Forwards to X87::fpatanToFloat (src/shared/foundation/X87Precision.h).
    inline float fpatanToFloat(float y, float x) { return X87::fpatanToFloat(y, x); }
}

#endif
