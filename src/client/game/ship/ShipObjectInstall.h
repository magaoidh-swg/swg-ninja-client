// ShipObjectInstall.h -- binds ShipObject into the client object factory (K_Ship; the original ClientShipObjectTemplate::createObject is
// `operator new(0xdb8); ShipObject::ShipObject(template)`) and runs the install functions of the ship classes.
// Header-only for the same reason as CreatureBuildingInstall.h (swg_client_game_object_template depends on the object package).
#ifndef SWG_CLIENT_GAME_SHIP_SHIPOBJECTINSTALL_H
#define SWG_CLIENT_GAME_SHIP_SHIPOBJECTINSTALL_H

#include "ClientObjectFactory.h"
#include "DynamicDebrisObject.h"
#include "ShipObject.h"
#include "ShipObjectDestruction.h"

namespace ShipObjectInstall
{
    inline Object *createShip(const SharedObjectTemplate *t) { return new ShipObject(t); }

    inline void installShipObject()
    {
        ShipObject::install();
        DynamicDebrisObject::install();
        ShipObjectDestruction::install();
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Ship, &createShip);
    }
}

#endif
