// CommandSetup.cpp -- see CommandSetup.h.
#include "CommandSetup.h"

#include "ClientMacroManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiPreferences.h"
#include "CuiStringVariablesManager.h"
#include "FreeChaseCamera.h"
#include "Game.h"
#include "InputScheme.h"
#include "StringId.h"
#include "SwgCuiCommandBrowser.h"
#include "SwgCuiControlsMenu.h"

const char *const CommandSetup::CommandBrowserName = "WS_CommandBrowser";        // the addConstructor argument
const char *const CommandSetup::CommandBrowserPath = "/skill.commandbrowser";
const char *const CommandSetup::ControlsMenuName = "WS_ControlsMenu";
const char *const CommandSetup::ControlsMenuPath = "/pda.keymap";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }

    int sceneType() { return Game::isSpaceInterface() ? 1 : 0; }

    // the scheme flags: bit 5 SwgMouseMap, 4 ModelessInterface, 0 (and not 4) ModalChat, 1 MouseModeDefault, 3 TurnStrafes, 2 the chase camera
    void applySchemeFlags(const InputScheme::Data &data)
    {
        const unsigned flags = static_cast<unsigned>(data.flags);
        CuiPreferences::setUseSwgMouseMap(((flags >> 5) & 1) != 0);
        CuiPreferences::setUseModelessInterface(((flags >> 4) & 1) != 0);
        CuiPreferences::setModalChat((flags & 1) != 0 && (flags & 0x10) == 0);
        CuiPreferences::setMouseModeDefault(((flags >> 1) & 1) != 0);
        CuiPreferences::setTurnStrafesDuringMouseModeToggle(((flags >> 3) & 1) != 0);
        FreeChaseCamera::setCameraMode(static_cast<int>((flags >> 2) & 1));
    }

    void keybindingsChanged() { CuiPreferences::signalKeybindingsChanged(); }

    void inputMapLoaded(InputMap *map) { ClientMacroManager::synchronizeWithInputMap(map); }

    // the macros of the player's profile (profiles/<login id>/macros.txt), loaded right before the player's input map is built
    void loadMacros() { ClientMacroManager::load(); }

    void confirmClosed(const CuiMessageBox &box)                                    // the callback of the box
    {
        InputScheme::onSchemeChangeConfirmed(static_cast<int>(box.getCompletedButtonType()));
    }

    // the confirmation box of a scheme change: StringId("client", "input_scheme_confirm_reset_prose") with the scheme's display name as the source
    void confirmSchemeChange(const std::string &schemeName)
    {
        Unicode::String text;
        CuiStringVariablesManager::process(StringId("client", "input_scheme_confirm_reset_prose"), InputScheme::getSchemeDisplayName(schemeName), Unicode::String(),
                                           Unicode::String(), text);
        CuiMessageBox::createYesNoBox(text, &confirmClosed, true);
    }
}

void CommandSetup::installInputSchemeHooks()
{
    InputScheme::Hooks &hooks = InputScheme::hooks();
    if (!hooks.getSceneType)
        hooks.getSceneType = &sceneType;
    if (!hooks.schemeSelected)
        hooks.schemeSelected = &applySchemeFlags;
    if (!hooks.keybindingsChanged)
        hooks.keybindingsChanged = &keybindingsChanged;
    if (!hooks.inputMapLoaded)
        hooks.inputMapLoaded = &inputMapLoaded;
    if (!hooks.confirmSchemeChange)
        hooks.confirmSchemeChange = &confirmSchemeChange;
    if (!hooks.loadMacros)
        hooks.loadMacros = &loadMacros;
}

void CommandSetup::installMediators()
{
    add<SwgCuiCommandBrowser>(CommandBrowserName, CommandBrowserPath, true);
    add<SwgCuiControlsMenu>(ControlsMenuName, ControlsMenuPath, true);
    installInputSchemeHooks();
}
