// SuiCommand::get (the original callers are put / get).
#ifndef SWG_SHARED_GAME_PACKAGING_SUICOMMANDARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_SUICOMMANDARCHIVE_H

#include "SuiCommand.h"

namespace Archive
{
    inline void get(ReadIterator &source, SuiCommand &target) { target.get(source); }
    inline void put(ByteStream &target, const SuiCommand &source) { source.put(target); }
}

#endif
