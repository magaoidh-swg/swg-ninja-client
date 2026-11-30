// ProsePackageParticipantArchive.h).
//
#ifndef SWG_SHARED_GAME_PACKAGING_PROSEPACKAGEARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_PROSEPACKAGEARCHIVE_H

#include "NetworkIdArchive.h"
#include "ProsePackage.h"
#include "StringIdArchive.h"
#include "Archive.h"
#include "Unicode.h"

namespace Archive
{
    inline void get(ReadIterator &source, ProsePackageParticipant &target)
    {
        get(source, target.id);
        get(source, target.stringId);
        get(source, target.str);
    }

    inline void put(ByteStream &target, const ProsePackageParticipant &source)
    {
        put(target, source.id);
        put(target, source.stringId);
        put(target, source.str);
    }

    inline void get(ReadIterator &source, ProsePackage &target)
    {
        get(source, target.stringId);
        get(source, target.actor);
        get(source, target.target);
        get(source, target.other);
        get(source, target.digitInteger);
        get(source, target.digitFloat);
        get(source, target.complexGrammar);
    }

    inline void put(ByteStream &target, const ProsePackage &source)
    {
        put(target, source.stringId);
        put(target, source.actor);
        put(target, source.target);
        put(target, source.other);
        put(target, source.digitInteger);
        put(target, source.digitFloat);
        put(target, source.complexGrammar);
    }
}

#endif
