// Waypoint.cpp -- see Waypoint.h.
#include "Waypoint.h"

#include "LocationArchive.h"
#include "NetworkIdArchive.h"
#include "Archive.h"
#include "Unicode.h"
#include "WaypointArchive.h"

namespace
{
    // static name table at (8 std::strings): "invisible", "blue", "green", "orange", "yellow", "purple", "white", "space"
    const std::string s_colorNames[Waypoint::NumColors] = { "invisible", "blue", "green", "orange", "yellow", "purple", "white", "space" };
}

Waypoint::Waypoint() : m_data(nullptr), m_loadNotification()
{
    m_data = &WaypointData::getInvalidWaypoint();
    ++m_data->m_refCount;
}

Waypoint::Waypoint(const NetworkId &id) : m_data(nullptr), m_loadNotification()
{
    if (id == NetworkId::cms_invalid)
        m_data = &WaypointData::getInvalidWaypoint();
    else
        m_data = new WaypointData(id);
    ++m_data->m_refCount;
}

Waypoint::Waypoint(const Waypoint &rhs) : m_data(rhs.m_data), m_loadNotification()
{
    ++m_data->m_refCount;
}

Waypoint::~Waypoint()
{
    releaseData(nullptr);
}

Waypoint &Waypoint::operator=(const Waypoint &rhs)
{
    if (&rhs != this)
        releaseData(rhs.m_data);
    return *this;
}

bool Waypoint::operator!=(const Waypoint &) const
{
    return true;                                                                               // "force deltas"
}

unsigned char Waypoint::getColorIdByName(const std::string &colorName)
{
    for (int i = 0; i < NumColors; ++i)
        if (colorName == s_colorNames[i])
            return static_cast<unsigned char>(i);
    return static_cast<unsigned char>(Invisible);
}

const std::string &Waypoint::getColorNameById(unsigned char color)
{
    if (color < NumColors)
        return s_colorNames[color];
    static const std::string s_empty;
    return s_empty;
}

Waypoint Waypoint::getWaypointById(const NetworkId &id)
{
    Waypoint result;
    WaypointData *const data = WaypointData::findById(id);
    if (data)
        result.releaseData(data);
    return result;
}

void Waypoint::set(const WaypointDataBase &wd)
{
    m_data->m_appearanceNameCrc = wd.m_appearanceNameCrc;
    m_data->m_location = wd.m_location;
    m_data->setName(wd.m_name);
    m_data->m_color = wd.m_color < NumColors ? wd.m_color : static_cast<unsigned char>(NumColors - 1);
    m_data->m_active = wd.m_active;
    m_data->m_changeNotification->emitMessage(*this);
}

void Waypoint::setAppearanceNameCrc(unsigned int crc)
{
    m_data->m_appearanceNameCrc = crc;
    m_data->m_changeNotification->emitMessage(*this);
}

void Waypoint::setLocation(const Location &location)
{
    m_data->m_location = location;
    m_data->m_changeNotification->emitMessage(*this);
}

void Waypoint::setName(const Unicode::String &name)
{
    m_data->setName(name);
    m_data->m_changeNotification->emitMessage(*this);
}

void Waypoint::setColor(unsigned char color)
{
    m_data->m_color = color < NumColors ? color : static_cast<unsigned char>(NumColors - 1);
    m_data->m_changeNotification->emitMessage(*this);
}

void Waypoint::setActive(bool active)
{
    m_data->m_active = active;
    m_data->m_changeNotification->emitMessage(*this);
}

void Waypoint::releaseData(WaypointData *replacement)
{
    if (replacement == m_data)
        return;
    if (replacement)
    {
        m_loadNotification.emitMessage(*replacement->m_changeNotification);
        ++replacement->m_refCount;
    }
    --m_data->m_refCount;
    if (m_data->m_refCount < 1 && m_data != &WaypointData::getInvalidWaypoint() && m_data != nullptr)
        delete m_data;
    m_data = replacement;
}

// ----------------------------------------------------------------------------------------------------------------------
namespace Archive
{
    void get(ReadIterator &source, Waypoint &target)
    {
        unsigned int appearanceNameCrc = 0;
        Location location;
        Unicode::String name;
        NetworkId networkId;
        uint8_t color = 0;
        bool active = false;

        get(source, appearanceNameCrc);
        get(source, location);
        get(source, name);
        get(source, networkId);
        get(source, color);
        get(source, active);

        if (networkId == NetworkId::cms_invalid)
        {
            // an unpacked waypoint without a valid id just points at the invalid waypoint
            target.releaseData(&WaypointData::getInvalidWaypoint());            // through the friend wrapper
        }
        else
        {
            WaypointData *data = WaypointData::findById(networkId);
            if (!data)
                data = new WaypointData(networkId);
            target.releaseData(data);                                           // through the friend wrapper
            target.setAppearanceNameCrc(appearanceNameCrc);
            target.setLocation(location);
            target.setName(name);
            target.setColor(color);
            target.setActive(active);
        }
    }

    void put(ByteStream &target, const Waypoint &source)
    {
        put(target, static_cast<uint32_t>(source.getAppearanceNameCrc()));
        put(target, source.getLocation());
        put(target, source.getName());
        put(target, source.getNetworkId());
        put(target, static_cast<uint8_t>(source.getColor()));
        put(target, source.isActive());
    }
}
