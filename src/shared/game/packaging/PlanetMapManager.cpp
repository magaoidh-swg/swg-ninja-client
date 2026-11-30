// PlanetMapManager.cpp -- see PlanetMapManager.h.
#include "PlanetMapManager.h"

#include "CrcString.h"
#include "DataTable.h"
#include "IffSource.h"
#include "UnicodeUtils.h"
#include "UtilityDiag.h"

#include <map>
#include <utility>

namespace
{
    typedef std::pair<uint32_t, bool> FactionAndVisibility;

    std::map<uint8_t, std::string> s_typeNameMap;
    std::map<std::string, uint8_t> s_nameTypeMap;
    std::map<uint8_t, StringId> s_typeStringMap;
    std::map<uint8_t, FactionAndVisibility> s_typeFactionMap;

    bool s_installed = false;
    uint8_t s_cityCategory = 0;
    uint8_t s_waypointCategory = 0;
    uint8_t s_poiCategory = 0;

    enum DtCols
    {
        DC_name,
        DC_index,
        DC_isCategory,
        DC_isSubCategory,
        DC_canBeActive,
        DC_faction,
        DC_factionVisibleOnly
    };

    void install()
    {
        if (s_installed)
            return;
        s_installed = true;

        const char *const filename = "datatables/player/planet_map_cat.iff";
        Iff iff;
        if (!IffSource::open(filename, iff, true))
        {
            UtilityDiag::warning("Data file %s not available.", filename);
            return;
        }
        DataTable dt;
        dt.load(iff);

        const std::string table("map_loc_cat_n");
        const int numRows = dt.getNumRows();
        for (int i = 0; i < numRows; ++i)
        {
            const std::string &name = dt.getStringValue(DC_name, i);
            const uint8_t index = static_cast<uint8_t>(dt.getIntValue(DC_index, i));
            const StringId str(table, name);
            const std::string &faction = dt.getStringValue(DC_faction, i);

            s_typeNameMap.insert(std::make_pair(index, name));
            s_nameTypeMap.insert(std::make_pair(name, index));
            s_typeStringMap.insert(std::make_pair(index, str));

            if (name == "city")
                s_cityCategory = index;
            else if (name == "waypoint")
                s_waypointCategory = index;
            else if (name == "poi")
                s_poiCategory = index;

            if (!faction.empty())
            {
                const bool factionVisibleOnly = dt.getIntValue(DC_factionVisibleOnly, i) != 0;
                s_typeFactionMap.insert(std::make_pair(index, FactionAndVisibility(CrcString::normalizeAndCalculate(faction.c_str()), factionVisibleOnly)));
            }
        }
    }
}

void PlanetMapManager::resetForTest()
{
    s_typeNameMap.clear();
    s_nameTypeMap.clear();
    s_typeStringMap.clear();
    s_typeFactionMap.clear();
    s_installed = false;
    s_cityCategory = s_waypointCategory = s_poiCategory = 0;
}

bool PlanetMapManager::checkCategoryFaction(uint8_t category, uint32_t &faction, bool &factionVisibilityOnly)
{
    install();
    const std::map<uint8_t, FactionAndVisibility>::const_iterator it = s_typeFactionMap.find(category);
    if (it == s_typeFactionMap.end())
        return false;
    faction = it->second.first;
    factionVisibilityOnly = it->second.second;
    return true;
}

Vector PlanetMapManager::convertPositionToFictional(const std::string &, const Vector &pos_w)
{
    install();
    return pos_w;
}

Vector PlanetMapManager::convertPositionFromFictional(const std::string &, const Vector &fictionalPos_w)
{
    install();
    return fictionalPos_w;
}

const std::string &PlanetMapManager::findCategoryName(uint8_t category)
{
    install();
    const std::map<uint8_t, std::string>::const_iterator it = s_typeNameMap.find(category);
    if (it != s_typeNameMap.end())
        return it->second;
    static const std::string emptyString;
    return emptyString;
}

const StringId &PlanetMapManager::findCategoryStringId(uint8_t category)
{
    install();
    const std::map<uint8_t, StringId>::const_iterator it = s_typeStringMap.find(category);
    if (it != s_typeStringMap.end())
        return it->second;
    return StringId::cms_invalid;
}

uint8_t PlanetMapManager::findCategory(const std::string &name)
{
    install();
    if (name.empty())
        return 0;
    const std::map<std::string, uint8_t>::const_iterator it = s_nameTypeMap.find(name);
    return it == s_nameTypeMap.end() ? 0 : it->second;
}

uint8_t PlanetMapManager::getCityCategory()
{
    install();
    return s_cityCategory;
}

uint8_t PlanetMapManager::getWaypointCategory()
{
    install();
    return s_waypointCategory;
}

uint8_t PlanetMapManager::getPoiCategory()
{
    install();
    return s_poiCategory;
}

PlanetMapManager::MapLocationCategories PlanetMapManager::resolveMapLocationCategories(const NetworkId &locationId, const Unicode::String &locationName,
                                                                                         const std::string &categoryName, const std::string &subCategoryName, int flags)
{
    MapLocationCategories c;
    c.category = findCategory(categoryName);
    c.subCategory = findCategory(subCategoryName);
    c.result = c.category != 0 && (c.subCategory != 0 || subCategoryName.empty());
    if (!c.result)
        UtilityDiag::warning("PlanetMapManager::makeMapLocation failed for id=[%s], name=[%s], cat=[%s], subcat=[%s], flags=[%d]",
                             locationId.getValueString().c_str(), Unicode::wideToNarrow(locationName).c_str(), categoryName.c_str(), subCategoryName.c_str(), flags);
    return c;
}
