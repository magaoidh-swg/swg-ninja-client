// LogicalPacket.h -- the reference-counted, immutable byte buffer the UdpLibrary passes between layers.
//
#ifndef SWG_NETWORK_CONNECTION_LOGICALPACKET_H
#define SWG_NETWORK_CONNECTION_LOGICALPACKET_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

class LogicalPacket
{
public:
    // two-part constructor: data followed by data2 (UdpMisc::CreateQuickLogicalPacket(data, len, data2, len2))
    LogicalPacket(const void *data, int dataLen, const void *data2 = 0, int dataLen2 = 0);

    void AddRef() const;
    void Release() const;

    const void *GetDataPtr() const { return m_data.empty() ? 0 : &m_data[0]; }
    int GetDataLen() const { return static_cast<int>(m_data.size()); }

    // UdpMisc::CreateQuickLogicalPacket
    static const LogicalPacket *CreateQuickLogicalPacket(const void *data, int dataLen, const void *data2 = 0, int dataLen2 = 0);

private:
    LogicalPacket(const LogicalPacket &);
    LogicalPacket &operator=(const LogicalPacket &);
    ~LogicalPacket();

    mutable std::atomic<int> m_refCount;
    std::vector<uint8_t> m_data;
};

#endif
