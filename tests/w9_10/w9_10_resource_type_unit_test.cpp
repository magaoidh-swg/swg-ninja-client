// w9_10_resource_type_unit_test -- behaviour of ResourceTypeManager with expectations derived by hand from the original's behaviour
// (see src/client/game/resource/ResourceTypeManager.h).  The resource class tree is a SYNTHETIC
// datatables/resource/resource_tree.iff (the loader builds the real ResourceClassObjects from it); the string table "client" is in memory.
#include "TestHarness.h"
#include "CraftingTestSupport.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "IffSource.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "ResourceClassObject.h"
#include "ResourceIconManager.h"
#include "ResourceTypeManager.h"
#include "TreeFile.h"
#include "Universe.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace CraftingTest;

namespace
{
    std::vector<std::string> g_warnings;
    void reportSink(int, const char *text)
    {
        g_warnings.push_back(text);
    }
    bool warned(const char *fragment)
    {
        for (size_t i = 0; i < g_warnings.size(); ++i)
            if (g_warnings[i].find(fragment) != std::string::npos)
                return true;
        return false;
    }

    // ---- a minimal DTII writer (as tests/resourcesCrafting/resources_test.cpp) -----------------------------------------------------------------------------------
    namespace iffw
    {
        void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
        std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
        std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
        std::string table(const std::vector<std::string> &cols, const std::vector<std::string> &types, const std::vector<std::vector<std::string> > &rows)
        {
            std::string colsP; le32(colsP, static_cast<uint32_t>(cols.size())); for (size_t i = 0; i < cols.size(); ++i) cstr(colsP, cols[i]);
            std::string typeP; for (size_t i = 0; i < types.size(); ++i) cstr(typeP, types[i]);
            std::string rowsP; le32(rowsP, static_cast<uint32_t>(rows.size()));
            for (size_t r = 0; r < rows.size(); ++r)
                for (size_t c = 0; c < cols.size(); ++c)
                {
                    const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                    if (types[c][0] == 's') cstr(rowsP, v); else le32(rowsP, static_cast<uint32_t>(std::atoi(v.c_str())));
                }
            return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
        }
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

    struct TestUniverse : public Universe
    {
        virtual void resourceClassTreeLoaded(const std::map<int, ResourceClassObject *> &) {}
        virtual ResourceClassObject *makeResourceClassObject() { return new ResourceClassObject; }
    };

    std::vector<std::string> treeColumns()
    {
        const char *c[] = { "INDEX", "CLASS 1", "CLASS 2", "CLASS 3", "CLASS 4", "CLASS 5", "CLASS 6", "CLASS 7", "CLASS 8", "ENUM", "Maximum # types", "Minimum # types",
                            "Maximum # Pools", "Minimum # Pools", "Resource Container Type", "Random Name Class", "Recycled", "Permanent" };
        return std::vector<std::string>(c, c + sizeof(c) / sizeof(c[0]));
    }
    std::vector<std::string> treeTypes()
    {
        std::vector<std::string> t;
        for (const char *p = "isssssssssiiiissii"; *p; ++p)
            t.push_back(std::string(1, *p));
        return t;
    }
    std::vector<std::string> makeRow(int index, int depth, const char *friendly, const char *enumName)
    {
        std::vector<std::string> row(18);
        row[0] = std::to_string(index);
        if (depth > 0)
            row[static_cast<size_t>(depth)] = friendly;
        row[9] = enumName;
        for (size_t i = 10; i < 14; ++i)
            row[i] = "1";
        row[14] = "";
        row[15] = "";
        row[16] = "0";
        row[17] = "0";
        return row;
    }

    Unicode::String W(const char *s) { return Unicode::narrowToWide(s); }

    void installClientTable()
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        std::vector<StfEntry> entries;
        StfEntry e;
        e.id = 1;
        e.name = "resource_type_label_prose";
        e.text = "%TU (%TT)";      // %<variable><participant>: T = the name, U = the source participant, T = the target participant
        entries.push_back(e);
        f->add("string/en/client.stf", makeStf(entries));
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    void testTable()
    {
        std::printf("-- the type table (clear findTypeByName setTypeInfo findTypeParent findTypeDisplayName)\n");
        ResourceTypeManager::clear();
        CHECK_EQ(ResourceTypeManager::getTypeCount(), static_cast<size_t>(0));

        // the guards: an id of 0, an empty name and an empty parent all leave the table alone
        ResourceTypeManager::setTypeInfo(NetworkId(0), W("Iron"), "iron");
        ResourceTypeManager::setTypeInfo(NetworkId(5), Unicode::String(), "iron");
        ResourceTypeManager::setTypeInfo(NetworkId(5), W("Iron"), "");
        CHECK_EQ(ResourceTypeManager::getTypeCount(), static_cast<size_t>(0));

        ResourceTypeManager::setTypeInfo(NetworkId(300), W("Amazon Iron"), "iron");
        ResourceTypeManager::setTypeInfo(NetworkId(100), W("Aluminum"), "aluminum");
        ResourceTypeManager::setTypeInfo(NetworkId(200), W("Amazon Iron"), "steel");     // the same display name under another id
        CHECK_EQ(ResourceTypeManager::getTypeCount(), static_cast<size_t>(3));

        Unicode::String name;
        std::string parent;
        CHECK(ResourceTypeManager::findTypeDisplayName(NetworkId(100), name) && name == W("Aluminum"));
        CHECK(ResourceTypeManager::findTypeParent(NetworkId(100), parent) && parent == "aluminum");
        name = W("untouched");
        parent = "untouched";
        CHECK(!ResourceTypeManager::findTypeDisplayName(NetworkId(101), name) && name == W("untouched"));
        CHECK(!ResourceTypeManager::findTypeParent(NetworkId(101), parent) && parent == "untouched");

        // findTypeByName: the FIRST entry in id order (map order) with the name; the invalid id when none
        CHECK(ResourceTypeManager::findTypeByName(W("Amazon Iron")) == NetworkId(200));
        CHECK(ResourceTypeManager::findTypeByName(W("Aluminum")) == NetworkId(100));
        CHECK(ResourceTypeManager::findTypeByName(W("aluminum")) == NetworkId::cms_invalid);      // case sensitive
        CHECK(ResourceTypeManager::findTypeByName(Unicode::String()) == NetworkId::cms_invalid);
        CHECK(&ResourceTypeManager::findTypeByName(W("nothing")) == &NetworkId::cms_invalid);

        // the same id again replaces the entry (map operator[]); no localisation of '@' names in this build
        ResourceTypeManager::setTypeInfo(NetworkId(100), W("@resource/resource_names:aluminum_x"), "aluminum_x");
        CHECK_EQ(ResourceTypeManager::getTypeCount(), static_cast<size_t>(3));
        CHECK(ResourceTypeManager::findTypeDisplayName(NetworkId(100), name) && name == W("@resource/resource_names:aluminum_x"));
        CHECK(ResourceTypeManager::findTypeParent(NetworkId(100), parent) && parent == "aluminum_x");
        CHECK(ResourceTypeManager::findTypeByName(W("Aluminum")) == NetworkId::cms_invalid);

        ResourceTypeManager::clear();
        CHECK_EQ(ResourceTypeManager::getTypeCount(), static_cast<size_t>(0));
        CHECK(!ResourceTypeManager::findTypeDisplayName(NetworkId(100), name));
        ResourceTypeManager::clear();      // clearing an empty table is fine
    }

