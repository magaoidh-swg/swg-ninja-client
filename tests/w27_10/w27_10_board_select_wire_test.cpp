// boarding a shuttle.  The original client has no boardShuttle string or command of its own (not one occurrence in the exe's strings): the radial menu of the
// ticket collector (and of a ticket) sends ObjectMenuSelectMessage(target, ITEM_USE = 20) and the server queues boardShuttle itself.  This checks the bytes of that
// message against the layout Core3's ObjectMenuSelectCallback::parse reads: int64 object id, then one byte.
#include "GameMessages.h"

#include <cstdio>
#include <cstdint>
#include <cstring>

int main()
{
    int failures = 0;
    const int64_t collector = 0x01e05c37LL;
    const ObjectMenuSelectMessage msg(collector, 20);
    Archive::ByteStream bytes = msg.pack();
    const uint8_t *b = bytes.getBuffer();
    const size_t n = bytes.getSize();
    auto check = [&](bool ok, const char *what) { if (!ok) { ++failures; std::printf("FAIL %s\n", what); } };
    check(n == 15, "15 bytes");
    if (n == 15)
    {
        uint16_t count; uint32_t type; int64_t id;
        std::memcpy(&count, b, 2); std::memcpy(&type, b + 2, 4); std::memcpy(&id, b + 6, 8);
        check(count == 3, "operand count 3 (type crc + object id + radial id)");
        check(type == 0x7CA18726u, "opcode ObjectMenuSelectMessage");
        check(id == collector, "object id is the target the player selected");
        check(b[14] == 20, "radial id ITEM_USE (20), the byte Core3's TicketCollector::handleObjectMenuSelect tests");
    }
    std::printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures ? 1 : 0;
}
