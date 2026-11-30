// SuiPageData::get (the original wrappers are put / get).
#ifndef SWG_SHARED_GAME_PACKAGING_SUIPAGEDATAARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_SUIPAGEDATAARCHIVE_H

#include "SuiPageData.h"

namespace Archive
{
    inline void get(ReadIterator &source, SuiPageData &target) { target.get(source); }
    inline void put(ByteStream &target, const SuiPageData &source) { source.put(target); }
}

#endif
