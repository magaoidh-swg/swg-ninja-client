// SwgCuiAuctionSell.cpp -- see SwgCuiAuctionSell.h.
#include "SwgCuiAuctionSell.h"

#include "AuctionManagerClient.h"
#include "ClientObject.h"
#include "CuiAuctionManager.h"
#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "CuiStringIdsAuction.h"
#include "CuiStringIdsDialogs.h"
#include "CuiWidget3dObjectListViewer.h"
#include "Fatal.h"
#include "ObjectAttributeManager.h"
#include "SwgCuiAuctionHost.h"
#include "SwgCuiAuctionTransactions.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiInventoryInfo.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

const char *const SwgCuiAuctionSell::MediatorName = "WS_AuctionSell";
const char *const SwgCuiAuctionSell::PagePath = "/Auction.AuctionSell";

// ---- SwgCuiAuctionSellNamespace::IconCallback / ContainerFilter ---------------------------------------------------------------------------------------------

void SwgCuiAuctionSell::IconCallback::overrideTooltip(const ClientObject &, Unicode::String &) const
{
}

// the viewer's last object, when it is a ClientObject, goes to the window (which opens containers); the double click is always consumed
bool SwgCuiAuctionSell::IconCallback::overrideDoubleClick(const UIWidget &viewer) const
{
    const CuiWidget3dObjectListViewer *const listViewer = dynamic_cast<const CuiWidget3dObjectListViewer *>(&viewer);
    if (listViewer)
    {
        ClientObject *const object = dynamic_cast<ClientObject *>(listViewer->getLastObject());
        if (object)
            m_sell->onObjectIconDoubleClick(*object, m_isInventory);
    }
    return true;
}

// new IconCallback (0xc) at +4
SwgCuiAuctionSell::ContainerFilter::ContainerFilter(SwgCuiAuctionSell &sell, bool isInventory)
: SwgCuiInventoryContainerFilter(new IconCallback(sell, isInventory))
{
}

SwgCuiAuctionSell::ContainerFilter::~ContainerFilter()
{
    delete iconCallback;
    iconCallback = nullptr;
}

