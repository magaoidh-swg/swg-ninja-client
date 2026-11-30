// ClientCollisionProperty.h -- the CollisionProperty of the client's objects: StaticObject and TangibleObject (and everything derived from them: creatures,
// buildings, ships) add one to themselves, which gives the object its place in the collision world (CollisionNotification, extents, floor / footprint).
//
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTCOLLISIONPROPERTY_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTCOLLISIONPROPERTY_H

#include "CollisionProperty.h"
#include "Object.h"

class ClientCollisionProperty : public CollisionProperty
{
public:
    explicit ClientCollisionProperty(Object &owner);
    virtual ~ClientCollisionProperty();

    // `new ClientCollisionProperty(owner)`; the function the ClientObjectExternals hook createClientCollisionProperty is bound to
    static Property *create(Object &owner);

    // The IsPlayerHouseHook the client hands to SetupSharedCollision::install (0x4295d0, a function of SetupClientGame.cpp in the original): true for a
    // building that is a player house.  CollisionProperty::canCollideWith (0x1261550) asks it about the building of a static object's cell, and inside
    // a player house no static collides, so a player walks through the furniture and crafting stations placed there.  The test of 0x4295d0: the
    // object has a portal property and is a client object; a ship (a POB ship) is a house, otherwise its template derives from
    // "object/building/base/shared_base_player_building.iff" or from "object/building/faction_perk/base/shared_factional_building_base" (the
    // original's text has no ".iff", so no template file name matches it).
    static bool isPlayerHouse(const Object *object);

private:
    ClientCollisionProperty(const ClientCollisionProperty &);
    ClientCollisionProperty &operator=(const ClientCollisionProperty &);
};

#endif
