// chatsystem_unit_test.cpp -- instant messages and the chat listener: behaviour with known answers
// on synthetic messages.  The chat library leaves (avatar id parsing, prose) are
// deterministic stubs of the recording host, the localization is a memory string table where every id reads "T:<name>".
#include "ChatTestSupport.h"

#include "ChatMessages.h"
#include "Command.h"
#include "CommandCppFuncs.h"
#include "CuiChatBindings.h"
#include "CuiChatRoomManagerListener.h"
#include "CuiInstantMessageManager.h"
#include "CuiManagerManager.h"
#include "CuiSounds.h"
#include "CuiStringIdsInstantMessage.h"
#include "Emitter.h"
#include "GameMessages.h"
#include "PerThreadData.h"
#include "Receiver.h"
#include "Transceiver.h"

#include <cstdio>

namespace ct { void testRoomListener(); void testTables(); }
using namespace ct;
typedef CuiInstantMessageManager CIMM;

namespace
{
    struct ReceivedSink
    {
        MessageDispatch::Callback callback;
        std::vector<CIMM::MessageElement> got;
        ReceivedSink() { callback.connect(*this, &ReceivedSink::on, static_cast<CIMM::Messages::MessageReceived *>(nullptr)); }
        void on(const CIMM::MessageElement &e) { got.push_back(e); }
    };
    struct FailedSink
    {
        MessageDispatch::Callback callback;
        std::vector<UStr> got;
        FailedSink() { callback.connect(*this, &FailedSink::on, static_cast<CIMM::Messages::MessageFailed *>(nullptr)); }
        void on(const UStr &s) { got.push_back(s); }
    };

    TestHost *g_host = nullptr;
    AfkHost *g_afk = nullptr;

    void freshState()
    {
        CIMM::resetForTest();
        g_host->sent.clear();
        g_host->sounds.clear();
        g_host->chat.clear();
        g_host->singlePlayer = false;
        g_host->elapsed = 1000.0f;
        g_host->player = true;
        g_host->ttellTarget = CuiChatSystemHost::TTT_noPlayerCreature;
        g_afk->away = false;
        CommunityManager::resetForTest();
        CommunityManager::setIgnoreList(CommunityManager::UnicodeStringSet());
    }

    void deliver(const GameNetworkMessage &message)
    {
        const GameMessageEnvelope envelope(message);
        MessageDispatch::Emitter emitter;
        CIMM::getReceiver()->receiveMessage(emitter, envelope);
    }

    ChatAvatarId avatar(const std::string &name)
    {
        ChatAvatarId id;
        id.game = "SWG";
        id.galaxy = "gal";
        id.name = name;
        return id;
    }

