// PlanetMapManager.h -- planet map location categories (datatables/player/planet_map_cat.iff).
//
#ifndef SWG_SHARED_GAME_PACKAGING_PLANETMAPMANAGER_H
#define SWG_SHARED_GAME_PACKAGING_PLANETMAPMANAGER_H

#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>

class PlanetMapManager
{
public:
    static Vector convertPositionToFictional(const std::string &sceneId, const Vector &pos_w);
    static Vector convertPositionFromFictional(const std::string &sceneId, const Vector &fictionalPos_w);

    static const std::string &findCategoryName(uint8_t category);
    static const StringId &findCategoryStringId(uint8_t category);
    static uint8_t findCategory(const std::string &name);

    static uint8_t getCityCategory();
    static uint8_t getWaypointCategory();
    static uint8_t getPoiCategory();

    static bool checkCategoryFaction(uint8_t category, uint32_t &faction, bool &factionVisibilityOnly);

    struct MapLocationCategories
    {
        uint8_t category;
        uint8_t subCategory;
        bool    result;
    };
    // without the MapLocation constructor: resolves both categories, evaluates `result` and emits the failure warning
    static MapLocationCategories resolveMapLocationCategories(const NetworkId &locationId, const Unicode::String &locationName, const std::string &categoryName,
                                                              const std::string &subCategoryName, int flags);

    // MapLocation is the sharedNetworkMessages class (ctor: id, name, location, category, subCategory, flags)
    template <typename MapLocationType, typename Location2dType>
    static MapLocationType makeMapLocation(const NetworkId &locationId, const Unicode::String &locationName, const Location2dType &location,
                                           const std::string &categoryName, const std::string &subCategoryName, int flags, bool &result)
    {
        const MapLocationCategories c = resolveMapLocationCategories(locationId, locationName, categoryName, subCategoryName, flags);
        result = c.result;
        return MapLocationType(locationId, locationName, location, c.category, c.subCategory, static_cast<uint8_t>(flags));
    }

    // test support: forget everything so the next query reloads the table
    static void resetForTest();

private:
    PlanetMapManager();
};

#endif
