// SwgCuiAuctionListBase.cpp -- see SwgCuiAuctionListBase.h.
#include "SwgCuiAuctionListBase.h"

#include "AuctionManagerClient.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMoney.h"
#include "CuiStringIdsAuction.h"
#include "Fatal.h"
#include "SwgCuiAuctionHost.h"
#include "SwgCuiAuctionPaneTypes.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UIString.h"

#include <cstdio>

namespace
{
    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    const char *const c_colorPrefix = "\\#pcontrast1 ";       // two function local statics of hold it
}

SwgCuiAuctionListBase::SwgCuiAuctionListBase(const char *name, UIPage &page)
: CuiMediator(name, page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_tabs(nullptr),
  m_buttonExit(nullptr),
  m_buttonDetails(nullptr),
  m_buttonRefresh(nullptr),
  m_caption(nullptr),
  m_paneMap(new PaneMap),
  m_type(SwgCuiAuctionPaneTypes::T_all),
  m_tabTypes(new std::vector<int>),
  m_confirmingWithdraw(),
  m_confirmingAccept(),
  m_tabInfoVector(new std::vector<TabInfo>),
  m_money(nullptr),
  m_elapsedTime(0.0f)
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    m_textStatus[0] = nullptr;
    m_textStatus[1] = nullptr;

    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);
    getCodeDataObject(TUIButton, m_buttonExit, "buttonExit", false);
    getCodeDataObject(TUIButton, m_buttonDetails, "buttonDetails", false);
    getCodeDataObject(TUIButton, m_buttonRefresh, "buttonRefresh", false);
    getCodeDataObject(TUIText, m_caption, "caption", false);                    // type 0x23; a missing object is a Fatal("Unable to find CodeData object")
    getCodeDataObject(TUIText, m_textStatus[0], "textStatus0", false);
    getCodeDataObject(TUIText, m_textStatus[1], "textStatus1", false);

    {
        UIPage *pageMoney = nullptr;
        getCodeDataObject(TUIPage, pageMoney, "money", false);
        m_money = new CuiMoney(*pageMoney);
        m_money->fetch();
    }

    m_caption->SetPreLocalized(true);
    m_textStatus[0]->SetPreLocalized(true);
    m_textStatus[1]->SetPreLocalized(true);

    clearText(*m_textStatus[0]);
    clearText(*m_textStatus[1]);

    registerMediatorObject(*m_tabs, true);
    registerMediatorObject(*m_buttonExit, true);
    registerMediatorObject(*m_buttonDetails, true);
    registerMediatorObject(*m_buttonRefresh, true);

    m_tabs->SetActiveTab(-1);
}

SwgCuiAuctionListBase::~SwgCuiAuctionListBase()
{
    m_money->release();
    m_money = nullptr;

    delete m_tabInfoVector;
    m_tabInfoVector = nullptr;

    delete m_callback;
    m_callback = nullptr;

    clearPanes();

    delete m_paneMap;
    m_paneMap = nullptr;

    delete m_tabTypes;
    m_tabTypes = nullptr;
}

void SwgCuiAuctionListBase::performActivate()
{
    clearText(*m_textStatus[0]);
    clearText(*m_textStatus[1]);

    m_callback->connect(*this, &SwgCuiAuctionListBase::onRetrieveRequested, static_cast<AuctionManagerClient::Messages::RetrieveRequested *>(nullptr));
    m_callback->connect(*this, &SwgCuiAuctionListBase::onItemRetrieved, static_cast<CuiAuctionManager::Messages::Retrieved *>(nullptr));
    m_callback->connect(*this, &SwgCuiAuctionListBase::onWithdrawRequested, static_cast<AuctionManagerClient::Messages::WithdrawRequested *>(nullptr));
    m_callback->connect(*this, &SwgCuiAuctionListBase::onWithdrawn, static_cast<CuiAuctionManager::Messages::Withdrawn *>(nullptr));

    float range = 0.0f;
    if (SwgCuiAuctionHost::get().getRangeForMenuType(c_menuTypeTerminalAuctionUse, range))
    {
        setAssociatedObjectId(AuctionManagerClient::getMarketObjectId());
        setMaxRangeFromObject(range);
    }

    if (m_tabs->GetTabCount() < 1)
        setupTabs();

    getPage().SetEnabled(true);

    CuiManager::requestPointer(true);

    setActiveView(m_type, false);
    setupCurrentTab();
    requestUpdate(true);

    AuctionManagerClient::requestItemTypeList();

    m_money->activate();

    NetworkId playerId;
    if (SwgCuiAuctionHost::get().getPlayerNetworkId(playerId))                                              // Game::getPlayer
        m_money->setCreature(playerId);

    setIsUpdating(true);

    updateStatusText();
}

