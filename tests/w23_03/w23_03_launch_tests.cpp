// w23_03_launch_tests.cpp -- GroupManager's second invitation (GroupSpaceLaunch, the dispatcher cases and the emit) replayed with
// synthetic controller messages and a scripted consent window.  Expectations come from the behaviour of the original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "GroupSpaceLaunch.h"
#include "NetworkId.h"
#include "PlayerMessageExternals.h"
#include "Transceiver.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace W2303Test;

void runLaunchTests();

namespace
{
    struct Script
    {
        std::vector<std::string> log;
        int nextConsentId = 11;
        bool inviterKnown = true;
        void (*answerCallback)(int, bool) = nullptr;
        Unicode::String lastText;
    };
    Script g_script;

    std::string idText(const NetworkId &id) { return std::to_string(static_cast<long long>(id.getValue())); }

    int scriptedAsk(const Unicode::String &text, void (*callback)(int, bool))
    {
        g_script.log.push_back("ask:" + N(text));
        g_script.answerCallback = callback;
        g_script.lastText = text;
        return g_script.nextConsentId++;
    }
    void scriptedDismiss(int id) { g_script.log.push_back("dismiss:" + std::to_string(id)); }
    Unicode::String scriptedFormat(const NetworkId &inviter, const Unicode::String &name) { return W("invite " + idText(inviter) + " from " + N(name)); }
    bool scriptedName(const NetworkId &inviter, Unicode::String &name)
    {
        if (!g_script.inviterKnown)
            return false;
        name = W("Pilot" + idText(inviter));
        return true;
    }
    void scriptedMessage() { g_script.log.push_back("cannot-be-passenger"); }
    void scriptedSend(const NetworkId &inviter, bool accepted) { g_script.log.push_back(std::string("send:") + idText(inviter) + (accepted ? ":yes" : ":no")); }

    void reset()
    {
        GroupSpaceLaunch::resetForTest();
        GroupSpaceLaunch::resetServices();
        GroupSpaceLaunch::Services &s = GroupSpaceLaunch::services();
        s.askConsent = &scriptedAsk;
        s.dismissConsent = &scriptedDismiss;
        s.formatInviteText = &scriptedFormat;
        s.getInviterName = &scriptedName;
        s.sendCannotBePassengerMessage = &scriptedMessage;
        s.sendResponse = &scriptedSend;
        g_script = Script();
    }

    std::string joined()
    {
        std::string out;
        for (size_t i = 0; i < g_script.log.size(); ++i)
            out += (i ? "," : "") + g_script.log[i];
        return out;
    }

    const NetworkId A(1001), B(1002), C(1003);

