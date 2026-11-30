// GroupInviteManager.cpp -- see GroupInviteManager.h.
#include "GroupInviteManager.h"

#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientStringIds.h"
#include "Crc.h"
#include "CreatureBuildingExternals.h"
#include "CreatureObject.h"
#include "CuiConsentManager.h"
#include "CuiPreferences.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"

namespace
{
    int s_consentId = -1;
    NetworkId s_inviter;
    bool s_installed = false;

    // the consent window is CuiConsentManager (askLocalConsent, dismissLocalConsentRequest); the seams stay for the tests
    int defaultCreateConsentRequest(const Unicode::String &text, GroupInviteManager::ConsentCallback callback) { return CuiConsentManager::askLocalConsent(text, callback); }
    void defaultCloseConsent(int id) { CuiConsentManager::dismissLocalConsentRequest(id); }

    GroupInviteManager::Services makeDefaults()
    {
        GroupInviteManager::Services s;
        s.createConsentRequest = &defaultCreateConsentRequest;
        s.closeConsent = &defaultCloseConsent;
        return s;
    }
    GroupInviteManager::Services &storage()
    {
        static GroupInviteManager::Services s_services = makeDefaults();
        return s_services;
    }

    void queueServerCommand(const char *name)
    {
        ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate(name), NetworkId::cms_invalid, Unicode::String());
    }
}

GroupInviteManager::Services &GroupInviteManager::services() { return storage(); }
void GroupInviteManager::resetServices() { storage() = makeDefaults(); }

void GroupInviteManager::install()
{
    CreatureBuildingExternals::hooks().groupInviterChanged = &onGroupInviterChanged;
    s_installed = true;
}

void GroupInviteManager::remove()
{
    if (CreatureBuildingExternals::hooks().groupInviterChanged == &onGroupInviterChanged)
        CreatureBuildingExternals::hooks().groupInviterChanged = CreatureBuildingExternals::Hooks().groupInviterChanged;
    s_installed = false;
}

bool GroupInviteManager::isInstalled() { return s_installed && CreatureBuildingExternals::hooks().groupInviterChanged == &onGroupInviterChanged; }

int GroupInviteManager::getPendingConsentId() { return s_consentId; }
const NetworkId &GroupInviteManager::getPendingInviter() { return s_inviter; }

void GroupInviteManager::resetForTest()
{
    s_consentId = -1;
    s_inviter = NetworkId::cms_invalid;
}

void GroupInviteManager::onGroupInviterChanged(CreatureObject &creature)
{
    if (&creature != ClientObjectExternals::hooks().getPlayer())                // Game::getPlayer
        return;
    const CreatureObject::NetworkIdPair &pair = creature.getGroupInviter();     // 0x7f0, or +0x7f8 with the space interface
    const NetworkId &inviter = Game::isSpace() ? pair.second : pair.first;                // the space flag
    if (inviter.getValue() == 0)
        return;
    Object *const inviterObject = NetworkIdManager::getObjectById(inviter);
    ClientObject *const inviterClient = dynamic_cast<ClientObject *>(inviterObject);

    if (CuiPreferences::getAutoInviteReject())
    {
        if (!inviterClient)
            CuiSystemMessageManager::sendFakeSystemMessage(ClientStringIds::group_auto_invite_reject().localize(), false);
        else
        {
            Unicode::String text;
            CuiStringVariablesManager::process(ClientStringIds::group_auto_invite_reject_prose(), Unicode::String(), inviterClient->getLocalizedName(), Unicode::String(), text);
            CuiSystemMessageManager::sendFakeSystemMessage(text, false);
        }
        queueServerCommand("decline");
        return;
    }

    if (s_consentId != -1)
        services().closeConsent(s_consentId);
    s_inviter = inviter;
    ProsePackage prose(false);
    prose.stringId = ClientStringIds::group_invite();                           // "client", "group_invite"
    prose.target.id = inviter;
    if (inviterClient)
        prose.target.str = inviterClient->getObjectName();
    Unicode::String text;
    ProsePackageManagerClient::appendTranslation(prose, text);
    s_consentId = services().createConsentRequest(text, &onConsentAnswered);
}

void GroupInviteManager::onConsentAnswered(int id, bool accepted)
{
    if (id != s_consentId)
        return;
    s_inviter = NetworkId::cms_invalid;
    s_consentId = -1;
    queueServerCommand(accepted ? "join" : "decline");
}

void GroupInviteManager::handleInviteResponse(bool)
{
    if (s_consentId != -1)
    {
        services().closeConsent(s_consentId);
        s_consentId = -1;
        s_inviter = NetworkId::cms_invalid;
    }
}
