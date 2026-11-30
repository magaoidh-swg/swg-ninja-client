// ClientRegionManager.cpp -- see ClientRegionManager.h.
#include "ClientRegionManager.h"

#include "ClientObjectExternals.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "DatapadExternals.h"
#include "IffSource.h"
#include "Object.h"
#include "Receiver.h"
#include "Message.h"
#include "UtilityDiag.h"

#include <map>
#include <string>
#include <vector>

namespace
{
    const char *const cs_sceneChangedMessage = "Game::SCENE_CHANGED";   // s_EGame__SCENE_CHANGED_01868a53 + 1
    const float s_yValue = 0.0f;                                         // the regions are centred at y = 0 and queried at y = 0
    const std::string s_baseDir("datatables/clientregion/");
    const std::string s_filenameExt(".iff");
    const float s_regionCheckTimeOut = 5.0f;

    typedef ClientRegionManager::ClientRegionSphere RegionSphere;
    typedef ClientRegionManager::RegionSphereTree RegionTree;

    // ~Listener disconnects from the message before the Receiver base goes
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver() { connectToMessage(cs_sceneChangedMessage); }
        virtual ~Listener() { disconnectFromMessage(cs_sceneChangedMessage); }

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            if (message.isType(cs_sceneChangedMessage))
                ClientRegionManager::sceneChanged();
        }
    };

    Listener *s_listener = 0;
    bool s_installed = false;
    bool s_wrongSceneWarningShown = false;
    float s_timer = 0.0f;
    std::string s_currentPlanet;
    RegionSphere s_lastCurrentRegion;
    bool s_drawRegions = false;

    RegionTree s_tree;
    std::vector<SpatialSubdivisionHandle *> s_handles;
    std::multimap<StringId, RegionSphere *> s_stringMap;
    RegionTree s_tempTree;
    std::vector<SpatialSubdivisionHandle *> s_tempHandles;
    std::multimap<StringId, RegionSphere *> s_tempStringMap;

    void clearTree(RegionTree &tree, std::vector<SpatialSubdivisionHandle *> &handles, std::multimap<StringId, RegionSphere *> &stringMap)
    {
        // every handle that still has a node leaves the tree (the node handle is returned to the free list), then
        // every sphere owned by the string map is deleted
        for (std::vector<SpatialSubdivisionHandle *>::iterator i = handles.begin(); i != handles.end(); ++i)
        {
            if (*i)
                tree.removeObject(*i);
        }
        handles.clear();

        for (std::multimap<StringId, RegionSphere *>::iterator i = stringMap.begin(); i != stringMap.end(); ++i)
            delete i->second;
        stringMap.clear();
    }

    // loads the region rows of `tableName` into the tree
    void loadRows(DataTable *table, RegionTree &tree, std::vector<SpatialSubdivisionHandle *> &handles,
                  std::multimap<StringId, RegionSphere *> &stringMap)
    {
        const int numRows = table->getNumRows();
        for (int row = 0; row < numRows; ++row)
        {
            const std::string &stringId = table->getStringValue(0, row);
            const float x = table->getFloatValue(1, row);
            const float z = table->getFloatValue(2, row);
            const float radius = table->getFloatValue(3, row);

            StringId name(stringId);
            RegionSphere *const sphere = new RegionSphere;
            sphere->setCenter(x, s_yValue, z);
            sphere->setRadius(radius);
            sphere->m_name = stringId;

            SpatialSubdivisionHandle *const handle = tree.addObject(sphere);
            if (handle)
                handles.push_back(handle);
            stringMap.insert(std::make_pair(name, sphere));
        }
    }

    // the body: the smallest region (strict <, first wins) containing the point at y = 0
    const RegionSphere *smallestRegion(const RegionTree &tree, const Vector &point)
    {
        Vector loc = point;
        loc.y = 0.0f;
        std::vector<RegionSphere *> result;
        tree.findInRange(loc, 1.0f, result);

        RegionSphere *region = 0;
        for (std::vector<RegionSphere *>::iterator i = result.begin(); i != result.end(); ++i)
        {
            if (!region)
                region = *i;
            else if ((*i)->getRadius() < region->getRadius())
                region = *i;
        }
        return region;
    }
}

