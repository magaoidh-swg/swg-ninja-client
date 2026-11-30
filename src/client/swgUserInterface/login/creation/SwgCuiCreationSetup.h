// SwgCuiCreationSetup.h -- registration of the character creation screens with CuiMediatorFactory and the install / remove of the creation helper.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREATIONSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREATIONSETUP_H

#include <cstdint>

class SwgCuiBiographyEdit;

namespace SwgCuiCreationSetup
{
    struct MediatorNames
    {
        static const char *const BiographyEdit;     // "WS_BiographyEdit"
        static const char *const AvatarCreation;    // "AvatarCreation"
        static const char *const AvatarCustomize;   // "AvatarCustomize"
        static const char *const AvatarLocation2;   // "AvatarLocation2"
        static const char *const AvatarSetupProf;   // "AvatarSetupProf"
        static const char *const AvatarSummary;     // "AvatarSummary"
    };

    // the Constructor<T> registrations of this package (the part of that belongs to it); an existing name keeps its constructor
    void installMediators();

    // the "editBiography" action: the editor window opened in the game workspace (CuiMediatorFactory::activateInWorkspace(name, 0, 1)) asks
    // for the biography of the player (SwgCuiBiographyEdit::requestBiography); null (nothing asked) when the factory has no such window or there is no game workspace
    SwgCuiBiographyEdit *openBiographyEdit(int64_t playerNetworkId);

    void installHelper();      // SwgCuiAvatarCreationHelper::install
    void removeHelper();       // SwgCuiAvatarCreationHelper::remove
}

#endif
