// SwgCuiTicketPurchase.cpp -- see SwgCuiTicketPurchase.h.
#include "SwgCuiTicketPurchase.h"

#include "Crc.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "StringId.h"
#include "SwgCuiTravelHost.h"
#include "TravelManager.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <algorithm>
#include <cctype>
#include <string.h>
#include <cstdio>
#include <cstring>

#ifdef _MSC_VER
#define SWG_STRICMP _stricmp
#else
#define SWG_STRICMP strcasecmp
#endif

const char *const SwgCuiTicketPurchase::MediatorName = "WS_TicketPurchase";
const char *const SwgCuiTicketPurchase::PagePath = "/TicketPurchase.ticketPurchase";

namespace
{
    // the purchase command and its parameter separators
    const char *const cs_purchaseTicket = "purchaseTicket";           // caches its crc
    const char *const cs_launchIntoSpace = "launchIntoSpace";
    const char *const cs_planetResponse = "PlanetTravelPointListResponse";
    const float cs_maxRangeFromTerminal = 16.0f;                       // 0x41800000, passed to setMaxRangeFromObject by setTerminalId

    // UIText::Clear
    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    // the text of the Text property of a combo box row (the original keeps the planet / point name there); empty when the row or the property is missing
    std::string rowText(const UIData *data)
    {
        std::string result;
        if (data)
            data->GetPropertyNarrow(UIList::DataProperties::TEXT, result);
        return result;
    }

    // a new combo box row whose name and Text are `value` (SetName, SetPropertyNarrow, UIData constructor)
    void addRow(UIDataSource &dataSource, const std::string &value)
    {
        UIData *const data = new UIData;
        data->SetName(value);
        data->SetPropertyNarrow(UIList::DataProperties::TEXT, value);
        dataSource.AddChild(data);                                                              // vtable +0x40
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
std::string SwgCuiTicketPurchase::spaceToUnderscore(const std::string &source)
{
    std::string result = source;
    for (size_t i = 0; i < result.size(); ++i)
        if (result[i] == ' ')
            result[i] = '_';
    return result;
}

std::string SwgCuiTicketPurchase::intToString(int value)
{
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer) - 1, "%d", value);
    buffer[sizeof(buffer) - 1] = '\0';
    return buffer;
}

