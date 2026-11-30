// SwgCuiPlanetMap.cpp -- see SwgCuiPlanetMap.h.
#include "SwgCuiPlanetMap.h"

#include "Callback.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CreatureObject.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiPoiManager.h"
#include "CuiTextUtils.h"
#include "DatapadExternals.h"
#include "Emitter.h"
#include "Message.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlanetMapManager.h"
#include "PlanetMapManagerClient.h"
#include "Receiver.h"
#include "StringId.h"
#include "SwgCuiDatapadHost.h"
#include "SwgCuiDatapadMessages.h"
#include "SwgCuiDatapadStringIds.h"
#include "SwgCuiDatapadUtil.h"
#include "UIString.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

const char *const SwgCuiPlanetMap::MediatorName = "WS_PlanetMap";
const char *const SwgCuiPlanetMap::PagePath = "/PlanetMap.planetMap";

namespace
{
    // the property names of the static initialiser (UILowerString objects)
    const UILowerString cs_propPosition("Position");
    const UILowerString cs_propMapWidth("MapWidth");
    const UILowerString cs_propIsSubCategory("IsSubCategory");
    const UILowerString cs_propIsCategory("IsCategory");
    const UILowerString cs_propEntryId("EntryId");
    const UILowerString cs_propEntryName("EntryName");
    const UILowerString cs_propSubCategory("SubCategory");
    const UILowerString cs_propCategory("Category");
    // the tree view node properties
    const UILowerString cs_propText("Text");
    const UILowerString cs_propLocalText("LocalText");
    const UILowerString cs_propSelectable("Selectable");
    const UILowerString cs_propIcon("Icon");
    const UILowerString cs_propIsLabel("IsLabel");
    const UILowerString cs_propPackSize("PackSize");

    // the command names (static initialisers)
    const std::string cs_cmdCreate = "waypoint_create";
    const std::string cs_cmdActivate = "waypoint_activate";
    const std::string cs_cmdDeactivate = "waypoint_deactivate";
    const std::string cs_cmdDestroy = "waypoint_destroy";
    const std::string cs_cmdSetName = "waypoint_set_name";
    // the settings (static initialisers)
    const char *const cs_keyLastPlanet = "lastPlanet";
    const char *const cs_keyLastLocationPath = "lastSelectedLocationPath";
    const char *const cs_keyShowCities = "showCities";
    const char *const cs_keyShowNames = "showNames";
    const char *const cs_keyShowWaypoints = "showWaypoints";
    const char *const cs_sceneChanged = "Game::SCENE_CHANGED";

    const double cs_twoPi = static_cast<double>(static_cast<float>(3.14159265358979323846) * 2.0f);
    const float cs_scrollSpeed = 1000.0f;
    const float cs_minimumScrollStep = 10.0f;

    struct ButtonEntry
    {
        const char *category;      // PlanetMapManager::findCategory(name)
        const char *button;        // the CodeData name of the sample button
    };
    // the button table (13 entries of two std::strings, built by the first constructor)
    const ButtonEntry cs_buttonEntries[] = {
        { "bank", "buttonSampleBank" },
        { "cantina", "buttonSampleCantina" },
        { "cloning_facility", "buttonSampleCloning" },
        { "guild", "buttonSampleGuild" },
        { "hotel", "buttonSampleHotel" },
        { "medical_center", "buttonSampleHospital" },
        { "hospital", "buttonSampleHospital" },
        { "shuttleport", "buttonSampleShuttle" },
        { "starport", "buttonSampleStar" },
        { "themepark", "buttonSampleTheme" },
        { "city", "buttonSampleCity" },
        { "waypoint", "buttonSampleWaypoint" },
        { "poi", "buttonSampleWaypoint" },
    };

    // the position as "%g,%g"
    UIString formatPosition(const float xy[2])
    {
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "%g,%g", static_cast<double>(xy[0]), static_cast<double>(xy[1]));
        return SwgCuiDatapadUtil::widen(buffer);
    }

    // two numbers separated by a comma (the second one runs to the end of the string); false without a comma
    bool parsePosition(const UIString &s, float xy[2])
    {
        const size_t comma = s.find(UIChar(','));
        if (comma == UIString::npos)
            return false;
        xy[0] = static_cast<float>(std::atof(SwgCuiDatapadUtil::narrow(s.substr(0, comma)).c_str()));
        xy[1] = static_cast<float>(std::atof(SwgCuiDatapadUtil::narrow(s.substr(comma + 1)).c_str()));
        return true;
    }

    // three numbers, two commas required (anything else leaves the vector as it is)
    bool parseVector3(const UIString &s, float xyz[3])
    {
        const size_t first = s.find(UIChar(','));
        if (first == UIString::npos)
            return false;
        const size_t second = s.find(UIChar(','), first + 1);
        if (second == UIString::npos)
            return false;
        xyz[0] = static_cast<float>(std::atof(SwgCuiDatapadUtil::narrow(s.substr(0, first)).c_str()));
        xyz[1] = static_cast<float>(std::atof(SwgCuiDatapadUtil::narrow(s.substr(first + 1, second - first - 1)).c_str()));
        xyz[2] = static_cast<float>(std::atof(SwgCuiDatapadUtil::narrow(s.substr(second + 1)).c_str()));
        return true;
    }

    using CuiTextUtils::clearText;

    UISize scrollExtentOf(const UIWidget &widget)
    {
        UISize extent(0, 0);
        widget.GetScrollExtent(extent);
        return extent;
    }

    const std::string &sceneId() { return DatapadExternals::hooks().getSceneId(); }

    bool stringEquals(const std::string &a, const std::string &b) { return a == b; }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the scene listener
class SwgCuiPlanetMap::SceneListener : public MessageDispatch::Receiver
{
public:
    explicit SceneListener(SwgCuiPlanetMap &owner) : MessageDispatch::Receiver(), m_owner(&owner)
    {
        connectToMessage(cs_sceneChanged);
    }
    virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
    {
        if (message.isType(cs_sceneChanged))
            m_owner->clearLastPlanet();
    }
private:
    SwgCuiPlanetMap *m_owner;                                                                            // +0xc
};

