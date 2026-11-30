// "localizationArchive" / "sharedFoundation NetworkIdArchive", now taken from sharedGame packaging) and Vector.
//
// This header was StringIdArchive.h and carried its own global put / get for StringId and
// NetworkId. The same functions exist in namespace Archive (src/shared/game/packaging
// StringIdArchive.h / NetworkIdArchive.h), with identical bodies. The two sets made unqualified put / get calls ambiguous in any translation unit
// that saw both (ADL finds Archive::put through Archive::ByteStream), and both files were named StringIdArchive.h. The client copies are removed;
// the client object library links swg_shared_game_packaging and uses b11's overloads. Vector stays here (no other library provides it).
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
