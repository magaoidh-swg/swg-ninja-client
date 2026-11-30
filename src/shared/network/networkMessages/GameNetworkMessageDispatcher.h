// GameNetworkMessageDispatcher.h -- routes received application packets to handlers by message type CRC.
//
#ifndef SWG_NETWORKMESSAGES_GAMENETWORKMESSAGEDISPATCHER_H
#define SWG_NETWORKMESSAGES_GAMENETWORKMESSAGEDISPATCHER_H

#include "ByteStream.h"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>

class GameNetworkMessageDispatcher
{
public:
    // the iterator is positioned at the start of the message (count, type, ...), so a handler can unpack() a message
    using Handler = std::function<void(Archive::ReadIterator &)>;

    void registerHandler(const char *messageName, Handler handler);
    void registerHandler(uint32_t type, Handler handler);
    void setUnhandled(std::function<void(uint32_t type, const uint8_t *data, size_t size)> h) { m_unhandled = std::move(h); }

    // returns true if a handler consumed it; malformed headers or handler ReadExceptions return false
    bool dispatch(const uint8_t *data, size_t size);

    uint64_t dispatchedCount() const { return m_dispatched; }
    uint64_t malformedCount() const { return m_malformed; }

private:
    std::unordered_map<uint32_t, Handler> m_handlers;
    std::function<void(uint32_t, const uint8_t *, size_t)> m_unhandled;
    uint64_t m_dispatched = 0;
    uint64_t m_malformed = 0;
};

#endif
