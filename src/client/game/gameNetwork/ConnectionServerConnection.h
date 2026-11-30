// ConnectionServerConnection.h -- the client's connection to the connection server (the in-world game traffic): sends the ClientIdMsg when it opens and probes
// the lag of the connection server and the game server.
//
#ifndef SWG_CLIENT_GAME_GAMENETWORK_CONNECTIONSERVERCONNECTION_H
#define SWG_CLIENT_GAME_GAMENETWORK_CONNECTIONSERVERCONNECTION_H

#include "ClientGameNetworkConnection.h"

class ConnectionServerConnection : public ClientGameNetworkConnection
{
public:
    ConnectionServerConnection(const std::string &remoteAddress, unsigned short remotePort, const NetworkSetupData &setup);
    virtual ~ConnectionServerConnection();

    virtual void onConnectionClosed();
    virtual void onConnectionOpened();
    virtual void onConnectionOverflowing(const unsigned int bytesPending);
    virtual void onReceive(const Archive::ByteStream &bs);

    void sendLagReport();
    void probeLag();

    // test seam: the lag report threshold is read once by the original; this makes the next report read it again
    static void resetLagReportThresholdForTesting();

    int getConnectionServerLag() const { return m_connectionServerLag; }
    int getGameServerLag() const { return m_gameServerLag; }
    int getLagRequestDelay() const { return m_lagRequestDelay; }
    uint32_t getLastLagRequestTime() const { return m_lastLagRequest; }

private:
    ConnectionServerConnection(const ConnectionServerConnection &);
    ConnectionServerConnection &operator=(const ConnectionServerConnection &);

    uint32_t m_lastLagRequest;         // +0xf8
    int m_connectionServerLag;         // +0xfc
    int m_gameServerLag;               // +0x100
    int m_lagRequestDelay;             // +0x104
    bool m_connectionServerOutstanding;   // +0x108
    bool m_gameServerOutstanding;         // +0x109
};

#endif
