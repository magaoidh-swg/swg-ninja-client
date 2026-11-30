// Sock.h -- a BSD socket abstraction (Winsock).  Base of UdpSock.
//
#ifndef SWG_NETWORK_CONNECTION_SOCK_H
#define SWG_NETWORK_CONNECTION_SOCK_H

#include "Address.h"

#include <string>

const unsigned int SOCK_ERROR = 0xFFFFFFFF;

class Sock
{
public:
    enum ErrorCodes
    {
        SOCK_NO_ERROR,
        CONNECTION_FAILED,
        CONNECTION_CLOSED,
        CONNECTION_RESET
    };

    Sock();
    virtual ~Sock() = 0;
    bool bind(const Address &bindAddress);
    bool bind();
    bool canSend() const;
    bool canRecv() const;
    const Address &getBindAddress() const { return bindAddress; }
    unsigned int getHandle() const { return static_cast<unsigned int>(handle); }
    unsigned int getInputBytesPending() const;
    std::string getLastError() const;
    ErrorCodes getLastErrorCode() const { return lastError; }
    unsigned int getMaxMessageSendSize() const;
    static void getPeerName(struct sockaddr_in &target, unsigned int s);

private:
    Sock(const Sock &source);
    Sock &operator=(const Sock &source);

protected:
    void setNonBlocking() const;

protected:
    int handle;
    mutable ErrorCodes lastError;

private:
    Address bindAddress;
};

#endif
