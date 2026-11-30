// SwgCuiSpaceRadar.cpp -- see SwgCuiSpaceRadar.h.
#include "SwgCuiSpaceRadar.h"
#include "SpaceRadarServices.h"

#include "CreatureObject.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiSoundManager.h"
#include "CuiWorkspaceIcon.h"
#include "Fatal.h"
#include "Game.h"
#include "PlanetMapManager.h"
#include "PlayerShipController.h"
#include "ShipObject.h"
#include "SwgCuiSpaceRadarPlanar.h"
#include "SwgCuiSpaceRadarSpherical.h"
#include "SwgCuiSpaceRadarSpherical2.h"
#include "Transform.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>

const char *const SwgCuiSpaceRadar::MediatorName = "SwgCuiSpaceRadar";
const char *const SwgCuiSpaceRadar::SettingRange = "range";
const char *const SwgCuiSpaceRadar::ActionRadarRangeDecrease = "radarRangeDecrease";
const char *const SwgCuiSpaceRadar::ActionRadarRangeIncrease = "radarRangeIncrease";
const char *const SwgCuiSpaceRadar::SoundZoomIn = "item_zoom_in_st";
const char *const SwgCuiSpaceRadar::SoundZoomOut = "item_zoom_out_st";
const char *const SwgCuiSpaceRadar::RadarSphericalPage = "radarSpherical";
const char *const SwgCuiSpaceRadar::RadarSpherical2Page = "radarSpherical2";
const char *const SwgCuiSpaceRadar::RadarPlanarPage = "radarPlanar";

namespace
{
    // the TangibleObject condition bit C_docking: the ship is docking
    const unsigned int kConditionDocking = 0x10000u;

