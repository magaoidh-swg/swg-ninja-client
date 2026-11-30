// "localizationArchive" / "sharedFoundation NetworkIdArchive", now taken from sharedGame packaging) and Vector.
//
// The put / get of StringId and NetworkId live in namespace Archive of the shared game packaging
// library (src/shared/game/packaging StringIdArchive.h / NetworkIdArchive.h), which the client object library links.  A second set here would make
// unqualified put / get calls ambiguous in any translation unit that saw both (ADL finds Archive::put through Archive::ByteStream).  Vector stays here
// (no other library provides it).
//
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTVALUEARCHIVE_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTVALUEARCHIVE_H

#include "Archive.h"
#include "NetworkIdArchive.h"   // swg_shared_game_packaging: Archive::put / get (NetworkId)
#include "StringIdArchive.h"    // swg_shared_game_packaging: Archive::put / get (StringId)
#include "Vector.h"

#include <cstdint>
#include <string>

inline void put(Archive::ByteStream &target, const Vector &source)
{
    Archive::put(target, source.x);
    Archive::put(target, source.y);
    Archive::put(target, source.z);
}

inline void get(Archive::ReadIterator &source, Vector &target)
{
    Archive::get(source, target.x);
    Archive::get(source, target.y);
    Archive::get(source, target.z);
}

#endif
