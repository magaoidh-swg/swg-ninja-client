// unit_mail.cpp -- CuiPersistentMessageManager and AttachmentData.
#include "NmTestSupport.h"

#include "AttachmentData.h"
#include "ChatMessages.h"
#include "CuiPersistentMessageManager.h"
#include "CuiSystemMessageManager.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "ProsePackage.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "WaypointData.h"

#include <algorithm>

namespace nm
{
    namespace
    {
        typedef CuiPersistentMessageManager CPMM;
        typedef CPMM::Data Data;

        template <typename Msg>
        struct Sink
        {
            MessageDispatch::Callback callback;
            std::vector<typename Msg::Payload> got;
            Sink() { callback.connect(*this, &Sink::on, static_cast<Msg *>(nullptr)); }
            void on(const typename Msg::Payload &p) { got.push_back(p); }
        };

        struct ObjectSink
        {
            MessageDispatch::Callback callback;
            std::vector<const ClientObject *> got;
            ObjectSink() { callback.connect(*this, &ObjectSink::on, static_cast<CPMM::Messages::AttachObject *>(nullptr)); }
            void on(const ClientObject &o) { got.push_back(&o); }
        };

        struct SystemSink
        {
            MessageDispatch::Callback callback;
            std::vector<UStr> got;
            SystemSink() { callback.connect(*this, &SystemSink::on, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr)); }
            void on(const CuiSystemMessageManagerData &d) { got.push_back(d.msg); }
        };

        Data header(uint32_t id, const std::string &sender, const std::string &subject, char status = 'N', uint32_t time = 5)
        {
            Data d;
            d.senderName = sender;
            d.game = "SWG";
            d.galaxy = "galaxy";
            d.mailId = id;
            d.headerOnly = 1;
            d.subject = W(subject);
            d.status = static_cast<uint8_t>(status);
            d.timestamp = time;
            return d;
        }

        Data bodyOf(uint32_t id, const std::string &body, const UStr &oob = UStr(), char status = 'N')
        {
            Data d = header(id, "", "", status);
            d.headerOnly = 0;
            d.body = W(body);
            d.outOfBand = oob;
            return d;
        }

        void deliver(const GameNetworkMessage &message)
        {
            const GameMessageEnvelope envelope(message);
            MessageDispatch::Emitter emitter;
            CPMM::getReceiver()->receiveMessage(emitter, envelope);
        }
        void deliverMail(const Data &d) { deliver(ChatPersistentMessageToClient(d)); }

