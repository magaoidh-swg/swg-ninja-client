// GroupSpaceLaunch.h -- the SECOND invitation of GroupManager: the invitation of a group member to launch into space as a passenger of the inviter's ship (the first
// invitation, to join a group, is GroupInviteManager).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_GROUPSPACELAUNCH_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_GROUPSPACELAUNCH_H

#include "MessageQueue.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <utility>

namespace GroupSpaceLaunch
{
    // PlayerCreatureController::Messages::GroupMemberInvitationToLaunchReceived: the identifier of the transceiver, its payload is (member, accepted)
    struct Messages
    {
        struct InvitationAnswered { typedef std::pair<NetworkId, bool> Payload; };
    };

    struct Services
    {
        // CuiConsentManager::askLocalConsent / dismissLocalConsentRequest
        int (*askConsent)(const Unicode::String &text, void (*callback)(int id, bool accepted));
        void (*dismissConsent)(int id);
        // ProsePackageManagerClient::appendTranslation of the prose "group_space_launch_invite" with the inviter's name (the object name of the inviter)
        Unicode::String (*formatInviteText)(const NetworkId &inviter, const Unicode::String &inviterName);
        // the name of the inviter object, or false when the object does not exist (NetworkIdManager::getObjectById)
        bool (*getInviterName)(const NetworkId &inviter, Unicode::String &name);
        // CuiSystemMessageManager::sendFakeSystemMessage of ClientStringIds::group_space_launch_cannot_be_passenger.localize
        void (*sendCannotBePassengerMessage)();
        // Controller::appendMessage on the controller of Game::getPlayer: controller message 0x438 (NetworkId + byte), flags SEND | RELIABLE | DEST_AUTH_SERVER (0x23)
        void (*sendResponse)(const NetworkId &inviter, bool accepted);
    };
    Services &services();
    void resetServices();

    void sendInvitationToLaunchIntoSpaceResponse(const NetworkId &inviter, bool accepted);
    void onConsentAnswered(int consentId, bool accepted);
    void handleInviteToLaunchIntoSpace(const NetworkId &inviter);
    void openedLaunchIntoSpaceUI();
    void closedLaunchIntoSpaceUI();

    // PlayerCreatureController::handleMessage, messages 0x437 and 0x439: the controller messages of the launch invitation.  `data` is the message queue data
    // (a MessageQueueWirePayload); returns true when the message id was one of the two.  Chain it in front of PlayerMessageExternals::hooks().spaceMessage.
    bool handleControllerMessage(int message, const MessageQueue::Data *data);

    // the Transceiver emit
    void emitInvitationAnswered(const NetworkId &member, bool accepted);

    // installs handleControllerMessage into PlayerMessageExternals::hooks().spaceMessage (the previous hook keeps the other space messages).  Idempotent.
    void install();
    void remove();
    bool isInstalled();

    // state
    int getConsentId();
    const NetworkId &getPendingInviter();
    const NetworkId &getCurrentInviter();
    int getLaunchWindowCount();
    void resetForTest();
}

#endif
