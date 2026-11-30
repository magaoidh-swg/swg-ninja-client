// TrackingDynamics.h -- SimpleDynamics that flies its owner toward a watched target object and spins it at a constant rate.
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_TRACKINGDYNAMICS_H
#define SWG_SHARED_OBJECTDYNAMICS_TRACKINGDYNAMICS_H

#include "SimpleDynamics.h"
#include "Watcher.h"
#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;

class TrackingDynamics : public SimpleDynamics
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    TrackingDynamics(Object *owner, const Object *targetObject, float speed, const Vector &rotationRadiansPerSecond);
    virtual ~TrackingDynamics();

    virtual float alter(float elapsedTime);

    void setTarget(const Object *targetObject);
    float getDistanceToTargetSquared() const;
    const Object *getTarget() const { return m_targetWatcher.getPointer(); }

private:
    TrackingDynamics();
    TrackingDynamics(const TrackingDynamics &);
    TrackingDynamics &operator=(const TrackingDynamics &);

    ConstWatcher<Object> m_targetWatcher;   // +0x18
    float m_speed;                          // +0x20
    Vector m_radiansPerSecond;              // +0x24
};

SWG_ORIGINAL_LAYOUT(sizeof(TrackingDynamics) == 0x30, "TrackingDynamics is 0x30 bytes (MemoryBlockManager element size)");

#endif
