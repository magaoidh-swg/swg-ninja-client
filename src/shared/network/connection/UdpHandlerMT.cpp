// UdpHandlerMT.cpp -- UdpManagerHandlerMT / UdpManagerHandlerInternal / UdpConnectionHandlerMT; see UdpHandlerMT.h.
#include "UdpHandlerMT.h"

#include "Events.h"
#include "UdpConnectionMT.h"
#include "UdpLibraryMT.h"

#include <cstring>

// ---------------------------------------------------------------------------------------------------------------------------------
// UdpManagerHandlerInternal
// ---------------------------------------------------------------------------------------------------------------------------------

UdpManagerHandlerInternal::UdpManagerHandlerInternal(UdpManagerHandlerMT *owner)
    : m_owner(owner)
{
}

UdpManagerHandlerInternal::~UdpManagerHandlerInternal()
{
    m_owner = 0;
}

void UdpManagerHandlerInternal::OnConnectRequest(UdpConnection *con, UdpManagerMT *manager)
{
    m_owner->queueConnectRequest(con, manager);
}

int UdpManagerHandlerInternal::OnUserSuppliedEncrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    return m_owner->OnUserSuppliedEncrypt(con, destData, sourceData, sourceLen);
}

int UdpManagerHandlerInternal::OnUserSuppliedDecrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    return m_owner->OnUserSuppliedDecrypt(con, destData, sourceData, sourceLen);
}

int UdpManagerHandlerInternal::OnUserSuppliedEncrypt2(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    return m_owner->OnUserSuppliedEncrypt2(con, destData, sourceData, sourceLen);
}

int UdpManagerHandlerInternal::OnUserSuppliedDecrypt2(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    return m_owner->OnUserSuppliedDecrypt2(con, destData, sourceData, sourceLen);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// UdpManagerHandlerMT
// ---------------------------------------------------------------------------------------------------------------------------------

UdpManagerHandlerMT::UdpManagerHandlerMT()
    : m_refCount(1)
    , m_managerHandler(0)
{
    m_managerHandler = new UdpManagerHandlerInternal(this);
}

UdpManagerHandlerMT::~UdpManagerHandlerMT()
{
    delete m_managerHandler;
    m_managerHandler = 0;
}

void UdpManagerHandlerMT::AddRef()
{
    ++m_refCount;
}

void UdpManagerHandlerMT::Release()
{
    if (--m_refCount == 0)
        delete this;
}

// default passthrough
int UdpManagerHandlerMT::OnUserSuppliedEncrypt(UdpConnectionMT *, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    std::memcpy(destData, sourceData, static_cast<size_t>(sourceLen));
    return sourceLen;
}

int UdpManagerHandlerMT::OnUserSuppliedDecrypt(UdpConnectionMT *, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    std::memcpy(destData, sourceData, static_cast<size_t>(sourceLen));
    return sourceLen;
}

int UdpManagerHandlerMT::OnUserSuppliedEncrypt2(UdpConnectionMT *, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    std::memcpy(destData, sourceData, static_cast<size_t>(sourceLen));
    return sourceLen;
}

int UdpManagerHandlerMT::OnUserSuppliedDecrypt2(UdpConnectionMT *, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    std::memcpy(destData, sourceData, static_cast<size_t>(sourceLen));
    return sourceLen;
}

UdpManagerHandlerInternal *UdpManagerHandlerMT::getManagerHandler()
{
    return m_managerHandler;
}

void UdpManagerHandlerMT::queueConnectRequest(UdpConnection *con, UdpManagerMT *manager)
{
    if (UdpLibraryMT::getUseNetworkThread())
    {
        Events::pushIncomingEventConnectRequest(this, con, manager);
        return;
    }
    UdpConnectionMT *const udpConnectionMT = UdpConnectionMT::wrap(con, manager);
    OnConnectRequest(udpConnectionMT);
    udpConnectionMT->Release();
}

// ---------------------------------------------------------------------------------------------------------------------------------
// UdpConnectionHandlerMT
// ---------------------------------------------------------------------------------------------------------------------------------

UdpConnectionHandlerMT::UdpConnectionHandlerMT()
    : m_refCount(1)
{
}

UdpConnectionHandlerMT::~UdpConnectionHandlerMT()
{
}

void UdpConnectionHandlerMT::AddRef()
{
    ++m_refCount;
}

void UdpConnectionHandlerMT::Release()
{
    if (--m_refCount == 0)
        delete this;
}

void UdpConnectionHandlerMT::OnConnectComplete(UdpConnectionMT *)
{
}

void UdpConnectionHandlerMT::OnTerminated(UdpConnectionMT *)
{
}

// the pass-through of the default OnPacketCorrupt: UdpConnectionMT::Disconnect(0)
void UdpConnectionHandlerMT::OnPacketCorrupt(UdpConnectionMT *con, const uint8_t *, int, UdpCorruptionReason)
{
    con->Disconnect(0);
}
