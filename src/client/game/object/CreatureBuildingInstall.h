// CreatureBuildingInstall.h -- binds the creature / building / cell / player object classes into the object factory and the ClientObject seams.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CREATUREBUILDINGINSTALL_H
#define SWG_CLIENT_GAME_OBJECT_CREATUREBUILDINGINSTALL_H

#include "BuildingObject.h"
#include "CellObject.h"
#include "ClientController.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "PlayerObject.h"
#include "RemoteCreatureController.h"

namespace CreatureBuildingInstall
{
    // operator new(0x9b8) + constructor, then (the animation message callback of the creature's skeletal appearance)
    inline Object *createCreature(const SharedObjectTemplate *t)
    {
        CreatureObject *const creature = new CreatureObject(t);
        creature->registerAnimationMessageCallback();
        return creature;
    }
    inline Object *createBuilding(const SharedObjectTemplate *t) { return new BuildingObject(t); }
    inline Object *createCell(const SharedObjectTemplate *t) { return new CellObject(t); }
    inline Object *createPlayer(const SharedObjectTemplate *t) { return new PlayerObject(t); }
    inline Controller *createClientController(Object &owner) { return new ClientController(&owner); }
    inline void controllerEndBaselines(Controller *controller)
    {
        if (ClientController *const clientController = dynamic_cast<ClientController *>(controller))
            clientController->endBaselines();
    }

    inline void installCreatureBuilding()
    {
        CreatureObject::install();
        CreatureController::install();
        RemoteCreatureController::install();
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Creature, &createCreature);
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Building, &createBuilding);
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Cell, &createCell);
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Player, &createPlayer);
        ClientObjectExternals::hooks().createClientController = &createClientController;
        ClientObjectExternals::hooks().controllerEndBaselines = &controllerEndBaselines;
    }
}

#endif
