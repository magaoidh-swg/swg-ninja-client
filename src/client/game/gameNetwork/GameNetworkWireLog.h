// GameNetworkWireLog.h
//
//
// One line per message, in the order the client sent them:
//   <n> <destination> <reliable 0|1> <name> <size> <fnv1a64 as 16 hex digits> [<the bytes as hex>]
// destination: "login" (the login server connection), "connection" (the connection server connection), "none" (no connection).  The name is the one of the
// message type (the crc after the member count, GameMessageAudit::nameOf), or "0x<crc>".  The bytes are written only with SWG_RECON_WIRE_LOG_BYTES=1, and
// never for a message whose name starts with "Login" or for ClientIdMsg (the account, the password, the login token): the test shows where two streams differ.
//
// Who opens it: ClientMain, for SWG_RECON_WIRE_LOG=<file>, and only in a run that cannot reach a real server (--world-replay, --space-flight,
// --cui-selftest-server).  Closed is a no-op: enabled() is one load of a flag.
#ifndef SWG_CLIENT_GAME_GAMENETWORK_GAMENETWORKWIRELOG_H
#define SWG_CLIENT_GAME_GAMENETWORK_GAMENETWORKWIRELOG_H

#include <cstddef>
#include <cstdint>

namespace Archive { class ByteStream; }

namespace GameNetworkWireLog
{
    enum Destination { D_none, D_loginServer, D_connectionServer };

    // starts a log in <path> (created or truncated); false when it cannot be created.  A second open closes the first log.
    bool open(const char *path);
    void close();
    // the messages recorded since open
    unsigned recordedCount();

    extern bool g_open;
    inline bool enabled() { return g_open; }

    void record(Destination destination, const Archive::ByteStream &bytes, bool reliable);
    void record(Destination destination, const unsigned char *bytes, size_t size, bool reliable);

    // FNV-1a 64 of a byte range (the digest of a line)
    uint64_t digest(const unsigned char *bytes, size_t size);
}

#endif
