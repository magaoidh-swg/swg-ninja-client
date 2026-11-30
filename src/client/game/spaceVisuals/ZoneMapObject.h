// ZoneMapObject.h -- the 3d hyperspace / zone map of a space scene: an Object whose children are the markers of the scene's asteroid fields, nebulas, hyperspace points, space
// stations, waypoints and mission critical objects, scaled into a 40 m cube, plus the player ship, the look-at focus and the target selection.
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_ZONEMAPOBJECT_H
#define SWG_CLIENT_GAME_SPACEVISUALS_ZONEMAPOBJECT_H

#include "NetworkId.h"
#include "Object.h"
#include "Shapes3d.h"
#include "Transform.h"
#include "Unicode.h"
#include "Vector.h"
#include "Watcher.h"

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

class ShipObject;

class ZoneMapObject : public Object
{
public:
    class ObjectData
    {
    public:
        enum DataType
        {
            DT_asteroid,
            DT_nebula,
            DT_hyperspacePoint,
            DT_spaceStation,
            DT_wayPoint,
            DT_missionCritical
        };

        ObjectData();
        ObjectData(DataType type, Object *object, const Transform &transform_w);
        ObjectData(DataType type, Object *object, const Unicode::String &localizedName, const Transform &transform_w);
        ~ObjectData();

        DataType getDataType() const { return m_type; }
        Object *getObject() const { return m_object.getPointer(); }
        const Unicode::String &getLocalizedName() const { return m_localizedName; }
        void setLocalizedName(const Unicode::String &localizedName);
        const Transform &getTransform_w() const { return m_transform_w; }
        void setTransform_w(const Transform &transform_w) { m_transform_w = transform_w; }
        int getSimpleIdentifierKey() const { return m_simpleIdentifierKey; }

    private:
        DataType m_type;                       // +0
        Watcher<Object> m_object;              // +4
        Unicode::String m_localizedName;       // +0xc
        Transform m_transform_w;               // +0x18
        int m_simpleIdentifierKey;             // +0x48
    };

    // dynamic objects are created, destroyed, renamed and moved while the map lives; static objects are created once
    typedef std::map<NetworkId, ObjectData> DynamicZoneObjects;
    typedef std::vector<ObjectData> StaticZoneObjects;
    typedef std::vector<Watcher<Object> > ObjectWatchList;
    typedef std::set<NetworkId> NetworkIds;
    typedef std::pair<Unicode::String, Vector> TextAndLocation;
    typedef std::vector<TextAndLocation> TextAndLocationVector;

    enum WaypointGroup
    {
        WG_active = 0,
        WG_inactive,
        WG_activePoi,
        WG_inactivePoi,
        WG_numberOfWaypointGroups
    };

public:
    explicit ZoneMapObject(const std::string &sceneId, const ShipObject *owningShip = nullptr);
    virtual ~ZoneMapObject();

    static void install();
    static void remove();

    // colours and appearance
    static void setDefaultMembraneCustomizationFields(int index1, int index2);
    static void setShipMembraneCustomizationFields(int index1, int index2);
    static void setSelectMembraneCustomizationFields(int index1, int index2);
    static void setActiveWaypointMembraneCustomizationFields(int index1, int index2);
    static void setInactiveWaypointMembraneCustomizationFields(int index1, int index2);
    static void setActivePoiWaypointMembraneCustomizationFields(int index1, int index2);
    static void setInactivePoiWaypointMembraneCustomizationFields(int index1, int index2);
    static void setMissionCriticalMembraneCustomizationFields(int index1, int index2);
    static void setSpaceStationMembraneCustomizationFields(int index1, int index2);
    static void setHyperspaceMembraneCustomizationFields(int index1, int index2);
    static void setAsteroidMembraneCustomizationFields(int index1, int index2);
    static TextAndLocation makeTextAndLocation(const ObjectData &objectData);

    // the zone's static data
    static void createAsteroids(ZoneMapObject *zone);
    static void createNebulas(ZoneMapObject *zone);
    static void createHyperspacePoints(ZoneMapObject *zone);
    static void createSpaceStations(ZoneMapObject *zone);

