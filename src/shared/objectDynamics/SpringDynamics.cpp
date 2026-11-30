// SpringDynamics.cpp -- see SpringDynamics.h.  realAlter read from the assembly (the lanes are NOT symmetric: x and y use the extended
// product (dir * sin) * magnitude, z uses the float-rounded dir.z * sin and is added to the already rounded (position.z + offset.z)).
#include "SpringDynamics.h"
#include "DynamicsCommon.h"
#include "MathCommon.h"
#include "Object.h"
#include "Random.h"

using namespace ObjectDynamics;
using X87Math::d;
using X87Math::f;

SpringDynamics::SpringDynamics(Object *owner, const Vector &offset, const Vector &springDirection, float springMagnitude, float springsPerSecond)
: StateDynamics(owner), m_parent(nullptr), m_offset(offset), m_springDirection(springDirection), m_springMagnitude(springMagnitude),
  m_springsPerSecond(springsPerSecond), m_dy(Random::randomReal(0.0f, SharedMath::PI_TIMES_2)), m_position(0.0f, 0.0f, 0.0f)
{
}

SpringDynamics::~SpringDynamics()
{
    m_parent = nullptr;
}

void SpringDynamics::setPosition(const Vector &position)
{
    m_position = position;
}

void SpringDynamics::realAlter(float time)
{
    StateDynamics::realAlter(time);
    Object *const owner = m_owner;
    if (!owner || !(m_springsPerSecond > 0.0f))
        return;

    const double sum = d(time) + d(m_dy);
    m_dy = f(sum);
    const float s = f(X87Math::sin(sum * d(m_springsPerSecond) * 8.0));

    // owner->rotate_o2p(springDirection) with the lane orders of the inlined copy: (m*1*sy + m*2*sz) + m*0*sx
    const Transform &t = owner->getTransform_o2p();
    const float dirX = f((d(t.matrix[0][1]) * d(m_springDirection.y) + d(t.matrix[0][2]) * d(m_springDirection.z)) + d(t.matrix[0][0]) * d(m_springDirection.x));
    const float dirY = f((d(t.matrix[1][1]) * d(m_springDirection.y) + d(t.matrix[1][2]) * d(m_springDirection.z)) + d(t.matrix[1][0]) * d(m_springDirection.x));
    const float dirZ = f((d(t.matrix[2][1]) * d(m_springDirection.y) + d(t.matrix[2][2]) * d(m_springDirection.z)) + d(t.matrix[2][0]) * d(m_springDirection.x));

    const double a = d(dirX) * d(s);
    const double b = d(dirY) * d(s);
    const float cStored = f(d(dirZ) * d(s));
    const double magnitude = d(m_springMagnitude);
    const float outX = f(a * magnitude);
    const float outY = f(b * magnitude);
    const double zProduct = d(cStored) * magnitude;

    const double px = d(m_position.x) + d(m_offset.x);
    const float qy = f(d(m_position.y) + d(m_offset.y));
    const float qz = f(d(m_position.z) + d(m_offset.z));
    const float newX = f(px + d(outX));
    const float newY = f(d(qy) + d(outY));
    const float newZ = f(d(qz) + zProduct);

    // Object::setPosition_p inline: old position kept for the notification (vtable +0x50 positionChanged(false, &old))
    owner->setPosition_p(Vector(newX, newY, newZ));
}
