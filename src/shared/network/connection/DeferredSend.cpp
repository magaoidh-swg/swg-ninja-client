// DeferredSend.cpp -- see DeferredSend.h.
#include "DeferredSend.h"

#include "Connection.h"
#include "LogicalPacket.h"
#include "UdpConnectionMT.h"

DeferredSend::DeferredSend()
{
}

DeferredSend::~DeferredSend()
{
}

DeferredSendArchive::DeferredSendArchive(const Archive::ByteStream &source)
    : data(source)
{
}

DeferredSendArchive::~DeferredSendArchive()
{
}

void DeferredSendArchive::flush(const Connection *to)
{
    if (to->getUdpConnection())
    {
        const UdpChannel c = cUdpChannelReliable1;
        const_cast<Connection *>(to)->getUdpConnection()->Send(c, data.getBuffer(), static_cast<int>(data.getSize()));
    }
}

int DeferredSendArchive::getSize() const
{
    return static_cast<int>(data.getSize());
}

DeferredSendLogicalPacket::DeferredSendLogicalPacket(const LogicalPacket *p)
    : data(p)
{
    data->AddRef();
}

DeferredSendLogicalPacket::~DeferredSendLogicalPacket()
{
    data->Release();
}

void DeferredSendLogicalPacket::flush(const Connection *to)
{
    if (to->getUdpConnection())
    {
        const UdpChannel c = cUdpChannelReliable1;
        const_cast<Connection *>(to)->getUdpConnection()->Send(c, data);
    }
}

int DeferredSendLogicalPacket::getSize() const
{
    return data->GetDataLen();
}
