// GroupSpaceLaunch.cpp -- see GroupSpaceLaunch.h.
#include "GroupSpaceLaunch.h"

#include "ClientObject.h"
#include "ClientStringIds.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "CreatureObject.h"
#include "CuiConsentManager.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"
#include "GameNetwork.h"
#include "MessageQueue.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "PlayerMessageExternals.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "Transceiver.h"

#include <memory>

namespace
{
    int s_consentId = -1;
    NetworkId s_pendingInviter;                     // the inviter of the open consent window
    NetworkId s_currentInviter;                     // the inviter that was accepted
    int s_launchWindowCount = 0;
    bool s_installed = false;
    void (*s_previousSpaceMessage)(int, const MessageQueue::Data *) = nullptr;

    typedef MessageDispatch::Transceiver<const GroupSpaceLaunch::Messages::InvitationAnswered::Payload &, GroupSpaceLaunch::Messages::InvitationAnswered> InvitationAnsweredTransceiver;

    int defaultAskConsent(const Unicode::String &text, void (*callback)(int, bool)) { return CuiConsentManager::askLocalConsent(text, callback); }
    void defaultDismissConsent(int id) { CuiConsentManager::dismissLocalConsentRequest(id); }

    bool defaultGetInviterName(const NetworkId &inviter, Unicode::String &name)
    {
        Object *const object = NetworkIdManager::getObjectById(inviter);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject)
            return false;
        name = clientObject->getObjectName();
        return true;
    }

    Unicode::String defaultFormatInviteText(const NetworkId &inviter, const Unicode::String &inviterName)
    {
        ProsePackage prose(false);
        prose.stringId = ClientStringIds::group_space_launch_invite();
        prose.target.id = inviter;
        prose.target.str = inviterName;
        Unicode::String text;
        ProsePackageManagerClient::appendTranslation(prose, text);
        return text;
    }

    void defaultSendCannotBePassengerMessage()
    {
        CuiSystemMessageManager::sendFakeSystemMessage(ClientStringIds::group_space_launch_cannot_be_passenger().localize(), false);
    }

    void defaultSendResponse(const NetworkId &inviter, bool accepted)
    {
        CreatureObject *const player = Game::getPlayerCreature();                              // the controller is at +0x2c
        if (!player || !player->getController() || !GameNetwork::isInstalled())
            return;
        NetworkIdAndByteData *const payload = new NetworkIdAndByteData;                        // id 0x438: MessageQueueGenericValueType<pair<NetworkId, bool>>
        payload->networkId = inviter.getValue();
        payload->value = accepted ? 1 : 0;
        const ObjControllerMessage wire(0x23, player->getNetworkId().getValue(), std::shared_ptr<ControllerMessageData>(payload));   // SEND | RELIABLE | DEST_AUTH_SERVER
        GameNetwork::send(wire, true);                                                         // Controller::appendMessage(0x438, 0.0, data, 0x23)
    }

    GroupSpaceLaunch::Services makeDefaults()
    {
        GroupSpaceLaunch::Services s;
        s.askConsent = &defaultAskConsent;
        s.dismissConsent = &defaultDismissConsent;
        s.formatInviteText = &defaultFormatInviteText;
        s.getInviterName = &defaultGetInviterName;
        s.sendCannotBePassengerMessage = &defaultSendCannotBePassengerMessage;
        s.sendResponse = &defaultSendResponse;
        return s;
    }

    GroupSpaceLaunch::Services &storage()
    {
        static GroupSpaceLaunch::Services s_services = makeDefaults();
        return s_services;
    }

    bool isValid(const NetworkId &id) { return id.getValue() != 0; }

    void spaceMessageHook(int message, const MessageQueue::Data *data)
    {
        if (GroupSpaceLaunch::handleControllerMessage(message, data))
            return;
        if (s_previousSpaceMessage)
            s_previousSpaceMessage(message, data);
    }
}

GroupSpaceLaunch::Services &GroupSpaceLaunch::services() { return storage(); }
void GroupSpaceLaunch::resetServices() { storage() = makeDefaults(); }

void GroupSpaceLaunch::sendInvitationToLaunchIntoSpaceResponse(const NetworkId &inviter, bool accepted)
{
    services().sendResponse(inviter, accepted);
}