    // ---- 1. tell ------------------------------------------------------------------------------------------------------------------------------------------
    void testTell()
    {
        std::printf("-- tell\n");
        freshState();
        UStr result;
        CT_CHECK(CIMM::tell(W("Bob hello world"), result), "tell to one name succeeds");
        CT_CHECK(result.empty(), "one target gives no result text, got [%s]", N(result).c_str());
        CT_CHECK(g_host->sent.size() == 1, "one message is sent");
        if (g_host->sent.size() == 1)
        {
            const ChatInstantMessageToCharacter msg = parse<ChatInstantMessageToCharacter>(g_host->sent[0]);
            CT_CHECK(msg.getTo().name == "bob" && msg.getTo().galaxy == "gal" && msg.getTo().game == "SWG", "target avatar");
            CT_CHECK(msg.getMessage() == W("hello world"), "the message is everything after the first white space");
            CT_CHECK(msg.getOutOfBand().empty(), "no out of band");
            CT_CHECK(msg.getSequence() == 1, "first sequence id is 1");
            CT_CHECK(g_host->sent[0].reliable, "reliable");
        }
        CT_CHECK(CIMM::getOutgoingForTest().avatarId.name == "bob" && CIMM::getOutgoingForTest().message == W("hello world"), "LastMessage::outgoing is updated");
        CT_CHECK(CIMM::getMessageInfoCountForTest() == 1 && CIMM::hasMessageInfoForTest(1), "the sent tell waits for its answer");

        // several targets: every one gets the message, "messages sent" is reported
        freshState();
        result.clear();
        CT_CHECK(CIMM::tell(W("bob,alice hi"), result), "two targets succeed");
        CT_CHECK(g_host->sent.size() == 2, "two messages sent");
        CT_CHECK(N(result) == "T:im_messages_sent", "messages sent text [%s]", N(result).c_str());
        if (g_host->sent.size() == 2)
        {
            CT_CHECK(parse<ChatInstantMessageToCharacter>(g_host->sent[0]).getTo().name == "bob" && parse<ChatInstantMessageToCharacter>(g_host->sent[1]).getTo().name == "alice", "targets in order");
            CT_CHECK(parse<ChatInstantMessageToCharacter>(g_host->sent[1]).getSequence() == 2, "second sequence id");
        }
        CT_CHECK(CIMM::getOutgoingForTest().avatarId.name == "alice", "the last target is remembered for /retell");

        // the same target twice: the duplicate is discarded with a prose line and a new line
        freshState();
        result.clear();
        CT_CHECK(CIMM::tell(W("bob,BOB hi"), result), "duplicate targets still succeed");
        CT_CHECK(g_host->sent.size() == 1, "the duplicate is not sent");
        CT_CHECK(N(result) == "{im_message_dupe_discarded_prose|bob}\nT:im_messages_sent", "duplicate text [%s]", N(result).c_str());

        // errors
        freshState();
        result.clear();
        CT_CHECK(!CIMM::tell(W(""), result) && N(result) == "T:im_tell_usage", "empty line: usage [%s]", N(result).c_str());
        result.clear();
        CT_CHECK(!CIMM::tell(W("bad!name hi"), result) && N(result) == "T:im_bad_target_format", "bad target [%s]", N(result).c_str());
        result.clear();
        CT_CHECK(!CIMM::tell(W("bob"), result) && N(result) == "T:im_no_message", "no message [%s]", N(result).c_str());
        result.clear();
        CT_CHECK(!CIMM::tell(W("bob "), result) && N(result) == "T:im_no_message", "empty message [%s]", N(result).c_str());
        result.clear();
        CT_CHECK(!CIMM::tell(W(",, hi"), result) && N(result) == "T:im_no_targets", "no targets [%s]", N(result).c_str());
        CT_CHECK(g_host->sent.empty(), "nothing was sent by the failing lines");
        CT_CHECK(CIMM::getMessageInfoCountForTest() == 0 && CIMM::getLastSequenceIdForTest() == 0, "no bookkeeping for the failing lines");

        // result text is appended, not replaced
        freshState();
        result = W("before:");
        CIMM::tell(W(""), result);
        CT_CHECK(N(result) == "before:T:im_tell_usage", "results are appended [%s]", N(result).c_str());
    }

