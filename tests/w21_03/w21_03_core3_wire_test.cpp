// w21_03_core3_wire_test -- the mission terminal and image designer messages exactly as the Core3 server reads and writes them.
// The readers and writers below are written from Core3's packet classes and not from the client's own message classes
// (ObjectControllerMessage.h, MissionListRequestCallback.h, MissionAcceptCallback.h, MissionAbortCallback.h, MissionManagerImplementation.cpp's handlers, ImageDesignMessage.h,
// ImageDesignChangeMessageCallback.h, ImageDesignRejectMessageCallback.h, ImageDesignData.h, PopulateMissionBrowserMessage.h, ZonePacketHandler.cpp's registrations).
//
//   1. image design, client to server   the ImageDesignChange (0x238) / ImageDesignReject (0x239) messages the designer and recipient windows send (SwgCuiImageDesignerHost's default
//                                       wire form, ImageDesignerMessages::makeWireData) read back with Core3's ImageDesignData::parse field for field, and the bytes are consumed to the end
//   2. image design, server to client   Core3's ImageDesignStartMessage decodes to the start payload the controller dispatch (0x23a) turns into the HUD action
//   3. missions, client to server       MissionListRequest (0xf5), MissionAccept (0xf9) and MissionAbort (0x142) as Core3's callbacks parse them; Core3 registers no callback for the
//                                       details request (0xf7) -- the manager's requestDetails has no caller in the original client either
//   4. missions, server to client       Core3's accept response (0xfa: the mission id, 0x01, the terminal index) and abort response (0x142: the mission id) become the manager's queue data;
//                                       the empty PopulateMissionBrowserMessage Core3 declares decodes to an empty list
// No client install is needed.
#include "TestHarness.h"

