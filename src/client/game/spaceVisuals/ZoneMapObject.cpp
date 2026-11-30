// ZoneMapObject.cpp -- see ZoneMapObject.h.  The floating point expressions keep the operation order of the original; every operation rounds to a float (the retail x87
// precision control is 24 bits), which plain float arithmetic does.
#include "ZoneMapObject.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "AsteroidGenerationManager.h"
#include "ClientObject.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Game.h"
#include "HyperspaceManager.h"
#include "InstallTimer.h"
#include "Intersect3d.h"
#include "Nebula.h"
#include "NebulaManager.h"
#include "NetworkIdManager.h"
#include "PulseDynamics.h"
#include "RangedIntCustomizationVariable.h"
#include "RenderWorld.h"
#include "ShipObject.h"
#include "Shapes3d.h"
#include "SpaceVisualsExternals.h"
#include "StringId.h"
#include "ZoneMapSpaceStationTable.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ZoneMapObjectNamespace
{
    const float cs_scaledZoneSize = 40.0f;
    const char *const cs_zoneAppearanceFileName = "appearance/pt_ui_zonemap_grid_01.prt";
    const char *const cs_hyperspacePointAppearanceFileName = "appearance/ui_hyperspace.apt";
    const char *const cs_spaceStationAppearanceFileName = "appearance/ui_spacestation.apt";
    const char *const cs_nebulaAppearanceFileName = "appearance/pt_nebula_display01.prt";
    const char *const cs_missionCriticalAppearanceFileName = "appearance/ui_mission_critical.apt";
    const char *const cs_focusAppearanceFileName = "appearance/ui_camera.apt";
    const char *const cs_shipAppearanceFileName = "appearance/ui_ship.apt";
    const char *const cs_selectionAppearanceFileName = "appearance/ui_select.apt";
    const int cs_numberOfAsteroidAppearanceFileNames = 3;
    const char *const cs_asteroidAppearanceFileNames[cs_numberOfAsteroidAppearanceFileNames] =
    {
        "appearance/ui_asteroid_big.apt",
        "appearance/ui_asteroid_med.apt",
        "appearance/ui_asteroid_sm.apt"
    };
    const char *const cs_waypointAppearanceFileNames[ZoneMapObject::WG_numberOfWaypointGroups] =
    {
        "appearance/ui_waypoint_active.apt",
        "appearance/ui_waypoint.apt",
        "appearance/ui_active_poi_waypoint.apt",
        "appearance/ui_poi_waypoint.apt"
    };
    const char *const cs_zoneMembrane1 = "/shared_owner/index_color_1";
    const char *const cs_zoneMembrane2 = "/shared_owner/index_color_2";

    // the preloaded appearances: created by install, deleted by remove, otherwise unused
    Appearance *s_zoneAppearance = nullptr;
    Appearance *s_hyperspacePointAppearance = nullptr;
    Appearance *s_spaceStationAppearance = nullptr;
    Appearance *s_nebulaAppearance = nullptr;
    Appearance *s_missionCriticalAppearance = nullptr;
    Appearance *s_focusAppearance = nullptr;
    Appearance *s_asteroidAppearances0 = nullptr;
    Appearance *s_asteroidAppearances1 = nullptr;
    Appearance *s_asteroidAppearances2 = nullptr;
    Appearance *s_waypointAppearances0 = nullptr;
    Appearance *s_waypointAppearances1 = nullptr;
    Appearance *s_waypointAppearances2 = nullptr;
    Appearance *s_waypointAppearances3 = nullptr;
    Appearance *s_shipAppearance = nullptr;
    Appearance *s_selectionAppearance = nullptr;

    const float cs_minimumPulse = 0.9f;     // 0x3f666666
    const float cs_maximumPulse = 1.0f;
    const float cs_pulseSpeed = 0.05f;      // 0x3d4ccccd

    int s_nextSimpleIdentifierKey = 0;
    int s_nextAsteroidAppearanceIndex = 0;

    typedef std::pair<int, int> MembraneCustomization;
    // the static initialiser writes 0x84 / 0x7a into all eleven (the order is the one of the setters)
    MembraneCustomization s_defaultMembrane(132, 122);
    MembraneCustomization s_shipMembrane(132, 122);
    MembraneCustomization s_selectMembrane(132, 122);
    MembraneCustomization s_activeWaypointMembrane(132, 122);
    MembraneCustomization s_inactiveWaypointMembrane(132, 122);
    MembraneCustomization s_activePoiWaypointMembrane(132, 122);
    MembraneCustomization s_inactivePoiWaypointMembrane(132, 122);
    MembraneCustomization s_missionCriticalMembrane(132, 122);
    MembraneCustomization s_spaceStationMembrane(132, 122);
    MembraneCustomization s_hyperspaceMembrane(132, 122);
    MembraneCustomization s_asteroidMembrane(132, 122);

    MembraneCustomization *const s_membranes[11] =
    {
        &s_defaultMembrane, &s_shipMembrane, &s_selectMembrane, &s_activeWaypointMembrane, &s_inactiveWaypointMembrane, &s_activePoiWaypointMembrane, &s_inactivePoiWaypointMembrane,
        &s_missionCriticalMembrane, &s_spaceStationMembrane, &s_hyperspaceMembrane, &s_asteroidMembrane
    };

    void installAppearances()
    {
        s_zoneAppearance = AppearanceTemplateList::createAppearance(cs_zoneAppearanceFileName);
        s_hyperspacePointAppearance = AppearanceTemplateList::createAppearance(cs_hyperspacePointAppearanceFileName);
        s_spaceStationAppearance = AppearanceTemplateList::createAppearance(cs_spaceStationAppearanceFileName);
        s_nebulaAppearance = AppearanceTemplateList::createAppearance(cs_nebulaAppearanceFileName);
        s_missionCriticalAppearance = AppearanceTemplateList::createAppearance(cs_missionCriticalAppearanceFileName);
        s_focusAppearance = AppearanceTemplateList::createAppearance(cs_focusAppearanceFileName);
        s_asteroidAppearances0 = AppearanceTemplateList::createAppearance(cs_asteroidAppearanceFileNames[0]);
        s_asteroidAppearances1 = AppearanceTemplateList::createAppearance(cs_asteroidAppearanceFileNames[1]);
        s_asteroidAppearances2 = AppearanceTemplateList::createAppearance(cs_asteroidAppearanceFileNames[2]);
        s_waypointAppearances0 = AppearanceTemplateList::createAppearance(cs_waypointAppearanceFileNames[0]);
        s_waypointAppearances1 = AppearanceTemplateList::createAppearance(cs_waypointAppearanceFileNames[1]);
        s_waypointAppearances2 = AppearanceTemplateList::createAppearance(cs_waypointAppearanceFileNames[2]);
        s_waypointAppearances3 = AppearanceTemplateList::createAppearance(cs_waypointAppearanceFileNames[3]);
        s_shipAppearance = AppearanceTemplateList::createAppearance(cs_shipAppearanceFileName);
        s_selectionAppearance = AppearanceTemplateList::createAppearance(cs_selectionAppearanceFileName);
    }

    int createSimpleIdentifierKeyOnObjectData()
    {
        return ++s_nextSimpleIdentifierKey;
    }

    Object *createObjectFromAppearanceTemplate(const char *templateName, const MembraneCustomization &membrane, const Vector &scale)
    {
        Appearance *const appearance = AppearanceTemplateList::createAppearance(templateName);
        if (!appearance)
            return nullptr;

        Object *const object = new Object;
        RenderWorld::addObjectNotifications(*object);
        object->setAppearance(appearance);

        CustomizationDataProperty *property = static_cast<CustomizationDataProperty *>(object->getProperty(CustomizationDataProperty::getClassPropertyId()));
        if (!property)
        {
            property = new CustomizationDataProperty(*object);
            object->addProperty(*property);
        }
        CustomizationData *const customizationData = property->getCustomizationData();

        appearance->addCustomizationVariables(*customizationData);
        RangedIntCustomizationVariable *const variable1 = dynamic_cast<RangedIntCustomizationVariable *>(customizationData->findVariable(cs_zoneMembrane1));
        RangedIntCustomizationVariable *const variable2 = dynamic_cast<RangedIntCustomizationVariable *>(customizationData->findVariable(cs_zoneMembrane2));
        if (variable1)
            variable1->setValue(membrane.first);
        if (variable2)
            variable2->setValue(membrane.second);
        appearance->setCustomizationData(customizationData);
        customizationData->release();

        object->setRecursiveScale(scale);
        return object;
    }

    Object *createObjectFromAppearanceTemplate(const char *templateName, const Vector &scale)
    {
        Appearance *const appearance = AppearanceTemplateList::createAppearance(templateName);
        if (!appearance)
            return nullptr;
        Object *const object = new Object;
        RenderWorld::addObjectNotifications(*object);
        object->setAppearance(appearance);
        object->setRecursiveScale(scale);
        return object;
    }

    typedef std::map<NetworkId, SpaceVisualsExternals::WaypointInfo> WaypointInfoById;

    void modifyWayPointsInGroup(ZoneMapObject *zone, const ZoneMapObject::WaypointGroup &group, const WaypointInfoById &currentWaypointsInGroup)
    {
        ZoneMapObject::NetworkIds waypointIds;
        for (WaypointInfoById::const_iterator i = currentWaypointsInGroup.begin(); i != currentWaypointsInGroup.end(); ++i)
            waypointIds.insert(i->first);

        ZoneMapObject::NetworkIds waypointsToAdd;
        ZoneMapObject::NetworkIds waypointsToRemove;
        ZoneMapObject::NetworkIds waypointsToUpdate;
        zone->compareWaypointIds(group, waypointIds, waypointsToAdd, waypointsToRemove, waypointsToUpdate);

        for (ZoneMapObject::NetworkIds::const_iterator i = waypointsToAdd.begin(); i != waypointsToAdd.end(); ++i)
        {
            WaypointInfoById::const_iterator found = currentWaypointsInGroup.find(*i);
            if (found == currentWaypointsInGroup.end())
                continue;
            Transform transform_w;
            transform_w.setPosition_p(found->second.location);
            zone->addWaypoint(group, *i, found->second.localizedName, transform_w);
        }
        for (ZoneMapObject::NetworkIds::const_iterator i = waypointsToRemove.begin(); i != waypointsToRemove.end(); ++i)
            zone->removeWaypoint(group, *i);
        for (ZoneMapObject::NetworkIds::const_iterator i = waypointsToUpdate.begin(); i != waypointsToUpdate.end(); ++i)
        {
            WaypointInfoById::const_iterator found = currentWaypointsInGroup.find(*i);
            if (found == currentWaypointsInGroup.end())
                continue;
            Transform transform_w;
            transform_w.setPosition_p(found->second.location);
            zone->updateWaypoint(group, *i, found->second.localizedName, transform_w);
        }
    }

    void updateTextAndLocations(const ZoneMapObject::DynamicZoneObjects &zoneObjects, ZoneMapObject::TextAndLocationVector &textAndLocations)
    {
        for (ZoneMapObject::DynamicZoneObjects::const_iterator i = zoneObjects.begin(); i != zoneObjects.end(); ++i)
            textAndLocations.push_back(ZoneMapObject::makeTextAndLocation(i->second));
    }

    void updateTextAndLocations(const ZoneMapObject::StaticZoneObjects &zoneObjects, ZoneMapObject::TextAndLocationVector &textAndLocations)
    {
        for (ZoneMapObject::StaticZoneObjects::const_iterator i = zoneObjects.begin(); i != zoneObjects.end(); ++i)
            textAndLocations.push_back(ZoneMapObject::makeTextAndLocation(*i));
    }

    bool isObjectInGroup(const Object *object, const ZoneMapObject::DynamicZoneObjects &zoneObjects)
    {
        for (ZoneMapObject::DynamicZoneObjects::const_iterator i = zoneObjects.begin(); i != zoneObjects.end(); ++i)
            if (i->second.getObject() == object)
                return true;
        return false;
    }

    bool isObjectInGroup(const Object *object, const ZoneMapObject::StaticZoneObjects &zoneObjects)
    {
        for (ZoneMapObject::StaticZoneObjects::const_iterator i = zoneObjects.begin(); i != zoneObjects.end(); ++i)
            if (i->getObject() == object)
                return true;
        return false;
    }
}

