// WaypointData.h -- the data model of a waypoint: WaypointDataBase (what is sent over the wire / out of band) and WaypointData
// (the reference-counted record shared by every Waypoint handle with the same network id).
//
#ifndef SWG_SHARED_GAME_PACKAGING_WAYPOINTDATA_H
#define SWG_SHARED_GAME_PACKAGING_WAYPOINTDATA_H

#include "Location.h"
#include "NetworkId.h"
#include "Transceiver.h"
#include "Unicode.h"

#include <cstdint>

class Waypoint;

class WaypointDataBase
{
public:
    WaypointDataBase();
    void setName(const Unicode::String &name);

    unsigned int    m_appearanceNameCrc;
    Location        m_location;
    Unicode::String m_name;
    uint8_t         m_color;
    bool            m_active;
};

class WaypointData : public WaypointDataBase
{
public:
    typedef MessageDispatch::Transceiver<const Waypoint &, void *> ChangeNotification;

    WaypointData();                                             // WaypointData(NetworkId::cms_invalid)
    explicit WaypointData(const NetworkId &networkId);
    ~WaypointData();

    static WaypointData &getInvalidWaypoint();
    // lookup in the id map (hash_map::find); nullptr when absent
    static WaypointData *findById(const NetworkId &networkId);

    ChangeNotification *m_changeNotification;
    int                 m_refCount;
    NetworkId           m_networkId;

private:
    WaypointData(const WaypointData &);
    WaypointData &operator=(const WaypointData &);
};

#endif
