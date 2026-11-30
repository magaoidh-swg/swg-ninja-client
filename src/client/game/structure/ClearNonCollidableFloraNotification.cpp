// ClearNonCollidableFloraNotification.cpp -- see ClearNonCollidableFloraNotification.h.
#include "ClearNonCollidableFloraNotification.h"

#include "ClientDataFile.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "SharedObjectTemplate.h"
#include "TerrainObject.h"

ClearNonCollidableFloraNotification &ClearNonCollidableFloraNotification::getInstance()
{
    static ClearNonCollidableFloraNotification s_instance;
    return s_instance;
}

ClearNonCollidableFloraNotification::ClearNonCollidableFloraNotification() : ObjectNotification() {}

ClearNonCollidableFloraNotification::~ClearNonCollidableFloraNotification() {}

void ClearNonCollidableFloraNotification::addToWorld(Object &object) const
{
    const ObjectTemplate *const objectTemplate = object.getObjectTemplate();
    const SharedObjectTemplate *const sharedObjectTemplate = objectTemplate ? objectTemplate->asSharedObjectTemplate() : nullptr;   // dynamic_cast, typeinfo
    if (!sharedObjectTemplate)
        return;
    const ClientDataFile *const clientData = dynamic_cast<const ClientDataFile *>(sharedObjectTemplate->getClientData());          // typeinfo
    if (!clientData)
        return;
    const ClientDataFile::ClearFloraEntryList *const list = clientData->getClearFloraEntryList();
    if (!list)
        return;
    if (TerrainObject *const terrain = TerrainObject::getInstance())
        terrain->addClearNonCollidableFloraObject(&object, *list);
}

void ClearNonCollidableFloraNotification::removeFromWorld(Object &object) const
{
    if (TerrainObject *const terrain = TerrainObject::getInstance())
        terrain->removeClearNonCollidableFloraObject(&object);
}

bool ClearNonCollidableFloraNotification::positionChanged(Object &object, bool, const Vector &) const
{
    removeFromWorld(object);
    addToWorld(object);
    return true;
}

bool ClearNonCollidableFloraNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    removeFromWorld(object);
    addToWorld(object);
    return true;
}