    void testClasses()
    {
        std::printf("-- the resource class lookups (findTypeParent findTypeParentDisplayName createTypeDisplayLabel)\n");
        MapProvider provider;
        std::vector<std::vector<std::string> > rows;
        rows.push_back(makeRow(1, 1, "Resource", "resource"));
        rows.push_back(makeRow(2, 2, "Organic", "organic"));
        rows.push_back(makeRow(3, 3, "Flora", "flora"));
        rows.push_back(makeRow(4, 2, "Inorganic", "inorganic"));
        provider.files["datatables/resource/resource_tree.iff"] = iffw::table(treeColumns(), treeTypes(), rows);
        IffSource::setProvider(&provider);
        TestUniverse *u = new TestUniverse;
        Universe::installDerived(u);
        ResourceClassObject::loadTreeFromIff();
        CHECK(u->getResourceClassByName("flora") != nullptr);
        CHECK(u->getResourceClassByName("flora")->getFriendlyName() == "Flora");

        installClientTable();
        ResourceTypeManager::clear();
        ResourceTypeManager::setTypeInfo(NetworkId(1), W("Acid Roses"), "flora");
        ResourceTypeManager::setTypeInfo(NetworkId(2), W("Zinc"), "inorganic");
        ResourceTypeManager::setTypeInfo(NetworkId(3), W("Ghost"), "no_such_class");

        CHECK(ResourceTypeManager::findTypeParent(NetworkId(1)) == u->getResourceClassByName("flora"));
        CHECK(ResourceTypeManager::findTypeParent(NetworkId(2)) == u->getResourceClassByName("inorganic"));
        CHECK(ResourceTypeManager::findTypeParent(NetworkId(3)) == nullptr);      // the class name is unknown to the universe
        CHECK(ResourceTypeManager::findTypeParent(NetworkId(4)) == nullptr);      // the type is unknown

        Unicode::String name = W("untouched");
        CHECK(ResourceTypeManager::findTypeParentDisplayName(NetworkId(1), name) && name == W("Flora"));
        CHECK(ResourceTypeManager::findTypeParentDisplayName(NetworkId(2), name) && name == W("Inorganic"));
        name = W("untouched");
        CHECK(!ResourceTypeManager::findTypeParentDisplayName(NetworkId(3), name) && name == W("untouched"));
        CHECK(!ResourceTypeManager::findTypeParentDisplayName(NetworkId(4), name) && name == W("untouched"));

        // the label: the prose resource_type_label_prose with the display name as the source and the friendly class name as the target
        g_warnings.clear();
        Unicode::String label = W("untouched");
        CHECK(ResourceTypeManager::createTypeDisplayLabel(NetworkId(1), label));
        CHECK(Unicode::wideToNarrow(label) == "Acid Roses (Flora)");
        CHECK(ResourceTypeManager::createTypeDisplayLabel(NetworkId(2), label));
        CHECK(Unicode::wideToNarrow(label) == "Zinc (Inorganic)");
        CHECK(!warned("type with no parent"));
        label = W("untouched");
        CHECK(!ResourceTypeManager::createTypeDisplayLabel(NetworkId(3), label));     // the class is unknown: a warning and false
        CHECK(warned("type with no parent"));
        CHECK(label == W("untouched"));
        g_warnings.clear();
        CHECK(!ResourceTypeManager::createTypeDisplayLabel(NetworkId(4), label));     // the type is unknown: false and no warning
        CHECK(!warned("type with no parent"));
        CHECK(label == W("untouched"));

        ResourceTypeManager::install();       // binds the type parent lookup of ResourceIconManager (it calls findTypeParent)
        ResourceTypeManager::clear();
        Universe::remove();
        IffSource::setProvider(nullptr);
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&reportSink);
    PerThreadData::install();
    DataTableManager::install(true);
    testTable();
    testClasses();
    std::printf("w9_10_resource_type_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