// ---- the window ----------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiAuctionSell::SwgCuiAuctionSell(UIPage &page)
: CuiMediator("SwgCuiAuctionSell", page),
  UIEventCallback(),
  m_containerInventory(nullptr),
  m_containerDatapad(nullptr),
  m_info(nullptr),
  m_textDesc(nullptr),
  m_checkInstantSale(nullptr),
  m_checkAuction(nullptr),
  m_textboxInstantSale(nullptr),
  m_textboxMinBid(nullptr),
  m_textboxDays(nullptr),
  m_textboxHours(nullptr),
  m_textboxMins(nullptr),
  m_textboxVendorPrice(nullptr),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_pageRight(nullptr),
  m_textDescStock(nullptr),
  m_textObjectNameStock(nullptr),
  m_viewerStock(nullptr),
  m_checkPremium(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_unusedItemId(),
  m_containerProviderInventory(new SwgCuiContainerProviderDefault),
  m_containerProviderDatapad(new SwgCuiContainerProviderDefault),
  m_containerFilterInventory(nullptr),
  m_containerFilterDatapad(nullptr),
  m_tabs(nullptr)
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    {
        UIPage *containerPage = nullptr;
        getCodeDataObject(TUIPage, containerPage, "inventoryContainer", false);
        m_containerInventory = new SwgCuiInventoryContainer(*containerPage, SwgCuiInventoryContainer::T_inventorySelf);
        m_containerInventory->fetch();
        m_containerFilterInventory = new ContainerFilter(*this, true);
        m_containerInventory->setContainerProvider(m_containerProviderInventory);
        m_containerInventory->setFilter(m_containerFilterInventory);
    }

    {
        UIPage *containerPage = nullptr;
        getCodeDataObject(TUIPage, containerPage, "datapadContainer", false);
        m_containerDatapad = new SwgCuiInventoryContainer(*containerPage, SwgCuiInventoryContainer::T_inventorySelf);
        m_containerDatapad->fetch();
        m_containerFilterDatapad = new ContainerFilter(*this, false);
        m_containerDatapad->setContainerProvider(m_containerProviderDatapad);
        m_containerDatapad->setFilter(m_containerFilterDatapad);
    }

    {
        UIPage *infoPage = nullptr;
        getCodeDataObject(TUIPage, infoPage, "info", false);
        m_info = new SwgCuiInventoryInfo(*infoPage, false);
        m_info->fetch();
        m_info->connectToSelection(m_containerInventory->getTransceiverSelection());
        m_info->connectToSelection(m_containerDatapad->getTransceiverSelection());
    }

    getCodeDataObject(TUIText, m_textDesc, "textDesc", false);
    getCodeDataObject(TUICheckbox, m_checkInstantSale, "checkInstantSale", false);
    getCodeDataObject(TUICheckbox, m_checkAuction, "checkAuction", false);
    getCodeDataObject(TUITextbox, m_textboxInstantSale, "textboxInstantSale", false);
    getCodeDataObject(TUITextbox, m_textboxMinBid, "textboxMinBid", false);
    getCodeDataObject(TUITextbox, m_textboxDays, "textboxDays", false);
    getCodeDataObject(TUITextbox, m_textboxHours, "textboxHours", false);
    getCodeDataObject(TUITextbox, m_textboxMins, "textboxMins", false);
    getCodeDataObject(TUITextbox, m_textboxVendorPrice, "textboxVendorPrice", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIPage, m_pageRight, "right", false);
    getCodeDataObject(TUIText, m_textDescStock, "textDescStock", false);
    getCodeDataObject(TUIText, m_textObjectNameStock, "textObjectNameStock", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);

    {
        UIWidget *widget = nullptr;
        getCodeDataObject(TUIWidget, widget, "viewerStock", false);
        m_viewerStock = dynamic_cast<CuiWidget3dObjectListViewer *>(widget);
        if (m_viewerStock)
        {
            m_viewerStock->setCameraLodBias(2.0f);
            m_viewerStock->SetLocalTooltip(CuiStringIdsDialogs::tooltip_viewer_3d_controls().localize());
        }
    }

    getCodeDataObject(TUICheckbox, m_checkPremium, "checkPremium", false);

    m_textObjectNameStock->SetPreLocalized(true);
    m_textDescStock->SetPreLocalized(true);

    registerMediatorObject(*m_textDesc, true);
    registerMediatorObject(*m_checkInstantSale, true);
    registerMediatorObject(*m_checkAuction, true);
    registerMediatorObject(*m_textboxInstantSale, true);
    registerMediatorObject(*m_textboxMinBid, true);
    registerMediatorObject(*m_textboxDays, true);
    registerMediatorObject(*m_textboxHours, true);
    registerMediatorObject(*m_textboxMins, true);
    registerMediatorObject(*m_textboxVendorPrice, true);
    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_tabs, true);

    m_checkInstantSale->SetChecked(true, true);
    m_checkPremium->SetChecked(false, true);
}

