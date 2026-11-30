// unit_conversation.cpp -- CuiConversationManager.
#include "NmTestSupport.h"

#include "Object.h"
#include "CachedNetworkId.h"
#include "Crc.h"
#include "CuiConversationManager.h"
#include "OutOfBandPackager.h"
#include "ProsePackage.h"
#include "Random.h"
#include "Transceiver.h"

#include <algorithm>

namespace nm
{
    namespace
    {
        template <typename Msg>
        struct Sink
        {
            MessageDispatch::Callback callback;
            std::vector<typename Msg::Payload> got;
            Sink() { callback.connect(*this, &Sink::on, static_cast<Msg *>(nullptr)); }
            void on(const typename Msg::Payload &p) { got.push_back(p); }
        };
        typedef CuiConversationManager CCM;
    }

    void testConversation()
    {
        std::printf("-- CuiConversationManager\n");
        installLocalization(std::map<std::string, std::map<std::string, std::string> >());
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);
        TestHost host;
        CuiManagersHost::setHost(&host);
        if (!Random::isInstalled())
            Random::install(4321);

        Sink<CCM::Messages::ConsoleOutput> console;
        Sink<CCM::Messages::ResponsesChanged> responsesChanged;
        Sink<CCM::Messages::TargetChanged> targetChanged;
        Sink<CCM::Messages::ConversationEnded> ended;

        CCM::resetForTest();
        CCM::install();
        CHECK(CCM::isInstalled() && host.log.size() == 1 && host.log[0] == "addActions", "install registers the six actions");
        CHECK(std::string(CCM::Messages::RESPONSES_CHANGED) == "CuiConversationManager::RESPONSES_CHANGED" && std::string(CCM::Messages::TARGET_CHANGED) == "CuiConversationManager::TARGET_CHANGED",
              "emitter message names");
        CHECK(!CCM::getTarget().isValid() && CCM::getResponses().empty() && CCM::getLastMessage().empty() && CCM::getAppearanceOverrideTemplateCrc() == 0, "initial state");

        // the action
        CHECK(!CCM::performAction("conversationResponse6") && !CCM::performAction("") && !CCM::performAction("conversationresponse1"), "unknown action ids are refused");
        host.player = true;
        CHECK(CCM::performAction("conversationResponse0") && CCM::performAction("conversationResponse5"), "the six action ids are accepted even without a target");
        CHECK(host.commands.empty(), "...but respond() refuses without a target");

        // ---- target ---------------------------------------------------------------------------------------------------------------------------------------------------
        host.log.clear();
        CCM::setTarget(NetworkId(77), 0x1234);
        CHECK(CCM::getTarget().getNetworkId() == NetworkId(77) && CCM::getAppearanceOverrideTemplateCrc() == 0x1234 && targetChanged.got.size() == 1 && targetChanged.got[0] &&
                  host.log.size() == 1 && host.log[0] == "clearBubbles:77",
              "setTarget: target, appearance crc, bubbles cleared, targetChanged emitted");
        host.log.clear();
        CCM::setTarget(NetworkId(77), 0x9999);
        CHECK(targetChanged.got.size() == 1 && host.log.empty() && CCM::getAppearanceOverrideTemplateCrc() == 0x1234, "the same target: nothing happens");
        host.playerCreature = true;
        host.seatType = 3;
        CCM::setTarget(NetworkId(88), 0);
        CHECK(targetChanged.got.size() == 2 && host.log.size() == 2 && host.log[1] == "action:spaceConversation", "a player in a ship seat opens the space conversation");
        host.seatType = 0;
        CCM::setTarget(NetworkId(77), 0);

