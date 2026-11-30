// ConnectionHandler.h -- the UdpConnection handler of a Connection; forwards the UdpLibrary callbacks to NetworkHandler's statics.
//
#ifndef SWG_NETWORK_CONNECTION_CONNECTIONHANDLER_H
#define SWG_NETWORK_CONNECTION_CONNECTIONHANDLER_H

#include "UdpHandlerMT.h"

class Connection;

class ConnectionHandler : public UdpConnectionHandlerMT
{
public:
    explicit ConnectionHandler(Connection *owner);

    virtual void OnRoutePacket(UdpConnectionMT *con, unsigned char const *data, int dataLen);
    virtual void OnConnectComplete(UdpConnectionMT *con);
    virtual void OnTerminated(UdpConnectionMT *con);
    virtual void OnPacketCorrupt(UdpConnectionMT *con, const uint8_t *data, int dataLen, UdpCorruptionReason reason);
    void setOwner(Connection *owner);

private:
    ConnectionHandler(ConnectionHandler const &);
    ConnectionHandler &operator=(ConnectionHandler const &);

    virtual ~ConnectionHandler();

private:
    Connection *m_owner;
};

#endif
