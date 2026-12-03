// CuiSettingsExternals.cpp -- see CuiSettingsExternals.h.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "CuiSettingsExternals.h"

#include "CuiManager.h"
#include "CuiIoWin.h"
#include "CuiMediatorHost.h"
#include "DirectInput.h"
#include "Game.h"
#include "Graphics.h"
#include "PlayerObject.h"
#include "UIManager.h"

namespace
{
    CuiSettingsExternals::Hooks s_hooks;
    bool s_filled = false;

    int d_getSceneType() { return Game::isSpace() ? 1 : 0; }   // partial: the scene id test only; the original also consults the seat of the player

    bool d_performAction(const std::string &id, const std::string &)
    {
        CuiSettingsExternals::unimplemented((std::string("CuiActionManager::performAction \"") + id + "\"").c_str());
        return false;
    }

    void d_setTooltipDelay(float seconds) { UIManager::gUIManager().SetTooltipDelay(seconds); }   // UIManager +0x14 = (int)(seconds * 60.0f)

    int d_getJoystickCount() { return DirectInput::getNumberOfJoysticksAvailable(); }

    bool d_playerHasForce()
    {
        const PlayerObject *const player = Game::getPlayerObject();
        return player && player->getMaxForcePower() > 0;
    }

    bool d_getPlayerPath(CuiSettingsExternals::PlayerPath &)
    {
        CuiSettingsExternals::unimplemented("Game::getPlayerPath: CuiSettings has no settings file without a player path");
        return false;
    }

    void d_getScreenResolution(int &width, int &height)
    {
        width = Graphics::getCurrentRenderTargetWidth();
        height = Graphics::getCurrentRenderTargetHeight();
        // improvement ([ClientImprovements] uiScale, UiScale.h): the saved window positions and sizes are in interface pixels, so the file's resolution check
        // (RESO) compares the interface's screen: another UI scale resets the saved layout as another resolution does (100 %: the render target as in v1.0)
        width = UiScale::interfaceLength(width, UiScale::getAppliedPercent());
        height = UiScale::interfaceLength(height, UiScale::getAppliedPercent());
    }

    void d_setPointerToggledOn(bool toggledOn)
    {
        if (CuiManager::isInstalled())
            if (CuiIoWin *const ioWin = CuiManager::getIoWin())
                ioWin->setPointerToggledOn(toggledOn);
    }

    void d_setCameraInertia(float inertia) { CuiManager::setCameraInertia(inertia); }

    bool d_getPointerInputActive() { return CuiManager::getPointerInputActive(); }
    int d_getMouseLookState() { return static_cast<int>(CuiIoWin::getMouseLookState()); }

    void fill(CuiSettingsExternals::Hooks &hooks)
    {
        if (!hooks.getSceneType) hooks.getSceneType = d_getSceneType;
        if (!hooks.performAction) hooks.performAction = d_performAction;
        if (!hooks.setTooltipDelay) hooks.setTooltipDelay = d_setTooltipDelay;
        if (!hooks.getJoystickCount) hooks.getJoystickCount = d_getJoystickCount;
        if (!hooks.playerHasForce) hooks.playerHasForce = d_playerHasForce;
        if (!hooks.getPlayerPath) hooks.getPlayerPath = d_getPlayerPath;
        if (!hooks.getScreenResolution) hooks.getScreenResolution = d_getScreenResolution;
        if (!hooks.setPointerToggledOn) hooks.setPointerToggledOn = d_setPointerToggledOn;
        if (!hooks.setCameraInertia) hooks.setCameraInertia = d_setCameraInertia;
        if (!hooks.getPointerInputActive) hooks.getPointerInputActive = d_getPointerInputActive;
        if (!hooks.getMouseLookState) hooks.getMouseLookState = d_getMouseLookState;
    }
}

CuiSettingsExternals::Hooks &CuiSettingsExternals::hooks()
{
    if (!s_filled)
    {
        fill(s_hooks);
        s_filled = true;
    }
    return s_hooks;
}

void CuiSettingsExternals::resetHooks()
{
    s_hooks = Hooks();
    s_filled = false;
}

void CuiSettingsExternals::unimplemented(const char *what) { CuiMediatorHost::reportUnimplemented(what ? what : ""); }
