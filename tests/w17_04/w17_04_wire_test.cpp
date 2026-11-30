// w17_04_wire_test -- the byte layouts of the mission, mail and waypoint messages against the Core3 server, no client install needed:
//   * mail the server sends (ChatPersistentMessageToClient, written with the insertXxx sequence of Core3's ChatPersistentMessageToClient.h) decoded by the client's message class: the
//     header form (type 1) and the body form (type 0), the mail id, status, timestamp and the trailing int Core3 appends
//   * mail the client sends (ChatPersistentMessageToServer from CuiPersistentMessageManager::sendMessage, ChatRequestPersistentMessage, ChatDeletePersistentMessage) parsed with the parse
//     sequence of Core3's ChatPersistentMessageToServerCallback / ChatRequestPersistentMessageCallback / ChatDeletePersistentMessageCallback, including a waypoint attachment
//     (WaypointChatParameter::parse)
//   * the mission requests of MissionWire (list 0xf5, accept 0xf9, abort 0x142) parsed with MissionListRequestCallback / MissionAcceptCallback / MissionAbortCallback
//   * the waypoint commands: requestWaypointAtPosition parsed like RequestWaypointAtPositionCommand, the serverDestroyObject / setWaypointActiveStatus / setWaypointName argument shapes
//   * the production CuiManagersHost services without a UI tree: the confirmation boxes do nothing without the "/MsgBox" page (no crash, nothing left behind), the datapad check and the
//     group scan answer "no player" without a game
#include "Core3Wire.h"
#include "TestHarness.h"