    // handleInviteToLaunchIntoSpace, the consent answer, the answer message
    void testInvitationAndAnswer()
    {
        std::printf("-- an invitation: the consent window, the answer\n");
        reset();
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), -1);
        CHECK(GroupSpaceLaunch::getPendingInviter() == NetworkId::cms_invalid);
        CHECK(GroupSpaceLaunch::getCurrentInviter() == NetworkId::cms_invalid);
        CHECK_EQ(GroupSpaceLaunch::getLaunchWindowCount(), 0);

        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(A);
        CHECK_EQ(joined(), std::string("ask:invite 1001 from Pilot1001"));
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), 11);
        CHECK(GroupSpaceLaunch::getPendingInviter() == A);
        CHECK(GroupSpaceLaunch::getCurrentInviter() == NetworkId::cms_invalid);

        // an answer with another consent id is not ours
        g_script.log.clear();
        GroupSpaceLaunch::onConsentAnswered(99, true);
        CHECK(g_script.log.empty());
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), 11);

        // accepted: the inviter becomes the current one, the answer goes out, the pending state is cleared
        GroupSpaceLaunch::onConsentAnswered(11, true);
        CHECK_EQ(joined(), std::string("send:1001:yes"));
        CHECK(GroupSpaceLaunch::getCurrentInviter() == A);
        CHECK(GroupSpaceLaunch::getPendingInviter() == NetworkId::cms_invalid);
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), -1);

        // a second invitation that is accepted: the first inviter is released with a refusal first
        g_script.log.clear();
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(B);
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), 12);
        g_script.log.clear();
        GroupSpaceLaunch::onConsentAnswered(12, true);
        CHECK_EQ(joined(), std::string("send:1001:no,send:1002:yes"));
        CHECK(GroupSpaceLaunch::getCurrentInviter() == B);

        // declined: nothing becomes current
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(C);
        g_script.log.clear();
        GroupSpaceLaunch::onConsentAnswered(GroupSpaceLaunch::getConsentId(), false);
        CHECK_EQ(joined(), std::string("send:1003:no"));
        CHECK(GroupSpaceLaunch::getCurrentInviter() == B);

        // an invitation while a consent window is open dismisses it first (the id stays in the static until the new window answers)
        reset();
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(A);
        g_script.log.clear();
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(B);
        CHECK_EQ(joined(), std::string("dismiss:11,ask:invite 1002 from Pilot1002"));
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), 12);
        CHECK(GroupSpaceLaunch::getPendingInviter() == B);

        // an inviter whose object does not exist: no window; the pending inviter is still stored, the id is unchanged
        reset();
        g_script.inviterKnown = false;
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(A);
        CHECK(g_script.log.empty());
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), -1);
        CHECK(GroupSpaceLaunch::getPendingInviter() == A);
    }

    // the launch window: opened, closed, and the refusals of a passenger that is already launching
    void testLaunchWindow()
    {
        std::printf("-- the launch window refuses passengers\n");
        reset();
        // current inviter A (accepted), pending consent B, then the launch window opens: both are refused, the consent is dismissed, one message
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(A);
        GroupSpaceLaunch::onConsentAnswered(GroupSpaceLaunch::getConsentId(), true);
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(B);
        g_script.log.clear();
        GroupSpaceLaunch::openedLaunchIntoSpaceUI();
        CHECK_EQ(joined(), std::string("send:1001:no,send:1002:no,dismiss:12,cannot-be-passenger"));
        CHECK_EQ(GroupSpaceLaunch::getLaunchWindowCount(), 1);
        CHECK(GroupSpaceLaunch::getCurrentInviter() == NetworkId::cms_invalid);
        CHECK(GroupSpaceLaunch::getPendingInviter() == NetworkId::cms_invalid);
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), -1);

        // opening a second window with nothing pending sends nothing
        g_script.log.clear();
        GroupSpaceLaunch::openedLaunchIntoSpaceUI();
        CHECK(g_script.log.empty());
        CHECK_EQ(GroupSpaceLaunch::getLaunchWindowCount(), 2);

        // an invitation while a window is open: refused, the message is printed, no consent window
        g_script.log.clear();
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(C);
        CHECK_EQ(joined(), std::string("send:1003:no,cannot-be-passenger"));
        CHECK_EQ(GroupSpaceLaunch::getConsentId(), -1);

        // a consent answered while a window is open (the window opened after the question): the answer is the message, not the reply
        GroupSpaceLaunch::closedLaunchIntoSpaceUI();
        GroupSpaceLaunch::closedLaunchIntoSpaceUI();
        CHECK_EQ(GroupSpaceLaunch::getLaunchWindowCount(), 0);
        reset();
        GroupSpaceLaunch::handleInviteToLaunchIntoSpace(A);
        const int id = GroupSpaceLaunch::getConsentId();
        GroupSpaceLaunch::openedLaunchIntoSpaceUI();               // dismisses and clears the consent: the late answer carries an id that is not ours any more
        g_script.log.clear();
        GroupSpaceLaunch::onConsentAnswered(id, true);
        CHECK(g_script.log.empty());
    }

    // the dispatcher cases: the controller messages 0x437 and 0x439
    struct Answer
    {
        std::vector<std::pair<int64_t, bool> > received;
        void onAnswer(const std::pair<NetworkId, bool> &payload) { received.push_back(std::make_pair(static_cast<int64_t>(payload.first.getValue()), payload.second)); }
    };

    void testControllerMessages()
    {
        std::printf("-- the controller messages 0x437 and 0x439\n");
        reset();
        MessageQueueWirePayload noPayload(0x437, std::shared_ptr<const ControllerMessageData>());

        // not our message ids
        CHECK(!GroupSpaceLaunch::handleControllerMessage(0x436, &noPayload));
        CHECK(!GroupSpaceLaunch::handleControllerMessage(0x438, &noPayload));
        CHECK(!GroupSpaceLaunch::handleControllerMessage(0x43a, nullptr));

        // 0x437 without the payload is consumed and does nothing
        CHECK(GroupSpaceLaunch::handleControllerMessage(0x437, &noPayload));
        CHECK(g_script.log.empty());
        CHECK(GroupSpaceLaunch::handleControllerMessage(0x437, nullptr));

        // 0x437 with the inviter's id opens the consent window
        std::shared_ptr<NetworkIdData> ask = std::make_shared<NetworkIdData>();
        ask->networkId = 5001;
        MessageQueueWirePayload askMessage(0x437, ask);
        CHECK(GroupSpaceLaunch::handleControllerMessage(0x437, &askMessage));
        CHECK_EQ(joined(), std::string("ask:invite 5001 from Pilot5001"));
        CHECK(GroupSpaceLaunch::getPendingInviter() == NetworkId(5001));

        // 0x439 relays the answer of a member we invited as the transceiver message
        std::shared_ptr<NetworkIdAndByteData> answer = std::make_shared<NetworkIdAndByteData>();
        answer->networkId = 777;
        answer->value = 1;
        MessageQueueWirePayload answerMessage(0x439, answer);
        Answer sink;
        MessageDispatch::Callback callback;
        callback.connect(sink, &Answer::onAnswer, static_cast<GroupSpaceLaunch::Messages::InvitationAnswered *>(nullptr));
        CHECK(GroupSpaceLaunch::handleControllerMessage(0x439, &answerMessage));
        CHECK_EQ(sink.received.size(), static_cast<size_t>(1));
        CHECK(sink.received.size() == 1 && sink.received[0].first == 777 && sink.received[0].second);
        answer->value = 0;
        CHECK(GroupSpaceLaunch::handleControllerMessage(0x439, &answerMessage));
        CHECK(sink.received.size() == 2 && sink.received[1].first == 777 && !sink.received[1].second);
        answer->value = 2;                                         // any non zero byte accepts
        GroupSpaceLaunch::handleControllerMessage(0x439, &answerMessage);
        CHECK(sink.received.size() == 3 && sink.received[2].second);
        GroupSpaceLaunch::handleControllerMessage(0x439, &noPayload);            // no payload: consumed, no emit
        CHECK_EQ(sink.received.size(), static_cast<size_t>(3));
    }

    // ---- install: chained in front of PlayerMessageExternals::hooks().spaceMessage -------------------------------------------------------------------------------------------------
    int g_previousCalls = 0;
    void previousHook(int, const MessageQueue::Data *) { ++g_previousCalls; }

    void testInstall()
    {
        std::printf("-- install / remove chain the space message hook\n");
        reset();
        GroupSpaceLaunch::remove();
        PlayerMessageExternals::hooks().spaceMessage = &previousHook;
        CHECK(!GroupSpaceLaunch::isInstalled());
        GroupSpaceLaunch::install();
        CHECK(GroupSpaceLaunch::isInstalled());
        GroupSpaceLaunch::install();                                // idempotent
        CHECK(PlayerMessageExternals::hooks().spaceMessage != &previousHook);

        std::shared_ptr<NetworkIdData> ask = std::make_shared<NetworkIdData>();
        ask->networkId = 6001;
        MessageQueueWirePayload askMessage(0x437, ask);
        PlayerMessageExternals::hooks().spaceMessage(0x437, &askMessage);
        CHECK_EQ(g_previousCalls, 0);                               // consumed by the launch handler
        CHECK(GroupSpaceLaunch::getPendingInviter() == NetworkId(6001));
        PlayerMessageExternals::hooks().spaceMessage(0x3f5, nullptr);
        CHECK_EQ(g_previousCalls, 1);                               // the other space messages still reach the previous hook

        GroupSpaceLaunch::remove();
        CHECK(PlayerMessageExternals::hooks().spaceMessage == &previousHook);
        CHECK(!GroupSpaceLaunch::isInstalled());
        PlayerMessageExternals::hooks().spaceMessage = nullptr;
    }
}

void runLaunchTests()
{
    testInvitationAndAnswer();
    testLaunchWindow();
    testControllerMessages();
    testInstall();
    GroupSpaceLaunch::resetServices();
    GroupSpaceLaunch::resetForTest();
}
