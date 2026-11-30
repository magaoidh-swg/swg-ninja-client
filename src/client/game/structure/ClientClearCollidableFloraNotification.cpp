// ClientClearCollidableFloraNotification.cpp -- see ClientClearCollidableFloraNotification.h.
#include "ClientClearCollidableFloraNotification.h"

#include "Object.h"
#include "ObjectTemplate.h"
#include "SharedObjectTemplate.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "Vector.h"

ClientClearCollidableFloraNotification &ClientClearCollidableFloraNotification::getInstance()
{
    static ClientClearCollidableFloraNotification s_instance;
    return s_instance;
}

ClientClearCollidableFloraNotification::ClientClearCollidableFloraNotification() : ObjectNotification() {}

ClientClearCollidableFloraNotification::~ClientClearCollidableFloraNotification() {}

void ClientClearCollidableFloraNotification::addToWorld(Object &object) const
{
    const ObjectTemplate *const objectTemplate = object.getObjectTemplate();
    const SharedObjectTemplate *const sharedObjectTemplate = objectTemplate ? objectTemplate->asSharedObjectTemplate() : nullptr;   // dynamic_cast, typeinfo
    if (!sharedObjectTemplate)
        return;
    const float radius = sharedObjectTemplate->getClearFloraRadius();
    if (radius > 0.0f)
    {
        if (TerrainObject *const terrain = TerrainObject::getInstance())
        {
            const Transform &o2w = object.getTransform_o2w();
            const Vector position_w(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);   // +0xc, +0x1c, +0x2c
            terrain->addClearCollidableFloraObject(&object, position_w, radius);
        }
    }
}

void ClientClearCollidableFloraNotification::removeFromWorld(Object &object) const
{
    if (TerrainObject *const terrain = TerrainObject::getInstance())
        terrain->removeClearCollidableFloraObject(&object);
}

// the clearing follows the object: removeFromWorld (vtable +8) and addToWorld (vtable +4) with the same object, then true (`mov al, 1`, ret 0xc)
bool ClientClearCollidableFloraNotification::positionChanged(Object &object, bool, const Vector &) const
{
    removeFromWorld(object);
    addToWorld(object);
    return true;
}

bool ClientClearCollidableFloraNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    removeFromWorld(object);
    addToWorld(object);
    return true;
}