    // the player based dynamic data: call when it is added or removed
    static void modifyWaypoints(ZoneMapObject *zone);
    static void modifyMissionCriticals(ZoneMapObject *zone);
    static void updateMissionCriticalLocations(ZoneMapObject *zone);

    const std::string &getSceneId() const { return m_sceneId; }

    // world space <-> zone object space
    Transform worldTransformToZoneTransform(const Transform &worldTransform) const;
    Vector worldLocationToZoneLocation(const Vector &worldLocation) const;
    float worldScaleToZoneScale(float worldScale) const;
    Vector worldScaleToZoneScale(const Vector &worldScale) const;
    Vector zoneLocationToWorldLocation(const Vector &zoneLocation) const;
    bool isPointInZone(const Vector &pointInZoneSpace) const;

    // the static zone data
    void addAsteroid(const Transform &transform_w, float scale_w = 1.0f);
    void addNebula(const Transform &transform_w, float scale_w = 1.0f);
    void addHyperspacePoint(const Unicode::String &localizedName, const Transform &transform_w);
    void addSpaceStation(const Unicode::String &localizedName, const Transform &transform_w);

    // the dynamic zone data
    void compareWaypointIds(const WaypointGroup &group, const NetworkIds &currentWaypoints, NetworkIds &toAdd, NetworkIds &toRemove, NetworkIds &toUpdate) const;
    void addWaypoint(const WaypointGroup &group, const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w);
    void removeWaypoint(const WaypointGroup &group, const NetworkId &networkId);
    void updateWaypoint(const WaypointGroup &group, const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w);
    void compareMissionCriticalIds(const NetworkIds &currentMissionCriticals, NetworkIds &toAdd, NetworkIds &toRemove, NetworkIds &toUpdate) const;
    void addMissionCritical(const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w);
    void removeMissionCritical(const NetworkId &networkId);
    void updateMissionCritical(const NetworkId &networkId, const Transform &transform_w);

    const StaticZoneObjects &getAsteroids() const { return m_asteroids; }                          // the originals return the member address
    const StaticZoneObjects &getNebulas() const { return m_nebulas; }
    const StaticZoneObjects &getHyperspacePoints() const { return m_hyperspacePoints; }
    const StaticZoneObjects &getSpaceStations() const { return m_spaceStations; }
    const DynamicZoneObjects &getActiveWaypoints() const { return m_activeWaypoints; }
    const DynamicZoneObjects &getInactiveWaypoints() const { return m_inactiveWaypoints; }
    const DynamicZoneObjects &getActivePoiWaypoints() const { return m_activePoiWaypoints; }
    const DynamicZoneObjects &getInactivePoiWaypoints() const { return m_inactivePoiWaypoints; }
    const DynamicZoneObjects &getMissionCriticals() const { return m_missionCriticals; }
    const TextAndLocationVector &getAllTextAndLocations() const { return m_textAndLocations; }

    void showAsteroid(bool show);
    void showNebula(bool show);
    void showHyperspacePoint(bool show);
    void showSpaceStations(bool show);
    void showWaypoint(bool show);
    void showMissionCritical(bool show);
    void showPlayerShip(bool show);
    void showLookAtFocus(bool show);
    void scaleContents(const Vector &scale);
    void highlightTarget(Object *target, bool setFocusTo = false);
    Vector getHighLightedTargetLocationInZoneSpace() const;
    Vector getLookAtTargetLocationInZoneSpace() const;
    void setLookAtTargetLocationInZoneSpace(const Vector &position_o);
    bool isFocusedOnHighLightedTarget() const;
    ObjectData *closestIntersectedObject(const Ray3d &ray_o) const;

    virtual float alter(float elapsedTime);

