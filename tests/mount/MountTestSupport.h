// MountTestSupport.h -- shared helpers of the mount tests: the check macros, synthetic data tables for the three saddle tables, fake hardpoint
// objects that stand in for HardpointObject (clientObject, not part of this library) and an independent ordering model of the saddle tables.
#pragma once

#include "CrcStrings.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffSource.h"
#include "NoRenderAppearance.h"
#include "Object.h"
#include "SaddleExternals.h"
#include "SaddleManager.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace mounttest
{
    inline int &checks() { static int c = 0; return c; }
    inline int &failures() { static int f = 0; return f; }
}

#define MCHECK(cond)                                                                                                 \
    do {                                                                                                             \
        ++mounttest::checks();                                                                                       \
        if (!(cond)) {                                                                                               \
            ++mounttest::failures();                                                                                 \
            if (mounttest::failures() <= 60)                                                                         \
                std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                          \
        }                                                                                                            \
    } while (0)
#define MCHECK_MSG(cond, ...)                                                                                        \
    do {                                                                                                             \
        ++mounttest::checks();                                                                                       \
        if (!(cond)) {                                                                                               \
            ++mounttest::failures();                                                                                 \
            if (mounttest::failures() <= 60) {                                                                       \
                std::printf("FAIL %s:%d  %s: ", __FILE__, __LINE__, #cond);                                          \
                std::printf(__VA_ARGS__);                                                                            \
                std::printf("\n");                                                                                   \
            }                                                                                                        \
        }                                                                                                            \
    } while (0)

namespace mounttest
{
    // ---- the three saddle table rows -------------------------------------------------------------------------------------------------------------
    struct LogicalRow { std::string satOrSktName, logicalSaddleName; };
    struct SaddleRow { std::string logicalSaddleName; int capacity; std::string saddleAppearanceName, clientDataFilename; };
    struct RiderRow { std::string saddleAppearanceName; int seatIndex; std::string riderPose; };

    // an in-memory IFF file system for DataTableManager (IffSource provider)
    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    // DataTable files (FORM DTII / 0001 / COLS, TYPE, ROWS); the column names are parameters so that the failure paths can be exercised
    inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
    inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    inline std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    inline std::string dataTable(const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::vector<std::vector<std::string> > &rows)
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
                if (types[c][0] == 's')
                    cstr(rowsP, rows[r][c]);
                else
                    le32(rowsP, static_cast<uint32_t>(std::atoi(rows[r][c].c_str())));
            }
        return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
    }

    inline std::string logicalTable(const std::vector<LogicalRow> &rows, const char *col0 = "sat_or_skt_name", const char *col1 = "logical_saddle_name")
    {
        std::vector<std::string> cols, types;
        cols.push_back(col0); cols.push_back(col1);
        types.push_back("s"); types.push_back("s");
        std::vector<std::vector<std::string> > r;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            std::vector<std::string> row;
            row.push_back(rows[i].satOrSktName); row.push_back(rows[i].logicalSaddleName);
            r.push_back(row);
        }
        return dataTable(cols, types, r);
    }
    inline std::string saddleTable(const std::vector<SaddleRow> &rows)
    {
        std::vector<std::string> cols, types;
        cols.push_back("logical_saddle_name"); cols.push_back("saddle_capacity"); cols.push_back("saddle_appearance_name"); cols.push_back("client_data_filename");
        types.push_back("s"); types.push_back("i"); types.push_back("s"); types.push_back("s");
        std::vector<std::vector<std::string> > r;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            std::vector<std::string> row;
            row.push_back(rows[i].logicalSaddleName); row.push_back(std::to_string(rows[i].capacity)); row.push_back(rows[i].saddleAppearanceName); row.push_back(rows[i].clientDataFilename);
            r.push_back(row);
        }
        return dataTable(cols, types, r);
    }
    inline std::string riderTable(const std::vector<RiderRow> &rows)
    {
        std::vector<std::string> cols, types;
        cols.push_back("saddle_appearance_name"); cols.push_back("seat_index"); cols.push_back("rider_pose");
        types.push_back("s"); types.push_back("i"); types.push_back("s");
        std::vector<std::vector<std::string> > r;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            std::vector<std::string> row;
            row.push_back(rows[i].saddleAppearanceName); row.push_back(std::to_string(rows[i].seatIndex)); row.push_back(rows[i].riderPose);
            r.push_back(row);
        }
        return dataTable(cols, types, r);
    }

    // ---- an independent model of the CrcString order (CRC first, then the unsigned byte-wise string comparison) -----------------------------------------
    inline int compareCrcStrings(const CrcString &a, const CrcString &b)
    {
        if (a.getCrc() != b.getCrc())
            return a.getCrc() < b.getCrc() ? -1 : 1;
        const unsigned char *x = reinterpret_cast<const unsigned char *>(a.getString());
        const unsigned char *y = reinterpret_cast<const unsigned char *>(b.getString());
        while (*x && *x == *y) { ++x; ++y; }
        return *x == *y ? 0 : (*x < *y ? -1 : 1);
    }

    // a stand-in for HardpointObject (clientObject): an Object with a hardpoint name -
    class FakeHardpointObject : public Object
    {
    public:
        explicit FakeHardpointObject(const CrcString &name) : Object(), m_name(name.getString(), true) {}
        const CrcString &getHardpointName() const { return m_name; }
    private:
        PersistentCrcString m_name;
    };

    inline int &fakeHardpointCreations() { static int n = 0; return n; }
    inline Object *fakeCreateHardpointObject(const CrcString &name)
    {
        ++fakeHardpointCreations();
        return new FakeHardpointObject(name);
    }
    inline bool fakeGetHardpointObjectName(const Object &object, const CrcString *&name)
    {
        const FakeHardpointObject *const hardpoint = dynamic_cast<const FakeHardpointObject *>(&object);
        if (!hardpoint)
            return false;
        name = &hardpoint->getHardpointName();
        return true;
    }
    inline void installFakeHardpointHooks()
    {
        SaddleExternals::resetHooks();
        SaddleExternals::hooks().createHardpointObject = &fakeCreateHardpointObject;
        SaddleExternals::hooks().getHardpointObjectName = &fakeGetHardpointObjectName;
    }

    // the NRND appearance template: an appearance that draws nothing, with a chosen template name
    inline const AppearanceTemplate *makeNoRenderTemplate(const char *name)
    {
        static const uint8_t nrnd[12] = { 'F', 'O', 'R', 'M', 0, 0, 0, 4, 'N', 'R', 'N', 'D' };
        Iff iff;
        iff.setData(std::vector<uint8_t>(nrnd, nrnd + 12));
        NoRenderAppearanceTemplate *const t = new NoRenderAppearanceTemplate(name, &iff);
        t->incrementReference();   // owned by the test: the appearances created from it never delete it when they are released
        return t;
    }
}
