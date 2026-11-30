// GameNetworkMessageDispatcher.cpp -- see header.
#include "GameNetworkMessageDispatcher.h"

#include "GameNetworkMessage.h"

void GameNetworkMessageDispatcher::registerHandler(const char *messageName, Handler handler)
{
    registerHandler(GameNetworkMessage::calculateType(messageName), std::move(handler));
}

void GameNetworkMessageDispatcher::registerHandler(uint32_t type, Handler handler)
{
    m_handlers[type] = std::move(handler);
}

bool GameNetworkMessageDispatcher::dispatch(const uint8_t *data, size_t size)
{
    uint16_t count = 0;
    uint32_t type = 0;
    if (!GameNetworkMessage::peekHeader(data, size, count, type))
    {
        ++m_malformed;
        return false;
    }
    auto it = m_handlers.find(type);
    if (it == m_handlers.end())
    {
        if (m_unhandled)
            m_unhandled(type, data, size);
        return false;
    }
    try
    {
        Archive::ReadIterator ri(data, size);
        it->second(ri);
    }
    catch (const Archive::ReadException &)
    {
        ++m_malformed;
        return false;
    }
    ++m_dispatched;
    return true;
}
