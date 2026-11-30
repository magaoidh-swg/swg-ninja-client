// ClientNoBuildNotification.cpp -- see ClientNoBuildNotification.h.
#include "ClientNoBuildNotification.h"

#include "InstallTimer.h"
#include "Object.h"
#include "ObjectList.h"
#include "SharedObjectTemplate.h"

namespace
{
    ObjectList &objectList()
    {
        static ObjectList s_objectList(0);
        return s_objectList;
    }
}

void ClientNoBuildNotification::install()
{
    InstallTimer const installTimer("ClientNoBuildNotification::install");
}

ClientNoBuildNotification &ClientNoBuildNotification::getInstance()
{
    static ClientNoBuildNotification s_instance;
    return s_instance;
}

const ObjectList &ClientNoBuildNotification::getObjectList() { return objectList(); }

ClientNoBuildNotification::ClientNoBuildNotification() : NoBuildNotification() {}

ClientNoBuildNotification::~ClientNoBuildNotification() {}

// the template pointer test is the only guard of the release code
void ClientNoBuildNotification::addToWorld(Object &object) const
{
    const ObjectTemplate *const objectTemplate = object.getObjectTemplate();
    if (objectTemplate)
    {
        const SharedObjectTemplate *const sharedObjectTemplate = objectTemplate->asSharedObjectTemplate();
        const float noBuildRadius = sharedObjectTemplate ? sharedObjectTemplate->getNoBuildRadius() : 0.0f;
        NoBuildNotification::addToWorld(object, noBuildRadius);
        objectList().addObject(&object);
    }
}

void ClientNoBuildNotification::removeFromWorld(Object &object) const
{
    NoBuildNotification::removeFromWorld(object);
    objectList().removeObject(&object);
}
