// RotationDynamics.h -- StateDynamics that rotates its owner at a constant rate (yaw, pitch, roll radians per second).
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_ROTATIONDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_ROTATIONDYNAMICS_H

#include "StateDynamics.h"
#include "Vector.h"

class RotationDynamics : public StateDynamics
{
public:
    RotationDynamics(Object *owner, const Vector &rotationsPerSecond);
    virtual ~RotationDynamics();

    void setRotateAroundAppearanceCenter(bool rotateAroundAppearanceCenter);

protected:
    virtual void realAlter(float elapsedTime);

private:
    RotationDynamics();
    RotationDynamics(const RotationDynamics &);
    RotationDynamics &operator=(const RotationDynamics &);

    Vector m_rotationsPerSecond;               // +0x14
    bool m_rotateAroundAppearanceCenter;       // +0x20
};

#if defined(_M_IX86)
static_assert(sizeof(RotationDynamics) == 0x24, "RotationDynamics is 0x24 bytes");
#endif

#endif
