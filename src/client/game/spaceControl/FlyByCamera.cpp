// FlyByCamera.cpp -- see FlyByCamera.h.
#include "FlyByCamera.h"

#include "AlterResult.h"
#include "CollisionProperty.h"
#include "Random.h"
#include "X87Precision.h"

#include <cstdlib>

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }
    float F(double v) { return static_cast<float>(v); }

    const float s_targetNotMovedExpireTime = 6.0f;    // 0x40c00000
    const float s_cameraTooFarExpireTime = 10.0f;     // 0x41200000
    const float cs_oneOver2To31 = 4.656613e-10f;      // the random() to [0, 1) conversion constant of the compiled code

    float randomReal() { return F(r(static_cast<double>(Random::random()) * cs_oneOver2To31)); }

    float coin() { return (std::rand() & 0x80000001) == 0 ? -1.0f : 1.0f; }   // `rand() % 2 ? 1 : -1` as the compiled bit trick has it
}

FlyByCamera::FlyByCamera()
    : GameCamera(),
      m_lookAtObject(),
      m_lookAtObjectNotMovedTimer(s_targetNotMovedExpireTime),
      m_cameraTooFarTimer(s_cameraTooFarExpireTime),
      m_goalCameraPosition_w(Vector::zero),
      m_previousTargetPosition_w(Vector::zero),
      m_repositionCameraDistance(0.0f),
      m_lookAtObjectMoving(true)
{
}

FlyByCamera::~FlyByCamera()
{
}

void FlyByCamera::setActive(bool active)
{
    GameCamera::setActive(active);
}

void FlyByCamera::setTarget(Object *object)
{
    m_lookAtObject = object;
    m_lookAtObjectNotMovedTimer.reset();
    m_cameraTooFarTimer.reset();
    m_lookAtObjectMoving = false;
    calculateCameraPosition();
    setPosition_w(m_goalCameraPosition_w);
}

void FlyByCamera::calculateCameraPosition()
{
    const Object *const lookAtObject = m_lookAtObject.getPointer();
    if (!lookAtObject)
        return;

    const CollisionProperty *const collisionProperty = lookAtObject->getCollisionProperty();   // +0x8c
    const float collisionRadius = collisionProperty ? collisionProperty->getBoundingSphere_l().getRadius() : 5.0f;

    if (m_lookAtObjectMoving)
    {
        // a new position in the direction the target is heading
        m_repositionCameraDistance = F(r(r(static_cast<double>(collisionRadius) * 16.0) + r(r(r(static_cast<double>(collisionRadius) * 8.0) * randomReal()) )));
        const float targetDiameter = F(r(static_cast<double>(collisionRadius) + collisionRadius));
        const float xSign = coin();
        const float x = F(r(r(r(static_cast<double>(randomReal()) + 1.0) * targetDiameter) * xSign));
        const float ySign = coin();
        const float y = F(r(r(r(static_cast<double>(randomReal()) + 1.0) * targetDiameter) * ySign));
        const float z = F(r(static_cast<double>(m_repositionCameraDistance) * 0.9f));
        m_goalCameraPosition_w = lookAtObject->getTransform_o2w().rotateTranslate_l2p(Vector(x, y, z));
    }
    else
    {
        // a new position behind and above the target
        const float targetDiameter = F(r(static_cast<double>(collisionRadius) + collisionRadius));
        const float y = F(r(static_cast<double>(targetDiameter) + targetDiameter));
        const float z = -F(r(static_cast<double>(targetDiameter) * 4.0));
        const float (*const m)[4] = lookAtObject->getTransform_o2w().getMatrix();
        m_goalCameraPosition_w.x = F(r(r(r(r(static_cast<double>(m[0][0]) * 0.0) + r(static_cast<double>(y) * m[0][1])) + r(static_cast<double>(z) * m[0][2])) + m[0][3]));
        m_goalCameraPosition_w.y = F(r(r(r(r(static_cast<double>(m[1][0]) * 0.0) + r(static_cast<double>(y) * m[1][1])) + r(static_cast<double>(z) * m[1][2])) + m[1][3]));
        m_goalCameraPosition_w.z = F(r(r(r(r(static_cast<double>(m[2][0]) * 0.0) + r(static_cast<double>(y) * m[2][1])) + r(static_cast<double>(z) * m[2][2])) + m[2][3]));
    }
}

