// Events.h -- the event queues between the network thread and the main thread (only used when useNetworkThread is enabled).
//
#ifndef SWG_NETWORK_CONNECTION_EVENTS_H
#define SWG_NETWORK_CONNECTION_EVENTS_H

#include "UdpLibrary.h"

class LogicalPacket;
class UdpConnection;
class UdpConnectionMT;
class UdpManagerHandlerMT;
class UdpManagerMT;

enum EventType
{
    // incoming event types
    ET_ConnectComplete,
    ET_ConnectRequest,
    ET_Receive,
    ET_Terminated,
    // outgoing event types
    ET_SendLogicalPacket,
    ET_SendRaw
};

class Events
{
public:
    static void install();
    static void remove();

    static void processIncoming();
    static void processOutgoing();

    static void pushIncomingEventReceive(UdpConnectionMT *udpConnectionMT, unsigned char const *data, int dataLen);
    static void pushIncomingEventConnectComplete(UdpConnectionMT *udpConnectionMT);
    static void pushIncomingEventConnectRequest(UdpManagerHandlerMT *udpManagerHandlerMT, UdpConnection *udpConnection, UdpManagerMT *manager);
    static void pushIncomingEventTerminated(UdpConnectionMT *udpConnectionMT);
    static void pushOutgoingEventSendRaw(UdpConnectionMT *udpConnection, UdpChannel udpChannel, unsigned char const *data, int dataLen);
    static void pushOutgoingEventSendLogicalPacket(UdpConnectionMT *udpConnection, UdpChannel udpChannel, LogicalPacket const *logicalPacket);

    // test access
    static int getIncomingEventCount();
    static int getOutgoingEventCount();
};

#endif