    UIString numberText(long value)
    {
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));
        return Unicode::narrowToWide(std::string(buffer));
    }

    template <class T> T clampValue(T low, T value, T high) { return value < low ? low : (value > high ? high : value); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the action

bool SwgCuiSpaceRadar::SwgCuiSpaceRadarAction::performAction(const std::string &id, const Unicode::String &) const
{
    if (id == ActionRadarRangeDecrease)                         // the byte compare against
    {
        m_radar.zoomIn();
        return true;
    }
    if (id == ActionRadarRangeIncrease)
    {
        m_radar.zoomOut();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiSpaceRadar::SwgCuiSpaceRadar(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  CallbackReceiver(),
  m_lastRadarUpdate(0.0f),
  m_radarDirty(true),
  m_iconImage(nullptr),
  m_lastCoord(0, 0),
  m_lastSize(0, 0),
  m_topZoomButton(nullptr),
  m_bottomZoomButton(nullptr),
  m_textLat(nullptr),
  m_textHeight(nullptr),
  m_textLong(nullptr),
  m_rangeIndicatorText(nullptr),
  m_action(nullptr),
  m_radarMediators(new std::vector<CuiMediator *>),
  m_radarActiveIndex(-1),
  m_stationImageMap(new std::map<int, UIImage *>),                                           // 0x14 bytes (100 buckets)
  m_stationImageCurrent(nullptr)
{
    getPage().SetVisible(true);
    setLockedAspectRatio(UIFloatPoint::one);
    registerMediatorObject(getPage(), true);

    // the icon
    UIImage *iconImage = nullptr;
    getCodeDataObject(TUIImage, iconImage, "iconImage", false);
    m_iconImage = dynamic_cast<UIImage *>(iconImage->DuplicateObject());
    iconImage->SetVisible(false);

    CuiWorkspaceIcon *const icon = new CuiWorkspaceIcon(this);
    icon->SetName("RadarIcon");
    icon->SetSize(UISize(32, 32));
    icon->SetBackgroundColor(UIColor(0, 0, 0, 50));
    icon->SetLocation(0, 64, false);
    m_iconImage->SetSize(icon->GetSize());
    m_iconImage->SetLocation(0, 0, false);
    m_iconImage->SetProperty(UIWidget::PropertyName::PackSize, Unicode::narrowToWide(std::string("1,1")));
    icon->AddChild(m_iconImage);
    m_iconImage->Link();
    setIcon(icon, icon);

    // the action
    m_action = new SwgCuiSpaceRadarAction(*this);
    getCodeDataObject(TUIButton, m_topZoomButton, "ZoomTop", false);
    getCodeDataObject(TUIButton, m_bottomZoomButton, "ZoomBottom", false);
    getCodeDataObject(TUIText, m_textLat, "textLat", false);                                 // the type test and the Fatal
    getCodeDataObject(TUIText, m_textHeight, "textHeight", false);
    getCodeDataObject(TUIText, m_textLong, "textLong", false);
    getCodeDataObject(TUIText, m_rangeIndicatorText, "RangeIndicator", false);
    CuiActionManager::addAction(ActionRadarRangeDecrease, m_action, false);
    CuiActionManager::addAction(ActionRadarRangeIncrease, m_action, false);

    buildRadarPages();
    setRadarActiveIndex(CuiPreferences::getRadarSelect());
    CuiPreferences::getRadarSelectCallback().attachReceiver(*this);

    initializeStations();

    registerMediatorObject(*m_topZoomButton, true);
    registerMediatorObject(*m_bottomZoomButton, true);
    registerMediatorObject(getPage(), true);
}

SwgCuiSpaceRadar::~SwgCuiSpaceRadar()
{
    CuiPreferences::getRadarSelectCallback().detachReceiver(*this);
    releaseRadarPages();
    CuiActionManager::removeAction(m_action);
    delete m_action;
    m_action = nullptr;
    m_rangeIndicatorText = nullptr;
    m_topZoomButton = nullptr;
    m_bottomZoomButton = nullptr;
    m_textLat = nullptr;
    m_textHeight = nullptr;
    m_textLong = nullptr;
    m_iconImage = nullptr;
    delete m_stationImageMap;
    m_stationImageMap = nullptr;
    m_stationImageCurrent = nullptr;
}

SwgCuiSpaceRadar *SwgCuiSpaceRadar::createForHud(UIPage &radarPage)
{
    radarPage.SetEnabled(true);                                                              // enabled, then disabled again
    radarPage.SetEnabled(false);
    SwgCuiSpaceRadar *const radar = new SwgCuiSpaceRadar(radarPage);
    radar->setSettingsAutoSizeLocation(true, true);
    radar->setStickyVisible(true);
    radar->fetch();
    radar->activate();
    return radar;
}

void SwgCuiSpaceRadar::performActivate()
{
    setIsUpdating(true);
    if (CuiMediator *const active = getRadarActiveMediator())
        active->activate();
}

void SwgCuiSpaceRadar::performDeactivate()
{
    setIsUpdating(false);
    if (CuiMediator *const active = getRadarActiveMediator())
        active->deactivate();
}

void SwgCuiSpaceRadar::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    CreatureObject *const player = Game::getPlayerCreature();
    int station = Station_Pilot;                                                             // uStack00000004 = 1
    if (player)
    {
        updateRadar(player->getTransform_o2w().getPosition_p());
        ShipObject *const ship = SpaceRadarServices::getPlayerContainingShip();
        if (ship)
        {
            PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(ship->getController());
            if (controller && (controller->isAutoPilotEngaged() || controller->isFollowing() || ship->hasCondition(kConditionDocking)))
            {
                setStationIcon(Station_None);
                return;
            }
            station = player->getSeatType();
        }
    }
    setStationIcon(station);
}

void SwgCuiSpaceRadar::saveSettings() const
{
    CuiMediator::saveSettings();
    CuiSettings::saveInteger(getMediatorDebugName(), SettingRange, static_cast<int>(Game::getSpaceRadarRange()));     // truncated (__ftol)
}

void SwgCuiSpaceRadar::loadSettings()
{
    CuiMediator::loadSettings();
    int range = 0;
    if (CuiSettings::loadInteger(getMediatorDebugName(), SettingRange, range))
    {
        range = clampValue(MinRadarRange, range, MaxRadarRange);
        Game::setSpaceRadarRange(static_cast<float>(range));
        m_radarDirty = true;
    }
}

void SwgCuiSpaceRadar::zoomIn()
{
    if (Game::getSpaceRadarRange() > 64.0f)
    {
        m_radarDirty = true;
        Game::setSpaceRadarRange(static_cast<float>(static_cast<double>(Game::getSpaceRadarRange()) * 0.5));
        CuiSoundManager::play(SoundZoomIn);
        saveSettings();
    }
}

void SwgCuiSpaceRadar::zoomOut()
{
    if (Game::getSpaceRadarRange() < 8192.0f)
    {
        m_radarDirty = true;
        const double range = static_cast<double>(Game::getSpaceRadarRange());
        Game::setSpaceRadarRange(static_cast<float>(range + range));
        CuiSoundManager::play(SoundZoomOut);
        saveSettings();
    }
}

bool SwgCuiSpaceRadar::OnMessage(UIWidget *context, const UIMessage &msg)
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

void SwgCuiSpaceRadar::updateRadar(const Vector &pos)
{
    if (!getPage().IsVisible())
        return;
    const Vector fictional = PlanetMapManager::convertPositionToFictional(Game::getSceneId(), pos);
    const long x = static_cast<long>(fictional.x);
    const long z = static_cast<long>(fictional.z);
    m_textLong->SetLocalText(numberText(x));
    m_textHeight->SetLocalText(numberText(static_cast<long>(fictional.y)));
    m_textLat->SetLocalText(numberText(z));
    m_rangeIndicatorText->SetLocalText(numberText(static_cast<long>(Game::getSpaceRadarRange())));   // the range, truncated as by __ftol
    m_lastCoord.x = x;
    m_lastCoord.y = z;
    m_radarDirty = false;
}

void SwgCuiSpaceRadar::buildRadarPages()
{
    UIPage *radarPages = nullptr;
    getCodeDataObject(TUIPage, radarPages, "RadarTypes", false);
    const UIBaseObject::UIObjectList &children = radarPages->GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIPage *const childPage = dynamic_cast<UIPage *>(*i);
        if (!childPage)
            continue;
        const char *const name = childPage->GetName().c_str();                               // +8
        CuiMediator *radar = nullptr;
        if (_stricmp(name, RadarSphericalPage) == 0)
            radar = new SwgCuiSpaceRadarSpherical(*childPage);
        else if (_stricmp(name, RadarSpherical2Page) == 0)
            radar = new SwgCuiSpaceRadarSpherical2(*childPage);
        else if (_stricmp(name, RadarPlanarPage) == 0)
            radar = new SwgCuiSpaceRadarPlanar(*childPage);
        if (radar)
        {
            radar->fetch();
            m_radarMediators->push_back(radar);
        }
        childPage->SetVisible(false);
    }
}

void SwgCuiSpaceRadar::releaseRadarPages()
{
    for (std::vector<CuiMediator *>::iterator i = m_radarMediators->begin(); i != m_radarMediators->end(); ++i)
        if (*i)
            (*i)->release();
    delete m_radarMediators;
    m_radarMediators = nullptr;
}

void SwgCuiSpaceRadar::setRadarActiveIndex(int index)
{
    if (index == m_radarActiveIndex || m_radarMediators->empty())
        return;
    m_radarActiveIndex = clampValue(0, index, static_cast<int>(m_radarMediators->size()) - 1);
    for (std::vector<CuiMediator *>::iterator i = m_radarMediators->begin(); i != m_radarMediators->end(); ++i)
        if (*i)
            (*i)->deactivate();
    if (CuiMediator *const active = getRadarActiveMediator())
        active->activate();
}

CuiMediator *SwgCuiSpaceRadar::getRadarActiveMediator() const
{
    if (m_radarMediators->empty())
        return nullptr;
    const int last = static_cast<int>(m_radarMediators->size()) - 1;
    if (m_radarActiveIndex < 0)
        return (*m_radarMediators)[0];
    return (*m_radarMediators)[static_cast<size_t>(m_radarActiveIndex <= last ? m_radarActiveIndex : last)];
}

void SwgCuiSpaceRadar::performCallback()
{
    setRadarActiveIndex(CuiPreferences::getRadarSelect());
    getPage().Pack();
    if (CuiMediator *const active = getRadarActiveMediator())
        active->getPage().Pack();
}

void SwgCuiSpaceRadar::initializeStations()
{
    UIPage *stations = nullptr;
    getCodeDataObject(TUIPage, stations, "stations", false);
    stations->SetVisible(true);
    UIBaseObject::UIObjectList children;
    stations->GetChildren(children);
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if (UIWidget *const widget = dynamic_cast<UIWidget *>(*i))
            widget->SetVisible(false);

    UIImage *image = nullptr;
    getCodeDataObject(TUIImage, image, "pilotStation", false);
    (*m_stationImageMap)[Station_Pilot] = image;
    getCodeDataObject(TUIImage, image, "operationsStation", false);
    (*m_stationImageMap)[Station_Operations] = image;
    getCodeDataObject(TUIImage, image, "autoStation", false);
    (*m_stationImageMap)[Station_None] = image;
    getCodeDataObject(TUIImage, image, "gunnerStation", false);
    for (int station = Station_GunnerFirst; station <= Station_GunnerLast; ++station)
        (*m_stationImageMap)[station] = image;
}

void SwgCuiSpaceRadar::setStationIcon(int station)
{
    if (m_stationImageCurrent)
    {
        m_stationImageCurrent->SetVisible(false);
        m_stationImageCurrent = nullptr;
    }
    const std::map<int, UIImage *>::const_iterator i = m_stationImageMap->find(station);
    if (i != m_stationImageMap->end())
    {
        m_stationImageCurrent = i->second;
        if (m_stationImageCurrent)
            m_stationImageCurrent->SetVisible(true);
    }
}

UIImage *SwgCuiSpaceRadar::getStationImage(int station) const
{
    const std::map<int, UIImage *>::const_iterator i = m_stationImageMap->find(station);
    return i == m_stationImageMap->end() ? nullptr : i->second;
}