// ------------------------------------------------------------------------------------------------------------------------------------------------ construction
SwgCuiPlanetMap::SwgCuiPlanetMap(UIPage &page)
: CuiMediator("SwgCuiPlanetMap", page),
  UIEventCallback(),
  m_pagePlanet(nullptr),
  m_sliderZoom(nullptr),
  m_scaleX(0.0f),
  m_scaleY(0.0f),
  m_scrolling(false),
  m_resized(false),
  m_offsetX(0),
  m_offsetY(0),
  m_checkShowCities(nullptr),
  m_checkShowWaypoints(nullptr),
  m_checkShowNames(nullptr),
  m_tree(nullptr),
  m_iconHere(nullptr),
  m_mapWidth(16384.0f),
  m_mapHeight(16384.0f),
  m_buttonSampleGeneric(nullptr),
  m_textSample(nullptr),
  m_pageMarkers(nullptr),
  m_textPosition(nullptr),
  m_textHeadingRange(nullptr),
  m_effectorWaypointFlash(nullptr),
  m_markerPool(new std::vector<UIWidget *>),
  m_labelPool(new std::vector<UIWidget *>),
  m_textPlanetName(nullptr),
  m_pageMaps(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_markerLabels(new std::map<UIWidget *, UIWidget *>),
  m_buttonRefresh(nullptr),
  m_categoryButtons(new std::map<uint8_t, UIButton *>),
  m_sceneListener(nullptr)
{
    m_fullSize[0] = m_fullSize[1] = 3072;
    m_lastScroll[0] = m_lastScroll[1] = 0;
    m_lastPageSize[0] = m_lastPageSize[1] = 0;
    setState(MS_closeable);                                                                              // states |= 4
    setState(MS_closeDeactivates);                                                                       // states |= 0x4000

    getCodeDataObject(TUIPage, m_pagePlanet, "pagePlanet", false);
    getCodeDataObject(TUISliderbar, m_sliderZoom, "sliderZoom", false);                                  // type 0x1e
    getCodeDataObject(TUICheckbox, m_checkShowCities, "checkShowCities", false);                         // type 0xf
    getCodeDataObject(TUICheckbox, m_checkShowWaypoints, "checkShowWaypoints", false);
    getCodeDataObject(TUICheckbox, m_checkShowNames, "checkShowNames", false);
    getCodeDataObject(TUITreeView, m_tree, "treeLocations", false);                                      // type 0x25
    getCodeDataObject(TUIWidget, m_iconHere, "iconHere", false);                                         // type 0xb
    getCodeDataObject(TUIButton, m_buttonSampleGeneric, "buttonSampleGeneric", false);                   // type 0xe
    getCodeDataObject(TUIColorEffector, m_effectorWaypointFlash, "effectorWaypointFlash", false);        // type 0x43
    getCodeDataObject(TUIText, m_textSample, "textSample", false);                                       // type 0x23
    getCodeDataObject(TUIPage, m_pageMarkers, "pageMarkers", false);
    getCodeDataObject(TUIText, m_textPosition, "textPosition", false);
    getCodeDataObject(TUIText, m_textHeadingRange, "textHeadingRange", false);
    getCodeDataObject(TUIText, m_textPlanetName, "textPlanetName", false);
    getCodeDataObject(TUIPage, m_pageMaps, "pageMaps", false);
    getCodeDataObject(TUIButton, m_buttonRefresh, "buttonRefresh", false);

    if (const UIBaseObject *const codeData = getCodeData())
    {
        UIString inactive, active;
        codeData->GetProperty(UILowerString("IconPathInactive"), inactive);
        codeData->GetProperty(UILowerString("IconPathActive"), active);
        m_iconInactive = inactive;
        m_iconActive = active;
        // both styles are looked up once so that they are loaded (UIManager::GetObjectFromPath(path, TUIImageStyle))
        SwgCuiDatapadHost::get().preloadImageStyle(SwgCuiDatapadUtil::narrow(m_iconActive));
        SwgCuiDatapadHost::get().preloadImageStyle(SwgCuiDatapadUtil::narrow(m_iconInactive));
    }

    m_textPosition->SetPreLocalized(true);
    m_textHeadingRange->SetPreLocalized(true);
    m_buttonSampleGeneric->SetVisible(false);
    m_textPlanetName->SetPreLocalized(true);
    m_textSample->SetVisible(false);
    m_sliderZoom->SetUpperLimit(10, true);
    m_pagePlanet->SetContextCapable(true, true);
    m_tree->SetContextCapable(true, true);
    SwgCuiDatapadHost::get().treeClear(*m_tree);
    registerMediatorObject(*m_sliderZoom, true);
    registerMediatorObject(*m_pagePlanet, true);
    registerMediatorObject(*m_checkShowCities, true);
    registerMediatorObject(*m_checkShowWaypoints, true);
    registerMediatorObject(*m_checkShowNames, true);
    registerMediatorObject(*m_tree, true);
    registerMediatorObject(*m_buttonRefresh, true);
    m_checkShowNames->SetChecked(false, true);
    m_checkShowCities->SetChecked(true, true);
    m_checkShowWaypoints->SetChecked(true, true);
    m_textPlanetName->SetLocalText(UIString());                                                          // empty: the planet is set by activation

    // one sample button per category
    for (size_t i = 0; i < sizeof(cs_buttonEntries) / sizeof(cs_buttonEntries[0]); ++i)
    {
        const uint8_t category = PlanetMapManager::findCategory(cs_buttonEntries[i].category);
        UIButton *button = nullptr;
        getCodeDataObject(TUIButton, button, cs_buttonEntries[i].button, false);
        (*m_categoryButtons)[category] = button;
        if (button)
            button->SetVisible(false);
    }
    if (UIWidget *const samples = m_buttonSampleGeneric->GetParentWidget())
        samples->SetVisible(false);

    m_sceneListener = new SceneListener(*this);
}

SwgCuiPlanetMap::~SwgCuiPlanetMap()
{
    delete m_categoryButtons;
    m_categoryButtons = nullptr;
    delete m_markerLabels;
    m_markerLabels = nullptr;
    delete m_markerPool;
    m_markerPool = nullptr;
    delete m_labelPool;
    m_labelPool = nullptr;
    delete m_callback;
    m_callback = nullptr;
    delete m_sceneListener;
    m_sceneListener = nullptr;
}

UIButton *SwgCuiPlanetMap::getCategoryButton(uint8_t category) const
{
    const std::map<uint8_t, UIButton *>::const_iterator i = m_categoryButtons->find(category);
    return i == m_categoryButtons->end() ? nullptr : i->second;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ activation
void SwgCuiPlanetMap::performActivate()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    CuiPoiManager::getData();                                                                            // loads the points of interest on first use
    CuiManager::requestPointer(true);
    getPage().ForcePackChildren();
    m_lastPageSize[0] = getPage().GetSize().x;
    m_lastPageSize[1] = getPage().GetSize().y;
    const bool changed = m_lastPlanet != sceneId();
    if (changed)
    {
        loadPlanetPage();
        m_sliderZoom->SetValue(m_sliderZoom->GetUpperLimit(), false);
        host.treeSelectRow(*m_tree, -1);
        refreshTree();
    }
    resize();
    if (changed)
    {
        const int point[2] = { m_iconHere->GetLocation().x, m_iconHere->GetLocation().y };
        pointToScale(point);
    }
    m_resized = false;
    setIsUpdating(true);
    clearText(*m_textPosition);
    clearText(*m_textHeadingRange);
    m_callback->connect(*this, &SwgCuiPlanetMap::onContainerChanged, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->connect(*this, &SwgCuiPlanetMap::onContainerChanged, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
    m_callback->connect(*this, &SwgCuiPlanetMap::onLocationsRequested, static_cast<PlanetMapManagerClient::Messages::LocationsRequested *>(nullptr));
    m_callback->connect(*this, &SwgCuiPlanetMap::onLocationsReceived, static_cast<PlanetMapManagerClient::Messages::LocationsReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiPlanetMap::onNameChanged, static_cast<ClientObject::Messages::NameChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiPlanetMap::onWaypointChanged, static_cast<SwgCuiDatapadMessages::ColorChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiPlanetMap::onWaypointChanged, static_cast<SwgCuiDatapadMessages::LocationChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiPlanetMap::onWaypointChanged, static_cast<SwgCuiDatapadMessages::ActivatedChanged *>(nullptr));
    m_pagePlanet->SetFocus();
    PlanetMapManagerClient::requestEntries();
    m_buttonRefresh->SetVisible(!PlanetMapManagerClient::isRequestInProgress());
    m_lastPlanet = sceneId();
}

void SwgCuiPlanetMap::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onContainerChanged, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onContainerChanged, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onLocationsRequested, static_cast<PlanetMapManagerClient::Messages::LocationsRequested *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onLocationsReceived, static_cast<PlanetMapManagerClient::Messages::LocationsReceived *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onNameChanged, static_cast<ClientObject::Messages::NameChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onWaypointChanged, static_cast<SwgCuiDatapadMessages::ColorChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onWaypointChanged, static_cast<SwgCuiDatapadMessages::LocationChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPlanetMap::onWaypointChanged, static_cast<SwgCuiDatapadMessages::ActivatedChanged *>(nullptr));
    setIsUpdating(false);
    recycleMarkers();
    for (std::vector<UIWidget *>::iterator i = m_markerPool->begin(); i != m_markerPool->end(); ++i)
    {
        (*i)->RemoveCallback(this);
        (*i)->Detach(nullptr);
    }
    m_markerPool->clear();
    for (std::vector<UIWidget *>::iterator i = m_labelPool->begin(); i != m_labelPool->end(); ++i)
        (*i)->Detach(nullptr);
    m_labelPool->clear();
}

void SwgCuiPlanetMap::clearLastPlanet()
{
    m_lastPlanet.clear();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ arithmetic
void SwgCuiPlanetMap::pointToScale(const int point[2])
{
    const UISize extent = scrollExtentOf(*m_pagePlanet);
    SwgCuiPlanetMapMath::pointToScale(point, SwgCuiPlanetMapMath::Extent(extent.x, extent.y), m_scaleX, m_scaleY);
}

void SwgCuiPlanetMap::scrollTarget(int out[2]) const
{
    const UISize extent = scrollExtentOf(*m_pagePlanet);
    SwgCuiPlanetMapMath::scrollTarget(SwgCuiPlanetMapMath::Extent(extent.x, extent.y), m_scaleX, m_scaleY, m_pagePlanet->GetSize().x, m_pagePlanet->GetSize().y, m_offsetX, m_offsetY, out);
}

void SwgCuiPlanetMap::worldToMap(const Vector &position, int out[2]) const
{
    const UISize extent = scrollExtentOf(*m_pagePlanet);
    SwgCuiPlanetMapMath::worldToMap(SwgCuiPlanetMapMath::Extent(extent.x, extent.y), m_mapWidth, m_mapHeight, position, out);
}

void SwgCuiPlanetMap::worldToMap2d(const float position[2], int out[2]) const                            // the position is (x, z)
{
    worldToMap(Vector(position[0], 0.0f, position[1]), out);
}

void SwgCuiPlanetMap::mapToWorld(const int point[2], float out[3]) const
{
    const UISize extent = scrollExtentOf(*m_pagePlanet);
    SwgCuiPlanetMapMath::mapToWorld(SwgCuiPlanetMapMath::Extent(extent.x, extent.y), m_mapWidth, m_mapHeight, point, out);
}

void SwgCuiPlanetMap::mapToWorld2d(const int point[2], float out[2]) const
{
    float world[3];
    mapToWorld(point, world);
    out[0] = world[0];
    out[1] = world[2];
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ layout
void SwgCuiPlanetMap::resize()
{
    getPage().ForcePackChildren();
    const float t = SwgCuiPlanetMapMath::zoomFactor(static_cast<int>(m_sliderZoom->GetValue()));         // (10 - value) * 0.1f
    const int pageSize[2] = { m_pagePlanet->GetSize().x, m_pagePlanet->GetSize().y };
    int size[2];
    SwgCuiPlanetMapMath::lerpSize(pageSize, m_fullSize, t, size);
    const int side = size[1] < size[0] ? size[0] : size[1];                                              // the larger of the two
    m_pagePlanet->SetMinimumScrollExtent(UISize(side, side));
    m_pagePlanet->SetScrollExtent(UISize(side, side));
    m_scrolling = false;
    int target[2];
    scrollTarget(target);
    m_pagePlanet->ScrollToPoint(UIPoint(target[0], target[1]));
    m_resized = true;
    const int width = m_pagePlanet->GetSize().x;
    const int height = m_pagePlanet->GetSize().y;
    m_pagePlanet->SetScrollSizes(UISize((width + ((width >> 31) & 7)) >> 3, (height + ((height >> 31) & 7)) >> 3), UISize(4, 4));
    updateMarkers();
}

void SwgCuiPlanetMap::updatePlayerIcon()
{
    CreatureObject *const player = DatapadExternals::hooks().getPlayerCreature();
    if (!player)
        return;
    const Transform &transform = player->getTransform_o2w();
    int pixel[2];
    worldToMap(transform.getPosition_p(), pixel);
    const UISize iconSize = m_iconHere->GetSize();
    m_iconHere->SetLocation(UIPoint(pixel[0] - iconSize.x / 2, pixel[1] - iconSize.y / 2), false);
    const Vector k = transform.getLocalFrameK_p();
    m_iconHere->SetRotation(static_cast<float>(X87::Rounder()(std::atan2(static_cast<double>(k.x), static_cast<double>(k.z)) / cs_twoPi)));   // atan2(k.x, k.z) / 2pi
}

void SwgCuiPlanetMap::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    UIPage &planet = *m_pagePlanet;
    const UIPoint scroll = planet.GetScrollLocation();
    if (!m_resized && (m_lastScroll[0] != scroll.x || m_lastScroll[1] != scroll.y))
    {
        // the player scrolled by hand: the centre of the page becomes the target
        const int center[2] = { scroll.x + planet.GetSize().x / 2, scroll.y + planet.GetSize().y / 2 };
        pointToScale(center);
        m_offsetX = 0;
        m_offsetY = 0;
        m_scrolling = false;
    }
    m_lastScroll[0] = planet.GetScrollLocation().x;
    m_lastScroll[1] = planet.GetScrollLocation().y;
    m_resized = false;
    if (m_scrolling)
    {
        int target[2];
        scrollTarget(target);
        const X87::Rounder q;
        const double speed = q.pc24() ? X87::mul24(static_cast<double>(cs_scrollSpeed), static_cast<double>(deltaTimeSecs)) : static_cast<double>(cs_scrollSpeed) * static_cast<double>(deltaTimeSecs);
        const float speedFloat = static_cast<float>(speed);                                              // stored as a float
        const int step = SwgCuiDatapadUtil::ftolTruncate(static_cast<double>(cs_minimumScrollStep) < static_cast<double>(speedFloat) ? static_cast<double>(speedFloat) : static_cast<double>(cs_minimumScrollStep));
        int next[2] = { m_lastScroll[0], m_lastScroll[1] };
        for (int axis = 0; axis < 2; ++axis)
        {
            const int current = axis == 0 ? planet.GetScrollLocation().x : planet.GetScrollLocation().y;
            if (target[axis] > current)
                next[axis] = std::min(current + step, target[axis]);
            else if (target[axis] < current)
                next[axis] = std::max(current - step, target[axis]);
            else
                next[axis] = current;
        }
        if ((next[0] == planet.GetScrollLocation().x && next[1] == planet.GetScrollLocation().y) || (next[0] == target[0] && next[1] == target[1]))
        {
            planet.ScrollToPoint(UIPoint(target[0], target[1]));
            m_scrolling = false;
        }
        else
            planet.ScrollToPoint(UIPoint(next[0], next[1]));
        m_lastScroll[0] = planet.GetScrollLocation().x;
        m_lastScroll[1] = planet.GetScrollLocation().y;
    }
    getPage().PackIfDirty();
    if (m_lastPageSize[0] == getPage().GetSize().x && m_lastPageSize[1] == getPage().GetSize().y)
    {
        updatePlayerIcon();
        return;
    }
    resize();
    m_lastPageSize[0] = getPage().GetSize().x;
    m_lastPageSize[1] = getPage().GetSize().y;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ settings
void SwgCuiPlanetMap::saveSettings() const
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    CuiMediator::saveSettings();
    host.settingsSaveString(getMediatorDebugName(), cs_keyLastPlanet, SwgCuiDatapadUtil::widen(m_lastPlanet));
    host.settingsSaveString(getMediatorDebugName(), cs_keyLastLocationPath, SwgCuiDatapadUtil::widen(m_lastLocationPath));
    host.settingsSaveBoolean(getMediatorDebugName(), cs_keyShowCities, m_checkShowCities->IsChecked());
    host.settingsSaveBoolean(getMediatorDebugName(), cs_keyShowWaypoints, m_checkShowWaypoints->IsChecked());
    host.settingsSaveBoolean(getMediatorDebugName(), cs_keyShowNames, m_checkShowNames->IsChecked());
}

void SwgCuiPlanetMap::loadSettings()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    CuiMediator::loadSettings();
    UIString value;
    host.settingsLoadString(getMediatorDebugName(), cs_keyLastPlanet, value);
    m_lastPlanet = SwgCuiDatapadUtil::narrow(value);
    host.settingsLoadString(getMediatorDebugName(), cs_keyLastLocationPath, value);
    m_lastLocationPath = SwgCuiDatapadUtil::narrow(value);
    bool checked = false;
    if (host.settingsLoadBoolean(getMediatorDebugName(), cs_keyShowCities, checked))
        m_checkShowCities->SetChecked(checked, false);
    if (host.settingsLoadBoolean(getMediatorDebugName(), cs_keyShowWaypoints, checked))
        m_checkShowWaypoints->SetChecked(checked, false);
    if (host.settingsLoadBoolean(getMediatorDebugName(), cs_keyShowNames, checked))
        m_checkShowNames->SetChecked(checked, false);
    refreshTree();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the page of the planet
void SwgCuiPlanetMap::loadPlanetPage()
{
    const StringId planetName("planet_n", sceneId());
    m_textPlanetName->SetLocalText(planetName.localize());
    UIWidget *chosen = dynamic_cast<UIWidget *>(m_pageMaps->GetChild(sceneId().c_str()));
    if (!chosen)
    {
        chosen = dynamic_cast<UIWidget *>(m_pageMaps->GetChild("default"));
        Warning("could not find planetary map for [%s], using default", sceneId().c_str());
    }
    const UIBaseObject::UIObjectList &children = m_pageMaps->GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if ((*i)->IsA(TUIWidget))
            static_cast<UIWidget *>(*i)->SetVisible(*i == chosen);
    float width = 0.0f;
    if (SwgCuiDatapadHost::get().getTerrainMapWidth(width))
    {
        m_mapWidth = width;
        m_mapHeight = width;
    }
    UIString property;
    if (chosen && chosen->GetProperty(cs_propMapWidth, property))
    {
        UIFloatPoint size(m_mapWidth, m_mapHeight);
        UIUtils::ParseFloatPoint(property, size);
        m_mapWidth = size.x;
        m_mapHeight = size.y;
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the tree of locations
void SwgCuiPlanetMap::refreshTree()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIDataSourceContainer *const container = host.treeGetContainer(*m_tree);
    if (!container)
        return;
    container->Attach(nullptr);
    host.treeSetContainer(*m_tree, nullptr, true);
    container->Clear();

    // the categories in the order of their localized names (a std::map keyed by the name; the first of two categories with one name wins), the waypoint category added
    std::vector<uint8_t> categories;
    PlanetMapManagerClient::getCategories(categories);
    categories.push_back(PlanetMapManager::getWaypointCategory());
    std::map<Unicode::String, uint8_t> sorted;
    for (std::vector<uint8_t>::const_iterator c = categories.begin(); c != categories.end(); ++c)
        sorted.insert(std::make_pair(PlanetMapManagerClient::findCategoryString(*c), *c));

    for (std::map<Unicode::String, uint8_t>::const_iterator s = sorted.begin(); s != sorted.end(); ++s)
    {
        const uint8_t category = s->second;
        m_tree->SetVisible(true);
        PlanetMapManagerClient::MapLocationVector locations;
        PlanetMapManagerClient::getMapLocations(category, locations);

        UIDataSourceContainer *const categoryNode = new UIDataSourceContainer;
        categoryNode->SetName(PlanetMapManager::findCategoryName(category));
        categoryNode->SetProperty(cs_propLocalText, SwgCuiDatapadUtil::toUi(s->first));
        categoryNode->SetPropertyBoolean(cs_propIsCategory, true);
        categoryNode->SetPropertyInteger(cs_propCategory, category);
        container->AddChild(categoryNode);

        std::map<uint8_t, UIDataSourceContainer *> subNodes;
        for (PlanetMapManagerClient::MapLocationVector::const_iterator location = locations.begin(); location != locations.end(); ++location)
        {
            UIDataSourceContainer *parent = categoryNode;
            if (location->m_subCategory != 0)
            {
                std::map<uint8_t, UIDataSourceContainer *>::iterator found = subNodes.find(location->m_subCategory);
                if (found == subNodes.end())
                {
                    UIDataSourceContainer *const sub = new UIDataSourceContainer;
                    sub->SetName(PlanetMapManager::findCategoryName(location->m_subCategory));
                    sub->SetProperty(cs_propLocalText, SwgCuiDatapadUtil::toUi(PlanetMapManagerClient::findCategoryString(location->m_subCategory)));
                    sub->SetPropertyBoolean(cs_propIsSubCategory, true);
                    sub->SetPropertyInteger(cs_propCategory, location->m_category);
                    sub->SetPropertyInteger(cs_propSubCategory, location->m_subCategory);
                    categoryNode->AddChild(sub);
                    found = subNodes.insert(std::make_pair(location->m_subCategory, sub)).first;
                }
                parent = found->second;
            }
            UIDataSourceContainer *const entry = new UIDataSourceContainer;
            entry->SetName(SwgCuiDatapadUtil::narrow(UIString(location->m_locationName.begin(), location->m_locationName.end())));
            entry->SetProperty(cs_propLocalText, SwgCuiDatapadUtil::toUi(PlanetMapManagerClient::getLocalizedEncoded(location->m_locationName)));
            entry->SetProperty(cs_propEntryName, SwgCuiDatapadUtil::toUi(location->m_locationName));
            entry->SetPropertyNarrow(cs_propEntryId, location->m_locationId.getValueString());
            entry->SetPropertyInteger(cs_propCategory, location->m_category);
            entry->SetPropertyInteger(cs_propSubCategory, location->m_subCategory);
            if (location->m_flags & 2)
                entry->SetProperty(cs_propIcon, m_iconActive);
            else if (location->m_flags & 1)
                entry->SetProperty(cs_propIcon, m_iconInactive);
            else
                entry->RemoveProperty(cs_propIcon);
            const float xy[2] = { location->m_location.x, location->m_location.y };
            entry->SetProperty(cs_propPosition, formatPosition(xy));
            parent->AddChild(entry);
        }
    }
    host.treeSetContainer(*m_tree, container, true);
    container->Detach(nullptr);

    // the entry that was selected before is selected again
    UIBaseObject *const last = container->GetObjectFromPath(m_lastLocationPath.c_str(), TUIDataSourceContainer);
    if (last)
    {
        int parentRow = 0;
        const int row = host.treeFindRowOfNode(*m_tree, last, &parentRow);
        if (row == 0)
        {
            if (!m_lastLocationPath.empty())
            {
                m_lastLocationPath.clear();
                host.treeSelectRow(*m_tree, -1);
                PlanetMapManagerClient::requestEntries();
            }
        }
        else
        {
            host.treeExpandRow(*m_tree, row);
            host.treeSelectRow(*m_tree, parentRow);
            host.treeShowRow(*m_tree, parentRow);
        }
    }
    updateMarkers();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the markers
void SwgCuiPlanetMap::recycleMarkers()
{
    const UIBaseObject::UIObjectList &children = m_pageMarkers->GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *const child = *i;
        if (child->IsA(TUIText))
        {
            child->Attach(nullptr);                                                                      // the pool holds one reference
            m_labelPool->push_back(static_cast<UIWidget *>(child));
        }
        else if (child->IsA(TUIButton))
        {
            child->Attach(nullptr);
            m_markerPool->push_back(static_cast<UIWidget *>(child));
        }
    }
    m_pageMarkers->Clear();
    m_markerLabels->clear();
}

void SwgCuiPlanetMap::applyNameVisibility()
{
    const bool showNames = m_checkShowNames->IsChecked();
    const UIBaseObject::UIObjectList &children = m_pageMarkers->GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *const child = *i;
        if (!child->IsA(TUIText))
            continue;
        int category = 0;
        child->GetPropertyInteger(cs_propCategory, category);
        // the whole int property is compared with the zero-extended city byte, not its low byte
        const bool enabled = !(!showNames && static_cast<unsigned>(category) != static_cast<unsigned>(PlanetMapManager::getCityCategory()));
        static_cast<UIWidget *>(child)->SetEnabled(enabled);
    }
}

void SwgCuiPlanetMap::updateMarkers()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    updatePlayerIcon();
    recycleMarkers();
    bool isSubCategory = false;
    bool isCategory = false;
    const uint8_t city = PlanetMapManager::getCityCategory();
    const uint8_t waypoint = PlanetMapManager::getWaypointCategory();
    const uint8_t poi = PlanetMapManager::getPoiCategory();
    const int row = host.treeGetSelectedRow(*m_tree);
    UIBaseObject *const node = host.treeGetNodeAt(*m_tree, row);
    uint8_t selectedCategory = 0;
    if (node)
    {
        node->GetPropertyBoolean(cs_propIsSubCategory, isSubCategory);
        node->GetPropertyBoolean(cs_propIsCategory, isCategory);
        std::string entryText;
        node->GetPropertyNarrow(cs_propEntryId, entryText);
        const NetworkId entryId(entryText);
        if (!isCategory && !isSubCategory)
        {
            UIString entryName;
            node->GetProperty(cs_propEntryName, entryName);                                              // the name is read and not used
        }
        int subCategory = 0;
        int category = 0;
        node->GetPropertyInteger(cs_propSubCategory, subCategory);
        node->GetPropertyInteger(cs_propCategory, category);
        selectedCategory = static_cast<uint8_t>(category);
        const bool entryOfWaypointCategory = !isCategory && !isSubCategory && selectedCategory == waypoint;
        addMarkers(static_cast<uint8_t>(category), static_cast<uint8_t>(subCategory), entryId, false, !entryOfWaypointCategory);
        addMarkers(poi, 0, NetworkId(), true, false);
    }
    if (m_checkShowCities->IsChecked() && selectedCategory != city)
        addMarkers(city, 0, NetworkId(), false, true);
    if (m_checkShowWaypoints->IsChecked() && selectedCategory != waypoint)
        addMarkers(waypoint, 0, NetworkId(), false, true);
    if (isSubCategory || isCategory || selectedCategory != waypoint)
        addMarkers(waypoint, 0, NetworkId(), true, false);
}

void SwgCuiPlanetMap::addMarkers(uint8_t category, uint8_t subCategory, const NetworkId &entry, bool skipInactive, bool skipActive)
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    const UISize extentSize = scrollExtentOf(*m_pagePlanet);
    const int extentX = extentSize.x;
    const int extentY = extentSize.y;

    PlanetMapManagerClient::MapLocationVector locations;
    PlanetMapManagerClient::getMapLocations(category, locations);
    UIButton *buttonTemplate = m_buttonSampleGeneric;
    const std::map<uint8_t, UIButton *>::const_iterator specific = m_categoryButtons->find(category);
    if (specific != m_categoryButtons->end())
        buttonTemplate = specific->second;
    // a city category is tested first and then only against the poi category
    //   (category != city && category == waypoint) || category == poi
    const bool isWaypointOrPoi = (category != PlanetMapManager::getCityCategory() && category == PlanetMapManager::getWaypointCategory())
                              || category == PlanetMapManager::getPoiCategory();

    for (PlanetMapManagerClient::MapLocationVector::const_iterator location = locations.begin(); location != locations.end(); ++location)
    {
        if (subCategory != 0 && subCategory != location->m_subCategory)
            continue;
        if (entry.getValue() != 0 && !(entry == location->m_locationId))
            continue;
        int pixel[2];
        const float xy[2] = { location->m_location.x, location->m_location.y };
        worldToMap2d(xy, pixel);
        if (pixel[0] < 0 || pixel[0] > extentX || pixel[1] < 0 || pixel[1] > extentY)
        {
            Warning("SwgCuiPlanetMap bad entry position [%s] [%5.0f,%5.0f] [%d,%d] pagesize=[%d,%d]", SwgCuiDatapadUtil::narrow(UIString(location->m_locationName.begin(), location->m_locationName.end())).c_str(),
                    static_cast<double>(location->m_location.x), static_cast<double>(location->m_location.y), pixel[0], pixel[1], extentX, extentY);
            continue;
        }
        ClientWaypointObject *waypoint = nullptr;
        if (isWaypointOrPoi)
        {
            waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(location->m_locationId));
            if (!waypoint)
            {
                Warning("SwgCuiPlanetMap placing marker for waypoint [%s] [%s] but no such waypoint found.", location->m_locationId.getValueString().c_str(),
                        SwgCuiDatapadUtil::narrow(UIString(location->m_locationName.begin(), location->m_locationName.end())).c_str());
            }
            else
            {
                if (waypoint->getColor() == "invisible")
                    continue;
                if (waypoint->isWaypointActive() ? skipActive : skipInactive)
                    continue;
            }
        }

        // a marker (button) and a label (text), taken from the pools or duplicated from the samples
        UIWidget *marker;
        if (m_markerPool->empty())
        {
            marker = static_cast<UIWidget *>(buttonTemplate->DuplicateObject());
            marker->Attach(nullptr);
            marker->AddCallback(this);
        }
        else
        {
            marker = m_markerPool->back();
            m_markerPool->pop_back();
        }
        UIText *label;
        if (m_labelPool->empty())
        {
            label = static_cast<UIText *>(m_textSample->DuplicateObject());
            label->SetPreLocalized(true);
            label->Attach(nullptr);
        }
        else
        {
            label = static_cast<UIText *>(m_labelPool->back());
            m_labelPool->pop_back();
        }
        marker->SetProperty(cs_propPosition, formatPosition(xy));
        marker->SetProperty(cs_propEntryName, SwgCuiDatapadUtil::toUi(location->m_locationName));
        marker->SetPropertyNarrow(cs_propEntryId, location->m_locationId.getValueString());
        (*m_markerLabels)[marker] = label;
        if (isWaypointOrPoi)
            m_pageMarkers->InsertChildAfter(marker, nullptr);
        else
            m_pageMarkers->AddChild(marker);
        m_pageMarkers->AddChild(label);
        marker->CopyPropertiesFrom(*buttonTemplate);
        marker->SetContextCapable(true, true);
        marker->Link();
        label->Link();
        marker->Detach(nullptr);
        label->Detach(nullptr);
        host.effectorCancel(*marker, *m_effectorWaypointFlash);
        marker->SetPropertyInteger(cs_propCategory, location->m_category);
        if (waypoint)
        {
            marker->SetColor(host.colorOfWaypoint(*waypoint), false);
            if (waypoint->isWaypointActive())
                host.effectorExecute(*marker, *m_effectorWaypointFlash);
        }
        else
            marker->SetColor(UIColor::white, false);
        marker->SetVisible(true);
        label->SetVisible(true);
        label->SetOpacity(0.0f);
        const bool namesHidden = !m_checkShowNames->IsChecked() && location->m_category != PlanetMapManager::getCityCategory();
        // twice: first the opposite state, then the wanted one, so that the OnEnable / OnDisable callbacks and effectors always run
        label->SetEnabled(namesHidden);
        label->SetEnabled(!namesHidden);
        label->SetLocalText(SwgCuiDatapadUtil::toUi(PlanetMapManagerClient::getLocalizedEncoded(location->m_locationName)));
        label->SizeToContent();                                                                          // laid out at the MAXIMUM width, then sized
        label->SetPropertyInteger(cs_propCategory, location->m_category);
        marker->SetLocation(UIPoint(pixel[0], pixel[1] - marker->GetSize().y), false);
        int labelX = pixel[0] - label->GetSize().x / 2;
        int labelY = pixel[1];
        if (labelX + label->GetSize().x > extentX)
            labelX = extentX - label->GetSize().x;
        if (labelY + label->GetSize().y > extentY)
            labelY = extentY - label->GetSize().y;
        labelX = labelX > 0 ? labelX : 0;
        labelY = labelY > 0 ? labelY : 0;
        label->SetLocation(UIPoint(labelX, labelY), false);
    }
    for (std::map<UIWidget *, UIWidget *>::iterator m = m_markerLabels->begin(); m != m_markerLabels->end(); ++m)
        m_pageMarkers->MoveChild(m->second, UIBaseObject::Top);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the popup menu