// ---------------------------------------------------------------------------------------------------------------------

Sphere ClientRegionManager::ClientRegionSphereExtentAccessor::getExtent(ClientRegionSphere *region)
{
    return Sphere(region->getCenter(), region->getRadius());
}

void ClientRegionManager::install()
{
    s_currentPlanet.clear();
    s_timer = 0.0f;
    s_wrongSceneWarningShown = false;
    s_installed = true;
    clearSphereTree();
    s_lastCurrentRegion.m_name.clear();
    s_listener = new Listener;
    // DebugFlags::registerFlag(s_drawRegions, "ClientGame", "drawClientRegions"): the debug flag registry is not part of this library; setDrawRegions() stands in.
}

void ClientRegionManager::remove()
{
    delete s_listener;
    s_listener = 0;
    s_currentPlanet.clear();
    s_timer = 0.0f;
    s_wrongSceneWarningShown = false;
    clearSphereTree();
    s_lastCurrentRegion.m_name.clear();
    s_installed = false;
}

bool ClientRegionManager::isInstalled()
{
    return s_installed;
}

// the Listener body
void ClientRegionManager::sceneChanged()
{
    const std::string &sceneId = DatapadExternals::hooks().getSceneId();
    if (!sceneId.empty())
        loadPlanet(sceneId);
}

void ClientRegionManager::setDrawRegions(bool draw)
{
    s_drawRegions = draw;
}

void ClientRegionManager::update(float deltaTime)
{
    s_timer = s_timer + deltaTime;
    if (s_regionCheckTimeOut <= s_timer)
    {
        checkCurrentRegion();
        s_timer = 0.0f;
    }
}

void ClientRegionManager::clearLastRegion()
{
    s_lastCurrentRegion.m_name.clear();
}

void ClientRegionManager::loadPlanet(const std::string &planetName)
{
    clearSphereTree();
    s_currentPlanet = planetName;

    // there is no data for the test scenes
    if (planetName == "simple" || planetName == "tutorial")
        return;

    const std::string tableName = s_baseDir + planetName + s_filenameExt;
    if (!IffSource::exists(tableName))
        return;

    DataTable *const table = DataTableManager::getTable(tableName, true);
    if (table)
        loadRows(table, s_tree, s_handles, s_stringMap);
}

void ClientRegionManager::tempLoadPlanet(const std::string &planetName)
{
    clearTempSphereTree();

    const std::string tableName = s_baseDir + planetName + s_filenameExt;
    DataTable *const table = DataTableManager::getTable(tableName, true);
    if (table)
        loadRows(table, s_tempTree, s_tempHandles, s_tempStringMap);
}

void ClientRegionManager::drawRegions()
{
    if (!s_drawRegions)
        return;

    std::vector<RegionSphere *> result;
    s_tree.dumpSphereTreeObjects(result);
    for (std::vector<RegionSphere *>::iterator i = result.begin(); i != result.end(); ++i)
    {
        const RegionSphere *const region = *i;
        if (region)
            DatapadExternals::hooks().drawRegionCylinder(region->getCenter(), region->getRadius());
    }
}

