// SwgCuiSpaceZoneMap.h -- the "WS_SpaceZoneMap" window (page "/space.ZoneMap"): a 3d map of one space zone.  A CuiWidget3dObjectListViewer shows the ZoneMapObject of the zone (asteroid
// fields, nebulas, hyperspace points, space stations, the player's waypoints, the group's mission critical objects and the player's ship), check boxes switch the marker kinds, a
// slider zooms, a tree lists the markers; the mouse drags, zooms (control + wheel), picks, targets and sends the ship to a marker through a context menu.
//
// Original layout (sizeof 0x144): UIEventCallback +0 | CuiMediator +4 (0x84) | MessageDispatch::Receiver +0x88 | +0x94 UIButton *exit | +0x98 showAsteroids | +0x9c showNebulas | +0xa0
// showHyperspacePoint | +0xa4 showSpaceStations | +0xa8 showWaypoints | +0xac showMissionCritical | +0xb0 showPlayerShip | +0xb4 showNames | +0xb8 UITreeView *detailTree | +0xbc UIText *zoneName
// | +0xc0 UISliderbar *zoomSlider | +0xc4 UIButton *resetView | +0xc8 CuiWidget3dObjectListViewer *viewer | +0xcc dragCursor | +0xd0 rotateCursor | +0xd4 selectCursor | +0xd8 zoomInCursor
// | +0xdc zoomOutCursor | +0xe0 MessageDispatch::Callback * | +0xe4 ZoneMapObject * | +0xe8 std::string sceneId | +0xf4 bool refreshZoneMap | +0xf5 modifyWaypoints | +0xf6
// modifyMissionCriticals | +0xf7 displayingCurrentZone | +0xf8 float elapsedTime | +0xfc Vector lookAtTarget | +0x108 Vector previousLookAtTarget | +0x114 float lerpSeconds | +0x118 float
// parametricZoomTime (0.7) | +0x11c UIPoint lastMousePoint | +0x124 TextAndLocation highlighted (wstring + Vector) | +0x13c bool textAndLocationsChanged (true) | +0x140 int
// numberOfTextAndLocations.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUISPACEZONEMAP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUISPACEZONEMAP_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "Receiver.h"
#include "UIEventCallback.h"
#include "UILowerString.h"
#include "Vector.h"
#include "ZoneMapObject.h"

#include <string>
#include <vector>

namespace MessageDispatch { class Callback; }
class CreatureObject;
class CuiWidget3dObjectListViewer;
class PlayerObject;
class UIButton;
class UICheckbox;
class UICursor;
class UIDataSourceContainer;
class UIPage;
class UISliderbar;
class UIText;
class UITreeView;
class UIWidget;

class SwgCuiSpaceZoneMap : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver
{
public:
    static const char *const MediatorName;       // "WS_SpaceZoneMap"
    static const char *const PagePath;           // "/space.ZoneMap"

    explicit SwgCuiSpaceZoneMap(UIPage &page);

    void setSceneId(const std::string &sceneId);