// the answer the single player build makes up (the callback performActivate schedules): "<planet>_point1" (w/4, 0, w/4) 100 interplanetary
// "<planet>_point 2" (-w/4, 0, w/4) 100 interplanetary, "<planet>_point3" (-w/4, 0, -w/4) 200, "<planet>_point 4" (w/4, 0, -w/4) 200
bool SwgCuiTicketPurchase::computeOfflineAnswer(int planetIndex, float mapWidthInMeters, OfflineAnswer &answer)
{
    std::string planetName;
    if (!TravelManager::getPlanetName(planetIndex, planetName))
        return false;

    X87::Rounder q;
    const float quarter = static_cast<float>(q(static_cast<double>(mapWidthInMeters) * 0.25));    // fmul 0.25f
    answer.planetName = planetName;
    answer.names.clear();
    answer.points.clear();
    answer.costs.clear();
    answer.interplanetary.clear();

    NetworkVector v;
    answer.names.push_back(planetName + "_point1");
    v.x = quarter; v.y = 0.0f; v.z = quarter;
    answer.points.push_back(v);
    answer.costs.push_back(100);
    answer.interplanetary.push_back(true);

    answer.names.push_back(planetName + "_point 2");
    v.x = -quarter; v.y = 0.0f; v.z = quarter;
    answer.points.push_back(v);
    answer.costs.push_back(100);
    answer.interplanetary.push_back(true);

    answer.names.push_back(planetName + "_point3");
    v.x = -quarter; v.y = 0.0f; v.z = -quarter;
    answer.points.push_back(v);
    answer.costs.push_back(200);
    answer.interplanetary.push_back(false);

    answer.names.push_back(planetName + "_point 4");
    v.x = quarter; v.y = 0.0f; v.z = -quarter;
    answer.points.push_back(v);
    answer.costs.push_back(200);
    answer.interplanetary.push_back(false);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiTicketPurchase::SwgCuiTicketPurchase(UIPage &page)
: UIEventCallback(),
  CuiMediator("SwgCuiTicketPurchase", page),
  MessageDispatch::Receiver(),
  m_comboArrivePlanet(nullptr),
  m_comboArriveLocation(nullptr),
  m_checkRoundTrip(nullptr),
  m_checkNameToggle(nullptr),
  m_labelNumericCost(nullptr),
  m_buttonPurchase(nullptr),
  m_buttonCancel(nullptr),
  m_buttonSample(nullptr),
  m_pageGalacticMap(nullptr),
  m_pagePlanets(nullptr),
  m_pagePlanetNames(nullptr),
  m_textSample(nullptr),
  m_buttonShowGalaxy(nullptr),
  m_buttonShowPlanet(nullptr),
  m_textLoadingStatus(nullptr),
  m_pageCost(nullptr),
  m_buttonRoundTrip(nullptr),
  m_buttonTravel(nullptr),
  m_planets(),
  m_pointButtons(),
  m_departPlanet("tatooine"),
  m_departLocation("point1"),
  m_requestsOutstanding(0),
  m_currentSequenceId(0),
  m_timer(0.0f),
  m_travelType(TT_buyTicket),            // the original constructor leaves +0x108 unset; every opening sets it before the window is used
  m_terminalId(),
  m_shipControlDeviceId()
{
    getPage().SetSelectable(true);                                                               // vtable +0xac

    getCodeDataObject(TUIComboBox, m_comboArrivePlanet, "comboArrivePlanet", false);
    getCodeDataObject(TUIComboBox, m_comboArriveLocation, "comboArriveLocation", false);
    getCodeDataObject(TUICheckbox, m_checkRoundTrip, "checkRoundTrip", false);
    getCodeDataObject(TUICheckbox, m_checkNameToggle, "checkNameToggle", false);
    getCodeDataObject(TUIText, m_labelNumericCost, "labelNumericCost", false);
    getCodeDataObject(TUIButton, m_buttonPurchase, "buttonPurchase", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonSample, "buttonSample", false);
    getCodeDataObject(TUIPage, m_pageGalacticMap, "pageGalacticMap", false);
    getCodeDataObject(TUIPage, m_pagePlanets, "pagePlanets", false);
    getCodeDataObject(TUIPage, m_pagePlanetNames, "pagePlanetNames", false);
    getCodeDataObject(TUIText, m_textSample, "textSample", false);
    getCodeDataObject(TUIButton, m_buttonShowGalaxy, "buttonShowGalaxy", false);
    getCodeDataObject(TUIButton, m_buttonShowPlanet, "buttonShowPlanet", false);
    getCodeDataObject(TUIText, m_textLoadingStatus, "textLoadingStatus", false);
    getCodeDataObject(TUIPage, m_pageCost, "pageCost", false);                                   // the Fatal "Unable to find CodeData object"
    getCodeDataObject(TUICheckbox, m_buttonRoundTrip, "buttonRoundTrip", false);
    getCodeDataObject(TUIButton, m_buttonTravel, "buttonTravel", false);

    m_comboArrivePlanet->GetDataSource()->Clear();                                               // vtable +0x74
    m_comboArriveLocation->GetDataSource()->Clear();

    registerMediatorObject(*m_comboArrivePlanet, true);
    registerMediatorObject(*m_comboArriveLocation, true);
    registerMediatorObject(*m_checkRoundTrip, true);
    registerMediatorObject(*m_checkNameToggle, true);
    registerMediatorObject(*m_labelNumericCost, true);
    registerMediatorObject(*m_buttonPurchase, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonSample, true);
    registerMediatorObject(*m_pageGalacticMap, true);
    registerMediatorObject(*m_pagePlanets, true);
    registerMediatorObject(*m_pagePlanetNames, true);
    registerMediatorObject(*m_textSample, false);
    registerMediatorObject(*m_buttonShowGalaxy, true);
    registerMediatorObject(*m_buttonShowPlanet, true);
    registerMediatorObject(getPage(), true);
    registerMediatorObject(*m_buttonTravel, true);

    m_buttonSample->SetVisible(false);
    m_textSample->SetVisible(false);
    m_textSample->SetPreLocalized(true);                            // the 2005 binary passes 1 for both texts
    m_textLoadingStatus->SetPreLocalized(true);
    m_textLoadingStatus->SetVisible(false);
    setState(MS_closeable);
}

SwgCuiTicketPurchase::~SwgCuiTicketPurchase()
{
    // remove the location buttons added to the planet pages
    if (m_pagePlanets)
    {
        UIPage::UIWidgetList planetPages;
        m_pagePlanets->GetWidgetList(planetPages);
        for (UIPage::UIWidgetList::iterator it = planetPages.begin(); it != planetPages.end(); ++it)
            if (UIPage *const planetPage = dynamic_cast<UIPage *>(*it))
                removeButtons(*planetPage);
    }

    m_comboArrivePlanet = nullptr;
    m_comboArriveLocation = nullptr;
    m_checkRoundTrip = nullptr;
    m_checkNameToggle = nullptr;
    m_labelNumericCost = nullptr;
    m_buttonPurchase = nullptr;
    m_buttonCancel = nullptr;
    m_buttonSample = nullptr;
    m_pageGalacticMap = nullptr;
    m_pagePlanets = nullptr;
    m_pagePlanetNames = nullptr;
    m_textSample = nullptr;
    m_buttonShowGalaxy = nullptr;
    m_buttonShowPlanet = nullptr;
    m_textLoadingStatus = nullptr;
    m_pageCost = nullptr;
    m_buttonRoundTrip = nullptr;
    m_buttonTravel = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiTicketPurchase::performActivate()
{
    // the window grows to 9/10 of the height of its parent the first time it opens
    static const UILowerString prop_sizeSet("SwgCuiTicketPurchaseSizeSet");
    if (!getPage().HasProperty(prop_sizeSet))
    {
        UIWidget *const parent = getPage().GetParentWidget();
        if (parent)
        {
            const int desiredHeight = parent->GetHeight() * 9 / 10;
            const int delta = desiredHeight - getPage().GetHeight();
            if (delta > 0)
            {
                getPage().SetSize(UISize(getPage().GetWidth() + delta, getPage().GetHeight() + delta));      // vtable +0x78
                getPage().Center();
            }
        }
        getPage().SetPropertyBoolean(prop_sizeSet, true);
    }

    setIsUpdating(true);
    CuiManager::requestPointer(true);

    m_comboArrivePlanet->SetSelectedIndex(0, true);
    m_comboArriveLocation->SetSelectedIndex(0, true);

    connectToMessage(cs_planetResponse);

    ++m_currentSequenceId;

    m_textLoadingStatus->SetVisible(true);
    clearText(*m_textLoadingStatus);

    // one request per planet of the travel table
    const int numberOfPlanets = TravelManager::getNumberOfPlanets();
    m_requestsOutstanding = numberOfPlanets;
    CuiManagersHost &host = CuiManagersHost::get();
    for (int i = 0; i < numberOfPlanets; ++i)
    {
        if (!host.isOfflineMode())
        {
            std::string planetName;
            if (TravelManager::getPlanetName(i, planetName))
            {
                const PlanetTravelPointListRequest request(host.getPlayerNetworkId().getValue(), planetName);     // the sequence id is not on the wire
                host.sendNetworkMessage(request, true);
            }
        }
        else
        {
            // single player: the answer is made up on a later frame; the scheduled work holds a reference on the window (fetch, release at its end)
            fetch();
            SwgCuiTicketPurchase *const self = this;
            const int planetIndex = i;
            const bool scheduled = SwgCuiTravelHost::get().scheduleCallback([self, planetIndex]()          // via GameScheduler::addCallback
            {
                float width = 0.0f;
                OfflineAnswer answer;
                if (SwgCuiTravelHost::get().getTerrainMapWidth(width) && computeOfflineAnswer(planetIndex, width, answer))
                {
                    const PlanetTravelPointListResponse response(answer.planetName, answer.names, answer.points, answer.costs, answer.interplanetary);
                    self->processMessage(response);
                }
                self->release();
            });
            if (!scheduled)
                release();
        }
    }
}

void SwgCuiTicketPurchase::performDeactivate()
{
    CuiManager::requestPointer(false);
    disconnectFromMessage(cs_planetResponse);
    clearPointButtons();

    for (PlanetMap::iterator it = m_planets.begin(); it != m_planets.end(); ++it)
    {
        if (UIButton *const button = it->second.button)
        {
            button->RemoveCallback(this);
            button->Detach(nullptr);                                                             // vtable +0x14
        }
    }
    m_planets.clear();
    setIsUpdating(false);
}

void SwgCuiTicketPurchase::clearPointButtons()
{
    for (std::vector<UIButton *>::iterator it = m_pointButtons.begin(); it != m_pointButtons.end(); ++it)
        (*it)->RemoveCallback(this);
    m_pointButtons.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiTicketPurchase::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == &getPage() && msg.Type == UIMessage::KeyDown && msg.Keystroke == UIMessage::Escape)
    {
        deactivate();
        return false;
    }
    return true;
}

void SwgCuiTicketPurchase::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonShowGalaxy)
    {
        showGalacticMap();
        return;
    }
    if (context == m_buttonShowPlanet)
    {
        showPlanet(getSelectedArrivePlanet());
        return;
    }
    if (context == m_buttonPurchase)
    {
        // "<depart planet> <depart point with _> <arrive planet> <arrive point with _> <1 round trip | 0>"
        std::string result;
        result += getDepartPlanet();
        result += " ";
        result += spaceToUnderscore(getDepartLocation());
        result += " ";
        result += getSelectedArrivePlanet();
        result += " ";
        result += spaceToUnderscore(getSelectedArriveLocation());
        result += " ";
        result += m_checkRoundTrip->IsChecked() ? "1" : "0";

        static const uint32_t s_purchaseTicketHash = Crc::normalizeAndCalculate(cs_purchaseTicket);
        CuiManagersHost &host = CuiManagersHost::get();
        host.enqueueCommand(s_purchaseTicketHash, NetworkId::cms_invalid, Unicode::narrowToWide(result));
        if (!host.isOfflineMode())
        {
            // a second ticket cannot be bought for two seconds (the server may be slow to answer)
            m_timer = 2.0f;
            m_buttonPurchase->SetEnabled(false);
        }
        return;
    }
    if (context == m_buttonCancel)
    {
        closeThroughWorkspace();
        return;
    }
    if (context == m_buttonTravel)
    {
        if (m_shipControlDeviceId.isValid())
        {
            // "<ship control device> <member count> <member ids> <arrive planet> <arrive point with _>"
            std::string result = m_shipControlDeviceId.getValueString();
            std::vector<NetworkId> members;
            SwgCuiTravelHost::get().getSpaceGroupLaunchMembers(members);
            result += " " + intToString(static_cast<int>(members.size()));
            for (size_t i = 0; i < members.size(); ++i)
                result += " " + members[i].getValueString();
            result += " ";
            result += getSelectedArrivePlanet();
            result += " ";
            result += spaceToUnderscore(getSelectedArriveLocation());

            CuiManagersHost::get().enqueueCommand(std::string(cs_launchIntoSpace), m_terminalId, Unicode::narrowToWide(result));
            closeThroughWorkspace();
        }
        return;
    }

    // a planet button of the galactic map
    for (PlanetMap::iterator it = m_planets.begin(); it != m_planets.end(); ++it)
    {
        if (context == it->second.button)
        {
            const std::string planetName = it->first;
            selectByName(*m_comboArrivePlanet, planetName);
            showPlanet(planetName);
            return;
        }
    }
    // a travel point button of the planet page: select the row of the arrival point with that name
    for (std::vector<UIButton *>::const_iterator it = m_pointButtons.begin(); it != m_pointButtons.end(); ++it)
        if (*it == context)
            selectByName(*m_comboArriveLocation, (*it)->GetName());
}

