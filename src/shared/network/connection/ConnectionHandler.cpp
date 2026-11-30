// ConnectionHandler.cpp -- see ConnectionHandler.h.
#include "ConnectionHandler.h"

#include "NetworkHandler.h"
#include "UdpConnectionMT.h"

ConnectionHandler::ConnectionHandler(Connection *owner)
    : UdpConnectionHandlerMT()
    , m_owner(owner)
{
}

ConnectionHandler::~ConnectionHandler()
{
}

void ConnectionHandler::setOwner(Connection *owner)
{
    m_owner = owner;
}

void ConnectionHandler::OnRoutePacket(UdpConnectionMT *con, const unsigned char *data, int dataLen)
{
    NetworkHandler::onReceive(m_owner, con, data, dataLen);
}

void ConnectionHandler::OnConnectComplete(UdpConnectionMT *con)
{
    NetworkHandler::onConnect(m_owner, con);
}

void ConnectionHandler::OnTerminated(UdpConnectionMT *con)
{
    NetworkHandler::onTerminate(m_owner, con);
}

void ConnectionHandler::OnPacketCorrupt(UdpConnectionMT *con, const uint8_t *, int, UdpCorruptionReason)
{
    con->Disconnect(0);
}
