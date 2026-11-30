// CommandSetup.h -- the mediator factory registrations of the command screens and the wiring of the input scheme hooks.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMAND_COMMANDSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMAND_COMMANDSETUP_H

namespace CommandSetup
{
    extern const char *const CommandBrowserName;       // "WS_CommandBrowser"
    extern const char *const CommandBrowserPath;       // "/skill.commandbrowser"
    extern const char *const ControlsMenuName;         // "WS_ControlsMenu"
    extern const char *const ControlsMenuPath;         // "/pda.keymap"

    // adds the two constructors to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  Also installs the InputScheme hooks
    // the controls menu relies on (installInputSchemeHooks).
    void installMediators();

    // fills the hooks of InputScheme (game/camera) that nobody installed yet: the scene type (Game::isSpaceInterface), the scheme flags into CuiPreferences, the
    // post-load hook (ClientMacroManager::synchronizeWithInputMap), the keybindings signal and the confirmation box of resetFromType (CuiMessageBox + its result handler
    // InputScheme::onSchemeChangeConfirmed)
    void installInputSchemeHooks();
}

#endif
