// UdpConnectionMT.cpp -- the locked, reference-counted face of a library UdpConnection (see UdpConnectionMT.h).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>

#include "UdpConnectionMT.h"

#include "Events.h"
#include "LogicalPacket.h"
#include "NetworkSupport.h"
#include "UdpLibraryMT.h"
#include "UdpManagerMT.h"
#include "UdpMisc.h"

#include <cstdio>
#include <cstring>

namespace
{
    using Lock = SharedNetworkSupport::Guard;

    // the library mutex every accessor of the original takes
    SharedNetworkSupport::RecursiveMutex &libraryMutex()
    {
        return UdpLibraryMT::getMutex();
    }

    // milliseconds since a library time stamp, at most 2,000,000,000 (a negative age is returned as it is)
    int ageOf(int64_t stamp)
    {
        const int64_t age = UdpMisc::Clock() - stamp;
        return static_cast<int>(age > 2000000000 ? 2000000000 : age);
    }

    // the library clock shifted by the connection's sync delta (+0x198), modulo 2^32
    uint32_t syncedClock(UdpConnection &library)
    {
        return static_cast<uint32_t>(UdpMisc::Clock()) + static_cast<uint32_t>(library.GetSyncTimeDelta());
    }
}

// dotted-decimal text of the address (inet_ntoa, copied into the caller's buffer)
char *UdpIpAddress::GetAddress(char *buffer) const
{
    in_addr value;
    value.s_addr = address;
    const char *const text = inet_ntoa(value);
    std::memcpy(buffer, text, std::strlen(text) + 1);
    return buffer;
}

// ======================================================================
// The handler each wrapper installs on its library connection.  With the network thread the library callbacks
// become events for the main thread; otherwise (and when the events are replayed, process*) they go straight to the owner.
//   ctor, setOwner, processReceive, processTerminated, processConnectComplete
//   OnRoutePacket, OnConnectComplete, OnTerminated, OnCorruptPacket

class UdpConnectionHandlerInternal : public UdpConnectionHandler
{
public:
    explicit UdpConnectionHandlerInternal(UdpConnectionMT *wrapper) : m_wrapper(wrapper), m_listener(nullptr) {}

    void setOwner(UdpConnectionHandlerMT *listener) { m_listener = listener; }

    void processReceive(UdpConnectionMT *from, unsigned char const *bytes, int length)
    {
        if (m_listener != nullptr)
            m_listener->OnRoutePacket(from, bytes, length);
    }

    void processTerminated(UdpConnectionMT *from)
    {
        if (m_listener != nullptr)
            m_listener->OnTerminated(from);
    }

    void processConnectComplete(UdpConnectionMT *from)
    {
        if (m_listener != nullptr)
            m_listener->OnConnectComplete(from);
    }

    void OnRoutePacket(UdpConnection *, const uint8_t *bytes, int length) override
    {
        if (UdpLibraryMT::getUseNetworkThread())
            Events::pushIncomingEventReceive(m_wrapper, bytes, length);
        else
            processReceive(m_wrapper, bytes, length);
    }

    void OnConnectComplete(UdpConnection *) override
    {
        if (UdpLibraryMT::getUseNetworkThread())
            Events::pushIncomingEventConnectComplete(m_wrapper);
        else
            processConnectComplete(m_wrapper);
    }

    void OnTerminated(UdpConnection *) override
    {
        if (UdpLibraryMT::getUseNetworkThread())
            Events::pushIncomingEventTerminated(m_wrapper);
        else
            processTerminated(m_wrapper);
    }

    void OnCorruptPacket(UdpConnection *, const uint8_t *bytes, int length, int reason) override
    {
        if (m_listener != nullptr)
            m_listener->OnPacketCorrupt(m_wrapper, bytes, length, reason);
    }

private:
    UdpConnectionMT *m_wrapper;          // the original finds it through the library connection's pass-through slot (+0x34)
    UdpConnectionHandlerMT *m_listener;
};

// ======================================================================

// one reference; the library connection gets the internal handler and points back at the wrapper
UdpConnectionMT::UdpConnectionMT(UdpConnection *library, UdpManagerMT *owner)
    : m_refCount(1), m_udpConnection(library), m_passThroughData(nullptr), m_connectionHandlerInternal(new UdpConnectionHandlerInternal(this)),
      m_manager(owner)
{
    if (owner != nullptr)
        owner->AddRef();
    library->SetHandler(m_connectionHandlerInternal);
    library->SetPassThroughData(this);
}

UdpConnectionMT *UdpConnectionMT::wrap(UdpConnection *library, UdpManagerMT *owner)
{
    return new UdpConnectionMT(library, owner);
}

