// NetworkId.h -- 64-bit object id.
#ifndef SWG_FOUNDATION_NETWORKID_H
#define SWG_FOUNDATION_NETWORKID_H

#include <cstdint>
#include <string>
#include "LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class NetworkId
{
public:
    typedef int64_t NetworkIdType;

    static const NetworkId cms_invalid;

    NetworkId() : m_value(0) {}
    explicit NetworkId(NetworkIdType value) : m_value(value) {}
    explicit NetworkId(const std::string &value);

    NetworkIdType getValue() const { return m_value; }
    std::string   getValueString() const;

    bool isValid() const { return m_value != 0; }
    bool operator==(const NetworkId &rhs) const { return m_value == rhs.m_value; }
    bool operator!=(const NetworkId &rhs) const { return m_value != rhs.m_value; }
    bool operator<(const NetworkId &rhs) const { return m_value < rhs.m_value; }

private:
    NetworkIdType m_value;
};

SWG_ORIGINAL_LAYOUT(sizeof(NetworkId) == 8, "NetworkId is 8 bytes (stores two dwords)");

#endif