SwgCuiAuctionSell::~SwgCuiAuctionSell()
{
    m_info->disconnectFromSelection(m_containerInventory->getTransceiverSelection());
    m_info->disconnectFromSelection(m_containerDatapad->getTransceiverSelection());

    m_containerInventory->setFilter(nullptr);
    m_containerInventory->setContainerProvider(nullptr);
    m_containerInventory->release();
    m_containerInventory = nullptr;
    delete m_containerFilterInventory;
    m_containerFilterInventory = nullptr;

    m_containerDatapad->setFilter(nullptr);
    m_containerDatapad->setContainerProvider(nullptr);
    m_containerDatapad->release();
    m_containerDatapad = nullptr;
    delete m_containerFilterDatapad;
    m_containerFilterDatapad = nullptr;

    m_info->release();
    m_info = nullptr;

    m_textDesc = nullptr;
    m_checkInstantSale = nullptr;
    m_checkAuction = nullptr;
    m_textboxInstantSale = nullptr;
    m_textboxMinBid = nullptr;
    m_textboxDays = nullptr;
    m_textboxHours = nullptr;
    m_textboxMins = nullptr;
    m_textboxVendorPrice = nullptr;
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;

    delete m_containerProviderInventory;
    m_containerProviderInventory = nullptr;
    delete m_containerProviderDatapad;
    m_containerProviderDatapad = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiAuctionSell::performActivate()
{
    float range = 0.0f;
    if (SwgCuiAuctionHost::get().getRangeForMenuType(SwgCuiAuctionTransactions::c_menuTypeTerminalAuctionUse, range))
    {
        setAssociatedObjectId(AuctionManagerClient::getMarketObjectId());
        setMaxRangeFromObject(range);
    }

    CuiManager::requestPointer(true);

    m_textboxVendorPrice->SetVisible(!AuctionManagerClient::isAtCommodityMarket());                                        // vtable +0xb4

    const NetworkId itemToSell = AuctionManagerClient::getItemToSellFromStock();
    if (!itemToSell.isValid())
    {
        m_tabs->SetVisible(true);
        m_info->activate();

        UIString sevenText;
        UIUtils::FormatInteger(sevenText, 7);
        UIString zeroText;
        UIUtils::FormatInteger(zeroText, 0);
        m_textboxDays->SetLocalText(sevenText);
        m_textboxHours->SetLocalText(zeroText);
        m_textboxMins->SetLocalText(zeroText);
        m_textboxVendorPrice->SetLocalText(zeroText);

        if (!m_containerInventory->getContainerObject())
            m_containerInventory->setContainerObject(SwgCuiAuctionHost::get().getPlayerInventory(), std::string());
        if (!m_containerDatapad->getContainerObject())
            m_containerDatapad->setContainerObject(SwgCuiAuctionHost::get().getPlayerDatapad(), std::string());

        bool canMakePremium = AuctionManagerClient::isAtCommodityMarket();
        if (canMakePremium && SwgCuiAuctionHost::get().hasPlayerCreature())                                               // Game::getPlayerCreature
            canMakePremium = SwgCuiAuctionHost::get().playerHasCommand("premium_auctions");                               // without a player the flag stays set
        m_checkPremium->SetVisible(canMakePremium);

        m_callback->connect(m_containerInventory->getTransceiverSelection(), *this, &SwgCuiAuctionSell::onSelectionChanged);
        m_callback->connect(m_containerDatapad->getTransceiverSelection(), *this, &SwgCuiAuctionSell::onSelectionChanged);

        OnTabbedPaneChanged(m_tabs);                                                                                       // UIEventCallback slot 22
    }
    else
    {
        m_tabs->SetVisible(false);
        m_pageRight->SetEnabled(true);
        m_checkPremium->SetVisible(false);

        m_callback->connect(*this, &SwgCuiAuctionSell::onDetailsReceived, static_cast<AuctionManagerClient::Messages::DetailsReceived *>(nullptr));

        const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(itemToSell);
        if (!data)
        {
            Warning("Unable to find item to sell from stock");
            deactivate();
            return;
        }
        populateDetails(*data);
    }

    CuiDialogsUtil::clearText(*m_textDesc);
    m_callback->connect(*this, &SwgCuiAuctionSell::onCreateAuctionResponse, static_cast<AuctionManagerClient::Messages::CreateAuctionResponse *>(nullptr));
}

void SwgCuiAuctionSell::OnTabbedPaneChanged(UIWidget *context)
{
    if (context != m_tabs)
        return;

    if (m_tabs->GetActiveTab() == 0)
    {
        m_containerDatapad->deactivate();
        m_containerInventory->activate();
        m_containerInventory->setViewType(m_containerDatapad->getViewType());
    }
    else
    {
        m_containerInventory->deactivate();
        m_containerDatapad->activate();
        m_containerDatapad->setViewType(m_containerInventory->getViewType());
    }

    onSelectionChanged(CuiContainerSelectionChanged::Payload(0, nullptr));
}

void SwgCuiAuctionSell::performDeactivate()
{
    CuiManager::requestPointer(false);

    m_callback->disconnect(*this, &SwgCuiAuctionSell::onCreateAuctionResponse, static_cast<AuctionManagerClient::Messages::CreateAuctionResponse *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAuctionSell::onDetailsReceived, static_cast<AuctionManagerClient::Messages::DetailsReceived *>(nullptr));
    m_callback->disconnect(m_containerInventory->getTransceiverSelection(), *this, &SwgCuiAuctionSell::onSelectionChanged);
    m_callback->disconnect(m_containerDatapad->getTransceiverSelection(), *this, &SwgCuiAuctionSell::onSelectionChanged);

    if (m_containerInventory->isActive())
        m_containerDatapad->setViewType(m_containerInventory->getViewType());
    else if (m_containerDatapad->isActive())
        m_containerInventory->setViewType(m_containerDatapad->getViewType());

    m_containerInventory->deactivate();
    m_containerDatapad->deactivate();
    m_info->deactivate();

    setIsUpdating(false);
}

void SwgCuiAuctionSell::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonCancel)
        closeThroughWorkspace();
    else if (context == m_buttonOk)
        ok();
}

