// NetworkId.cpp -- see NetworkId.h.
#include "NetworkId.h"

#include <cstdio>

const NetworkId NetworkId::cms_invalid;

// value starts at 0 (both dwords zeroed), then sscanf "%I64i"
NetworkId::NetworkId(const std::string &value) : m_value(0)
{
    long long parsed = 0;
    // MSVC's "%I64i" == "%lli": base auto-detect (0x -> hex, leading 0 -> octal, otherwise decimal).
    if (std::sscanf(value.c_str(), "%lli", &parsed) == 1)
        m_value = static_cast<NetworkIdType>(parsed);
}

std::string NetworkId::getValueString() const
{
    char buffer[256];
    std::snprintf(buffer, sizeof(buffer), "%lli", static_cast<long long>(m_value));
    return std::string(buffer);
}