UIPopupMenu *SwgCuiPlanetMap::createPopup(const float position[2], const Unicode::String &name, const NetworkId &id)
{
    UIPopupMenu *const popup = new UIPopupMenu(&getPage());
    popup->AddCallback(this);
    UIBaseObject *popupStyle = nullptr;
    for (const UIWidget *w = m_pagePlanet; w && !popupStyle; w = w->GetParentWidget())
        popupStyle = w->GetPopupStyle();
    popup->SetStyle(static_cast<UIPopupMenuStyle *>(popupStyle));
    ClientWaypointObject *waypoint = nullptr;
    if (!name.empty())
        waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(id));
    UIDataSource *item;
    if (name.empty())
        item = popup->AddItem("label", StringId("planet_n", sceneId()).localize());
    else
        item = popup->AddItem("label", SwgCuiDatapadUtil::toUi(name));
    popup->SetOffsetIndex(1);
    if (item)
        item->SetPropertyBoolean(cs_propIsLabel, false);
    if (!waypoint)
    {
        popup->AddItem(cs_cmdCreate, SwgCuiDatapadUtil::toUi(SwgCuiDatapadStringIds::popup_waypoint_create().localize()));
    }
    else
    {
        if (waypoint->isWaypointActive())
            popup->AddItem(cs_cmdDeactivate, SwgCuiDatapadUtil::toUi(SwgCuiDatapadStringIds::popup_waypoint_deactivate().localize()));
        else
            popup->AddItem(cs_cmdActivate, SwgCuiDatapadUtil::toUi(SwgCuiDatapadStringIds::popup_waypoint_activate().localize()));
        if (!waypoint->isPoi() && !waypoint->isGroupWaypoint())                                          // neither of the two low flag bits
        {
            popup->AddItem(cs_cmdSetName, SwgCuiDatapadUtil::toUi(SwgCuiDatapadStringIds::popup_waypoint_set_name().localize()));
            popup->AddItem(cs_cmdDestroy, SwgCuiDatapadUtil::toUi(SwgCuiDatapadStringIds::popup_waypoint_destroy().localize()));
        }
    }
    popup->SetProperty(cs_propPosition, formatPosition(position));
    popup->SetProperty(cs_propEntryName, SwgCuiDatapadUtil::toUi(name));
    popup->SetPropertyNarrow(cs_propEntryId, id.getValueString());
    return popup;
}