void SwgCuiAuctionSell::OnTextboxChanged(UIWidget *context)
{
    if (context == m_textboxDays)
    {
        if (m_textboxDays->GetNumericIntegerValue() > 7)
            m_textboxDays->SetLocalText(Unicode::narrowToWide("7"));
    }
    else if (context == m_textboxHours)
    {
        if (m_textboxHours->GetNumericIntegerValue() > 24)
            m_textboxHours->SetLocalText(Unicode::narrowToWide("24"));
    }
    else if (context == m_textboxMins)
    {
        if (m_textboxMins->GetNumericIntegerValue() > 60)
            m_textboxMins->SetLocalText(Unicode::narrowToWide("60"));
    }
}

// the vendor price box is only visible at a vendor
void SwgCuiAuctionSell::ok()
{
    if (m_textboxVendorPrice->IsVisible())
        handleVendorOk();
    else
        handleAuctionOk();
}

void SwgCuiAuctionSell::handleVendorOk()
{
    bool isOwner = false;
    if (!AuctionManagerClient::isAtVendor(isOwner))
    {
        deactivate();
        return;
    }

    const int price = m_textboxVendorPrice->GetNumericIntegerValue();
    if (price <= 0)
    {
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_vendor_sell_invalid_price().localize());
        return;
    }

    NetworkId itemId;
    bool isVendorStockroomTransfer = false;
    if (!m_containerInventory->isActive() && !m_containerDatapad->isActive())
    {
        itemId = AuctionManagerClient::getItemToSellFromStock();
        isVendorStockroomTransfer = true;
    }
    else
    {
        SwgCuiInventoryContainer *const container = m_containerInventory->isActive() ? m_containerInventory : m_containerDatapad;
        const ClientObject *const object = container->getLastSelection();
        if (object)
            itemId = object->getNetworkId();
    }

    if (itemId.isValid())
        CuiAuctionManager::handleVendorSale(itemId, price, m_textDesc->GetLocalText(), true, false, isVendorStockroomTransfer);
    else
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_vendor_sell_no_item_selected().localize());
}