    virtual void update(float deltaTimeSecs);                                             // CuiMediator slot 4
    virtual void receiveMessage(const MessageDispatch::Emitter &emitter, const MessageDispatch::MessageBase &message);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);                      // UIEventCallback slot 0
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);

    void onPlayerWaypointsChanged(const PlayerObject &);                                  // a thunk of the callback registration; sets modifyWaypoints
    void onPlayerMissionCriticalsChanged(const CreatureObject &);

    // ---- the pieces the tests and the tree population use ----------------------------------------------------------------------------------------------
    // PopupItems (static initialisers)
    struct PopupItems
    {
        static const std::string target, autopilot, waypoint_create, waypoint_activate, waypoint_deactivate, waypoint_destroy, waypoint_set_name, waypoint_create_at_focus_marker, reset_camera;
    };
    // the tree item data (SwgCuiSpaceZoneMapNamespace::DataProperties, the statics)
    static NetworkId itemNetworkId(const UIDataSourceContainer *item);
    static int itemSimpleIdentifierKey(const UIDataSourceContainer *item);
    static Vector itemLocation(const UIDataSourceContainer *item);                        // "Location", CuiUtils::ParseVector
    static Unicode::String itemLocalizedName(const UIDataSourceContainer *item);
    static bool itemIsSpaceStation(const UIDataSourceContainer *item);
    static bool itemIsHyperspacePoint(const UIDataSourceContainer *item);
    static bool itemIsActiveWaypoint(const UIDataSourceContainer *item);
    static bool itemIsInactiveWaypoint(const UIDataSourceContainer *item);
    static bool itemIsActivePoiWaypoint(const UIDataSourceContainer *item);
    static bool itemIsInactivePoiWaypoint(const UIDataSourceContainer *item);
    static bool itemIsMissionCritical(const UIDataSourceContainer *item);
    // name, local text, network id, the kind flag, the simple identifier key and the location of a tree item made from a marker
    static void setItemData(UIDataSourceContainer *item, const NetworkId &networkId, const ZoneMapObject::ObjectData &data, const UILowerString &kindProperty);
    // the eleven membrane colour pairs of the ZoneMapObject from the palette ("notcolor_Zone...1" / "...2")
    static void setZoneMapMembraneCustomizationFields();
    // PaletteResetCallback: the palette changed -> the colours are read again and the next update rebuilds the map
    static void onPaletteReset();
    static bool getPaletteChangedFlag();
    static void setPaletteChangedFlag(bool changed);

    // the camera maths
    float getParametricZoomTime() const { return m_parametricZoomTime; }
    void setParametricZoomTime(float time);                                               // clamped to 0 .. 1
    float calculateZoom() const;                                                          // the zoom is (40 - 1) * time + 1
    const Vector &calculateLookAtTarget();
    void moveCamera(const Vector &direction);

    // ---- views for the tests ---------------------------------------------------------------------------------------------------------------------------
    ZoneMapObject *getZoneMapObject() const { return m_zoneMapObject; }
    const std::string &getSceneId() const { return m_sceneId; }
    bool isDisplayingCurrentZone() const { return m_displayingCurrentZone; }
    UITreeView *getDetailTree() const { return m_detailTree; }
    UIText *getZoneName() const { return m_zoneName; }
    UISliderbar *getZoomSlider() const { return m_zoomSlider; }
    CuiWidget3dObjectListViewer *getViewer() const { return m_viewer; }
    UICheckbox *getShowAsteroids() const { return m_showAsteroids; }
    UICheckbox *getShowNebulas() const { return m_showNebulas; }
    UICheckbox *getShowHyperspacePoint() const { return m_showHyperspacePoint; }
    UICheckbox *getShowSpaceStations() const { return m_showSpaceStations; }
    UICheckbox *getShowWaypoints() const { return m_showWaypoints; }
    UICheckbox *getShowMissionCritical() const { return m_showMissionCritical; }
    UICheckbox *getShowPlayerShip() const { return m_showPlayerShip; }
    UICheckbox *getShowNames() const { return m_showNames; }
    UIButton *getExitButton() const { return m_exit; }
    UIButton *getResetViewButton() const { return m_resetView; }
    const Vector &getLookAtTarget() const { return m_lookAtTarget; }
    bool getRefreshZoneMap() const { return m_refreshZoneMap; }
    bool getModifyWaypoints() const { return m_modifyWaypoints; }
    bool getModifyMissionCriticals() const { return m_modifyMissionCriticals; }
    bool getTextAndLocationsChanged() const { return m_textAndLocationsChanged; }
    const ZoneMapObject::TextAndLocation &getHighlightedNameAndLocation() const { return m_highlightedObjectNameAndLocation; }
    UICursor *getDragCursor() const { return m_dragCursor; }
    UICursor *getRotateCursor() const { return m_rotateCursor; }
    UICursor *getSelectCursor() const { return m_selectCursor; }
    UICursor *getZoomInCursor() const { return m_zoomInCursor; }
    UICursor *getZoomOutCursor() const { return m_zoomOutCursor; }

    // the marker <-> tree item mapping (also tested)
    UIDataSourceContainer *findItemFromZoneObjectData(const ZoneMapObject::ObjectData *objectData) const;
    const ZoneMapObject::ObjectData *findZoneObjectDataFromItem(const UIDataSourceContainer *item) const;
    void synchronizeSelection(const ZoneMapObject::ObjectData *objectData);
    void targetItem(const UIDataSourceContainer *item) const;
    void autopilotToItem(const UIDataSourceContainer *item) const;
    void createContextMenu(const ZoneMapObject::ObjectData *pickedObject, const UIDataSourceContainer *pickedItem);
    // the option list of createContextMenu (the first half): the item names in menu order
    static std::vector<std::string> buildContextOptions(const ZoneMapObject::ObjectData *pickedObject, const UIDataSourceContainer *pickedItem);
    void resetView();
    void pickTargetToLookAt(Object *target, bool setFocusTo);
    void populateZoneMap(bool reset);
    void populateSpaceStationTree();
    void populateHyperspacePointTree();
    void populateActiveWaypointTree();
    void populateInactiveWaypointTree();
    void populateActivePoiWaypointTree();
    void populateInactivePoiWaypointTree();
    void populateMissionCriticalTree();
    void populateNamesInViewer();