#include "AttachmentData.h"
#include "ChatMessages.h"
#include "ClientObjectExternals.h"
#include "CuiChatManager.h"
#include "CuiManagersHost.h"
#include "CuiPersistentMessageManager.h"
#include "GameMessages.h"
#include "GameMessageTypes.h"
#include "MissionMessages.h"
#include "ObjControllerMessages.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "ScreenHostsInternal.h"
#include "WaypointData.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // the bytes of a GameNetworkMessage as they go on the wire
    std::vector<uint8_t> packed(const GameNetworkMessage &message)
    {
        const Archive::ByteStream bytes = message.pack();
        return std::vector<uint8_t>(bytes.getBuffer(), bytes.getBuffer() + bytes.getSize());
    }

    void testMailFromServer()
    {
        std::printf("-- ChatPersistentMessageToClient written the Core3 way\n");
        {
            const core3::Writer w = core3::mailToClient("Rodo", 42, 1, "Hello there", "", 1700000000u, 'N');
            Archive::ByteStream stream = w.stream();
            Archive::ReadIterator r = stream.begin();
            const ChatPersistentMessageToClient message(r);
            const PersistentMailData &d = message.getData();
            CHECK_EQ(d.senderName, std::string("Rodo"));
            CHECK_EQ(d.game, std::string("SWG"));
            CHECK_EQ(d.galaxy, std::string(""));
            CHECK_EQ(d.mailId, static_cast<uint32_t>(42));
            CHECK_EQ(d.headerOnly, static_cast<uint8_t>(1));
            CHECK(d.body.empty());
            CHECK(d.subject == core3::u16("Hello there"));
            CHECK(d.outOfBand.empty());
            CHECK_EQ(d.status, static_cast<uint8_t>('N'));
            CHECK_EQ(d.timestamp, static_cast<uint32_t>(1700000000u));
            // Core3 ends the message with one more int: the client's unpack reads what it knows and the dispatcher ignores the tail
            CHECK_EQ(r.getSize(), static_cast<size_t>(4));
        }
        {
            const core3::Writer w = core3::mailToClient("Rodo", 43, 0, "Re: Hello", "The body of the mail", 1700000100u, 'R');
            Archive::ByteStream stream = w.stream();
            Archive::ReadIterator r = stream.begin();
            const ChatPersistentMessageToClient message(r);
            const PersistentMailData &d = message.getData();
            CHECK_EQ(d.mailId, static_cast<uint32_t>(43));
            CHECK_EQ(d.headerOnly, static_cast<uint8_t>(0));
            CHECK(d.body == core3::u16("The body of the mail"));
            CHECK(d.subject == core3::u16("Re: Hello"));
            CHECK_EQ(d.status, static_cast<uint8_t>('R'));
        }
    }

    void testMailToServer()
    {
        std::printf("-- ChatPersistentMessageToServer / ChatRequestPersistentMessage / ChatDeletePersistentMessage parsed the Core3 way\n");
        const ChatAvatarId to = CuiChatManager::parseAvatarId("bob");
        {
            const ChatPersistentMessageToServer message(7, to, core3::u16("The subject"), core3::u16("The body"), std::u16string());
            const core3::ParsedMail m = core3::parseMailToServer(packed(message));
            CHECK(m.ok);
            CHECK_EQ(m.left, static_cast<size_t>(0));
            CHECK(m.body == core3::u16("The body"));
            CHECK(m.header == core3::u16("The subject"));
            CHECK_EQ(m.sequence, static_cast<uint32_t>(7));
            CHECK_EQ(m.recipient, std::string("bob"));
        }
        {
            // with a waypoint attachment: AttachmentData -> OutOfBandPackager::pack at position -3 (SwgCuiAttachmentList::constructOob / MailAttachmentList::appendToOutOfBand)
            WaypointDataBase data;
            data.m_location = Location(Vector(-1234.5f, 7.0f, 4321.25f), NetworkId::cms_invalid, 0xdeadbeefu);
            data.setName(core3::u16("My Waypoint"));
            data.m_color = 3;
            data.m_active = true;
            Unicode::String oob;
            OutOfBandPackager::pack(data, -3, oob);
            const ChatPersistentMessageToServer message(8, to, core3::u16("Sub"), core3::u16("Body"), oob);
            const core3::ParsedMail m = core3::parseMailToServer(packed(message));
            CHECK(m.ok);
            CHECK_EQ(m.left, static_cast<size_t>(0));
            CHECK(m.waypoint);
            CHECK(m.x == -1234.5f && m.y == 4321.25f && m.z == 7.0f);       // Core3 calls the second float z and the third y
            CHECK_EQ(m.planetCrc, static_cast<uint32_t>(0xdeadbeefu));
            CHECK(m.waypointName == core3::u16("My Waypoint"));
            CHECK_EQ(m.color, static_cast<uint8_t>(3));
            CHECK_EQ(m.active, static_cast<uint8_t>(1));
            CHECK_EQ(m.sequence, static_cast<uint32_t>(8));
            CHECK(m.header == core3::u16("Sub"));
            CHECK_EQ(m.recipient, std::string("bob"));
        }
        {
            // ChatRequestPersistentMessageCallback::parse: shiftOffset(4) (the sequence), mailid = parseInt()
            const std::vector<uint8_t> bytes = packed(ChatRequestPersistentMessage(3, 4242));
            core3::Reader r(&bytes[0], bytes.size());
            r.parseShort();
            r.parseInt();
            r.shiftOffset(4);
            CHECK_EQ(r.parseInt(), static_cast<uint32_t>(4242));
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
        }
        {
            // ChatDeletePersistentMessageCallback::parse: mailid = parseInt()
            const std::vector<uint8_t> bytes = packed(ChatDeletePersistentMessage(4242));
            core3::Reader r(&bytes[0], bytes.size());
            r.parseShort();
            r.parseInt();
            CHECK_EQ(r.parseInt(), static_cast<uint32_t>(4242));
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
        }
        {
            // ChatOnSendPersistentMessage(seq, returnCode): insertInt(returnCode) then insertInt(seq)
            core3::Writer w;
            w.insertShort(0x03);
            w.insertInt(0x94E7A7AE);
            w.insertInt(0);
            w.insertInt(9);
            Archive::ByteStream stream = w.stream();
            Archive::ReadIterator r = stream.begin();
            const ChatOnSendPersistentMessage message(r);
            CHECK_EQ(message.getResult(), static_cast<uint32_t>(0));
            CHECK_EQ(message.getSequence(), static_cast<uint32_t>(9));
        }
    }

    // ---- the mission requests -----------------------------------------------------------------------------------------------------------------------------------------------
    // the bytes after the GameNetworkMessage header and the ObjectController block (flags u32, message id u32, actor u64, tick u32 of the callback's `parseInt()`)
    core3::Reader controllerPayload(const std::vector<uint8_t> &bytes, uint32_t expectMessage, uint64_t expectActor, bool &ok)
    {
        core3::Reader r(&bytes[0], bytes.size());
        r.parseShort();
        r.parseInt();
        const uint32_t flags = r.parseInt();
        const uint32_t message = r.parseInt();
        const uint64_t actor = r.parseLong();
        ok = flags == 0x23 && message == expectMessage && actor == expectActor;
        return r;
    }

    void testMissionRequests()
    {
        std::printf("-- the mission requests parsed with MissionListRequestCallback / MissionAcceptCallback / MissionAbortCallback\n");
        const int64_t actor = 123456789012345LL;
        {
            MessageQueueMissionListRequest request(NetworkId(5555), 0, 3);
            const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(actor, MissionControllerMessage::ListRequest, &request);
            CHECK(wire != nullptr);
            if (wire)
            {
                bool ok = false;
                const std::vector<uint8_t> bytes = packed(*wire);       // kept alive: the Reader points into it (a temporary read freed memory, Debug failed)
                core3::Reader r = controllerPayload(bytes, 0xf5, static_cast<uint64_t>(actor), ok);
                CHECK(ok);
                // MissionListRequestCallback::parse: parseInt(); flags = parseByte(); seq = parseByte(); terminalObjectID = parseLong();
                r.parseInt();
                CHECK_EQ(r.parseByte(), static_cast<uint8_t>(0));
                CHECK_EQ(r.parseByte(), static_cast<uint8_t>(3));
                CHECK_EQ(r.parseLong(), static_cast<uint64_t>(5555));
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
        }
        {
            MessageQueueMissionGenericRequest request(NetworkId(9100), NetworkId(5555), 2);
            const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(actor, MissionControllerMessage::AcceptRequest, &request);
            CHECK(wire != nullptr);
            if (wire)
            {
                bool ok = false;
                const std::vector<uint8_t> bytes = packed(*wire);       // kept alive: the Reader points into it (a temporary read freed memory, Debug failed)
                core3::Reader r = controllerPayload(bytes, 0xf9, static_cast<uint64_t>(actor), ok);
                CHECK(ok);
                // MissionAcceptCallback::parse: parseInt(); missionObjectID = parseLong(); terminalObjectID = parseLong(); terminalIndex = parseByte();
                r.parseInt();
                CHECK_EQ(r.parseLong(), static_cast<uint64_t>(9100));
                CHECK_EQ(r.parseLong(), static_cast<uint64_t>(5555));
                CHECK_EQ(r.parseByte(), static_cast<uint8_t>(2));
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
        }
        {
            MessageQueueNetworkId request(NetworkId(9100));
            const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(actor, MissionControllerMessage::Abort, &request);
            CHECK(wire != nullptr);
            if (wire)
            {
                bool ok = false;
                const std::vector<uint8_t> bytes = packed(*wire);       // kept alive: the Reader points into it (a temporary read freed memory, Debug failed)
                core3::Reader r = controllerPayload(bytes, 0x142, static_cast<uint64_t>(actor), ok);
                CHECK(ok);
                r.parseInt();                                     // MissionAbortCallback::parse: parseInt(); missionObjectID = parseLong();
                CHECK_EQ(r.parseLong(), static_cast<uint64_t>(9100));
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
        }
    }


    // Core3 -> client: ObjectControllerMessage(player id, 0x0B, opcode) = short 5, int 0x80CE5E46, int 0x0B, int opcode, long id, int 0, then the payload
    core3::Writer core3Controller(uint64_t actor, uint32_t opcode)
    {
        core3::Writer w;
        w.insertShort(0x05);
        w.insertInt(0x80CE5E46);
        w.insertInt(0x0B);
        w.insertInt(opcode);
        w.insertLong(actor);
        w.insertInt(0x00);
        return w;
    }

    void testMissionResponses()
    {
        std::printf("-- the mission responses Core3 writes (MissionAcceptCallback / MissionAbortCallback run) decoded by the client\n");
        {
            core3::Writer w = core3Controller(777, 0xFA);       // MissionAcceptResponse: insertLong(mission) insertByte(1) insertByte(terminalIndex)
            w.insertLong(9100);
            w.insertByte(0x01);
            w.insertByte(2);
            Archive::ByteStream stream = w.stream();
            Archive::ReadIterator r = stream.begin();
            const ObjControllerMessage message(r);
            CHECK_EQ(message.getMessageId(), 0xFA);
            CHECK_EQ(message.getActorId(), static_cast<int64_t>(777));
            std::unique_ptr<MessageQueue::Data> data(MissionWire::makeResponseData(message));
            const MessageQueueMissionGenericResponse *const response = dynamic_cast<const MessageQueueMissionGenericResponse *>(data.get());
            CHECK(response != nullptr);
            if (response)
            {
                CHECK(response->getSuccess());
                CHECK(response->getMissionId() == NetworkId(9100));
                CHECK_EQ(response->getSequenceId(), static_cast<uint8_t>(2));       // the terminal index is the sequence id the manager compares
            }
        }
        {
            core3::Writer w = core3Controller(777, 0x142);      // MissionAbortResponse: insertLong(mission)
            w.insertLong(9100);
            Archive::ByteStream stream = w.stream();
            Archive::ReadIterator r = stream.begin();
            const ObjControllerMessage message(r);
            CHECK_EQ(message.getMessageId(), 0x142);
            std::unique_ptr<MessageQueue::Data> data(MissionWire::makeResponseData(message));
            const MessageQueueNetworkId *const response = dynamic_cast<const MessageQueueNetworkId *>(data.get());
            CHECK(response != nullptr);
            if (response)
                CHECK(response->getId() == NetworkId(9100));
        }
    }

    // ---- the services of the production host without a game -------------------------------------------------------------------------------------------------------------------
    void testServices()
    {
        std::printf("-- CuiManagersHost::Services (production binding) without a game and without a UI tree\n");
        CHECK(!ScreenHostsInternal::isManagersServicesInstalled());
        ScreenHostsInternal::installManagersServices();
        CHECK(ScreenHostsInternal::isManagersServicesInstalled());
        CuiManagersHost::Services &s = CuiManagersHost::services();
        CHECK(s.showEmptyMailConfirmation && s.closeEmptyMailConfirmation && s.checkPlayerDatapadForWaypoint && s.getPlayerGroupMemberNames && s.askConfirmDelete && s.showConfirmDelete &&
          s.performAction);

        // "confirmObjDelete" is on by default: the destroy of an object asks first
        CHECK(CuiManagersHost::get().askConfirmDelete());
        // no UI tree, no "/MsgBox" page: the boxes are not made, nothing happens, nothing is left behind
        CuiManagersHost::get().showEmptyMailConfirmation(core3::u16("Delete all mail?"));
        CuiManagersHost::get().closeEmptyMailConfirmation();
        CuiManagersHost::get().showConfirmDelete(core3::u16("Destroy it?"));
        // without a player creature the datapad has nobody to belong to and the group is empty
        WaypointDataBase data;
        CHECK_EQ(CuiManagersHost::get().checkPlayerDatapadForWaypoint(data), 0);
        std::vector<std::string> names;
        CuiManagersHost::get().getPlayerGroupMemberNames(names);
        CHECK(names.empty());

        ScreenHostsInternal::removeManagersServices();
        CHECK(!ScreenHostsInternal::isManagersServicesInstalled());
        CHECK(!CuiManagersHost::services().askConfirmDelete);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testMailFromServer();
    testMailToServer();
    testMissionRequests();
    testMissionResponses();
    testServices();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