void SwgCuiAuctionListBase::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiAuctionListBase::onRetrieveRequested, static_cast<AuctionManagerClient::Messages::RetrieveRequested *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAuctionListBase::onItemRetrieved, static_cast<CuiAuctionManager::Messages::Retrieved *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAuctionListBase::onWithdrawRequested, static_cast<AuctionManagerClient::Messages::WithdrawRequested *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAuctionListBase::onWithdrawn, static_cast<CuiAuctionManager::Messages::Withdrawn *>(nullptr));

    CuiManager::requestPointer(false);

    setActiveView(m_type, true);

    m_money->deactivate();

    setIsUpdating(false);
}

bool SwgCuiAuctionListBase::close()
{
    CuiMediator::close();
    deactivate();
    clearPanes();
    m_tabs->Clear();                                                                                        // vtable +0xf0
    m_tabTypes->clear();
    AuctionManagerClient::reset();
    CuiMediatorFactory::deactivateInWorkspace("WS_AuctionBid");
    CuiMediatorFactory::deactivateInWorkspace("WS_AuctionBuy");
    CuiMediatorFactory::deactivateInWorkspace("WS_AuctionSell");
    CuiMediatorFactory::deactivateInWorkspace("WS_AuctionDetails");
    CuiMediatorFactory::deactivateInWorkspace("WS_VendorSetPrice");
    return true;
}

void SwgCuiAuctionListBase::setTabs(const TabInfo *tabInfos, int numTabs)
{
    m_tabInfoVector->clear();
    if (tabInfos)
    {
        m_tabInfoVector->assign(tabInfos, tabInfos + numTabs);
        m_type = tabInfos[0].type;
    }
    else
        m_type = SwgCuiAuctionPaneTypes::T_all;

    Unicode::String cpt;

    std::string planet;
    std::string region;
    std::string name;
    AuctionManagerClient::getMarketLocationStrings(planet, region, name);

    switch (m_type)
    {
    case SwgCuiAuctionPaneTypes::T_all:
    case SwgCuiAuctionPaneTypes::T_mySales:
    case SwgCuiAuctionPaneTypes::T_myBids:
    case SwgCuiAuctionPaneTypes::T_available:
        cpt = CuiStringIdsAuction::cpt_auction_list().localize();
        cpt += StringId::decodeString(UIUnicode::narrowToWide(region));
        break;
    case SwgCuiAuctionPaneTypes::T_vendorSellerSelling:
    case SwgCuiAuctionPaneTypes::T_vendorSellerOffers:
    case SwgCuiAuctionPaneTypes::T_vendorSellerStockroom:
        cpt = CuiStringIdsAuction::cpt_vendor_owner_list().localize();
        cpt += StringId::decodeString(UIUnicode::narrowToWide(name));
        break;
    case SwgCuiAuctionPaneTypes::T_vendorBuyerSelling:
    case SwgCuiAuctionPaneTypes::T_vendorBuyerOffers:
        cpt = CuiStringIdsAuction::cpt_vendor_list().localize();
        cpt += StringId::decodeString(UIUnicode::narrowToWide(name));
        break;
    default:
        break;
    }

    m_caption->SetLocalText(cpt);
    setupTabs();
}

void SwgCuiAuctionListBase::clearPanes()
{
    for (PaneMap::iterator it = m_paneMap->begin(); it != m_paneMap->end(); ++it)
        it->second->release();
    m_paneMap->clear();
}

void SwgCuiAuctionListBase::setupTabs()
{
    clearPanes();
    m_tabs->Clear();
    m_tabTypes->clear();

    for (std::vector<TabInfo>::const_iterator it = m_tabInfoVector->begin(); it < m_tabInfoVector->end(); ++it)
    {
        const TabInfo &tabInfo = *it;

        UIPage *tabPage = nullptr;
        getCodeDataObject(TUIPage, tabPage, tabInfo.page, false);
        SwgCuiAuctionPaneLink *const pane = SwgCuiAuctionHost::get().createListPane(tabInfo.name, *tabPage, tabInfo.type, *this, tabInfo.disableBuyInDetails);
        if (pane)
        {
            pane->fetch();
            (*m_paneMap)[tabInfo.type] = pane;
        }
        m_tabTypes->push_back(tabInfo.type);
        UIData *const data = m_tabs->AppendTab(tabInfo.label->localize(), tabPage);
        if (data)
            data->SetName(tabInfo.name);
    }

    m_tabs->Link();                                                                                         // vtable +0x68
}

