// SwgCuiAvatarLocation2.cpp -- see SwgCuiAvatarLocation2.h.
#include "SwgCuiAvatarLocation2.h"

#include "Crc.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "Fatal.h"
#include "StringId.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCreationUtil.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <set>

namespace
{
    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }

    const char *const kLocationName = "loc_n";
    const char *const kLocationDesc = "loc_d";
    const char *const kCommandNewbieSelectStartingLocation = "newbieSelectStartingLocation";

    Unicode::String localizeLocationName(const std::string &name)
    {
        return SwgCuiCreationUtil::stringIdText(kLocationName, name.c_str());
    }
}

SwgCuiAvatarLocation2::SwgCuiAvatarLocation2(UIPage &page)
: CuiMediator("SwgCuiAvatarLocation2", page),
  UIEventCallback(),
  m_buttonBack(nullptr),
  m_buttonNext(nullptr),
  m_volumeCities(nullptr),
  m_text(nullptr),
  m_textPlanet(nullptr),
  m_viewer(nullptr),
  m_planets(),
  m_turntable(nullptr),
  m_locationStatusMap(),
  m_locationStatusVector(),
  m_selectedLocation(),
  m_selectedLocationAvailable(false),
  m_callback(new MessageDispatch::Callback),
  m_messageBox(nullptr),
  m_isFinishing(false)
{
    getCodeDataObject(TUIButton, m_buttonBack, "buttonBack", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIVolumePage, m_volumeCities, "volumeCities", false);
    getCodeDataObject(TUIText, m_text, "text", false);
    getCodeDataObject(TUIText, m_textPlanet, "textPlanet", false);
    getCodeDataObject(TUIWidget, m_viewer, "viewer", false);
    m_turntable = SwgCuiCreationUtil::turntableCreate(m_viewer);

    m_text->SetPreLocalized(true);
    m_textPlanet->SetPreLocalized(true);
    m_volumeCities->Clear();                                                        // vtable +0xf0
    if (host().turntableSetSpacingModifier && m_turntable)
        host().turntableSetSpacingModifier(m_turntable, 2.0f);
    if (host().turntableSetTurnToFace && m_turntable)
        host().turntableSetTurnToFace(m_turntable, false);

    registerMediatorObject(*m_buttonBack, true);
    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_volumeCities, true);
    registerMediatorObject(*m_viewer, true);

    m_text->SetPropertyBoolean(UIText::PropertyName::TextUnroll, false);            // SetTextUnroll(false)
    m_text->SetPropertyBoolean(UIText::PropertyName::TextUnrollOnce, true);         // SetTextUnrollOnce(true)
}

SwgCuiAvatarLocation2::~SwgCuiAvatarLocation2()
{
    SwgCuiCreationUtil::turntableDestroy(m_turntable);
    m_turntable = nullptr;
    m_buttonBack = nullptr;
    m_buttonNext = nullptr;
    m_volumeCities = nullptr;
    m_text = nullptr;
    m_textPlanet = nullptr;
    m_viewer = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarLocation2::performActivate()
{
    m_isFinishing = false;
    m_selectedLocation.clear();
    m_selectedLocationAvailable = false;
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);

    m_callback->connect(*this, &SwgCuiAvatarLocation2::onStartingLocationsReceived, static_cast<Messages::StartingLocationsReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiAvatarLocation2::onStartingLocationSelectionResult, static_cast<Messages::StartingLocationSelectionResult *>(nullptr));

    if (SwgCuiLoginHost::services().getSinglePlayer && SwgCuiLoginHost::services().getSinglePlayer())
    {
        if (host().getStartingLocations)
            setLocations(host().getStartingLocations());                            // StartingLocationManager::getLocations, every entry available
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarLocation2::performActivate: StartingLocationManager::getLocations (SwgCuiCreationHost::Services::getStartingLocations)");
    }
}

void SwgCuiAvatarLocation2::performDeactivate()
{
    if (m_messageBox)
    {
        m_messageBox->closeMessageBox();
        m_messageBox = nullptr;
    }
    m_callback->disconnect(*this, &SwgCuiAvatarLocation2::onStartingLocationsReceived, static_cast<Messages::StartingLocationsReceived *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAvatarLocation2::onStartingLocationSelectionResult, static_cast<Messages::StartingLocationSelectionResult *>(nullptr));
    clearPlanets();
}

