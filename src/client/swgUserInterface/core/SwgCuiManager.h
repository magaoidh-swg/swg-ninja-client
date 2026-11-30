// SwgCuiManager.h -- the swgClientUserInterface layer that owns the game flow: it sets the screens up (the mediator factory, the HUD factory), listens for the scene change,
// the connection loss and the loading screen switches, and switches between the character selection, the loading page and the HUD.
//
// The scene change (receiveMessage, "Game::SCENE_CHANGED"): every mediator that is not a workspace window goes down, the managers of the previous character are reset;
// without a scene the character / scene selection comes back (Backdrop + AvatarSelection or SceneSelection); with a scene a different character first saves its user
// options and starts the managers under profiles/<login>/<cluster>/<network id>.opt, the HUD goes down, the sounds fade for a second and the HUD is built by the next
// update (SwgCuiHudFactory::createHud).  The waits of the fade are real time waits (2 x one second) in the original; setFadeWaitSeconds changes them (tests).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIMANAGER_H

#include "Receiver.h"

#include <string>

namespace SwgCuiManager
{
    // the mediator factory setup, the listener, the HUD factory; undoes it; is the per frame step; answers false
    void install();
    void remove();
    void update(float elapsedSeconds);
    bool test(std::string &result);
    bool isInstalled();

    // CuiManager::setImplementationInstallFunctions + setImplementationTestFunction as the application's main does, the
    // CuiManager update step (CuiMessageQueueManager::update) plugged into CuiManager::setUpdateStep and the CuiManagerManager install / remove steps
    // CuiMessageQueueManager::install / remove
    void bindToCuiManager();
    void unbindFromCuiManager();

    // the loading page of the planet / scene in CuiLoadingManager
    void showLoadingScreen();
    void hideLoadingScreen();
    void showLoadingIfNeeded();

    // toggles the "Console" mediator while the console flag allows it
    void toggleConsole();
    void setConsoleEnabled(bool enabled);

    // the listener (the Receiver connected to the five messages); null when not installed
    MessageDispatch::Receiver *getListener();

    // the seconds the two waits of the scene change last (the original: 1.0 each, with Audio::alter every 5 ms)
    void setFadeWaitSeconds(float seconds);

    // the statics, for the tests
    bool isHudPending();
    bool isLoggedIn();
    bool isLoadingSpaceShowing();
    bool wasPreviousPlanetNameEmpty();
    void resetStateForTesting();

    // the names of the five messages the listener connects to, in the order
    extern const char *const MessageNames[5];
}

#endif
