// ClientCollisionProperty.cpp -- see ClientCollisionProperty.h.
#include "ClientCollisionProperty.h"

#include "ClientObject.h"
#include "Object.h"
#include "ObjectTemplate.h"

#include <string>

ClientCollisionProperty::ClientCollisionProperty(Object &owner) : CollisionProperty(owner)
{
}

// deleting destructor: the CollisionProperty destructor body (thunk), then the pool free for the delete flag
ClientCollisionProperty::~ClientCollisionProperty() {}

// the allocation and the constructor
Property *ClientCollisionProperty::create(Object &owner)
{
    return new ClientCollisionProperty(owner);
}

// 0x4295d0
bool ClientCollisionProperty::isPlayerHouse(const Object *object)
{
    if (!object || !object->getPortalProperty())   // 0xb245d0
        return false;
    const ClientObject *const clientObject = object->asClientObject();
    if (!clientObject)
        return false;
    if (clientObject->asShipObject())
        return true;
    const ObjectTemplate *const objectTemplate = clientObject->getObjectTemplate();   // Object +0x10
    if (!objectTemplate)
        return false;
    if (objectTemplate->derivesFrom(std::string("object/building/base/shared_base_player_building.iff")))   // 0xb2e910, the string at 0x18694b8
        return true;
    return objectTemplate->derivesFrom(std::string("object/building/faction_perk/base/shared_factional_building_base"));   // the string at 0x1869470
}