        // ---- messages and responses -------------------------------------------------------------------------------------------------------------------------------
        host.log.clear();
        CCM::issueMessage(W("hello there"));
        CHECK(CCM::getLastMessage() == W("hello there") && host.log.size() == 1 && host.log[0] == "chat:box,nobubble", "issueMessage: last message, chat box only");
        UStr oob;
        ProsePackage pp;
        pp.stringId = StringId("ui", "one");
        OutOfBandPackager::pack(pp, 0, oob);
        UStr withOob = W("text");
        withOob.push_back(0);
        withOob += oob;
        CCM::issueMessage(withOob);
        CHECK(CCM::getLastMessage() == W("text\n[ui]:one"), "text\\0oob: the prose follows on a new line: [%s]", N(CCM::getLastMessage()).c_str());
        warnings().clear();
        CCM::setTarget(NetworkId::cms_invalid, 0);
        CCM::issueMessage(W("x"));
        CHECK(warned("invalid target in issueMessage"), "issueMessage warns without a target");
        CCM::setTarget(NetworkId(77), 0);

        CCM::StringVector responses;
        responses.push_back(W("first"));
        UStr second = W("second");
        second.push_back(0);
        second += oob;
        responses.push_back(second);
        responsesChanged.got.clear();
        console.got.clear();
        CCM::setResponses(responses);
        CHECK(CCM::getResponses().size() == 2 && CCM::getResponses()[0] == W("first") && CCM::getResponses()[1] == W("second\n[ui]:one"), "responses stored with the prose expanded");
        CHECK(responsesChanged.got.size() == 1 && responsesChanged.got[0], "responsesChanged emitted once");
        CHECK(console.got.size() == 1 && console.got[0] == W("0    first\n1    second\n[ui]:one\n"), "console listing: [%s]", console.got.empty() ? "-" : N(console.got[0]).c_str());
        CCM::StringVector copy;
        CCM::getResponses(copy);
        CHECK(copy == CCM::getResponses(), "getResponses(out)");

        // respond
        host.commands.clear();
        CHECK(!CCM::respond(NetworkId(5), 0), "wrong target id");
        CHECK(!CCM::respond(NetworkId(77), -1) && !CCM::respond(NetworkId(77), 2) && !CCM::respond(NetworkId(77), 99), "response index out of range");
        host.controller = false;
        CHECK(!CCM::respond(NetworkId(77), 0), "a player without a controller cannot respond");
        host.controller = true;
        host.player = false;
        CHECK(!CCM::respond(NetworkId(77), 0), "no player");
        host.player = true;
        CHECK(host.commands.empty(), "nothing was sent so far");
        responsesChanged.got.clear();
        CHECK(CCM::respond(NetworkId(77), 1), "a valid response");
        CHECK(host.commands.size() == 1 && !host.commands[0].byName && host.commands[0].hash == Crc::normalizeAndCalculate("npcConversationSelect") && host.commands[0].target == 0 &&
                  host.commands[0].params == W("1"),
              "npcConversationSelect with the index as text");
        CHECK(CCM::getResponses().empty() && responsesChanged.got.size() == 1, "the responses are wiped and the change is announced");
        CHECK(!CCM::respond(NetworkId(77), 0), "no responses left");

        // ---- stop / onServerStopConversing ---------------------------------------------------------------------------------------------------------------------------
        host.commands.clear();
        host.log.clear();
        ended.got.clear();
        // the player has not answered since the last message?  respond() set the flag; issueMessage clears it
        CCM::issueMessage(W("goodbye"));
        host.log.clear();
        CCM::onServerStopConversing(NetworkId(1000));
        CHECK(ended.got.empty() && CCM::getTarget().getNetworkId() == NetworkId(77), "an unrelated id is ignored");
        CCM::onServerStopConversing(NetworkId(77));
        CHECK(!CCM::getTarget().isValid() && ended.got.size() == 1 && host.log.size() == 2 && host.log[0] == "chat:nobox,bubble" && host.log[1] == "clearBubbles:0",
              "server stop: the last line goes to the bubble, the target is cleared, conversationEnded: [%s]", host.log.empty() ? "-" : host.log[0].c_str());

