// ClientLights.h -- the Light objects the clientGame object classes create: the lights of a portal cell (the helper of CellObject::endBaselines)
// and the light of the player's controller.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTLIGHTS_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTLIGHTS_H

#include "CreatureBuildingExternals.h"

class Object;

namespace ClientLights
{
    // NULL for a light type the helper does not know.
    Object *createCellLight(const CellLightDescription &light);

    // without the range / attenuation[1] of PlayerCreatureController::createLight (it calls setPlayerLightParameters(8.0, 0.1) itself) and the addToWorld
    Object *createPlayerLight();
    // the deleting destructor (vtable +0); `removeFromWorld` first calls vtable +0xc
    void destroyPlayerLight(Object *light, bool removeFromWorld);
    // sets the range and the float at +0x104 (the linear attenuation)
    void setPlayerLightParameters(Object *light, float range, float linearAttenuation);
}

#endif
