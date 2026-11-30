// GameNetworkConnection.cpp -- see header.
#include "GameNetworkConnection.h"

GameNetworkConnection::GameNetworkConnection(UdpConnection *connection) : m_connection(connection)
{
    if (m_connection)
        m_connection->SetHandler(this);
}

GameNetworkConnection::~GameNetworkConnection()
{
    if (m_connection && m_connection->GetHandler() == this)
        m_connection->SetHandler(nullptr);
}

bool GameNetworkConnection::send(const GameNetworkMessage &message, bool reliable)
{
    if (!isConnected())
        return false;
    Archive::ByteStream bs = message.pack();
    return m_connection->Send(reliable ? cUdpChannelReliable1 : cUdpChannelUnreliable, bs.getBuffer(), (int)bs.getSize());
}

void GameNetworkConnection::OnRoutePacket(UdpConnection *, const uint8_t *data, int dataLen)
{
    m_dispatcher.dispatch(data, (size_t)dataLen);
}

void GameNetworkConnection::OnConnectComplete(UdpConnection *)
{
    if (onOpened)
        onOpened();
}

void GameNetworkConnection::OnTerminated(UdpConnection *con)
{
    if (onClosed)
        onClosed(con->GetDisconnectReason());
}