#include "Archive.h"
#include "ByteStream.h"
#include "ControllerPayloads.h"
#include "GameNetworkMessage.h"
#include "ImageDesignerMessages.h"
#include "MissionMessages.h"
#include "ObjControllerMessages.h"
#include "WorldControllerMessages.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // ---- Core3 / engine3 BaseMessage: little endian, ascii = u16 length + bytes ------------------------------------------------------------------------------------------
    struct Core3Packet
    {
        std::vector<uint8_t> b;
        void insertByte(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void insertShort(unsigned v) { insertByte(v & 0xff); insertByte((v >> 8) & 0xff); }
        void insertInt(uint32_t v) { insertShort(v & 0xffff); insertShort(v >> 16); }
        void insertLong(uint64_t v) { insertInt(static_cast<uint32_t>(v & 0xffffffffull)); insertInt(static_cast<uint32_t>(v >> 32)); }
        void insertAscii(const std::string &s) { insertShort(static_cast<unsigned>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    };

    // ObjectControllerMessage(objid, header1, header2): short 5, the crc, two headers, the actor, an int 0 (the value)
    Core3Packet controller(uint64_t objid, uint32_t header1, uint32_t header2)
    {
        Core3Packet p;
        p.insertShort(0x05);
        p.insertInt(0x80CE5E46);
        p.insertInt(header1);
        p.insertInt(header2);
        p.insertLong(objid);
        p.insertInt(0);
        return p;
    }

    Archive::ByteStream stream(const std::vector<uint8_t> &bytes) { return Archive::ByteStream(bytes.data(), bytes.size()); }

    // Message::parseX of engine3: the reader a callback's parse(Message *) uses
    struct Core3Reader
    {
        explicit Core3Reader(const std::vector<uint8_t> &bytes) : b(bytes), off(0), overrun(false) {}
        uint8_t parseByte() { if (off + 1 > b.size()) { overrun = true; return 0; } return b[off++]; }
        uint32_t parseShort() { const uint32_t lo = parseByte(); return lo | (parseByte() << 8); }
        uint32_t parseInt() { const uint32_t lo = parseShort(); return lo | (parseShort() << 16); }
        uint64_t parseLong() { const uint64_t lo = parseInt(); return lo | (static_cast<uint64_t>(parseInt()) << 32); }
        float parseFloat() { const uint32_t v = parseInt(); float f; std::memcpy(&f, &v, 4); return f; }
        std::string parseAscii()
        {
            const uint32_t n = parseShort();
            std::string s;
            for (uint32_t i = 0; i < n; ++i)
                s.push_back(static_cast<char>(parseByte()));
            return s;
        }
        void shiftOffset(size_t n) { off += n; if (off > b.size()) overrun = true; }
        size_t remaining() const { return b.size() - off; }
        const std::vector<uint8_t> &b;
        size_t off;
        bool overrun;
    };

    // ImageDesignData::parse (ImageDesignData.h)
    struct Core3ImageDesignData
    {
        std::string hairTemplate, customization, holoEmote;
        uint32_t sessionID = 0, timestamp = 0, requiredPayment = 0, offeredPayment = 0, targetAccepted = 0;
        uint32_t bodySkillMod = 0, faceSkillMod = 0, markingsSkillMod = 0, hairSkillMod = 0;
        uint8_t designerAccepted = 0, statMigrationRequested = 0;
        std::map<std::string, float> bodyAttributes;
        std::map<std::string, uint32_t> colorAttributes;

        void parse(Core3Reader &m)
        {
            hairTemplate = m.parseAscii();
            customization = m.parseAscii();
            sessionID = m.parseInt();
            timestamp = m.parseInt();
            requiredPayment = m.parseInt();
            offeredPayment = m.parseInt();
            designerAccepted = m.parseByte();
            targetAccepted = m.parseInt();
            statMigrationRequested = m.parseByte();
            bodySkillMod = m.parseInt();
            faceSkillMod = m.parseInt();
            markingsSkillMod = m.parseInt();
            hairSkillMod = m.parseInt();
            int size = static_cast<int>(m.parseInt());
            for (int i = 0; i < size && !m.overrun; ++i)
            {
                const std::string attr = m.parseAscii();
                bodyAttributes[attr] = m.parseFloat();
            }
            size = static_cast<int>(m.parseInt());
            for (int i = 0; i < size && !m.overrun; ++i)
            {
                const std::string attr = m.parseAscii();
                colorAttributes[attr] = m.parseInt();
            }
            holoEmote = m.parseAscii();
        }
    };

    // ImageDesignChangeMessageCallback::parse / ImageDesignRejectMessageCallback::parse, after ObjectControllerMessageCallback consumed the three header fields
    struct Core3ImageDesignCallback
    {
        uint64_t designerID = 0, targetID = 0, tentID = 0;
        uint8_t type = 0;
        Core3ImageDesignData data;
        void parse(Core3Reader &m)
        {
            m.shiftOffset(4);                       // "?Not sure this should be here."
            designerID = m.parseLong();
            targetID = m.parseLong();
            tentID = m.parseLong();
            type = m.parseByte();
            data.parse(m);
        }
    };

    // the header ObjectControllerMessageCallback::parse reads: the flags, the message type, the object id (the short and the crc are consumed by the packet handler)
    bool readControllerHeader(Core3Reader &m, uint32_t &header1, uint32_t &type, uint64_t &objid)
    {
        if (m.parseShort() != 5 || m.parseInt() != 0x80CE5E46u)
            return false;
        header1 = m.parseInt();
        type = m.parseInt();
        objid = m.parseLong();
        return !m.overrun;
    }

    std::vector<uint8_t> bytesOf(const ObjControllerMessage &message)
    {
        Archive::ByteStream out;
        message.pack(out);
        return std::vector<uint8_t>(out.getBuffer(), out.getBuffer() + out.getSize());
    }

    // =========================================================================================================================================================== 1
    ImageDesignChangeFields sampleFields()
    {
        ImageDesignChangeFields f;
        f.designerId = NetworkId(1001);
        f.recipientId = NetworkId(1002);
        f.terminalId = NetworkId(7777);
        f.newHairSet = true;
        f.newHairAsset = "object/tangible/hair/human/hair_human_male_s05.iff";
        f.hairCustomizationData = "\xc2\x02\x04";
        f.designType = 2;
        f.startingTime = 1700000123;
        f.designerRequiredCredits = 250;
        f.recipientPaidCredits = 300;
        f.accepted = true;
        f.origin = 1;
        f.statMigration = true;
        f.bodySkillMod = 5;
        f.faceSkillMod = 4;
        f.markingsSkillMod = 3;
        f.hairSkillMod = 2;
        f.morphParameterChanges["height"] = 0.75f;
        f.morphParameterChanges["nose_width"] = 0.125f;
        f.indexParameterChanges["hair_color"] = 6;
        f.indexParameterChanges["skin"] = 11;
        f.holoEmote = "holoEmoteHearts";
        return f;
    }

    void checkImageDesignCallback(int messageId)
    {
        const ImageDesignChangeFields f = sampleFields();
        const ObjControllerMessage message(0x23, 1001, ImageDesignerMessages::makeWireData(f, messageId));
        const std::vector<uint8_t> bytes = bytesOf(message);
        Core3Reader r(bytes);
        uint32_t header1 = 0, type = 0;
        uint64_t objid = 0;
        CHECK(readControllerHeader(r, header1, type, objid));
        CHECK_EQ(header1, 0x23u);                                                    // 0x23 = the client command bits: reliable, to the authoritative server
        CHECK_EQ(type, static_cast<uint32_t>(messageId));
        CHECK(objid == 1001);
        Core3ImageDesignCallback c;
        c.parse(r);
        CHECK(!r.overrun);
        CHECK_EQ(r.remaining(), size_t(0));                                          // Core3's parse reads exactly the bytes the client wrote
        CHECK(c.designerID == 1001 && c.targetID == 1002 && c.tentID == 7777);
        CHECK_EQ(static_cast<int>(c.type), 1);                                       // the byte after the tent (the new hair flag of the original's pack function)
        CHECK_EQ(c.data.hairTemplate, f.newHairAsset);
        CHECK_EQ(c.data.customization, f.hairCustomizationData);
        CHECK_EQ(c.data.sessionID, 2u);                                              // the design type
        CHECK_EQ(c.data.timestamp, static_cast<uint32_t>(f.startingTime));
        CHECK_EQ(c.data.requiredPayment, 250u);
        CHECK_EQ(c.data.offeredPayment, 300u);
        CHECK_EQ(static_cast<int>(c.data.designerAccepted), 1);
        CHECK_EQ(c.data.targetAccepted, 1u);                                         // the origin: 1 = sent by the recipient
        CHECK_EQ(static_cast<int>(c.data.statMigrationRequested), 1);
        CHECK(c.data.bodySkillMod == 5 && c.data.faceSkillMod == 4 && c.data.markingsSkillMod == 3 && c.data.hairSkillMod == 2);
        CHECK(c.data.bodyAttributes.size() == 2 && c.data.bodyAttributes["height"] == 0.75f && c.data.bodyAttributes["nose_width"] == 0.125f);
        CHECK(c.data.colorAttributes.size() == 2 && c.data.colorAttributes["hair_color"] == 6 && c.data.colorAttributes["skin"] == 11);
        CHECK_EQ(c.data.holoEmote, std::string("holoEmoteHearts"));
    }

    void testImageDesignClientToServer()
    {
        std::printf("-- the ImageDesignChange / ImageDesignReject messages read back with Core3's ImageDesignData::parse\n");
        checkImageDesignCallback(0x238);
        checkImageDesignCallback(0x239);

        // an empty session (nothing designed yet): Core3 reads two zero counts and an empty holo emote
        ImageDesignChangeFields empty;
        empty.designerId = NetworkId(1001);
        empty.recipientId = NetworkId(1001);
        const ObjControllerMessage message(0x23, 1001, ImageDesignerMessages::makeWireData(empty, 0x238));
        const std::vector<uint8_t> bytes = bytesOf(message);
        Core3Reader r(bytes);
        uint32_t header1 = 0, type = 0;
        uint64_t objid = 0;
        CHECK(readControllerHeader(r, header1, type, objid));
        Core3ImageDesignCallback c;
        c.parse(r);
        CHECK(!r.overrun && r.remaining() == 0 && c.designerID == 1001 && c.targetID == 1001 && c.tentID == 0);
        CHECK(c.data.bodyAttributes.empty() && c.data.colorAttributes.empty() && c.data.holoEmote.empty() && c.data.hairTemplate.empty());
    }

    // =========================================================================================================================================================== 2
    void testImageDesignStart()
    {
        std::printf("-- Core3's ImageDesignStartMessage (controller message 0x23a)\n");
        // ImageDesignStartMessage(object, designer, targetPlayer, tentID, holoemote): ObjectControllerMessage(object, 0x1B, 0x23A), then the designer, the target, the tent, the ascii holo emote
        Core3Packet p = controller(1001, 0x1B, 0x23A);
        p.insertLong(1001);              // the image designer
        p.insertLong(1002);              // the image design target
        p.insertLong(7777);              // the tent
        p.insertAscii("holoEmoteHearts");
        Archive::ByteStream bs = stream(p.b);
        Archive::ReadIterator ri = bs.begin();
        const ObjControllerMessage message(ri);
        CHECK_EQ(message.getMessageId(), 0x23A);
        CHECK(message.getActorId() == 1001);
        CHECK_EQ(message.getFlags(), 0x1Bu);
        const ImageDesignStartData *const start = message.dataAs<ImageDesignStartData>();
        CHECK(start != nullptr);
        if (start)
        {
            CHECK(start->designer == 1001 && start->recipient == 1002 && start->terminal == 7777);
            CHECK_EQ(start->data, std::string("holoEmoteHearts"));
        }
        CHECK_EQ(ri.getSize(), size_t(0));

        // the empty holo emote Core3 sends when no holo emote was bought
        Core3Packet q = controller(1001, 0x1B, 0x23A);
        q.insertLong(1001);
        q.insertLong(1001);
        q.insertLong(0);
        q.insertAscii("");
        Archive::ByteStream bs2 = stream(q.b);
        Archive::ReadIterator ri2 = bs2.begin();
        const ObjControllerMessage message2(ri2);
        const ImageDesignStartData *const start2 = message2.dataAs<ImageDesignStartData>();
        CHECK(start2 != nullptr && start2->terminal == 0 && start2->data.empty() && ri2.getSize() == 0);
    }

    // =========================================================================================================================================================== 3
    void testMissionRequests()
    {
        std::printf("-- MissionListRequest / MissionAccept / MissionAbort as Core3's callbacks parse them\n");
        // MissionListRequestCallback::parse: parseInt(); flags = parseByte(); seq = parseByte(); terminalObjectID = parseLong()
        {
            const MessageQueueMissionListRequest request(NetworkId(5555), 0, 9);
            const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(1001, MissionControllerMessage::ListRequest, &request);
            CHECK(wire != nullptr);
            if (wire)
            {
                const std::vector<uint8_t> bytes = bytesOf(*wire);
                Core3Reader r(bytes);
                uint32_t header1 = 0, type = 0;
                uint64_t objid = 0;
                CHECK(readControllerHeader(r, header1, type, objid));
                CHECK_EQ(type, 0xF5u);                                               // registered by ZonePacketHandler::registerObjectControllerMessages
                CHECK(objid == 1001);
                r.parseInt();
                const uint8_t flags = r.parseByte();
                const uint8_t seq = r.parseByte();
                const uint64_t terminal = r.parseLong();
                CHECK(!r.overrun && r.remaining() == 0);
                CHECK(flags == 0 && seq == 9 && terminal == 5555);
            }
        }
        // MissionAcceptCallback::parse: parseInt(); missionObjectID = parseLong(); terminalObjectID = parseLong(); terminalIndex = parseByte()
        {
            const MessageQueueMissionGenericRequest request(NetworkId(6001), NetworkId(5555), 3);
            const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(1001, MissionControllerMessage::AcceptRequest, &request);
            CHECK(wire != nullptr);
            if (wire)
            {
                const std::vector<uint8_t> bytes = bytesOf(*wire);
                Core3Reader r(bytes);
                uint32_t header1 = 0, type = 0;
                uint64_t objid = 0;
                CHECK(readControllerHeader(r, header1, type, objid));
                CHECK_EQ(type, 0xF9u);
                r.parseInt();
                const uint64_t mission = r.parseLong();
                const uint64_t terminal = r.parseLong();
                const uint8_t index = r.parseByte();
                CHECK(!r.overrun && r.remaining() == 0);
                CHECK(mission == 6001 && terminal == 5555 && index == 3);
            }
        }
        // MissionAbortCallback::parse: parseInt(); missionObjectID = parseLong()
        {
            const MessageQueueNetworkId request(NetworkId(6002));
            const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(1001, MissionControllerMessage::Abort, &request);
            CHECK(wire != nullptr);
            if (wire)
            {
                const std::vector<uint8_t> bytes = bytesOf(*wire);
                Core3Reader r(bytes);
                uint32_t header1 = 0, type = 0;
                uint64_t objid = 0;
                CHECK(readControllerHeader(r, header1, type, objid));
                CHECK_EQ(type, 0x142u);
                r.parseInt();
                const uint64_t mission = r.parseLong();
                CHECK(!r.overrun && r.remaining() == 0);
                CHECK(mission == 6002);
            }
        }
    }

    // =========================================================================================================================================================== 4
    void testMissionResponses()
    {
        std::printf("-- Core3's mission accept / abort responses and the empty PopulateMissionBrowserMessage\n");
        // MissionAcceptCallback::run: ObjectControllerMessage(player, 0x0B, 0xFA); insertLong(mission); insertByte(0x01); insertByte(terminalIndex)
        {
            Core3Packet p = controller(1001, 0x0B, 0xFA);
            p.insertLong(6001);
            p.insertByte(0x01);
            p.insertByte(4);
            Archive::ByteStream bs = stream(p.b);
            Archive::ReadIterator ri = bs.begin();
            const ObjControllerMessage message(ri);
            CHECK_EQ(message.getMessageId(), 0xFA);
            CHECK(ri.getSize() == 0);
            MessageQueue::Data *const data = MissionWire::makeResponseData(message);
            const MessageQueueMissionGenericResponse *const response = dynamic_cast<const MessageQueueMissionGenericResponse *>(data);
            CHECK(response != nullptr);
            if (response)
            {
                CHECK(response->getSuccess());
                CHECK_EQ(static_cast<int>(response->getSequenceId()), 4);               // the terminal index Core3 echoes is the manager's sequence id
                CHECK(response->getMissionId() == NetworkId(6001));
            }
            delete data;
        }
        // MissionAbortCallback::run: ObjectControllerMessage(player, 0x0B, 0x142); insertLong(mission)
        {
            Core3Packet p = controller(1001, 0x0B, 0x142);
            p.insertLong(6002);
            Archive::ByteStream bs = stream(p.b);
            Archive::ReadIterator ri = bs.begin();
            const ObjControllerMessage message(ri);
            CHECK_EQ(message.getMessageId(), 0x142);
            CHECK(ri.getSize() == 0);
            MessageQueue::Data *const data = MissionWire::makeResponseData(message);
            const MessageQueueNetworkId *const response = dynamic_cast<const MessageQueueNetworkId *>(data);
            CHECK(response != nullptr);
            if (response)
                CHECK(response->getId() == NetworkId(6002));
            delete data;
        }
        // PopulateMissionBrowserMessage(): insertShort(3); insertInt(0x88D9885C); insertInt(0) -- Core3 declares it and never sends it
        {
            Core3Packet p;
            p.insertShort(3);
            p.insertInt(0x88D9885C);
            p.insertInt(0);
            Archive::ByteStream bs = stream(p.b);
            Archive::ReadIterator ri = bs.begin();
            const PopulateMissionBrowserMessage message(ri);
            CHECK(message.getMissions().empty());
            CHECK_EQ(ri.getSize(), size_t(0));
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testImageDesignClientToServer();
    testImageDesignStart();
    testMissionRequests();
    testMissionResponses();
    std::printf("w21_03_core3_wire_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
