// Core3Wire.h -- the byte layouts the Core3 server writes and reads for the missions, groups, mail and waypoints, written here INDEPENDENTLY
// of the client's own message classes: each writer follows the insertXxx calls of the Core3 source named next to it, each reader follows the parseXxx calls of the Core3
// callback.  The tests feed these bytes to the client classes and parse the client's bytes with these readers, so a layout error of the client cannot hide behind itself.
//
// Core3 sources (MMOCoreORB/src/server): zone/packets/mission/MissionObjectMessage3.h, MissionObjectMessage6.h, zone/packets/group/GroupObjectMessage6.h,
// GroupObjectDeltaMessage6.h, zone/packets/creature/CreatureObjectDeltaMessage6.h (updateGroupID 0x06, updateInviterId 0x07), zone/packets/chat/ChatPersistentMessageToClient.h,
// ChatPersistentMessageToServerCallback.h, ChatOnSendPersistentMessage.h, ChatRequestPersistentMessageCallback.h, ChatDeletePersistentMessageCallback.h,
// zone/packets/object/MissionListRequestCallback.h, MissionAcceptCallback.h, MissionAbortCallback.h, zone/objects/creature/commands/RequestWaypointAtPositionCommand.h,
// SetWaypointNameCommand.h, SetWaypointActiveStatusCommand.h.
#pragma once

