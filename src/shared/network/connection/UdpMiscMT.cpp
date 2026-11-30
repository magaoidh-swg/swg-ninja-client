// UdpMiscMT.cpp -- see UdpMiscMT.h.
#include "UdpMiscMT.h"

#include "LogicalPacket.h"
#include "UdpLibraryMT.h"

LogicalPacket const *UdpMiscMT::CreateQuickLogicalPacket(void const *data, int dataLen, void const *data2, int dataLen2)
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    return LogicalPacket::CreateQuickLogicalPacket(data, dataLen, data2, dataLen2);
}
