// ZoneMapSpaceStationTable.h -- the space stations of the current scene shown on the zone map: datatables/space/spacestation/<scene>.iff (columns Name, LocationX, LocationY, LocationZ).
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_ZONEMAPSPACESTATIONTABLE_H
#define SWG_CLIENT_GAME_SPACEVISUALS_ZONEMAPSPACESTATIONTABLE_H

#include "Unicode.h"
#include "Vector.h"

#include <string>
#include <vector>

class ZoneMapSpaceStationTable
{
public:
    struct Data
    {
        Data() : m_location(0.0f, 0.0f, 0.0f), m_localizedName() {}
        Vector m_location;                  // +0
        Unicode::String m_localizedName;    // +0xc
    };
    typedef std::vector<Data> DataVector;

    static void loadForScene(const std::string &sceneName);
    static const DataVector &getData();

    // test support: forget the cached scene so the next loadForScene reads the table again
    static void clear();
};

#endif
