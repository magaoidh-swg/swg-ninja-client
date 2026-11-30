// CollisionNotification.cpp -- see CollisionNotification.h.
#include "CollisionNotification.h"

#include "CollisionWorld.h"
#include "Object.h"
#include "Watcher.h"

#include <vector>

namespace
{
    struct QueuedNotification   // 12 bytes in the original: +0 bool add, +4 Watcher<Object> (vptr, object)
    {
        QueuedNotification(bool addArg, Object *objectArg) : add(addArg), object(objectArg) {}
        bool add;
        Watcher<Object> object;
    };

    std::vector<QueuedNotification> &queue()   // cdfc / ce00
    {
        static std::vector<QueuedNotification> s_queue;
        return s_queue;
    }

    CollisionNotification &instance()
    {
        static CollisionNotification s_instance;
        return s_instance;
    }
}

const CollisionNotification &CollisionNotification::getInstance() { return instance(); }

CollisionNotification::CollisionNotification() : ObjectNotification() {}

CollisionNotification::~CollisionNotification() {}

int CollisionNotification::getPriority() const { return 4; }

// the deferred additions and removals are applied in the order they were queued; an object that is gone by now is skipped
void CollisionNotification::processQueuedNotifications()
{
    std::vector<QueuedNotification> &pending = queue();
    for (size_t i = 0; i < pending.size(); ++i)
    {
        Object *object = pending[i].object.getPointer();
        if (object)
        {
            if (!pending[i].add)
                CollisionWorld::removeObject(object);
            else
                CollisionWorld::addObject(object);
        }
    }
    pending.clear();
}

int CollisionNotification::getQueuedNotificationCount() { return static_cast<int>(queue().size()); }

void CollisionNotification::addToWorld(Object &object) const
{
    if (!CollisionWorld::isUpdating())
        CollisionWorld::addObject(&object);
    else
        queue().push_back(QueuedNotification(true, &object));
}

void CollisionNotification::removeFromWorld(Object &object) const
{
    if (!CollisionWorld::isUpdating())
        CollisionWorld::removeObject(&object);
    else
        queue().push_back(QueuedNotification(false, &object));
}

bool CollisionNotification::positionChanged(Object &object, bool, const Vector &) const
{
    CollisionWorld::moveObject(&object);
    return true;
}

void CollisionNotification::rotationChanged(Object &object, bool) const { CollisionWorld::moveObject(&object); }

bool CollisionNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    CollisionWorld::moveObject(&object);
    return true;
}

void CollisionNotification::cellChanged(Object &object, bool) const { CollisionWorld::cellChanged(&object); }

void CollisionNotification::extentChanged(Object &object) const { CollisionWorld::appearanceChanged(&object); }