// the library connection forgets the wrapper, then the manager reference goes
UdpConnectionMT::~UdpConnectionMT()
{
    Lock held(libraryMutex());
    UdpConnection *const library = m_udpConnection;
    m_udpConnection = nullptr;
    library->SetHandler(nullptr);
    library->SetPassThroughData(nullptr);

    delete m_connectionHandlerInternal;
    m_connectionHandlerInternal = nullptr;

    UdpManagerMT *const owner = m_manager;
    m_manager = nullptr;
    if (owner != nullptr)
        owner->Release();
}

void UdpConnectionMT::AddRef()
{
    Lock held(libraryMutex());
    m_refCount += 1;
}

void UdpConnectionMT::Release()   // the last reference deletes the wrapper
{
    Lock held(libraryMutex());
    m_refCount -= 1;
    if (m_refCount == 0)
        delete this;
}

void UdpConnectionMT::processReceive(unsigned char const *bytes, int length)
{
    m_connectionHandlerInternal->processReceive(this, bytes, length);
}

void UdpConnectionMT::processTerminated()
{
    m_connectionHandlerInternal->processTerminated(this);
}

void UdpConnectionMT::processConnectComplete()
{
    m_connectionHandlerInternal->processConnectComplete(this);
}

bool UdpConnectionMT::sendNow(UdpChannel lane, unsigned char const *bytes, int length)
{
    return getUdpConnection()->Send(lane, bytes, length);
}

// with the network thread the send is queued (and reported as done)
bool UdpConnectionMT::Send(UdpChannel lane, unsigned char const *bytes, int length)
{
    if (!UdpLibraryMT::getUseNetworkThread())
        return sendNow(lane, bytes, length);
    Events::pushOutgoingEventSendRaw(this, lane, bytes, length);
    return true;
}

bool UdpConnectionMT::Send(UdpChannel lane, LogicalPacket const *logical)
{
    if (!UdpLibraryMT::getUseNetworkThread())
        return sendNow(lane, static_cast<unsigned char const *>(logical->GetDataPtr()), logical->GetDataLen());
    Events::pushOutgoingEventSendLogicalPacket(this, lane, logical);
    return true;
}

// InternalDisconnect(flush, 6 = application)
void UdpConnectionMT::Disconnect(int flushMs)
{
    Lock held(libraryMutex());
    getUdpConnection()->InternalDisconnect(flushMs, cDisconnectReasonApplication);
}

void *UdpConnectionMT::GetPassThroughData() const
{
    return m_passThroughData;
}

int UdpConnectionMT::GetDisconnectReason() const
{
    return getUdpConnection()->GetDisconnectReason();
}

UdpConnectionMT::Status UdpConnectionMT::GetStatus() const
{
    Lock held(libraryMutex());
    return getUdpConnection()->GetStatus();
}

int UdpConnectionMT::TotalPendingBytes() const
{
    Lock held(libraryMutex());
    const auto pending = getUdpConnection()->TotalPendingBytes();
    return static_cast<int>(pending);
}

unsigned short UdpConnectionMT::ServerSyncStampShort() const
{
    Lock held(libraryMutex());
    return static_cast<unsigned short>(syncedClock(*getUdpConnection()));
}

unsigned long UdpConnectionMT::ServerSyncStampLong() const
{
    Lock held(libraryMutex());
    return static_cast<unsigned long>(syncedClock(*getUdpConnection()));
}

UdpIpAddress UdpConnectionMT::GetDestinationIp() const   // kept in network order
{
    Lock held(libraryMutex());
    return UdpIpAddress(htonl(getUdpConnection()->GetIp()));
}

int UdpConnectionMT::GetDestinationPort() const
{
    Lock held(libraryMutex());
    return getUdpConnection()->GetPort();
}

void UdpConnectionMT::GetChannelStatus(UdpChannel lane, UdpChannelStatus *status) const
{
    Lock held(libraryMutex());
    getUdpConnection()->GetChannelStatus(lane, status);
}

int UdpConnectionMT::LastReceive() const   // the receive stamp (+0x148) is renewed for every datagram
{
    Lock held(libraryMutex());
    return ageOf(getUdpConnection()->GetLastReceiveTime());
}

int UdpConnectionMT::LastSend() const   // the send stamp (+0x140) is renewed for every physical send
{
    Lock held(libraryMutex());
    return ageOf(getUdpConnection()->GetLastSendTime());
}

void UdpConnectionMT::SetHandler(UdpConnectionHandlerMT *listener)
{
    m_connectionHandlerInternal->setOwner(listener);
}

void UdpConnectionMT::SetPassThroughData(void *userData)
{
    m_passThroughData = userData;
}

void UdpConnectionMT::SetNoDataTimeout(int timeoutMs)
{
    Lock held(libraryMutex());
    getUdpConnection()->SetNoDataTimeout(timeoutMs);
}
