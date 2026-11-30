// SwgCuiSpaceZoneMap.cpp -- see SwgCuiSpaceZoneMap.h.
#include "SwgCuiSpaceZoneMap.h"

#include "Callback.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CreatureObject.h"
#include "CuiInventoryManager.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiPoiManager.h"
#include "CuiPreferences.h"
#include "CuiRadialMenuManager.h"
#include "CuiUtils.h"
#include "CuiWidget3dObjectListViewer.h"
#include "Fatal.h"
#include "Game.h"
#include "Message.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerShipController.h"
#include "RenderWorld.h"
#include "Shapes3d.h"
#include "ShipObject.h"
#include "StringId.h"
#include "SwgCuiDatapadMessages.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UICursor.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPalette.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITreeView.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <initializer_list>
#include <list>
#include <map>

// the out-of-line definitions below name the class through this alias
using ZoneMap = SwgCuiSpaceZoneMap;

char const *const ZoneMap::MediatorName = "WS_SpaceZoneMap";
char const *const ZoneMap::PagePath = "/space.ZoneMap";

// the popup item names: std::string statics, each with its static initialiser
std::string const ZoneMap::PopupItems::target("target");
std::string const ZoneMap::PopupItems::autopilot("autopilot");
std::string const ZoneMap::PopupItems::waypoint_create("waypoint_create");
std::string const ZoneMap::PopupItems::waypoint_activate("waypoint_activate");
std::string const ZoneMap::PopupItems::waypoint_deactivate("waypoint_deactivate");
std::string const ZoneMap::PopupItems::waypoint_destroy("waypoint_destroy");
std::string const ZoneMap::PopupItems::waypoint_set_name("waypoint_set_name");
std::string const ZoneMap::PopupItems::waypoint_create_at_focus_marker("waypoint_create_at_focus_marker");
std::string const ZoneMap::PopupItems::reset_camera("reset_camera");

namespace
{
    using Marker = ZoneMapObject::ObjectData;
    using Viewer = CuiWidget3dObjectListViewer;

    // the data properties of a tree item (UILowerString statics; LocalText and IsLabel belong to the tree view / popup menu)
    UILowerString const cs_keyNetworkId("NetworkID");
    UILowerString const cs_keySimpleId("SimpleIdentifierKey");
    UILowerString const cs_keyLocation("Location");
    UILowerString const cs_keySpaceStation("IsSpaceStation");
    UILowerString const cs_keyHyperspacePoint("IsHyperspacePoint");
    UILowerString const cs_keyActiveWaypoint("IsActiveWaypoint");
    UILowerString const cs_keyInactiveWaypoint("IsInactiveWaypoint");
    UILowerString const cs_keyActivePoiWaypoint("IsActivePoiWaypoint");
    UILowerString const cs_keyInactivePoiWaypoint("IsInactivePoiWaypoint");
    UILowerString const cs_keyMissionCritical("IsMissionCritical");
    UILowerString const cs_keyLocalText("LocalText");
    UILowerString const cs_keyIsLabel("IsLabel");

    // the category nodes of the detail tree
    char const *const cs_nodeSpaceStations = "spaceStations";
    char const *const cs_nodeHyperspacePoints = "hyperspacePoints";
    char const *const cs_nodeActiveWaypoints = "activeWaypoints";
    char const *const cs_nodeInactiveWaypoints = "inactiveWaypoints";
    char const *const cs_nodeActivePoiWaypoints = "ActivePoiWaypoints";
    char const *const cs_nodeInactivePoiWaypoints = "InactivePoiWaypoints";
    char const *const cs_nodeMissionCritical = "missionCritical";

    // the zone map limits and steps
    float const cs_criticalPollSeconds = 15.0f;
    float const cs_zoomFar = 40.0f;
    float const cs_zoomNear = 1.0f;
    float const cs_moveStep = 1.0f;
    float const cs_wheelStep = 0.2f;
    float const cs_startZoom = 0.7f;              // 0x3f333333 (constructor)
    float const cs_resetZoom = 0.25f;

    // the receiver of the "palette changed" callback (vtable: constructor, destructor
    // performCallback); the map must be rebuilt for new colours
    class PaletteWatcher : public CallbackReceiver
    {
    public:
        void performCallback() override { ZoneMap::onPaletteReset(); }
    };
    PaletteWatcher *s_paletteWatcher = nullptr;
    bool s_rebuildForPalette = false;

    void showCursor(UIWidget &widget, UICursor *cursor)
    {
        widget.SetCursor(cursor);
    }

    // UIWidget::FindPopupStyle: the first popup style up the parent chain
    UIPopupMenuStyle *popupStyleFor(UIWidget const &start)
    {
        for (UIWidget const *widget = &start; widget != nullptr; widget = widget->GetParentWidget())
        {
            if (UIBaseObject *const style = widget->GetPopupStyle())
                return static_cast<UIPopupMenuStyle *>(style);
        }
        return nullptr;
    }

    // the controller of the player's piloted ship (dynamic_cast of the ship's +0x2c controller)
    PlayerShipController *pilotController()
    {
        ShipObject *const ship = ShipObject::getPlayerPilotedShip();
        return (ship != nullptr) ? dynamic_cast<PlayerShipController *>(ship->getController()) : nullptr;
    }

    // autopilot follows the ship of the id
    void followShip(NetworkId const &shipId)
    {
        PlayerShipController *const controller = pilotController();
        if (controller == nullptr)
            return;
        Object *const found = NetworkIdManager::getObjectById(shipId);
        ClientObject *const client = (found != nullptr) ? found->asClientObject() : nullptr;   // vtable +0x40
        if (ShipObject *const leader = (client != nullptr) ? client->asShipObject() : nullptr)   // vtable +0x74
            controller->engageAutopilotFollow(*leader);
    }

    // autopilot to a point
    void flyTo(Vector const &destination)
    {
        if (PlayerShipController *const controller = pilotController())
            controller->engageAutopilotToLocation(destination);
    }

    // the player's look at target (Game::getPlayer, vtable +0x44 / +0x60)
    void lookAt(NetworkId const &targetId)
    {
        Object *const player = Game::getPlayer();
        ClientObject *const client = (player != nullptr) ? player->asClientObject() : nullptr;
        if (CreatureObject *const creature = (client != nullptr) ? client->asCreatureObject() : nullptr)
            creature->setLookAtTarget(CachedNetworkId(targetId));
    }

    // a missing flag reads as false
    bool flagOf(UIDataSourceContainer const *item, UILowerString const &key)
    {
        bool flag = false;
        if (!item->GetPropertyBoolean(key, flag))
            return false;
        return flag;
    }

    // the marker under a screen point: the viewer's pick ray in zone space (rotateTranslate_w2o), its direction normalized, then
    // the zone's closest hit; null when there is no zone, no ray or no direction
    Marker const *markerAt(Viewer &viewer, ZoneMapObject *zone, UIPoint const &screen)
    {
        if (zone == nullptr)
            return nullptr;
        Vector rayStart_w(0.0f, 0.0f, 0.0f);
        Vector rayEnd_w(0.0f, 0.0f, 0.0f);
        if (!viewer.computePickRay(screen, rayStart_w, rayEnd_w))
            return nullptr;
        Vector const rayStart_o(zone->rotateTranslate_w2o(rayStart_w));
        Vector const rayEnd_o(zone->rotateTranslate_w2o(rayEnd_w));
        Vector along_o(rayEnd_o - rayStart_o);
        if (!along_o.normalize())
            return nullptr;
        return zone->closestIntersectedObject(Ray3d(rayStart_o, along_o));
    }

