// SpringDynamics.h -- StateDynamics that bobs its owner along a (parent space rotated) direction with a sine wave.
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_SPRINGDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_SPRINGDYNAMICS_H

#include "StateDynamics.h"
#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SpringDynamics : public StateDynamics
{
public:
    SpringDynamics(Object *owner, const Vector &offset, const Vector &springDirection, float springMagnitude, float springsPerSecond);
    virtual ~SpringDynamics();

    void setPosition(const Vector &position);

protected:
    virtual void realAlter(float time);

private:
    SpringDynamics();
    SpringDynamics(const SpringDynamics &);
    SpringDynamics &operator=(const SpringDynamics &);

    const Object *m_parent;         // +0x14
    Vector m_offset;                // +0x18
    Vector m_springDirection;       // +0x24
    float m_springMagnitude;        // +0x30
    float m_springsPerSecond;       // +0x34
    float m_dy;                     // +0x38
    Vector m_position;              // +0x3c
};

SWG_ORIGINAL_LAYOUT(sizeof(SpringDynamics) == 0x48, "SpringDynamics is 0x48 bytes");

#endif
