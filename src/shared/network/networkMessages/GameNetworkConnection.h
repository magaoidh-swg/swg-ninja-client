// GameNetworkConnection.h -- glue between a UdpConnection and GameNetworkMessages.
//
#ifndef SWG_NETWORKMESSAGES_GAMENETWORKCONNECTION_H
#define SWG_NETWORKMESSAGES_GAMENETWORKCONNECTION_H

#include "GameNetworkMessage.h"
#include "GameNetworkMessageDispatcher.h"
#include "UdpConnection.h"

#include <functional>

class GameNetworkConnection : public UdpConnectionHandler
{
public:
    explicit GameNetworkConnection(UdpConnection *connection);
    ~GameNetworkConnection() override;

    bool send(const GameNetworkMessage &message, bool reliable = true);
    GameNetworkMessageDispatcher &dispatcher() { return m_dispatcher; }
    UdpConnection *connection() const { return m_connection; }
    bool isConnected() const { return m_connection && m_connection->GetStatus() == UdpConnection::cStatusConnected; }

    std::function<void()> onOpened;
    std::function<void(int reason)> onClosed;

    // UdpConnectionHandler
    void OnRoutePacket(UdpConnection *con, const uint8_t *data, int dataLen) override;
    void OnConnectComplete(UdpConnection *con) override;
    void OnTerminated(UdpConnection *con) override;

private:
    UdpConnection *m_connection;
    GameNetworkMessageDispatcher m_dispatcher;
};

#endif
