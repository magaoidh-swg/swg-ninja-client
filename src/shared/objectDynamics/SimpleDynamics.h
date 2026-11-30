// SimpleDynamics.h -- Dynamics that moves its owner with a constant velocity expressed in world, parent or object space.
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_SIMPLEDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_SIMPLEDYNAMICS_H

#include "Dynamics.h"
#include "Vector.h"

class SimpleDynamics : public Dynamics
{
public:
    enum MovementSpace { WorldSpace, ParentSpace, ObjectSpace };

    explicit SimpleDynamics(Object *owner);
    virtual ~SimpleDynamics();

    virtual float alter(float time);

    const Vector &getCurrentVelocity_w() const;
    void setCurrentVelocity_w(const Vector &v);
    const Vector &getCurrentVelocity_p() const;
    void setCurrentVelocity_p(const Vector &v);
    const Vector &getCurrentVelocity_o() const;
    void setCurrentVelocity_o(const Vector &v);

private:
    SimpleDynamics();
    SimpleDynamics(const SimpleDynamics &);
    SimpleDynamics &operator=(const SimpleDynamics &);

    Vector m_currentVelocity;        // +8
    MovementSpace m_movementSpace;   // +0x14
};

#if defined(_M_IX86)
static_assert(sizeof(SimpleDynamics) == 0x18, "SimpleDynamics is 0x18 bytes");
#endif

#endif
