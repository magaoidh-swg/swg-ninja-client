// Events.cpp -- see Events.h.
#include "Events.h"

#include "Fatal.h"
#include "LogicalPacket.h"
#include "NetworkSupport.h"
#include "UdpConnectionMT.h"
#include "UdpHandlerMT.h"
#include "UdpLibraryMT.h"
#include "UdpManagerMT.h"

#include <cstring>
#include <memory>
#include <vector>

namespace
{
    class EventBase
    {
    public:
        explicit EventBase(EventType type) : m_type(type) {}
        virtual ~EventBase() {}
        EventType getType() const { return m_type; }
        virtual void process() = 0;
    private:
        EventType m_type;
    };

    typedef std::vector<std::unique_ptr<EventBase> > EventQueue;

    EventQueue s_incoming;
    EventQueue s_outgoing;

    class EventReceive : public EventBase
    {
    public:
        EventReceive(UdpConnectionMT *con, unsigned char const *data, int dataLen)
            : EventBase(ET_Receive), m_con(con), m_data(data, data + dataLen)
        {
            m_con->AddRef();
        }
        // UdpConnectionMT::processReceive, then Release
        virtual void process()
        {
            m_con->processReceive(m_data.empty() ? 0 : &m_data[0], static_cast<int>(m_data.size()));
            m_con->Release();
        }
    private:
        UdpConnectionMT *m_con;
        std::vector<unsigned char> m_data;
    };

    class EventConnectComplete : public EventBase
    {
    public:
        explicit EventConnectComplete(UdpConnectionMT *con) : EventBase(ET_ConnectComplete), m_con(con) { m_con->AddRef(); }
        virtual void process()
        {
            m_con->processConnectComplete();
            m_con->Release();
        }
    private:
        UdpConnectionMT *m_con;
    };

    class EventConnectRequest : public EventBase
    {
    public:
        EventConnectRequest(UdpManagerHandlerMT *handler, UdpConnection *con, UdpManagerMT *manager)
            : EventBase(ET_ConnectRequest), m_handler(handler), m_con(0)
        {
            m_handler->AddRef();
            m_con = UdpConnectionMT::wrap(con, manager);
        }
        // handler->OnConnectRequest(con); con->Release; handler->Release
        virtual void process()
        {
            m_handler->OnConnectRequest(m_con);
            m_con->Release();
            m_handler->Release();
        }
    private:
        UdpManagerHandlerMT *m_handler;
        UdpConnectionMT *m_con;
    };

    class EventTerminated : public EventBase
    {
    public:
        explicit EventTerminated(UdpConnectionMT *con) : EventBase(ET_Terminated), m_con(con) { m_con->AddRef(); }
        virtual void process()
        {
            m_con->processTerminated();
            m_con->Release();
        }
    private:
        UdpConnectionMT *m_con;
    };

    class EventSendRaw : public EventBase
    {
    public:
        EventSendRaw(UdpConnectionMT *con, UdpChannel channel, unsigned char const *data, int dataLen)
            : EventBase(ET_SendRaw), m_con(con), m_channel(channel), m_data(data, data + dataLen)
        {
            m_con->AddRef();
        }
        // UdpConnection::Send(channel, data, len), then Release
        virtual void process()
        {
            m_con->sendNow(m_channel, m_data.empty() ? 0 : &m_data[0], static_cast<int>(m_data.size()));
            m_con->Release();
        }
    private:
        UdpConnectionMT *m_con;
        UdpChannel m_channel;
        std::vector<unsigned char> m_data;
    };

    class EventSendLogicalPacket : public EventBase
    {
    public:
        EventSendLogicalPacket(UdpConnectionMT *con, UdpChannel channel, LogicalPacket const *packet)
            : EventBase(ET_SendLogicalPacket), m_con(con), m_channel(channel), m_packet(packet)
        {
            m_con->AddRef();
            m_packet->AddRef();
        }
        // UdpConnection::Send(channel, packet); packet->Release; Release
        virtual void process()
        {
            m_con->sendNow(m_channel, static_cast<unsigned char const *>(m_packet->GetDataPtr()), m_packet->GetDataLen());
            m_packet->Release();
            m_con->Release();
        }
    private:
        UdpConnectionMT *m_con;
        UdpChannel m_channel;
        LogicalPacket const *m_packet;
    };

    // Runs every queued event; events appended while draining are run in the same pass (the original re-reads the used size each step).
    void drain(EventQueue &queue)
    {
        for (size_t i = 0; i < queue.size(); ++i)
        {
            EventBase *event = queue[i].get();
            event->process();
        }
        queue.clear();
    }
}

void Events::install()
{
    s_incoming.reserve(256);
    s_outgoing.reserve(256);
}

void Events::remove()
{
    // the original just frees the buffers; events still queued are dropped without being processed.  As in the original, the
    // references they hold (UdpConnectionMT / handler / LogicalPacket AddRefs) are not released: the event classes have no
    // destructor that releases them, so only the event objects and their data copies are freed here.
    s_incoming.clear();
    s_outgoing.clear();
}

void Events::processIncoming()
{
    // the four incoming types are the only valid ones; the "Unknown incoming event type" Fatal cannot happen with a typed queue
    drain(s_incoming);
}

void Events::processOutgoing()
{
    drain(s_outgoing);
}

void Events::pushIncomingEventReceive(UdpConnectionMT *udpConnectionMT, unsigned char const *data, int dataLen)
{
    s_incoming.push_back(std::unique_ptr<EventBase>(new EventReceive(udpConnectionMT, data, dataLen)));
}

void Events::pushIncomingEventConnectComplete(UdpConnectionMT *udpConnectionMT)
{
    s_incoming.push_back(std::unique_ptr<EventBase>(new EventConnectComplete(udpConnectionMT)));
}

void Events::pushIncomingEventConnectRequest(UdpManagerHandlerMT *udpManagerHandlerMT, UdpConnection *udpConnection, UdpManagerMT *manager)
{
    s_incoming.push_back(std::unique_ptr<EventBase>(new EventConnectRequest(udpManagerHandlerMT, udpConnection, manager)));
}

void Events::pushIncomingEventTerminated(UdpConnectionMT *udpConnectionMT)
{
    s_incoming.push_back(std::unique_ptr<EventBase>(new EventTerminated(udpConnectionMT)));
}

void Events::pushOutgoingEventSendRaw(UdpConnectionMT *udpConnection, UdpChannel udpChannel, unsigned char const *data, int dataLen)
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    s_outgoing.push_back(std::unique_ptr<EventBase>(new EventSendRaw(udpConnection, udpChannel, data, dataLen)));
}

void Events::pushOutgoingEventSendLogicalPacket(UdpConnectionMT *udpConnection, UdpChannel udpChannel, LogicalPacket const *logicalPacket)
{
    SharedNetworkSupport::Guard lock(UdpLibraryMT::getMutex());
    s_outgoing.push_back(std::unique_ptr<EventBase>(new EventSendLogicalPacket(udpConnection, udpChannel, logicalPacket)));
}

int Events::getIncomingEventCount() { return static_cast<int>(s_incoming.size()); }
int Events::getOutgoingEventCount() { return static_cast<int>(s_outgoing.size()); }
