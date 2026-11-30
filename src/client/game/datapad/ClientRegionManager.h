// ClientRegionManager.h -- named circular regions of a planet (datatables/clientregion/<planet>.iff) kept in a SphereTree; reports when the player
// enters / leaves a region and answers "which region is this point in".
//
#ifndef SWG_CLIENT_GAME_DATAPAD_CLIENTREGIONMANAGER_H
#define SWG_CLIENT_GAME_DATAPAD_CLIENTREGIONMANAGER_H

#include "Sphere.h"
#include "SphereTree.h"
#include "StringId.h"
#include "Vector.h"

#include <map>
#include <string>
#include <vector>

class ClientRegionManager
{
public:
    // RTTI ClientRegionManager::ClientRegionSphere: a Sphere {center, radius} (0x10 bytes) + the region string id (the original object is 0x1c bytes: STLport string)
    class ClientRegionSphere : public Sphere
    {
    public:
        ClientRegionSphere() : Sphere(), m_name() {}
        std::string m_name;
    };

    // RTTI ClientRegionManager::ClientRegionSphereExtentAccessor
    class ClientRegionSphereExtentAccessor : public BaseSphereTreeAccessor<ClientRegionSphere *, ClientRegionSphereExtentAccessor>
    {
    public:
        static Sphere getExtent(ClientRegionSphere *region);
    };

    typedef SphereTree<ClientRegionSphere *, ClientRegionSphereExtentAccessor> RegionSphereTree;

    static void install();
    static void remove();
    static bool isInstalled();
    static void update(float deltaTime);
    static void clearLastRegion();
    static void loadPlanet(const std::string &planetName);
    static void tempLoadPlanet(const std::string &planetName);
    static void drawRegions();
    static void checkCurrentRegion();
    static void clearSphereTree();
    static void clearTempSphereTree();

    static StringId getRegionAtPoint(const std::string &planet, const Vector &point);
    static const ClientRegionSphere *getSmallestRegionAtPoint(const RegionSphereTree &sphereTree, const Vector &point);
    static StringId getRegionOnCurrentPlanetAtPoint(const Vector &point);
    static StringId getLastCurrentRegion();

    // the SCENE_CHANGED listener body, callable directly while Game announces scene changes through a plain callback list
    static void sceneChanged();
    // "drawClientRegions" debug flag
    static void setDrawRegions(bool draw);

    // test access
    static const std::string &getCurrentPlanet();
    static float getTimer();
    static bool getWrongSceneWarningShown();
    static RegionSphereTree &getRegionSphereTreeForTesting();
    static RegionSphereTree &getTempRegionSphereTreeForTesting();
    static size_t getRegionCount();
    static size_t getTempRegionCount();
};

#endif
