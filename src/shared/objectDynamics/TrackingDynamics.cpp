// TrackingDynamics.cpp -- see TrackingDynamics.h.  alter / getDistanceToTargetSquared follow the assembly.
#include "TrackingDynamics.h"
#include "DynamicsCommon.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"

using namespace ObjectDynamics;
using X87Math::d;
using X87Math::f;

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
}

void TrackingDynamics::install()
{
    s_memoryBlockManager = new MemoryBlockManager("TrackingDynamics memoryBlockManager", true, memoryBlockElementSize<TrackingDynamics>(0x30), 0, 0, 0);
    ExitChain::add(&TrackingDynamics::remove, "TrackingDynamics::remove", 0, false);
}

void TrackingDynamics::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool TrackingDynamics::isInstalled() { return s_memoryBlockManager != nullptr; }

void *TrackingDynamics::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("TrackingDynamics::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void *TrackingDynamics::operator new(size_t, void *place) { return place; }

void TrackingDynamics::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (!s_memoryBlockManager)
        Fatal("TrackingDynamics::operator delete: not installed");
    else
        s_memoryBlockManager->free(pointer);
}

void TrackingDynamics::operator delete(void *, void *) {}

TrackingDynamics::TrackingDynamics(Object *owner, const Object *targetObject, float speed, const Vector &rotationRadiansPerSecond)
: SimpleDynamics(owner), m_targetWatcher(targetObject), m_speed(speed), m_radiansPerSecond(rotationRadiansPerSecond)
{
}

TrackingDynamics::~TrackingDynamics()   // watcher unregisters from the target's WatchedByList, then SimpleDynamics
{
}

void TrackingDynamics::setTarget(const Object *targetObject)
{
    m_targetWatcher = targetObject;
}

// dx is rounded to float (fstp dword), dy / dz stay in extended precision; ((dz*dz + dy*dy) + dx*dx)
float TrackingDynamics::getDistanceToTargetSquared() const
{
    const Object *const owner = m_owner;
    const Object *const target = m_targetWatcher.getPointer();
    if (!owner || !target)
        return 0.0f;
    const Transform &ownerTransform = owner->getTransform_o2w();
    const float ox = ownerTransform.matrix[0][3], oy = ownerTransform.matrix[1][3], oz = ownerTransform.matrix[2][3];
    const Transform &targetTransform = target->getTransform_o2w();
    const float tx = targetTransform.matrix[0][3], ty = targetTransform.matrix[1][3], tz = targetTransform.matrix[2][3];
    const float dx = f(d(ox) - d(tx));
    const double dy = d(oy) - d(ty);
    const double dz = d(oz) - d(tz);
    return f((dz * dz + dy * dy) + d(dx) * d(dx));
}

float TrackingDynamics::alter(float elapsedTime)
{
    Object *const owner = m_owner;
    if (owner)
    {
        const Object *const target = m_targetWatcher.getPointer();
        if (target)
        {
            const Transform &ownerTransform = owner->getTransform_o2w();
            const Vector ownerPosition(ownerTransform.matrix[0][3], ownerTransform.matrix[1][3], ownerTransform.matrix[2][3]);
            const Transform &targetTransform = target->getTransform_o2w();
            Vector direction(f(d(targetTransform.matrix[0][3]) - d(ownerPosition.x)), f(d(targetTransform.matrix[1][3]) - d(ownerPosition.y)),
                             f(d(targetTransform.matrix[2][3]) - d(ownerPosition.z)));
            direction.normalize();
            setCurrentVelocity_w(Vector(f(d(direction.x) * d(m_speed)), f(d(direction.y) * d(m_speed)), f(d(direction.z) * d(m_speed))));
        }
        owner->yaw_o(f(d(elapsedTime) * d(m_radiansPerSecond.y)));
        owner->pitch_o(f(d(elapsedTime) * d(m_radiansPerSecond.x)));
        owner->roll_o(f(d(elapsedTime) * d(m_radiansPerSecond.z)));
    }
    return SimpleDynamics::alter(elapsedTime);
}