        // stop() while conversing (online)
        CCM::setTarget(NetworkId(77), 0);
        host.log.clear();
        host.commands.clear();
        ended.got.clear();
        CHECK(CCM::stop(), "stop returns true");
        CHECK(!CCM::getTarget().isValid() && ended.got.size() == 1, "target cleared, conversationEnded emitted");
        CHECK(host.commands.size() == 1 && host.commands[0].hash == Crc::normalizeAndCalculate("npcConversationStop") && host.commands[0].target == 0 && host.commands[0].params.empty(),
              "npcConversationStop sent");
        CHECK(!CCM::stop(), "without a target stop does nothing");
        // the server's late stop for the old target is still accepted (last target)
        host.log.clear();
        ended.got.clear();
        CCM::onServerStopConversing(NetworkId(77));
        CHECK(ended.got.size() == 1 && host.log.empty(), "a server stop for the last target ends the conversation again, without a chat line (the player ended it)");
        host.player = false;
        CCM::setTarget(NetworkId(5), 0);
        CHECK(!CCM::stop(), "stop needs a player");
        host.player = true;
        CCM::setTarget(NetworkId::cms_invalid, 0);

        // ---- start --------------------------------------------------------------------------------------------------------------------------------------------------------
        host.commands.clear();
        host.player = false;
        CCM::start(NetworkId(91));
        CHECK(host.commands.empty(), "start needs a player");
        host.player = true;
        CCM::start(NetworkId(91));
        CHECK(host.commands.size() == 1 && host.commands[0].hash == Crc::normalizeAndCalculate("npcConversationStart") && host.commands[0].target == 91 && host.commands[0].params == W("0 "),
              "npcConversationStart on the NPC with \"0 \"");
        // starting a second conversation while one is open stops the first
        CCM::setTarget(NetworkId(91), 0);
        host.commands.clear();
        CCM::start(NetworkId(92));
        CHECK(host.commands.size() == 2 && host.commands[0].hash == Crc::normalizeAndCalculate("npcConversationStop") && host.commands[1].hash == Crc::normalizeAndCalculate("npcConversationStart") &&
                  host.commands[1].target == 92,
              "an open conversation with another NPC is stopped first");
        CCM::setTarget(NetworkId::cms_invalid, 0);

        // ---- the offline (single player) conversation ----------------------------------------------------------------------------------------------------------------------
        host.offline = true;
        host.commands.clear();
        Random::setSeed(55);
        const int expected = Random::random() % 5 + 1;
        Random::setSeed(55);
        console.got.clear();
        CCM::start(NetworkId(93));
        CHECK(host.commands.empty() && CCM::getTarget().getNetworkId() == NetworkId(93) && CCM::getLastMessage() == W("This is my message"), "offline start: no command, the canned message");
        CHECK(static_cast<int>(CCM::getResponses().size()) == expected && !CCM::getResponses().empty() && CCM::getResponses()[0] == W("test 1 response 0"),
              "offline responses are \"test N response i\" (count %d from the random generator)", expected);
        CHECK(console.got.size() == 1, "...and listed");
        CHECK(CCM::respond(NetworkId(93), 0), "offline respond");
        CHECK(CCM::getLastMessage() == W("This is a response") && host.commands.empty() && !CCM::getResponses().empty() && CCM::getResponses()[0] == W("test 2 response 0"),
              "first offline response: the canned reply and new responses");
        ended.got.clear();
        CHECK(CCM::respond(NetworkId(93), 0), "offline respond again");
        CHECK(ended.got.size() == 1 && !CCM::getTarget().isValid() && CCM::getLastMessage().empty(), "the second offline response ends the conversation (setTarget wipes the last message)");
        CCM::start(NetworkId(94));
        CHECK(CCM::stop() && host.commands.empty() && !CCM::getTarget().isValid(), "offline stop sends nothing");
        host.offline = false;

        CCM::remove();
        CHECK(!CCM::isInstalled() && host.log.back() == "removeActions" && CCM::getResponses().empty() && CCM::getLastMessage().empty(), "remove");
        CuiManagersHost::setHost(nullptr);
        ProsePackageManagerClient::setHost(nullptr);
    }
}
