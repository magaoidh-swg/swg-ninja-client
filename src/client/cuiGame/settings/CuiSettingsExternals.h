// CuiSettingsExternals.h -- the seams between CuiPreferences / CuiSettings / the options screens and the neighbours that are not part of this
// library: the CuiActionManager, the UIManager tooltip delay, the Game singleton, the graphics resolution, the player path, the DirectInput joystick count.
//
#ifndef SWG_CLIENT_CUIGAME_SETTINGS_CUISETTINGSEXTERNALS_H
#define SWG_CLIENT_CUIGAME_SETTINGS_CUISETTINGSEXTERNALS_H

#include "NetworkId.h"
#include "Unicode.h"

#include <functional>
#include <string>

namespace CuiSettingsExternals
{
    // What Game::getPlayerPath delivers for CuiSettings::createFilename.
    struct PlayerPath
    {
        std::string loginId;
        std::string clusterName;
        Unicode::String playerName;
        NetworkId id;
    };

    struct Hooks
    {
        // Game scene type: 0 ground, 1 space (the original returns a bool; CuiPreferences indexes its per-scene arrays [3] with it and warns above 2)
        std::function<int()> getSceneType;
        // CuiActionManager::performAction: the action id and its parameter string; false when no CuiAction handled it
        std::function<bool(const std::string &id, const std::string &params)> performAction;
        // UIManager::setTooltipDelay: UIManager +0x14 = (int)(seconds * 60.0f)  (60.0 = the float)
        std::function<void(float seconds)> setTooltipDelay;
        // the number of DirectInput joysticks found
        std::function<int()> getJoystickCount;
        // "the local player has force": Game::getPlayerObject != 0 && its max force power (+0x36c) > 0.  Gates the force_ palettes.
        std::function<bool()> playerHasForce;
        // Game::getPlayerPath: false when there is no player (CuiSettings then has no file name)
        std::function<bool(PlayerPath &path)> getPlayerPath;
        // Graphics::getCurrentRenderTargetWidth / Height: the screen resolution stored in, and compared with, the settings file
        std::function<void(int &width, int &height)> getScreenResolution;
        // CuiManager::isInstalled && CuiManager::getIoWin->setPointerToggledOn(value): the mouse mode default in effect
        std::function<void(bool toggledOn)> setPointerToggledOn;
        // CuiManager::setCameraInertia
        std::function<void(float inertia)> setCameraInertia;
        // CuiManager::getPointerInputActive: a message box is open or the CuiIoWin pointer is on
        std::function<bool()> getPointerInputActive;
        // the CuiIoWin mouse look state: 0 disabled, 1 camera, 2 avatar, 3 move
        std::function<int()> getMouseLookState;
    };

    // The hooks in effect: every member that is empty is filled with its default on first use.
    Hooks &hooks();
    // Restores every default (tests)
    void resetHooks();

    // "UNIMPLEMENTED: <what>" once per distinct text
    void unimplemented(const char *what);
}

#endif
