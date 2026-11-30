// ItemTypeListArchive.h -- the wire form of the commodities item type list ("CommoditiesItemTypeListResponse"): a
// GenericValueTypeMessage<std::pair<std::string, std::map<int, std::map<int, StringId>>>>.
//
#ifndef SWG_CLIENT_GAME_COMMERCE_ITEMTYPELISTARCHIVE_H
#define SWG_CLIENT_GAME_COMMERCE_ITEMTYPELISTARCHIVE_H

#include "Archive.h"
#include "StringId.h"

#include <cstdint>
#include <map>
#include <string>

namespace Archive
{
    inline void putItemTypeStringId(ByteStream &target, const StringId &id)
    {
        put(target, id.getTable());
        put(target, static_cast<uint32_t>(id.getTextIndex()));
        put(target, id.getText());
    }

    inline void getItemTypeStringId(ReadIterator &source, StringId &id)
    {
        std::string table;
        uint32_t index = 0;
        std::string text;
        get(source, table);
        get(source, index);
        get(source, text);
        id.setTable(table);
        id.setText(text);
        id.setTextIndex(index);
    }

    inline void put(ByteStream &target, const std::map<int, std::map<int, StringId> > &source)
    {
        put(target, static_cast<uint32_t>(source.size()));
        for (std::map<int, std::map<int, StringId> >::const_iterator i = source.begin(); i != source.end(); ++i)
        {
            put(target, static_cast<int32_t>(i->first));
            put(target, static_cast<uint32_t>(i->second.size()));
            for (std::map<int, StringId>::const_iterator j = i->second.begin(); j != i->second.end(); ++j)
            {
                put(target, static_cast<int32_t>(j->first));
                putItemTypeStringId(target, j->second);
            }
        }
    }

    inline void get(ReadIterator &source, std::map<int, std::map<int, StringId> > &target)
    {
        uint32_t outerCount = 0;
        get(source, outerCount);
        for (uint32_t o = 0; o < outerCount; ++o)
        {
            int32_t outerKey = 0;
            get(source, outerKey);
            std::map<int, StringId> inner;
            uint32_t innerCount = 0;
            get(source, innerCount);
            for (uint32_t n = 0; n < innerCount; ++n)
            {
                int32_t innerKey = 0;
                get(source, innerKey);
                StringId id;
                getItemTypeStringId(source, id);
                inner[innerKey] = id;
            }
            target[outerKey] = inner;
        }
    }
}

#endif
