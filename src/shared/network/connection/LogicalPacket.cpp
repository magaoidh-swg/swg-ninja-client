// LogicalPacket.cpp -- see LogicalPacket.h.
#include "LogicalPacket.h"

#include <cstring>

LogicalPacket::LogicalPacket(const void *data, int dataLen, const void *data2, int dataLen2)
    : m_refCount(1)
    , m_data()
{
    if (dataLen < 0)
        dataLen = 0;
    if (dataLen2 < 0 || !data2)
        dataLen2 = 0;
    m_data.resize(static_cast<size_t>(dataLen) + static_cast<size_t>(dataLen2));
    if (dataLen > 0 && data)
        std::memcpy(&m_data[0], data, static_cast<size_t>(dataLen));
    if (dataLen2 > 0)
        std::memcpy(&m_data[0] + dataLen, data2, static_cast<size_t>(dataLen2));
}

LogicalPacket::~LogicalPacket()
{
}

void LogicalPacket::AddRef() const
{
    ++m_refCount;
}

void LogicalPacket::Release() const
{
    if (--m_refCount == 0)
        delete this;
}

const LogicalPacket *LogicalPacket::CreateQuickLogicalPacket(const void *data, int dataLen, const void *data2, int dataLen2)
{
    return new LogicalPacket(data, dataLen, data2, dataLen2);
}
