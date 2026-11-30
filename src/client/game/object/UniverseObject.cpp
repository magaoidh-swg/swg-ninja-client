// UniverseObject.cpp -- see UniverseObject.h.
#include "UniverseObject.h"

#include "ClientObjectExternals.h"

UniverseObject::UniverseObject(const SharedObjectTemplate *newTemplate)
    : ClientObject(newTemplate, ClientObjectExternals::hooks().getIntangibleNotification())
{
}

UniverseObject::UniverseObject(const SharedObjectTemplate *newTemplate, const ObjectNotification *notification)
    : ClientObject(newTemplate, notification)
{
}

UniverseObject::~UniverseObject() {}
