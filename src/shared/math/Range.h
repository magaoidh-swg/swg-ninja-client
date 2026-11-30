// Range.h -- 1D interval {min,max}.
#ifndef SWG_SHARED_MATH_RANGE_H
#define SWG_SHARED_MATH_RANGE_H

#include "MathCommon.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Range
{
public:
    Range() : m_min(SharedMath::REAL_MAX), m_max(-SharedMath::REAL_MAX) {}
    Range(float newMin, float newMax) : m_min(newMin), m_max(newMax) {}

    const float &getMin() const { return m_min; }
    const float &getMax() const { return m_max; }
    void setMin(float v) { m_min = v; }
    void setMax(float v) { m_max = v; }
    void set(float newMin, float newMax) { m_min = newMin; m_max = newMax; }
    bool isEmpty() const { return m_min > m_max; }
    bool contains(float v) const { return m_min <= v && v <= m_max; }
    bool operator==(const Range &r) const { return m_min == r.m_min && m_max == r.m_max; }
    bool operator!=(const Range &r) const { return !(*this == r); }

private:
    float m_min, m_max;
};

SWG_PORTABLE_LAYOUT(sizeof(Range) == 8, "Range is {min,max}");

#endif