void SwgCuiAuctionSell::handleAuctionOk()
{
    const bool auction = m_checkAuction->IsChecked();
    const bool isPremium = m_checkPremium->IsVisible() && m_checkPremium->IsChecked();

    int price = 0;
    int totalSeconds = 0x93a80;                                                                                            // one week
    if (!auction)
    {
        price = m_textboxInstantSale->GetNumericIntegerValue();
        if (price < 1)
        {
            SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_sell_invalid_instant_price().localize());
            return;
        }
    }
    else
    {
        price = m_textboxMinBid->GetNumericIntegerValue();
        if (price < 1)
        {
            SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_sell_invalid_min_bid().localize());
            return;
        }

        const int days = m_textboxDays->GetNumericIntegerValue();
        const int hours = m_textboxHours->GetNumericIntegerValue();
        const int mins = m_textboxMins->GetNumericIntegerValue();
        totalSeconds = ((hours + days * 24) * 60 + mins) * 60;
        if (totalSeconds < 1)
        {
            SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_sell_invalid_time().localize());
            return;
        }
    }

    SwgCuiInventoryContainer *const container = m_containerInventory->isActive() ? m_containerInventory : m_containerDatapad;
    const ClientObject *const object = container->getLastSelection();
    if (!object)
    {
        SwgCuiAuctionTransactions::infoBox(CuiStringIdsAuction::err_sell_no_item_selected().localize());
        return;
    }

    CuiAuctionManager::handleAuctionSale(object->getNetworkId(), price, totalSeconds, !auction, m_textDesc->GetLocalText(), true, isPremium);
}

void SwgCuiAuctionSell::onCreateAuctionResponse(const AuctionManagerClient::Messages::CreateAuctionResponse::Payload &)
{
}

// a double clicked container (plain or wearable) opens in its own view
void SwgCuiAuctionSell::onObjectIconDoubleClick(ClientObject &obj, bool isInventory)
{
    if (!obj.getVolumeContainerProperty())
        return;

    const int got = obj.getGameObjectType();
    if (!SwgCuiAuctionTransactions::isContainerItemType(got))
        return;

    if (isInventory)
        m_containerInventory->setContainerObject(&obj, std::string());
    else
        m_containerDatapad->setContainerObject(&obj, std::string());
}

void SwgCuiAuctionSell::onSelectionChanged(const CuiContainerSelectionChanged::Payload &)
{
    bool haveSelection = false;
    if (m_containerInventory->isActive() && m_containerInventory->getLastSelection())
        haveSelection = true;
    else if (m_containerDatapad->isActive() && m_containerDatapad->getLastSelection())
        haveSelection = true;

    if (!haveSelection)
    {
        m_pageRight->SetEnabled(false);
    }
    else
    {
        m_pageRight->SetEnabled(true);
        UIWidget *const focused = m_pageRight->GetFocusedLeafWidget();                                                     // vtable +0xbc
        if (!focused || !focused->IsEnabled())
        {
            if (m_checkAuction->IsChecked())
                m_textboxMinBid->SetFocus();
            else
                m_textboxInstantSale->SetFocus();
        }
    }

    CuiDialogsUtil::clearText(*m_textDesc);
}

void SwgCuiAuctionSell::onDetailsReceived(const Data &data)
{
    const NetworkId itemToSell = AuctionManagerClient::getItemToSellFromStock();
    if (itemToSell.isValid() && AuctionHeader::itemId(data.header) == itemToSell)
        populateDetails(data);
}

void SwgCuiAuctionSell::populateDetails(const Data &data)
{
    if (m_viewerStock)
        m_viewerStock->clearObjects();

    if (!data.hasDetails)
    {
        m_textDescStock->SetLocalText(CuiStringIdsAuction::waiting_details().localize());
        AuctionManagerClient::requestDetails(AuctionHeader::itemId(data.header));
        CuiDialogsUtil::clearText(*m_textObjectNameStock);
        return;
    }

    UIString attributes;
    ObjectAttributeManager::formatAttributes(data.details.propertyList, attributes, false);
    m_textDescStock->SetLocalText(attributes);

    ClientObject *const object = AuctionManagerClient::getClientObjectForAuction(AuctionHeader::itemId(data.header));
    if (!object)
    {
        CuiDialogsUtil::clearText(*m_textObjectNameStock);
        return;
    }

    if (m_viewerStock)
    {
        m_viewerStock->addObject(object);
        m_viewerStock->setCameraForceTarget(true);
        m_viewerStock->setAutoZoomOutOnly(false);
        m_viewerStock->recomputeZoom();
        m_viewerStock->setCameraForceTarget(false);
    }
    m_textObjectNameStock->SetLocalText(object->getLocalizedName());
}