void SwgCuiPlanetMap::OnPopupMenuSelection(UIWidget *context)
{
    UIPopupMenu *const popup = dynamic_cast<UIPopupMenu *>(context);
    if (!popup)
        return;
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIString positionText;
    float position[2] = { 0.0f, 0.0f };
    popup->GetProperty(cs_propPosition, positionText);
    parsePosition(positionText, position);
    UIString name;
    popup->GetProperty(cs_propEntryName, name);
    std::string idText;
    popup->GetPropertyNarrow(cs_propEntryId, idText);
    const NetworkId id(idText);
    const std::string &selected = popup->GetSelectedName();
    if (stringEquals(selected, cs_cmdCreate))
    {
        host.createWaypointAt(SwgCuiDatapadUtil::narrow(name), Vector(position[0], 0.0f, position[1]));
        return;
    }
    ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(id));
    if (!waypoint)
    {
        Warning("bad waypoint");
        return;
    }
    if (stringEquals(selected, cs_cmdDestroy))
        host.destroyObject(waypoint->getNetworkId(), false);
    else if (stringEquals(selected, cs_cmdActivate))
        host.setWaypointActive(*waypoint, true);
    else if (stringEquals(selected, cs_cmdDeactivate))
        host.setWaypointActive(*waypoint, false);
    else if (stringEquals(selected, cs_cmdSetName))
        host.promptRenameWaypoint(*waypoint, 0x32);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ input
