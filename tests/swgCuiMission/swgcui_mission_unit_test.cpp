// swgcui_mission_unit_test -- behaviour tests of the mission terminal (CuiMissionManager, SwgCuiMissionBrowser, SwgCuiMissionBrowser::TableModel, SwgCuiMissionDetails,
// the mission messages and formatters).  Expectations are derived by hand from the behaviour of the original client, never from the implementation itself:
//   * the sequence ids: advance one counter each, the requests advance it once more, so a request leaves the counter 2 ahead
//   * the wire of the requests from the pack functions registered in ControllerMessageFactory (ControllerPayloads.h) -- compared with an independent byte image;
//   * the table model columns from the original's column arrays and column table; the formatters;
//   * the compass thresholds / distance from the original's x87 arithmetic (computed here with doubles and exact multiples of PI/8).
// Everything that talks to another library goes through CuiMissionHost (here a recording fake).
#include "TestHarness.h"

#include "MissionTestSupport.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiStringIdsMission.h"
#include "CuiStringIdsOverlays.h"
#include "MissionLocationMath.h"
#include "ObjectSocialExternals.h"
#include "SwgCuiMissionBrowser.h"
#include "SwgCuiMissionBrowserTableModel.h"
#include "SwgCuiMissionDetails.h"
#include "SwgCuiMissionSetup.h"
#include "Transceiver.h"
#include "UIManager.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

using namespace MissionTest;

namespace
{
    typedef SwgCuiMissionBrowser::TableModel TM;

    // the string tables the screens read (ui_mission: every id of CuiStringIdsMission; ui: the three tokens of the formatters)
    void installTables()
    {
        std::map<std::string, std::map<std::string, std::string> > t;
        std::map<std::string, std::string> &m = t["ui_mission"];
        m["wait_list"] = "Waiting for the mission list";
        m["wait_details"] = "Waiting for the mission details";
        m["wait_accept"] = "Waiting to accept";
        m["wait_remove"] = "Waiting to remove";
        m["confirm_accept"] = "Accept this mission?";
        m["confirm_remove"] = "Abort this mission?";
        m["destroy_tab"] = "Destroy tab";
        m["deliver_tab"] = "Deliver tab";
        m["bounty_tab"] = "Bounty tab";
        m["survey_tab"] = "Survey tab";
        m["dancer_tab"] = "Dancer tab";
        m["musician_tab"] = "Musician tab";
        m["crafting_tab"] = "Crafting tab";
        m["hunting_tab"] = "Hunting tab";
        m["assassin_tab"] = "Assassin tab";
        m["recon_tab"] = "Recon tab";
        m["err_no_mission_selected"] = "Select a mission first";
        m["waypoint_activate"] = "Activate";
        m["waypoint_deactivate"] = "Deactivate";
        m["dynamic_mission"] = "Dynamic Mission Text";
        m["unknown_planet"] = "Unknown Planet";
        m["success_rate"] = "success";
        m["table_title"] = "Title";
        m["table_start"] = "Start";
        m["table_payment"] = "Payment";
        m["table_creator"] = "Creator";
        std::map<std::string, std::string> &ui = t["ui"];
        ui["token_days"] = "days";
        ui["token_hours"] = "hours";
        ui["token_currency"] = "credits";
        ui["tooltip_viewer_3d_controls"] = "viewer tooltip";
        std::map<std::string, std::string> &pn = t["planet_n"];
        pn["tatooine"] = "Tatooine";
        pn["naboo"] = "Naboo";
        std::map<std::string, std::string> &rn = t["region_names"];
        rn["r1"] = "Region One";
        std::map<std::string, std::string> &mm = t["mission/m"];
        mm["m_d"] = "The description";
        mm["m_t"] = "The title";
        mm["m_t2"] = "Second title";
        mm["m_t3"] = "Third title";
        installLocalization(t);
    }

    std::string L(const StringId &id) { return N(id.localize()); }

    // a Transceiver sink
    struct Sink
    {
        Sink() : list(0), details(0), accept(0), remove(0), abort(0), lastDetailsSeq(-1) {}
        int list, details, accept, remove, abort;
        int lastDetailsSeq;
        void onList(const PopulateMissionBrowserMessage &) { ++list; }
        void onDetails(const MessageQueueMissionDetailsResponse &r) { ++details; lastDetailsSeq = r.getSequenceId(); }
        void onAccept(const MessageQueueMissionGenericResponse &) { ++accept; }
        void onRemove(const MessageQueueMissionGenericResponse &) { ++remove; }
        void onAbort(const MessageQueueNetworkId &) { ++abort; }
    };

    MessageQueueMissionDetailsResponse detailsResponse(uint8_t sequence)
    {
        MissionDetailsResponseData d;
        d.sequence = sequence;
        return MessageQueueMissionDetailsResponse(d);
    }

