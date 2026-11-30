// WeaponObject.h -- a tangible object that can be wielded.  This build's WeaponObject adds no AutoDelta variables (WEAO 3 / 6 are the TANO packages).
//
#ifndef SWG_CLIENT_GAME_OBJECT_WEAPONOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_WEAPONOBJECT_H

#include "TangibleObject.h"

class WeaponObject : public TangibleObject
{
public:
    explicit WeaponObject(const SharedObjectTemplate *newTemplate);
    virtual ~WeaponObject();

    virtual void endBaselines();

    // the piecewise linear value of the weapon at `range`
    //   0 <= range <= first : valueAtZero (first == 0) or valueAtZero + trunc((valueAtFirst - valueAtZero) / first * range)
    //   first < range <= second : valueAtFirst (first == second) or valueAtFirst + trunc((valueAtSecond - valueAtFirst) / (second - first) * (range - first))
    //   otherwise false (and `value` is not touched).  The arithmetic is x87 (float10); this build models it in double like the rest of the project.
    bool getRangeValue(float range, int &value) const;

    // the five values of the WeaponRanges message (case 0x140 writes +0x3c8 .. +0x3d8 in this order)
    void setRangeTable(float rangeFirst, float rangeSecond, int valueAtZero, int valueAtFirst, int valueAtSecond);

private:
    WeaponObject(const WeaponObject &);
    WeaponObject &operator=(const WeaponObject &);

    float m_rangeFirst;     // +0x3c8
    float m_rangeSecond;    // +0x3cc
    int m_valueAtZero;      // +0x3d0
    int m_valueAtFirst;     // +0x3d4
    int m_valueAtSecond;    // +0x3d8
};

#endif