    // ---- 2. reply / retell ----------------------------------------------------------------------------------------------------------------------------------
    void testReplyRetell()
    {
        std::printf("-- reply / retell\n");
        freshState();
        UStr result;
        CT_CHECK(!CIMM::reply(W("hello"), result) && N(result) == "T:im_no_reply_target", "reply without a tell received [%s]", N(result).c_str());
        result.clear();
        CT_CHECK(!CIMM::retell(W("hello"), result) && N(result) == "T:im_no_retell_target", "retell without a tell sent [%s]", N(result).c_str());

        // a tell arrives: reply goes to the sender, as a reply (the outgoing target does not change)
        CIMM::receiveMessage(avatar("carol"), W("hi there"));
        CT_CHECK(CIMM::getLastChatId().name == "carol", "getLastChatId is the sender of the last tell");
        result.clear();
        CT_CHECK(CIMM::reply(W("  yo  "), result), "reply succeeds");
        CT_CHECK(result.empty(), "reply gives no text");
        CT_CHECK(g_host->sent.size() == 1, "one message sent");
        if (!g_host->sent.empty())
        {
            const ChatInstantMessageToCharacter msg = parse<ChatInstantMessageToCharacter>(g_host->sent[0]);
            CT_CHECK(msg.getTo().name == "carol" && msg.getMessage() == W("yo"), "the reply is trimmed and goes to the sender");
        }
        CT_CHECK(CIMM::getOutgoingForTest().avatarId.name.empty(), "a reply does not change the retell target");

        // retell goes to the last target of a tell
        result.clear();
        CIMM::tell(W("bob first"), result);
        g_host->sent.clear();
        result.clear();
        CT_CHECK(CIMM::retell(W("again"), result), "retell succeeds");
        CT_CHECK(g_host->sent.size() == 1 && parse<ChatInstantMessageToCharacter>(g_host->sent[0]).getTo().name == "bob" && parse<ChatInstantMessageToCharacter>(g_host->sent[0]).getMessage() == W("again"), "retell target and text");
        CT_CHECK(CIMM::getOutgoingForTest().message == W("first"), "a retell does not change the remembered message");

        // an empty message: "no message"; a white space only message is NOT empty (the trim returns all white space input unchanged)
        g_host->sent.clear();
        result.clear();
        CT_CHECK(!CIMM::reply(W(""), result) && N(result) == "T:im_no_message", "empty reply [%s]", N(result).c_str());
        CT_CHECK(g_host->sent.empty(), "nothing sent");
        result.clear();
        CT_CHECK(CIMM::reply(W("   "), result), "a white space reply is sent as it is (getTrim quirk)");
        CT_CHECK(g_host->sent.size() == 1 && parse<ChatInstantMessageToCharacter>(g_host->sent[0]).getMessage() == W("   "), "unchanged white space");
    }

    // ---- 3. targeted tell --------------------------------------------------------------------------------------------------------------------------------------
    void testTargetedTell()
    {
        std::printf("-- targeted tell\n");
        freshState();
        UStr result;
        g_host->ttellTarget = CuiChatSystemHost::TTT_noPlayerCreature;
        CT_CHECK(!CIMM::targetedTell(W("hi"), result) && result.empty(), "no player creature: false, no text");
        g_host->ttellTarget = CuiChatSystemHost::TTT_notAPlayer;
        CT_CHECK(!CIMM::targetedTell(W("hi"), result) && N(result) == "T:im_ttell_no_target", "no player target [%s]", N(result).c_str());
        g_host->ttellTarget = CuiChatSystemHost::TTT_player;
        g_host->ttellName = W("Luke Skywalker");
        result.clear();
        CT_CHECK(!CIMM::targetedTell(W(""), result) && N(result) == "T:im_no_message", "empty message [%s]", N(result).c_str());
        result.clear();
        CT_CHECK(CIMM::targetedTell(W("  may the force  "), result), "targeted tell succeeds");
        CT_CHECK(g_host->sent.size() == 1, "one message");
        if (!g_host->sent.empty())
        {
            const ChatInstantMessageToCharacter msg = parse<ChatInstantMessageToCharacter>(g_host->sent[0]);
            CT_CHECK(msg.getTo().name == "luke" && msg.getMessage() == W("may the force"), "first name of the target, trimmed text");
        }
        CT_CHECK(CIMM::getOutgoingForTest().avatarId.name == "luke", "ttell is not a reply: it sets the retell target");
        g_host->ttellName = W("");
        g_host->sent.clear();
        result.clear();
        CT_CHECK(!CIMM::targetedTell(W("hi"), result) && g_host->sent.empty(), "a target without a name fails silently");
    }

