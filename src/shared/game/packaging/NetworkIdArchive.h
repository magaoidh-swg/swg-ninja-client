//
#ifndef SWG_SHARED_GAME_PACKAGING_NETWORKIDARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_NETWORKIDARCHIVE_H

#include "Archive.h"
#include "NetworkId.h"

namespace Archive
{
    inline void put(ByteStream &target, const NetworkId &source)
    {
        const int64_t value = source.getValue();
        target.put(&value, sizeof(value));
    }

    inline void get(ReadIterator &source, NetworkId &target)
    {
        int64_t value = 0;
        source.get(&value, sizeof(value));
        target = NetworkId(value);
    }
}

#endif
