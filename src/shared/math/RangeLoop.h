// RangeLoop.h -- arithmetic on a circular (wrapping, period 1.0) parameter space.
#ifndef SWG_SHARED_MATH_RANGELOOP_H
#define SWG_SHARED_MATH_RANGELOOP_H

namespace RangeLoop
{
    float fractionalPart(float x);
    float distanceForward(float from, float to);
    float distanceBackward(float from, float to);
    bool isBetween(float start, float end, float value);
}

#endif
