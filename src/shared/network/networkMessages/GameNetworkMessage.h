// GameNetworkMessage.h -- base of every SWG application message (205 RTTI subclasses in the client).
//
#ifndef SWG_NETWORKMESSAGES_GAMENETWORKMESSAGE_H
#define SWG_NETWORKMESSAGES_GAMENETWORKMESSAGE_H

#include "AutoByteStream.h"

#include <cstdint>
#include <string>

class GameNetworkMessage : public Archive::AutoByteStream
{
public:
    explicit GameNetworkMessage(const char *messageName);
    ~GameNetworkMessage() override {}

    uint32_t getType() const { return m_type; }
    const std::string &getCmdName() const { return m_name; }

    // Crc::calculate over the name
    static uint32_t calculateType(const char *messageName);

    // pack into a fresh buffer (u16 count, u32 type, members)
    Archive::ByteStream pack() const;
    using Archive::AutoByteStream::pack;

    // Peek the (count, type) header of a packed message without consuming it. Returns false if too short.
    static bool peekHeader(const uint8_t *data, size_t size, uint16_t &memberCount, uint32_t &type);

private:
    std::string m_name;
    uint32_t m_type;
    Archive::AutoVariable<uint32_t> m_cmd;
};

#endif