void SwgCuiAuctionListBase::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabs)
        setupCurrentTab();
}

void SwgCuiAuctionListBase::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonExit)
        closeThroughWorkspace();
    else if (context == m_buttonDetails)
        showDetails();
    else if (context == m_buttonRefresh)
        requestUpdate(false);
}

void SwgCuiAuctionListBase::setActiveView(int type, bool forceDeactivate)
{
    m_type = type;

    for (PaneMap::iterator it = m_paneMap->begin(); it != m_paneMap->end(); ++it)
    {
        if (!forceDeactivate && it->first == type)
            it->second->activate();
        else
            it->second->deactivate();
    }
}

void SwgCuiAuctionListBase::setupCurrentTab()
{
    const long activeTab = m_tabs->GetActiveTab();                                                          // *(tabs + 0x134)
    if (activeTab < 0)
        setActiveView(SwgCuiAuctionPaneTypes::T_all, true);
    else
        setActiveView((*m_tabTypes)[static_cast<size_t>(activeTab)], false);
}

// the map lookup creates a null entry for a missing type (std::map operator), exactly like the original's insert
void SwgCuiAuctionListBase::requestUpdate(bool optional)
{
    SwgCuiAuctionPaneLink *const pane = (*m_paneMap)[m_type];
    if (pane)
        pane->requestUpdate(optional, 0);
}

void SwgCuiAuctionListBase::showDetails() const
{
    SwgCuiAuctionPaneLink *const pane = (*m_paneMap)[m_type];
    if (pane)
        pane->showSelectedDetails();
}

// every quarter second the refresh button follows the "list request outstanding" flag of the active tab
void SwgCuiAuctionListBase::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    m_elapsedTime += deltaTimeSecs;
    if (m_elapsedTime > 0.25f)
    {
        m_elapsedTime = 0.0f;

        const int alt = SwgCuiAuctionPaneTypes::getAuctionListType(m_type);
        bool outstanding = false;                                                                           // a type outside 0..9 reads as 0 (uVar2 & 0xffffff00)
        if (alt != AuctionManagerClient::T_numTypes)
            outstanding = AuctionManagerClient::isListRequestOutstanding(static_cast<AuctionManagerClient::AuctionListType>(alt));   // alt
        m_buttonRefresh->SetVisible(!outstanding);                                                          // vtable +0xb4
    }
}

void SwgCuiAuctionListBase::onRetrieveRequested(const NetworkId &) { updateStatusText(); }
void SwgCuiAuctionListBase::onItemRetrieved(const CuiAuctionManager::Messages::Retrieved::Payload &) { updateStatusText(); }
void SwgCuiAuctionListBase::onWithdrawRequested(const NetworkId &) { updateStatusText(); }
void SwgCuiAuctionListBase::onWithdrawn(const CuiAuctionManager::Messages::Withdrawn::Payload &) { updateStatusText(); }

void SwgCuiAuctionListBase::updateStatusText()
{
    unsigned statusIndex = 0;
    char buf[128];

    {
        const int count = CuiAuctionManager::getOutstandingRetrieveRequestCount();
        if (count)
        {
            std::snprintf(buf, sizeof(buf), count == 1 ? "Retrieving %d item." : "Retrieving %d items.", count);
            m_textStatus[statusIndex]->SetLocalText(UIUnicode::narrowToWide(std::string(c_colorPrefix) + buf));
            statusIndex = 1;
        }
    }

    {
        const int count = CuiAuctionManager::getOutstandingWithdrawRequestCount();
        if (count)
        {
            std::snprintf(buf, sizeof(buf), count == 1 ? "Withdrawing %d item." : "Withdrawing %d items.", count);
            m_textStatus[statusIndex]->SetLocalText(UIUnicode::narrowToWide(std::string(c_colorPrefix) + buf));
            ++statusIndex;
        }
    }

    for (; statusIndex < 2; ++statusIndex)
        clearText(*m_textStatus[statusIndex]);
}
