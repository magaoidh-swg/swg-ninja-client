// ManagerHandler.h -- the UdpManager handler of a NetworkHandler: accepts connect requests and compresses/decompresses payloads.
//
#ifndef SWG_NETWORK_CONNECTION_MANAGERHANDLER_H
#define SWG_NETWORK_CONNECTION_MANAGERHANDLER_H

#include "UdpHandlerMT.h"

class NetworkHandler;
class UdpConnectionMT;

class ManagerHandler : public UdpManagerHandlerMT
{
public:
    explicit ManagerHandler(NetworkHandler *owner);

    static int getRecvTotalCompressedByteCount();
    static int getRecvTotalUncompressedByteCount();
    static int getSendTotalCompressedByteCount();
    static int getSendTotalUncompressedByteCount();
    static double getTotalCompressionRatio();
    static void resetTotalsForTesting();

    void setOwner(NetworkHandler *owner);
    int getRecvCompressedByteCount() const;
    int getRecvUncompressedByteCount() const;
    int getSendCompressedByteCount() const;
    int getSendUncompressedByteCount() const;
    double getCompressionRatio() const;

    virtual void OnConnectRequest(UdpConnectionMT *con);
    virtual int OnUserSuppliedEncrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);
    virtual int OnUserSuppliedDecrypt(UdpConnectionMT *con, unsigned char *destData, unsigned char const *sourceData, int sourceLen);

private:
    ManagerHandler(ManagerHandler const &);
    ManagerHandler &operator=(ManagerHandler const &);

    virtual ~ManagerHandler();

private:
    class Compressor;                                               // sharedCompression ZlibCompressor
    NetworkHandler *m_owner;                                        // +0x0C
    Compressor *m_compressor;                                       // +0x10
    int m_recvCompressedBytes;                                      // +0x14
    int m_recvUncompressedBytes;                                    // +0x18
    int m_sendCompressedBytes;                                      // +0x1C
    int m_sendUncompressedBytes;                                    // +0x20
};

#endif
