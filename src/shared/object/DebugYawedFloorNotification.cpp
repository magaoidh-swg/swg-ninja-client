// DebugYawedFloorNotification.cpp -- see DebugYawedFloorNotification.h.
#include "DebugYawedFloorNotification.h"

DebugYawedFloorNotification::DebugYawedFloorNotification() : ObjectNotification() {}
DebugYawedFloorNotification::~DebugYawedFloorNotification() {}

void DebugYawedFloorNotification::addToWorld(Object &) const {}

void DebugYawedFloorNotification::rotationChanged(Object &object, bool dueToParentChange) const
{
    if (!dueToParentChange)
        addToWorld(object);   // vtable slot 1
}

bool DebugYawedFloorNotification::positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &) const
{
    rotationChanged(object, dueToParentChange);   // vtable slot 4
    return true;
}

// the static initializer constructs once
const ObjectNotification &DebugYawedFloorNotification::getInstance()
{
    static const DebugYawedFloorNotification s_instance;
    return s_instance;
}
