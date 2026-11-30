//
#ifndef SWG_SHARED_GAME_PACKAGING_LOCATIONARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_LOCATIONARCHIVE_H

#include "Location.h"
#include "NetworkIdArchive.h"

namespace Archive
{
    inline void get(ReadIterator &source, Location &target)
    {
        Vector coordinates;
        NetworkId cell;
        uint32_t sceneIdCrc = 0;
        get(source, coordinates.x);
        get(source, coordinates.y);
        get(source, coordinates.z);
        get(source, cell);
        get(source, sceneIdCrc);
        target.setCoordinates(coordinates);
        target.setCell(cell);
        target.setSceneIdCrc(sceneIdCrc);
    }

    inline void put(ByteStream &target, const Location &source)
    {
        put(target, source.getCoordinates().x);
        put(target, source.getCoordinates().y);
        put(target, source.getCoordinates().z);
        put(target, source.getCell());
        put(target, static_cast<uint32_t>(source.getSceneIdCrc()));
    }
}

#endif
