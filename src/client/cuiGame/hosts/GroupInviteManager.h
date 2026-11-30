// GroupInviteManager.h -- the group invitation part of the original's GroupManager: what the client does when the server sets the group inviter of the
// player's creature, and what /join and /decline (CommandCppFuncs) do about it.
//
#ifndef SWG_CLIENT_CUIGAME_HOSTS_GROUPINVITEMANAGER_H
#define SWG_CLIENT_CUIGAME_HOSTS_GROUPINVITEMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

class CreatureObject;

namespace GroupInviteManager
{
    typedef void (*ConsentCallback)(int id, bool accepted);

    struct Services
    {
        // CuiConsentManager::askLocalConsent(text, callback): a yes / no window; returns its id.  Default: CuiConsentManager::askLocalConsent.
        int (*createConsentRequest)(const Unicode::String &text, ConsentCallback callback);
        // CuiConsentManager::dismissLocalConsentRequest(id).  Default: CuiConsentManager::dismissLocalConsentRequest.
        void (*closeConsent)(int id);
    };
    Services &services();
    void resetServices();

    void install();            // CreatureBuildingExternals::hooks().groupInviterChanged
    void remove();
    bool isInstalled();

    void onGroupInviterChanged(CreatureObject &creature);
    void onConsentAnswered(int id, bool accepted);
    void handleInviteResponse(bool accepted);

    int getPendingConsentId();
    const NetworkId &getPendingInviter();
    void resetForTest();
}

#endif
