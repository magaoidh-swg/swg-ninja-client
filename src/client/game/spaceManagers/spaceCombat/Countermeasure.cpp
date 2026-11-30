// Countermeasure.cpp -- see Countermeasure.h.
#include "Countermeasure.h"

#include "AlterResult.h"
#include "AppearanceTemplate.h"
#include "ClientWorld.h"
#include "MissileManager.h"
#include "Random.h"
#include "RenderWorld.h"
#include "X87Precision.h"

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    const float cs_lifetime = 10.0f;
    const double cs_oneOverRandMax = 1.0 / 2147483648.0;

    // ((max - min) * rand) * 2^-31 + min: the difference stays on the FPU stack, the fild of the 31 bit draw is exact, the result is stored as a float
    float scatterAngle(const X87::Rounder &r, float minimum, float maximum)
    {
        const int draw = Random::random();             // on the global generator
        const double range = r(D(maximum) - minimum);
        return F(r(r(r.mul(static_cast<double>(draw), range) * cs_oneOverRandMax) + minimum));
    }
}

Countermeasure::Countermeasure(const Vector &position_w, const Vector &direction_w, const AppearanceTemplate *appearanceTemplate, float speed, float maxScatterAngle)
    : Object(),
      m_lifetime(cs_lifetime),
      m_elapsedTime(0.0f),
      m_speed(speed),
      m_unusedAc(0)
{
    setPosition_w(position_w);                         // inline: the parent's when attached, then and positionChanged (vtable +0x50)
    lookAt_o(direction_w);

    const X87::Rounder r;
    const float minimum = -maxScatterAngle;            // fchs; fst; fstp: both copies of the minimum are the stored float
    const float yaw = scatterAngle(r, minimum, maxScatterAngle);
    yaw_o(yaw);                                        // when not 0, the rotation counter, rotationChanged (vtable +0x54)
    const float pitch = scatterAngle(r, minimum, maxScatterAngle);
    pitch_o(pitch);

    if (appearanceTemplate)
        setAppearance(appearanceTemplate->createAppearance());
    RenderWorld::addObjectNotifications(*this);
    addNotification(ClientWorld::getIntangibleNotification());
}

Countermeasure::~Countermeasure()
{
    MissileManager::removeCountermeasure(this);
}

float Countermeasure::alter(float elapsedTime)
{
    const X87::Rounder r;
    // straight on along K: unitZ * (elapsed * speed) on the FPU stack, rotated into the parent space row by row ((z * m_i2 + y * m_i1) + x * m_i0)
    const double distance = r(D(elapsedTime) * m_speed);
    const double vx = r(D(Vector::unitZ.x) * distance);
    const double vy = r(D(Vector::unitZ.y) * distance);
    const double vz = r(D(Vector::unitZ.z) * distance);
    const Transform &t = getTransform_o2p();
    const float(*m)[4] = t.matrix;
    const Vector move(F(r(r(r(vz * m[0][2]) + r(vy * m[0][1])) + r(vx * m[0][0]))),
                      F(r(r(r(vz * m[1][2]) + r(vy * m[1][1])) + r(vx * m[1][0]))),
                      F(r(r(r(vz * m[2][2]) + r(vy * m[2][1])) + r(vx * m[2][0]))));
    move_p(move);

    // fadd; fst [elapsedTime]; fcomp [lifetime]; test ah, 1; jne: the register sum is compared, an unordered sum keeps the countermeasure alive
    const double elapsed = r(D(elapsedTime) + m_elapsedTime);
    m_elapsedTime = F(elapsed);
    if (elapsed >= D(m_lifetime))
    {
        m_elapsedTime = 0.0f;
        kill();                                        // vtable +0x18
    }

    float result = 0.0f;                               // alter again next frame
    AlterResult::incorporateAlterResult(result, Object::alter(elapsedTime));
    return result;
}
