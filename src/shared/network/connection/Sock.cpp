// Sock.cpp -- see Sock.h.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>

#include "Sock.h"

#include <cstring>

namespace
{
    // WSAStartup(2.0) at static-initialisation time, WSACleanup at exit.
    struct WinsockStartupObject
    {
        WinsockStartupObject()
        {
            WSADATA wsaData;
            WSAStartup(MAKEWORD(2, 0), &wsaData);
        }
        ~WinsockStartupObject() { WSACleanup(); }
    };
    WinsockStartupObject s_winsockStartupObject;
}

Sock::Sock()
    : handle(static_cast<int>(INVALID_SOCKET))
    , lastError(Sock::SOCK_NO_ERROR)
    , bindAddress()
{
}

Sock::~Sock()
{
    const int err = closesocket(static_cast<SOCKET>(handle));
    if (err == SOCKET_ERROR)
        OutputDebugStringA(getLastError().c_str());
    handle = static_cast<int>(INVALID_SOCKET);
}

bool Sock::bind(const Address &newBindAddress)
{
    bool result = false;

    int enable = 1;
    setsockopt(static_cast<SOCKET>(handle), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *>(&enable), sizeof(enable));

    bindAddress = newBindAddress;
    int namelen = sizeof(struct sockaddr_in);
    const int err = ::bind(static_cast<SOCKET>(handle), reinterpret_cast<const struct sockaddr *>(&(bindAddress.getSockAddr4())), namelen);
    if (err == 0)
    {
        result = true;
        struct sockaddr_in a;
        getsockname(static_cast<SOCKET>(handle), reinterpret_cast<struct sockaddr *>(&a), &namelen);
        bindAddress = a;
    }
    else
    {
        result = false;
        OutputDebugStringA(getLastError().c_str());
        OutputDebugStringA("\n");
    }
    return result;
}

bool Sock::bind()
{
    bool result = false;
    struct sockaddr_in a;
    int namelen = sizeof(struct sockaddr_in);
    std::memset(&a, 0, sizeof(struct sockaddr_in));
    a.sin_family = AF_INET;
    a.sin_port = 0;
    a.sin_addr.s_addr = INADDR_ANY;
    const int err = ::bind(static_cast<SOCKET>(handle), reinterpret_cast<struct sockaddr *>(&a), namelen);
    if (err == 0)
    {
        result = true;
        getsockname(static_cast<SOCKET>(handle), reinterpret_cast<struct sockaddr *>(&a), &namelen);
        bindAddress = a;
    }
    return result;
}

bool Sock::canRecv() const
{
    fd_set r;
    FD_ZERO(&r);
    FD_SET(static_cast<SOCKET>(handle), &r);
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    return select(1, &r, 0, 0, &tv) > 0;
}

bool Sock::canSend() const
{
    fd_set w;
    FD_ZERO(&w);
    FD_SET(static_cast<SOCKET>(handle), &w);
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    return select(1, 0, &w, 0, &tv) > 0;
}

unsigned int Sock::getInputBytesPending() const
{
    u_long bytes = 0;
    ioctlsocket(static_cast<SOCKET>(handle), FIONREAD, &bytes);
    return bytes;
}

std::string Sock::getLastError() const
{
    std::string errString;
    const int iErr = WSAGetLastError();

    switch (iErr)
    {
    case WSAENOPROTOOPT:
        errString = "Bad protocol option. An unknown, invalid or unsupported option or level was specified in a getsockopt or setsockopt call.";
        break;
    case WSAENETDOWN:
        errString = "The network subsystem has failed.";
        break;
    case WSAEFAULT:
        errString = "The buf parameter is not completely contained in a valid part of the user address space.";
        break;
    case WSAENOTCONN:
        errString = "The socket is not connected.";
        lastError = Sock::CONNECTION_FAILED;
        break;
    case WSAEINTR:
        errString = "The (blocking) call was canceled through WSACancelBlockingCall.";
        break;
    case WSAEINPROGRESS:
        errString = "A blocking Windows Sockets 1.1 call is in progress, or the service provider is still processing a callback function.";
        break;
    case WSAENETRESET:
        errString = "The connection has been broken due to the keep-alive activity detecting a failure while the operation was in progress.";
        break;
    case WSAENOTSOCK:
        errString = "The descriptor is not a socket.";
        break;
    case WSAEOPNOTSUPP:
        errString = "MSG_OOB was specified, but the socket is not stream-style such as type SOCK_STREAM, out-of-band data is not supported in the communication domain associated with this socket, or the socket is unidirectional and supports only send operations.";
        break;
    case WSAESHUTDOWN:
        errString = "The socket has been shut down; it is not possible to recv on a socket after shutdown has been invoked with how set to SD_RECEIVE or SD_BOTH.";
        break;
    case WSAEWOULDBLOCK:
        errString = "The socket is marked as nonblocking and the receive operation would block.";
        break;
    case WSAEMSGSIZE:
        errString = "The message was too large to fit into the specified buffer and was truncated.";
        break;
    case WSAEINVAL:
        errString = "The socket has not been bound with bind, or an unknown flag was specified, or MSG_OOB was specified for a socket with SO_OOBINLINE enabled or (for byte stream sockets only) len was zero or negative.";
        break;
    case WSAECONNABORTED:
        errString = "The virtual circuit was terminated due to a time-out or other failure. The application should close the socket as it is no longer usable.";
        lastError = Sock::CONNECTION_RESET;
        break;
    case WSAETIMEDOUT:
        errString = "The connection has been dropped because of a network failure or because the peer system failed to respond.";
        break;
    case WSAECONNRESET:
        errString = "The virtual circuit was reset by the remote side executing a \"hard\" or \"abortive\" close. The application should close the socket as it is no longer usable. On a UDP datagram socket this error would indicate that a previous send operation resulted in an ICMP \"Port Unreachable\" message.";
        lastError = Sock::CONNECTION_RESET;
        break;
    case WSAECONNREFUSED:
        errString = "No connection could be made because the target machine actively refused it. This usually results from trying to connect to a service that is inactive on the foreign host - i.e. one with no server application running. ";
        lastError = Sock::CONNECTION_FAILED;
        break;
    default:
        errString = "An unknown socket error has occurred.";
        break;
    }

    return errString;
}

unsigned int Sock::getMaxMessageSendSize() const
{
    return 400;
}

void Sock::getPeerName(struct sockaddr_in &target, unsigned int s)
{
    int namelen = sizeof(struct sockaddr_in);
    getpeername(static_cast<SOCKET>(s), reinterpret_cast<sockaddr *>(&target), &namelen);
}

void Sock::setNonBlocking() const
{
    u_long nb = 1;
    const int err = ioctlsocket(static_cast<SOCKET>(handle), FIONBIO, &nb);
    if (err == SOCKET_ERROR)
        OutputDebugStringA(getLastError().c_str());
}
