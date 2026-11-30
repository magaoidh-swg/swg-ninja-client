// UdpHandlerMT.h -- the callback interfaces of the sharedNetwork "MT" layer around the UdpLibrary.
//
#ifndef SWG_NETWORK_CONNECTION_UDPHANDLERMT_H
#define SWG_NETWORK_CONNECTION_UDPHANDLERMT_H

#include <cstdint>

class UdpConnection;
class UdpConnectionMT;
class UdpManagerMT;
class UdpManagerHandlerMT;

// UdpCorruptionReason: the reason codes UdpConnection::CallbackCorruptPacket passes.
typedef int UdpCorruptionReason;

class UdpManagerHandlerInternal
{
public:
    explicit UdpManagerHandlerInternal(UdpManagerHandlerMT *owner);
    ~UdpManagerHandlerInternal();

    void OnConnectRequest(UdpConnection *con, UdpManagerMT *manager);
    int OnUserSuppliedEncrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);
    int OnUserSuppliedDecrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);
    int OnUserSuppliedEncrypt2(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);
    int OnUserSuppliedDecrypt2(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);

private:
    UdpManagerHandlerMT *m_owner;
};

class UdpManagerHandlerMT
{
public:
    UdpManagerHandlerMT();

    void AddRef();
    void Release();

    virtual void OnConnectRequest(UdpConnectionMT *con) = 0;
    virtual int OnUserSuppliedEncrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);
    virtual int OnUserSuppliedDecrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);
    virtual int OnUserSuppliedEncrypt2(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);
    virtual int OnUserSuppliedDecrypt2(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);

    UdpManagerHandlerInternal *getManagerHandler();         // *(this+8)

    void queueConnectRequest(UdpConnection *con, UdpManagerMT *manager);

private:
    UdpManagerHandlerMT(UdpManagerHandlerMT const &);
    UdpManagerHandlerMT &operator=(UdpManagerHandlerMT const &);

protected:
    virtual ~UdpManagerHandlerMT();

private:
    int m_refCount;
    UdpManagerHandlerInternal *m_managerHandler;
};

class UdpConnectionHandlerMT
{
public:
    UdpConnectionHandlerMT();

    void AddRef();
    void Release();

    virtual void OnRoutePacket(UdpConnectionMT *con, unsigned char const *data, int dataLen) = 0;
    virtual void OnConnectComplete(UdpConnectionMT *con);
    virtual void OnTerminated(UdpConnectionMT *con);
    virtual void OnPacketCorrupt(UdpConnectionMT *con, const uint8_t *data, int dataLen, UdpCorruptionReason reason);

private:
    UdpConnectionHandlerMT(UdpConnectionHandlerMT const &);
    UdpConnectionHandlerMT &operator=(UdpConnectionHandlerMT const &);

protected:
    virtual ~UdpConnectionHandlerMT();

private:
    int m_refCount;
};

#endif
