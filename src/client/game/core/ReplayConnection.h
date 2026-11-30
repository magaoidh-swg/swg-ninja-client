// no original counterpart (the original reads the server stream from GameNetwork / ConnectionServerConnection)
// ReplayConnection.h
//
// Feeds the in-world server stream of a captured session of the ORIGINAL client <-> Core3 server to the game layer.  The input is the binary that
// the capture extraction writes (*.bin, magic "SWGCAP01"): per SOE session the encryption parameters
// and the raw datagrams in both directions.  The datagrams go through the UdpConnection receive path (decrypt, decompress, CRC, reliable channel
// reordering, multi packets) exactly as tests/network/network_game_replay.cpp does, the application messages of the server -> client direction are kept in order.
// The session that carries CmdStartScene (the connection server session; the login server session is skipped, it has credentials in it) is the one replayed.
// Message contents are never logged, only counts.
#ifndef SWG_CLIENT_GAME_CORE_REPLAYCONNECTION_H
#define SWG_CLIENT_GAME_CORE_REPLAYCONNECTION_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class ReplayConnection
{
public:
    struct StartScene
    {
        StartScene() : valid(false), disableWorldSnapshot(false), objectId(0), x(0.0f), y(0.0f), z(0.0f), timeSeconds(0), messageIndex(0) {}
        bool valid;
        bool disableWorldSnapshot;      // CmdStartScene +0x38 (the GroundScene's +0xa0)
        int64_t objectId;
        std::string sceneName;          // as the server sends it ("naboo": the terrain file is terrain/<name>.trn)
        std::string templateName;       // the player's object template
        float x, y, z;                  // start position (CmdStartScene)
        int64_t timeSeconds;
        size_t messageIndex;            // index of the CmdStartScene message in the stream
    };

    ReplayConnection();

    // reads the capture; false (and an error text) when the file is missing / malformed / has no connection server session
    bool open(const std::string &path, std::string *error);

    const StartScene &getStartScene() const { return m_start; }
    size_t getMessageCount() const { return m_messages.size(); }
    size_t getPosition() const { return m_position; }
    bool atEnd() const { return m_position >= m_messages.size(); }
    // number of client -> server application messages of the session (diagnostics)
    size_t getClientMessageCount() const { return m_clientMessages; }

    // the next server -> client application message (u16 count, u32 type, ...), advancing; false at the end
    bool next(const uint8_t *&data, size_t &size);
    void rewind() { m_position = 0; }

private:
    std::vector<std::vector<uint8_t> > m_messages;
    size_t m_position;
    size_t m_clientMessages;
    StartScene m_start;
};

#endif
