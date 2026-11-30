// SwgCuiGroundRadar.cpp -- see SwgCuiGroundRadar.h.
#include "SwgCuiGroundRadar.h"
#include "Log.h"

#include "ClientObject.h"
#include "ClientTextManager.h"
#include "ClientProceduralTerrainAppearance.h"
#include "ClientWaypointObject.h"
#include "Colors.h"
#include "CuiMediatorHost.h"
#include "CuiWidgetGroundRadar.h"
#include "CuiWorkspaceIcon.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "Game.h"
#include "GroundRadarCrtFormat.h"
#include "Object.h"
#include "SwgCuiGroundRadarBlipPane.h"
#include "SwgCuiGroundRadarWaypointPane.h"
#include "Transform.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIImage.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

const char *const SwgCuiGroundRadar::MediatorName = "SwgCuiGroundRadar";
const char *const SwgCuiGroundRadar::ActionNames::radarRangeDecrease = "radarRangeDecrease";
const char *const SwgCuiGroundRadar::ActionNames::radarRangeIncrease = "radarRangeIncrease";
const char *const SwgCuiGroundRadar::ActionNames::radarConMode = "radarConMode";
const char *const SwgCuiGroundRadar::SettingNames::range = "range";
const char *const SwgCuiGroundRadar::SettingNames::conMode = "conMode";
const char *const SwgCuiGroundRadar::SoundNames::zoomIn = "item_zoom_in_st";
const char *const SwgCuiGroundRadar::SoundNames::zoomOut = "item_zoom_out_st";

namespace
{
    // the per planet range limits (statics) -
    struct RadarMinMaxRange
    {
        int minRange;       // node +0x1c
        int maxRange;       // node +0x20
    };
    const int kDefaultMaxRadarRange = 0x400;
    const int kDefaultMinRadarRange = 0x20;
    typedef std::map<std::string, RadarMinMaxRange> RadarMinMaxRangeList;
    RadarMinMaxRangeList s_radarMinMaxRangeList;
    int s_currentMaxRadarRange = kDefaultMaxRadarRange;
    int s_currentMinRadarRange = kDefaultMinRadarRange;

    const char *const kRadarRangeTable = "datatables/radar/radar_range.iff";

    // ---- the texts -------------------------------------------------------------------------------------------------------------------------------------------------------------
    UIString s_toolTip;
    UIString toUIString(const char *narrow) { return UIUnicode::narrowToWide(narrow); }