protected:
    virtual ~SwgCuiSpaceZoneMap();
    virtual void performActivate();              // CuiMediator slot 9
    virtual void performDeactivate();            // CuiMediator slot 10

private:
    SwgCuiSpaceZoneMap();
    SwgCuiSpaceZoneMap(const SwgCuiSpaceZoneMap &);
    SwgCuiSpaceZoneMap &operator=(const SwgCuiSpaceZoneMap &);

    void populateCategory(const char *categoryName, const char *titleId, const ZoneMapObject::StaticZoneObjects *statics, const ZoneMapObject::DynamicZoneObjects *dynamics,
                          const char *kindPropertyName);

    UIButton *m_exit;                             // +0x94
    UICheckbox *m_showAsteroids;                  // +0x98
    UICheckbox *m_showNebulas;                    // +0x9c
    UICheckbox *m_showHyperspacePoint;            // +0xa0
    UICheckbox *m_showSpaceStations;              // +0xa4
    UICheckbox *m_showWaypoints;                  // +0xa8
    UICheckbox *m_showMissionCritical;            // +0xac
    UICheckbox *m_showPlayerShip;                 // +0xb0
    UICheckbox *m_showNames;                      // +0xb4
    UITreeView *m_detailTree;                     // +0xb8
    UIText *m_zoneName;                           // +0xbc
    UISliderbar *m_zoomSlider;                    // +0xc0
    UIButton *m_resetView;                        // +0xc4
    CuiWidget3dObjectListViewer *m_viewer;        // +0xc8
    UICursor *m_dragCursor;                       // +0xcc  "/styles.cursors.zonemap_move"
    UICursor *m_rotateCursor;                     // +0xd0  "/styles.cursors.zonemap_rotate"
    UICursor *m_selectCursor;                     // +0xd4  "/styles.cursors.zonemap_select"
    UICursor *m_zoomInCursor;                     // +0xd8  "/styles.cursors.zonemap_zoomin"
    UICursor *m_zoomOutCursor;                    // +0xdc  "/styles.cursors.zonemap_zoomout"
    MessageDispatch::Callback *m_callback;        // +0xe0
    ZoneMapObject *m_zoneMapObject;               // +0xe4
    std::string m_sceneId;                        // +0xe8
    bool m_refreshZoneMap;                        // +0xf4
    bool m_modifyWaypoints;                       // +0xf5
    bool m_modifyMissionCriticals;                // +0xf6
    bool m_displayingCurrentZone;                 // +0xf7
    float m_elapsedTime;                          // +0xf8
    Vector m_lookAtTarget;                        // +0xfc
    Vector m_previousLookAtTarget;                // +0x108
    float m_lerpPreviousLookAtTargetToLookAtTargetSeconds;   // +0x114
    float m_parametricZoomTime;                   // +0x118
    UIPoint m_lastMousePoint;                     // +0x11c
    ZoneMapObject::TextAndLocation m_highlightedObjectNameAndLocation;   // +0x124
    bool m_textAndLocationsChanged;               // +0x13c
    int m_numberOfTextAndLocations;               // +0x140
};

#endif
