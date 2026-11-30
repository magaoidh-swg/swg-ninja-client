// GroundHudInternal.h -- the pieces of GroundHudBindings shared by its translation units (the action adapters, the per-record binders).  Not a public header.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_GROUNDHUDINTERNAL_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_GROUNDHUDINTERNAL_H

#include "Unicode.h"

#include <functional>
#include <string>

class ConfigFile;
class CuiAction;
class SwgCuiHud;
class SwgCuiHudWindowManager;

namespace GroundHudBindings
{
    typedef std::function<bool(const std::string &id, const Unicode::String &params)> ActionFunction;

    // The CuiActionManager over the CuiAction-like classes of the HUD hosts: every host has its own action interface (same two virtual slots), so
    // an action object is represented by one adapter keyed by its address; the adapter is shared by all the ids the object registers (the original registers one object under many ids)
    bool addAdapterAction(const std::string &id, const void *key, const ActionFunction &function);
    void removeAdapterAction(const void *key);
    void destroyAdapters();

    // the record binders (GroundHudServices.cpp / GroundHudToolbar.cpp)
    void bindHudServices(const ConfigFile &config);
    void bindToolbarHost(const ConfigFile &config);
    void bindRadarHost();
    void bindCombatHudActions();
    void bindCombatHudServices();      // GroundHudServices.cpp
    void bindCommandParserHost();      // GroundHudServices.cpp
    void bindPlayerObjectCallbacks();  // PlayerObject::setPlayerSpecificCallbacks emits (GroundHudServices.cpp)
    // GroundHudRoutes.cpp: the base router's routes into the windows and managers of other libraries, bound to SwgCuiToolbarHost::Services::routeAction
    bool routeAction(const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager);
    void bindChatInput();              // GroundHudToolbar.cpp: the modal chat preference, the chat window's actions, the CuiIoWin preference queries
}

#endif
