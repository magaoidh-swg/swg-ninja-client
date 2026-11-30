// SwgCuiLoginSetup.cpp -- see SwgCuiLoginSetup.h.
#include "SwgCuiLoginSetup.h"

#include "CuiCachedAvatarManager.h"
#include "CuiLoginManager.h"
#include "CuiMediatorFactory.h"
#include "SwgCuiAvatarSelection.h"
#include "SwgCuiClusterSelection.h"
#include "SwgCuiLoadingGround.h"
#include "SwgCuiLoadingSpace.h"
#include "SwgCuiLoginScreen.h"
#include "SwgCuiSceneSelection.h"
#include "SwgCuiServerDisconnected.h"
#include "SwgCuiSplash.h"

const char *const SwgCuiLoginSetup::MediatorNames::LoginScreen = "LoginScreen";
const char *const SwgCuiLoginSetup::MediatorNames::ClusterSelection = "ClusterSelection";
const char *const SwgCuiLoginSetup::MediatorNames::AvatarSelection = "AvatarSelection";
const char *const SwgCuiLoginSetup::MediatorNames::SceneSelection = "SceneSelection";
const char *const SwgCuiLoginSetup::MediatorNames::ServerDisconnected = "ServerDisconnected";
const char *const SwgCuiLoginSetup::MediatorNames::Splash = "Splash";
const char *const SwgCuiLoginSetup::MediatorNames::LoadingGround = "LoadingGround";
const char *const SwgCuiLoginSetup::MediatorNames::LoadingSpace = "LoadingSpace";

namespace
{
    template <typename T> void add(const char *name, const char *path)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, false));
    }
}

void SwgCuiLoginSetup::installMediators()                                    // the login subset
{
    add<SwgCuiLoginScreen>(MediatorNames::LoginScreen, "/Login");
    add<SwgCuiClusterSelection>(MediatorNames::ClusterSelection, "/ClusterSel");
    add<SwgCuiAvatarSelection>(MediatorNames::AvatarSelection, "/AvSel");
    add<SwgCuiSceneSelection>(MediatorNames::SceneSelection, "/SceneSel");
    add<SwgCuiServerDisconnected>(MediatorNames::ServerDisconnected, "/Debug.ServerDisconnected");
    add<SwgCuiSplash>(MediatorNames::Splash, "/Splash");
    add<SwgCuiLoadingGround>(MediatorNames::LoadingGround, "/Load2");
    add<SwgCuiLoadingSpace>(MediatorNames::LoadingSpace, "/SpaceLoading");
}

void SwgCuiLoginSetup::installManagers()
{
    CuiLoginManager::install();
    CuiCachedAvatarManager::install();
}

void SwgCuiLoginSetup::removeManagers()
{
    CuiCachedAvatarManager::remove();
    CuiLoginManager::remove();
}
