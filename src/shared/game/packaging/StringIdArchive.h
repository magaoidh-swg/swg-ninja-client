//
#ifndef SWG_SHARED_GAME_PACKAGING_STRINGIDARCHIVE_H
#define SWG_SHARED_GAME_PACKAGING_STRINGIDARCHIVE_H

#include "Archive.h"
#include "StringId.h"

namespace Archive
{
    inline void put(ByteStream &target, const StringId &source)
    {
        put(target, source.getTable());
        const uint32_t textIndex = static_cast<uint32_t>(source.getTextIndex());
        put(target, textIndex);
        put(target, source.getText());
    }

    inline void get(ReadIterator &source, StringId &target)
    {
        std::string table;
        std::string text;
        uint32_t textIndex = 0;
        get(source, table);
        get(source, textIndex);
        get(source, text);
        target.setTable(table);
        target.setText(text);
        target.setTextIndex(0);
    }
}

#endif