void SwgCuiAvatarLocation2::clearPlanets()
{
    for (size_t i = 0; i < m_planets.size(); ++i)
    {
        void *const object = m_planets[i];
        SwgCuiCreationUtil::viewerRemoveObject(m_viewer, object);
        if (object && host().destroyObject)
            host().destroyObject(object);                                           // vtable +0 (deleting destructor)
    }
    m_planets.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarLocation2::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonBack)
    {
        if (host().hasScene ? host().hasScene() : (SwgCuiLoginHost::services().hasScene && SwgCuiLoginHost::services().hasScene()))
        {
            if (host().activateCurrentHud)
                host().activateCurrentHud();
            deactivate();
            return;
        }
        if (host().exitGame)
            host().exitGame(false);
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarLocation2::OnButtonPressed: CuiManager::exitGame (SwgCuiCreationHost::Services::exitGame)");
    }
    else if (context == m_buttonNext)
        ok();
}

bool SwgCuiAvatarLocation2::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_viewer && msg.Type == UIMessage::LeftMouseDown)
    {
        void *const object = SwgCuiCreationUtil::viewerGetObjectAt(m_viewer, msg.MouseCoords.x, msg.MouseCoords.y);
        if (object)
        {
            const std::vector<void *>::const_iterator found = std::find(m_planets.begin(), m_planets.end(), object);
            if (found != m_planets.end())
                selectPlanet(static_cast<int>(found - m_planets.begin()), true);
            return false;
        }
    }
    return true;
}

