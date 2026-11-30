// SwgCuiAuctionFilter.cpp -- see SwgCuiAuctionFilter.h.
#include "SwgCuiAuctionFilter.h"

#include "AuctionManagerClient.h"
#include "Fatal.h"
#include "SwgCuiAuctionHost.h"
#include "UICheckbox.h"
#include "UIPage.h"
#include "UIString.h"
#include "UITextbox.h"

#include <algorithm>
#include <cstdlib>

namespace
{
    std::vector<int> s_excludedObjectTypes;
    const Unicode::String s_emptyString;

    // the table is filled (and sorted) by the first constructor
    void ensureExcludedObjectTypes()
    {
        if (!s_excludedObjectTypes.empty())
            return;
        // the game object types by their names in the client's type name table, in the order of the values below:
        //   creature_character, data_draft_schematic, data_mission_object, data_token, data_waypoint, data_waypoint, misc_ammunition, misc_counter, none, terminal, misc_ticket_travel, vehicle, ship, ship_capital, ship_station, ship_fighter,
        //   ship_component_hangar, ship_component_targeting_station, ship_component_bridge, misc_asteroid, misc_pob_ship_pilot_chair, misc_operations_chair, misc_turret_access_ladder, misc_container_ship_loot, cybernetic
        static const int types[] =
        {
            0x401, 0x801, 0x803, 0x804, 0x805, 0x805, 0x2001, 0x2010, 0x0, 0x4000, 0x2012, 0x10000, 0x20000000, 0x20000002, 0x20000003, 0x20000001,
            0x40000009, 0x4000000a, 0x4000000b, 0x2023, 0x2024, 0x2025, 0x2026, 0x2027, 0x20000100
        };
        s_excludedObjectTypes.assign(types, types + sizeof(types) / sizeof(types[0]));
        std::sort(s_excludedObjectTypes.begin(), s_excludedObjectTypes.end());
    }

    int textToInt(const UITextbox *textbox)
    {
        const std::string narrow = UIUnicode::wideToNarrow(textbox->GetLocalText());
        if (narrow.empty())
            return 0;
        return static_cast<int>(std::strtol(narrow.c_str(), nullptr, 10));
    }
}

const std::vector<int> &SwgCuiAuctionFilter::getExcludedObjectTypes()
{
    ensureExcludedObjectTypes();
    return s_excludedObjectTypes;
}

SwgCuiAuctionFilter::SwgCuiAuctionFilter(UIPage &page, const char *debugName, bool includeAllNode)
: CuiMediator(debugName, page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_tree(nullptr),
  m_radioGalaxy(nullptr),
  m_radioPlanet(nullptr),
  m_radioCity(nullptr),
  m_radioMarket(nullptr),
  m_textboxTextFilter(nullptr),
  m_textboxMinPriceFilter(nullptr),
  m_textboxMaxPriceFilter(nullptr),
  m_includeEntranceFee(nullptr),
  m_transceiverChanged(new Transceivers::Changed),
  m_requestUpdateNextFrame(false),
  m_ignoreFilterChange(false),
  m_itemTypeListVersion(),
  m_includeAllNode(includeAllNode),
  m_currentlySelectedRowDSC(nullptr)
{
    m_tree = SwgCuiAuctionHost::get().createTypeTree(page);                                         // getCodeDataObject(TUITreeView 0x25, "treeTypes", optional)
    getCodeDataObject(TUICheckbox, m_radioGalaxy, "radioGalaxy", true);
    getCodeDataObject(TUICheckbox, m_radioPlanet, "radioPlanet", true);
    getCodeDataObject(TUICheckbox, m_radioCity, "radioCity", true);
    getCodeDataObject(TUICheckbox, m_radioMarket, "radioMarket", true);
    getCodeDataObject(TUITextbox, m_textboxTextFilter, "textboxTextFilter", true);
    getCodeDataObject(TUITextbox, m_textboxMinPriceFilter, "textboxMinPriceFilter", true);
    getCodeDataObject(TUITextbox, m_textboxMaxPriceFilter, "textboxMaxPriceFilter", true);
    getCodeDataObject(TUICheckbox, m_includeEntranceFee, "includeEntranceFee", true);

    if (m_textboxTextFilter)
        m_textboxTextFilter->SetLocalText(s_emptyString);
    if (m_textboxMinPriceFilter)
        m_textboxMinPriceFilter->SetLocalText(s_emptyString);
    if (m_textboxMaxPriceFilter)
        m_textboxMaxPriceFilter->SetLocalText(s_emptyString);

    ensureExcludedObjectTypes();

    if (m_tree && m_tree->getWidgetObject())
        registerMediatorObject(*m_tree->getWidgetObject(), true);
    if (m_radioGalaxy)
        registerMediatorObject(*m_radioGalaxy, true);
    if (m_radioPlanet)
        registerMediatorObject(*m_radioPlanet, true);
    if (m_radioCity)
        registerMediatorObject(*m_radioCity, true);
    if (m_radioMarket)
        registerMediatorObject(*m_radioMarket, true);
    if (m_includeEntranceFee)
        registerMediatorObject(*m_includeEntranceFee, true);

    if (m_tree)
    {
        m_tree->rebuild(m_includeAllNode);                                                           // detach / clear / fill / re-attach
        m_tree->selectRow(0);
        m_itemTypeListVersion = AuctionManagerClient::getItemTypeListVersion();
    }

    if (m_radioCity)
        m_radioCity->SetChecked(true, true);
    if (m_includeEntranceFee)
        m_includeEntranceFee->SetChecked(false, true);
}

SwgCuiAuctionFilter::~SwgCuiAuctionFilter()
{
    delete m_callback;
    m_callback = nullptr;
    delete m_transceiverChanged;
    m_transceiverChanged = nullptr;
    delete m_tree;
    m_tree = nullptr;
}

void SwgCuiAuctionFilter::performActivate()
{
    m_callback->connect(*this, &SwgCuiAuctionFilter::onItemTypeListChanged, static_cast<AuctionManagerClient::Messages::ItemTypeListChanged *>(nullptr));

    if (m_radioMarket)
    {
        std::string planet;
        std::string region;
        std::string name;
        AuctionManagerClient::getMarketLocationStrings(planet, region, name);
        m_radioMarket->SetLocalText(UIUnicode::narrowToWide(name));
    }

    if (m_textboxTextFilter)
        m_textboxTextFilter->SetLocalText(s_emptyString);
    if (m_textboxMinPriceFilter)
        m_textboxMinPriceFilter->SetLocalText(s_emptyString);
    if (m_textboxMaxPriceFilter)
        m_textboxMaxPriceFilter->SetLocalText(s_emptyString);

    updateFilterTree();
}

void SwgCuiAuctionFilter::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiAuctionFilter::onItemTypeListChanged, static_cast<AuctionManagerClient::Messages::ItemTypeListChanged *>(nullptr));
}

