// WorldObjectBindings.h -- the production bindings of the world / object seams that SetupClientGame::install wires up for the package (glue only: every function
// forwards to a function that exists elsewhere in the reconstruction; nothing here is new behaviour).
//
#ifndef SWG_CLIENT_GAME_CORE_WORLDOBJECTBINDINGS_H
#define SWG_CLIENT_GAME_CORE_WORLDOBJECTBINDINGS_H

#include "SetupSharedGame.h"

namespace WorldObjectBindings
{
    // CollisionCallbackManager::setCollisionWorldHooks / setObjectCollisionAccess; must run before CollisionCallbackManager::install (CollisionCallbacks::install)
    void bindCollisionCallbackManager();
    void bindSlotCustomizationContainer();
    void bindObjectFactories();
    void bindRotatingDynamics();
    void bindResourceContainerIcon();
    void bindAll();

    // SetupSharedGame::install runs CustomizationManager::install, SharedImageDesignerManager::install and
    // AssetCustomizationManager::install("customization/asset_customization_manager.iff") at their original places; the shared game library cannot link the
    // customization library, so the application hands the installs in through the Data block.  Call before SetupSharedGame::install.
    void bindSharedGameCustomization(SetupSharedGame::Data &data);
}

#endif