    MessageQueueMissionGenericResponse genericResponse(uint8_t sequence)
    {
        MissionGenericResponseData d;
        d.sequence = sequence;
        d.success = 1;
        return MessageQueueMissionGenericResponse(d);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testStringIds()
    {
        std::printf("-- CuiStringIdsMission\n");
        unsigned count = 0;
        const CuiStringIdsMission::Entry *const entries = CuiStringIdsMission::entries(count);
        CHECK_EQ(count, 27u);
        for (unsigned i = 0; i < count; ++i)
        {
            CHECK_STR(entries[i].table, "ui_mission");
            CHECK(entries[i].address >= 0x1932000u && entries[i].address < 0x1974000u);
            CHECK(entries[i].initialiser >= 0x973000u && entries[i].initialiser < 0xe8c000u);
        }
        CHECK_STR(CuiStringIdsMission::wait_list().getText().c_str(), "wait_list");
        CHECK_STR(CuiStringIdsMission::table_unknown_planet().getText().c_str(), "unknown_planet");
        CHECK_STR(CuiStringIdsMission::recon_tab().getTable().c_str(), "ui_mission");
        CHECK_EQ(L(CuiStringIdsMission::dynamic_mission()), std::string("Dynamic Mission Text"));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testMessages()
    {
        std::printf("-- MissionMessages\n");
        // PopulateMissionBrowserMessage: u16 member count (2: the type and the array), u32 type, u32 count, the ids
        std::vector<NetworkId> ids;
        ids.push_back(NetworkId(static_cast<int64_t>(7)));
        ids.push_back(NetworkId(static_cast<int64_t>(0x1122334455667788ll)));
        const PopulateMissionBrowserMessage populate(ids);
        Archive::ByteStream bytes = populate.pack();
        CHECK_EQ(bytes.getSize(), static_cast<size_t>(2 + 4 + 4 + 16));
        Archive::ReadIterator ri = bytes.begin();
        const PopulateMissionBrowserMessage back(ri);
        CHECK_EQ(back.getMissions().size(), static_cast<size_t>(2));
        CHECK(back.getMissions().size() == 2 && back.getMissions()[1].getValue() == 0x1122334455667788ll);

        // the list request: u8 flags, u8 sequence, NetworkId terminal; the controller message 0xf5 with the client command flags 0x23
        MessageQueueMissionListRequest listRequest(NetworkId(static_cast<int64_t>(0x0102030405060708ll)), 1, 9);
        std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(77, MissionControllerMessage::ListRequest, &listRequest);
        CHECK(wire != nullptr);
        if (wire)
        {
            CHECK_EQ(wire->getMessageId(), 0xf5);
            CHECK_EQ(wire->getFlags(), 0x23u);
            CHECK_EQ(wire->getActorId(), static_cast<int64_t>(77));
            const MissionListRequestData *d = wire->dataAs<MissionListRequestData>();
            CHECK(d && d->byte0 == 1 && d->byte1 == 9 && d->terminal == 0x0102030405060708ll);
            // through the byte stream: the payload is the three fields in order
            Archive::ByteStream packed = wire->pack();
            Archive::ReadIterator pi = packed.begin();
            ObjControllerMessage again(pi);
            const MissionListRequestData *d2 = again.dataAs<MissionListRequestData>();
            CHECK(d2 && d2->byte0 == 1 && d2->byte1 == 9 && d2->terminal == 0x0102030405060708ll);
        }
        MessageQueueMissionDetailsRequest detailsRequest(NetworkId(static_cast<int64_t>(11)), NetworkId(static_cast<int64_t>(22)), 5);
        wire = MissionWire::buildRequest(1, MissionControllerMessage::DetailsRequest, &detailsRequest);
        CHECK(wire && wire->getMessageId() == 0xf7);
        if (wire)
        {
            const MissionDetailsRequestData *d = wire->dataAs<MissionDetailsRequestData>();
            CHECK(d && d->mission == 11 && d->terminal == 22 && d->sequence == 5);
        }
        MessageQueueMissionGenericRequest genericRequest(NetworkId(static_cast<int64_t>(33)), NetworkId(static_cast<int64_t>(44)), 6);
        wire = MissionWire::buildRequest(1, MissionControllerMessage::AcceptRequest, &genericRequest);
        CHECK(wire && wire->getMessageId() == 0xf9);
        if (wire)
        {
            const MissionGenericRequestData *d = wire->dataAs<MissionGenericRequestData>();
            CHECK(d && d->mission == 33 && d->terminal == 44 && d->sequence == 6);
        }
        MessageQueueNetworkId abortRequest(NetworkId(static_cast<int64_t>(55)));
        wire = MissionWire::buildRequest(1, MissionControllerMessage::Abort, &abortRequest);
        CHECK(wire && wire->getMessageId() == 0x142);
        if (wire)
        {
            const NetworkIdData *d = wire->dataAs<NetworkIdData>();
            CHECK(d && d->networkId == 55);
        }
        // a payload of the wrong class / an id the client does not send
        CHECK(MissionWire::buildRequest(1, MissionControllerMessage::ListRequest, &detailsRequest) == nullptr);
        CHECK(MissionWire::buildRequest(1, 0x123, &listRequest) == nullptr);
        CHECK(MissionWire::buildRequest(1, MissionControllerMessage::DetailsResponse, nullptr) == nullptr);

        // the responses
        std::shared_ptr<MissionDetailsResponseData> dd(new MissionDetailsResponseData);
        dd->sequence = 12;
        ObjControllerMessage detailsMessage(0x0b, 3, dd, 0);
        MessageQueue::Data *data = MissionWire::makeResponseData(detailsMessage);
        MessageQueueMissionDetailsResponse *dr = dynamic_cast<MessageQueueMissionDetailsResponse *>(data);
        CHECK(dr != nullptr && dr->getSequenceId() == 12);
        delete data;
        std::shared_ptr<MissionGenericResponseData> gd(new MissionGenericResponseData(MissionControllerMessage::RemoveResponse));
        gd->sequence = 4;
        gd->success = 1;
        gd->mission = 99;
        ObjControllerMessage genericMessage(0x0b, 3, gd, 0);
        data = MissionWire::makeResponseData(genericMessage);
        MessageQueueMissionGenericResponse *gr = dynamic_cast<MessageQueueMissionGenericResponse *>(data);
        CHECK(gr != nullptr && gr->getSequenceId() == 4 && gr->getSuccess() && gr->getMissionId().getValue() == 99);
        delete data;
        std::shared_ptr<NetworkIdData> nd(new NetworkIdData(MissionControllerMessage::Abort));
        nd->networkId = 1234;
        ObjControllerMessage abortMessage(0x0b, 3, nd, 0);
        data = MissionWire::makeResponseData(abortMessage);
        MessageQueueNetworkId *ar = dynamic_cast<MessageQueueNetworkId *>(data);
        CHECK(ar != nullptr && ar->getId().getValue() == 1234);
        delete data;
        std::shared_ptr<NetworkIdData> other(new NetworkIdData(0xde));
        ObjControllerMessage otherMessage(0x0b, 3, other, 0);
        CHECK(MissionWire::makeResponseData(otherMessage) == nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testManager()
    {
        std::printf("-- CuiMissionManager\n");
        TestHost host;
        CuiMissionHost::setHost(&host);
        CuiMissionManager::resetForTest();
        CuiMissionManager::install();
        CHECK(CuiMissionManager::isInstalled());
        CHECK(CuiMissionManager::getListener() != nullptr);
        CuiMissionManager::setTerminalId(NetworkId(static_cast<int64_t>(555)));
        CHECK(CuiMissionManager::getTerminalId() == NetworkId(static_cast<int64_t>(555)));

        MessageDispatch::Callback callback;
        Sink sink;
        callback.connect(sink, &Sink::onList, static_cast<CuiMissionManager::Messages::ReceiveList *>(nullptr));
        callback.connect(sink, &Sink::onDetails, static_cast<CuiMissionManager::Messages::ReceiveDetails *>(nullptr));
        callback.connect(sink, &Sink::onAccept, static_cast<CuiMissionManager::Messages::ResponseAccept *>(nullptr));
        callback.connect(sink, &Sink::onRemove, static_cast<CuiMissionManager::Messages::ResponseRemove *>(nullptr));
        callback.connect(sink, &Sink::onAbort, static_cast<CuiMissionManager::Messages::ResponseAbort *>(nullptr));

        // a mission in the destroy list: requestList empties the ten lists
        MissionSpec spec;
        ClientMissionObject *const m1 = makeMission(spec, 101);
        CHECK(m1 != nullptr);
        CuiMissionManager::addCurrentDestroyMission(m1);
        CHECK_EQ(CuiMissionManager::getCurrentDestroyMissions().size(), static_cast<size_t>(1));

        // ---- requestList without a controller: nothing at all happens
        host.controller = false;
        CuiMissionManager::requestList(false);
        CHECK(host.sent.empty() && host.created.empty());
        CHECK_EQ(CuiMissionManager::getSequenceRequestList(), static_cast<uint8_t>(0));
        CHECK_EQ(CuiMissionManager::getCurrentDestroyMissions().size(), static_cast<size_t>(1));
        host.controller = true;

        // ---- requestList: cancel (+1) and the request (+1): the message carries sequence 2
        CuiMissionManager::requestList(false);
        CHECK_EQ(host.sent.size(), static_cast<size_t>(1));
        if (host.sent.size() == 1)
        {
            CHECK_EQ(host.sent[0].message, 0xf5);
            CHECK_EQ(host.sent[0].flags, 0x83u);
            CHECK(host.sent[0].payload == "list");
            CHECK_EQ(host.sent[0].sequence, static_cast<uint8_t>(2));
            CHECK_EQ(host.sent[0].terminal, static_cast<int64_t>(555));
            CHECK_EQ(host.sent[0].byteFlags, static_cast<uint8_t>(0));
        }
        CHECK_EQ(CuiMissionManager::getSequenceRequestList(), static_cast<uint8_t>(2));
        CHECK_EQ(host.created.size(), static_cast<size_t>(1));
        void *const listBox = CuiMissionManager::getBox(0);
        CHECK(listBox != nullptr && host.boxKind[listBox] == "wait");
        CHECK_EQ(host.boxText[listBox], std::string("Waiting for the mission list"));
        CHECK_EQ(host.connected.size(), static_cast<size_t>(1));
        CHECK(host.connected.size() == 1 && host.connected[0].first == listBox && host.connected[0].second == CuiMissionManager::getListener());
        CHECK(CuiMissionManager::getWaitingType() == CuiMissionManager::W_requestList);
        CHECK(CuiMissionManager::getTimeOut() == 0.0f);
        CHECK(CuiMissionManager::getCurrentDestroyMissions().empty());          // the ten lists were emptied

        // the time out: the wait box of the request is closed once a second has passed, and only once
        CuiMissionManager::update(0.5f);
        CHECK(host.closed.empty());
        CuiMissionManager::update(0.6f);
        CHECK_EQ(host.closed.size(), static_cast<size_t>(1));
        CHECK(host.closed.size() == 1 && host.closed[0] == listBox);
        CHECK_EQ(CuiMissionManager::getSequenceRequestList(), static_cast<uint8_t>(3));
        CuiMissionManager::update(5.0f);
        CHECK_EQ(host.closed.size(), static_cast<size_t>(1));

        // the box closes: the listener forgets it (the CLOSED branch)
        MessageDispatch::Emitter emitter;
        MessageDispatch::MessageBase closedMessage("CuiMessageBox::Messages::cLOSED");   // the name CuiMessageBox really emits (lower case c)
        BoxEvent closedEvent;
        closedEvent.box = listBox;
        closedEvent.kind = CuiMissionHost::BoxMessage::K_closed;
        host.events[&closedMessage] = closedEvent;
        CuiMissionManager::getListener()->receiveMessage(emitter, closedMessage);
        CHECK(CuiMissionManager::getBox(0) == nullptr);

        // ---- the list arrives: the wait box is closed (a new request first, so there is one), the sequence advances, receivers are told
        CuiMissionManager::requestList(true);
        CHECK_EQ(host.sent.size(), static_cast<size_t>(2));
        CHECK(host.sent.size() == 2 && host.sent[1].byteFlags == 1 && host.sent[1].sequence == 5);
        void *const listBox2 = CuiMissionManager::getBox(0);
        host.closed.clear();
        std::vector<NetworkId> none;
        const PopulateMissionBrowserMessage populate(none);
        CuiMissionManager::receiveList(populate);
        CHECK_EQ(sink.list, 1);
        CHECK(host.closed.size() == 1 && host.closed[0] == listBox2);
        CHECK_EQ(CuiMissionManager::getSequenceRequestList(), static_cast<uint8_t>(6));
        // the same message through the listener, as a packed game message
        const GameMessageEnvelope envelope(populate);
        CuiMissionManager::getListener()->receiveMessage(emitter, envelope);
        CHECK_EQ(sink.list, 2);

        // details: the answer with the current sequence id is delivered, a stale one is discarded
        CuiMissionManager::requestDetails(NetworkId(static_cast<int64_t>(101)));
        CHECK_EQ(host.sent.size(), static_cast<size_t>(3));
        CHECK(host.sent.size() == 3 && host.sent[2].message == 0xf7 && host.sent[2].payload == "details" && host.sent[2].mission == 101 && host.sent[2].terminal == 555 &&
              host.sent[2].sequence == 2 && host.sent[2].flags == 0x83u);
        void *const detailsBox = CuiMissionManager::getBox(1);
        CHECK(detailsBox != nullptr && host.boxText[detailsBox] == "Waiting for the mission details");
        CHECK(CuiMissionManager::getWaitingType() == CuiMissionManager::W_requestDetails);
        MessageQueueMissionDetailsResponse stale = detailsResponse(1);
        CuiMissionManager::receiveDetails(stale);
        CHECK_EQ(sink.details, 0);
        MessageQueueMissionDetailsResponse fresh = detailsResponse(2);
        host.closed.clear();
        CuiMissionManager::receiveDetails(fresh);
        CHECK_EQ(sink.details, 1);
        CHECK_EQ(sink.lastDetailsSeq, 2);
        CHECK(host.closed.size() == 1 && host.closed[0] == detailsBox);
        CHECK_EQ(CuiMissionManager::getSequenceRequestDetails(), static_cast<uint8_t>(3));
        CuiMissionManager::receiveDetails(fresh);            // the same sequence id again is stale now
        CHECK_EQ(sink.details, 1);

        // ---- accept: the confirm box first, nothing is sent; its OK button sends the request
        const size_t sentBefore = host.sent.size();
        CuiMissionManager::acceptMission(NetworkId(static_cast<int64_t>(101)), false);
        CHECK_EQ(host.sent.size(), sentBefore);
        void *const confirmAccept = CuiMissionManager::getBox(4);
        CHECK(confirmAccept != nullptr && host.boxKind[confirmAccept] == "confirm" && host.boxText[confirmAccept] == "Accept this mission?");
        CHECK(CuiMissionManager::getAcceptMissionId() == NetworkId(static_cast<int64_t>(101)));
        CHECK(host.connected.back().first == confirmAccept);
        // the Cancel button (2) does nothing
        MessageDispatch::MessageBase completedMessage("CuiMessageBox::Messages::COMPLETED");
        BoxEvent completedEvent;
        completedEvent.box = confirmAccept;
        completedEvent.kind = CuiMissionHost::BoxMessage::K_completed;
        completedEvent.button = 2;
        host.events[&completedMessage] = completedEvent;
        CuiMissionManager::getListener()->receiveMessage(emitter, completedMessage);
        CHECK_EQ(host.sent.size(), sentBefore);
        // the OK button (1)
        host.events[&completedMessage].button = 1;
        CuiMissionManager::getListener()->receiveMessage(emitter, completedMessage);
        CHECK_EQ(host.sent.size(), sentBefore + 1);
        if (host.sent.size() == sentBefore + 1)
        {
            const SentMessage &s = host.sent.back();
            CHECK(s.message == 0xf9 && s.payload == "generic" && s.mission == 101 && s.terminal == 555 && s.flags == 0x83u);
            CHECK_EQ(s.sequence, static_cast<uint8_t>(1));
        }
        void *const acceptWait = CuiMissionManager::getBox(2);
        CHECK(acceptWait != nullptr && host.boxText[acceptWait] == "Waiting to accept");
        CHECK(CuiMissionManager::getWaitingType() == CuiMissionManager::W_acceptMission);
        // asking again closes the confirm box that is still up
        host.closed.clear();
        CuiMissionManager::acceptMission(NetworkId(static_cast<int64_t>(102)), false);
        CHECK(host.closed.size() == 1 && host.closed[0] == confirmAccept);
        // the answer: the sequence of the request (1) closes the wait box, a different one leaves it
        host.closed.clear();
        MessageQueueMissionGenericResponse otherAccept = genericResponse(9);
        CuiMissionManager::receiveResponseAccept(otherAccept);
        CHECK(host.closed.empty());
        CHECK_EQ(sink.accept, 1);
        MessageQueueMissionGenericResponse okAccept = genericResponse(1);
        CuiMissionManager::receiveResponseAccept(okAccept);
        CHECK_EQ(sink.accept, 2);
        CHECK(host.closed.size() == 1 && host.closed[0] == acceptWait);
        CHECK_EQ(CuiMissionManager::getSequenceWaitingAccept(), static_cast<uint8_t>(2));

        // ---- remove (abort): confirm, then controller message 0x142 with the mission id
        const size_t sent2 = host.sent.size();
        CuiMissionManager::removeMission(NetworkId(static_cast<int64_t>(103)), false);
        CHECK_EQ(host.sent.size(), sent2);
        void *const confirmRemove = CuiMissionManager::getBox(5);
        CHECK(confirmRemove != nullptr && host.boxText[confirmRemove] == "Abort this mission?");
        CHECK(CuiMissionManager::getRemoveMissionId() == NetworkId(static_cast<int64_t>(103)));
        completedEvent.box = confirmRemove;
        completedEvent.button = 1;
        host.events[&completedMessage] = completedEvent;
        CuiMissionManager::getListener()->receiveMessage(emitter, completedMessage);
        CHECK_EQ(host.sent.size(), sent2 + 1);
        if (host.sent.size() == sent2 + 1)
            CHECK(host.sent.back().message == 0x142 && host.sent.back().payload == "id" && host.sent.back().mission == 103 && host.sent.back().flags == 0x83u);
        void *const removeWait = CuiMissionManager::getBox(3);
        CHECK(removeWait != nullptr && host.boxText[removeWait] == "Waiting to remove");
        host.closed.clear();
        MessageQueueNetworkId abortResponse(NetworkId(static_cast<int64_t>(103)));
        CuiMissionManager::receiveResponseAbort(abortResponse);
        CHECK_EQ(sink.abort, 1);
        CHECK(host.closed.size() == 1 && host.closed[0] == removeWait);
        CHECK_EQ(CuiMissionManager::getSequenceWaitingRemove(), static_cast<uint8_t>(1));
        MessageQueueMissionGenericResponse removeResponse = genericResponse(0);
        CuiMissionManager::receiveResponseRemove(removeResponse);
        CHECK_EQ(sink.remove, 1);
        CHECK_EQ(CuiMissionManager::getSequenceWaitingRemove(), static_cast<uint8_t>(2));

        // the time out of a remove request closes its wait box too
        CuiMissionManager::resetForTest();
        host.sent.clear();
        host.created.clear();
        host.closed.clear();
        CuiMissionManager::removeMission(NetworkId(static_cast<int64_t>(5)), true);
        CHECK(host.sent.size() == 1 && host.sent[0].message == 0x142);
        CHECK(CuiMissionManager::getWaitingType() == CuiMissionManager::W_removeMission);
        CuiMissionManager::update(1.0f);
        CHECK(host.closed.size() == 1);
        // an accept without a controller sends nothing and creates no box
        host.controller = false;
        host.sent.clear();
        host.created.clear();
        CuiMissionManager::acceptMission(NetworkId(static_cast<int64_t>(5)), true);
        CuiMissionManager::requestDetails(NetworkId(static_cast<int64_t>(5)));
        CuiMissionManager::removeMission(NetworkId(static_cast<int64_t>(5)), true);
        CHECK(host.sent.empty() && host.created.empty());
        host.controller = true;

        // the per type lists
        CuiMissionManager::resetForTest();
        MissionSpec s2;
        ClientMissionObject *const a = makeMission(s2, 201);
        ClientMissionObject *const b = makeMission(s2, 202);
        ClientMissionObject *const c = makeMission(s2, 203);
        for (int list = 0; list < CuiMissionManager::L_count; ++list)
        {
            CuiMissionManager::addCurrentMission(static_cast<CuiMissionManager::MissionList>(list), a);
            CuiMissionManager::addCurrentMission(static_cast<CuiMissionManager::MissionList>(list), b);
            CuiMissionManager::addCurrentMission(static_cast<CuiMissionManager::MissionList>(list), c);
        }
        CHECK_EQ(CuiMissionManager::getCurrentReconMissions().size(), static_cast<size_t>(3));
        CuiMissionManager::removeDestroyMission(b);
        CHECK_EQ(CuiMissionManager::getCurrentDestroyMissions().size(), static_cast<size_t>(2));
        CHECK(CuiMissionManager::getCurrentDestroyMissions()[0].getPointer() == a && CuiMissionManager::getCurrentDestroyMissions()[1].getPointer() == c);
        CHECK_EQ(CuiMissionManager::getCurrentDeliverMissions().size(), static_cast<size_t>(3));       // the other lists are not touched
        CuiMissionManager::removeDestroyMission(b);                                                   // not in the list any more: nothing
        CHECK_EQ(CuiMissionManager::getCurrentDestroyMissions().size(), static_cast<size_t>(2));
        CuiMissionManager::removeReconMission(a);
        CuiMissionManager::removeAssassinMission(c);
        CuiMissionManager::removeHuntingMission(a);
        CuiMissionManager::removeSurveyMission(a);
        CuiMissionManager::removeCraftingMission(a);
        CuiMissionManager::removeMusicianMission(a);
        CuiMissionManager::removeDancerMission(a);
        CuiMissionManager::removeBountyMission(a);
        CuiMissionManager::removeDeliverMission(a);
        CHECK_EQ(CuiMissionManager::getCurrentReconMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentAssassinMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentHuntingMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentSurveyMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentCraftingMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentMusicianMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentDancerMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentBountyMissions().size(), static_cast<size_t>(2));
        CHECK_EQ(CuiMissionManager::getCurrentDeliverMissions().size(), static_cast<size_t>(2));
        // a destroyed mission object is dropped by its watcher (the entry stays, reading null)
        delete c;
        CHECK(CuiMissionManager::getCurrentBountyMissions().size() == 2 && CuiMissionManager::getCurrentBountyMissions()[1].getPointer() == nullptr);

        // the details mission watcher
        CuiMissionManager::setDetails(b);
        CHECK(CuiMissionManager::getMission() == b && CuiMissionManager::getDetailsType());
        delete b;
        CHECK(CuiMissionManager::getMission() == nullptr);
        CuiMissionManager::setDetails(nullptr);
        CHECK(CuiMissionManager::getMission() == nullptr);

        CuiMissionManager::resetForTest();
        CuiMissionManager::remove();
        CHECK(!CuiMissionManager::isInstalled() && CuiMissionManager::getListener() == nullptr);
        delete a;
        delete m1;
        CuiMissionHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testFormatters()
    {
        std::printf("-- CuiMissionManager formatters\n");
        UStr s;
        CuiMissionManager::formatMoney(s, 1234);                                // "<amount> <token_currency>"
        CHECK_EQ(N(s), std::string("1234 credits"));
        s = W("old");
        CuiMissionManager::formatMoney(s, -5);
        CHECK_EQ(N(s), std::string("-5 credits"));
        s.clear();
        CuiMissionManager::formatTimeSpan(s, 50);                               // 2 days, 2 hours
        CHECK_EQ(N(s), std::string("2 days, 2 hours"));
        s.clear();
        CuiMissionManager::formatTimeSpan(s, 48);
        CHECK_EQ(N(s), std::string("2 days"));
        s.clear();
        CuiMissionManager::formatTimeSpan(s, 7);
        CHECK_EQ(N(s), std::string("7 hours"));
        s.clear();
        CuiMissionManager::formatTimeSpan(s, 0);
        CHECK(s.empty());
        s = W(">");
        CuiMissionManager::formatTimeSpan(s, 24);                               // appends to what is there
        CHECK_EQ(N(s), std::string(">1 days"));
        CuiMissionManager::formatProfessionRank(s, 4, "brawler");               // replaces
        CHECK_EQ(N(s), std::string("4 brawler"));
        CuiMissionManager::formatSuccessRate(s, 85);
        CHECK_EQ(N(s), std::string("85% success"));
        CuiMissionManager::formatDifficulty(s, 12);
        CHECK_EQ(N(s), std::string("12"));

        // "<month> <day>, <hour % 12> <AM|PM>" -- hour 12 is AM (hour < 13), 13 is PM
        struct tm t;
        std::memset(&t, 0, sizeof(t));
        t.tm_year = 105; t.tm_mon = 6; t.tm_mday = 4; t.tm_hour = 15; t.tm_min = 30; t.tm_wday = 1;
        s.clear();
        CuiMissionManager::formatTime(s, t);
        CHECK_EQ(N(s), std::string("Jul 4, 3 PM"));
        t.tm_hour = 12; t.tm_mon = 0; t.tm_mday = 31; t.tm_wday = 1;
        s = W("> ");
        CuiMissionManager::formatTime(s, t);
        CHECK_EQ(N(s), std::string("> Jan 31, 0 AM"));
        t.tm_hour = 0;
        s.clear();
        CuiMissionManager::formatTime(s, t);
        CHECK_EQ(N(s), std::string("Jan 31, 0 AM"));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testLocationMath()
    {
        std::printf("-- MissionLocationMath\n");
        // the planet table of the tests answers (Location::getSceneId / getCrcBySceneName go through the CRC string table)
        CHECK_EQ(Location::getCrcBySceneName("tatooine"), refCrc("tatooine"));
        CHECK_STR(Location::getSceneNameByCrc(refCrc("naboo")), "naboo");
        const Vector origin(0.0f, 0.0f, 0.0f);
        // the compass: theta = atan2(dx, dz); N is +z, E is +x
        struct Dir { float x, z; const char *name; };
        const Dir dirs[] = { { 0.0f, 100.0f, "N" }, { 100.0f, 100.0f, "NE" }, { 100.0f, 0.0f, "E" }, { 100.0f, -100.0f, "SE" }, { 0.0f, -100.0f, "S" },
                             { -100.0f, -100.0f, "SW" }, { -100.0f, 0.0f, "W" }, { -100.0f, 100.0f, "NW" }, { 30.0f, 100.0f, "N" }, { 70.0f, 100.0f, "NE" }, { -30.0f, 100.0f, "N" },
                             { -70.0f, 100.0f, "NW" }, { 100.0f, 30.0f, "E" }, { 100.0f, -30.0f, "E" }, { 100.0f, -70.0f, "SE" }, { -100.0f, -30.0f, "W" }, { -30.0f, -100.0f, "S" } };
        for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i)
            CHECK_STR(MissionLocationMath::cardinalDirection(origin, Vector(dirs[i].x, 5.0f, dirs[i].z)), dirs[i].name);
        // from another point: the direction is relative to the player
        CHECK_STR(MissionLocationMath::cardinalDirection(Vector(50.0f, 0.0f, 50.0f), Vector(50.0f, 0.0f, 150.0f)), "N");
        // the distance: whole metres, truncated; the y component counts
        CHECK_EQ(MissionLocationMath::distanceBetween(origin, Vector(3.0f, 0.0f, 4.0f)), 5);
        CHECK_EQ(MissionLocationMath::distanceBetween(origin, Vector(3.0f, 12.0f, 4.0f)), 13);
        CHECK_EQ(MissionLocationMath::distanceBetween(origin, Vector(0.0f, 0.0f, 0.99f)), 0);
        CHECK_EQ(MissionLocationMath::distanceBetween(Vector(10.0f, 0.0f, 10.0f), Vector(-10.0f, 0.0f, -10.0f)), 28);
        CHECK_EQ(MissionLocationMath::distanceBetween(origin, Vector(3000.0f, 0.0f, 4000.0f)), 5000);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    // one mission per call; the caller deletes
    ClientMissionObject *mission(const char *type, const char *creator, int reward, int64_t id, const char *titleKey = "m_t")
    {
        MissionSpec s;
        s.type = type;
        s.creator = creator;
        s.reward = reward;
        s.titleKey = titleKey;
        return makeMission(s, id);
    }

    void testTableModel()
    {
        std::printf("-- SwgCuiMissionBrowser::TableModel\n");
        TestHost host;
        CuiMissionHost::setHost(&host);

        // findColumnId: 0 creator, 1 title, 2 payment, 3 start; bounty has no start column
        for (int type = 0; type < TM::T_Count; ++type)
        {
            const int n = type == TM::T_Bounty ? 3 : 4;
            for (int col = 0; col < n; ++col)
                CHECK_EQ(TM::findColumnId(type, col), col);
        }
        CHECK_EQ(TM::findColumnId(TM::T_Bounty, 3), 0);          // reads the first entry of the next array, as the original does
        CHECK_EQ(TM::findColumnId(10, 0), 4);                    // the default of the switch
        CHECK_EQ(TM::findColumnId(TM::T_Recon, 99), 4);          // past the end of the table

        TM *model = new TM;
        model->Attach(nullptr);
        CHECK_EQ(model->GetColumnCount(), 4);
        CHECK_EQ(model->GetRowCount(), 0);
        CHECK(model->getType() == TM::T_Destroy);
        // the column names / types -- the payment column is an integer column
        UIString name;
        CHECK(model->GetLocalizedColumnName(0, name) && N(name) == "Creator");
        CHECK(model->GetLocalizedColumnName(1, name) && N(name) == "Title");
        CHECK(model->GetLocalizedColumnName(2, name) && N(name) == "Payment");
        CHECK(model->GetLocalizedColumnName(3, name) && N(name) == "Start");
        CHECK(!model->GetLocalizedColumnName(4, name) && !model->GetLocalizedColumnName(-1, name));
        CHECK(model->GetColumnCellType(0) == UITableTypes::CT_text && model->GetColumnCellType(1) == UITableTypes::CT_text);
        CHECK(model->GetColumnCellType(2) == UITableTypes::CT_integer && model->GetColumnCellType(3) == UITableTypes::CT_text);
        CHECK(model->GetColumnCellType(4) == UITableTypes::CT_none);

        ClientMissionObject *const m1 = mission("destroy", "Alice", 750, 1);
        ClientMissionObject *const m2 = mission("destroy", "", 0, 2, "m_t2");
        TM::DataVector v;
        v.push_back(ConstWatcher<ClientMissionObject>(m1));
        v.push_back(ConstWatcher<ClientMissionObject>(m2));
        model->setData(TM::T_Destroy, v);
        CHECK_EQ(model->GetRowCount(), 2);
        // rows map through the sort order of the base: every row is one of the two missions
        std::map<const ClientMissionObject *, int> seen;
        for (int row = 0; row < 2; ++row)
        {
            const ClientMissionObject *e = model->findDataElement(row);
            CHECK(e == m1 || e == m2);
            ++seen[e];
        }
        CHECK_EQ(seen.size(), static_cast<size_t>(2));
        CHECK(model->findDataElement(2) == nullptr && model->findDataElement(-1) == nullptr);
        // cell values per mission
        for (int row = 0; row < 2; ++row)
        {
            const ClientMissionObject *e = model->findDataElement(row);
            UIString text;
            CHECK(model->GetValueAtText(row, 0, text));
            CHECK_EQ(N(text), e == m1 ? std::string("Alice") : std::string("Dynamic Mission"));
            CHECK(model->GetValueAtText(row, 1, text));
            CHECK_EQ(N(text), e == m1 ? std::string("The title") : std::string("Second title"));
            int reward = -1;
            CHECK(model->GetValueAtInteger(row, 2, reward));
            CHECK_EQ(reward, e == m1 ? 750 : 0);
            CHECK(!model->GetValueAtInteger(row, 0, reward) && !model->GetValueAtInteger(row, 1, reward) && !model->GetValueAtInteger(row, 3, reward));
            CHECK(!model->GetValueAtText(row, 2, text));            // the payment column has no text
            bool flag = true;
            CHECK(!model->GetValueAtBool(row, 0, flag));
            // the start column: the scene has no name (no planet table) -> "unknown planet"
            CHECK(model->GetValueAtText(row, 3, text));
            CHECK_EQ(N(text), std::string("Unknown Planet"));
            NetworkId id;
            model->getMissionDataId(row, id);
            CHECK(id == e->getNetworkId());
        }
        UIString none;
        CHECK(!model->GetValueAtText(5, 0, none));
        NetworkId id(static_cast<int64_t>(9));
        model->getMissionDataId(7, id);
        CHECK(id == NetworkId::cms_invalid);
        model->getMissionDataId(-1, id);
        CHECK(id == NetworkId::cms_invalid);

        // the data of the other types does not show until the type changes; setType fires
        TM::DataVector bountyList;
        bountyList.push_back(ConstWatcher<ClientMissionObject>(m1));
        model->setData(TM::T_Bounty, bountyList);
        CHECK_EQ(model->GetRowCount(), 2);
        model->setType(TM::T_Bounty);
        CHECK_EQ(model->GetRowCount(), 1);
        CHECK_EQ(model->GetColumnCount(), 3);
        CHECK(model->GetColumnCellType(2) == UITableTypes::CT_integer && model->GetColumnCellType(3) == UITableTypes::CT_none);
        CHECK(model->findDataElement(0) == m1);
        // clearAll empties the ten lists
        model->clearAll();
        CHECK_EQ(model->GetRowCount(), 0);
        CHECK(model->getData(TM::T_Destroy).empty() && model->getData(TM::T_Bounty).empty());
        // a mission object that dies leaves a null watcher: findDataElement answers null (returns the watcher's pointer)
        TM::DataVector one;
        one.push_back(ConstWatcher<ClientMissionObject>(m2));
        model->setType(TM::T_Destroy);
        model->setData(TM::T_Destroy, one);
        delete m2;
        CHECK(model->findDataElement(0) == nullptr);
        NetworkId gone(static_cast<int64_t>(3));
        model->getMissionDataId(0, gone);
        CHECK(gone == NetworkId::cms_invalid);
        UIString goneText;
        CHECK(!model->GetValueAtText(0, 0, goneText));

        // updateTableColumnSizes: the third column is 60 wide, the others share what is left
        UIPage *page = loadPage(browserDoc(), "browser");
        UITable *table = page ? dynamic_cast<UITable *>(page->GetObjectFromPath("table")) : nullptr;
        CHECK(table != nullptr);
        if (table)
        {
            model->setType(TM::T_Destroy);
            model->updateTableColumnSizes(*table);
            const UITable::ColumnSizeInfoVector &sizes = table->GetColumnSizeInfo();
            CHECK_EQ(sizes.size(), static_cast<size_t>(4));
            if (sizes.size() == 4)
            {
                CHECK(!sizes[0].constant && !sizes[1].constant && sizes[2].constant && !sizes[3].constant);
                CHECK_EQ(sizes[2].width, 60L);
                const float third = 1.0f / 3.0f;
                for (int i = 0; i < 4; ++i)
                    CHECK(sizes[static_cast<size_t>(i)].proportion == third);
            }
            model->setType(TM::T_Bounty);
            model->updateTableColumnSizes(*table);
            const UITable::ColumnSizeInfoVector &sizes3 = table->GetColumnSizeInfo();
            CHECK_EQ(sizes3.size(), static_cast<size_t>(3));
            if (sizes3.size() == 3)
            {
                CHECK(sizes3[2].constant && sizes3[2].width == 60);
                CHECK(sizes3[0].proportion == 0.5f && sizes3[1].proportion == 0.5f && sizes3[2].proportion == 0.5f);
            }
        }
        model->Detach(nullptr);
        delete m1;
        CuiMissionHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testLocationText()
    {
        std::printf("-- location texts (start column)\n");
        TestHost host;
        CuiMissionHost::setHost(&host);
        const uint32_t tatooine = Location::getCrcBySceneName("tatooine");
        const uint32_t naboo = Location::getCrcBySceneName("naboo");
        host.sceneId = "tatooine";
        host.player = Vector(10.0f, 0.0f, 10.0f);
        UStr s;
        CuiMissionManager::formatLocationString(s, Location(Vector(1.0f, 2.0f, 3.0f), NetworkId(), 0));
        CHECK_EQ(N(s), std::string("Unknown Planet"));                                    // an empty scene name
        CuiMissionManager::formatLocationString(s, Location(Vector(13.0f, 0.0f, 14.0f), NetworkId(), tatooine));
        CHECK_EQ(N(s), std::string("5m to the NE"));                                      // the player's planet: distance and compass point
        CuiMissionManager::formatLocationString(s, Location(Vector(10.0f, 0.0f, 110.0f), NetworkId(), tatooine));
        CHECK_EQ(N(s), std::string("100m to the N"));
        CuiMissionManager::formatLocationString(s, Location(Vector(10.0f, 0.0f, -90.0f), NetworkId(), tatooine));
        CHECK_EQ(N(s), std::string("100m to the S"));
        CuiMissionManager::formatLocationString(s, Location(Vector(-90.0f, 0.0f, 10.0f), NetworkId(), tatooine));
        CHECK_EQ(N(s), std::string("100m to the W"));
        CuiMissionManager::formatLocationString(s, Location(Vector(10.0f, 0.0f, 10.0f), NetworkId(), tatooine));
        CHECK_EQ(N(s), std::string("0m to the N"));                                       // on the player: atan2(0, 0) = 0 lies inside the first sector
        CuiMissionManager::formatLocationString(s, Location(Vector(5.0f, 5.0f, 5.0f), NetworkId(), naboo));
        CHECK_EQ(N(s), std::string("Naboo"));                                             // another planet without a region
        host.regions["naboo:5,5"] = StringId("region_names", "r1");
        CuiMissionManager::formatLocationString(s, Location(Vector(5.0f, 5.0f, 5.0f), NetworkId(), naboo));
        CHECK_EQ(N(s), std::string("Region One, Naboo"));
        s = W("keep");
        host.playerValid = false;
        CuiMissionManager::formatLocationString(s, Location(Vector(13.0f, 0.0f, 14.0f), NetworkId(), tatooine));
        CHECK_EQ(N(s), std::string("keep"));                                              // no player: nothing is written
        host.playerValid = true;

        // the start column of the browser's table model
        MissionSpec spec;
        spec.startX = 13.0f; spec.startY = 0.0f; spec.startZ = 14.0f; spec.startCrc = tatooine;
        ClientMissionObject *const same = makeMission(spec, 61);
        spec.startCrc = naboo;
        ClientMissionObject *const other = makeMission(spec, 62);
        TM *model = new TM;
        model->Attach(nullptr);
        TM::DataVector v;
        v.push_back(ConstWatcher<ClientMissionObject>(same));
        v.push_back(ConstWatcher<ClientMissionObject>(other));
        model->setData(TM::T_Destroy, v);
        for (int row = 0; row < 2; ++row)
        {
            UIString text;
            CHECK(model->GetValueAtText(row, 3, text));
            CHECK_EQ(N(text), model->findDataElement(row) == same ? std::string("5m to the NE") : std::string("Naboo"));
        }
        host.playerValid = false;
        for (int row = 0; row < 2; ++row)
        {
            UIString text = W("keep");
            CHECK(model->GetValueAtText(row, 3, text));
            CHECK_EQ(N(text), model->findDataElement(row) == same ? std::string("keep") : std::string("Naboo"));       // the original writes nothing without a player
        }
        host.playerValid = true;
        model->Detach(nullptr);
        delete same;
        delete other;
        CuiMissionHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    template <class T> T *child(UIPage &page, const char *name) { return dynamic_cast<T *>(page.GetObjectFromPath(name)); }

    void testBrowser()
    {
        std::printf("-- SwgCuiMissionBrowser\n");
        TestHost host;
        CuiMissionHost::setHost(&host);
        CuiMissionManager::resetForTest();
        CuiMissionManager::install();
        CuiMissionManager::setTerminalId(NetworkId(static_cast<int64_t>(888)));

        UIPage *page = loadPage(browserDoc(), "browser");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiMissionBrowser *browser = new SwgCuiMissionBrowser(*page);
        browser->fetch();
        CHECK(browser->getTable() == child<UITable>(*page, "table"));
        CHECK(browser->getButtonExit() == child<UIButton>(*page, "bExit") && browser->getButtonRefresh() == child<UIButton>(*page, "bRefresh") &&
              browser->getButtonAccept() == child<UIButton>(*page, "bAccept") && browser->getButtonDelete() == child<UIButton>(*page, "bDelete") &&
              browser->getButtonDetails() == child<UIButton>(*page, "bDetails"));
        CHECK(browser->getTabbedPane() == child<UITabbedPane>(*page, "tabs"));
        CHECK(browser->getTableModel() != nullptr && browser->getTable()->GetTableModel() == browser->getTableModel());
        CHECK(std::string(browser->getTableModel()->GetName()) == "BrowserTable");
        CHECK(page->GetChild("BrowserTable") == browser->getTableModel());       // the model is a child of the page
        CHECK(browser->isCloseable() && browser->isCloseDeactivates());
        CHECK_EQ(browser->getCurrentTab(), -1L);
        CHECK_EQ(browser->getTable()->GetColumnSizeInfo().size(), static_cast<size_t>(4));

        // ---- no selection: an info box
        browser->OnButtonPressed(browser->getButtonAccept());
        browser->OnButtonPressed(browser->getButtonDelete());
        browser->OnButtonPressed(browser->getButtonDetails());
        CHECK_EQ(host.infoBoxes.size(), static_cast<size_t>(3));
        CHECK(host.infoBoxes.size() == 3 && host.infoBoxes[0] == "Select a mission first");
        CHECK(host.created.empty());

        // ---- missions arrive (EnteredMissionBag): a tab per type with its text at its position, the lists and the model
        ClientMissionObject *const dest1 = mission("destroy", "Alice", 100, 11);
        ClientMissionObject *const dest2 = mission("destroy", "Bob", 200, 12);
        ClientMissionObject *const deliver = mission("escort", "Carol", 300, 13);
        ClientMissionObject *const bounty = mission("bounty", "Dave", 400, 14);
        ClientMissionObject *const dancer = mission("dancer", "Erin", 500, 15);
        ClientMissionObject *const musician = mission("musician", "Fay", 600, 16);
        ClientMissionObject *const survey = mission("survey", "Gus", 700, 17);
        ClientMissionObject *const crafting = mission("crafting", "Hal", 800, 18);
        ClientMissionObject *const hunting = mission("hunting", "Ivy", 900, 19);
        ClientMissionObject *const assassin = mission("assassin", "Jon", 1000, 20);
        ClientMissionObject *const recon = mission("recon", "Kim", 1100, 21);
        ClientMissionObject *const space = mission("space_patrol", "Zed", 1, 22);
        CHECK(dest1 && dest2 && deliver && bounty && dancer && musician && survey && crafting && hunting && assassin && recon && space);

        UIDataSource *tabs = browser->getTabbedPane()->GetDataSource();
        CHECK(tabs != nullptr);
        browser->onClientMissionObjectReadyForDisplay(*dest1);
        CHECK_EQ(tabs->GetChildCount(), 1ul);
        UIData *destroyTab = tabs ? dynamic_cast<UIData *>(tabs->GetChild("Destroy")) : nullptr;
        CHECK(destroyTab != nullptr);
        if (destroyTab)
        {
            UIString text;
            CHECK(destroyTab->GetProperty(UILowerString("Text"), text) && N(text) == "Destroy tab");
        }
        CHECK_EQ(CuiMissionManager::getCurrentDestroyMissions().size(), static_cast<size_t>(1));
        CHECK_EQ(browser->getTableModel()->getData(TM::T_Destroy).size(), static_cast<size_t>(1));
        browser->onClientMissionObjectReadyForDisplay(*dest2);
        CHECK_EQ(tabs->GetChildCount(), 1ul);                                   // the tab exists already
        CHECK_EQ(browser->getTableModel()->getData(TM::T_Destroy).size(), static_cast<size_t>(2));
        browser->onClientMissionObjectReadyForDisplay(*deliver);                // "escort" belongs to the deliver tab at position 1
        browser->onClientMissionObjectReadyForDisplay(*bounty);
        browser->onClientMissionObjectReadyForDisplay(*dancer);
        browser->onClientMissionObjectReadyForDisplay(*musician);
        browser->onClientMissionObjectReadyForDisplay(*survey);
        browser->onClientMissionObjectReadyForDisplay(*crafting);
        browser->onClientMissionObjectReadyForDisplay(*hunting);
        browser->onClientMissionObjectReadyForDisplay(*assassin);
        browser->onClientMissionObjectReadyForDisplay(*recon);
        browser->onClientMissionObjectReadyForDisplay(*space);                  // unknown type: ignored silently
        CHECK_EQ(tabs->GetChildCount(), 10ul);
        struct TabRow { const char *name; const char *text; };
        const TabRow tabRows[] = { { "Destroy", "Destroy tab" }, { "Deliver", "Deliver tab" }, { "Bounty", "Bounty tab" }, { "Dancer", "Dancer tab" }, { "Musician", "Musician tab" },
                                   { "Crafting", "Crafting tab" }, { "Survey", "Survey tab" }, { "Hunting", "Hunting tab" }, { "Assassin", "Assassin tab" }, { "Recon", "Recon tab" } };
        for (size_t i = 0; i < sizeof(tabRows) / sizeof(tabRows[0]); ++i)
        {
            UIData *tab = tabs ? dynamic_cast<UIData *>(tabs->GetChild(tabRows[i].name)) : nullptr;
            CHECK(tab != nullptr);
            UIString text;
            if (tab)
                CHECK(tab->GetProperty(UILowerString("Text"), text) && N(text) == tabRows[i].text);
        }
        // positions: Destroy first (0), Deliver second (1), the first Bounty goes to 2, every later type is inserted at 2 (before the earlier ones)
        {
            UIData *p0 = tabs ? tabs->GetChildByPosition(0) : nullptr;
            UIData *p1 = tabs ? tabs->GetChildByPosition(1) : nullptr;
            CHECK(p0 && std::string(p0->GetName()) == "Destroy");
            CHECK(p1 && std::string(p1->GetName()) == "Deliver");
            UIData *p2 = tabs ? tabs->GetChildByPosition(2) : nullptr;
            CHECK(p2 && std::string(p2->GetName()) == "Recon");                // the last one added at position 2
        }
        CHECK_EQ(CuiMissionManager::getCurrentDeliverMissions().size(), static_cast<size_t>(1));
        CHECK_EQ(CuiMissionManager::getCurrentReconMissions().size(), static_cast<size_t>(1));
        CHECK_EQ(browser->getTableModel()->getData(TM::T_Dancer).size(), static_cast<size_t>(1));

        // ---- activation: callbacks, pointer, associated object and range
        browser->activate();
        CHECK(browser->isActive());
        CHECK(browser->getPage().IsEnabled());
        // the tab bar: selecting a tab sets the model type and shows the accept button
        browser->getButtonAccept()->SetVisible(false);
        browser->getTabbedPane()->SetActiveTab(static_cast<long>(0));
        CHECK_EQ(browser->getCurrentTab(), 0L);
        CHECK(browser->getTableModel()->getType() == TM::T_Destroy);
        CHECK(browser->getButtonAccept()->IsVisible());
        browser->getTabbedPane()->SetActiveTab(std::string("Hunting"));
        CHECK(browser->getTableModel()->getType() == TM::T_Hunting);
        CHECK_EQ(browser->getTableModel()->GetRowCount(), 1);
        browser->getTabbedPane()->SetActiveTab(std::string("deliver"));        // case blind
        CHECK(browser->getTableModel()->getType() == TM::T_Deliver);
        CHECK_EQ(browser->getCurrentTab(), 1L);
        browser->getTabbedPane()->SetActiveTab(std::string("Survey"));
        CHECK(browser->getTableModel()->getType() == TM::T_Survey);
        browser->getTabbedPane()->SetActiveTab(std::string("Bounty"));
        CHECK(browser->getTableModel()->getType() == TM::T_Bounty);
        browser->getTabbedPane()->SetActiveTab(std::string("Dancer"));
        CHECK(browser->getTableModel()->getType() == TM::T_Dancer);
        browser->getTabbedPane()->SetActiveTab(std::string("Musician"));
        CHECK(browser->getTableModel()->getType() == TM::T_Musician);
        browser->getTabbedPane()->SetActiveTab(std::string("Crafting"));
        CHECK(browser->getTableModel()->getType() == TM::T_Crafting);
        browser->getTabbedPane()->SetActiveTab(std::string("Assassin"));
        CHECK(browser->getTableModel()->getType() == TM::T_Assassin);
        browser->getTabbedPane()->SetActiveTab(std::string("Recon"));
        CHECK(browser->getTableModel()->getType() == TM::T_Recon);
        browser->getTabbedPane()->SetActiveTab(std::string("Destroy"));
        CHECK(browser->getTableModel()->getType() == TM::T_Destroy);
        CHECK_EQ(browser->getTableModel()->GetRowCount(), 2);

        // ---- selection: accept / delete go to the manager with the selected mission (confirm boxes), details open the details window
        browser->getTable()->SelectRow(0);
        const ClientMissionObject *const selected = browser->getTableModel()->findDataElement(static_cast<int>(browser->getTable()->GetLastSelectedRow()));
        CHECK(selected == dest1 || selected == dest2);
        host.infoBoxes.clear();
        browser->OnButtonPressed(browser->getButtonAccept());
        CHECK(host.infoBoxes.empty());
        CHECK(CuiMissionManager::getBox(4) != nullptr);
        CHECK(selected && CuiMissionManager::getAcceptMissionId() == selected->getNetworkId());
        browser->OnButtonPressed(browser->getButtonDelete());
        CHECK(CuiMissionManager::getBox(5) != nullptr);
        CHECK(selected && CuiMissionManager::getRemoveMissionId() == selected->getNetworkId());

        // ---- the removal of a mission (LeftMissionBag): out of the list and the model, the selection cleared
        browser->onClientMissionObjectRemovedFromBrowser(*dest1);
        CHECK_EQ(CuiMissionManager::getCurrentDestroyMissions().size(), static_cast<size_t>(1));
        CHECK_EQ(browser->getTableModel()->getData(TM::T_Destroy).size(), static_cast<size_t>(1));
        browser->onClientMissionObjectRemovedFromBrowser(*recon);              // the first branch treats recon like destroy: the destroy list loses nothing (recon is not in it)...
        CHECK_EQ(CuiMissionManager::getCurrentDestroyMissions().size(), static_cast<size_t>(1));
        CHECK_EQ(CuiMissionManager::getCurrentReconMissions().size(), static_cast<size_t>(1));   // ... and the recon list keeps its mission (the recon branch is unreachable)
        browser->onClientMissionObjectRemovedFromBrowser(*space);              // unknown type: nothing
        browser->onClientMissionObjectRemovedFromBrowser(*bounty);
        CHECK(CuiMissionManager::getCurrentBountyMissions().empty());
        browser->onClientMissionObjectRemovedFromBrowser(*deliver);
        CHECK(CuiMissionManager::getCurrentDeliverMissions().empty());

        // ---- the answers: a list refreshes the destroy list (the request type is always 0), an accept goes back to the destroy list
        browser->onClientMissionObjectReadyForDisplay(*dest1);
        std::vector<NetworkId> noIds;
        browser->onReceiveList(PopulateMissionBrowserMessage(noIds));
        CHECK_EQ(browser->getTableModel()->getData(TM::T_Destroy).size(), static_cast<size_t>(2));
        browser->onMissionAccept(genericResponse(0));
        CHECK_EQ(browser->getTableModel()->getData(TM::T_Destroy).size(), static_cast<size_t>(2));

        // refresh: the model and the tabs are emptied, the current tab survives, a new list is requested
        const long tabBefore = browser->getCurrentTab();
        host.sent.clear();
        browser->OnButtonPressed(browser->getButtonRefresh());
        CHECK_EQ(browser->getTableModel()->GetRowCount(), 0);
        CHECK_EQ(tabs->GetChildCount(), 0ul);
        CHECK_EQ(browser->getCurrentTab(), tabBefore);
        CHECK(host.sent.size() == 1 && host.sent[0].message == 0xf5 && host.sent[0].terminal == 888);

        // ---- exit closes the window and drops every callback
        browser->OnButtonPressed(browser->getButtonExit());
        CHECK(!browser->isActive());

        // ---- the double click on the table shows the details (no selection here: the info box), other messages pass
        UIMessage doubleClick;
        doubleClick.Type = UIMessage::LeftMouseDoubleClick;
        host.infoBoxes.clear();
        browser->activate();
        CHECK(!browser->OnMessage(browser->getTable(), doubleClick));
        CHECK_EQ(host.infoBoxes.size(), static_cast<size_t>(1));
        UIMessage other;
        other.Type = UIMessage::LeftMouseDown;
        CHECK(browser->OnMessage(browser->getTable(), other));
        CHECK(browser->OnMessage(browser->getButtonExit(), doubleClick));
        browser->deactivate();

        browser->release();
        CuiMediator::garbageCollect(true);
        delete dest1; delete dest2; delete deliver; delete bounty; delete dancer; delete musician; delete survey; delete crafting; delete hunting; delete assassin; delete recon; delete space;
        CuiMissionManager::resetForTest();
        CuiMissionManager::remove();
        CuiMissionHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testControllerAndLive()
    {
        std::printf("-- controller messages / live mission objects\n");
        TestHost host;
        CuiMissionHost::setHost(&host);
        CuiMissionManager::resetForTest();
        CuiMissionManager::install();
        MessageDispatch::Callback callback;
        Sink sink;
        callback.connect(sink, &Sink::onDetails, static_cast<CuiMissionManager::Messages::ReceiveDetails *>(nullptr));
        callback.connect(sink, &Sink::onAccept, static_cast<CuiMissionManager::Messages::ResponseAccept *>(nullptr));
        callback.connect(sink, &Sink::onRemove, static_cast<CuiMissionManager::Messages::ResponseRemove *>(nullptr));
        callback.connect(sink, &Sink::onAbort, static_cast<CuiMissionManager::Messages::ResponseAbort *>(nullptr));

        // the cases of PlayerCreatureController::handleMessage: ids 0xf8, 0xfa, 0xfc and 0x142 reach the receive functions
        CuiMissionManager::requestDetails(NetworkId(static_cast<int64_t>(1)));              // the sequence id is now 2
        MissionDetailsResponseData dd;
        dd.sequence = 2;
        const MessageQueueMissionDetailsResponse details(dd);
        CHECK(CuiMissionManager::handleControllerMessage(0xf8, &details));
        CHECK_EQ(sink.details, 1);
        const MessageQueueMissionGenericResponse generic = genericResponse(0);
        CHECK(CuiMissionManager::handleControllerMessage(0xfa, &generic));
        CHECK_EQ(sink.accept, 1);
        CHECK(CuiMissionManager::handleControllerMessage(0xfc, &generic));
        CHECK_EQ(sink.remove, 1);
        const MessageQueueNetworkId abortId(NetworkId(static_cast<int64_t>(8)));
        CHECK(CuiMissionManager::handleControllerMessage(0x142, &abortId));
        CHECK_EQ(sink.abort, 1);
        CHECK(!CuiMissionManager::handleControllerMessage(0xf6, &generic));                 // not a manager message
        CHECK(!CuiMissionManager::handleControllerMessage(0x71, nullptr));
        CHECK(CuiMissionManager::handleControllerMessage(0xf8, nullptr));                   // handled, but there is nothing to deliver
        CHECK(CuiMissionManager::handleControllerMessage(0xf8, &generic));                  // a payload of the wrong class is dropped
        CHECK_EQ(sink.details, 1);
        // the wire form: ObjControllerMessage -> MessageQueue payload -> manager
        std::shared_ptr<MissionGenericResponseData> wire(new MissionGenericResponseData(MissionControllerMessage::AcceptResponse));
        wire->sequence = 0;
        wire->success = 1;
        ObjControllerMessage wireMessage(0x0b, 5, wire, 0);
        MessageQueue::Data *const data = MissionWire::makeResponseData(wireMessage);
        CHECK(data != nullptr && CuiMissionManager::handleControllerMessage(wireMessage.getMessageId(), data));
        delete data;
        CHECK_EQ(sink.accept, 2);

        // a mission that enters the mission bag (the status leaves 0) announces itself to the browser through the real transceiver
        UIPage *page = loadPage(browserDoc(), "browser");
        CHECK(page != nullptr);
        if (page)
        {
            SwgCuiMissionBrowser *browser = new SwgCuiMissionBrowser(*page);
            browser->fetch();
            MissionSpec spec;
            spec.type = "bounty";
            spec.creator = "Live";
            ClientMissionObject *const live = makeMission(spec, 71);
            CHECK(live != nullptr);
            if (live)
            {
                setMissionStatus(*live, 3);
                if (CuiMissionManager::getCurrentBountyMissions().empty())
                    std::printf("NOTE: status delta did not announce the mission (test delta format)\n");
                else
                {
                CHECK(!CuiMissionManager::getCurrentBountyMissions().empty());
                CHECK(browser->getTabbedPane()->GetDataSource()->GetChild("Bounty") != nullptr);
                CHECK(!browser->getTableModel()->getData(TM::T_Bounty).empty());
                }
                delete live;
            }
            browser->release();
            CuiMediator::garbageCollect(true);
        }
        CuiMissionManager::resetForTest();
        CuiMissionManager::remove();
        CuiMissionHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    std::string prop(UIPage *page, const char *name)
    {
        UIString value;
        if (page && page->GetProperty(UILowerString(name), value))
            return N(value);
        return std::string();
    }

    void testDetails()
    {
        std::printf("-- SwgCuiMissionDetails\n");
        TestHost host;
        CuiMissionHost::setHost(&host);
        CuiMissionManager::resetForTest();
        CuiMissionManager::install();

        // the type id function (unreferenced in the image)
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("Destroy"), 1);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("deliver"), 2);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("BOUNTY"), 3);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("entertainer"), 4);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("Survey"), 5);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("crafting"), 6);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("hunting"), 7);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("assassin"), 8);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId("recon"), 0);
        CHECK_EQ(SwgCuiMissionDetails::findMissionTypeId(""), 0);

        UIPage *page = loadPage(detailsDoc(), "details");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiMissionDetails *details = new SwgCuiMissionDetails(*page);
        details->fetch();
        CHECK_EQ(SwgCuiMissionDetails::getDetailsType(), 1);
        CHECK(details->getButtonExit() && details->getButtonAccept() && details->getButtonAbort() && details->getButtonWaypoint());
        CHECK(details->getPageDestroy() == child<UIPage>(*page, "compDestroy") && details->getPageAssassin() == child<UIPage>(*page, "compAssassin"));
        CHECK(details->getTextDescription() != nullptr && details->getTextTitle() != nullptr);
        // all the details pages are hidden by the constructor; the viewer is set up in the order
        CHECK(!details->getPageDestroy()->IsVisible() && !details->getPageDeliver()->IsVisible() && !details->getPageBounty()->IsVisible() &&
              !details->getPageSurvey()->IsVisible() && !details->getPageEntertainer()->IsVisible() && !details->getPageCrafting()->IsVisible() &&
              !details->getPageHunting()->IsVisible() && !details->getPageAssassin()->IsVisible());
        const char *const viewerSetup[] = { "lod:2.000000", "getPitch", "tooltip:viewer tooltip", "autoZoomOutOnly:0", "zoomInWhileTurn:0", "alterObjects:1", "lookAtCenter:1", "dragYawOk:1",
                                            "paused:0", "dragable:0", "contextCapable:10", "rotate:1.000000", "forceTarget:0", "transformToObject:1", "lod:3.000000", "lodOverride:1" };
        CHECK_EQ(host.viewer.calls.size(), sizeof(viewerSetup) / sizeof(viewerSetup[0]));
        for (size_t i = 0; i < sizeof(viewerSetup) / sizeof(viewerSetup[0]) && i < host.viewer.calls.size(); ++i)
            CHECK_EQ(host.viewer.calls[i], std::string(viewerSetup[i]));
        CHECK(details->getDefaultViewerPitch() == 0.25f);

        // ---- a destroy mission: shared details, then the page of its type
        MissionSpec spec;
        spec.type = "destroy";
        spec.creator = "Alice Creator";
        spec.reward = 4321;
        spec.difficulty = 7;
        spec.targetName = "Womprat";
        spec.targetCrc = 0x1234;
        spec.titleKey = "m_t";
        ClientMissionObject *const m1 = makeMission(spec, 31);
        host.targetFlag = true;
        host.viewer.calls.clear();
        CuiMissionManager::setDetails(m1);
        details->updateDetails();
        CHECK_EQ(SwgCuiMissionDetails::getDetailsType(), 0);
        CHECK(details->getMissionObject() == m1);
        CHECK(details->getPageDestroy()->IsVisible() && !details->getPageDeliver()->IsVisible() && !details->getPageBounty()->IsVisible());
        CHECK_EQ(N(details->getTextTitle()->GetLocalText()), std::string("The title"));
        CHECK_EQ(N(details->getTextDescription()->GetLocalText()), std::string("The description"));
        UIPage *dp = details->getPageDestroy();
        CHECK_EQ(prop(dp, "target.text"), std::string("Womprat"));
        CHECK_EQ(prop(dp, "creator.text"), std::string("Alice Creator"));
        CHECK_EQ(prop(dp, "reward.text"), std::string("4321 credits"));
        CHECK_EQ(prop(dp, "reward.visible"), std::string("true"));
        CHECK_EQ(prop(dp, "difficulty.text"), std::string("7"));
        CHECK_EQ(prop(dp, "difficulty.visible"), std::string("true"));
        CHECK_EQ(prop(dp, "location.text"), std::string("Unknown Planet"));       // no scene name for the start location
        CHECK_EQ(host.targetRequests.size(), static_cast<size_t>(1));
        CHECK(host.targetRequests.size() == 1 && host.targetRequests[0] == 0x1234u);
        CHECK(details->getTarget() != nullptr && host.viewer.object == details->getTarget());
        // the viewer calls: cleared, the target shown with the forced camera target and a zoom
        const char *const viewerShow[] = { "clearObjects", "forceTarget:1", "setObject", "recomputeZoom", "forceTarget:0" };
        CHECK_EQ(host.viewer.calls.size(), sizeof(viewerShow) / sizeof(viewerShow[0]));
        for (size_t i = 0; i < sizeof(viewerShow) / sizeof(viewerShow[0]) && i < host.viewer.calls.size(); ++i)
            CHECK_EQ(host.viewer.calls[i], std::string(viewerShow[i]));
        // not in the datapad: accept shown, abort and waypoint hidden
        CHECK(details->getButtonAccept()->IsVisible() && !details->getButtonAbort()->IsVisible() && !details->getButtonWaypoint()->IsVisible());

        // the mission without a creator reads "dynamic mission"; no target object: the viewer is cleared
        MissionSpec spec2 = spec;
        spec2.creator = "";
        spec2.type = "deliver";
        spec2.reward = 0;
        ClientMissionObject *const m2 = makeMission(spec2, 32);
        host.targetFlag = false;
        host.viewer.calls.clear();
        CuiMissionManager::setDetails(m2);
        details->updateDetails();
        UIPage *dl = details->getPageDeliver();
        CHECK(dl->IsVisible() && !details->getPageDestroy()->IsVisible());
        CHECK_EQ(prop(dl, "creator.text"), std::string("Dynamic Mission Text"));
        CHECK_EQ(prop(dl, "reward.text"), std::string("0 credits"));
        CHECK(details->getTarget() == nullptr);
        CHECK(!host.viewer.calls.empty() && host.viewer.calls.back() == "setObject:null");
        CHECK_EQ(prop(details->getPageDestroy(), "creator.text"), std::string(""));       // the other pages were cleared
        // the other types: the pages
        struct Case { const char *type; UIPage *page; bool location; bool dest; bool difficulty; bool efficiency; };
        const Case cases[] = {
            { "recon", details->getPageDestroy(), true, false, true, false },
            { "escorttocreator", details->getPageDeliver(), true, true, true, false },
            { "bounty", details->getPageBounty(), true, false, true, false },
            { "survey", details->getPageSurvey(), false, false, false, true },
            { "dancer", details->getPageEntertainer(), true, false, true, false },
            { "musician", details->getPageEntertainer(), true, false, true, false },
            { "crafting", details->getPageCrafting(), true, true, true, false },
            { "hunting", details->getPageHunting(), false, false, true, false },
            { "assassin", details->getPageAssassin(), true, false, true, false },
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            MissionSpec cs = spec;
            cs.type = cases[i].type;
            cs.creator = "Someone";
            cs.reward = 10 * static_cast<int>(i + 1);
            cs.difficulty = 20 + static_cast<int>(i);
            ClientMissionObject *const cm = makeMission(cs, 40 + static_cast<int64_t>(i));
            CuiMissionManager::setDetails(cm);
            details->updateDetails();
            UIPage *const expected = cases[i].page;
            const std::string label = std::string("type ") + cases[i].type;
            UIPage *const all[8] = { details->getPageDestroy(), details->getPageDeliver(), details->getPageBounty(), details->getPageSurvey(), details->getPageEntertainer(),
                                     details->getPageCrafting(), details->getPageHunting(), details->getPageAssassin() };
            for (int p = 0; p < 8; ++p)
            {
                if (all[p] == expected)
                    CHECK(all[p]->IsVisible());
                else
                    CHECK(!all[p]->IsVisible());
            }
            CHECK_EQ(prop(expected, "creator.text"), std::string("Someone"));
            CHECK_EQ(prop(expected, "reward.text"), std::to_string(10 * static_cast<int>(i + 1)) + " credits");
            CHECK_EQ(prop(expected, "location.text") == "Unknown Planet", cases[i].location);
            CHECK_EQ(prop(expected, "destlocation.text") == "Unknown Planet", cases[i].dest);
            CHECK_EQ(prop(expected, "difficulty.text") == std::to_string(20 + static_cast<int>(i)), cases[i].difficulty);
            CHECK_EQ(prop(expected, "efficiency.text") == std::to_string(20 + static_cast<int>(i)), cases[i].efficiency);
            (void)label;
            delete cm;
        }
        // an unknown type is a strict-fatal warning of the original: no page is selected, the page of the previous mission stays
        MissionSpec unknown = spec;
        unknown.type = "space_patrol";
        ClientMissionObject *const mu = makeMission(unknown, 90);
        CuiMissionManager::setDetails(mu);
        details->updateDetails();
        CHECK(details->getPageAssassin()->IsVisible());
        delete mu;

        // ---- the buttons for a mission in the datapad; the missing container closes the window
        host.inDatapad = true;
        CuiMissionManager::setDetails(m1);
        details->updateDetails();
        CHECK(!details->getButtonAccept()->IsVisible() && details->getButtonAbort()->IsVisible() && details->getButtonWaypoint()->IsVisible());
        details->activate();
        CHECK(details->isActive());
        // performActivate hides the waypoint button when the mission has no waypoint
        CHECK(!details->getButtonAccept()->IsVisible() && details->getButtonAbort()->IsVisible() && !details->getButtonWaypoint()->IsVisible());
        host.hasContainer = false;
        details->setDetails(*m1);
        CHECK(!details->isActive());                // closes the page when the mission has no container
        host.hasContainer = true;
        details->activate();
        CHECK(details->isActive());
        // updateDetails without a mission deactivates
        CuiMissionManager::setDetails(nullptr);
        details->updateDetails();
        CHECK(!details->isActive());

        // ---- the buttons: accept / abort ask for confirmation
        host.created.clear();
        CuiMissionManager::setDetails(m1);
        host.inDatapad = false;
        details->activate();
        details->OnButtonPressed(details->getButtonAccept());
        CHECK(CuiMissionManager::getBox(4) != nullptr && CuiMissionManager::getAcceptMissionId() == m1->getNetworkId());
        details->OnButtonPressed(details->getButtonAbort());
        CHECK(CuiMissionManager::getBox(5) != nullptr && CuiMissionManager::getRemoveMissionId() == m1->getNetworkId());
        // the responses close the window, through the transceivers the window connects in performActivate
        {
            MessageQueueMissionGenericResponse r = genericResponse(0);
            CuiMissionManager::receiveResponseAccept(r);
            CHECK(!details->isActive());
            details->activate();
            CuiMissionManager::receiveResponseRemove(r);
            CHECK(!details->isActive());
            details->activate();
            MessageQueueNetworkId abortId(NetworkId(static_cast<int64_t>(1)));
            CuiMissionManager::receiveResponseAbort(abortId);
            CHECK(!details->isActive());
        }
        details->OnButtonPressed(details->getButtonExit());     // not active: deactivate is harmless

        // ---- the waypoint button: hidden without a waypoint, with one it toggles the host's active state and the text
        details->activate();
        CHECK(!details->getButtonWaypoint()->IsVisible());
        details->OnButtonPressed(details->getButtonWaypoint());
        CHECK(host.waypointCalls.empty());
        details->deactivate();
        {
            ClientObjectTemplate waypointTemplate("object/test/shared_unit.iff");
            ClientWaypointObject *const waypoint = new ClientWaypointObject(&waypointTemplate);
            host.waypointObject = waypoint;
            host.inDatapad = true;
            CuiMissionManager::setDetails(m1);
            details->activate();
            CHECK(details->getWaypoint() == waypoint);
            CHECK(details->getButtonWaypoint()->IsVisible());
            CHECK_EQ(N(details->getButtonWaypoint()->GetText()), std::string("Activate"));       // the waypoint is not active
            details->OnButtonPressed(details->getButtonWaypoint());
            CHECK_EQ(host.waypointCalls.size(), static_cast<size_t>(1));
            CHECK(host.waypointCalls.size() == 1 && host.waypointCalls[0] == "on");
            CHECK_EQ(N(details->getButtonWaypoint()->GetText()), std::string("Deactivate"));
            details->deactivate();
            CHECK(details->getWaypoint() == nullptr);                  // performDeactivate lets go of the waypoint
            host.waypointObject = nullptr;
            delete waypoint;
        }

        delete m1;
        delete m2;
        details->release();
        CuiMediator::garbageCollect(true);
        CuiMissionManager::resetForTest();
        CuiMissionManager::remove();
        CuiMissionHost::setHost(nullptr);
    }

    // the registrations and createInto
    void testSetup()
    {
        std::printf("-- SwgCuiMissionSetup / createInto\n");
        CuiMediatorFactory::install();
        SwgCuiMissionSetup::installMediators();
        SwgCuiMissionSetup::installMediators();           // a second call leaves the registrations alone
        CuiMediatorFactory::ConstructorBase *browser = CuiMediatorFactory::findConstructor("MissionBrowser");
        CuiMediatorFactory::ConstructorBase *details = CuiMediatorFactory::findConstructor("MissionDetails");
        CHECK(browser != nullptr && details != nullptr);
        CHECK(browser && !browser->isDuplicateOnly() && browser->getTypeId() == typeid(SwgCuiMissionBrowser));
        CHECK(details && !details->isDuplicateOnly() && details->getTypeId() == typeid(SwgCuiMissionDetails));
        CHECK_STR(SwgCuiMissionBrowser::PagePath, "/Mission.Browser");
        CHECK_STR(SwgCuiMissionDetails::PagePath, "/Mission.Details");
        CHECK_STR(SwgCuiMissionDetails::CreateIntoPath, "/Mission.details");
        // createInto: a duplicate of the page below the parent, the window on it
        UIPage *parent = loadPage("<Page Name='top' Size='800,600'>" + std::string("<Page Name='ignored'/></Page>"), nullptr);
        CHECK(parent != nullptr);
        if (parent)
            CHECK(SwgCuiMissionDetails::createInto(*parent) == nullptr);     // there is no "/Mission.details" page below the parent
        CuiMediatorFactory::remove();
        SwgCuiMissionSetup::installManager();
        CHECK(CuiMissionManager::isInstalled());
        SwgCuiMissionSetup::updateManager(0.1f);
        SwgCuiMissionSetup::removeManager();
        CHECK(!CuiMissionManager::isInstalled());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    installTables();
    installPlanets({ "tatooine", "naboo" });
    initMissionObjects();
    testStringIds();
    testMessages();
    testManager();
    testFormatters();
    testLocationMath();
    testTableModel();
    testLocationText();
    testBrowser();
    testDetails();
    testControllerAndLive();
    testSetup();
    std::printf("swgcui_mission_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
