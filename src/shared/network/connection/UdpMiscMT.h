// UdpMiscMT.h -- lock-protected packet creation.
//
#ifndef SWG_NETWORK_CONNECTION_UDPMISCMT_H
#define SWG_NETWORK_CONNECTION_UDPMISCMT_H

class LogicalPacket;

class UdpMiscMT
{
public:
    static LogicalPacket const *CreateQuickLogicalPacket(void const *data, int dataLen, void const *data2 = 0, int dataLen2 = 0);
};

#endif