void SwgCuiTicketPurchase::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkNameToggle)
        m_pagePlanetNames->SetVisible(m_pageGalacticMap->IsVisible());
    updateCost();
}

void SwgCuiTicketPurchase::OnCheckboxUnset(UIWidget *context)
{
    if (context == m_checkNameToggle)
        m_pagePlanetNames->SetVisible(false);
    updateCost();
}

void SwgCuiTicketPurchase::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_comboArrivePlanet)
    {
        const bool samePlanet = getSelectedArrivePlanet() == getDepartPlanet();
        updateArriveLocationNames(*m_comboArrivePlanet, *m_comboArriveLocation, samePlanet, &m_departLocation);
        showPlanet(getSelectedArrivePlanet());
    }
    updateCost();
}

void SwgCuiTicketPurchase::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (m_timer > 0.0f)
    {
        m_timer -= deltaTimeSecs;
        if (m_timer <= 0.0f)
            m_buttonPurchase->SetEnabled(true);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiTicketPurchase::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (!message.isType(cs_planetResponse))
        return;
    typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
    if (!payload)
        return;
    Archive::ReadIterator ri = payload->getValue().begin();
    const PlanetTravelPointListResponse response(ri);
    processMessage(response);
}

bool SwgCuiTicketPurchase::setData(const std::string &planetName, const std::string &travelPointName)
{
    m_departPlanet = planetName;
    m_departLocation = travelPointName;
    return true;
}

