// UdpSock.cpp -- see UdpSock.h.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>

#include "UdpSock.h"

UdpSock::UdpSock()
    : Sock()
{
    handle = static_cast<int>(socket(AF_INET, SOCK_DGRAM, 0));
    setNonBlocking();
}

UdpSock::~UdpSock()
{
}

unsigned int UdpSock::recvFrom(Address &outAddr, void *targetBuffer, const unsigned int bufferSize) const
{
    int fromLen = sizeof(struct sockaddr_in);
    struct sockaddr_in addr;
    const unsigned int result = static_cast<unsigned int>(::recvfrom(static_cast<SOCKET>(handle), static_cast<char *>(targetBuffer), static_cast<int>(bufferSize), 0, reinterpret_cast<struct sockaddr *>(&addr), &fromLen));
    outAddr = addr;
    if (result == SOCK_ERROR)
        OutputDebugStringA(getLastError().c_str());
    return result;
}

unsigned int UdpSock::sendTo(const Address &targetAddress, const void *sourceBuffer, const unsigned int length) const
{
    unsigned int bytesSent = 0;
    if (canSend())
    {
        const int toLen = sizeof(struct sockaddr_in);
        bytesSent = static_cast<unsigned int>(::sendto(static_cast<SOCKET>(handle), static_cast<const char *>(sourceBuffer), static_cast<int>(length), 0, reinterpret_cast<const struct sockaddr *>(&(targetAddress.getSockAddr4())), toLen));
        if (bytesSent != length)
            OutputDebugStringA(getLastError().c_str());
    }
    return bytesSent;
}

void UdpSock::enableBroadcast()
{
    char optval = 1;
    setsockopt(static_cast<SOCKET>(handle), SOL_SOCKET, SO_BROADCAST, &optval, sizeof(char));
}
