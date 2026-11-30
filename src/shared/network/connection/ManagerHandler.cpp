// ManagerHandler.cpp -- see ManagerHandler.h.
#include "ManagerHandler.h"

#include "ConfigSharedNetwork.h"
#include "Fatal.h"
#include "NetworkHandler.h"
#include "ZlibCompressor.h"

#include <cstring>

namespace
{
    int gs_recvTotalCompressedBytes = 0;
    int gs_recvTotalUncompressedBytes = 0;
    int gs_sendTotalCompressedBytes = 0;
    int gs_sendTotalUncompressedBytes = 0;
}

// the object behind the +0x10 pointer: compress (vtable +8) / expand (vtable +0x10) of sharedCompression's ZlibCompressor
class ManagerHandler::Compressor
{
public:
    int compress(const unsigned char *src, int srcLen, unsigned char *dest, int destLen) const { return ::ZlibCompressor::compress(src, srcLen, dest, destLen); }
    int expand(const unsigned char *src, int srcLen, unsigned char *dest, int destLen) const { return ::ZlibCompressor::expand(src, srcLen, dest, destLen); }
};

ManagerHandler::ManagerHandler(NetworkHandler *owner)
    : UdpManagerHandlerMT()
    , m_owner(owner)
    , m_compressor(new Compressor)
    , m_recvCompressedBytes(0)
    , m_recvUncompressedBytes(0)
    , m_sendCompressedBytes(0)
    , m_sendUncompressedBytes(0)
{
}

ManagerHandler::~ManagerHandler()
{
    delete m_compressor;
    m_compressor = 0;
}

void ManagerHandler::setOwner(NetworkHandler *owner)
{
    m_owner = owner;
}

void ManagerHandler::OnConnectRequest(UdpConnectionMT *con)
{
    NetworkHandler::onConnect(m_owner, con);
}

int ManagerHandler::getRecvCompressedByteCount() const { return m_recvCompressedBytes; }
int ManagerHandler::getRecvTotalCompressedByteCount() { return gs_recvTotalCompressedBytes; }
int ManagerHandler::getRecvTotalUncompressedByteCount() { return gs_recvTotalUncompressedBytes; }
int ManagerHandler::getRecvUncompressedByteCount() const { return m_recvUncompressedBytes; }
int ManagerHandler::getSendCompressedByteCount() const { return m_sendCompressedBytes; }
int ManagerHandler::getSendTotalCompressedByteCount() { return gs_sendTotalCompressedBytes; }
int ManagerHandler::getSendTotalUncompressedByteCount() { return gs_sendTotalUncompressedBytes; }
int ManagerHandler::getSendUncompressedByteCount() const { return m_sendUncompressedBytes; }

void ManagerHandler::resetTotalsForTesting()
{
    gs_recvTotalCompressedBytes = 0;
    gs_recvTotalUncompressedBytes = 0;
    gs_sendTotalCompressedBytes = 0;
    gs_sendTotalUncompressedBytes = 0;
}

double ManagerHandler::getCompressionRatio() const
{
    const int divisor = m_sendCompressedBytes + m_recvCompressedBytes;
    if (divisor > 0)
        return static_cast<double>(m_sendUncompressedBytes + m_recvUncompressedBytes) / static_cast<double>(divisor);
    return 1.0;
}

double ManagerHandler::getTotalCompressionRatio()
{
    const int divisor = gs_sendTotalCompressedBytes + gs_recvTotalCompressedBytes;
    if (divisor > 0)
        return static_cast<double>(gs_recvTotalUncompressedBytes + gs_sendTotalUncompressedBytes) / static_cast<double>(divisor);
    return 1.0;
}

int ManagerHandler::OnUserSuppliedEncrypt(UdpConnectionMT *, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    m_sendUncompressedBytes += sourceLen;
    gs_sendTotalUncompressedBytes += sourceLen;

    int result = 0;
    if (!m_compressor)
        Fatal("No compressor is available");
    result = m_compressor->compress(sourceData, sourceLen, destData, sourceLen);
    if (result < 0 || result > sourceLen)
    {
        std::memcpy(destData, sourceData, static_cast<size_t>(sourceLen));
        destData[sourceLen] = 0;
        result = sourceLen + 1;
    }
    else
    {
        destData[result] = 1;
        ++result;
    }

    if (result > 0)
    {
        m_sendCompressedBytes += result;
        gs_sendTotalCompressedBytes += result;
    }
    else
    {
        m_sendCompressedBytes += sourceLen;
        gs_sendTotalCompressedBytes += sourceLen;
    }
    return result;
}

int ManagerHandler::OnUserSuppliedDecrypt(UdpConnectionMT *, unsigned char *destData, unsigned char const *sourceData, int sourceLen)
{
    m_recvCompressedBytes += sourceLen;
    gs_recvTotalCompressedBytes += sourceLen;

    if (!m_compressor)
        Fatal("No compressor is available");

    int result = -1;
    if (sourceData[sourceLen - 1] == 1)
    {
        static const int bufferSize = ConfigSharedNetwork::getMaxRawPacketSize();     // cached on first use (guard)
        result = m_compressor->expand(sourceData, sourceLen - 1, destData, bufferSize);
        if (result < 0)
        {
            WarningStrictFatal("Failed to decompress a compressed buffer");
            return -1;
        }
        if (result > 0)
        {
            m_recvUncompressedBytes += result;
            gs_recvTotalUncompressedBytes += result;
        }
        else
        {
            m_recvUncompressedBytes += sourceLen;
            gs_recvTotalUncompressedBytes += sourceLen;
        }
    }
    else if (sourceData[sourceLen - 1] == 0)
    {
        std::memcpy(destData, sourceData, static_cast<size_t>(sourceLen - 1));
        result = sourceLen - 1;
    }
    else
    {
        WarningStrictFatal("invalid compression bit in buffer");
        return -1;
    }
    return result;
}
