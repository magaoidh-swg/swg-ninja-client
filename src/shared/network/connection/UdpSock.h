// UdpSock.h -- a datagram socket.
//
#ifndef SWG_NETWORK_CONNECTION_UDPSOCK_H
#define SWG_NETWORK_CONNECTION_UDPSOCK_H

#include "Sock.h"

class UdpSock : public Sock
{
public:
    UdpSock();
    virtual ~UdpSock();

    virtual unsigned int recvFrom(Address &outTargetAddress, void *targetBuffer, unsigned int bufferSize) const;
    virtual unsigned int sendTo(const Address &targetAddress, const void *sourceBuffer, unsigned int length) const;
    void enableBroadcast();

private:
    UdpSock(const UdpSock &source);
    UdpSock &operator=(const UdpSock &source);
};

#endif
