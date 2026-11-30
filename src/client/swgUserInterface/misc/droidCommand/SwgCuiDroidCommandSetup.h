// SwgCuiDroidCommandSetup.h -- the registration of the droid command screen in SwgCuiMediatorFactorySetup::install and the hook that opens it.
//
// "WS_DroidCommand" -> "/PDA.droidcommand" (SwgCuiDroidCommand, a workspace window: Constructor vtable, duplicateOnly true) is the 88th addConstructor call of the
// install.  The HUD window manager opens the window from the "droidCommand" action of the HUD router (SwgCuiHudWindowManagerGround::spawnDroidCommand: the droid
// control device of the id is looked up, the window is activated in the workspace and handed the droid); in this reconstruction the toolbar package reaches it through
// SwgCuiToolbarHost::services().windowAction("droidCommand", window, droidId, invalid), which this package chains in front of whatever is installed.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDSETUP_H

namespace SwgCuiDroidCommandSetup
{
    struct MediatorNames
    {
        static const char *const DroidCommand;                                                      // "WS_DroidCommand"
    };

    void installMediators();                                                                        // idempotent: a name that already has a constructor keeps it; also installs the window action hook
    void installHudHooks();                                                                         // chains the "droidCommand" window action of SwgCuiToolbarHost::services() (once)
    void resetHudHooksForTests();                                                                   // forgets that the hook was chained (tests that reset the toolbar services)
}

#endif