float FlyByCamera::alter(float elapsedTime)
{
    if (!isActive() || !m_lookAtObject.getPointer())
        return 0.0f;

    const Vector targetPosition_w = m_lookAtObject.getPointer()->getTransform_o2w().getPosition_p();
    const Vector cameraPosition_w = getTransform_o2w().getPosition_p();

    const double dx0 = r(static_cast<double>(targetPosition_w.x) - m_previousTargetPosition_w.x);
    const double dy0 = r(static_cast<double>(targetPosition_w.y) - m_previousTargetPosition_w.y);
    const double dz0 = r(static_cast<double>(targetPosition_w.z) - m_previousTargetPosition_w.z);
    const double movedSquared = r(r(r(dx0 * dx0) + r(dy0 * dy0)) + r(dz0 * dz0));
    if (movedSquared < 1.0)
    {
        // the target is not moving much: swoop the camera towards the goal
        if (m_lookAtObjectMoving || m_lookAtObjectNotMovedTimer.updateNoReset(elapsedTime))
        {
            m_lookAtObjectNotMovedTimer.setElapsedTime(0.0f);
            m_lookAtObjectMoving = false;
            calculateCameraPosition();
        }
        const Vector current = getTransform_o2w().getPosition_p();
        const Vector delta(F(r(static_cast<double>(m_goalCameraPosition_w.x) - current.x)), F(r(static_cast<double>(m_goalCameraPosition_w.y) - current.y)),
                           F(r(static_cast<double>(m_goalCameraPosition_w.z) - current.z)));
        const Vector scaled(F(r(static_cast<double>(delta.x) * elapsedTime)), F(r(static_cast<double>(delta.y) * elapsedTime)), F(r(static_cast<double>(delta.z) * elapsedTime)));
        const Vector newPosition(F(r(static_cast<double>(scaled.x) + current.x)), F(r(static_cast<double>(scaled.y) + current.y)), F(r(static_cast<double>(scaled.z) + current.z)));
        setPosition_w(newPosition);
    }
    else
    {
        // the target is moving
        m_lookAtObjectMoving = true;
        m_lookAtObjectNotMovedTimer.setElapsedTime(0.0f);
        if (m_cameraTooFarTimer.updateNoReset(elapsedTime))
        {
            const double dx = r(static_cast<double>(targetPosition_w.x) - cameraPosition_w.x);
            const double dy = r(static_cast<double>(targetPosition_w.y) - cameraPosition_w.y);
            const double dz = r(static_cast<double>(targetPosition_w.z) - cameraPosition_w.z);
            const double distanceSquared = r(r(r(dx * dx) + r(dy * dy)) + r(dz * dz));
            if (distanceSquared > r(static_cast<double>(m_repositionCameraDistance) * m_repositionCameraDistance))
            {
                m_cameraTooFarTimer.setElapsedTime(0.0f);
                calculateCameraPosition();
                setPosition_w(m_goalCameraPosition_w);
            }
        }
    }

    m_previousTargetPosition_w = targetPosition_w;

    // point the camera at the target
    {
        const Vector currentPosition = getTransform_o2w().getPosition_p();
        Vector k(F(r(static_cast<double>(targetPosition_w.x) - currentPosition.x)), F(r(static_cast<double>(targetPosition_w.y) - currentPosition.y)),
                 F(r(static_cast<double>(targetPosition_w.z) - currentPosition.z)));
        k.normalize();
        Vector i(F(r(r(static_cast<double>(k.z) * Vector::unitY.y) - r(static_cast<double>(k.y) * Vector::unitY.z))), F(r(r(static_cast<double>(k.x) * Vector::unitY.z) - r(static_cast<double>(k.z) * Vector::unitY.x))),
                 F(r(r(static_cast<double>(k.y) * Vector::unitY.x) - r(static_cast<double>(k.x) * Vector::unitY.y))));
        i.normalize();
        Vector j = k.cross(i);
        j.normalize();
        setTransformIJK_o2p(i, j, k);   // on the transform and rotationChanged (vtable +0x54)
    }

    float alterResult = GameCamera::alter(elapsedTime);
    AlterResult::incorporateAlterResult(alterResult, 0.0f);
    return alterResult;
}
