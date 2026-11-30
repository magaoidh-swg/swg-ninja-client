// CuiRadialMenuInternal.h -- helpers shared by the translation units of CuiRadialMenuManager (not part of the public interface).
#ifndef SWG_CLIENT_HUD_CUIRADIALMENUINTERNAL_H
#define SWG_CLIENT_HUD_CUIRADIALMENUINTERNAL_H

#include "CuiMediatorHost.h"
#include "CuiRadialMenuManager.h"
#include "Object.h"

namespace CuiRadialMenuInternal
{
    inline CuiRadialMenuManager::Host &host() { return CuiRadialMenuManager::host(); }

    inline bool singlePlayer() { return host().getSinglePlayer ? host().getSinglePlayer() : false; }

    inline Object *player() { return host().getPlayer ? host().getPlayer() : nullptr; }

    inline CuiRadialMenuManager::PlayerFacts playerFacts()
    {
        if (host().describePlayer)
            return host().describePlayer();
        CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: Game::getPlayerCreature / the player predicates are not installed");
        return CuiRadialMenuManager::PlayerFacts();
    }

    inline CuiRadialMenuManager::ObjectFacts describe(const Object &object)
    {
        CuiRadialMenuManager::ObjectFacts facts;
        if (host().describeObject)
            host().describeObject(object, facts);
        else
            CuiMediatorHost::reportUnimplemented("CuiRadialMenuManager: the object predicates of populateMenu (ObjectFacts) are not installed");
        return facts;
    }

    inline int add(CuiMenuInfoHelper &helper, Cui::MenuInfoTypes::Type type, int gameObjectType, bool serverNotify = false)
    {
        return helper.addRootMenu(type, gameObjectType, serverNotify);
    }
}

#endif
