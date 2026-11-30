// WaypointArchive.h -- Archive::put / Archive::get for Waypoint (declarations; defined in Waypoint.cpp).
//   get(ReadIterator &, Waypoint &)  u32 crc, Location, Unicode name, NetworkId, u8 color, u8 active; a valid id attaches the target to
//                                                the registered WaypointData (creating it) and applies the values through the notifying setters; an
//   put(ByteStream &, Waypoint const &)  crc, location, name, networkId, color, active
#ifndef SWG_SHARED_GAME_PACKAGING_WAYPOINTARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_WAYPOINTARCHIVE_H

#include "Archive.h"

class Waypoint;

namespace Archive
{
    void get(ReadIterator &source, Waypoint &target);
    void put(ByteStream &target, const Waypoint &source);
}

#endif