    // the request of a new waypoint at a zone space point, named after the zone (planet_n:<scene>)
    void requestWaypointAt(ZoneMapObject &zone, Vector const &inZone)
    {
        Vector const inWorld(zone.zoneLocationToWorldLocation(inZone));
        StringId const zoneName("planet_n", Game::getNonInstanceSceneId(zone.getSceneId()));
        ClientWaypointObject::requestWaypoint(zoneName.localize(), inWorld);
    }

    // a tree item for a marker
    UIDataSourceContainer *newItem(NetworkId const &id, Marker const &marker, UILowerString const &kind)
    {
        UIDataSourceContainer *const item = new UIDataSourceContainer;
        ZoneMap::setItemData(item, id, marker, kind);
        return item;
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ item data

NetworkId ZoneMap::itemNetworkId(UIDataSourceContainer const *item)
{
    std::string text;
    item->GetPropertyNarrow(cs_keyNetworkId, text);
    return NetworkId(text);
}

int ZoneMap::itemSimpleIdentifierKey(UIDataSourceContainer const *item)
{
    int key = 0;
    item->GetPropertyInteger(cs_keySimpleId, key);
    return key;
}

// the "Location" text through CuiUtils::ParseVector
Vector ZoneMap::itemLocation(UIDataSourceContainer const *item)
{
    UIString text;
    item->GetProperty(cs_keyLocation, text);
    CuiUtils::Vector3 parsed = { 0.0f, 0.0f, 0.0f };
    CuiUtils::ParseVector(Unicode::String(text.begin(), text.end()), parsed);
    return Vector(parsed.x, parsed.y, parsed.z);
}

Unicode::String ZoneMap::itemLocalizedName(UIDataSourceContainer const *item)
{
    UIString text;
    item->GetProperty(cs_keyLocalText, text);
    return Unicode::String(text.begin(), text.end());
}

bool ZoneMap::itemIsSpaceStation(UIDataSourceContainer const *item) { return flagOf(item, cs_keySpaceStation); }
bool ZoneMap::itemIsHyperspacePoint(UIDataSourceContainer const *item) { return flagOf(item, cs_keyHyperspacePoint); }
bool ZoneMap::itemIsActiveWaypoint(UIDataSourceContainer const *item) { return flagOf(item, cs_keyActiveWaypoint); }
bool ZoneMap::itemIsInactiveWaypoint(UIDataSourceContainer const *item) { return flagOf(item, cs_keyInactiveWaypoint); }
bool ZoneMap::itemIsActivePoiWaypoint(UIDataSourceContainer const *item) { return flagOf(item, cs_keyActivePoiWaypoint); }
bool ZoneMap::itemIsInactivePoiWaypoint(UIDataSourceContainer const *item) { return flagOf(item, cs_keyInactivePoiWaypoint); }
bool ZoneMap::itemIsMissionCritical(UIDataSourceContainer const *item) { return flagOf(item, cs_keyMissionCritical); }

// the marker's name (as the item name and its LocalText), its network id as text, the kind flag, its simple
// key and its position as "x y z" (CuiUtils::FormatVector)
void ZoneMap::setItemData(UIDataSourceContainer *item, NetworkId const &id, Marker const &marker, UILowerString const &kind)
{
    Vector const where(marker.getTransform_w().getPosition_p());
    CuiUtils::Vector3 const asTriple = { where.x, where.y, where.z };
    Unicode::String whereText;
    CuiUtils::FormatVector(whereText, asTriple);

    Unicode::String const &name = marker.getLocalizedName();
    item->SetName(Unicode::wideToNarrow(name));
    item->SetProperty(cs_keyLocalText, UIString(name.begin(), name.end()));   // vtable +0x2c
    item->SetPropertyNarrow(cs_keyNetworkId, id.getValueString());
    item->SetPropertyBoolean(kind, true);
    item->SetPropertyInteger(cs_keySimpleId, marker.getSimpleIdentifierKey());
    item->SetProperty(cs_keyLocation, UIString(whereText.begin(), whereText.end()));
}

// the palette's integer pairs "notcolor_Zone<kind>1" / "...2" for the eleven marker kinds, in the order of the setters ..
// A missing property leaves the previous kind's value in place (the two locals are shared).
void ZoneMap::setZoneMapMembraneCustomizationFields()
{
    UIPalette const *const palette = UIPalette::GetDefaultPalette();
    if (palette == nullptr)
        return;

    struct ColourPair
    {
        char const *firstName;
        char const *secondName;
        void (*store)(int, int);
    };
    static ColourPair const pairs[] = {
        { "notcolor_ZoneDefault1", "notcolor_ZoneDefault2", &ZoneMapObject::setDefaultMembraneCustomizationFields },
        { "notcolor_ZoneShip1", "notcolor_ZoneShip2", &ZoneMapObject::setShipMembraneCustomizationFields },
        { "notcolor_ZoneSelect1", "notcolor_ZoneSelect2", &ZoneMapObject::setSelectMembraneCustomizationFields },
        { "notcolor_ZoneWaypointActive1", "notcolor_ZoneWaypointActive2", &ZoneMapObject::setActiveWaypointMembraneCustomizationFields },
        { "notcolor_ZoneWaypointInactive1", "notcolor_ZoneWaypointInactive2", &ZoneMapObject::setInactiveWaypointMembraneCustomizationFields },
        { "notcolor_ZoneWaypointPoiActive1", "notcolor_ZoneWaypointPoiActive2", &ZoneMapObject::setActivePoiWaypointMembraneCustomizationFields },
        { "notcolor_ZoneWaypointPoiInactive1", "notcolor_ZoneWaypointPoiInactive2", &ZoneMapObject::setInactivePoiWaypointMembraneCustomizationFields },
        { "notcolor_ZoneMissionCritical1", "notcolor_ZoneMissionCritical2", &ZoneMapObject::setMissionCriticalMembraneCustomizationFields },
        { "notcolor_ZoneSpaceStation1", "notcolor_ZoneSpaceStation2", &ZoneMapObject::setSpaceStationMembraneCustomizationFields },
        { "notcolor_ZoneHyperspace1", "notcolor_ZoneHyperspace2", &ZoneMapObject::setHyperspaceMembraneCustomizationFields },
        { "notcolor_ZoneAsteroid1", "notcolor_ZoneAsteroid2", &ZoneMapObject::setAsteroidMembraneCustomizationFields },
    };

    int inner = 0;
    int outer = 0;
    for (ColourPair const &pair : pairs)
    {
        palette->GetPropertyInteger(UILowerString(pair.firstName), inner);
        palette->GetPropertyInteger(UILowerString(pair.secondName), outer);
        pair.store(inner, outer);
    }
}

void ZoneMap::onPaletteReset()
{
    setZoneMapMembraneCustomizationFields();
    s_rebuildForPalette = true;
}

bool ZoneMap::getPaletteChangedFlag() { return s_rebuildForPalette; }
void ZoneMap::setPaletteChangedFlag(bool changed) { s_rebuildForPalette = changed; }

// ------------------------------------------------------------------------------------------------------------------------------------------------ construction

ZoneMap::SwgCuiSpaceZoneMap(UIPage &mapPage)
    : CuiMediator("SwgCuiSpaceZoneMap", mapPage),
      UIEventCallback(),
      MessageDispatch::Receiver(),
      m_exit(nullptr),
      m_showAsteroids(nullptr),
      m_showNebulas(nullptr),
      m_showHyperspacePoint(nullptr),
      m_showSpaceStations(nullptr),
      m_showWaypoints(nullptr),
      m_showMissionCritical(nullptr),
      m_showPlayerShip(nullptr),
      m_showNames(nullptr),
      m_detailTree(nullptr),
      m_zoneName(nullptr),
      m_zoomSlider(nullptr),
      m_resetView(nullptr),
      m_viewer(nullptr),
      m_dragCursor(nullptr),
      m_rotateCursor(nullptr),
      m_selectCursor(nullptr),
      m_zoomInCursor(nullptr),
      m_zoomOutCursor(nullptr),
      m_callback(new MessageDispatch::Callback),
      m_zoneMapObject(nullptr),
      m_sceneId(),
      m_refreshZoneMap(false),
      m_modifyWaypoints(false),
      m_modifyMissionCriticals(false),
      m_displayingCurrentZone(false),
      m_elapsedTime(0.0f),
      m_lookAtTarget(0.0f, 0.0f, 0.0f),
      m_previousLookAtTarget(0.0f, 0.0f, 0.0f),
      m_lerpPreviousLookAtTargetToLookAtTargetSeconds(0.0f),
      m_parametricZoomTime(cs_startZoom),
      m_lastMousePoint(0, 0),
      m_highlightedObjectNameAndLocation(),
      m_textAndLocationsChanged(true),
      m_numberOfTextAndLocations(0)
{
    getCodeDataObject(TUIButton, m_exit, "exit", false);
    // the check boxes (type 0xf), in the original's lookup order
    struct Toggle
    {
        UICheckbox *&box;
        char const *name;
    };
    Toggle const toggles[] = {
        { m_showAsteroids, "showAsteroids" },   { m_showHyperspacePoint, "showHyperspacePoint" }, { m_showNebulas, "showNebulas" },
        { m_showSpaceStations, "showSpaceStations" }, { m_showWaypoints, "showWaypoints" }, { m_showMissionCritical, "showMissionCritical" },
        { m_showPlayerShip, "showPlayerShip" }, { m_showNames, "showNames" },
    };
    for (Toggle const &toggle : toggles)
        getCodeDataObject(TUICheckbox, toggle.box, toggle.name, false);
    getCodeDataObject(TUITreeView, m_detailTree, "detailTree", false);   // type 0x25
    getCodeDataObject(TUIText, m_zoneName, "zoneName", false);           // type 0x23
    getCodeDataObject(TUISliderbar, m_zoomSlider, "zoomSlider", false);  // type 0x1e
    getCodeDataObject(TUIButton, m_resetView, "resetView", false);

    // the 3d viewer must be a CuiWidget3dObjectListViewer (type 0xb, and the inline Fatal)
    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "viewer", false);
    m_viewer = dynamic_cast<Viewer *>(viewerWidget);
    if (m_viewer == nullptr)
        Fatal("Unable to find CodeData object '%s' from '%s'", "viewer", "SwgCuiSpaceZoneMap");
    Viewer &view = *m_viewer;
    view.setDragNeedsControl(true);
    view.SetContextCapable(true, true);
    view.SetSelectable(true);             // vtable +0xac
    view.SetProperty(Viewer::PropertyName::RenderObjectEffects, UIString(u"true"));   // viewer +0x25c := 1

    // the five map cursors from the root page (dynamic_cast)
    UIPage *const root = UIManager::gUIManager().GetRootPage();
    auto cursorAt = [root](char const *path) -> UICursor *
    {
        return (root != nullptr) ? dynamic_cast<UICursor *>(root->GetObjectFromPath(path, TUICursor)) : nullptr;
    };
    m_dragCursor = cursorAt("/styles.cursors.zonemap_move");
    m_rotateCursor = cursorAt("/styles.cursors.zonemap_rotate");
    m_selectCursor = cursorAt("/styles.cursors.zonemap_select");
    m_zoomInCursor = cursorAt("/styles.cursors.zonemap_zoomin");
    m_zoomOutCursor = cursorAt("/styles.cursors.zonemap_zoomout");

    // registration in the original's order
    for (UIBaseObject *const control : { static_cast<UIBaseObject *>(m_exit), static_cast<UIBaseObject *>(m_showAsteroids),
                                         static_cast<UIBaseObject *>(m_showHyperspacePoint), static_cast<UIBaseObject *>(m_showNebulas),
                                         static_cast<UIBaseObject *>(m_showSpaceStations), static_cast<UIBaseObject *>(m_showWaypoints),
                                         static_cast<UIBaseObject *>(m_showMissionCritical), static_cast<UIBaseObject *>(m_showPlayerShip),
                                         static_cast<UIBaseObject *>(m_showNames), static_cast<UIBaseObject *>(m_detailTree),
                                         static_cast<UIBaseObject *>(m_resetView), static_cast<UIBaseObject *>(m_viewer) })
        registerMediatorObject(*control, true);
    m_detailTree->SetContextCapable(true, true);

    // states |= 4 and |= 0x4000
    for (MediatorStates state : { MS_closeable, MS_closeDeactivates })
    {
        if (!hasState(state))
            setState(state);
    }

    setZoneMapMembraneCustomizationFields();
    if (s_paletteWatcher == nullptr)
    {
        s_paletteWatcher = new PaletteWatcher;
        CuiPreferences::getPaletteChangedCallback().attachReceiver(*s_paletteWatcher);
    }
}

// the callback and the zone object (+0xe0 / +0xe4) through their virtual destructors, then the palette watcher
ZoneMap::~SwgCuiSpaceZoneMap()
{
    m_exit = nullptr;
    m_showAsteroids = m_showNebulas = m_showHyperspacePoint = m_showSpaceStations = nullptr;
    m_showWaypoints = m_showMissionCritical = m_showPlayerShip = m_showNames = nullptr;
    m_detailTree = nullptr;
    m_zoneName = nullptr;
    m_zoomSlider = nullptr;
    m_resetView = nullptr;
    m_viewer = nullptr;

    delete m_callback;
    m_callback = nullptr;
    delete m_zoneMapObject;
    m_zoneMapObject = nullptr;

    if (s_paletteWatcher != nullptr)
    {
        CuiPreferences::getPaletteChangedCallback().detachReceiver(*s_paletteWatcher);
        delete s_paletteWatcher;
        s_paletteWatcher = nullptr;
    }
}

// a new scene marks the map for a rebuild (+0xf4)
void ZoneMap::setSceneId(std::string const &scene)
{
    if (scene == m_sceneId)
        return;
    m_sceneId = scene;
    m_refreshZoneMap = true;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ activation

void ZoneMap::performActivate()
{
    CuiPoiManager::getData();
    CuiMediator::performActivate();
    CuiManager::requestPointer(true);
    m_viewer->setPaused(false);
    setIsUpdating(true);
    m_callback->connect(*this, &ZoneMap::onPlayerWaypointsChanged, static_cast<SwgCuiDatapadMessages::WaypointsChanged *>(nullptr));
    m_callback->connect(*this, &ZoneMap::onPlayerMissionCriticalsChanged, static_cast<CreatureObject::Messages::GroupMissionCriticalObjectsChanged *>(nullptr));
    m_zoomSlider->AddCallback(this);
    m_modifyWaypoints = true;
    m_modifyMissionCriticals = true;
    connectToMessage(CuiIoWin::Messages::CONTROL_KEY_DOWN);
    connectToMessage(CuiIoWin::Messages::CONTROL_KEY_UP);
    setIsUpdating(true);
    m_refreshZoneMap = true;
}

// the zone object is dropped (+0xe4, virtual destructor)
void ZoneMap::performDeactivate()
{
    CuiMediator::performDeactivate();
    CuiManager::requestPointer(false);
    showCursor(*m_viewer, nullptr);
    m_viewer->setPaused(true);
    setIsUpdating(false);
    m_callback->disconnect(*this, &ZoneMap::onPlayerWaypointsChanged, static_cast<SwgCuiDatapadMessages::WaypointsChanged *>(nullptr));
    m_callback->disconnect(*this, &ZoneMap::onPlayerMissionCriticalsChanged, static_cast<CreatureObject::Messages::GroupMissionCriticalObjectsChanged *>(nullptr));
    m_zoomSlider->RemoveCallback(this);
    disconnectFromMessage(CuiIoWin::Messages::CONTROL_KEY_DOWN);
    disconnectFromMessage(CuiIoWin::Messages::CONTROL_KEY_UP);
    setIsUpdating(false);
    ZoneMapObject *const zone = m_zoneMapObject;
    m_zoneMapObject = nullptr;
    delete zone;
}

void ZoneMap::onPlayerWaypointsChanged(PlayerObject const &) { m_modifyWaypoints = true; }
void ZoneMap::onPlayerMissionCriticalsChanged(CreatureObject const &) { m_modifyMissionCriticals = true; }

// ------------------------------------------------------------------------------------------------------------------------------------------------ the control key

// control pressed shows the rotate cursor (unless a zoom cursor is up, GetMouseCursor vtable +0x94); control released shows the select cursor over
// a marker and the drag cursor elsewhere
void ZoneMap::receiveMessage(MessageDispatch::Emitter const &, MessageDispatch::MessageBase const &event)
{
    if (event.isType(CuiIoWin::Messages::CONTROL_KEY_DOWN))
    {
        UICursor *const shown = m_viewer->GetMouseCursor();
        if (shown != m_zoomInCursor && m_viewer->GetMouseCursor() != m_zoomOutCursor)
            showCursor(*m_viewer, m_rotateCursor);
    }
    if (!event.isType(CuiIoWin::Messages::CONTROL_KEY_UP) || m_viewer == nullptr)
        return;
    Marker const *const under = markerAt(*m_viewer, m_zoneMapObject, m_lastMousePoint);
    showCursor(*m_viewer, (under != nullptr) ? m_selectCursor : m_dragCursor);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the per frame update

void ZoneMap::update(float elapsed)
{
    if (m_refreshZoneMap || s_rebuildForPalette)
    {
        // a palette rebuild keeps the camera (gets == 0)
        populateZoneMap(!s_rebuildForPalette);
        populateSpaceStationTree();
        populateHyperspacePointTree();
        populateActiveWaypointTree();
        populateInactiveWaypointTree();
        populateActivePoiWaypointTree();
        populateInactivePoiWaypointTree();
        populateMissionCriticalTree();
        m_refreshZoneMap = false;
        s_rebuildForPalette = false;
    }
    ZoneMapObject *const zone = m_zoneMapObject;
    if (zone == nullptr)
        return;

    m_lerpPreviousLookAtTargetToLookAtTargetSeconds = elapsed + m_lerpPreviousLookAtTargetToLookAtTargetSeconds;

    if (m_modifyWaypoints)
    {
        m_modifyWaypoints = false;
        ZoneMapObject::modifyWaypoints(zone);
        populateActiveWaypointTree();
        populateInactiveWaypointTree();
        populateActivePoiWaypointTree();
        populateInactivePoiWaypointTree();
    }

    // the mission critical markers only exist for the zone the player is in; their positions are polled every 15 s
    if (m_displayingCurrentZone)
    {
        if (m_modifyMissionCriticals)
        {
            m_modifyMissionCriticals = false;
            ZoneMapObject::modifyMissionCriticals(zone);
            populateMissionCriticalTree();
        }
        m_elapsedTime = elapsed + m_elapsedTime;
        if (m_elapsedTime > cs_criticalPollSeconds)
        {
            ZoneMapObject::updateMissionCriticalLocations(zone);
            m_elapsedTime = 0.0f;
        }
    }

    populateNamesInViewer();

    // fld zoom; fmul 100.0f; fadd 0.5f; __ftol; the slider is set only when it shows something else
    if (m_zoomSlider != nullptr)
    {
        float const percent = getParametricZoomTime() * 100.0f;
        long const wanted = static_cast<long>(percent + 0.5f);
        if (m_zoomSlider->GetValue() != wanted)
            m_zoomSlider->SetValue(wanted, false);
    }

    if (m_viewer != nullptr)
    {
        Vector const focus(calculateLookAtTarget());
        zone->setLookAtTargetLocationInZoneSpace(focus);
        m_viewer->setCameraLookAt(focus, false);
        m_viewer->setFitDistanceFactor(calculateZoom());
        m_viewer->setRotateSpeed(0.0f);
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ zoom and camera

// clamped to 0 .. 1
void ZoneMap::setParametricZoomTime(float time)
{
    float clamped = time;
    if (time < 0.0f)
        clamped = 0.0f;
    else if (time > 1.0f)
        clamped = 1.0f;
    m_parametricZoomTime = clamped;
}

// the zoom of the parametric time: (40 - 1) * time + 1
float ZoneMap::calculateZoom() const
{
    return (cs_zoomFar - cs_zoomNear) * m_parametricZoomTime + cs_zoomNear;
}

// while the camera follows a highlighted marker the target moves from the previous one to the marker's zone position
// over one second (the lerp time clamped to 0 .. 1)
Vector const &ZoneMap::calculateLookAtTarget()
{
    if (m_zoneMapObject == nullptr || !m_zoneMapObject->isFocusedOnHighLightedTarget())
        return m_lookAtTarget;

    float blend = 0.0f;
    float const since = m_lerpPreviousLookAtTargetToLookAtTargetSeconds;
    if (since >= 0.0f)
        blend = (since <= 1.0f) ? since : 1.0f;

    Vector const goal(m_zoneMapObject->getHighLightedTargetLocationInZoneSpace());
    Vector const &from = m_previousLookAtTarget;
    m_lookAtTarget.x = (goal.x - from.x) * blend + from.x;
    m_lookAtTarget.y = (goal.y - from.y) * blend + from.y;
    m_lookAtTarget.z = (goal.z - from.z) * blend + from.z;
    return m_lookAtTarget;
}

// one step along the direction, kept only inside the zone; the focus marker is shown
void ZoneMap::moveCamera(Vector const &direction)
{
    ZoneMapObject *const zone = m_zoneMapObject;
    if (zone == nullptr)
        return;
    zone->showLookAtFocus(true);
    Vector const next(direction.x * cs_moveStep + m_lookAtTarget.x, direction.y * cs_moveStep + m_lookAtTarget.y, direction.z * cs_moveStep + m_lookAtTarget.z);
    if (zone->isPointInZone(next))
        m_lookAtTarget = next;
}

void ZoneMap::resetView()
{
    if (m_zoneMapObject == nullptr)
        return;
    pickTargetToLookAt(nullptr, true);
    m_zoneMapObject->showLookAtFocus(false);
    setParametricZoomTime(cs_resetZoom);
}

// highlights the marker; the focus marker shows only without one; the current target becomes the start of the lerp, which restarts when
// the camera is to focus on it
void ZoneMap::pickTargetToLookAt(Object *target, bool setFocusTo)
{
    ZoneMapObject *const zone = m_zoneMapObject;
    if (zone == nullptr)
        return;
    zone->highlightTarget(target, setFocusTo);
    zone->showLookAtFocus(target == nullptr);
    m_previousLookAtTarget = m_lookAtTarget;   // +0x108 := +0xfc
    if (setFocusTo)
        m_lerpPreviousLookAtTargetToLookAtTargetSeconds = 0.0f;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ events

void ZoneMap::OnButtonPressed(UIWidget *widget)
{
    if (widget == m_exit)
        closeThroughWorkspace();
    else if (widget == m_resetView)
        resetView();
}

namespace
{
    // the marker kinds the check boxes switch (test them in this order); null for the names box
    void (ZoneMapObject::*kindSwitchFor(int index))(bool)
    {
        switch (index)
        {
        case 0: return &ZoneMapObject::showAsteroid;
        case 1: return &ZoneMapObject::showNebula;
        case 2: return &ZoneMapObject::showHyperspacePoint;
        case 3: return &ZoneMapObject::showSpaceStations;
        case 4: return &ZoneMapObject::showWaypoint;
        case 5: return &ZoneMapObject::showMissionCritical;
        case 6: return &ZoneMapObject::showPlayerShip;
        default: return nullptr;
        }
    }
}

// a box set or cleared: the box's marker kind is shown or hidden on an existing zone object; the names box asks for a new name layout (+0x13c)
void ZoneMap::OnCheckboxSet(UIWidget *widget)
{
    UICheckbox *const boxes[] = { m_showAsteroids, m_showNebulas, m_showHyperspacePoint, m_showSpaceStations, m_showWaypoints, m_showMissionCritical, m_showPlayerShip };
    for (int index = 0; index < 7; ++index)
    {
        if (widget == boxes[index] && m_zoneMapObject != nullptr)
        {
            (m_zoneMapObject->*kindSwitchFor(index))(true);
            return;
        }
    }
    if (widget == m_showNames)
        m_textAndLocationsChanged = true;
}

void ZoneMap::OnCheckboxUnset(UIWidget *widget)
{
    UICheckbox *const boxes[] = { m_showAsteroids, m_showNebulas, m_showHyperspacePoint, m_showSpaceStations, m_showWaypoints, m_showMissionCritical, m_showPlayerShip };
    for (int index = 0; index < 7; ++index)
    {
        if (widget == boxes[index] && m_zoneMapObject != nullptr)
        {
            (m_zoneMapObject->*kindSwitchFor(index))(false);
            return;
        }
    }
    if (widget == m_showNames)
        m_textAndLocationsChanged = true;
}

// fild value; fmul 0.01f
void ZoneMap::OnSliderbarChanged(UIWidget *widget)
{
    if (widget != m_zoomSlider || m_zoomSlider == nullptr)
        return;
    setParametricZoomTime(static_cast<float>(m_zoomSlider->GetValue()) * 0.01f);
}

bool ZoneMap::OnMessage(UIWidget *widget, UIMessage const &event)
{
    // the original leaves before it remembers the mouse point
    if (m_zoneMapObject == nullptr)
        return true;

    if (widget == m_viewer && m_viewer != nullptr)
    {
        Viewer &view = *m_viewer;
        Marker const *const under = markerAt(view, m_zoneMapObject, event.MouseCoords);

        bool select = false;
        bool focus = false;
        bool menu = false;
        if (event.Type == UIMessage::MouseExit)
            showCursor(view, nullptr);

        if (event.Type == UIMessage::MouseMove)
        {
            if (event.Modifiers.isControlDown())
            {
                showCursor(view, (under != nullptr) ? m_selectCursor : m_rotateCursor);
            }
            else
            {
                showCursor(view, (under != nullptr) ? m_selectCursor : m_dragCursor);
                if (event.Modifiers.LeftMouseDown)
                {
                    // dragging slides the camera in the screen plane: right = forward x world up, up = forward x right (the viewer's forward
                    // world up); every product and sum in the machine code's order
                    int const pulledX = m_lastMousePoint.x - event.MouseCoords.x;
                    int const pulledY = m_lastMousePoint.y - event.MouseCoords.y;
                    Vector const k(view.getCameraForward());
                    Vector const worldUp(0.0f, 1.0f, 0.0f);
                    Vector const side(k.y * worldUp.z - k.z * worldUp.y, k.z * worldUp.x - k.x * worldUp.z, k.x * worldUp.y - k.y * worldUp.x);
                    float const alongUp = static_cast<float>(pulledY);
                    Vector const screenUp(k.y * side.z - k.z * side.y, k.z * side.x - k.x * side.z, k.x * side.y - k.y * side.x);
                    float const alongSide = static_cast<float>(-pulledX);
                    Vector step(screenUp.x * alongUp + side.x * alongSide, screenUp.y * alongUp + side.y * alongSide, screenUp.z * alongUp + side.z * alongSide);
                    if (step.normalize())
                        moveCamera(step);
                }
            }
        }
        else if (event.Type == UIMessage::MouseWheel && event.Modifiers.isControlDown())
        {
            // fild; fmul 0.2f; fchs; faddp
            float const notches = static_cast<float>(static_cast<int>(event.Data));
            showCursor(view, (notches <= 0.0f) ? m_zoomOutCursor : m_zoomInCursor);
            setParametricZoomTime(getParametricZoomTime() + -(notches * cs_wheelStep));
        }
        else if (event.Type == UIMessage::LeftMouseDown)
        {
            select = true;
        }
        else if (event.Type == UIMessage::LeftMouseDoubleClick)
        {
            select = true;
            focus = true;
        }
        else if (event.Type == UIMessage::ContextRequest)
        {
            select = true;
            menu = true;
        }

        UIDataSourceContainer *treeItem = nullptr;
        if (select && under != nullptr)
        {
            pickTargetToLookAt(under->getObject(), focus);
            synchronizeSelection(under);
            if (menu)
                treeItem = findItemFromZoneObjectData(under);
        }
        if (menu)
            createContextMenu(under, treeItem);
    }

    if (widget == m_detailTree && m_detailTree != nullptr)
    {
        // the selected row is acted on like a picked marker
        UIDataSourceContainer *const row = m_detailTree->GetDataSourceContainerAtRow(static_cast<int>(m_detailTree->GetLastSelectedRow()));
        if (row != nullptr)
        {
            bool const select = event.Type == UIMessage::LeftMouseDown || event.Type == UIMessage::LeftMouseDoubleClick || event.Type == UIMessage::ContextRequest;
            bool const focus = event.Type == UIMessage::LeftMouseDoubleClick;
            bool const menu = event.Type == UIMessage::ContextRequest;
            Marker const *const marker = select ? findZoneObjectDataFromItem(row) : nullptr;
            if (marker != nullptr)
            {
                pickTargetToLookAt(marker->getObject(), focus);
                m_highlightedObjectNameAndLocation = ZoneMapObject::makeTextAndLocation(*marker);
                m_textAndLocationsChanged = true;
                if (menu)
                    createContextMenu(marker, row);
            }
        }
    }

    m_lastMousePoint = event.MouseCoords;   // +0x11c / +0x120
    return true;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the marker <-> tree item mapping

// the tree item of a marker, looked up by its simple key among the children of the marker kind's category (a waypoint may be in any of the
// four waypoint categories: active, inactive, active poi, inactive poi -- gathered in that order)
UIDataSourceContainer *ZoneMap::findItemFromZoneObjectData(Marker const *marker) const
{
    UIDataSourceContainer *const root = (m_detailTree != nullptr) ? m_detailTree->GetDataSourceContainer() : nullptr;   // tree +0x120
    if (root == nullptr)
        return nullptr;

    char const *categories[4] = {};
    int categoryCount = 0;
    switch (marker->getDataType())
    {
    case Marker::DT_spaceStation:
        categories[categoryCount++] = cs_nodeSpaceStations;
        break;
    case Marker::DT_hyperspacePoint:
        categories[categoryCount++] = cs_nodeHyperspacePoints;
        break;
    case Marker::DT_wayPoint:
        for (char const *const node : { cs_nodeActiveWaypoints, cs_nodeInactiveWaypoints, cs_nodeActivePoiWaypoints, cs_nodeInactivePoiWaypoints })
            categories[categoryCount++] = node;
        break;
    case Marker::DT_missionCritical:
        categories[categoryCount++] = cs_nodeMissionCritical;
        break;
    default:
        break;
    }

    UIBaseObject::UIObjectList candidates;
    for (int index = 0; index < categoryCount; ++index)
    {
        if (UIBaseObject *const node = root->GetChild(categories[index]))
            node->GetChildren(candidates);   // vtable +0x50
    }

    int const wanted = marker->getSimpleIdentifierKey();
    for (UIBaseObject *const candidate : candidates)
    {
        UIDataSourceContainer *const item = dynamic_cast<UIDataSourceContainer *>(candidate);
        if (item != nullptr && itemSimpleIdentifierKey(item) == wanted)
            return item;
    }
    return nullptr;
}

// the marker of a tree item.  The static kinds (stations, hyperspace points) are found by the simple key, the waypoint kinds and the mission
// critical objects by the network id; a kind whose box is off is switched on (without a callback) and shown before the marker is returned.
Marker const *ZoneMap::findZoneObjectDataFromItem(UIDataSourceContainer const *item) const
{
    ZoneMapObject *const zone = m_zoneMapObject;
    if (zone == nullptr)
        return nullptr;
    NetworkId const id(itemNetworkId(item));
    int const key = itemSimpleIdentifierKey(item);

    auto reveal = [zone](UICheckbox &box, void (ZoneMapObject::*show)(bool))
    {
        if (box.IsChecked())
            return;
        box.SetChecked(true, false);
        (zone->*show)(true);
    };
    auto findStatic = [&](ZoneMapObject::StaticZoneObjects const &markers, UICheckbox &box, void (ZoneMapObject::*show)(bool)) -> Marker const *
    {
        for (Marker const &marker : markers)
        {
            if (marker.getSimpleIdentifierKey() != key)
                continue;
            reveal(box, show);
            return &marker;
        }
        return nullptr;
    };

    if (itemIsSpaceStation(item) && m_showSpaceStations != nullptr)
        return findStatic(zone->getSpaceStations(), *m_showSpaceStations, &ZoneMapObject::showSpaceStations);
    if (itemIsHyperspacePoint(item) && m_showHyperspacePoint != nullptr)
        return findStatic(zone->getHyperspacePoints(), *m_showHyperspacePoint, &ZoneMapObject::showHyperspacePoint);

    ZoneMapObject::DynamicZoneObjects const *markers = nullptr;
    UICheckbox *box = nullptr;
    void (ZoneMapObject::*show)(bool) = nullptr;
    if (m_showWaypoints != nullptr && (itemIsActiveWaypoint(item) || itemIsInactiveWaypoint(item) || itemIsActivePoiWaypoint(item) || itemIsInactivePoiWaypoint(item)))
    {
        // the first matching waypoint flag picks the list, as the original's chain does
        if (itemIsActiveWaypoint(item))
            markers = &zone->getActiveWaypoints();
        else if (itemIsInactiveWaypoint(item))
            markers = &zone->getInactiveWaypoints();
        else if (itemIsActivePoiWaypoint(item))
            markers = &zone->getActivePoiWaypoints();
        else
            markers = &zone->getInactivePoiWaypoints();
        box = m_showWaypoints;
        show = &ZoneMapObject::showWaypoint;
    }
    else if (itemIsMissionCritical(item) && m_showMissionCritical != nullptr)
    {
        markers = &zone->getMissionCriticals();
        box = m_showMissionCritical;
        show = &ZoneMapObject::showMissionCritical;
    }
    if (markers == nullptr)
        return nullptr;

    auto const hit = markers->find(id);
    if (hit == markers->end())
        return nullptr;
    reveal(*box, show);
    return &hit->second;
}

// selects, expands to and scrolls to the marker's tree row, and remembers its name and position for the
// viewer; the names are laid out again only when that changed
void ZoneMap::synchronizeSelection(Marker const *marker)
{
    ZoneMapObject::TextAndLocation const before(m_highlightedObjectNameAndLocation);
    if (marker == nullptr)
    {
        m_highlightedObjectNameAndLocation = ZoneMapObject::TextAndLocation(Unicode::String(), Vector(0.0f, 0.0f, 0.0f));
    }
    else
    {
        UIDataSourceContainer *const item = findItemFromZoneObjectData(marker);
        if (item != nullptr && m_detailTree != nullptr)
        {
            int row = 0;
            if (UITreeView::DataNode *const node = m_detailTree->FindDataNodeByDataSource(*item, row))
            {
                m_detailTree->SelectRow(row);
                m_detailTree->ExpandParentNodes(*node);
                m_detailTree->ScrollToRow(row);
            }
        }
        m_highlightedObjectNameAndLocation = ZoneMapObject::makeTextAndLocation(*marker);
    }
    bool const same = before.first == m_highlightedObjectNameAndLocation.first && before.second == m_highlightedObjectNameAndLocation.second;
    m_textAndLocationsChanged = !same;
}

void ZoneMap::targetItem(UIDataSourceContainer const *item) const
{
    NetworkId const id(itemNetworkId(item));
    if (id != NetworkId::cms_invalid)
        lookAt(id);
}

// the object's world position, or the item's stored location when the object is not on the client; a waypoint's own location wins
void ZoneMap::autopilotToItem(UIDataSourceContainer const *item) const
{
    Object *const found = NetworkIdManager::getObjectById(itemNetworkId(item));
    Vector destination = (found != nullptr) ? found->getPosition_w() : itemLocation(item);
    if (ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(found))
        destination = waypoint->getLocation();
    flyTo(destination);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the context menu

// the option names, in menu order: nothing picked offers a waypoint at the focus marker, a marker without a tree item a waypoint there; a marker
// with its item offers target (mission critical), autopilot (every kind but the others), a new waypoint (anything but a waypoint) or the waypoint actions
std::vector<std::string> ZoneMap::buildContextOptions(Marker const *pickedObject, UIDataSourceContainer const *pickedItem)
{
    using Items = PopupItems;
    if (pickedObject == nullptr)
        return { Items::waypoint_create_at_focus_marker, Items::reset_camera };
    if (pickedItem == nullptr)
        return { Items::waypoint_create, Items::reset_camera };

    std::vector<std::string> offered;
    Marker::DataType const kind = pickedObject->getDataType();
    bool const waypoint = kind == Marker::DT_wayPoint;
    if (kind == Marker::DT_missionCritical)
        offered.push_back(Items::target);
    if (waypoint || kind == Marker::DT_spaceStation || kind == Marker::DT_missionCritical || kind == Marker::DT_hyperspacePoint)
        offered.push_back(Items::autopilot);
    if (!waypoint)
    {
        offered.push_back(Items::waypoint_create);
        return offered;
    }

    if (itemIsInactiveWaypoint(pickedItem))
        offered.push_back(Items::waypoint_activate);
    if (itemIsActiveWaypoint(pickedItem))
        offered.push_back(Items::waypoint_deactivate);
    if (itemIsActivePoiWaypoint(pickedItem))
    {
        offered.push_back(Items::waypoint_deactivate);
    }
    else if (itemIsInactivePoiWaypoint(pickedItem))
    {
        offered.push_back(Items::waypoint_activate);
    }
    else
    {
        offered.push_back(Items::waypoint_destroy);
        offered.push_back(Items::waypoint_set_name);
    }
    return offered;
}

// a popup with the page's popup style, a title row (the item's LocalText, else the zone's planet name; IsLabel
// false), one localized row per option (zone_map_context:<name>), at the last mouse point, owned by the UI manager from then on
void ZoneMap::createContextMenu(Marker const *pickedObject, UIDataSourceContainer const *pickedItem)
{
    if (pickedObject != nullptr && pickedItem != nullptr && itemSimpleIdentifierKey(pickedItem) != pickedObject->getSimpleIdentifierKey())
        Warning("SwgCuiSpaceZoneMap::createContextMenu: pickedObject and pickedItem should represent the same object.");

    std::vector<std::string> const options = buildContextOptions(pickedObject, pickedItem);
    if (options.empty())
        return;

    UIPage &page = getPage();
    UIPopupMenu *const menu = new UIPopupMenu(&page);
    menu->SetStyle(popupStyleFor(page));

    UIString heading = StringId("planet_n", Game::getNonInstanceSceneId()).localize();
    if (pickedItem != nullptr)
        pickedItem->GetProperty(cs_keyLocalText, heading);   // vtable +0x34
    menu->AddItem("label", heading)->SetPropertyBoolean(cs_keyIsLabel, false);
    for (std::string const &option : options)
        menu->AddItem(option, StringId("zone_map_context", option).localize());

    menu->SetOffsetIndex(1);
    menu->SetVisible(true);
    menu->AddCallback(this);
    menu->SetLocation(UIManager::gUIManager().GetLastMouseCoord());
    UIMenuContext::PushContextWidget(menu, 0, true);
}

// the chosen option acts on the tree's selected row
void ZoneMap::OnPopupMenuSelection(UIWidget *widget)
{
    UIPopupMenu *const menu = dynamic_cast<UIPopupMenu *>(widget);
    if (menu == nullptr)
        return;
    std::string const chosen(menu->GetSelectedName());
    if (chosen.empty() || m_zoneMapObject == nullptr || m_detailTree == nullptr)
        return;
    UIDataSourceContainer const *const row = m_detailTree->GetDataSourceContainerAtRow(m_detailTree->GetLastSelectedRow());
    if (row == nullptr)
        return;

    if (chosen == PopupItems::target)
        return targetItem(row);
    if (chosen == PopupItems::autopilot)
        return autopilotToItem(row);
    if (chosen == PopupItems::waypoint_create)
        return requestWaypointAt(*m_zoneMapObject, m_zoneMapObject->getHighLightedTargetLocationInZoneSpace());
    if (chosen == PopupItems::waypoint_create_at_focus_marker)
        return requestWaypointAt(*m_zoneMapObject, m_zoneMapObject->getLookAtTargetLocationInZoneSpace());
    if (chosen == PopupItems::reset_camera)
        return resetView();

    // the waypoint actions need the row's waypoint object
    ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(itemNetworkId(row)));
    if (waypoint == nullptr)
        return;
    bool const activate = chosen == PopupItems::waypoint_activate;
    if (activate || chosen == PopupItems::waypoint_deactivate)
    {
        waypoint->setWaypointActive(activate);
        // a point of interest waypoint is not reported by the datapad, so the map refreshes its own lists (flags +0x3c0 bit 0)
        if (waypoint->isPoi())
            m_modifyWaypoints = true;
    }
    else if (chosen == PopupItems::waypoint_destroy)
    {
        CuiInventoryManager::destroyObject(waypoint->getNetworkId(), false);
    }
    else if (chosen == PopupItems::waypoint_set_name)
    {
        CuiRadialMenuManager::performDefaultAction(*waypoint, false, 0x32);   // SET_NAME
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ populating the map and the tree

// a new ZoneMapObject for the non-instance scene, the player's containing ship marked; the static markers are created
// (asteroids, nebulas, hyperspace points, stations) and shown as their boxes say.  The player's own zone also
// gets its waypoints, mission criticals and ship; any other zone switches those boxes off and disables them.
void ZoneMap::populateZoneMap(bool reset)
{
    delete m_zoneMapObject;
    std::string const zoneScene = Game::getNonInstanceSceneId(m_sceneId);
    m_zoneMapObject = new ZoneMapObject(zoneScene, ShipObject::getPlayerContainingShip());
    ZoneMapObject *const zone = m_zoneMapObject;
    RenderWorld::addObjectNotifications(*zone);
    ZoneMapObject::createAsteroids(zone);
    ZoneMapObject::createNebulas(zone);
    ZoneMapObject::createHyperspacePoints(zone);
    ZoneMapObject::createSpaceStations(zone);

    // the checked flag is the box's +0x108 byte
    auto checked = [](UICheckbox *box) { return box != nullptr && box->IsChecked(); };
    zone->showAsteroid(checked(m_showAsteroids));
    zone->showNebula(checked(m_showNebulas));
    zone->showHyperspacePoint(checked(m_showHyperspacePoint));
    zone->showSpaceStations(checked(m_showSpaceStations));

    m_displayingCurrentZone = zoneScene == Game::getNonInstanceSceneId();
    if (reset)
        resetView();

    struct LiveKind
    {
        UICheckbox *box;
        void (ZoneMapObject::*show)(bool);
    };
    LiveKind const liveKinds[] = {
        { m_showWaypoints, &ZoneMapObject::showWaypoint },
        { m_showMissionCritical, &ZoneMapObject::showMissionCritical },
        { m_showPlayerShip, &ZoneMapObject::showPlayerShip },
    };
    if (m_displayingCurrentZone)
    {
        ZoneMapObject::modifyWaypoints(zone);
        ZoneMapObject::modifyMissionCriticals(zone);
        for (LiveKind const &kind : liveKinds)
        {
            if (kind.box == nullptr)
                continue;
            kind.box->SetEnabled(true);
            (zone->*kind.show)(kind.box->IsChecked());
        }
    }
    else
    {
        for (LiveKind const &kind : liveKinds)
        {
            if (kind.box == nullptr)
                continue;
            kind.box->SetChecked(false, false);
            kind.box->SetEnabled(false);
        }
    }

    m_zoneName->SetText(StringId("planet_n", zoneScene).localize());

    if (m_viewer == nullptr)
        return;
    Viewer &view = *m_viewer;
    view.clearObjects();
    view.addObject(zone);
    if (!reset)
        return;
    // a fresh view: fitted once at factor 1 with a forced target, then at the parametric zoom
    view.setViewDirty(true);
    view.setFitDistanceFactor(1.0f);
    view.setCameraForceTarget(true);
    view.recomputeZoom();
    view.setCameraForceTarget(false);
    view.setRotateSpeed(0.0f);
    view.setCameraZoomInWhileTurn(false);
    view.setCameraAutoZoom(false);
    view.setFitDistanceFactor(calculateZoom());
}

// The seven populate functions of the original are one routine over a different category node: the node (a data source base below the
// tree's root) gets the title ui_zone_map:<titleId> and one item per marker -- the static lists without a network id (NetworkId::cms_invalid,
// the maps with theirs -- flagged with the kind property.
void ZoneMap::populateCategory(char const *categoryName, char const *titleId, ZoneMapObject::StaticZoneObjects const *statics,
                               ZoneMapObject::DynamicZoneObjects const *dynamics, char const *kindPropertyName)
{
    if (m_zoneMapObject == nullptr || m_detailTree == nullptr)
        return;
    UIDataSourceContainer *const root = m_detailTree->GetDataSourceContainer();
    UIDataSourceBase *const node = (root != nullptr) ? dynamic_cast<UIDataSourceBase *>(root->GetChild(categoryName)) : nullptr;   // vtable +0x4c
    if (node == nullptr)
        return;

    node->SetProperty(cs_keyLocalText, StringId("ui_zone_map", titleId).localize());   // vtable +0x2c
    node->Clear();                                                                     // vtable +0x74
    UILowerString const kind(kindPropertyName);
    if (statics != nullptr)
    {
        for (Marker const &marker : *statics)
            node->AddChild(newItem(NetworkId::cms_invalid, marker, kind));   // vtable +0x40
    }
    if (dynamics != nullptr)
    {
        for (auto const &entry : *dynamics)
            node->AddChild(newItem(entry.first, entry.second, kind));
    }
}

// the category, title and kind flag of each tree population, with the zone list it reads
void ZoneMap::populateSpaceStationTree()
{
    if (ZoneMapObject const *const zone = m_zoneMapObject)
        populateCategory(cs_nodeSpaceStations, "space_stations", &zone->getSpaceStations(), nullptr, "IsSpaceStation");
}

void ZoneMap::populateHyperspacePointTree()
{
    if (ZoneMapObject const *const zone = m_zoneMapObject)
        populateCategory(cs_nodeHyperspacePoints, "hyperspace_points", &zone->getHyperspacePoints(), nullptr, "IsHyperspacePoint");
}

void ZoneMap::populateActiveWaypointTree()
{
    if (ZoneMapObject const *const zone = m_zoneMapObject)
        populateCategory(cs_nodeActiveWaypoints, "active_waypoints", nullptr, &zone->getActiveWaypoints(), "IsActiveWaypoint");
}

void ZoneMap::populateInactiveWaypointTree()
{
    if (ZoneMapObject const *const zone = m_zoneMapObject)
        populateCategory(cs_nodeInactiveWaypoints, "inactive_waypoints", nullptr, &zone->getInactiveWaypoints(), "IsInactiveWaypoint");
}

void ZoneMap::populateActivePoiWaypointTree()
{
    if (ZoneMapObject const *const zone = m_zoneMapObject)
        populateCategory(cs_nodeActivePoiWaypoints, "active_poi_waypoints", nullptr, &zone->getActivePoiWaypoints(), "IsActivePoiWaypoint");
}

void ZoneMap::populateInactivePoiWaypointTree()
{
    if (ZoneMapObject const *const zone = m_zoneMapObject)
        populateCategory(cs_nodeInactivePoiWaypoints, "inactive_poi_waypoints", nullptr, &zone->getInactivePoiWaypoints(), "IsInactivePoiWaypoint");
}

void ZoneMap::populateMissionCriticalTree()
{
    if (ZoneMapObject const *const zone = m_zoneMapObject)
        populateCategory(cs_nodeMissionCritical, "mission_critical", nullptr, &zone->getMissionCriticals(), "IsMissionCritical");
}

// the names over the markers (clears, adds in white): every marker's with "show names", only the highlighted one
// otherwise; redone when something changed or the marker count differs
void ZoneMap::populateNamesInViewer()
{
    if (m_viewer == nullptr || m_zoneMapObject == nullptr)
        return;
    ZoneMapObject::TextAndLocationVector const &labels = m_zoneMapObject->getAllTextAndLocations();
    int const count = static_cast<int>(labels.size());
    if (!m_textAndLocationsChanged && count == m_numberOfTextAndLocations)
        return;

    Viewer &view = *m_viewer;
    view.clearPointTexts();
    auto addLabel = [&view](ZoneMapObject::TextAndLocation const &label)
    {
        view.addPointText(label.second, UIString(label.first.begin(), label.first.end()), UIColor::white, 0.0f);
    };
    if (m_showNames->IsChecked())
    {
        for (ZoneMapObject::TextAndLocation const &label : labels)
            addLabel(label);
    }
    else
    {
        addLabel(m_highlightedObjectNameAndLocation);
    }
    m_textAndLocationsChanged = false;
    m_numberOfTextAndLocations = count;
}
