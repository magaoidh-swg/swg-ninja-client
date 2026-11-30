// WaypointData.cpp -- see WaypointData.h.
#include "WaypointData.h"

#include "UnicodeUtils.h"
#include "UtilityDiag.h"

#include <unordered_map>

namespace
{
    struct NetworkIdHash
    {
        size_t operator()(const NetworkId &id) const { return static_cast<size_t>(id.getValue()) ^ static_cast<size_t>(static_cast<uint64_t>(id.getValue()) >> 32); }
    };

    typedef std::unordered_map<NetworkId, WaypointData *, NetworkIdHash> WaypointMapById;      // hash_map<NetworkId, WaypointData *>

    WaypointMapById &waypointMapById()
    {
        static WaypointMapById s_map;
        return s_map;
    }

    WaypointData *s_invalidWaypoint = nullptr;
}

// ----------------------------------------------------------------------------------------------------------------------

WaypointDataBase::WaypointDataBase()
    : m_appearanceNameCrc(0), m_location(), m_name(), m_color(1), m_active(false)
{
}

void WaypointDataBase::setName(const Unicode::String &name)
{
    if (name.size() < 251)
    {
        m_name = name;
        return;
    }
    UtilityDiag::warning("Warning: truncating waypoint name, not valid if string id: %s", Unicode::wideToNarrow(name).c_str());     // string
    m_name = name.substr(0, 250);
}

// ----------------------------------------------------------------------------------------------------------------------

WaypointData::WaypointData() : WaypointData(NetworkId::cms_invalid) {}

WaypointData::WaypointData(const NetworkId &networkId)
    : WaypointDataBase(), m_changeNotification(new ChangeNotification), m_refCount(0), m_networkId(networkId)
{
    if (m_networkId != NetworkId::cms_invalid)
        waypointMapById()[m_networkId] = this;
}

WaypointData::~WaypointData()
{
    // the original erases the id unconditionally (even when another WaypointData has replaced this one in the map)
    waypointMapById().erase(m_networkId);
    delete m_changeNotification;
    m_changeNotification = nullptr;
}

WaypointData &WaypointData::getInvalidWaypoint()
{
    if (!s_invalidWaypoint)
        s_invalidWaypoint = new WaypointData(NetworkId::cms_invalid);
    return *s_invalidWaypoint;
}

WaypointData *WaypointData::findById(const NetworkId &networkId)
{
    WaypointMapById &m = waypointMapById();
    WaypointMapById::const_iterator it = m.find(networkId);
    return it == m.end() ? nullptr : it->second;
}
