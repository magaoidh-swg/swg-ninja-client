// SwgCuiLoginSetup.h -- the login / character-select subset of the SwgCui mediator factory setup, and the install / remove of the managers under the screens.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINSETUP_H

namespace SwgCuiLoginSetup
{
    struct MediatorNames
    {
        static const char *const LoginScreen;
        static const char *const ClusterSelection;
        static const char *const AvatarSelection;
        static const char *const SceneSelection;
        static const char *const ServerDisconnected;
        static const char *const Splash;
        static const char *const LoadingGround;
        static const char *const LoadingSpace;
    };

    // adds the eight constructors to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone
    void installMediators();
    // CuiLoginManager::install + CuiCachedAvatarManager::install
    void installManagers();
    void removeManagers();
}

#endif
