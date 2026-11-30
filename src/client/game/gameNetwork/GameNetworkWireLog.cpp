// GameNetworkWireLog.cpp
#include "GameNetworkWireLog.h"

#include "ByteStream.h"
#include "GameMessageAudit.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    std::FILE *s_file = nullptr;
    unsigned s_count = 0;
    bool s_bytes = false;     // SWG_RECON_WIRE_LOG_BYTES=1: the bytes too (never for the login messages: account, password, token)

    // the messages whose bytes are never written: what the client sends to log in (LoginClientId: account name and password; ClientIdMsg: the login token)
    bool secret(const char *name)
    {
        return std::strncmp(name, "Login", 5) == 0 || std::strcmp(name, "ClientIdMsg") == 0;
    }

    const char *destinationName(GameNetworkWireLog::Destination destination)
    {
        switch (destination)
        {
        case GameNetworkWireLog::D_loginServer: return "login";
        case GameNetworkWireLog::D_connectionServer: return "connection";
        default: return "none";
        }
    }
}

namespace GameNetworkWireLog
{
    bool g_open = false;

    bool open(const char *path)
    {
        close();
        if (!path || !path[0])
            return false;
        s_file = std::fopen(path, "wb");
        if (!s_file)
            return false;
        s_count = 0;
        g_open = true;
        const char *const bytes = std::getenv("SWG_RECON_WIRE_LOG_BYTES");
        s_bytes = bytes && bytes[0] == '1';
        std::fputs(s_bytes ? "# swg wire log 1: <n> <destination> <reliable> <name> <size> <fnv1a64> [<bytes as hex>, not for the login messages]\n"
                           : "# swg wire log 1: <n> <destination> <reliable> <name> <size> <fnv1a64>\n", s_file);
        std::fflush(s_file);
        return true;
    }

    void close()
    {
        g_open = false;
        if (s_file)
        {
            std::fclose(s_file);
            s_file = nullptr;
        }
    }

    unsigned recordedCount() { return s_count; }

    uint64_t digest(const unsigned char *bytes, size_t size)
    {
        uint64_t h = 0xcbf29ce484222325ull;
        for (size_t i = 0; i < size; ++i)
        {
            h ^= bytes[i];
            h *= 0x100000001b3ull;
        }
        return h;
    }

    void record(Destination destination, const Archive::ByteStream &bytes, bool reliable)
    {
        record(destination, bytes.getBuffer(), bytes.getSize(), reliable);
    }

    void record(Destination destination, const unsigned char *bytes, size_t size, bool reliable)
    {
        if (!s_file)
            return;
        // the message type: the u32 crc after the u16 member count (GameNetworkMessage::pack), little endian
        char name[24] = "?";
        const char *known = "";
        if (bytes && size >= 6)
        {
            const uint32_t type = static_cast<uint32_t>(bytes[2]) | (static_cast<uint32_t>(bytes[3]) << 8) | (static_cast<uint32_t>(bytes[4]) << 16) |
                                  (static_cast<uint32_t>(bytes[5]) << 24);
            known = GameMessageAudit::nameOf(type);
            if (!known || !known[0])
                std::snprintf(name, sizeof(name), "0x%08x", static_cast<unsigned>(type));
        }
        const uint64_t h = digest(bytes, bytes ? size : 0);
        const char *const shown = known && known[0] ? known : name;
        // the fields are printed as 32-bit halves and unsigned ints: the same text from the x86 and the x64 C runtime
        std::fprintf(s_file, "%u %s %d %s %u %08x%08x", s_count, destinationName(destination), reliable ? 1 : 0, shown, static_cast<unsigned>(size),
                     static_cast<unsigned>(h >> 32), static_cast<unsigned>(h & 0xffffffffu));
        if (s_bytes && bytes && !secret(shown))
        {
            std::fputc(' ', s_file);
            for (size_t i = 0; i < size; ++i)
                std::fprintf(s_file, "%02x", static_cast<unsigned>(bytes[i]));
        }
        std::fputc('\n', s_file);
        std::fflush(s_file);                                  // a run that dies keeps what it sent until then
        ++s_count;
    }
}
