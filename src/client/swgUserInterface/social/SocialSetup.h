// SocialSetup.h -- the mediator factory registrations of this library, in the order SwgCuiMediatorFactorySetup::install makes them.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SOCIALSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SOCIALSETUP_H

namespace SocialSetup
{
    struct MediatorNames
    {
        static const char *const PersistentMessageBrowser;
        static const char *const PersistentMessageComposer;
    };

    // adds the two constructors to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  it also chains the group loot lottery
    // window into SwgCuiToolbarHost::services() (installHudHooks)
    void installMediators();

    // the HUD window manager asks the host for the group loot lottery window (createWindow("GroupLootLottery", container): SwgCuiGroupLootLottery::create below the
    // game workspace's page) and closes it (windowAction("closeGroupLootLottery", container): SwgCuiGroupLootLottery::closeFor).  Chained in front of whatever is installed
    // like the droid command and the survey; before, the lottery window never opened ("belongs to another library").
    void installHudHooks();
    void resetHudHooksForTests();
}

#endif
