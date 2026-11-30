// SwgCuiCommunitySetup.h -- opening the community window and the one-call installation of the community services (package).
//
// SwgCuiCommunity is not a factory screen: the window manager of the ground HUD builds it when the "community" action (the button of the button bar, the /community
// command) runs: SwgCuiHudWindowManager looks for a community window in the game workspace, toggles it when it exists and otherwise makes one with
// SwgCuiCommunity::createInto below the workspace page, centres it, adds it to the workspace, activates it, focuses it and enables it.  The caller of is the
// base performAction of the HUD actions (UNIMPLEMENTED in package), which has to call toggleWindow for the action "community".
//
// Mediator registration: the six pages are made by the community window itself and the window by createInto, so this package registers nothing with the
// CuiMediatorFactory (the plan's SwgCuiMediatorFactorySetup call line has nothing to add: installMediators is an intentional no-op that says so).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITYSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITYSETUP_H

class CuiMediator;
class CuiWorkspace;
class SwgCuiCommunity;
class SwgCuiHudWindowManager;

namespace SwgCuiCommunitySetup
{
    // SwgCuiHudWindowManager: the community window of the workspace is toggled, else created and shown.  Returns the window.
    SwgCuiCommunity *toggleWindow(SwgCuiHudWindowManager &windowManager, CuiWorkspace &workspace);

    // installs the default Hosts of the community managers (CommunityManagerBinding::installHosts) and, when `installManagers` is set, calls ClientTextManager::install,
    // MatchMakingManager::install and CommunityManager::install for the managers that are not installed yet.  Returns the number of Hosts installed.
    int installServices(bool installManagers);

    // the factory registrations of the package: none (see above)
    void installMediators();
}

#endif