    // ---- 4. the answers of the chat server ------------------------------------------------------------------------------------------------------------------------
    void testAnswers()
    {
        std::printf("-- ChatOnSendInstantMessage\n");
        freshState();
        CIMM::install();
        CT_CHECK(CIMM::isInstalled() && CIMM::getReceiver() != nullptr, "installed");
        FailedSink sink;
        UStr result;

        struct Case { uint32_t code; bool reply; const char *expected; };
        const Case cases[] = {
            { 0, false, "{im_success_prose|bob|msg}" },
            { 0, true, "{im_success_reply_prose|bob|msg}" },
            { 4, false, "{im_recipient_offline_prose|bob}" },
            { 9, false, "{im_recipient_ignored_prose|bob}" },
            { 0x10, false, "{im_failed_insufficient_privs_prose|bob}" },
            { 5, false, "{im_failed_unknown_prose|bob}" },
            { 0x17, true, "{im_failed_unknown_prose|bob}" },
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            sink.got.clear();
            CIMM::sendMessageToCharacter(avatar("bob"), W("msg"), UStr(), cases[i].reply);
            const uint32_t seq = CIMM::getLastSequenceIdForTest();
            CT_CHECK(CIMM::hasMessageInfoForTest(seq), "case %u waits", static_cast<unsigned>(i));
            deliver(ChatOnSendInstantMessage(cases[i].code, seq));
            CT_CHECK(sink.got.size() == 1 && N(sink.got[0]) == cases[i].expected, "case %u (result %u): [%s]", static_cast<unsigned>(i), cases[i].code, sink.got.empty() ? "" : N(sink.got[0]).c_str());
            CT_CHECK(!CIMM::hasMessageInfoForTest(seq), "case %u: the entry is erased", static_cast<unsigned>(i));
        }

        // an answer for a tell this client does not know: "UKNOWN" prose, nothing erased
        CIMM::sendMessageToCharacter(avatar("bob"), W("msg"), UStr(), false);
        sink.got.clear();
        deliver(ChatOnSendInstantMessage(0, 99));
        CT_CHECK(sink.got.size() == 1 && N(sink.got[0]).find("{im_failed_unknown_prose|") == 0, "unknown sequence text [%s]", sink.got.empty() ? "" : N(sink.got[0]).c_str());
        CT_CHECK(CIMM::getMessageInfoCountForTest() == 1, "the waiting entry stays");

        // a ChatInstantMessageToClient reaches receiveMessage
        ReceivedSink received;
        deliver(ChatInstantMessageToClient(avatar("dave"), W("hello you"), UStr()));
        CT_CHECK(received.got.size() == 1 && received.got[0].avatarId.name == "dave" && received.got[0].message == W("hello you"), "tell from the server is emitted");
        CT_CHECK(CIMM::getLastChatId().name == "dave", "and remembered");

        CIMM::remove();
        CT_CHECK(!CIMM::isInstalled() && CIMM::getReceiver() == nullptr, "removed");
    }

    // ---- 5. receiving ----------------------------------------------------------------------------------------------------------------------------------------------
    void testReceive()
    {
        std::printf("-- receiveMessage\n");
        freshState();
        ReceivedSink received;
        CIMM::receiveMessage(avatar("erin"), W("psst"));
        CT_CHECK(received.got.size() == 1 && received.got[0].avatarId.name == "erin" && received.got[0].message == W("psst"), "emitted");
        CT_CHECK(g_host->sounds.size() == 1 && g_host->sounds[0] == CuiSounds::incoming_im(), "the incoming_im sound is played");
        CT_CHECK(g_host->sent.empty(), "not away: no auto response");

        // ignored senders are dropped before anything happens
        freshState();
        CommunityManager::UnicodeStringSet ignored;
        ignored.insert(W("Spammer"));
        CommunityManager::setIgnoreList(ignored);
        ReceivedSink received2;
        CIMM::receiveMessage(avatar("spammer"), W("buy gold"));
        CT_CHECK(received2.got.empty() && g_host->sounds.empty() && CIMM::getLastChatId().name.empty(), "ignored sender: nothing");

        // away from the keyboard: one automatic response, unless the tell is an auto response itself
        freshState();
        g_afk->away = true;
        AwayFromKeyBoardManager::resetForTest();
        CIMM::receiveMessage(avatar("frank"), W("are you there"));
        CT_CHECK(g_host->sent.size() == 1, "one auto response");
        if (!g_host->sent.empty())
        {
            const ChatInstantMessageToCharacter msg = parse<ChatInstantMessageToCharacter>(g_host->sent[0]);
            const UStr expected = AwayFromKeyBoardManager::getAutomaticResponseMessagePrefix() + AwayFromKeyBoardManager::getAutomaticResponseMessage();
            CT_CHECK(msg.getTo().name == "frank" && msg.getMessage() == expected, "response = prefix + message");
        }
        CT_CHECK(CIMM::getOutgoingForTest().avatarId.name == "frank", "the auto response is an ordinary tell: it sets the retell target");
        g_host->sent.clear();
        const UStr prefix = CuiStringIdsAwayFromKeyBoard::away_from_keyboard_automatic_response_prefix().localize();
        CIMM::receiveMessage(avatar("gina"), prefix + W(" gone fishing"));
        CT_CHECK(g_host->sent.empty(), "no answer to an auto response");
        g_afk->away = false;
    }