        template <class Msg>
        Msg parse(const SentMessage &m)
        {
            Archive::ReadIterator it(m.packed);
            return Msg(it);
        }
    }

    void testPersistentMessage()
    {
        std::printf("-- CuiPersistentMessageManager\n");
        std::map<std::string, std::map<std::string, std::string> > tables;
        tables["ui_pm"]["returned_mail_prefix"] = "Returned: ";
        tables["ui_pm"]["recipient_invalid_prose"] = "No such player: %TT";
        tables["ui_pm"]["failed_unknown"] = "Unknown failure";
        tables["ui_pm"]["failed_unknown_prose"] = "Failed to send to %TT";
        tables["ui_pm"]["delete_all_mail_success"] = "Mail deleted for %TT";
        tables["ui_pm"]["delete_all_mail_fail"] = "Could not delete mail for %TT";
        tables["ui_pm"]["confirm_empty_mail"] = "Delete all mail?";
        tables["ui_pm"]["err_waypoint_matches"] = "Waypoint already saved";
        installLocalization(tables);
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);
        TestHost host;
        CuiManagersHost::setHost(&host);
        host.player = true;
        host.playerId = NetworkId(4242);

        CPMM::resetForTest();
        CPMM::install();
        CHECK(CPMM::isInstalled() && CPMM::getReceiver() != nullptr, "installed");
        Sink<CPMM::Messages::HeaderReceived> headers;
        Sink<CPMM::Messages::BodyReceived> bodies;
        Sink<CPMM::Messages::MessageFailed> failed;
        Sink<CPMM::Messages::StartComposing> composing;
        Sink<CPMM::Messages::EmailListChanged> listChanged;
        ObjectSink attached;

        // a new header -
        warnings().clear();
        deliverMail(header(100, "bob", "Hello"));
        const Data *d100 = CPMM::getData(100);
        CHECK(d100 && d100->senderName == "bob" && d100->headerOnly == 1 && d100->subject == W("Hello") && d100->status == 'N' && d100->timestamp == 5, "the header is stored");
        CHECK(headers.got.size() == 1 && headers.got[0].mailId == 100 && bodies.got.empty(), "HeaderReceived emitted once");
        CHECK(CPMM::hasNewMail(), "an 'N' header sets the new mail flag");
        CHECK(std::count(host.log.begin(), host.log.end(), std::string("sound")) == 1, "the new mail sound plays");
        deliverMail(header(101, "carl", "Second", 'N', 6));
        CHECK(std::count(host.log.begin(), host.log.end(), std::string("sound")) == 1, "...but not twice within five seconds");
        CPMM::update(5.5f);
        deliverMail(header(102, "dan", "Third", 'R', 7));
        deliverMail(header(103, "eve", "Fourth", 'N', 8));
        CHECK(std::count(host.log.begin(), host.log.end(), std::string("sound")) == 2, "after five seconds it plays again");

        // a header that is already stored
        warnings().clear();
        deliverMail(header(100, "bob", "Hello"));
        CHECK(headers.got.size() == 4 && warned("CuiPersistentMessageManager received old message [   100] status [N,78] isHeader [1] [Hello]"), "a repeated header warns: %s",
              warnings().empty() ? "-" : warnings()[0].c_str());

        // profanity filter
        host.profanity = true;
        deliverMail(header(104, "frank", "a bad day", 'R'));
        CHECK(CPMM::getData(104) && CPMM::getData(104)->subject == W("a *** day"), "the subject goes through the profanity filter");
        host.profanity = false;

        // a body without a header is dropped
        deliverMail(bodyOf(999, "orphan"));
        CHECK(CPMM::getData(999) == nullptr && bodies.got.empty(), "a body for an unknown header is forgotten");

        // ---- the body ------------------------------------------------------------------------------------------------------------------------------------------
        deliverMail(bodyOf(100, "Body text"));
        d100 = CPMM::getData(100);
        CHECK(d100 && d100->headerOnly == 0 && d100->body == W("Body text") && d100->status == 'R', "the body arrives; N becomes R");
        CHECK(bodies.got.size() == 1 && bodies.got[0].mailId == 100, "BodyReceived emitted");
        CHECK(CPMM::hasNewMail(), "101 and 103 are still new");
        deliverMail(bodyOf(101, "x", UStr(), 'U'));
        CHECK(CPMM::getData(101)->status == 'R', "U becomes R too");
        deliverMail(bodyOf(102, "y", UStr(), 'R'));
        CHECK(CPMM::getData(102)->status == 'R', "R stays R");
        deliverMail(bodyOf(103, "z"));
        CHECK(!CPMM::hasNewMail(), "no 'N' left: the flag is cleared (checkNewMailStatus)");

        // ---- processData: the header carries NUL + oob; the body carries prose and a waypoint ------------------------------------------------------------------------
        {
            UStr oob;
            ProsePackage a, b;
            a.stringId = StringId("ui", "A");
            b.stringId = StringId("ui", "B");
            OutOfBandPackager::pack(a, -2, oob);
            OutOfBandPackager::pack(b, -3, oob);
            UStr subject = W("Subj");
            subject.push_back(0);
            subject += oob;
            Data h = header(110, "system", "", 'R');
            h.subject = subject;
            deliverMail(h);
            const Data *d = CPMM::getData(110);
            CHECK(d && d->subject == W("Subj\n[ui]:A") && d->senderName == "[ui]:B" && d->game.empty() && d->galaxy.empty(), "header: the subject gets the -2 prose, the sender the -3 prose: [%s] [%s]",
                  d ? N(d->subject).c_str() : "-", d ? d->senderName.c_str() : "-");
        }
        {
            UStr oob;
            ProsePackage a, b;
            a.stringId = StringId("ui", "body");
            b.stringId = StringId("ui", "subj");
            WaypointDataBase wp;
            wp.setName(W("Waypoint one"));
            wp.m_color = 3;
            OutOfBandPackager::pack(a, 0, oob);
            OutOfBandPackager::pack(b, -2, oob);
            OutOfBandPackager::pack(wp, -3, oob);
            deliverMail(header(111, "bob", "S", 'R'));
            deliverMail(bodyOf(111, "main", oob, 'R'));
            const Data *d = CPMM::getData(111);
            CHECK(d && d->body == W("main\n[ui]:body\n[ui]:subj") && d->subject == W("S\n[ui]:subj"),
                  "body: EVERY prose package follows the body (no range), the -2 one also the subject: [%s] [%s]", d ? N(d->body).c_str() : "-", d ? N(d->subject).c_str() : "-");
            const CPMM::Attachments *att = CPMM::getAttachments(111);
            CHECK(att && att->size() == 1 && (*att)[0]->isValid() && (*att)[0]->getType() == AttachmentData::T_waypoint && (*att)[0]->getWaypointData() &&
                      (*att)[0]->getWaypointData()->m_name == W("Waypoint one") && (*att)[0]->getWaypointData()->m_color == 3,
                  "the position -3 waypoint becomes an attachment");
            CHECK(CPMM::getAttachments(100) == nullptr, "no attachments elsewhere");
            deliverMail(bodyOf(111, "again", UStr(), 'R'));
            CHECK(CPMM::getAttachments(111) != nullptr, "a body without out of band data leaves the old attachments alone (processData does not look at them)");
        }

        // ---- the vector ---------------------------------------------------------------------------------------------------------------------------------------------
        CPMM::DataVector dv;
        CPMM::getDataVector(dv);
        bool sorted = true;
        for (size_t i = 1; i < dv.size(); ++i)
            sorted = sorted && dv[i - 1].mailId < dv[i].mailId;
        CHECK(dv.size() == 7 && sorted && dv[0].mailId == 100, "getDataVector: all messages in id order (%d)", static_cast<int>(dv.size()));

        // ---- update: body requests and deletions ---------------------------------------------------------------------------------------------------------------
        host.sent.clear();
        deliverMail(header(120, "gus", "needs body", 'R'));
        CPMM::requestMessageBody(120);
        CPMM::requestMessageBody(100);      // already has its body: skipped when its turn comes
        CHECK(CPMM::getPendingBodyRequestCountForTest() == 2, "two queued requests");
        CPMM::update(0.0f);                  // the body timer is long elapsed: the LAST queued request (100) is handled first and skipped
        CHECK(host.sent.empty() && CPMM::getPendingBodyRequestCountForTest() == 1, "a request for a message that already has its body sends nothing, but uses the slot");
        CPMM::update(1.0f);
        CHECK(host.sent.empty(), "the next request waits for the 5 second timer");
        CPMM::update(4.5f);
        CHECK(host.sent.size() == 1 && host.sent[0].type == GameNetworkMessage::calculateType("ChatRequestPersistentMessage") && host.sent[0].reliable, "the body request is sent reliably");
        if (!host.sent.empty())
        {
            const ChatRequestPersistentMessage m = parse<ChatRequestPersistentMessage>(host.sent[0]);
            CHECK(m.getSequence() == 0 && m.getMessageId() == 120, "ChatRequestPersistentMessage(0, 120)");
        }
        host.sent.clear();
        CPMM::deleteMessage(103);
        CPMM::deleteMessage(102);
        CHECK(CPMM::getData(103) == nullptr && CPMM::getData(102) == nullptr && CPMM::getPendingDeleteCountForTest() == 2, "deleted locally, two deletions queued");
        CPMM::update(0.0f);
        CHECK(host.sent.size() == 1 && host.sent[0].type == GameNetworkMessage::calculateType("ChatDeletePersistentMessage"), "one deletion per 0.1 s");
        if (!host.sent.empty())
            CHECK(parse<ChatDeletePersistentMessage>(host.sent[0]).getMessageId() == 102, "the last queued deletion goes first");
        CPMM::update(0.05f);
        CHECK(host.sent.size() == 1, "the second waits");
        CPMM::update(0.06f);
        CHECK(host.sent.size() == 2 && parse<ChatDeletePersistentMessage>(host.sent[1]).getMessageId() == 103, "...and goes after 0.1 s");
        CHECK(CPMM::getPendingDeleteCountForTest() == 0, "queue empty");
        {
            UStr oob;
            WaypointDataBase wp;
            wp.setName(W("w"));
            OutOfBandPackager::pack(wp, -3, oob);
            deliverMail(header(130, "x", "y", 'R'));
            deliverMail(bodyOf(130, "m", oob, 'R'));
            CHECK(CPMM::getAttachments(130) != nullptr, "attachment present");
            CPMM::deleteMessage(130);
            CHECK(CPMM::getAttachments(130) == nullptr, "attachments deleted with the message");
        }

        // ---- sending ------------------------------------------------------------------------------------------------------------------------------------------
        host.sent.clear();
        host.timeMs = 1000.0f;
        CPMM::sendMessage(std::string("jane"), W("subject"), W("body"), W("oob"));
        CHECK(host.sent.size() == 1 && host.sent[0].type == GameNetworkMessage::calculateType("ChatPersistentMessageToServer") && host.sent[0].reliable, "ChatPersistentMessageToServer sent reliably");
        if (!host.sent.empty())
        {
            const ChatPersistentMessageToServer m = parse<ChatPersistentMessageToServer>(host.sent[0]);
            CHECK(m.getSequence() == 1 && m.getMessage() == W("body") && m.getOutOfBand() == W("oob") && m.getSubject() == W("subject") && m.getToCharacterName().name == "jane" &&
                      m.getToCharacterName().game.empty() && m.getToCharacterName().galaxy.empty(),
                  "contents: sequence 1, plain name");
        }
        CHECK(CPMM::getMessageInfoCountForTest() == 1, "the failure bookkeeping holds the mail");
        CPMM::sendMessage(std::string("SWG.cluster.jim"), W("s2"), UStr(4100, static_cast<char16_t>('x')), UStr());
        if (host.sent.size() == 2)
        {
            const ChatPersistentMessageToServer m = parse<ChatPersistentMessageToServer>(host.sent[1]);
            CHECK(m.getSequence() == 2 && m.getToCharacterName().game == "SWG" && m.getToCharacterName().galaxy == "cluster" && m.getToCharacterName().name == "jim" &&
                      m.getMessage().size() == 4000,
                  "dotted recipient: game / galaxy / name; the body is cut to 4000 characters");
        }
        CHECK(CPMM::getMessageInfoCountForTest() == 2, "two entries (both expire at 61000 ms)");
        host.timeMs = 61000.0f;
        CPMM::sendMessage(std::string("c"), W("s3"), W("b3"), UStr());
        CHECK(CPMM::getMessageInfoCountForTest() == 3, "an entry is kept up to and including its expiry time");
        host.timeMs = 61001.0f;
        CPMM::sendMessage(std::string("d"), W("s4"), W("b4"), UStr());
        CHECK(CPMM::getMessageInfoCountForTest() == 2, "the two entries that expired at 61000 are dropped");
        host.timeMs = 121001.0f;
        CPMM::sendMessage(std::string("e"), W("s5"), W("b5"), UStr());
        CHECK(CPMM::getMessageInfoCountForTest() == 2, "c (121000) expired, d (121001) is kept: d, e");

        host.sent.clear();
        CPMM::StringVector names;
        names.push_back("a");
        names.push_back("b");
        CPMM::sendMessage(names, W("s"), W("b"), UStr());
        CHECK(host.sent.size() == 2, "one message per recipient");
        host.sent.clear();
        host.groupMembers.clear();
        host.groupMembers.push_back("alice");
        host.groupMembers.push_back("bob");
        host.groupMembers.push_back("carl");
        CPMM::sendMessageToMultiple("Bob; jane ;BOB;;group;x y", W("s"), W("b"), UStr());
        {
            std::vector<std::string> recipients;
            for (size_t i = 0; i < host.sent.size(); ++i)
                recipients.push_back(parse<ChatPersistentMessageToServer>(host.sent[i]).getToCharacterName().name);
            CHECK(recipients == std::vector<std::string>({ "Bob", "jane", "alice", "carl", "x" }), "parsed recipients: case kept, duplicates found case insensitively, group expanded (%d)", static_cast<int>(recipients.size()));
        }
        host.sent.clear();
        warnings().clear();
        CPMM::sendMessageToMultiple(" ; ", W("s"), W("b"), UStr());
        CHECK(host.sent.empty() && warned("CuiPersistentMessageManager bad recipient string [ ]"), "an unusable recipient string sends nothing and warns");
        CHECK(CPMM::validateRecepientsString("a;b") && !CPMM::validateRecepientsString("") && !CPMM::validateRecepientsString(" ; "), "validateRecepientsString");
        CPMM::StringVector parsed;
        CHECK(!CPMM::parseRecepientsString("", parsed) && parsed.empty(), "an empty string has no recipients");

        // ---- the failure of a sent mail (ChatOnSendPersistentMessage) --------------------------------------------------------------------------------------------------
        CPMM::resetForTest();
        host.sent.clear();
        host.log.clear();
        host.timeMs = 5.0f;
        CPMM::sendMessage(std::string("jane"), W("my subject"), W("my body"), W("my oob"));
        deliver(ChatOnSendPersistentMessage(1, 4));      // ERR_DESTAVATARDOESNTEXIST
        CHECK(failed.got.size() == 1 && failed.got[0] == W("No such player: jane"), "unknown recipient: the prose with the name: [%s]", failed.got.empty() ? "-" : N(failed.got[0]).c_str());
        CHECK(composing.got.size() == 1 && composing.got[0].senderName == "jane" && composing.got[0].subject == W("Returned: my subject") && composing.got[0].body == W("my body") &&
                  composing.got[0].outOfBand == W("my oob"),
              "the mail is handed back to the composer with the returned prefix");
        CHECK(std::count(host.log.begin(), host.log.end(), std::string("infobox:No such player: jane")) == 1, "an info box shows the text");
        CPMM::sendMessage(std::string("jane"), W("Returned: again"), W("b"), UStr());
        deliver(ChatOnSendPersistentMessage(2, 4));
        CHECK(composing.got.size() == 2 && composing.got[1].subject == W("Returned: again"), "a subject that already has the prefix keeps it");
        deliver(ChatOnSendPersistentMessage(2, 2));
        CHECK(failed.got.size() == 3 && failed.got[2] == W("Failed to send to jane") && composing.got.size() == 2, "another error: the generic prose, no composer");
        deliver(ChatOnSendPersistentMessage(99, 2));
        CHECK(failed.got.size() == 4 && failed.got[3] == W("Unknown failure"), "an unknown sequence");
        deliver(ChatOnSendPersistentMessage(2, 0));
        deliver(ChatOnSendPersistentMessage(2, 0x17));
        CHECK(failed.got.size() == 4, "success and ERR_IGNORING are silent");

        // ---- ChatOnDeleteAllPersistentMessages: only every third response is shown -----------------------------------------------------------------------------------------
        {
            SystemSink system;
            CuiSystemMessageManager::install();
            deliver(ChatOnDeleteAllPersistentMessages("Bob", true));
            deliver(ChatOnDeleteAllPersistentMessages("Bob", true));
            deliver(ChatOnDeleteAllPersistentMessages("Bob", false));
            deliver(ChatOnDeleteAllPersistentMessages("Ann", false));
            CHECK(system.got.size() == 2 && system.got[0] == W("Mail deleted for Bob") && system.got[1] == W("Could not delete mail for Ann"), "responses 1 and 4 are shown: %d",
                  static_cast<int>(system.got.size()));
            CuiSystemMessageManager::remove();
        }

        // ---- empty mail -----------------------------------------------------------------------------------------------------------------------------------------------
        host.sent.clear();
        host.log.clear();
        deliverMail(header(200, "x", "y", 'R'));
        {
            UStr oob;
            WaypointDataBase wp;
            wp.setName(W("w"));
            OutOfBandPackager::pack(wp, -3, oob);
            deliverMail(bodyOf(200, "m", oob, 'R'));
        }
        listChanged.got.clear();
        CPMM::emptyMail(false);
        CHECK(host.log.size() == 2 && host.log[0] == "closeConfirm" && host.log[1] == "confirm:Delete all mail?" && host.sent.empty(), "asks first (an open box is closed)");
        CPMM::onEmptyMailBoxClosed(false);
        CHECK(host.sent.empty() && CPMM::getData(200) != nullptr, "answering no changes nothing");
        CPMM::onEmptyMailBoxClosed(true);
        CHECK(host.sent.size() == 1 && host.sent[0].type == GameNetworkMessage::calculateType("ChatDeleteAllPersistentMessages"), "yes: ChatDeleteAllPersistentMessages");
        if (!host.sent.empty())
        {
            const ChatDeleteAllPersistentMessages m = parse<ChatDeleteAllPersistentMessages>(host.sent[0]);
            CHECK(m.getSourceNetworkId() == 4242 && m.getTargetNetworkId() == 4242, "from and to the player");
        }
        CHECK(CPMM::getData(200) == nullptr && CPMM::getAttachments(200) == nullptr && listChanged.got.size() == 1 && listChanged.got[0], "everything cleared, EmailListChanged(true)");
        host.sent.clear();
        host.player = false;
        CPMM::emptyMail(true);
        CHECK(host.sent.empty(), "no player: nothing happens");
        host.player = true;

        // ---- new mail flag, composer, misc ---------------------------------------------------------------------------------------------------------------------------
        CPMM::setHasNewMail(false);
        deliverMail(header(300, "x", "y", 'R'));
        deliverMail(header(301, "x", "y", 'N'));
        CHECK(CPMM::hasNewMail(), "301 is new");
        CPMM::setHasNewMail(false);
        CPMM::checkNewMailStatus(true);
        CHECK(CPMM::hasNewMail(), "checkNewMailStatus(true) finds the 'N' message");
        CHECK(CPMM::getCompositionWindowCount() == 0, "no composition windows");
        CPMM::setCompositionWindowCount(3);
        CHECK(CPMM::getCompositionWindowCount() == 3, "composition window count");
        alignas(16) static char fakeObject[32];
        CPMM::attachObjectToComposeWindow(*reinterpret_cast<ClientObject *>(fakeObject));
        CHECK(attached.got.size() == 1 && attached.got[0] == reinterpret_cast<const ClientObject *>(fakeObject), "AttachObject emitted with the object");
        composing.got.clear();
        CPMM::startComposingNewMessage("a;b", W("subj"), W("body"), W("oob"));
        CHECK(composing.got.size() == 1 && composing.got[0].senderName == "a;b" && composing.got[0].subject == W("subj") && composing.got[0].body == W("body") &&
                  composing.got[0].outOfBand == W("oob") && composing.got[0].headerOnly == 1 && composing.got[0].game.empty(),
              "startComposingNewMessage: the recipients travel in the sender name");
        CHECK(CPMM::checkDatapadSaveOk(WaypointDataBase()), "no matching waypoint: ok");
        host.datapadState = 1;
        host.log.clear();
        CHECK(!CPMM::checkDatapadSaveOk(WaypointDataBase()) && host.log.size() == 1 && host.log[0] == "infobox:Waypoint already saved", "a matching waypoint: refused with a message");
        host.datapadState = 0;
        host.log.clear();
        CHECK(!CPMM::checkDatapadSaveOk(WaypointDataBase()) && host.log.empty(), "no player / datapad: refused silently");

        // ---- writing the mail to disk: wait for the bodies ---------------------------------------------------------------------------------------------------------------
        CPMM::clear();
        CHECK(CPMM::getData(300) == nullptr && !CPMM::hasNewMail(), "clear empties the store and the flag");
        host.log.clear();
        CPMM::startWritingEmailsToDisk();
        CHECK(host.log.size() == 1 && host.log[0] == "finishWriting" && !CPMM::isWaitingForBodiesForTest(), "nothing to wait for: written at once");
        host.log.clear();
        deliverMail(header(400, "x", "y", 'R'));
        deliverMail(header(401, "x", "y", 'R'));
        CPMM::startWritingEmailsToDisk();
        CHECK(CPMM::isWaitingForBodiesForTest() && host.log.size() == 1 && host.log[0] == "console:Please wait while 2 message bodies are requested.", "waits for two bodies");
        host.log.clear();
        deliverMail(bodyOf(400, "m", UStr(), 'R'));
        CHECK(host.log.empty(), "one body still missing");
        deliverMail(bodyOf(401, "m", UStr(), 'R'));
        CHECK(host.log.size() == 1 && host.log[0] == "finishWriting", "the last body triggers the export");
        const size_t pendingBefore = CPMM::getPendingBodyRequestCountForTest();
        deliverMail(header(402, "x", "y", 'R'));   // while the waiting flag is set the bodies of new headers are requested
        CHECK(CPMM::getPendingBodyRequestCountForTest() == pendingBefore + 1, "a header that arrives while waiting is requested");

        // ---- offline mode --------------------------------------------------------------------------------------------------------------------------------------------------
        CPMM::clear();
        CPMM::resetForTest();
        headers.got.clear();
        bodies.got.clear();
        host.offline = true;
        host.sent.clear();
        CPMM::sendMessage(std::string("me"), W("offline subject"), W("offline body"), UStr());
        CHECK(host.sent.empty() && headers.got.size() == 1 && bodies.got.size() == 1, "offline: the fake server delivers a header and a body locally");
        const Data *off = CPMM::getData(1);
        CHECK(off && off->headerOnly == 0 && off->body == W("offline body") && off->subject == W("offline subject") && off->status == 'R' && off->timestamp == 10, "offline mail: id 1, read, time 10");
        host.offline = false;

        // ---- remove -------------------------------------------------------------------------------------------------------------------------------------------------------
        CPMM::remove();
        CHECK(!CPMM::isInstalled() && CPMM::getReceiver() == nullptr && CPMM::getData(1) == nullptr, "remove");
        CuiManagersHost::setHost(nullptr);
        ProsePackageManagerClient::setHost(nullptr);

        // ---- AttachmentData ------------------------------------------------------------------------------------------------------------------------------------------------
        {
            AttachmentData a;
            CHECK(a.getType() == AttachmentData::T_none && !a.isValid() && a.getWaypointData() == nullptr, "default attachment");
            UStr oob;
            WaypointDataBase wp;
            wp.setName(W("copy me"));
            OutOfBandPackager::pack(wp, 0, oob);
            OutOfBandPackager::pack(std::string("text"), 1, oob);
            OutOfBandPackager::OutOfBandBaseVector v = OutOfBandPackager::unpack(oob);
            CHECK(v.size() == 2, "two out of band entries");
            warnings().clear();
            if (v.size() == 2)
            {
                CHECK(!a.set(*v[1]) && warned("AttachmentData::set Unhandled oob type 6, possible memleak"), "a string entry is refused with a warning");
                CHECK(a.set(*v[0]) && a.isValid() && a.getType() == AttachmentData::T_waypoint && a.getWaypointData()->m_name == W("copy me"), "a waypoint entry is taken over");
                AttachmentData b(a);
                CHECK(b.isValid() && b.getWaypointData() != a.getWaypointData() && b.getWaypointData()->m_name == W("copy me"), "copies are deep");
                AttachmentData c;
                c = b;
                c.clear();
                CHECK(!c.isValid() && c.getWaypointData() == nullptr && b.isValid(), "clear and assignment");
                delete static_cast<OutOfBand<std::string> *>(v[1])->getObject();
                delete v[0];
                delete v[1];
            }
        }
    }
}