    // reconstruction access
    const Vector &getScale_zone() const { return m_scale; }
    float getActualZoneSize() const { return m_actualZoneSize; }
    bool isDirty() const { return m_dirty; }
    Object *getPlayerMarker() const { return m_player.getPointer(); }
    Object *getFocusMarker() const { return m_focus.getPointer(); }
    Object *getTarget() const { return m_target.getPointer(); }
    Object *getTargetSelection() const { return m_targetSelection.getPointer(); }
    static bool testObjectForIntersection(const Object *object, const Ray3d &ray_p, float &length);   // namespace function in the original
    static int getMembraneIndex(int which, int component);   // test support: 0 default .. 10 asteroid (the order of the setters above), component 0 / 1

private:
    ZoneMapObject();
    ZoneMapObject(const ZoneMapObject &);
    ZoneMapObject &operator=(const ZoneMapObject &);

    void clearObjectsFromRoot(bool deleteTheObjects);
    void addObjectToRoot(Object *child, const Transform &transform_w);
    void addObjectsToRoot(const DynamicZoneObjects &objects);
    void addObjectsToRoot(const StaticZoneObjects &objects);
    void deleteObjects(DynamicZoneObjects &objects);
    void deleteObjects(StaticZoneObjects &objects);
    void scaleObjects(StaticZoneObjects &objects, const Vector &scale);
    void scaleObjects(DynamicZoneObjects &objects, const Vector &scale);
    ObjectData *closestIntersectedObject(const DynamicZoneObjects &objects, const Ray3d &ray_p, float &bestLength) const;
    ObjectData *closestIntersectedObject(const StaticZoneObjects &objects, const Ray3d &ray_p, float &bestLength) const;
    void compareDynamicIds(const DynamicZoneObjects &dynamicZoneObjects, const NetworkIds &currentIds, NetworkIds &toAdd, NetworkIds &toRemove, NetworkIds &toUpdate) const;
    void addDynamic(DynamicZoneObjects &dynamicZoneObjects, ObjectData::DataType type, Object *child, const NetworkId &networkId, const Unicode::String &localizedName,
                    const Transform &transform_w) const;
    void removeDynamic(DynamicZoneObjects &dynamicZoneObjects, ObjectWatchList &toDelete, const NetworkId &networkId) const;
    void updateDynamic(DynamicZoneObjects &dynamicZoneObjects, const NetworkId &networkId, const Unicode::String &localizedName, const Transform &transform_w) const;
    void updateDynamic(DynamicZoneObjects &dynamicZoneObjects, const NetworkId &networkId, const Transform &transform_w) const;

    std::string m_sceneId;                          // +0xa0
    float m_actualZoneSize;                         // +0xac
    ConstWatcher<Object> m_owningShip;              // +0xb0
    Watcher<Object> m_player;                       // +0xb8
    Watcher<Object> m_focus;                        // +0xc0
    Watcher<Object> m_target;                       // +0xc8
    Watcher<Object> m_targetSelection;              // +0xd0
    StaticZoneObjects m_asteroids;                  // +0xd8
    StaticZoneObjects m_nebulas;                    // +0xe4
    StaticZoneObjects m_hyperspacePoints;           // +0xf0
    StaticZoneObjects m_spaceStations;              // +0xfc
    DynamicZoneObjects m_activeWaypoints;           // +0x108
    DynamicZoneObjects m_inactiveWaypoints;         // +0x114
    DynamicZoneObjects m_activePoiWaypoints;        // +0x120
    DynamicZoneObjects m_inactivePoiWaypoints;      // +0x12c
    DynamicZoneObjects m_missionCriticals;          // +0x138
    bool m_dirty;                                   // +0x144
    bool m_renderAsteroids;                         // +0x145
    bool m_renderNebulas;                           // +0x146
    bool m_renderHyperspacePoints;                  // +0x147
    bool m_renderSpaceStations;                     // +0x148
    bool m_renderWaypoints;                         // +0x149
    bool m_renderMissionCriticals;                  // +0x14a
    bool m_renderPlayerShip;                        // +0x14b
    bool m_renderFocus;                             // +0x14c
    bool m_focusCameraOnTarget;                     // +0x14d
    Vector m_scale;                                 // +0x150
    ObjectWatchList m_objectsToDeleteIfDirty;       // +0x15c
    TextAndLocationVector m_textAndLocations;       // +0x168
};

#endif