    // ---- 6. bookkeeping --------------------------------------------------------------------------------------------------------------------------------------------
    void testBookkeeping()
    {
        std::printf("-- expiry / single player\n");
        freshState();
        g_host->elapsed = 100.0f;
        CIMM::sendMessageToCharacter(avatar("bob"), W("one"), UStr(), false);
        CT_CHECK(CIMM::getMessageInfoCountForTest() == 1, "one waiting");
        g_host->elapsed = 100.0f + 60000.0f;
        CIMM::sendMessageToCharacter(avatar("bob"), W("two"), UStr(), false);
        CT_CHECK(CIMM::getMessageInfoCountForTest() == 2, "exactly at the limit: still kept");
        g_host->elapsed = 100.0f + 60001.0f;
        CIMM::sendMessageToCharacter(avatar("bob"), W("three"), UStr(), false);
        CT_CHECK(CIMM::getMessageInfoCountForTest() == 2 && !CIMM::hasMessageInfoForTest(1) && CIMM::hasMessageInfoForTest(2) && CIMM::hasMessageInfoForTest(3), "the first expired");

        // single player: the tell comes back at once and the success text is emitted
        freshState();
        g_host->singlePlayer = true;
        ReceivedSink received;
        FailedSink failed;
        CIMM::sendMessageToCharacter(avatar("bob"), W("echo"), UStr(), false);
        CT_CHECK(received.got.size() == 1 && received.got[0].message == W("echo"), "received locally");
        CT_CHECK(failed.got.size() == 1 && N(failed.got[0]) == "{im_success_prose|bob|echo}", "success text");
        failed.got.clear();
        CIMM::sendMessageToCharacter(avatar("bob"), W("echo2"), UStr(), true);
        CT_CHECK(failed.got.size() == 1 && N(failed.got[0]) == "{im_success_reply_prose|bob|echo2}", "reply success text");

        // sending by name
        freshState();
        CT_CHECK(CIMM::sendMessageToCharacter(std::string("Zed"), W("yo"), UStr(), false), "by name");
        CT_CHECK(!CIMM::sendMessageToCharacter(std::string("z!d"), W("yo"), UStr(), false), "a bad name is refused");
        CT_CHECK(g_host->sent.size() == 1, "only the good one was sent");
    }

    // ---- 7. the command functions and the manager manager steps ----------------------------------------------------------------------------------------------------------
    const Command &testCommand()
    {
        static const Command command;
        return command;
    }

