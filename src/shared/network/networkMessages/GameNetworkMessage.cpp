// GameNetworkMessage.cpp -- see GameNetworkMessage.h.
#include "GameNetworkMessage.h"

#include "Crc.h"

#include <cstring>

GameNetworkMessage::GameNetworkMessage(const char *messageName)
    : m_name(messageName), m_type(calculateType(messageName)), m_cmd(m_type)
{
    addVariable(m_cmd);
}

uint32_t GameNetworkMessage::calculateType(const char *messageName)
{
    return Crc::calculate(messageName);
}

Archive::ByteStream GameNetworkMessage::pack() const
{
    Archive::ByteStream bs;
    pack(bs);
    return bs;
}

bool GameNetworkMessage::peekHeader(const uint8_t *data, size_t size, uint16_t &memberCount, uint32_t &type)
{
    if (size < 6)
        return false;
    std::memcpy(&memberCount, data, 2);
    std::memcpy(&type, data + 2, 4);
    return true;
}
