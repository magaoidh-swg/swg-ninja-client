// TestTables.h -- TEST-ONLY: an in-memory IFF writer, a synthetic DTII data table builder and a map-backed IffProvider (IffSource) for the community manager tests.
#ifndef SWG_TESTS_COMMUNITYMANAGERS_TESTTABLES_H
#define SWG_TESTS_COMMUNITYMANAGERS_TESTTABLES_H

#include "IffSource.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace CmTables
{
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
    inline void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
    inline std::string chunk(const char *tag, const std::string &payload)
    {
        std::string s(tag, 4);
        be32(s, static_cast<uint32_t>(payload.size()));
        s += payload;
        return s;
    }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        s += std::string(type, 4);
        s += children;
        return s;
    }

    // DTII / 0001: columns with the types "s" (string), "i" (int), rows of text values
    inline std::string simpleTable(const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::vector<std::vector<std::string> > &rows)
    {
        std::string colsP;
        le32(colsP, static_cast<uint32_t>(cols.size()));
        for (size_t i = 0; i < cols.size(); ++i)
            cstr(colsP, cols[i]);
        std::string typeP;
        for (size_t i = 0; i < types.size(); ++i)
            cstr(typeP, types[i]);
        std::string rowsP;
        le32(rowsP, static_cast<uint32_t>(rows.size()));
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < cols.size(); ++c)
            {
                const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                if (types[c][0] == 's')
                    cstr(rowsP, v);
                else
                    le32(rowsP, static_cast<uint32_t>(std::atoi(v.c_str())));
            }
        return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
    }

    // datatables/chat/default_text_colors.iff: stringId, r, g, b
    inline std::string defaultTextColorsTable(const std::vector<std::vector<std::string> > &rows)
    {
        std::vector<std::string> cols;
        cols.push_back("stringId");
        cols.push_back("r");
        cols.push_back("g");
        cols.push_back("b");
        std::vector<std::string> types;
        types.push_back("s");
        types.push_back("i");
        types.push_back("i");
        types.push_back("i");
        return simpleTable(cols, types, rows);
    }

    // datatables/matchmaking/matchmaking.iff: category, type
    inline std::string matchMakingTable(const std::vector<std::vector<std::string> > &rows)
    {
        std::vector<std::string> cols;
        cols.push_back("category");
        cols.push_back("type");
        std::vector<std::string> types;
        types.push_back("s");
        types.push_back("s");
        return simpleTable(cols, types, rows);
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        bool exists(const std::string &p) const override { return files.count(p) != 0; }
        bool read(const std::string &p, std::vector<uint8_t> &out) const override
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
}

#endif
