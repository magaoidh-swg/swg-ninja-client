// AuctionTokenArchive.h -- Archive::put / Archive::get for AuctionToken; see AuctionToken.h.
#ifndef SWG_SHARED_GAME_PACKAGING_AUCTIONTOKENARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_AUCTIONTOKENARCHIVE_H

#include "Archive.h"
#include "AuctionToken.h"
#include "UtilityDiag.h"

namespace Archive
{
    inline void get(ReadIterator &source, AuctionToken &target)
    {
        int version = 0;
        get(source, version);
        if (version != 0)
        {
            UtilityDiag::warning("invalid AuctionTokenArchive version %d", version);        // string
            throw ReadException("invalid AuctionTokenArchive version");                      // string
        }
        get(source, target.sharedTemplateName);
        get(source, target.customizationData);
    }

    inline void put(ByteStream &target, const AuctionToken &source)
    {
        put(target, static_cast<int>(0));
        put(target, source.sharedTemplateName);
        put(target, source.customizationData);
    }
}

#endif
