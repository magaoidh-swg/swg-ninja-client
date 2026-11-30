// DeferredSend.h -- messages a Connection holds back until its UdpConnection is connected.
//
#ifndef SWG_NETWORK_CONNECTION_DEFERREDSEND_H
#define SWG_NETWORK_CONNECTION_DEFERREDSEND_H

#include "ByteStream.h"

class Connection;
class LogicalPacket;

class DeferredSend
{
public:
    DeferredSend();
    virtual ~DeferredSend() = 0;
    virtual void flush(const Connection *to) = 0;
    virtual int getSize() const = 0;
};

class DeferredSendArchive : public DeferredSend
{
public:
    explicit DeferredSendArchive(const Archive::ByteStream &source);
    ~DeferredSendArchive();

    void flush(const Connection *to);
    virtual int getSize() const;

private:
    Archive::ByteStream data;
};

class DeferredSendLogicalPacket : public DeferredSend
{
public:
    explicit DeferredSendLogicalPacket(const LogicalPacket *data);
    ~DeferredSendLogicalPacket();

    void flush(const Connection *to);
    virtual int getSize() const;

private:
    const LogicalPacket *data;
};

#endif
