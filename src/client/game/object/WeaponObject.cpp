// WeaponObject.cpp -- see WeaponObject.h.
#include "WeaponObject.h"
#include "Ftol.h"

#include "ClientObjectTemplateTables.h"

#include <cmath>

WeaponObject::WeaponObject(const SharedObjectTemplate *newTemplate)
    : TangibleObject(newTemplate), m_rangeFirst(0.0f), m_rangeSecond(0.0f), m_valueAtZero(0), m_valueAtFirst(0), m_valueAtSecond(0)
{
}

WeaponObject::~WeaponObject() {}

void WeaponObject::endBaselines()
{
    TangibleObject::endBaselines();
    ClientObjectTemplateTables::applyComponents(*this, getVisibleComponents());
}

void WeaponObject::setRangeTable(float rangeFirst, float rangeSecond, int valueAtZero, int valueAtFirst, int valueAtSecond)
{
    m_rangeFirst = rangeFirst;
    m_rangeSecond = rangeSecond;
    m_valueAtZero = valueAtZero;
    m_valueAtFirst = valueAtFirst;
    m_valueAtSecond = valueAtSecond;
}

// The compiled comparisons (fcomp + test ah,0x41 / jp / jne) are "<=" / ">" tests that are false for NaN, see WeaponObject.h.
// __ftol is `fistp qword` with truncation; callers read EAX, the LOW 32 BITS of the 64 bit result (NaN / |x| >= 2^63 give 0): src/shared/math/Ftol.h
using SharedMath::ftolLow32;
bool WeaponObject::getRangeValue(float range, int &value) const
{
    if (range >= 0.0f && range <= m_rangeFirst)   // range >= 0 (C0 clear) and (range < first or range == first)
    {
        value = m_valueAtZero;
        if (m_rangeFirst == 0.0f)
            return true;
        const double scaled = static_cast<double>(m_valueAtFirst - m_valueAtZero) / static_cast<double>(m_rangeFirst) * static_cast<double>(range);
        value += ftolLow32(scaled);   // __ftol
        return true;
    }

    if (!(range > m_rangeFirst))   // range <= first (or NaN) returns false
        return false;
    if (!(range <= m_rangeSecond)) // range > second (or NaN) returns false
        return false;

    if (m_rangeFirst == m_rangeSecond)
    {
        value = m_valueAtSecond;
        return true;
    }
    value = m_valueAtFirst;
    const double scaled = static_cast<double>(m_valueAtSecond - m_valueAtFirst) / (static_cast<double>(m_rangeSecond) - static_cast<double>(m_rangeFirst)) *
                          (static_cast<double>(range) - static_cast<double>(m_rangeFirst));
    value += ftolLow32(scaled);
    return true;
}