    UIString numberText(long value)
    {
        char buffer[0x40];
        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));
        return toUIString(buffer);
    }

    UIString colorCode(const PackedRgb &color) { return ClientTextManager::getColorCode(color); }

    // Unicode::narrowToWide of the output of _vsnprintf(buffer, 0x7f): an output of 0x7f characters or more is cut to 0x7e characters plus '+'
    UIString truncatedWide(std::string text)
    {
        if (text.size() >= 0x7f)
            text = text.substr(0, 0x7e) + "+";
        return toUIString(text.c_str());
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the range limits

void SwgCuiGroundRadar::loadRadarMinMaxRangeList()
{
    if (!s_radarMinMaxRangeList.empty())
        return;
    DataTable *const table = DataTableManager::getTable(kRadarRangeTable, true);
    if (!table)
    {
        Warning("loadRadarMinMaxRangeList() - unable to load data table (%s)", kRadarRangeTable);
        return;
    }
    const int rows = table->getNumRows();
    for (int row = 0; row < rows; ++row)
    {
        RadarMinMaxRange range;
        range.minRange = table->getIntValue("MinRadarRange", row);
        range.maxRange = table->getIntValue("MaxRadarRange", row);
        if (range.minRange == -1)
            range.minRange = kDefaultMinRadarRange;
        if (range.maxRange == -1)
            range.maxRange = kDefaultMaxRadarRange;
        s_radarMinMaxRangeList[table->getStringValue("Planet", row)] = range;                     // the find / insert / assign
    }
    DataTableManager::close(kRadarRangeTable);
}

void SwgCuiGroundRadar::updateRadarMinMaxRange()
{
    const RadarMinMaxRangeList::const_iterator it = s_radarMinMaxRangeList.find(Game::getSceneId());
    if (it != s_radarMinMaxRangeList.end())
    {
        s_currentMaxRadarRange = it->second.maxRange;
        s_currentMinRadarRange = it->second.minRange;
    }
    else
    {
        s_currentMaxRadarRange = kDefaultMaxRadarRange;
        s_currentMinRadarRange = kDefaultMinRadarRange;
    }
}

int SwgCuiGroundRadar::getCurrentMinRadarRange() { return s_currentMinRadarRange; }
int SwgCuiGroundRadar::getCurrentMaxRadarRange() { return s_currentMaxRadarRange; }

void SwgCuiGroundRadar::resetRadarRangeListForTest()
{
    s_radarMinMaxRangeList.clear();
    s_currentMaxRadarRange = kDefaultMaxRadarRange;
    s_currentMinRadarRange = kDefaultMinRadarRange;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the action

bool SwgCuiGroundRadar::SwgCuiGroundRadarAction::performAction(const std::string &id, const UIString &params) const
{
    if (id == ActionNames::radarRangeDecrease)                         // the byte compares against
    {
        m_radar.zoomIn();
        return true;
    }
    if (id == ActionNames::radarRangeIncrease)
    {
        m_radar.zoomOut();
        return true;
    }
    if (id == ActionNames::radarConMode)
    {
        const std::string narrow = UIUnicode::wideToNarrow(params);
        m_radar.setConMode(std::atoi(narrow.c_str()) != 0);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// construction

SwgCuiGroundRadar::SwgCuiGroundRadar(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_radarCompass(nullptr),
  m_radarCompassTop(nullptr),
  m_groundRadar(nullptr),
  m_rangeIndicatorText(nullptr),
  m_regionIndicatorText(nullptr),
  m_lastRadarUpdate(0.0f),
  m_topZoomButton(nullptr),
  m_bottomZoomButton(nullptr),
  m_iconImage(nullptr),
  m_blipImage(nullptr),
  m_blipPane(nullptr),
  m_waypointPane(nullptr),
  m_radarRange(0x40),
  m_radarDirty(1.0f),
  m_action(nullptr),
  m_textLat(nullptr),
  m_textHeight(nullptr),
  m_textLong(nullptr),
  m_lastCoord(-99999, -99999),                                         // 0xfffe7961
  m_previousPageSize(0, 0),
  m_pageSquare(nullptr),
  m_conModeCheckbox(nullptr),
  m_conMode(false),
  m_lastRegion()
{
    UIWidget *widget = nullptr;
    getCodeDataObject(TUIWidget, widget, "RadarWidget", false);
    m_groundRadar = dynamic_cast<CuiWidgetGroundRadar *>(widget);

    getCodeDataObject(TUIImage, m_radarCompass, "RadarCompass", false);
    getCodeDataObject(TUIImage, m_radarCompassTop, "RadarCompassTop", false);
    getCodeDataObject(TUIText, m_rangeIndicatorText, "RangeIndicator", false);
    getCodeDataObject(TUIText, m_regionIndicatorText, "RegionIndicator", false);
    getCodeDataObject(TUIButton, m_topZoomButton, "ZoomTop", false);
    getCodeDataObject(TUIButton, m_bottomZoomButton, "ZoomBottom", false);
    getCodeDataObject(TUIText, m_textLat, "textLat", false);
    getCodeDataObject(TUIText, m_textHeight, "textHeight", false);
    getCodeDataObject(TUIText, m_textLong, "textLong", false);
    getCodeDataObject(TUIPage, m_pageSquare, "square", false);
    getCodeDataObject(TUICheckbox, m_conModeCheckbox, "conMode", false);

    UIImage *iconImage = nullptr;
    getCodeDataObject(TUIImage, iconImage, "iconImage", false);
    m_iconImage = dynamic_cast<UIImage *>(iconImage->DuplicateObject());                           // vtable +0x6c
    iconImage->SetVisible(false);                                                                  // vtable +0xb4

    UIImage *arrowImage = nullptr;
    UIImage *arrowWaypointImage = nullptr;
    UIImage *arrowBracket = nullptr;
    UIImage *arrowGroupImage = nullptr;
    getCodeDataObject(TUIImage, arrowImage, "arrow", false);
    getCodeDataObject(TUIImage, arrowWaypointImage, "arrowWaypoint", false);
    getCodeDataObject(TUIImage, arrowBracket, "arrowBracket", false);
    getCodeDataObject(TUIImage, arrowGroupImage, "arrowGroup", false);

    // "effectorWaypoint" (a ColorEffector) is run on the waypoint arrow.  The effector classes are not implemented: the lookup is optional here and the
    // execution goes through the executeEffector hook
    UIBaseObject *effectorWaypoint = nullptr;
    getCodeDataObject(TUIColorEffector, effectorWaypoint, "effectorWaypoint", true);
    if (effectorWaypoint)
        SwgCuiGroundRadarHost::executeEffector(*arrowWaypointImage, *effectorWaypoint);
    else
        SwgCuiGroundRadarHost::reportUnimplemented("SwgCuiGroundRadar: the effectorWaypoint ColorEffector object is not available (UIColorEffector is not reconstructed)");

    arrowImage->SetVisible(false);
    arrowWaypointImage->SetVisible(false);
    arrowBracket->SetVisible(false);
    arrowGroupImage->SetVisible(false);

    m_textLong->SetPreLocalized(true);
    m_textHeight->SetPreLocalized(true);
    m_textLat->SetPreLocalized(true);

    getPage().SetVisible(true);                                                                    // vtable +0xb4
    setLockedAspectRatio(UIFloatPoint::one);

    UIWidget *const blipPaneParent = arrowImage->GetParentWidget();
    blipPaneParent->SetVisible(false);

    // the waypoint layer: a new pane before the blip pane parent that takes over its packing and rectangle
    WaypointPane *const waypointPane = new WaypointPane(*m_groundRadar, *arrowImage, *arrowWaypointImage, *arrowGroupImage, *arrowBracket);
    m_pageSquare->InsertChildBefore(waypointPane, blipPaneParent);                                 // vtable +0xe4
    {
        UIString value;
        blipPaneParent->GetProperty(UIWidget::PropertyName::PackSize, value);
        waypointPane->SetProperty(UIWidget::PropertyName::PackSize, value);
        blipPaneParent->GetProperty(UIWidget::PropertyName::PackLocation, value);
        waypointPane->SetProperty(UIWidget::PropertyName::PackLocation, value);
        waypointPane->SetRect(blipPaneParent->GetRect());                                          // vtable +0x74
    }
    m_waypointPane = waypointPane;

    // the blip layer
    {
        UIImage *blip = nullptr;
        UIImage *blipCorpse = nullptr;
        UIImage *blipWaypoint = nullptr;
        UIImage *blipStructure = nullptr;
        UIImage *blipBracket = nullptr;
        UIImage *blipGroup = nullptr;
        UIImage *blipRing = nullptr;
        getCodeDataObject(TUIImage, blip, "blipDefault", false);
        getCodeDataObject(TUIImage, blipCorpse, "blipCorpse", false);
        getCodeDataObject(TUIImage, blipWaypoint, "blipWaypoint", false);
        getCodeDataObject(TUIImage, blipStructure, "blipStructure", false);
        getCodeDataObject(TUIImage, blipBracket, "blipBracket", false);
        getCodeDataObject(TUIImage, blipGroup, "blipGroup", false);
        getCodeDataObject(TUIImage, blipRing, "blipRing", false);
        if (effectorWaypoint)
            SwgCuiGroundRadarHost::executeEffector(*blipWaypoint, *effectorWaypoint);

        BlipPane *const blipPane = new BlipPane(*m_groundRadar, *blip, *blipCorpse, *blipWaypoint, *blipStructure, *blipBracket, *blipGroup, *blipRing, *waypointPane, getConMode());
        m_pageSquare->InsertChildAfter(blipPane, waypointPane);                                    // vtable +0xe8
        UIString value;
        blipPaneParent->GetProperty(UIWidget::PropertyName::PackSize, value);
        blipPane->SetProperty(UIWidget::PropertyName::PackSize, value);
        blipPaneParent->GetProperty(UIWidget::PropertyName::PackLocation, value);
        blipPane->SetProperty(UIWidget::PropertyName::PackLocation, value);
        blipPane->SetRect(blipPaneParent->GetRect());
        m_blipPane = blipPane;
    }

    // the workspace icon
    CuiWorkspaceIcon *const icon = new CuiWorkspaceIcon(this);
    icon->SetName("RadarIcon");                                                                    // string
    icon->SetSize(UISize(0x20, 0x20));                                                             // vtable +0x78
    icon->SetBackgroundColor(UIColor(0, 0, 0, 0x32));
    icon->SetLocation(0, 0x40, false);
    m_iconImage->SetSize(icon->GetSize());
    m_iconImage->SetLocation(0, 0, false);
    m_iconImage->SetProperty(UIWidget::PropertyName::PackSize, toUIString("1,1"));
    icon->AddChild(m_iconImage);                                                                   // vtable +0x40
    m_iconImage->Link();                                                                           // vtable +0x68
    setIcon(icon, icon);

    // the actions
    m_action = new SwgCuiGroundRadarAction(*this);
    SwgCuiGroundRadarHost::addAction(ActionNames::radarRangeDecrease, m_action, false);
    SwgCuiGroundRadarHost::addAction(ActionNames::radarRangeIncrease, m_action, false);
    SwgCuiGroundRadarHost::addAction(ActionNames::radarConMode, m_action, false);

    registerMediatorObject(*m_topZoomButton, true);
    registerMediatorObject(*m_bottomZoomButton, true);
    registerMediatorObject(*m_conModeCheckbox, true);
    registerMediatorObject(getPage(), true);

    loadRadarMinMaxRangeList();
}

SwgCuiGroundRadar::~SwgCuiGroundRadar()
{
    SwgCuiGroundRadarHost::setTooltipCallback(getPage(), nullptr);     // *(page + 0xfc) = 0
    SwgCuiGroundRadarHost::removeAction(m_action);
    delete m_action;                                                   // vtable [0] with 1
    m_action = nullptr;
    m_groundRadar = nullptr;
    m_radarCompass = nullptr;
    m_radarCompassTop = nullptr;
    m_rangeIndicatorText = nullptr;
    m_regionIndicatorText = nullptr;
    m_topZoomButton = nullptr;
    m_bottomZoomButton = nullptr;
    m_textLat = nullptr;
    m_textHeight = nullptr;
    m_textLong = nullptr;
}

SwgCuiGroundRadar *SwgCuiGroundRadar::createForHud(UIPage &radarPage)      // the steps of around the constructor
{
    SwgCuiGroundRadar *const radar = new SwgCuiGroundRadar(radarPage);
    radar->setSettingsAutoSizeLocation(true, true);
    radar->setStickyVisible(true);
    radar->fetch();
    radar->activate();
    return radar;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// events

void SwgCuiGroundRadar::OnCheckboxSet(UIWidget *context)
{
    if (context == m_conModeCheckbox)
        SwgCuiGroundRadarHost::performAction(ActionNames::radarConMode, toUIString("1"));
}

void SwgCuiGroundRadar::OnCheckboxUnset(UIWidget *context)
{
    if (context == m_conModeCheckbox)
        SwgCuiGroundRadarHost::performAction(ActionNames::radarConMode, toUIString("0"));
}

bool SwgCuiGroundRadar::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == &getPage() && msg.Type == UIMessage::MouseWheel && (msg.Modifiers.LeftControl || msg.Modifiers.RightControl))
    {
        if (msg.Data > 0)
            zoomIn();
        else if (msg.Data < 0)
            zoomOut();
        return false;
    }
    return true;
}

void SwgCuiGroundRadar::performActivate()
{
    setIsUpdating(true);
    updateRadarMinMaxRange();
    if (m_blipPane)
        m_blipPane->resetSearchCache();
    SwgCuiGroundRadarHost::setTooltipCallback(getPage(), this);        // page +0xfc = this + 0x88
}

void SwgCuiGroundRadar::performDeactivate()
{
    setIsUpdating(false);
    SwgCuiGroundRadarHost::setTooltipCallback(getPage(), nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the radar

void SwgCuiGroundRadar::setAngle(float theta, bool force)
{
    m_groundRadar->setAngle(theta, force);
    static bool s_oneOverTwoPiReady = false;                           // bit 0
    static float s_oneOverTwoPi = 0.0f;                                // 1.0f / PI_TIMES_2 (the float pi doubled)
    const X87::Rounder r;
    if (!s_oneOverTwoPiReady)
    {
        s_oneOverTwoPiReady = true;
        s_oneOverTwoPi = static_cast<float>(r(1.0 / static_cast<double>(6.28318548f)));
    }
    const float uiRotation = static_cast<float>(-r(static_cast<double>(s_oneOverTwoPi) * static_cast<double>(theta)));
    m_radarCompass->SetRotation(uiRotation);                           // *(widget + 0x4c)
    m_radarCompassTop->SetRotation(uiRotation);
    m_iconImage->SetRotation(uiRotation);
}

void SwgCuiGroundRadar::onSceneChanged()
{
    updateRadarMinMaxRange();
    if (s_currentMaxRadarRange < m_radarRange)
    {
        m_radarRange = s_currentMaxRadarRange;
        m_radarDirty = 1.0f;
        saveSettings();                                                // vtable +0x14
    }
    else if (m_radarRange < s_currentMinRadarRange)
    {
        m_radarRange = s_currentMinRadarRange;
        m_radarDirty = 1.0f;
        saveSettings();
    }
}

void SwgCuiGroundRadar::zoomIn()
{
    if (s_currentMinRadarRange < m_radarRange)
    {
        m_radarRange = m_radarRange / 2;
        m_radarDirty = 1.0f;
        SwgCuiGroundRadarHost::playSound(SoundNames::zoomIn);
        saveSettings();
    }
}

void SwgCuiGroundRadar::zoomOut()
{
    if (m_radarRange < s_currentMaxRadarRange)
    {
        m_radarRange = m_radarRange * 2;
        m_radarDirty = 1.0f;
        SwgCuiGroundRadarHost::playSound(SoundNames::zoomOut);
        saveSettings();
    }
}

void SwgCuiGroundRadar::setConMode(bool conMode)
{
    m_conMode = conMode;
    m_radarDirty = 1.0f;
    saveSettings();
}

void SwgCuiGroundRadar::updateRadar(const Vector &pos, ClientProceduralTerrainAppearance *appearance, bool force)
{
    if (!getPage().IsVisible())                                        // page +0x7c & 1
        return;

    const float range = static_cast<float>(m_radarRange);              // [ebp-0x14]

    const bool terrainEnabled = SwgCuiGroundRadarHost::getGroundRadarTerrainEnabled();
    // the radar widget is enabled for the terrain preference; a newly enabled widget forces a new texture (also when it was visible before)
    const bool widgetEnabled = m_groundRadar->IsEnabled();
    const bool forced = (terrainEnabled && !widgetEnabled) ? true : force;
    m_groundRadar->SetEnabled(terrainEnabled);

    const bool dirty = m_radarDirty != 0.0f;
    {
        // diagnostic (not in the original), added when the radar showed its blips without the terrain image: log the inputs once
        static bool s_reported = false;
        if (!s_reported)
        {
            s_reported = true;
            Log::write("[radardiag] terrainEnabled=%d widgetEnabled=%d appearance=%p range=%g", terrainEnabled ? 1 : 0, widgetEnabled ? 1 : 0,
                         static_cast<const void *>(appearance), static_cast<double>(range));
        }
    }
    if (forced || dirty)
    {
        if (m_blipPane)
            m_blipPane->setConMode(getConMode());
    }

    if (m_groundRadar->updateRadarShader(pos, range, appearance, forced || dirty))
        m_lastRadarUpdate = SwgCuiGroundRadarHost::getElapsedTime();

    if (forced || dirty)
        m_rangeIndicatorText->SetText(toUIString((GroundRadarCrtFormat::fixed(range, 0, 1) + " m").c_str()));       // the original formats with "%1.0f m"

    // the region
    StringId region;
    SwgCuiGroundRadarHost::getLastCurrentRegion(region);
    if (!(region == m_lastRegion))
    {
        m_lastRegion = region;
        UIString regionText;
        if (region.isValid())
            regionText = region.localize();
        m_regionIndicatorText->SetText(regionText);
    }

    // the coordinates: GroundZoneManager::transformWorldLocationToZoneLocation copies the position
    const long x = UIFtol(pos.x);                                                                    // the position (x, y, z) truncated to integers
    const long y = UIFtol(pos.y);
    const long z = UIFtol(pos.z);
    if (m_lastCoord.x != x)
        m_textLong->SetLocalText(numberText(x));                                                      // "%d"
    m_textHeight->SetLocalText(numberText(y));
    if (m_lastCoord.y != z)
        m_textLat->SetLocalText(numberText(z));
    m_lastCoord = UIPoint(x, z);
    m_radarDirty = 0.0f;
}

void SwgCuiGroundRadar::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    // keep the radar square centered in the page when the page changed its size
    if (getPage().GetSize().x != m_previousPageSize.x || getPage().GetSize().y != m_previousPageSize.y)
    {
        UIWidget *const parent = m_pageSquare->GetParentWidget();
        long edge = parent->GetSize().x;
        if (parent->GetSize().y < edge)
            edge = parent->GetSize().y;
        m_pageSquare->SetSize(UISize(edge, edge));                     // vtable +0x78
        m_pageSquare->Center();
        m_pageSquare->ForcePackChildren();
        m_previousPageSize = getPage().GetSize();
    }

    // the radar angle follows the camera: theta of the camera's frame k (atan2(x, z) of the third matrix column)
    if (Object *const camera = Game::getCamera())
    {
        const Transform &t = camera->getTransform_o2w();
        const Vector k = t.getLocalFrameK_p();
        const float theta = static_cast<float>(std::atan2(static_cast<double>(k.x), static_cast<double>(k.z)));       // fpatan(+8, +0x28)
        setAngle(theta, false);
    }

    ClientProceduralTerrainAppearance *const appearance = SwgCuiGroundRadarHost::getTerrainAppearance();
    if (Object *const player = Game::getPlayer())
    {
        const X87::Rounder r;
        const bool staleRadar = r(static_cast<double>(m_lastRadarUpdate) + 3.0) < static_cast<double>(SwgCuiGroundRadarHost::getElapsedTime());
        const Vector position = player->getTransform_o2w().getPosition_p();
        updateRadar(position, appearance, staleRadar);
    }
}

void SwgCuiGroundRadar::saveSettings() const
{
    CuiMediator::saveSettings();
    SwgCuiGroundRadarHost::settingsSaveInteger(getMediatorDebugName(), SettingNames::range, m_radarRange);
    SwgCuiGroundRadarHost::settingsSaveBoolean(getMediatorDebugName(), SettingNames::conMode, m_conMode);
}

void SwgCuiGroundRadar::loadSettings()
{
    CuiMediator::loadSettings();
    int range = 0;
    if (SwgCuiGroundRadarHost::settingsLoadInteger(getMediatorDebugName(), SettingNames::range, range))
    {
        if (range < s_currentMinRadarRange)
            range = s_currentMinRadarRange;
        else if (s_currentMaxRadarRange < range)
            range = s_currentMaxRadarRange;
        m_radarRange = range;
        m_radarDirty = 1.0f;
    }
    bool conMode = false;
    if (SwgCuiGroundRadarHost::settingsLoadBoolean(getMediatorDebugName(), SettingNames::conMode, conMode))
    {
        m_conMode = conMode;
        m_conModeCheckbox->SetChecked(conMode, true);
        m_radarDirty = 1.0f;
    }
}

const UIString &SwgCuiGroundRadar::getTooltip(const UIPoint &point)
{
    s_toolTip.clear();                                                 // assigned from the empty string
    if (!m_blipPane)
        return s_toolTip;

    const UIRect worldRect = getPage().GetWorldRect();
    const UIPoint cursor(point.x + worldRect.left - 4, point.y + worldRect.top - 4);       // 4, 4: the offset between the radar page and its parent
    UIColor color;
    const ClientObject *const object = m_blipPane->getToolTipObjectAtPoint(cursor, color);
    if (!object)
        return s_toolTip;

    UIString header;
    UIString description;
    UIString attributes;
    if (!SwgCuiGroundRadarHost::formatObjectDescription(object->getNetworkId(), header, description, attributes))
        return s_toolTip;

    s_toolTip = colorCode(PackedRgb(color.r, color.g, color.b));
    s_toolTip += header;
    if (!description.empty() && description != header && header.find(description) == UIString::npos && description.find(header) == UIString::npos)
    {
        s_toolTip += colorCode(PackedRgb::solidWhite);
        s_toolTip += toUIString("\n");
        s_toolTip += description;
    }
    s_toolTip += colorCode(PackedRgb::solidGreen);

    // the object's position: a waypoint's location, else the world position
    Vector position;
    if (const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>(object))
        position = waypoint->getLocation();                                                     // +0x2e4
    else
        position = object->getTransform_o2w().getPosition_p();
    {
        char buffer[0x80];
        const int n = std::snprintf(buffer, sizeof(buffer), "\nLocation: %d, %d, %d", static_cast<int>(UIFtol(position.x)), static_cast<int>(UIFtol(position.y)),
                                    static_cast<int>(UIFtol(position.z)));
        if (n >= 0x7f || n < 0)
        {
            buffer[0x7e] = '+';
            buffer[0x7f] = '\0';
        }
        s_toolTip += toUIString(buffer);
    }

    if (Object *const player = Game::getPlayer())
    {
        const X87::Rounder r;
        const Vector playerPosition = player->getTransform_o2w().getPosition_p();
        // Vector::magnitudeBetweenSquared in the order z, y, x
        const double dx = r(static_cast<double>(playerPosition.x) - position.x);
        const double dy = r(static_cast<double>(playerPosition.y) - position.y);
        const double dz = r(static_cast<double>(playerPosition.z) - position.z);
        const double squared = r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
        const double distance = r(std::sqrt(squared));                                          // fsqrt
        s_toolTip += truncatedWide("\nDistance: " + GroundRadarCrtFormat::fixed(distance, 2));         // "\nDistance: %.2f"
    }
    return s_toolTip;
}