void SwgCuiPlanetMap::centerOn(const int mousePoint[2], int sliderChange)
{
    // the point under the mouse becomes the centre of the page after the zoom
    pointToScale(mousePoint);
    m_offsetX = mousePoint[0] - m_pagePlanet->GetSize().x / 2;                                           // the mouse x of the message, not the content x
    m_offsetY = mousePoint[1] - m_pagePlanet->GetSize().y / 2;
    m_sliderZoom->SetValue(m_sliderZoom->GetValue() + sliderChange, true);
}

bool SwgCuiPlanetMap::OnMessage(UIWidget *context, const UIMessage &msg)
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    if (context == m_pagePlanet)
    {
        const UIPoint scroll = m_pagePlanet->GetScrollLocation();
        const int content[2] = { scroll.x + msg.MouseCoords.x, scroll.y + msg.MouseCoords.y };          // the scroll location plus the message coordinates
        switch (msg.Type)
        {
        case UIMessage::LeftMouseDoubleClick:                                                            // 0xb
        {
            const UIPoint point(content[0], content[1]);
            UIWidget *const hit = m_pagePlanet->GetWidgetFromPoint(point, true);
            if ((!hit || hit == m_pagePlanet) && m_sliderZoom->GetValue() > 0)
            {
                pointToScale(content);
                m_offsetX = msg.MouseCoords.x - m_pagePlanet->GetSize().x / 2;
                m_offsetY = msg.MouseCoords.y - m_pagePlanet->GetSize().y / 2;
                m_sliderZoom->SetValue(m_sliderZoom->GetValue() - 2, true);
                m_scrolling = true;
                return false;
            }
            break;
        }
        case UIMessage::MouseWheel:                                                                      // 0x15
            if (msg.Modifiers.LeftControl || msg.Modifiers.RightControl)                                 // the bytes at msg +6 / +7
            {
                pointToScale(content);
                m_offsetX = msg.MouseCoords.x - m_pagePlanet->GetSize().x / 2;
                m_offsetY = msg.MouseCoords.y - m_pagePlanet->GetSize().y / 2;
                m_sliderZoom->SetValue(m_sliderZoom->GetValue() - (static_cast<int>(msg.Data) * 10) / 10, true);
                return false;
            }
            break;
        case UIMessage::MouseMove:                                                                       // 0x12
        {
            float world[2];
            mapToWorld2d(content, world);
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%5.0f, %5.0f", static_cast<double>(world[0]), static_cast<double>(world[1]));
            m_textPosition->SetLocalText(SwgCuiDatapadUtil::widen(buffer));
            if (Object *const player = host.getPlayerObject())                                           // Game::getPlayer (not getClientPlayer)
            {
                const Vector playerPosition = player->getTransform_o2w().getPosition_p();
                const Vector2d from(playerPosition.x, playerPosition.z);
                const Vector2d to(world[0], world[1]);
                m_textHeadingRange->SetLocalText(SwgCuiDatapadUtil::toUi(PlanetMapManagerClient::localizeHeadingRange(from, to)));
            }
            break;
        }
        case UIMessage::MouseExit:                                                                       // 0x14
            clearText(*m_textPosition);
            clearText(*m_textHeadingRange);
            break;
        case UIMessage::ContextRequest:                                                                  // 0x16
        {
            const UIPoint point(content[0], content[1]);
            UIWidget *const hit = m_pagePlanet->GetWidgetFromPoint(point, true);
            if (!hit || hit == m_pagePlanet)
            {
                float world[2];
                mapToWorld2d(content, world);
                UIPopupMenu *const popup = createPopup(world, Unicode::String(), NetworkId());           // this, &pos, &empty
                const UIPoint worldLocation = m_pagePlanet->GetWorldLocation();
                popup->SetLocation(UIPoint(popup->GetOffset().x + worldLocation.x + msg.MouseCoords.x, popup->GetOffset().y + worldLocation.y + msg.MouseCoords.y), false);
                UIMenuContext::PushContextWidget(popup, 0, true);
                return false;
            }
            break;
        }
        case UIMessage::Character:                                                                       // 0x4
            if (msg.Keystroke == '-' || msg.Keystroke == '_')                                            // 0x2d, 0x5f
            {
                pointToScale(content);
                m_offsetX = msg.MouseCoords.x - m_pagePlanet->GetSize().x / 2;
                m_offsetY = msg.MouseCoords.y - m_pagePlanet->GetSize().y / 2;
                m_sliderZoom->SetValue(m_sliderZoom->GetValue() - 2, true);
            }
            else if (msg.Keystroke == '+' || msg.Keystroke == '=')                                       // 0x2b, 0x3d
            {
                pointToScale(content);
                m_offsetX = msg.MouseCoords.x - m_pagePlanet->GetSize().x / 2;
                m_offsetY = msg.MouseCoords.y - m_pagePlanet->GetSize().y / 2;
                m_sliderZoom->SetValue(m_sliderZoom->GetValue() + 2, true);
            }
            break;
        default:
            break;
        }
        return true;
    }

    if (context->GetParent() == m_pageMarkers && context->IsA(TUIButton))
    {
        switch (msg.Type)
        {
        case UIMessage::ContextRequest:                                                                  // 0x16
        {
            UIString positionText;
            float position[2] = { 0.0f, 0.0f };
            context->GetProperty(cs_propPosition, positionText);
            parsePosition(positionText, position);
            UIString name;
            context->GetProperty(cs_propEntryName, name);
            std::string idText;
            context->GetPropertyNarrow(cs_propEntryId, idText);
            const NetworkId id(idText);
            UIPopupMenu *const popup = createPopup(position, name, id);
            const UIPoint worldLocation = context->GetWorldLocation();
            popup->SetLocation(UIPoint(popup->GetOffset().x + worldLocation.x + msg.MouseCoords.x, popup->GetOffset().y + worldLocation.y + msg.MouseCoords.y), false);
            UIMenuContext::PushContextWidget(popup, 0, true);
            return false;
        }
        case UIMessage::MouseEnter:                                                                      // 0x13
        {
            const std::map<UIWidget *, UIWidget *>::iterator found = m_markerLabels->find(context);
            if (found != m_markerLabels->end())
                found->second->SetEnabled(true);
            break;
        }
        case UIMessage::MouseExit:                                                                       // 0x14
        {
            const std::map<UIWidget *, UIWidget *>::iterator found = m_markerLabels->find(context);
            if (found != m_markerLabels->end())
            {
                int category = 0;
                context->GetPropertyInteger(cs_propCategory, category);
                // the whole int is compared with the zero-extended city byte
                const bool hide = !m_checkShowNames->IsChecked() && static_cast<unsigned>(category) != static_cast<unsigned>(PlanetMapManager::getCityCategory());
                found->second->SetEnabled(!hide);
            }
            break;
        }
        default:
            break;
        }
        return true;
    }

    if (context == m_tree)
    {
        if (msg.Type == UIMessage::LeftMouseDoubleClick)                                                 // 0xb
        {
            const int row = host.treeGetSelectedRow(*m_tree);
            UIBaseObject *const node = host.treeGetNodeAt(*m_tree, row);
            if (node)
            {
                UIString positionText;
                if (node->GetProperty(cs_propPosition, positionText))
                {
                    float position[3] = { 0.0f, 0.0f, 0.0f };
                    parseVector3(positionText, position);                                                // the Position of an entry holds two numbers: this parse fails and the target stays at the origin
                    int pixel[2];
                    worldToMap(Vector(position[0], position[1], position[2]), pixel);
                    pointToScale(pixel);
                    m_offsetX = 0;                                                                       // copied from the global (a zero point)
                    m_offsetY = 0;
                    m_scrolling = true;
                    m_sliderZoom->SetValue(m_sliderZoom->GetValue() + 2, true);
                    return false;
                }
            }
        }
        else if (msg.Type == UIMessage::ContextRequest)                                                  // 0x16
        {
            int row = -1;
            if (host.treeHitTest(*m_tree, msg.MouseCoords, row))                                         // tree, &mouse, &row, 0
            {
                UIBaseObject *const node = host.treeGetNodeAt(*m_tree, row);
                if (node)
                {
                    UIString positionText;
                    if (node->GetProperty(cs_propPosition, positionText))
                    {
                        float position[2] = { 0.0f, 0.0f };
                        parsePosition(positionText, position);
                        UIString name;
                        // only an entry with a name gets a menu (GetProperty(EntryName) succeeded and the name is not empty)
                        if (!node->GetProperty(cs_propEntryName, name) || name.empty())
                            return true;
                        std::string idText;
                        node->GetPropertyNarrow(cs_propEntryId, idText);
                        const NetworkId id(idText);
                        UIPopupMenu *const popup = createPopup(position, name, id);
                        const UIPoint worldLocation = m_tree->GetWorldLocation();
                        popup->SetLocation(UIPoint(popup->GetOffset().x + worldLocation.x + msg.MouseCoords.x, popup->GetOffset().y + worldLocation.y + msg.MouseCoords.y), false);
                        UIMenuContext::PushContextWidget(popup, 0, true);
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

void SwgCuiPlanetMap::OnButtonPressed(UIWidget *context)
{
    if (context->GetParent() == m_pageMarkers)
    {
        // a marker was pressed: its bottom edge becomes the centre of the page and the map zooms in
        const int point[2] = { context->GetLocation().x, context->GetLocation().y + context->GetSize().y };
        pointToScale(point);
        m_offsetX = (point[0] - m_pagePlanet->GetScrollLocation().x) - m_pagePlanet->GetSize().x / 2;
        m_offsetY = (point[1] - m_pagePlanet->GetScrollLocation().y) - m_pagePlanet->GetSize().y / 2;
        m_sliderZoom->SetValue(m_sliderZoom->GetValue() - 2, true);
        return;
    }
    if (context == m_buttonRefresh)
        PlanetMapManagerClient::requestEntries();
}

void SwgCuiPlanetMap::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkShowNames)
        applyNameVisibility();
    else if (context == m_checkShowCities || context == m_checkShowWaypoints)
        updateMarkers();
}

void SwgCuiPlanetMap::OnCheckboxUnset(UIWidget *context)
{
    OnCheckboxSet(context);
}

void SwgCuiPlanetMap::OnSliderbarChanged(UIWidget *context)
{
    if (context == m_sliderZoom)
        resize();
}

void SwgCuiPlanetMap::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_tree)
        return;
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    UIDataSourceContainer *const container = host.treeGetContainer(*m_tree);
    const int row = host.treeGetSelectedRow(*m_tree);
    UIBaseObject *const node = host.treeGetNodeAt(*m_tree, row);
    if (node && container)
        container->GetPathTo(m_lastLocationPath, node);
    else
        m_lastLocationPath.clear();
    updateMarkers();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ receivers
void SwgCuiPlanetMap::onContainerChanged(const std::pair<ClientObject *, ClientObject *> &msg)
{
    CreatureObject *const player = DatapadExternals::hooks().getPlayerCreature();
    if (player && player->getDatapad() == msg.first)
        refreshTree();
}

void SwgCuiPlanetMap::onLocationsRequested(const bool &)
{
    m_buttonRefresh->SetVisible(false);
}

void SwgCuiPlanetMap::onLocationsReceived(const bool &)
{
    m_buttonRefresh->SetVisible(true);
    refreshTree();
}

void SwgCuiPlanetMap::onNameChanged(const ClientObject &object)
{
    if (dynamic_cast<const ClientWaypointObject *>(&object))
        updateMarkers();
}

void SwgCuiPlanetMap::onWaypointChanged(const ClientWaypointObject &)
{
    updateMarkers();
}