using namespace ZoneMapObjectNamespace;

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the ray (in the parent space of the object) is moved into the object's space with the object-to-parent matrix of the object (+0x50) and tested against the sphere of the
// appearance (slot 2).  The summation orders are the ones of the machine code: the direction rows are (y, z, x) / (x, y, z) / (x, y, z), the translated point (z, y, x).
bool ZoneMapObject::testObjectForIntersection(const Object *object, const Ray3d &ray_p, float &length)
{
    if (!object)
        return false;
    const Appearance *const appearance = object->getAppearance();
    if (!appearance)
        return false;

    const Transform &t = object->getTransform_o2p();
    const float(&m)[3][4] = t.matrix;
    const Vector &point = ray_p.getPoint();
    const Vector &direction = ray_p.getNormal();

    const float directionX = (m[1][0] * direction.y + m[2][0] * direction.z) + direction.x * m[0][0];
    const float directionY = (m[0][1] * direction.x + m[1][1] * direction.y) + m[2][1] * direction.z;
    const float directionZ = (m[0][2] * direction.x + m[1][2] * direction.y) + m[2][2] * direction.z;

    const float dx = point.x - m[0][3];
    const float dy = point.y - m[1][3];
    const float dz = point.z - m[2][3];
    const float pointX = (dz * m[2][0] + dy * m[1][0]) + dx * m[0][0];
    const float pointY = (dz * m[2][1] + dy * m[1][1]) + dx * m[0][1];
    const float pointZ = (dz * m[2][2] + dy * m[1][2]) + dx * m[0][2];

    const Ray3d ray_o(Vector(pointX, pointY, pointZ), Vector(directionX, directionY, directionZ));
    const Sphere *const sphere = appearance->getSphere();
    Intersect3d::ResultData data(false);
    if (Intersect3d::intersectRaySphereWithData(ray_o, *sphere, &data))
    {
        length = data.m_length;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// ObjectData
ZoneMapObject::ObjectData::ObjectData() :
    m_type(DT_asteroid),
    m_object(),
    m_localizedName(),
    m_transform_w(),
    m_simpleIdentifierKey(0)
{
}

ZoneMapObject::ObjectData::ObjectData(DataType type, Object *object, const Transform &transform_w) :
    m_type(type),
    m_object(object),
    m_localizedName(),
    m_transform_w(transform_w),
    m_simpleIdentifierKey(createSimpleIdentifierKeyOnObjectData())
{
}

ZoneMapObject::ObjectData::ObjectData(DataType type, Object *object, const Unicode::String &localizedName, const Transform &transform_w) :
    m_type(type),
    m_object(object),
    m_localizedName(localizedName),
    m_transform_w(transform_w),
    m_simpleIdentifierKey(createSimpleIdentifierKeyOnObjectData())
{
}

ZoneMapObject::ObjectData::~ObjectData()
{
    m_object = static_cast<Object *>(nullptr);
}

void ZoneMapObject::ObjectData::setLocalizedName(const Unicode::String &localizedName)
{
    m_localizedName = localizedName;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
ZoneMapObject::ZoneMapObject(const std::string &sceneId, const ShipObject *owningShip) :
    Object(),
    m_sceneId(sceneId),
    m_actualZoneSize(0.0f),
    m_owningShip(owningShip),
    m_player(),
    m_focus(),
    m_target(),
    m_targetSelection(),
    m_asteroids(),
    m_nebulas(),
    m_hyperspacePoints(),
    m_spaceStations(),
    m_activeWaypoints(),
    m_inactiveWaypoints(),
    m_activePoiWaypoints(),
    m_inactivePoiWaypoints(),
    m_missionCriticals(),
    m_dirty(false),
    m_renderAsteroids(false),
    m_renderNebulas(false),
    m_renderHyperspacePoints(false),
    m_renderSpaceStations(false),
    m_renderWaypoints(false),
    m_renderMissionCriticals(false),
    m_renderPlayerShip(false),
    m_renderFocus(false),
    m_focusCameraOnTarget(false),
    m_scale(Vector::xyz111),
    m_objectsToDeleteIfDirty(),
    m_textAndLocations()
{
    float widthInMeters = 0.0f;
    if (SpaceVisualsExternals::hooks().getTerrainMapWidthInMeters(widthInMeters))
        m_actualZoneSize = widthInMeters;

    setAppearance(AppearanceTemplateList::createAppearance(cs_zoneAppearanceFileName));

    if (m_owningShip.getPointer())
        m_player = createObjectFromAppearanceTemplate(cs_shipAppearanceFileName, s_shipMembrane, Vector::xyz111);
    m_focus = createObjectFromAppearanceTemplate(cs_focusAppearanceFileName, s_defaultMembrane, Vector::xyz111);
    m_targetSelection = createObjectFromAppearanceTemplate(cs_selectionAppearanceFileName, s_selectMembrane, Vector::xyz111);
}

ZoneMapObject::~ZoneMapObject()
{
    clearObjectsFromRoot(true);

    if (m_player.getPointer())
        delete m_player.getPointer();
    if (m_focus.getPointer())
        delete m_focus.getPointer();
    if (m_target.getPointer())
        delete m_target.getPointer();
    if (m_targetSelection.getPointer())
        delete m_targetSelection.getPointer();

    deleteObjects(m_asteroids);
    deleteObjects(m_nebulas);
    deleteObjects(m_hyperspacePoints);
    deleteObjects(m_spaceStations);
    deleteObjects(m_activeWaypoints);
    deleteObjects(m_inactiveWaypoints);
    deleteObjects(m_activePoiWaypoints);
    deleteObjects(m_inactivePoiWaypoints);
    // (the mission critical markers are not deleted here in the original either; the ones attached to the root were deleted by clearObjectsFromRoot)
}

void ZoneMapObject::install()
{
    InstallTimer const installTimer("ZoneMapObject::install");
    installAppearances();
    ExitChain::add(&ZoneMapObject::remove, "ZoneMapObjectNamespace::remove");
}

// the preloaded appearances are deleted, the pointers are left as they were
void ZoneMapObject::remove()
{
    delete s_zoneAppearance;
    delete s_hyperspacePointAppearance;
    delete s_spaceStationAppearance;
    delete s_nebulaAppearance;
    delete s_missionCriticalAppearance;
    delete s_focusAppearance;
    delete s_asteroidAppearances0;
    delete s_asteroidAppearances1;
    delete s_asteroidAppearances2;
    delete s_waypointAppearances0;
    delete s_waypointAppearances1;
    delete s_waypointAppearances2;
    delete s_waypointAppearances3;
    delete s_shipAppearance;
    delete s_selectionAppearance;
    s_zoneAppearance = s_hyperspacePointAppearance = s_spaceStationAppearance = s_nebulaAppearance = s_missionCriticalAppearance = s_focusAppearance = nullptr;
    s_asteroidAppearances0 = s_asteroidAppearances1 = s_asteroidAppearances2 = nullptr;
    s_waypointAppearances0 = s_waypointAppearances1 = s_waypointAppearances2 = s_waypointAppearances3 = nullptr;
    s_shipAppearance = s_selectionAppearance = nullptr;
}

// the eleven setters write the pair into their static
void ZoneMapObject::setDefaultMembraneCustomizationFields(int index1, int index2) { s_defaultMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setShipMembraneCustomizationFields(int index1, int index2) { s_shipMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setSelectMembraneCustomizationFields(int index1, int index2) { s_selectMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setActiveWaypointMembraneCustomizationFields(int index1, int index2) { s_activeWaypointMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setInactiveWaypointMembraneCustomizationFields(int index1, int index2) { s_inactiveWaypointMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setActivePoiWaypointMembraneCustomizationFields(int index1, int index2) { s_activePoiWaypointMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setInactivePoiWaypointMembraneCustomizationFields(int index1, int index2) { s_inactivePoiWaypointMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setMissionCriticalMembraneCustomizationFields(int index1, int index2) { s_missionCriticalMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setSpaceStationMembraneCustomizationFields(int index1, int index2) { s_spaceStationMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setHyperspaceMembraneCustomizationFields(int index1, int index2) { s_hyperspaceMembrane = std::make_pair(index1, index2); }
void ZoneMapObject::setAsteroidMembraneCustomizationFields(int index1, int index2) { s_asteroidMembrane = std::make_pair(index1, index2); }

int ZoneMapObject::getMembraneIndex(int which, int component)
{
    return component == 0 ? s_membranes[which]->first : s_membranes[which]->second;
}

// the text of the marker and its position raised by the radius of the marker's appearance
ZoneMapObject::TextAndLocation ZoneMapObject::makeTextAndLocation(const ObjectData &objectData)
{
    const Object *const object = objectData.getObject();
    if (!object)
        return TextAndLocation();
    const Transform &o2w = object->getTransform_o2w();
    const float radius = object->getAppearanceSphereRadius();
    return std::make_pair(objectData.getLocalizedName(), Vector(o2w.matrix[0][3], o2w.matrix[1][3] + radius, o2w.matrix[2][3]));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void ZoneMapObject::createAsteroids(ZoneMapObject *zone)
{
    const std::string &sceneId = zone->getSceneId();
    if (!AsteroidGenerationManager::hasDataForScene(sceneId))
        AsteroidGenerationManager::loadStaticFieldDataForScene(sceneId, false);

    const std::vector<AsteroidGenerationManager::AsteroidFieldData> &asteroids = AsteroidGenerationManager::getDataForScene(sceneId);
    for (std::vector<AsteroidGenerationManager::AsteroidFieldData>::const_iterator i = asteroids.begin(); i != asteroids.end(); ++i)
    {
        Transform transform_w;
        transform_w.setPosition_p(i->centerPosition);
        zone->addAsteroid(transform_w, i->radius);
    }
}

void ZoneMapObject::createNebulas(ZoneMapObject *zone)
{
    const std::string &sceneId = zone->getSceneId();
    if (!NebulaManager::hasSceneData(sceneId))
        NebulaManager::loadSceneData(sceneId);

    const NebulaManager::NebulaVector &nebulas = NebulaManager::getNebulaVector(sceneId);
    for (NebulaManager::NebulaVector::const_iterator i = nebulas.begin(); i != nebulas.end(); ++i)
    {
        const Nebula *const nebula = *i;
        if (nebula)
        {
            Transform transform_w;
            transform_w.setPosition_p(nebula->getSphere().getCenter());
            zone->addNebula(transform_w, nebula->getSphere().getRadius());
        }
    }
}

void ZoneMapObject::createHyperspacePoints(ZoneMapObject *zone)
{
    std::vector<HyperspaceManager::HyperspaceLocation> locations;
    if (HyperspaceManager::getHyperspacePoints(zone->getSceneId(), locations))
    {
        for (std::vector<HyperspaceManager::HyperspaceLocation>::const_iterator i = locations.begin(); i != locations.end(); ++i)
        {
            if (i->requiredCommand.empty() || SpaceVisualsExternals::hooks().playerHasCommand(i->requiredCommand))
            {
                Transform transform_w;
                transform_w.setPosition_p(i->location);
                const Unicode::String localizedName = StringId(std::string("hyperspace_points_n"), i->name).localize();
                zone->addHyperspacePoint(localizedName, transform_w);
            }
        }
    }
}

void ZoneMapObject::createSpaceStations(ZoneMapObject *zone)
{
    ZoneMapSpaceStationTable::loadForScene(zone->getSceneId());
    const ZoneMapSpaceStationTable::DataVector &spaceStations = ZoneMapSpaceStationTable::getData();
    for (ZoneMapSpaceStationTable::DataVector::const_iterator i = spaceStations.begin(); i != spaceStations.end(); ++i)
    {
        Transform transform_w;
        transform_w.setPosition_p(i->m_location);
        zone->addSpaceStation(i->m_localizedName, transform_w);
    }
}

void ZoneMapObject::modifyWaypoints(ZoneMapObject *zone)
{
    WaypointInfoById currentActiveWaypoints;
    WaypointInfoById currentInactiveWaypoints;
    WaypointInfoById currentActivePoiWaypoints;
    WaypointInfoById currentInactivePoiWaypoints;

    SpaceVisualsExternals::WaypointInfoList activeList;
    SpaceVisualsExternals::WaypointInfoList regularList;
    SpaceVisualsExternals::WaypointInfoList poiList;
    SpaceVisualsExternals::hooks().getWaypointLists(activeList, regularList, poiList);

    // the active and the regular waypoints of this planet, split by their active flag
    const SpaceVisualsExternals::WaypointInfoList *const lists[2] = { &activeList, &regularList };
    for (int l = 0; l < 2; ++l)
    {
        for (SpaceVisualsExternals::WaypointInfoList::const_iterator i = lists[l]->begin(); i != lists[l]->end(); ++i)
        {
            if (i->planetName == zone->getSceneId())
            {
                if (i->active)
                    currentActiveWaypoints[i->networkId] = *i;
                else
                    currentInactiveWaypoints[i->networkId] = *i;
            }
        }
    }
    // the point of interest waypoints
    for (SpaceVisualsExternals::WaypointInfoList::const_iterator i = poiList.begin(); i != poiList.end(); ++i)
    {
        if (i->planetName == zone->getSceneId())
        {
            if (i->active)
                currentActivePoiWaypoints[i->networkId] = *i;
            else
                currentInactivePoiWaypoints[i->networkId] = *i;
        }
    }

    modifyWayPointsInGroup(zone, WG_active, currentActiveWaypoints);
    modifyWayPointsInGroup(zone, WG_inactive, currentInactiveWaypoints);
    modifyWayPointsInGroup(zone, WG_activePoi, currentActivePoiWaypoints);
    modifyWayPointsInGroup(zone, WG_inactivePoi, currentInactivePoiWaypoints);
}

void ZoneMapObject::modifyMissionCriticals(ZoneMapObject *zone)
{
    NetworkIds currentMissionCriticals;
    if (Game::getPlayerCreature())
    {
        std::vector<NetworkId> ids;
        SpaceVisualsExternals::hooks().getGroupMissionCriticalObjectIds(ids);
        for (std::vector<NetworkId>::const_iterator i = ids.begin(); i != ids.end(); ++i)
            currentMissionCriticals.insert(*i);
    }

    NetworkIds toAdd;
    NetworkIds toRemove;
    NetworkIds toUpdate;
    zone->compareMissionCriticalIds(currentMissionCriticals, toAdd, toRemove, toUpdate);

    for (NetworkIds::const_iterator i = toAdd.begin(); i != toAdd.end(); ++i)
    {
        Object *const object = NetworkIdManager::getObjectById(*i);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (clientObject)
            zone->addMissionCritical(*i, clientObject->getLocalizedName(), object->getTransform_o2w());
    }
    for (NetworkIds::const_iterator i = toRemove.begin(); i != toRemove.end(); ++i)
        zone->removeMissionCritical(*i);
}

void ZoneMapObject::updateMissionCriticalLocations(ZoneMapObject *zone)
{
    if (Game::getPlayerCreature())
    {
        std::vector<NetworkId> ids;
        SpaceVisualsExternals::hooks().getGroupMissionCriticalObjectIds(ids);
        for (std::vector<NetworkId>::const_iterator i = ids.begin(); i != ids.end(); ++i)
        {
            Object *const object = NetworkIdManager::getObjectById(*i);
            if (object)
                zone->updateMissionCritical(*i, object->getTransform_o2w());
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the world location scaled by 40 / the actual zone size
Vector ZoneMapObject::worldLocationToZoneLocation(const Vector &worldLocation) const
{
    const float scale = cs_scaledZoneSize / m_actualZoneSize;
    return Vector(scale * worldLocation.x, scale * worldLocation.y, scale * worldLocation.z);
}

// the matrix is copied, only the translation is replaced
Transform ZoneMapObject::worldTransformToZoneTransform(const Transform &worldTransform) const
{
    const Vector location = worldLocationToZoneLocation(Vector(worldTransform.matrix[0][3], worldTransform.matrix[1][3], worldTransform.matrix[2][3]));
    Transform transform(worldTransform);
    transform.setPosition_p(location);
    return transform;
}

// (scale / zoneSize) * 40
float ZoneMapObject::worldScaleToZoneScale(float worldScale) const
{
    return worldScale / m_actualZoneSize * cs_scaledZoneSize;
}

// (40 * component) * (1 / zoneSize)
Vector ZoneMapObject::worldScaleToZoneScale(const Vector &worldScale) const
{
    const float x40 = cs_scaledZoneSize * worldScale.x;
    const float y40 = cs_scaledZoneSize * worldScale.y;
    const float z40 = cs_scaledZoneSize * worldScale.z;
    const float reciprocal = 1.0f / m_actualZoneSize;
    return Vector(reciprocal * x40, reciprocal * y40, z40 * reciprocal);
}

Vector ZoneMapObject::zoneLocationToWorldLocation(const Vector &zoneLocation) const
{
    const float scale = m_actualZoneSize / cs_scaledZoneSize;
    return Vector(scale * zoneLocation.x, scale * zoneLocation.y, scale * zoneLocation.z);
}

bool ZoneMapObject::isPointInZone(const Vector &pointInZoneSpace) const
{
    const float halfSize = cs_scaledZoneSize * 0.5f;
    if (pointInZoneSpace.z < -halfSize)
        return false;
    if (pointInZoneSpace.x < -halfSize)
        return false;
    if (pointInZoneSpace.y < -halfSize)
        return false;
    if (pointInZoneSpace.z > halfSize)
        return false;
    if (pointInZoneSpace.x > halfSize)
        return false;
    if (pointInZoneSpace.y > halfSize)
        return false;
    return true;
}

float ZoneMapObject::alter(float elapsedTime)
{
    const float result = Object::alter(elapsedTime);

    if (m_dirty)
    {
        clearObjectsFromRoot(false);
        m_textAndLocations.clear();

        if (m_renderAsteroids)
            addObjectsToRoot(m_asteroids);
        if (m_renderNebulas)
            addObjectsToRoot(m_nebulas);
        if (m_renderHyperspacePoints)
        {
            addObjectsToRoot(m_hyperspacePoints);
            updateTextAndLocations(m_hyperspacePoints, m_textAndLocations);
        }
        if (m_renderSpaceStations)
        {
            addObjectsToRoot(m_spaceStations);
            if (!m_renderWaypoints)
                updateTextAndLocations(m_spaceStations, m_textAndLocations);
        }
        if (m_renderWaypoints)
        {
            addObjectsToRoot(m_activeWaypoints);
            addObjectsToRoot(m_inactiveWaypoints);
            addObjectsToRoot(m_activePoiWaypoints);
            addObjectsToRoot(m_inactivePoiWaypoints);
            updateTextAndLocations(m_activeWaypoints, m_textAndLocations);
            updateTextAndLocations(m_inactiveWaypoints, m_textAndLocations);
            updateTextAndLocations(m_activePoiWaypoints, m_textAndLocations);
            updateTextAndLocations(m_inactivePoiWaypoints, m_textAndLocations);
        }
        if (m_renderMissionCriticals)
        {
            addObjectsToRoot(m_missionCriticals);
            updateTextAndLocations(m_missionCriticals, m_textAndLocations);
        }
        if (m_renderPlayerShip && m_player.getPointer())
            addChildObject_o(m_player.getPointer());
        if (m_renderFocus && m_focus.getPointer())
            addChildObject_o(m_focus.getPointer());
        if (m_targetSelection.getPointer() && m_target.getPointer() != m_player.getPointer())
            addChildObject_o(m_targetSelection.getPointer());

        // markers removed from a group since the last rebuild are deleted now that they are detached from the root
        for (ObjectWatchList::iterator i = m_objectsToDeleteIfDirty.begin(); i != m_objectsToDeleteIfDirty.end(); ++i)
            if (i->getPointer())
                delete i->getPointer();
        m_objectsToDeleteIfDirty.clear();

        m_dirty = false;
    }

    // the player marker follows the ship
    if (m_owningShip.getPointer())
    {
        Transform transform(m_owningShip.getPointer()->getTransform_o2w());
        const Vector location = worldLocationToZoneLocation(Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]));
        transform.setPosition_p(location);
        if (m_player.getPointer())
            m_player.getPointer()->setTransform_o2w(transform);
    }

    // the target selection frame follows the target and scales with it
    if (m_target.getPointer() && m_targetSelection.getPointer())
    {
        const float radius = m_target.getPointer()->getAppearanceSphereRadius();
        const Vector &targetScale = m_target.getPointer()->getScale();
        m_targetSelection.getPointer()->setRecursiveScale(Vector(radius * targetScale.x, radius * targetScale.y, radius * targetScale.z));
        m_targetSelection.getPointer()->setTransform_o2p(m_target.getPointer()->getTransform_o2p());
    }

    return result;
}

// the three asteroid appearances are used in turn
void ZoneMapObject::addAsteroid(const Transform &transform_w, float scale_w)
{
    const char *const appearance = cs_asteroidAppearanceFileNames[s_nextAsteroidAppearanceIndex];
    ++s_nextAsteroidAppearanceIndex;
    if (s_nextAsteroidAppearanceIndex >= cs_numberOfAsteroidAppearanceFileNames)
        s_nextAsteroidAppearanceIndex = 0;

    const float scale = worldScaleToZoneScale(scale_w);
    Object *const asteroid = createObjectFromAppearanceTemplate(appearance, s_asteroidMembrane, Vector(1.0f * scale, 1.0f * scale, 1.0f * scale));
    if (asteroid)
    {
        m_asteroids.push_back(ObjectData(ObjectData::DT_asteroid, asteroid, transform_w));
        m_dirty = true;
    }
}

// the marker is never smaller than one zone unit
void ZoneMapObject::addNebula(const Transform &transform_w, float scale_w)
{
    float scale = worldScaleToZoneScale(scale_w);
    if (scale < 1.0f)
        scale = 1.0f;
    Object *const nebula = createObjectFromAppearanceTemplate(cs_nebulaAppearanceFileName, Vector(1.0f * scale, 1.0f * scale, 1.0f * scale));
    if (nebula)
    {
        m_nebulas.push_back(ObjectData(ObjectData::DT_nebula, nebula, transform_w));
        m_dirty = true;
    }
}

void ZoneMapObject::addHyperspacePoint(const Unicode::String &localizedName, const Transform &transform_w)
{
    Object *const hyperspacePoint = createObjectFromAppearanceTemplate(cs_hyperspacePointAppearanceFileName, s_hyperspaceMembrane, Vector::xyz111);
    if (hyperspacePoint)
    {
        m_hyperspacePoints.push_back(ObjectData(ObjectData::DT_hyperspacePoint, hyperspacePoint, localizedName, transform_w));
        m_dirty = true;
    }
}

void ZoneMapObject::addSpaceStation(const Unicode::String &localizedName, const Transform &transform_w)
{
    Object *const spaceStation = createObjectFromAppearanceTemplate(cs_spaceStationAppearanceFileName, s_spaceStationMembrane, Vector::xyz111);
    if (spaceStation)
    {
        m_spaceStations.push_back(ObjectData(ObjectData::DT_spaceStation, spaceStation, localizedName, transform_w));
        m_dirty = true;
    }
}

// ids in currentIds that the group does not have are added, the ones it has are updated; group ids that are not current are removed
void ZoneMapObject::compareDynamicIds(const DynamicZoneObjects &dynamicZoneObjects, const NetworkIds &currentIds, NetworkIds &toAdd, NetworkIds &toRemove, NetworkIds &toUpdate) const
{
    for (NetworkIds::const_iterator i = currentIds.begin(); i != currentIds.end(); ++i)
    {
        if (dynamicZoneObjects.find(*i) == dynamicZoneObjects.end())
            toAdd.insert(*i);
        else
            toUpdate.insert(*i);
    }
    for (DynamicZoneObjects::const_iterator i = dynamicZoneObjects.begin(); i != dynamicZoneObjects.end(); ++i)
    {
        if (currentIds.find(i->first) == currentIds.end())
            toRemove.insert(i->first);
    }
}

void ZoneMapObject::addDynamic(DynamicZoneObjects &dynamicZoneObjects, ObjectData::DataType type, Object *child, const NetworkId &networkId, const Unicode::String &localizedName,
                               const Transform &transform_w) const
{
    DynamicZoneObjects::iterator found = dynamicZoneObjects.find(networkId);
    if (found != dynamicZoneObjects.end())
    {
        Warning("ZoneMapObject::addDynamic: object already exists.");
        return;
    }
    dynamicZoneObjects[networkId] = ObjectData(type, child, localizedName, transform_w);
}

// the marker is not deleted at once (it may still be a child of the root): it goes into the delete-when-dirty list
void ZoneMapObject::removeDynamic(DynamicZoneObjects &dynamicZoneObjects, ObjectWatchList &toDelete, const NetworkId &networkId) const
{
    DynamicZoneObjects::iterator found = dynamicZoneObjects.find(networkId);
    if (found == dynamicZoneObjects.end())
    {
        Warning("ZoneMapObject::removeDynamic: object doesn't exist.");
        return;
    }
    Object *const object = found->second.getObject();
    if (object)
        toDelete.push_back(Watcher<Object>(object));
    dynamicZoneObjects.erase(found);
}

void ZoneMapObject::updateDynamic(DynamicZoneObjects &dynamicZoneObjects, const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w) const
{
    DynamicZoneObjects::iterator found = dynamicZoneObjects.find(networkId);
    if (found == dynamicZoneObjects.end())
    {
        Warning("ZoneMapObject::updateDynamic: object doesn't exist.");
        return;
    }
    ObjectData &data = found->second;
    if (!localizedName.empty())
        data.setLocalizedName(localizedName);
    data.setTransform_w(transform_w);
    data.getObject()->setTransform_o2p(worldTransformToZoneTransform(transform_w));
}

void ZoneMapObject::updateDynamic(DynamicZoneObjects &dynamicZoneObjects, const NetworkId &networkId, const Transform &transform_w) const
{
    static const Unicode::String s_emptyName;
    updateDynamic(dynamicZoneObjects, networkId, s_emptyName, transform_w);
}

void ZoneMapObject::compareWaypointIds(const WaypointGroup &group, const NetworkIds &currentWaypoints, NetworkIds &toAdd, NetworkIds &toRemove, NetworkIds &toUpdate) const
{
    switch (group)
    {
    case WG_active: compareDynamicIds(m_activeWaypoints, currentWaypoints, toAdd, toRemove, toUpdate); break;
    case WG_inactive: compareDynamicIds(m_inactiveWaypoints, currentWaypoints, toAdd, toRemove, toUpdate); break;
    case WG_activePoi: compareDynamicIds(m_activePoiWaypoints, currentWaypoints, toAdd, toRemove, toUpdate); break;
    case WG_inactivePoi: compareDynamicIds(m_inactivePoiWaypoints, currentWaypoints, toAdd, toRemove, toUpdate); break;
    default: break;
    }
}

void ZoneMapObject::addWaypoint(const WaypointGroup &group, const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w)
{
    if (group >= WG_numberOfWaypointGroups)
        Warning("ZoneMapObject::addWaypoint: group >= WG_numberOfWaypointGroups.");

    switch (group)
    {
    case WG_active:
        addDynamic(m_activeWaypoints, ObjectData::DT_wayPoint, createObjectFromAppearanceTemplate(cs_waypointAppearanceFileNames[group], s_activeWaypointMembrane, Vector::xyz111), networkId, localizedName, transform_w);
        break;
    case WG_inactive:
        addDynamic(m_inactiveWaypoints, ObjectData::DT_wayPoint, createObjectFromAppearanceTemplate(cs_waypointAppearanceFileNames[group], s_inactiveWaypointMembrane, Vector::xyz111), networkId, localizedName, transform_w);
        break;
    case WG_activePoi:
        addDynamic(m_activePoiWaypoints, ObjectData::DT_wayPoint, createObjectFromAppearanceTemplate(cs_waypointAppearanceFileNames[group], s_activePoiWaypointMembrane, Vector::xyz111), networkId, localizedName, transform_w);
        break;
    case WG_inactivePoi:
        addDynamic(m_inactivePoiWaypoints, ObjectData::DT_wayPoint, createObjectFromAppearanceTemplate(cs_waypointAppearanceFileNames[group], s_inactivePoiWaypointMembrane, Vector::xyz111), networkId, localizedName, transform_w);
        break;
    default:
        break;
    }
    m_dirty = true;
}

void ZoneMapObject::removeWaypoint(const WaypointGroup &group, const NetworkId &networkId)
{
    switch (group)
    {
    case WG_active: removeDynamic(m_activeWaypoints, m_objectsToDeleteIfDirty, networkId); break;
    case WG_inactive: removeDynamic(m_inactiveWaypoints, m_objectsToDeleteIfDirty, networkId); break;
    case WG_activePoi: removeDynamic(m_activePoiWaypoints, m_objectsToDeleteIfDirty, networkId); break;
    case WG_inactivePoi: removeDynamic(m_inactivePoiWaypoints, m_objectsToDeleteIfDirty, networkId); break;
    default: break;
    }
    m_dirty = true;
}

// the original does not set the dirty flag here
void ZoneMapObject::updateWaypoint(const WaypointGroup &group, const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w)
{
    switch (group)
    {
    case WG_active: updateDynamic(m_activeWaypoints, networkId, localizedName, transform_w); break;
    case WG_inactive: updateDynamic(m_inactiveWaypoints, networkId, localizedName, transform_w); break;
    case WG_activePoi: updateDynamic(m_activePoiWaypoints, networkId, localizedName, transform_w); break;
    case WG_inactivePoi: updateDynamic(m_inactivePoiWaypoints, networkId, localizedName, transform_w); break;
    default: break;
    }
}

void ZoneMapObject::compareMissionCriticalIds(const NetworkIds &currentMissionCriticals, NetworkIds &toAdd, NetworkIds &toRemove, NetworkIds &toUpdate) const
{
    compareDynamicIds(m_missionCriticals, currentMissionCriticals, toAdd, toRemove, toUpdate);
}

void ZoneMapObject::addMissionCritical(const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w)
{
    Object *const missionCritical = createObjectFromAppearanceTemplate(cs_missionCriticalAppearanceFileName, s_missionCriticalMembrane, Vector::xyz111);
    if (missionCritical)
    {
        addDynamic(m_missionCriticals, ObjectData::DT_missionCritical, missionCritical, networkId, localizedName, transform_w);
        m_dirty = true;
    }
}

void ZoneMapObject::removeMissionCritical(const NetworkId &networkId)
{
    removeDynamic(m_missionCriticals, m_objectsToDeleteIfDirty, networkId);
    m_dirty = true;
}

void ZoneMapObject::updateMissionCritical(const NetworkId &networkId, const Transform &transform_w)
{
    updateDynamic(m_missionCriticals, networkId, transform_w);
}

void ZoneMapObject::showAsteroid(bool show)
{
    m_renderAsteroids = show;
    m_dirty = true;
}

void ZoneMapObject::showNebula(bool show)
{
    m_renderNebulas = show;
    m_dirty = true;
}

void ZoneMapObject::showHyperspacePoint(bool show)
{
    m_renderHyperspacePoints = show;
    m_dirty = true;
    if (show)
        return;
    if (m_target.getPointer() && isObjectInGroup(m_target.getPointer(), m_hyperspacePoints))
        highlightTarget(nullptr);
}

void ZoneMapObject::showSpaceStations(bool show)
{
    m_renderSpaceStations = show;
    m_dirty = true;
    if (show)
        return;
    if (m_target.getPointer() && isObjectInGroup(m_target.getPointer(), m_spaceStations))
        highlightTarget(nullptr);
}

void ZoneMapObject::showWaypoint(bool show)
{
    m_renderWaypoints = show;
    m_dirty = true;
    if (show)
        return;
    Object *const target = m_target.getPointer();
    if (target)
    {
        if (isObjectInGroup(target, m_activeWaypoints) || isObjectInGroup(target, m_inactiveWaypoints) || isObjectInGroup(target, m_activePoiWaypoints) ||
            isObjectInGroup(target, m_inactivePoiWaypoints))
            highlightTarget(nullptr);
    }
}

void ZoneMapObject::showMissionCritical(bool show)
{
    m_renderMissionCriticals = show;
    m_dirty = true;
    if (show)
        return;
    if (m_target.getPointer() && isObjectInGroup(m_target.getPointer(), m_missionCriticals))
        highlightTarget(nullptr);
}

void ZoneMapObject::showPlayerShip(bool show)
{
    m_renderPlayerShip = show;
    m_dirty = true;
}

void ZoneMapObject::showLookAtFocus(bool show)
{
    m_renderFocus = show;
    m_dirty = true;
}

void ZoneMapObject::scaleContents(const Vector &scale)
{
    m_scale = scale;
    m_dirty = true;
    setScale(scale);
    scaleObjects(m_asteroids, scale);
    scaleObjects(m_nebulas, scale);
    scaleObjects(m_hyperspacePoints, scale);
    scaleObjects(m_spaceStations, scale);
    scaleObjects(m_activeWaypoints, scale);
    scaleObjects(m_inactiveWaypoints, scale);
    scaleObjects(m_activePoiWaypoints, scale);
    scaleObjects(m_inactivePoiWaypoints, scale);
    scaleObjects(m_missionCriticals, scale);
    if (m_player.getPointer())
        m_player.getPointer()->setRecursiveScale(scale);
}

Vector ZoneMapObject::getHighLightedTargetLocationInZoneSpace() const
{
    if (m_target.getPointer())
        return m_target.getPointer()->getPosition_p();
    return Vector::zero;
}

Vector ZoneMapObject::getLookAtTargetLocationInZoneSpace() const
{
    if (m_focus.getPointer())
        return m_focus.getPointer()->getPosition_p();
    return Vector::zero;
}

void ZoneMapObject::setLookAtTargetLocationInZoneSpace(const Vector &position_o)
{
    if (m_focus.getPointer())
        m_focus.getPointer()->setPosition_p(position_o);
}

// the target pulses; the focus can follow it
void ZoneMapObject::highlightTarget(Object *target, bool setFocusTo)
{
    m_focusCameraOnTarget = setFocusTo;

    if (m_target.getPointer() && m_target.getPointer() != m_player.getPointer())
        m_target.getPointer()->setDynamics(nullptr);

    m_target = target;
    m_dirty = true;
    if (!m_target.getPointer())
        m_target = m_player.getPointer();

    if (m_target.getPointer() && m_target.getPointer() != m_player.getPointer())
        m_target.getPointer()->setDynamics(new PulseDynamics(m_target.getPointer(), cs_minimumPulse, cs_maximumPulse, cs_pulseSpeed));

    if (m_focusCameraOnTarget && m_target.getPointer() && m_focus.getPointer())
        m_focus.getPointer()->setPosition_p(m_target.getPointer()->getPosition_p());
}

bool ZoneMapObject::isFocusedOnHighLightedTarget() const
{
    return m_focusCameraOnTarget && !m_renderFocus;
}

ZoneMapObject::ObjectData *ZoneMapObject::closestIntersectedObject(const Ray3d &ray_o) const
{
    ObjectData *bestObject = nullptr;
    float bestLength = 3.4028235e+38f;   // REAL_MAX
    float length = 3.4028235e+38f;

    if (m_renderHyperspacePoints)
    {
        ObjectData *const object = closestIntersectedObject(m_hyperspacePoints, ray_o, length);
        if (object && length < 3.4028235e+38f)
        {
            bestLength = length;
            bestObject = object;
        }
    }
    if (m_renderSpaceStations)
    {
        ObjectData *const object = closestIntersectedObject(m_spaceStations, ray_o, length);
        if (object && length < bestLength)
        {
            bestLength = length;
            bestObject = object;
        }
    }
    if (m_renderWaypoints)
    {
        const DynamicZoneObjects *const groups[4] = { &m_activeWaypoints, &m_inactiveWaypoints, &m_activePoiWaypoints, &m_inactivePoiWaypoints };
        for (int g = 0; g < 4; ++g)
        {
            ObjectData *const object = closestIntersectedObject(*groups[g], ray_o, length);
            if (object && length < bestLength)
            {
                bestLength = length;
                bestObject = object;
            }
        }
    }
    if (m_renderMissionCriticals)
    {
        ObjectData *const object = closestIntersectedObject(m_missionCriticals, ray_o, length);
        if (object && length < bestLength)
        {
            bestLength = length;
            bestObject = object;
        }
    }
    return bestObject;
}

// the children of the root are detached (and deleted)
void ZoneMapObject::clearObjectsFromRoot(bool deleteTheObjects)
{
    std::vector<Object *> objectsToRemove;
    const int numberOfChildObjects = getNumberOfChildObjects();
    objectsToRemove.reserve(static_cast<size_t>(numberOfChildObjects));
    for (int i = 0; i < numberOfChildObjects; ++i)
        objectsToRemove.push_back(getChildObject(i));

    for (std::vector<Object *>::const_iterator i = objectsToRemove.begin(); i != objectsToRemove.end(); ++i)
    {
        Object *const child = *i;
        child->detachFromObjectKeepCell();
        if (deleteTheObjects && child)
            delete child;
    }
}

// the marker is put at its scaled zone location below the root
void ZoneMapObject::addObjectToRoot(Object *child, const Transform &transform_w)
{
    const Vector zoneLocation = worldLocationToZoneLocation(Vector(transform_w.matrix[0][3], transform_w.matrix[1][3], transform_w.matrix[2][3]));
    child->setPosition_p(Vector(zoneLocation.x * m_scale.x, zoneLocation.y * m_scale.y, zoneLocation.z * m_scale.z));
    addChildObject_o(child);
}

void ZoneMapObject::addObjectsToRoot(const DynamicZoneObjects &objects)
{
    for (DynamicZoneObjects::const_iterator i = objects.begin(); i != objects.end(); ++i)
        addObjectToRoot(i->second.getObject(), i->second.getTransform_w());
}

void ZoneMapObject::addObjectsToRoot(const StaticZoneObjects &objects)
{
    for (StaticZoneObjects::const_iterator i = objects.begin(); i != objects.end(); ++i)
        addObjectToRoot(i->getObject(), i->getTransform_w());
}

void ZoneMapObject::deleteObjects(DynamicZoneObjects &objects)
{
    for (DynamicZoneObjects::iterator i = objects.begin(); i != objects.end(); ++i)
        if (i->second.getObject())
            delete i->second.getObject();
    objects.clear();
}

void ZoneMapObject::deleteObjects(StaticZoneObjects &objects)
{
    for (StaticZoneObjects::iterator i = objects.begin(); i != objects.end(); ++i)
        if (i->getObject())
            delete i->getObject();
    objects.clear();
}

void ZoneMapObject::scaleObjects(StaticZoneObjects &objects, const Vector &scale)
{
    for (StaticZoneObjects::iterator i = objects.begin(); i != objects.end(); ++i)
    {
        Object *const object = i->getObject();
        if (object)
        {
            const Vector &current = object->getScale();
            object->setRecursiveScale(Vector(current.x * scale.x, current.y * scale.y, current.z * scale.z));
        }
    }
}

void ZoneMapObject::scaleObjects(DynamicZoneObjects &objects, const Vector &scale)
{
    for (DynamicZoneObjects::iterator i = objects.begin(); i != objects.end(); ++i)
    {
        Object *const object = i->second.getObject();
        if (object)
        {
            const Vector &current = object->getScale();
            object->setRecursiveScale(Vector(current.x * scale.x, current.y * scale.y, current.z * scale.z));
        }
    }
}

ZoneMapObject::ObjectData *ZoneMapObject::closestIntersectedObject(const StaticZoneObjects &objects, const Ray3d &ray_p, float &bestLength) const
{
    ObjectData *bestObject = nullptr;
    bestLength = 3.4028235e+38f;
    for (StaticZoneObjects::const_iterator i = objects.begin(); i != objects.end(); ++i)
    {
        float length = 3.4028235e+38f;
        if (testObjectForIntersection(i->getObject(), ray_p, length) && length < bestLength)
        {
            bestObject = const_cast<ObjectData *>(&*i);
            bestLength = length;
        }
    }
    return bestObject;
}

ZoneMapObject::ObjectData *ZoneMapObject::closestIntersectedObject(const DynamicZoneObjects &objects, const Ray3d &ray_p, float &bestLength) const
{
    ObjectData *bestObject = nullptr;
    bestLength = 3.4028235e+38f;
    for (DynamicZoneObjects::const_iterator i = objects.begin(); i != objects.end(); ++i)
    {
        float length = 3.4028235e+38f;
        if (testObjectForIntersection(i->second.getObject(), ray_p, length) && length < bestLength)
        {
            bestObject = const_cast<ObjectData *>(&i->second);
            bestLength = length;
        }
    }
    return bestObject;
}
