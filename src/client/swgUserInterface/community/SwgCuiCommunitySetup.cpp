// SwgCuiCommunitySetup.cpp -- see SwgCuiCommunitySetup.h.
#include "SwgCuiCommunitySetup.h"

#include "ClientTextManager.h"
#include "CommunityManager.h"
#include "CommunityManagerBinding.h"
#include "CuiWorkspace.h"
#include "MatchMakingManager.h"
#include "SwgCuiCommunity.h"
#include "SwgCuiHudWindowManager.h"
#include "UIPage.h"

#include <typeinfo>

SwgCuiCommunity *SwgCuiCommunitySetup::toggleWindow(SwgCuiHudWindowManager &windowManager, CuiWorkspace &workspace)
{
    CuiMediator *const existing = workspace.findMediatorByType(typeid(SwgCuiCommunity));
    if (existing)
    {
        windowManager.toggleWorkspaceWindow(*existing);
        return static_cast<SwgCuiCommunity *>(existing);
    }

    SwgCuiCommunity *const window = SwgCuiCommunity::createInto(&workspace.getPage());              // below the workspace page, workspace +0x18
    window->setSettingsAutoSizeLocation(true, true);
    window->getPage().Center();
    workspace.addMediator(*window);
    window->activate(nullptr);
    workspace.focusMediator(*window, true);
    window->setEnabled(true);
    return window;
}

int SwgCuiCommunitySetup::installServices(bool installManagers)
{
    const int installed = CommunityManagerBinding::installHosts();
    if (installManagers)
    {
        if (!ClientTextManager::isInstalled())
            ClientTextManager::install();
        static bool s_matchMakingInstalled = false;                                                  // MatchMakingManager has no isInstalled()
        if (!s_matchMakingInstalled)
        {
            s_matchMakingInstalled = true;
            MatchMakingManager::install();
        }
        if (!CommunityManager::isInstalled())
            CommunityManager::install();
    }
    return installed;
}

void SwgCuiCommunitySetup::installMediators()
{
    // intentionally empty: the community window is built by SwgCuiCommunity::createInto, not by the CuiMediatorFactory
}