    void testBindings()
    {
        std::printf("-- command functions / CuiManagerManager steps\n");
        freshState();
        CuiChatBindings::instantMessageTell(testCommand(), NetworkId(500), NetworkId(), W("bob hello"));
        CT_CHECK(g_host->sent.size() == 1 && g_host->chat.empty(), "the local player's tell is sent, nothing printed");
        CuiChatBindings::instantMessageTell(testCommand(), NetworkId(501), NetworkId(), W("bob hello"));
        CT_CHECK(g_host->sent.size() == 1, "another actor: ignored");
        CuiChatBindings::instantMessageTell(testCommand(), NetworkId(500), NetworkId(), W(""));
        CT_CHECK(g_host->chat.size() == 1 && N(g_host->chat[0]) == "T:im_tell_usage", "the error text is printed to the chat window");
        g_host->chat.clear();
        CuiChatBindings::instantMessageReply(testCommand(), NetworkId(500), NetworkId(), W("x"));
        CT_CHECK(g_host->chat.size() == 1 && N(g_host->chat[0]) == "T:im_no_reply_target", "reply");
        g_host->chat.clear();
        CIMM::resetForTest();      // the tells above set the retell target
        CuiChatBindings::instantMessageRetell(testCommand(), NetworkId(500), NetworkId(), W("x"));
        CT_CHECK(g_host->chat.size() == 1 && N(g_host->chat[0]) == "T:im_no_retell_target", "retell");
        g_host->chat.clear();
        g_host->ttellTarget = CuiChatSystemHost::TTT_notAPlayer;
        CuiChatBindings::instantMessageTtell(testCommand(), NetworkId(500), NetworkId(), W("x"));
        CT_CHECK(g_host->chat.size() == 1 && N(g_host->chat[0]) == "T:im_ttell_no_target", "ttell");
        g_host->player = false;
        g_host->chat.clear();
        CuiChatBindings::instantMessageTell(testCommand(), NetworkId(500), NetworkId(), W(""));
        CT_CHECK(g_host->chat.empty(), "no player: nothing");

        // the command table functions are bound by their original addresses
        CuiChatBindings::bindCommandFunctions();
        CT_CHECK(CommandCppFuncs::getHandler(0x0048a870) == &CuiChatBindings::instantMessageTell && CommandCppFuncs::getHandler(0x0048a980) == &CuiChatBindings::instantMessageTtell &&
                 CommandCppFuncs::getHandler(0x0048aa90) == &CuiChatBindings::instantMessageRetell && CommandCppFuncs::getHandler(0x0048aba0) == &CuiChatBindings::instantMessageReply,
                 "the four command functions are bound");
        for (unsigned int address = 0x0048a870; address <= 0x0048aba0; address += 0x110)   // the four addresses are 0x110 apart
            CommandCppFuncs::setHandler(address, nullptr);

        CuiManagerManager::clearHandlers();
        CuiChatBindings::bindManagerManagerSteps();
        CT_CHECK(!CIMM::isInstalled(), "not installed yet");
        const std::vector<unsigned int> &steps = CuiManagerManager::steps(CuiManagerManager::Install);
        bool listed = false;
        for (size_t i = 0; i < steps.size(); ++i)
            listed = listed || steps[i] == 0x9004c0;
        CT_CHECK(listed, "is an install step");
        // run just our step through the table: the handler was bound by address
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9004c0, [](const CuiManagerManager::StepArgs &) { CIMM::install(); });
        CIMM::install();
        CT_CHECK(CIMM::isInstalled(), "installed by the step");
        CIMM::remove();
        CuiManagerManager::clearHandlers();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *text) { std::printf("FATAL: %s\n", text); });
    FoundationDebug::setReportSink([](int, const char *) {});

    installLocalization(instantMessageTables());
    TestHost host;
    g_host = &host;
    CuiChatSystemHost::setHost(&host);
    AfkHost afk;
    g_afk = &afk;
    AwayFromKeyBoardManager::setHost(&afk);
    CommunityHost community;
    CommunityManager::setHost(&community);

    testTell();
    testReplyRetell();
    testTargetedTell();
    testAnswers();
    testReceive();
    testBookkeeping();
    testBindings();
    testRoomListener();
    testTables();

    CuiChatSystemHost::setHost(nullptr);
    std::printf("w9_06_unit_test: %d checks, %d failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