void GroupSpaceLaunch::onConsentAnswered(int consentId, bool accepted)
{
    if (consentId != s_consentId)
        return;
    if (accepted)
    {
        if (isValid(s_currentInviter))
            sendInvitationToLaunchIntoSpaceResponse(s_currentInviter, false);
        s_currentInviter = s_pendingInviter;
    }
    if (s_launchWindowCount == 0)
        sendInvitationToLaunchIntoSpaceResponse(s_pendingInviter, accepted);
    else
        services().sendCannotBePassengerMessage();
    s_pendingInviter = NetworkId::cms_invalid;
    s_consentId = -1;
}

void GroupSpaceLaunch::handleInviteToLaunchIntoSpace(const NetworkId &inviter)
{
    if (s_consentId != -1)
        services().dismissConsent(s_consentId);                                                // the id stays, as in the image
    if (s_launchWindowCount == 0)
    {
        s_pendingInviter = inviter;
        Unicode::String inviterName;
        if (services().getInviterName(inviter, inviterName))
        {
            const Unicode::String text = services().formatInviteText(inviter, inviterName);   // through a ProsePackage
            s_consentId = services().askConsent(text, &onConsentAnswered);
        }
    }
    else
    {
        if (isValid(s_currentInviter))
            sendInvitationToLaunchIntoSpaceResponse(s_currentInviter, false);
        sendInvitationToLaunchIntoSpaceResponse(inviter, false);
        services().sendCannotBePassengerMessage();
    }
}

void GroupSpaceLaunch::openedLaunchIntoSpaceUI()
{
    ++s_launchWindowCount;
    bool message = false;
    if (isValid(s_currentInviter))
    {
        sendInvitationToLaunchIntoSpaceResponse(s_currentInviter, false);
        message = true;
    }
    if (isValid(s_pendingInviter))
    {
        sendInvitationToLaunchIntoSpaceResponse(s_pendingInviter, false);
        if (s_consentId != -1)
            services().dismissConsent(s_consentId);
        message = true;
    }
    if (message)
        services().sendCannotBePassengerMessage();
    s_currentInviter = NetworkId::cms_invalid;
    s_pendingInviter = NetworkId::cms_invalid;
    s_consentId = -1;
}

void GroupSpaceLaunch::closedLaunchIntoSpaceUI()
{
    --s_launchWindowCount;
}

void GroupSpaceLaunch::emitInvitationAnswered(const NetworkId &member, bool accepted)
{
    InvitationAnsweredTransceiver emitter;
    const Messages::InvitationAnswered::Payload payload(member, accepted);
    emitter.emitMessage(payload);
}

bool GroupSpaceLaunch::handleControllerMessage(int message, const MessageQueue::Data *data)
{
    switch (message)
    {
    case 0x437:      // AskGroupMemberToLaunchIntoSpace ->(payload + 8)
        if (const NetworkIdData *const ask = MessageQueueWirePayload::payloadOf<NetworkIdData>(data))
            handleInviteToLaunchIntoSpace(NetworkId(ask->networkId));
        return true;
    case 0x439:      // RelayGroupMemberInvitationToLaunchAnswer -> the transceiver emit(payload + 8)
        if (const NetworkIdAndByteData *const answer = MessageQueueWirePayload::payloadOf<NetworkIdAndByteData>(data))
            emitInvitationAnswered(NetworkId(answer->networkId), answer->value != 0);
        return true;
    default:
        return false;
    }
}

void GroupSpaceLaunch::install()
{
    if (s_installed)
        return;
    s_previousSpaceMessage = PlayerMessageExternals::hooks().spaceMessage;
    PlayerMessageExternals::hooks().spaceMessage = &spaceMessageHook;
    s_installed = true;
}

void GroupSpaceLaunch::remove()
{
    if (s_installed && PlayerMessageExternals::hooks().spaceMessage == &spaceMessageHook)
        PlayerMessageExternals::hooks().spaceMessage = s_previousSpaceMessage;
    s_previousSpaceMessage = nullptr;
    s_installed = false;
}

bool GroupSpaceLaunch::isInstalled() { return s_installed && PlayerMessageExternals::hooks().spaceMessage == &spaceMessageHook; }

int GroupSpaceLaunch::getConsentId() { return s_consentId; }
const NetworkId &GroupSpaceLaunch::getPendingInviter() { return s_pendingInviter; }
const NetworkId &GroupSpaceLaunch::getCurrentInviter() { return s_currentInviter; }
int GroupSpaceLaunch::getLaunchWindowCount() { return s_launchWindowCount; }

void GroupSpaceLaunch::resetForTest()
{
    s_consentId = -1;
    s_pendingInviter = NetworkId::cms_invalid;
    s_currentInviter = NetworkId::cms_invalid;
    s_launchWindowCount = 0;
}