#include "ByteStream.h"
#include "Unicode.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace core3
{
    // the BaseMessage inserts (little endian, strings as u16 length + bytes, unicode as u32 length + u16 characters)
    class Writer
    {
    public:
        void insertByte(uint8_t v) { m_bytes.push_back(v); }
        void insertShort(uint16_t v) { raw(&v, 2); }
        void insertInt(uint32_t v) { raw(&v, 4); }
        void insertLong(uint64_t v) { raw(&v, 8); }
        void insertFloat(float v) { raw(&v, 4); }
        void insertAscii(const std::string &s)
        {
            insertShort(static_cast<uint16_t>(s.size()));
            m_bytes.insert(m_bytes.end(), s.begin(), s.end());
        }
        void insertUnicode(const std::u16string &s)
        {
            insertInt(static_cast<uint32_t>(s.size()));
            for (size_t i = 0; i < s.size(); ++i)
                insertShort(static_cast<uint16_t>(s[i]));
        }
        void insertUnicode(const std::string &s) { insertUnicode(std::u16string(s.begin(), s.end())); }
        // BaseMessage::insertStringId(file, key): the ascii file, an int 0, the ascii key (MissionObjectMessage3 inserts the description and title this way)
        void insertStringId(const std::string &file, const std::string &key)
        {
            insertAscii(file);
            insertInt(0);
            insertAscii(key);
        }
        const std::vector<uint8_t> &bytes() const { return m_bytes; }
        Archive::ByteStream stream() const
        {
            return Archive::ByteStream(m_bytes.empty() ? nullptr : &m_bytes[0], m_bytes.size());
        }

    private:
        void raw(const void *p, size_t n)
        {
            const uint8_t *b = static_cast<const uint8_t *>(p);
            m_bytes.insert(m_bytes.end(), b, b + n);
        }
        std::vector<uint8_t> m_bytes;
    };

    // the matching parse calls of Message (ObjectInputStream style)
    class Reader
    {
    public:
        Reader(const uint8_t *data, size_t size) : m_data(data), m_size(size), m_offset(0), m_error(false) {}
        uint8_t parseByte() { return static_cast<uint8_t>(read<uint8_t>()); }
        uint16_t parseShort() { return read<uint16_t>(); }
        uint32_t parseInt() { return read<uint32_t>(); }
        uint64_t parseLong() { return read<uint64_t>(); }
        float parseFloat() { return read<float>(); }
        std::string parseAscii()
        {
            const uint16_t n = parseShort();
            std::string s;
            if (m_offset + n <= m_size)
                s.assign(reinterpret_cast<const char *>(m_data + m_offset), n);
            else
                m_error = true;
            m_offset += n;
            return s;
        }
        std::u16string parseUnicode()
        {
            const uint32_t n = parseInt();
            std::u16string s;
            for (uint32_t i = 0; i < n && !m_error; ++i)
                s.push_back(static_cast<char16_t>(parseShort()));
            return s;
        }
        void shiftOffset(size_t n)
        {
            m_offset += n;
            if (m_offset > m_size)
                m_error = true;
        }
        size_t getOffset() const { return m_offset; }
        size_t remaining() const { return m_offset <= m_size ? m_size - m_offset : 0; }
        bool failed() const { return m_error; }

    private:
        template <typename T> T read()
        {
            T v = T();
            if (m_offset + sizeof(T) <= m_size)
                std::memcpy(&v, m_data + m_offset, sizeof(T));
            else
                m_error = true;
            m_offset += sizeof(T);
            return v;
        }
        const uint8_t *m_data;
        size_t m_size;
        size_t m_offset;
        bool m_error;
    };

    inline std::u16string u16(const std::string &s) { return std::u16string(s.begin(), s.end()); }

    // a Core3 location block: insertFloat(x) insertFloat(z) insertFloat(y) insertLong(cell) insertInt(planetCrc)  (MissionObjectMessage3: start / end location, waypoint)
    inline void insertLocation(Writer &w, float x, float z, float y, uint64_t cell, uint32_t planetCrc)
    {
        w.insertFloat(x);
        w.insertFloat(z);
        w.insertFloat(y);
        w.insertLong(cell);
        w.insertInt(planetCrc);
    }

    struct MissionBaseline3
    {
        std::string objectNameFile, objectNameKey;       // insertStringId(mi->getObjectName())
        std::u16string customName;                       // insertCustomName
        int32_t difficulty = 0;
        float endX = 0, endY = 0;
        uint32_t endPlanetCrc = 0;
        std::u16string creator;
        int32_t reward = 0;
        float startX = 0, startY = 0;
        uint32_t startPlanetCrc = 0;
        uint32_t targetTemplateCrc = 0;
        std::string descriptionFile, descriptionKey, titleFile, titleKey;
        uint32_t refreshCounter = 0;
        uint32_t typeCrc = 0;
        std::string targetName;
        // the waypoint (WaypointObject::insertToMessage): int appearance crc (0), the location block, name, object id, colour, active
        bool hasWaypoint = false;
        float wpX = 0, wpY = 0;
        uint32_t wpPlanetCrc = 0;
        std::u16string wpName;
        uint64_t wpObjectId = 0;
        uint8_t wpColor = 0;
        uint8_t wpActive = 1;
    };

    // MissionObjectMessage3: the package 3 values (the operand count 0x11 first)
    inline Writer missionBaseline3(const MissionBaseline3 &m)
    {
        Writer w;
        w.insertShort(0x11);
        w.insertFloat(1.0f);                                      // complexity
        w.insertStringId(m.objectNameFile, m.objectNameKey);       // the object name
        w.insertUnicode(m.customName);                             // insertCustomName
        w.insertInt(0);                                            // volume
        w.insertInt(0);                                            // unused
        w.insertInt(static_cast<uint32_t>(m.difficulty));
        insertLocation(w, m.endX, 0, m.endY, 0, m.endPlanetCrc);
        w.insertUnicode(m.creator);
        w.insertInt(static_cast<uint32_t>(m.reward));
        insertLocation(w, m.startX, 0, m.startY, 0, m.startPlanetCrc);
        w.insertInt(m.targetTemplateCrc);
        w.insertStringId(m.descriptionFile, m.descriptionKey);
        w.insertStringId(m.titleFile, m.titleKey);
        w.insertInt(m.refreshCounter);
        w.insertInt(m.typeCrc);
        w.insertAscii(m.targetName);
        if (!m.hasWaypoint)
        {
            w.insertInt(0);
            w.insertFloat(0);
            w.insertFloat(0);
            w.insertFloat(0);
            w.insertLong(0);
            w.insertInt(0);
            w.insertUnicode(std::u16string());
            w.insertLong(0);
            w.insertByte(0);
            w.insertByte(1);
        }
        else
        {
            w.insertInt(0);
            insertLocation(w, m.wpX, 0, m.wpY, 0, m.wpPlanetCrc);
            w.insertUnicode(m.wpName);
            w.insertLong(m.wpObjectId);
            w.insertByte(m.wpColor);
            w.insertByte(m.wpActive);
        }
        return w;
    }

    // MissionObjectMessage6: BaseLineMessage(oid, 'MISO', 6, 0x02) then insertInt(0x79)
    inline Writer missionBaseline6()
    {
        Writer w;
        w.insertShort(0x02);
        w.insertInt(0x79);
        return w;
    }

    // a delta of one variable of a package: [u16 count 1][u16 index][value]
    inline Writer deltaOf(uint16_t index)
    {
        Writer w;
        w.insertShort(1);
        w.insertShort(index);
        return w;
    }

    struct GroupMemberEntry
    {
        uint64_t id;
        std::string name;
    };

    // GroupObjectMessage6: BaseLineMessage(oid, 'GRUP', 6, 0x08): insertInt(0) (the base class variable), the member list (size, update counter, then id + name per member),
    // the ship list (size, counter, then the ship id and the index), the group name, the level (short), the formation crc, the master looter, the loot rule
    inline Writer groupBaseline6(const std::vector<GroupMemberEntry> &members, uint16_t level, uint64_t looter, uint32_t lootRule)
    {
        Writer w;
        w.insertShort(0x08);
        w.insertInt(0);
        w.insertInt(static_cast<uint32_t>(members.size()));
        w.insertInt(static_cast<uint32_t>(members.size()));          // list->getUpdateCounter()
        for (size_t i = 0; i < members.size(); ++i)
        {
            w.insertLong(members[i].id);
            w.insertAscii(members[i].name);
        }
        w.insertInt(static_cast<uint32_t>(members.size()));          // ships
        w.insertInt(static_cast<uint32_t>(members.size()));
        for (size_t i = 0; i < members.size(); ++i)
        {
            w.insertLong(0);
            w.insertInt(static_cast<uint32_t>(i));
        }
        w.insertAscii("");
        w.insertShort(level);
        w.insertInt(0);
        w.insertLong(looter);
        w.insertInt(lootRule);
        return w;
    }

    // GroupObjectDeltaMessage6 (the DeltaVector commands): index 1 = members.  cmd 1 = insert (initialUpdate), 0 = erase; `count` is the list size field of a DeltaVector update
    inline Writer groupMemberInsertDelta(uint32_t updateCounter, uint16_t position, const GroupMemberEntry &member)
    {
        Writer w = deltaOf(0x01);
        w.insertInt(1);                    // one command
        w.insertInt(updateCounter);
        w.insertByte(1);
        w.insertShort(position);
        w.insertLong(member.id);
        w.insertAscii(member.name);
        return w;
    }
    inline Writer groupMemberEraseDelta(uint32_t updateCounter, uint16_t position)
    {
        Writer w = deltaOf(0x01);
        w.insertInt(1);
        w.insertInt(updateCounter);
        w.insertByte(0);
        w.insertShort(position);
        return w;
    }

    // CreatureObjectDeltaMessage6::updateGroupID: addLongUpdate(0x06, groupId); updateInviterId: startUpdate(0x07) + insertLong(inviter) + insertLong(counter)
    inline Writer creatureGroupIdDelta(uint64_t groupId)
    {
        Writer w = deltaOf(0x06);
        w.insertLong(groupId);
        return w;
    }
    inline Writer creatureInviterDelta(uint64_t inviter, uint64_t counter)
    {
        Writer w = deltaOf(0x07);
        w.insertLong(inviter);
        w.insertLong(counter);
        return w;
    }

    // ---- Core3 -> client: ChatPersistentMessageToClient ---------------------------------------------------------------------------------------------------------------------
    // ChatPersistentMessageToClient(sender, mailid, type, subject, body, timestamp, status) of Core3
    inline Writer mailToClient(const std::string &sender, uint32_t mailId, uint8_t type, const std::string &subject, const std::string &body, uint32_t timestamp, char status)
    {
        Writer w;
        w.insertShort(0x02);
        w.insertInt(0x08485E17);           // CRC
        w.insertAscii(sender);
        w.insertAscii("SWG");
        w.insertAscii("");                 // galaxy
        w.insertInt(mailId);
        w.insertByte(type);
        if (type == 0x00)
            w.insertUnicode(body);
        else
            w.insertInt(0);
        w.insertUnicode(subject);
        w.insertInt(0);                    // empty chat parameter size
        w.insertByte(static_cast<uint8_t>(status));
        w.insertInt(timestamp);
        w.insertInt(0x00);
        return w;
    }


    // ---- client -> Core3: the callbacks' parse sequences --------------------------------------------------------------------------------------------------------------------
    struct ParsedMail
    {
        std::u16string body, header;
        std::string recipient;
        uint32_t sequence = 0;
        bool waypoint = false;
        float x = 0, z = 0, y = 0;
        uint32_t planetCrc = 0;
        std::u16string waypointName;
        uint64_t pointer = 0, cellId = 0;
        uint8_t color = 0, active = 0;
        bool ok = false;
        size_t left = 0;
    };

    // ChatPersistentMessageToServerCallback::parse + WaypointChatParameter::parse, on the bytes after the GameNetworkMessage header (a u16 member count and the u32 crc)
    inline ParsedMail parseMailToServer(const std::vector<uint8_t> &bytes)
    {
        ParsedMail m;
        Reader r(&bytes[0], bytes.size());
        r.parseShort();                                   // member count
        r.parseInt();                                     // message crc
        m.body = r.parseUnicode();
        const int parametersSize = static_cast<int>(r.parseInt()) * 2;
        if (parametersSize > 0)
        {
            const size_t initialOffset = r.getOffset();
            while (r.getOffset() < initialOffset + static_cast<size_t>(parametersSize) && !r.failed())
            {
                const uint16_t appendedByte = r.parseShort();
                r.shiftOffset(1);                         // the initial type byte
                const int type = static_cast<int>(r.parseInt());
                if (static_cast<uint32_t>(type) == 0xFFFFFFFDu)   // ChatParameter::WAYPOINT (the position -3 of the client)
                {
                    r.parseInt();                         // unknownInt
                    m.x = r.parseFloat();
                    m.z = r.parseFloat();
                    m.y = r.parseFloat();
                    m.pointer = r.parseLong();
                    m.planetCrc = r.parseInt();
                    m.waypointName = r.parseUnicode();
                    m.cellId = r.parseLong();
                    m.color = r.parseByte();
                    m.active = r.parseByte();
                    m.waypoint = true;
                }
                else
                    break;                                // another parameter kind is not part of this test
                if (appendedByte > 0)
                    r.shiftOffset(1);
            }
        }
        m.sequence = r.parseInt();
        m.header = r.parseUnicode();                      // mail subject
        r.shiftOffset(4);                                 // skip spacer
        m.recipient = r.parseAscii();
        m.ok = !r.failed();
        m.left = r.remaining();
        return m;
    }

}