void SwgCuiTicketPurchase::setTravelType(TravelType type) { m_travelType = type; }

void SwgCuiTicketPurchase::setTerminalId(const NetworkId &terminalId)
{
    m_terminalId = terminalId;
    setMaxRangeFromObject(cs_maxRangeFromTerminal);
}

void SwgCuiTicketPurchase::setShipControlDeviceId(const NetworkId &shipControlDeviceId)
{
    m_shipControlDeviceId = shipControlDeviceId;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// a combo box row's text (the Text property of the row at the selected index)
std::string SwgCuiTicketPurchase::getSelectedArrivePlanet() const
{
    return rowText(m_comboArrivePlanet->GetDataAtIndex(m_comboArrivePlanet->GetSelectedIndex()));
}

std::string SwgCuiTicketPurchase::getSelectedArriveLocation() const
{
    return rowText(m_comboArriveLocation->GetDataAtIndex(m_comboArriveLocation->GetSelectedIndex()));
}

int SwgCuiTicketPurchase::getTravelPointCost(const std::string &planetName, const std::string &travelPointName) const
{
    const PlanetMap::const_iterator it = m_planets.find(planetName);
    if (it == m_planets.end())
        return 0;
    const std::vector<TravelPoint> &points = it->second.points;
    for (size_t i = 0; i < points.size(); ++i)
        if (points[i].name == travelPointName)
            return points[i].cost;
    return 0;
}

// the price: (planet hop + the departure point + the arrival point) * (2 for a round trip)
void SwgCuiTicketPurchase::updateCost()
{
    const int departureCost = getTravelPointCost(getDepartPlanet(), getDepartLocation());
    const int arrivalCost = getTravelPointCost(getSelectedArrivePlanet(), getSelectedArriveLocation());

    int planetCost = 0;
    if (m_travelType != TT_personalShip)
        TravelManager::getPlanetSingleHopCost(getDepartPlanet(), getSelectedArrivePlanet(), planetCost);   // the result is not looked at

    const int cost = (planetCost + arrivalCost + departureCost) * (m_checkRoundTrip->IsChecked() ? 2 : 1);
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%i", cost);
    m_labelNumericCost->SetLocalText(Unicode::narrowToWide(buffer));
    m_labelNumericCost->SetPreLocalized(true);
}

void SwgCuiTicketPurchase::updateArriveLocationNames()
{
    // the location rows are rebuilt only when the selected planet row has a Text (must succeed; a row without one leaves the location combo untouched)
    const UIData *const data = m_comboArrivePlanet->GetDataAtIndex(m_comboArrivePlanet->GetSelectedIndex());
    std::string planetName;
    if (data && data->GetPropertyNarrow(UIList::DataProperties::TEXT, planetName))
        addArriveLocationUiText(*m_comboArriveLocation, planetName, false, nullptr);
}

void SwgCuiTicketPurchase::updateArriveLocationNames(UIComboBox &planetCombo, UIComboBox &locationCombo, bool skipTravelPoint, const std::string *skipTravelPointName)
{
    const UIData *const data = planetCombo.GetDataAtIndex(planetCombo.GetSelectedIndex());
    std::string planetName;
    if (data && data->GetPropertyNarrow(UIList::DataProperties::TEXT, planetName))               // no Text, no rebuild
        addArriveLocationUiText(locationCombo, planetName, skipTravelPoint, skipTravelPointName);
}

// the arrival planet rows: every planet that answered, in name order (the Text is the planet name itself in the 2005 build)
void SwgCuiTicketPurchase::addArrivePlanetUiText(UIComboBox &planetCombo)
{
    UIDataSource *const dataSource = planetCombo.GetDataSource();
    dataSource->Clear();                                                                         // vtable +0x74
    for (PlanetMap::const_iterator it = m_planets.begin(); it != m_planets.end(); ++it)
        addRow(*dataSource, it->first);
    planetCombo.SetSelectedIndex(0, true);
}

void SwgCuiTicketPurchase::addArriveLocationUiText(UIComboBox &locationCombo, const std::string &planetName, bool skipTravelPoint, const std::string *skipTravelPointName)
{
    UIDataSource *const dataSource = locationCombo.GetDataSource();
    dataSource->Clear();

    const PlanetMap::const_iterator planet = m_planets.find(planetName);
    if (planet != m_planets.end())
    {
        const std::vector<TravelPoint> &points = planet->second.points;
        for (size_t i = 0; i < points.size(); ++i)
        {
            const TravelPoint &point = points[i];
            if (skipTravelPoint && skipTravelPointName && *skipTravelPointName == point.name)
                continue;
            if (m_travelType == TT_personalShip && !point.interplanetary)
                continue;
            // a point of another planet than the departure one only when it is interplanetary
            if (getSelectedArrivePlanet() != getDepartPlanet() && !point.interplanetary)
                continue;
            addRow(*dataSource, point.name);
        }
        locationCombo.SetSelectedIndex(0, true);
    }
}

// finds the row of `combo` whose Text is `name` (the first row when there is none), selects it, and recomputes the price
void SwgCuiTicketPurchase::selectByName(UIComboBox &combo, const std::string &name)
{
    const int count = static_cast<int>(combo.GetDataSource()->GetChildCount());                  // vtable +0x54
    bool found = false;
    int index = 0;
    for (; index < count; ++index)
    {
        const UIData *const data = combo.GetDataAtIndex(index);
        if (!data)
            break;
        std::string text;
        if (data->GetPropertyNarrow(UIList::DataProperties::TEXT, text) && text == name)
        {
            found = true;
            break;
        }
    }
    combo.SetSelectedIndex(found ? index : 0, true);
    updateCost();
}

void SwgCuiTicketPurchase::showGalacticMap()
{
    m_buttonShowGalaxy->SetVisible(false);
    m_buttonShowPlanet->SetVisible(!getSelectedArrivePlanet().empty());
    m_pageGalacticMap->SetVisible(true);
    m_pagePlanetNames->SetVisible(m_checkNameToggle->IsChecked());
}

void SwgCuiTicketPurchase::updateTravelType()
{
    if (m_travelType == TT_buyTicket)
    {
        m_pageCost->SetVisible(true);
        m_buttonRoundTrip->SetVisible(true);
        m_buttonTravel->SetVisible(false);
        m_buttonPurchase->SetVisible(true);
        setAssociatedObjectId(NetworkId::cms_invalid);
    }
    else if (m_travelType == TT_personalShip)
    {
        m_pageCost->SetVisible(false);
        m_buttonRoundTrip->SetVisible(false);
        m_buttonTravel->SetVisible(true);
        m_buttonPurchase->SetVisible(false);
        setAssociatedObjectId(m_terminalId);
    }
}

void SwgCuiTicketPurchase::removeButtons(UIPage &page) const
{
    UIPage::UIWidgetList widgets;
    page.GetWidgetList(widgets);
    for (UIPage::UIWidgetList::iterator it = widgets.begin(); it != widgets.end(); ++it)
    {
        UIWidget *const widget = *it;
        if (widget && (widget->IsA(TUIButton) || widget->IsA(TUIText)))
        {
            page.RemoveChild(widget);                                                            // vtable +0x44
            widget->Detach(nullptr);                                                             // vtable +0x14
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiTicketPurchase::showPlanet(const std::string &planetName)
{
    if (m_requestsOutstanding >= 1)
        return;                                                                                  // the planets are still arriving

    clearPointButtons();
    m_buttonShowGalaxy->SetVisible(m_comboArrivePlanet->GetItemCount() > 1);
    m_buttonShowPlanet->SetVisible(false);
    m_pagePlanetNames->SetVisible(false);
    m_pageGalacticMap->SetVisible(false);
    m_pagePlanets->SetVisible(true);

    const PlanetMap::const_iterator planet = m_planets.find(planetName);
    if (planet == m_planets.end())
        return;

    UIPage::UIWidgetList planetPages;
    m_pagePlanets->GetWidgetList(planetPages);
    const std::vector<TravelPoint> &points = planet->second.points;

    for (UIPage::UIWidgetList::iterator pageIt = planetPages.begin(); pageIt != planetPages.end(); ++pageIt)
    {
        // the original treats every child widget of pagePlanets as a planet page: the ones whose name differs are hidden whatever their type
        UIWidget *const child = *pageIt;
        if (!child)
            continue;
        if (SWG_STRICMP(child->GetName().c_str(), planetName.c_str()) != 0)
        {
            child->SetVisible(false);
            continue;
        }

        child->SetVisible(true);
        UIPage *const planetPage = dynamic_cast<UIPage *>(child);
        if (!planetPage)
            continue;                                                                            // (the original would treat it as a page: undefined, not reproduced)
        removeButtons(*planetPage);

        // the points are placed on the page by their position on the map of the planet the player is standing on (the 2005 build has no table of planet widths)
        float mapWidth = 0.0f;
        if (!SwgCuiTravelHost::get().getTerrainMapWidth(mapWidth))
        {
            SwgCuiTravelHost::unimplemented("SwgCuiTicketPurchase::showPlanet: no terrain object (TerrainObject::getMapWidthInMeters), the travel point buttons are not placed");
            continue;
        }

        X87::Rounder q;
        const float half = static_cast<float>(q(static_cast<double>(mapWidth) * 0.5));
        const double inverse = q(1.0 / static_cast<double>(mapWidth));                           // fld1; fdiv width
        const int pageWidth = planetPage->GetWidth();                                            // +0x34
        const int pageHeight = planetPage->GetHeight();                                          // +0x38

        for (size_t j = 0; j < points.size(); ++j)
        {
            const TravelPoint &point = points[j];
            if (m_travelType == TT_personalShip && !point.interplanetary)
                continue;
            if (planetName != getDepartPlanet() && !point.interplanetary)
                continue;

            // position on the page, 0 .. 1 from the left / top
            double fx = q(q(static_cast<double>(half) + static_cast<double>(point.x)) * inverse);
            float x;
            if (fx >= 0.0)
                x = fx > 1.0 ? 1.0f : static_cast<float>(fx);
            else if (fx < 0.0)
                x = 0.0f;
            else
                x = static_cast<float>(fx);                                                      // NaN passes through
            double fz = q(q(static_cast<double>(half) + static_cast<double>(point.z)) * inverse);
            if (fz >= 0.0)
            {
                if (fz > 1.0)
                    fz = 1.0;
            }
            else if (fz < 0.0)
                fz = 0.0;
            const float z = static_cast<float>(q(1.0 - fz));                                     // fsub: 1 - clamped

            UIButton *const button = dynamic_cast<UIButton *>(m_buttonSample->DuplicateObject());      // vtable +0x6c
            if (!button)
                continue;
            button->SetVisible(true);
            button->SetName(point.name);
            UIPoint location(UIFtol(q(static_cast<double>(pageWidth) * static_cast<double>(x))),        // fild; fmul; _ftol
                             UIFtol(q(static_cast<double>(pageHeight) * static_cast<double>(z))));
            location.x -= button->GetWidth() / 2;
            location.y -= button->GetHeight() / 2;
            button->SetLocation(location, false);
            planetPage->InsertChildAfter(button, nullptr);                                       // vtable +0xe8
            button->Link();                                                                      // vtable +0x68
            button->Attach(nullptr);                                                             // vtable +0x10
            button->AddCallback(this);
            m_pointButtons.push_back(button);

            // the label under the button
            UIText *const text = dynamic_cast<UIText *>(m_textSample->DuplicateObject());
            if (!text)
                continue;
            planetPage->InsertChildAfter(text, nullptr);
            text->Attach(nullptr);
            text->Link();
            text->SetVisible(true);
            text->SetName(std::string("text") + point.name);
            text->SetLocalText(Unicode::narrowToWide(point.name));
            text->SizeToContent();
            UIPoint textLocation(button->GetLocation());
            textLocation.x += button->GetWidth() / 2 - text->GetWidth() / 2;
            textLocation.y += button->GetHeight();
            text->SetLocation(textLocation, false);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiTicketPurchase::processMessage(const PlanetTravelPointListResponse &response)
{
    --m_requestsOutstanding;
    if (m_requestsOutstanding < 0)
        Warning("SwgCuiTicketPurchase m_requestsOutstanding [%d] went negative", m_requestsOutstanding);

    const std::string &planetName = response.getPlanetName();

    bool messageOk = true;
    if (m_travelType != TT_personalShip)
    {
        int planetCost = 0;
        if (!TravelManager::getPlanetSingleHopCost(getDepartPlanet(), planetName, planetCost))   // no route from the departure planet to that one
            messageOk = false;
    }

    if (messageOk)
    {
        const std::vector<std::string> &names = response.getTravelPointNameList();
        messageOk = !names.empty();
        if (messageOk)
        {
            const std::vector<int32_t> &costs = response.getTravelPointCostList();
            const std::vector<NetworkVector> &positions = response.getTravelPointPointList();
            const std::vector<bool> interplanetary = response.getTravelPointInterplanetaryList();

            PlanetEntry entry;
            for (size_t i = 0; i < names.size(); ++i)
            {
                TravelPoint point;
                point.name = names[i];
                if (i < positions.size())
                {
                    point.x = positions[i].x;
                    point.y = positions[i].y;
                    point.z = positions[i].z;
                }
                point.cost = i < costs.size() ? costs[i] : 0;
                point.interplanetary = i < interplanetary.size() && interplanetary[i];
                entry.points.push_back(point);
            }

            // the planet's button on the galactic map: "button<Planet>" (the first letter upper case)
            char buttonName[64];
            std::snprintf(buttonName, sizeof(buttonName), "button%s", planetName.c_str());
            buttonName[6] = static_cast<char>(std::toupper(static_cast<unsigned char>(buttonName[6])));
            UIButton *button = nullptr;
            if (getCodeDataObject(TUIButton, button, buttonName, true))                          // optional
            {
                button->Attach(nullptr);                                                         // vtable +0x10
                button->AddCallback(this);
            }
            entry.button = button;
            m_planets[planetName] = entry;

            addArrivePlanetUiText(*m_comboArrivePlanet);
        }
    }

    if (m_requestsOutstanding > 0)
    {
        if (messageOk)
        {
            m_textLoadingStatus->SetVisible(true);
            m_textLoadingStatus->SetLocalText(Unicode::narrowToWide("Received: ") + StringId("planet_n", planetName).localize());
        }
        return;
    }

    // every planet has answered
    m_textLoadingStatus->SetVisible(false);
    updateTravelType();
    selectByName(*m_comboArrivePlanet, getDepartPlanet());
    const bool samePlanet = getSelectedArrivePlanet() == getDepartPlanet();
    updateArriveLocationNames(*m_comboArrivePlanet, *m_comboArriveLocation, samePlanet, &m_departLocation);
    showPlanet(getDepartPlanet());
}