void ClientRegionManager::checkCurrentRegion()
{
    Object *const player = ClientObjectExternals::hooks().getPlayer ? ClientObjectExternals::hooks().getPlayer() : 0;
    if (!player)
        return;   // this can legitimately happen (quit from a scene, ...)

    // if we somehow get out of sync, do not report regions of the wrong scene
    if (DatapadExternals::hooks().getSceneId() != s_currentPlanet)
    {
        if (!s_wrongSceneWarningShown)
            s_wrongSceneWarningShown = true;
        return;
    }

    Vector loc = player->getPosition_w();
    loc.y = 0.0f;   // the region spheres are centred at y = 0
    std::vector<RegionSphere *> result;
    const Sphere range(loc, 1.0f);
    s_tree.findInRange(range.getCenter(), range.getRadius(), result);

    RegionSphere *newCurrentRegion = 0;
    for (std::vector<RegionSphere *>::iterator i = result.begin(); i != result.end(); ++i)
    {
        if (!newCurrentRegion)
            newCurrentRegion = *i;
        else if ((*i)->getRadius() < newCurrentRegion->getRadius())
            newCurrentRegion = *i;
    }

    // see if we left a region
    if (!newCurrentRegion || newCurrentRegion->m_name != s_lastCurrentRegion.m_name)
    {
        if (!s_lastCurrentRegion.m_name.empty())
        {
            Unicode::String text;
            // the original does not read the result of appendTranslation: the text is shown whatever it answered
            DatapadExternals::hooks().translateProse(StringId("ui", "region_left"), StringId(s_lastCurrentRegion.m_name), text);
            DatapadExternals::hooks().sendFakeSystemMessage(text);
            s_lastCurrentRegion.m_name.clear();
        }
    }

    // not in any region: forget the last one so that it can be entered again
    if (!newCurrentRegion)
        s_lastCurrentRegion.m_name.clear();

    // see if we entered a new region
    if (newCurrentRegion && s_lastCurrentRegion.m_name != newCurrentRegion->m_name)
    {
        s_lastCurrentRegion = *newCurrentRegion;

        if (DatapadExternals::hooks().getShowClientRegionChanges())
        {
            Unicode::String text;
            DatapadExternals::hooks().translateProse(StringId("ui", "region_entered"), StringId(s_lastCurrentRegion.m_name), text);
            DatapadExternals::hooks().sendFakeSystemMessage(text);
        }
    }
}

void ClientRegionManager::clearSphereTree()
{
    clearTree(s_tree, s_handles, s_stringMap);
}

void ClientRegionManager::clearTempSphereTree()
{
    clearTree(s_tempTree, s_tempHandles, s_tempStringMap);
}

StringId ClientRegionManager::getRegionAtPoint(const std::string &planet, const Vector &point)
{
    if (planet == s_currentPlanet)
        return getRegionOnCurrentPlanetAtPoint(point);

    StringId sid;
    tempLoadPlanet(planet);
    const ClientRegionSphere *const region = getSmallestRegionAtPoint(s_tempTree, point);
    if (region)
        sid = StringId(region->m_name);
    clearTempSphereTree();
    return sid;
}

const ClientRegionManager::ClientRegionSphere *ClientRegionManager::getSmallestRegionAtPoint(const RegionSphereTree &sphereTree, const Vector &point)
{
    return smallestRegion(sphereTree, point);
}

StringId ClientRegionManager::getRegionOnCurrentPlanetAtPoint(const Vector &point)
{
    const RegionSphere *const region = smallestRegion(s_tree, point);
    if (region)
        return StringId(region->m_name);
    return StringId();
}

StringId ClientRegionManager::getLastCurrentRegion()
{
    return StringId(s_lastCurrentRegion.m_name);
}

const std::string &ClientRegionManager::getCurrentPlanet() { return s_currentPlanet; }
float ClientRegionManager::getTimer() { return s_timer; }
bool ClientRegionManager::getWrongSceneWarningShown() { return s_wrongSceneWarningShown; }
ClientRegionManager::RegionSphereTree &ClientRegionManager::getRegionSphereTreeForTesting() { return s_tree; }
ClientRegionManager::RegionSphereTree &ClientRegionManager::getTempRegionSphereTreeForTesting() { return s_tempTree; }
size_t ClientRegionManager::getRegionCount() { return s_stringMap.size(); }
size_t ClientRegionManager::getTempRegionCount() { return s_tempStringMap.size(); }
