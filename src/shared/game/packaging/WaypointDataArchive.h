// WaypointDataArchive.h -- Archive::put / Archive::get for WaypointDataBase; see WaypointData.h.
// get, put.
#ifndef SWG_SHARED_GAME_PACKAGING_WAYPOINTDATAARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_WAYPOINTDATAARCHIVE_H

#include "LocationArchive.h"
#include "NetworkIdArchive.h"
#include "Archive.h"
#include "Unicode.h"
#include "WaypointData.h"

namespace Archive
{
    inline void get(ReadIterator &source, WaypointDataBase &target)
    {
        get(source, target.m_appearanceNameCrc);
        get(source, target.m_location);
        get(source, target.m_name);
        NetworkId discarded;
        get(source, discarded);                 // preserves the format of old persisted bytestreams; the value is dropped
        get(source, target.m_color);
        get(source, target.m_active);
    }

    inline void put(ByteStream &target, const WaypointDataBase &source)
    {
        put(target, source.m_appearanceNameCrc);
        put(target, source.m_location);
        put(target, source.m_name);
        put(target, NetworkId::cms_invalid);    // preserves the format of old persisted bytestreams
        put(target, source.m_color);
        put(target, source.m_active);
    }
}

#endif