void SwgCuiAvatarLocation2::OnVolumePageSelectionChanged(UIWidget *context)
{
    if (context == m_volumeCities)
        updateDescription();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarLocation2::setupPlanets()
{
    clearPlanets();
    std::set<std::string> planetNames;                                              // the local std::set of the original
    for (LocationStatusVector::const_iterator it = m_locationStatusVector.begin(); it != m_locationStatusVector.end(); ++it)
    {
        const std::string &planetName = it->first.planet;
        if (planetNames.find(planetName) != planetNames.end())
            continue;                                                               // only put the planet in the scene once
        void *planetObject = nullptr;
        if (host().createPlanetObject)
            planetObject = host().createPlanetObject(planetName);                   // PlanetInfoManagerClient::createObjectForPlanet(name, true)
        else
            SwgCuiCreationHost::unimplemented("SwgCuiAvatarLocation2::setupPlanets: PlanetInfoManagerClient::createObjectForPlanet (SwgCuiCreationHost::Services::createPlanetObject)");
        if (!planetObject)
            Warning("setupPlanets Unable to load planet [%s]", planetName.c_str());
        else
            SwgCuiCreationUtil::viewerAddObject(m_viewer, planetObject);
        m_planets.push_back(planetObject);
        planetNames.insert(planetName);
    }
    SwgCuiCreationUtil::turntableArrange(m_turntable);
    SwgCuiCreationUtil::turntableTurnTo(m_turntable, -1, false);
    SwgCuiCreationUtil::viewerSetCameraLookAt(m_viewer, 0.0f, 0.0f, 0.0f);
    SwgCuiCreationUtil::viewerSetPaused(m_viewer, false);
    SwgCuiCreationUtil::viewerRefreshZoom(m_viewer);
}

void SwgCuiAvatarLocation2::selectPlanet(int index, bool playSound)
{
    SwgCuiCreationUtil::turntableTurnTo(m_turntable, index, playSound);
    if (index < 0 || index >= static_cast<int>(m_planets.size()))
        return;
    const void *const planet = m_planets[static_cast<size_t>(index)];
    m_volumeCities->Clear();                                                        // vtable +0xf0
    m_volumeCities->SetSelection(nullptr, true);
    const std::string planetName = planet && host().getPlanetName ? host().getPlanetName(planet) : std::string();      // planet +0x18 (the debug name)
    const LocationStatusMap::const_iterator found = m_locationStatusMap.find(planetName);
    if (found == m_locationStatusMap.end())
        Warning("No city info for planet: %s", planetName.c_str());
    else
    {
        const LocationStatusVector &lsv = found->second;
        for (LocationStatusVector::const_iterator it = lsv.begin(); it != lsv.end(); ++it)
        {
            const SwgCuiCreationHost::StartingLocationData &data = it->first;
            const bool available = it->second;
            UIImage *const image = new UIImage;
            image->SetName(data.name);
            image->SetProperty(UIList::DataProperties::LOCALTEXT, SwgCuiLoginUtil::toUIString(localizeLocationName(data.name)));      // StringId("loc_n", name).localize()
            image->SetPropertyNarrow(UIImage::PropertyName::Style, data.image);
            image->SetEnabled(available);
            if (!available)
                image->SetOpacity(0.5f);                                            // widget +0x1c = 0x3f000000
            m_volumeCities->AddChild(image);
            image->Link();                                                          // vtable +0x68
        }
    }
    updateDescription();
}

void SwgCuiAvatarLocation2::updateDescription()
{
    const void *const planet = SwgCuiCreationUtil::turntableGetCurrentObject(m_turntable);
    if (!planet)
        return;
    const UIWidget *const citySelection = m_volumeCities->GetLastSelectedChild();
    const int citySelectionIndex = m_volumeCities->GetLastSelectedIndex();
    m_textPlanet->SetLocalText(SwgCuiLoginUtil::toUIString(host().getPlanetLocalizedName ? host().getPlanetLocalizedName(planet) : Unicode::String()));

    if (!citySelection || citySelectionIndex < 0)
    {
        Unicode::String desc = host().getPlanetLocalizedDescription ? host().getPlanetLocalizedDescription(planet) : Unicode::String();
        m_text->SetLocalText(SwgCuiLoginUtil::toUIString(desc));
        m_buttonNext->SetEnabled(false);
        m_selectedLocation.clear();
        m_selectedLocationAvailable = false;
    }
    else
    {
        const std::string &name = citySelection->GetName();
        m_selectedLocation = name;
        m_selectedLocationAvailable = citySelection->IsEnabled();                   // flags +0x7c bit 2
        Unicode::String desc;
        if (!m_selectedLocationAvailable)
            desc = SwgCuiLoginUtil::uiText("avatar_location_desc_unavailable");
        desc += SwgCuiCreationUtil::stringIdText(kLocationDesc, name.c_str());             // StringId("loc_d", name).localize()
        m_text->SetLocalText(SwgCuiLoginUtil::toUIString(desc));
        m_buttonNext->SetEnabled(true);
    }
    m_text->SetScrollLocation(UIPoint::zero);                                       // vtable +0x84
}

const SwgCuiAvatarLocation2::LocationStatus *SwgCuiAvatarLocation2::findLocationStatus(const std::string &planetName, int cityIndex) const
{
    const LocationStatusMap::const_iterator found = m_locationStatusMap.find(planetName);
    if (found != m_locationStatusMap.end())
    {
        const LocationStatusVector &lsv = found->second;
        if (cityIndex >= 0 && cityIndex < static_cast<int>(lsv.size()))
            return &lsv[static_cast<size_t>(cityIndex)];
    }
    return nullptr;
}

void SwgCuiAvatarLocation2::setLocations(const LocationStatusVector &lsv)
{
    m_locationStatusVector = lsv;
    m_locationStatusMap.clear();
    for (LocationStatusVector::const_iterator it = lsv.begin(); it != lsv.end(); ++it)
        m_locationStatusMap[it->first.planet].push_back(*it);
    setupPlanets();
    // select the first planet / city: the starting location the server prefers
    selectPlanet(0, false);
    m_volumeCities->SetSelectionIndex(0);
    updateDescription();
}

void SwgCuiAvatarLocation2::onStartingLocationsReceived(const LocationStatusVector &lsv)
{
    setLocations(lsv);
}

void SwgCuiAvatarLocation2::showWaitBox(const char *textId)
{
    m_messageBox = CuiMessageBox::createMessageBox(SwgCuiLoginUtil::uiTextUI(textId), nullptr, true, false);
    if (m_messageBox)
    {
        m_messageBox->setRunner(true, true);
        m_callback->connect(m_messageBox->getTransceiverClosed(), *this, &SwgCuiAvatarLocation2::onMessageBoxClosed);
    }
}

void SwgCuiAvatarLocation2::onStartingLocationSelectionResult(const std::pair<std::string, bool> &payload)
{
    if (m_messageBox)
    {
        m_messageBox->closeMessageBox();
        m_messageBox = nullptr;
    }
    if (payload.second)
    {
        m_isFinishing = true;
        showWaitBox("avatar_wait_transport_location");
    }
    else
        CuiMessageBox::createInfoBox(SwgCuiLoginUtil::uiTextUI("avatar_select_location_failed"));
}

void SwgCuiAvatarLocation2::ok()
{
    if (m_selectedLocation.empty())
        return;
    if (m_isFinishing)
    {
        showWaitBox("avatar_wait_transport_location");
        return;
    }
    if (!m_selectedLocationAvailable)
    {
        CuiMessageBox::createInfoBox(SwgCuiLoginUtil::uiTextUI("avatar_location_unavailable"));
        return;
    }
    const uint32_t hash = Crc::normalizeAndCalculate(kCommandNewbieSelectStartingLocation);
    if (host().enqueueCommand)
        host().enqueueCommand(hash, Unicode::narrowToWide(m_selectedLocation));     // hash, NetworkId::cms_invalid, params, false, 0
    else
        SwgCuiCreationHost::unimplemented("SwgCuiAvatarLocation2::ok: ClientCommandQueue::enqueueCommand (SwgCuiCreationHost::Services::enqueueCommand)");
    showWaitBox("avatar_wait_select_location");
}

void SwgCuiAvatarLocation2::onMessageBoxClosed(const CuiMessageBox &box)
{
    if (&box == m_messageBox)
        m_messageBox = nullptr;
}
