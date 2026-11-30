// HyperspaceManager.cpp -- see HyperspaceManager.h.
#include "HyperspaceManager.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "X87Precision.h"

#include <map>

namespace
{
    typedef HyperspaceManager::HyperspaceLocation HyperspaceLocation;

    std::map<std::string, Vector> s_sceneToRelativeSystemLocations;
    std::map<std::string, HyperspaceLocation> s_hyperspaceLocationNameToLocations;
    std::map<std::string, std::vector<HyperspaceLocation> > s_sceneToHyperspaceLocations;

    const char *const cms_systemLocationsTableName = "datatables/space/hyperspace/system_locations.iff";
    const char *const cms_hyperspaceLocationsTableName = "datatables/space/hyperspace/hyperspace_locations.iff";

    const Vector &unitZ() { return Vector::unitZ; }

    // a - b computed on the x87 and stored as a float
    float subFloat(float a, float b)
    {
        const X87::Rounder r;
        return static_cast<float>(r(static_cast<double>(a) - b));
    }

    // the normalised difference end - start, or +z when the two points coincide
    Vector directionOf(const Vector &end, const Vector &start)
    {
        Vector direction(subFloat(end.x, start.x), subFloat(end.y, start.y), subFloat(end.z, start.z));
        if (direction.normalize())
            return direction;
        return unitZ();
    }
}

void HyperspaceManager::install()
{
    s_hyperspaceLocationNameToLocations.clear();
    s_sceneToRelativeSystemLocations.clear();
    s_sceneToHyperspaceLocations.clear();

    if (!IffSource::exists(cms_systemLocationsTableName))
        return;

    {
        DataTable *const systemLocationsTable = DataTableManager::getTable(cms_systemLocationsTableName, true);
        if (systemLocationsTable)
        {
            const int numRows = systemLocationsTable->getNumRows();
            for (int i = 0; i < numRows; ++i)
            {
                const std::string scene = systemLocationsTable->getStringValue(std::string("SCENE"), i);
                const float x = static_cast<float>(systemLocationsTable->getIntValue(std::string("X"), i));
                const float y = static_cast<float>(systemLocationsTable->getIntValue(std::string("Y"), i));
                const float z = static_cast<float>(systemLocationsTable->getIntValue(std::string("Z"), i));
                s_sceneToRelativeSystemLocations[scene] = Vector(x, y, z);
            }
        }
    }

    if (!IffSource::exists(cms_hyperspaceLocationsTableName))
        return;

    {
        DataTable *const hyperspaceLocationsTable = DataTableManager::getTable(cms_hyperspaceLocationsTableName, true);
        if (hyperspaceLocationsTable)
        {
            const int numRows = hyperspaceLocationsTable->getNumRows();
            for (int i = 0; i < numRows; ++i)
            {
                HyperspaceLocation loc;
                loc.name = hyperspaceLocationsTable->getStringValue(std::string("HYPERSPACE_POINT_NAME"), i);
                loc.sceneName = hyperspaceLocationsTable->getStringValue(std::string("SCENE"), i);
                loc.location.x = static_cast<float>(hyperspaceLocationsTable->getIntValue(std::string("X"), i));
                loc.location.y = static_cast<float>(hyperspaceLocationsTable->getIntValue(std::string("Y"), i));
                loc.location.z = static_cast<float>(hyperspaceLocationsTable->getIntValue(std::string("Z"), i));
                loc.requiredCommand = hyperspaceLocationsTable->getStringValue(std::string("REQUIRED_COMMAND"), i);
                s_hyperspaceLocationNameToLocations[loc.name] = loc;
                s_sceneToHyperspaceLocations[loc.sceneName].push_back(loc);
            }
        }
        ExitChain::add(HyperspaceManager::remove, "HyperspaceManager::remove");
    }
}

void HyperspaceManager::remove()
{
    s_sceneToRelativeSystemLocations.clear();
    s_hyperspaceLocationNameToLocations.clear();
    s_sceneToHyperspaceLocations.clear();
}

Vector HyperspaceManager::getDirectionToHyperspacePoint_w(const std::string &fromSceneName, const Vector &fromLocation_w, const std::string &hyperspacePoint)
{
    if (!isValidHyperspacePoint(hyperspacePoint))
        return unitZ();

    HyperspaceLocation toLocation;
    getHyperspacePoint(hyperspacePoint, toLocation);

    if (fromSceneName == toLocation.sceneName)
    {
        // warping to a point in this scene: aim at the point
        return directionOf(toLocation.location, fromLocation_w);
    }

    // else point at the other system
    std::map<std::string, Vector>::const_iterator from = s_sceneToRelativeSystemLocations.find(fromSceneName);
    if (from == s_sceneToRelativeSystemLocations.end())
        return unitZ();
    std::map<std::string, Vector>::const_iterator to = s_sceneToRelativeSystemLocations.find(toLocation.sceneName);
    if (to == s_sceneToRelativeSystemLocations.end())
        return unitZ();
    return directionOf(to->second, from->second);
}

Vector HyperspaceManager::getDirectionToHyperspacePoint_w(const std::string &fromSceneName, const Vector &fromLocation_w, const std::string &toSceneName, const Vector &toLocation_w)
{
    if (fromSceneName == toSceneName)
        return directionOf(toLocation_w, fromLocation_w);

    std::map<std::string, Vector>::const_iterator from = s_sceneToRelativeSystemLocations.find(fromSceneName);
    if (from == s_sceneToRelativeSystemLocations.end())
        return unitZ();
    std::map<std::string, Vector>::const_iterator to = s_sceneToRelativeSystemLocations.find(toSceneName);
    if (to == s_sceneToRelativeSystemLocations.end())
        return unitZ();
    return directionOf(to->second, from->second);
}

bool HyperspaceManager::isValidHyperspacePoint(const std::string &hyperspacePointName)
{
    return s_hyperspaceLocationNameToLocations.find(hyperspacePointName) != s_hyperspaceLocationNameToLocations.end();
}

bool HyperspaceManager::getHyperspacePoint(const std::string &hyperspacePointName, HyperspaceLocation &location)
{
    std::map<std::string, HyperspaceLocation>::const_iterator i = s_hyperspaceLocationNameToLocations.find(hyperspacePointName);
    if (i != s_hyperspaceLocationNameToLocations.end())
    {
        location = i->second;
        return true;
    }
    // the name, the scene and the position are cleared; the required command is left alone
    location.name.clear();
    location.sceneName.clear();
    location.location = Vector(0.0f, 0.0f, 0.0f);
    return false;
}

bool HyperspaceManager::getHyperspacePoints(const std::string &sceneName, std::vector<HyperspaceLocation> &locations)
{
    locations.clear();
    std::map<std::string, std::vector<HyperspaceLocation> >::const_iterator i = s_sceneToHyperspaceLocations.find(sceneName);
    if (i != s_sceneToHyperspaceLocations.end())
    {
        locations = i->second;
        return true;
    }
    return false;
}
