// RangeLoop.cpp -- see RangeLoop.h.
#include "RangeLoop.h"

#include <cmath>

namespace
{
    // in extended precision
    inline double fraction(float x) { return static_cast<double>(x) - std::floor(static_cast<double>(x)); }
}

float RangeLoop::fractionalPart(float x)
{
    return static_cast<float>(fraction(x));
}

// fa (stored as a float) = frac(from); fb = frac(to) (extended).  fb > fa ? fb - fa : (1 - fa) + fb
float RangeLoop::distanceForward(float from, float to)
{
    const float fa = static_cast<float>(fraction(from));
    const double fb = fraction(to);
    if (fb > fa)
        return static_cast<float>(fb - fa);
    return static_cast<float>((1.0 - fa) + fb);
}

// fb > fa ? (fa + 1) - fb : fa - fb
float RangeLoop::distanceBackward(float from, float to)
{
    const float fa = static_cast<float>(fraction(from));
    const double fb = fraction(to);
    if (fb > fa)
        return static_cast<float>((static_cast<double>(fa) + 1.0) - fb);
    return static_cast<float>(fa - fb);
}

// fa = frac(start) and fb = frac(end) are stored as floats, fc = frac(value) stays extended.
//   fb > fa (normal arc)   : fc >= fa && fc <= fb
//   otherwise (wrapped arc): fc >= fa || fc <= fb
bool RangeLoop::isBetween(float start, float end, float value)
{
    const float fa = static_cast<float>(fraction(start));
    const float fb = static_cast<float>(fraction(end));
    const double fc = fraction(value);
    if (fb > fa)
    {
        if (!(fc >= fa))
            return false;
        return fc <= fb;
    }
    if (fc >= fa)
        return true;
    return fc <= fb;
}