// a location radio button was set
void SwgCuiAuctionFilter::OnCheckboxSet(UIWidget *context)
{
    if ((context == m_radioGalaxy || context == m_radioPlanet || context == m_radioCity || context == m_radioMarket) && !m_ignoreFilterChange)
        requestUpdate();
}

void SwgCuiAuctionFilter::OnGenericSelectionChanged(UIWidget *context)
{
    if (m_tree && m_tree->getWidgetObject() == static_cast<UIBaseObject *>(context) && !m_ignoreFilterChange)
    {
        const void *const row = m_tree->getRowToken(m_tree->getSelectedRow());
        if (m_currentlySelectedRowDSC != row)
        {
            m_currentlySelectedRowDSC = row;
            requestUpdate();
        }
    }
}

// also, the ItemTypeListChanged handler
void SwgCuiAuctionFilter::onItemTypeListChanged(const std::string &)
{
    updateFilterTree();
}

void SwgCuiAuctionFilter::updateFilterTree()
{
    if (!m_tree)
        return;
    if (m_itemTypeListVersion == AuctionManagerClient::getItemTypeListVersion())
        return;

    m_currentlySelectedRowDSC = nullptr;
    const int selectedObjectType = getSelectedObjectType();
    m_tree->rebuild(m_includeAllNode);
    if (selectedObjectType != 0)
        setSelectedObjectType(selectedObjectType, false);
    else
        m_tree->selectRow(0);
    m_itemTypeListVersion = AuctionManagerClient::getItemTypeListVersion();
}

void SwgCuiAuctionFilter::requestUpdate()
{
    setIsUpdating(true);
    m_requestUpdateNextFrame = true;
}

void SwgCuiAuctionFilter::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    setIsUpdating(false);
    if (m_requestUpdateNextFrame)
        m_transceiverChanged->emitMessage(*this);                                                     // the inlined Transceiver::emitMessage
}

int SwgCuiAuctionFilter::getSelectedLocation() const
{
    if (m_radioGalaxy && m_radioGalaxy->IsChecked())
        return 0;
    if (m_radioPlanet && m_radioPlanet->IsChecked())
        return 1;
    if (m_radioCity && m_radioCity->IsChecked())
        return 2;
    return 3;
}

const Unicode::String &SwgCuiAuctionFilter::getTextFilterAll() const
{
    return m_textboxTextFilter ? m_textboxTextFilter->GetLocalText() : s_emptyString;
}

const Unicode::String &SwgCuiAuctionFilter::getTextFilterAny() const { return s_emptyString; }

int SwgCuiAuctionFilter::getPriceFilterMin() const
{
    return m_textboxMinPriceFilter ? textToInt(m_textboxMinPriceFilter) : 0;
}

// the original tests the minimum text box for null and then reads the maximum one; a page that has only one of them would crash it, here it answers 0
int SwgCuiAuctionFilter::getPriceFilterMax() const
{
    return (m_textboxMinPriceFilter && m_textboxMaxPriceFilter) ? textToInt(m_textboxMaxPriceFilter) : 0;
}

bool SwgCuiAuctionFilter::getPriceFilterIncludesEntranceFee() const
{
    return m_includeEntranceFee ? m_includeEntranceFee->IsChecked() : false;
}

SwgCuiAuctionFilter::ObjectTypeVector SwgCuiAuctionFilter::getSelectedObjectType(int &selectedObjectTemplateId) const
{
    selectedObjectTemplateId = 0;
    int type = 0;
    if (m_tree)
    {
        const int row = m_tree->getSelectedRow();
        if (m_tree->getRowToken(row))
        {
            if (!m_tree->getRowProperty(row, false, type))
                type = 0;
            if (!m_tree->getRowProperty(row, true, selectedObjectTemplateId))
                selectedObjectTemplateId = 0;
        }
    }
    return ObjectTypeVector(1, type);
}

int SwgCuiAuctionFilter::getSelectedObjectType() const
{
    int type = 0;
    if (m_tree)
    {
        const int row = m_tree->getSelectedRow();
        if (m_tree->getRowToken(row) && !m_tree->getRowProperty(row, false, type))
            return 0;
    }
    return type;
}

void SwgCuiAuctionFilter::setSelectedObjectType(int type, bool requestRefresh)
{
    if (!m_tree)
        return;
    m_ignoreFilterChange = !requestRefresh;
    if (m_tree->selectNodeByType(type))
    {
        m_ignoreFilterChange = false;
        return;
    }
    m_ignoreFilterChange = false;
    Warning("SwgCuiAuctionFilter::setSelectedObjectType(%d) failed", type);
}
