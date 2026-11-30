// CuiLoadingManager.h -- the full screen loading state the loading mediators read: enabled flag, progress percent, status text, back button and the planet name.
#ifndef SWG_CLIENT_USERINTERFACE_CUILOADINGMANAGER_H
#define SWG_CLIENT_USERINTERFACE_CUILOADINGMANAGER_H

#include "Unicode.h"

#include <string>

namespace MessageDispatch
{
    class Emitter;
}

namespace CuiLoadingManager
{
    struct Messages
    {
        static const char *const FullscreenLoadingEnabled;       // "CuiLoadingManager::FullscreenLoadingEnabled"
        static const char *const FullscreenLoadingDisabled;      // "CuiLoadingManager::FullscreenLoadingDisabled"
        static const char *const FullscreenBackButtonEnabled;    // "CuiLoadingManager::FullscreenBackButtonEnabled"
    };

    // A change resets percent and text, turns the detail / mesh fade-in off (remembering the old detail setting) or back, clears the
    // first-loading-screen flag and emits FullscreenLoadingEnabled / Disabled.  Setting the current value again does nothing.
    void setFullscreenLoadingEnabled(bool b);
    bool getFullscreenLoadingEnabled();
    void setFullscreenLoadingPercent(int percent);
    int getFullscreenLoadingPercent();
    void setFullscreenLoadingString(const Unicode::String &str);
    const Unicode::String &getFullscreenLoadingString();
    void setFullscreenBackButtonEnabled(bool b);                 // emits Message<bool>(FullscreenBackButtonEnabled, b)
    void setPlanetName(const std::string &planetName);           // "yavin4" is stored as "yavin"
    const std::string &getPlanetName();
    MessageDispatch::Emitter &getEmitter();
    bool getFirstLoadingScreenHasBeenShown();
    void setFirstLoadingScreenHasBeenShown(bool b);

    // the five load-stage flags the ground scene publishes every frame while it loads (GroundScene::processEvent) and the loading
    // page's check boxes show (SwgCuiLoadingGround).  They are statics of this translation unit in the original: server objects (setter, getter
    // file caching, world loaded, terrain generated
    // player ready.  CuiLoadingStages (swgUserInterface/login) names the same flags.
    enum LoadStage { LS_serverObjects = 0, LS_fileCaching = 1, LS_worldLoaded = 2, LS_terrainGenerated = 3, LS_playerReady = 4, LS_count = 5 };
    void setLoadStage(LoadStage stage, bool value);
    bool getLoadStage(LoadStage stage);
}

#endif
