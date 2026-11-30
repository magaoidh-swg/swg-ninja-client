// SwgCuiAuctionListPane.cpp -- see SwgCuiAuctionListPane.h.
#include "SwgCuiAuctionListPane.h"

#include "AuctionManager.h"
#include "AuctionManagerClient.h"
#include "CuiAuctionManager.h"
#include "CuiMediatorFactory.h"
#include "CuiSettings.h"
#include "CuiStringIdsAuction.h"
#include "Fatal.h"
#include "SwgCuiAuctionFilter.h"
#include "SwgCuiAuctionHost.h"
#include "SwgCuiAuctionListBase.h"
#include "SwgCuiAuctionPaneTypes.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIMenuContext.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIText.h"
#include "UITable.h"
#include "UIString.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstddef>

namespace
{
    // the object flags of the ten pane types
    const int s_objectFlags[SwgCuiAuctionPaneTypes::T_numTypes] =
    {
        0x003,      // T_all: filter, bid
        0x04c,      // T_mySales: withdraw, accept, sell
        0x002,      // T_myBids: bid
        0x010,      // T_available: retrieve
        0x045,      // T_vendorSellerSelling: filter, withdraw, sell
        0x103,      // T_vendorSellerOffers: filter, bid, reject
        0x031,      // T_vendorSellerStockroom: filter, retrieve, sell from stock
        0x003,      // T_vendorBuyerSelling: filter, bid
        0x210,      // T_vendorBuyerOffers: retrieve, offer
        0x401       // T_location: filter, create waypoint
    };

    // the mediator names of the windows the buttons open
    const char *const c_workspaceDetails = "WS_AuctionDetails";
    const char *const c_workspaceSell = "WS_AuctionSell";
    const char *const c_workspaceBid = "WS_AuctionBid";
    const char *const c_workspaceBuy = "WS_AuctionBuy";
    const char *const c_workspaceSetPrice = "WS_VendorSetPrice";

    const char *const c_filterSuffix = "_SwgCuiAuctionFilter";
    const char *const c_settingFilterType = "filterType";                  // std::string static, initialised
    const char *const c_pageStatusFormat = "%d-%d";

    const UILowerString &auctionIdProperty()
    {
        static const UILowerString s_property("AuctionId");
        return s_property;
    }

    // the StringIds the original keeps in its file statics (all "ui_auc": details, buy, place_bid, sell_new, sell_from_stock
    // offer, reject, waypoint_to_vendor, withdraw, accept_bid, retrieve, list_test_status_no_entries
    // list_test_status_no_list, list_test_status_no_list_filter, page_text_prefix)
    const StringId &buyStringId()
    {
        static const StringId s_id("ui_auc", "buy");
        return s_id;
    }

    // the selected object of a UIText / UIButton that may be missing: nothing to do
    template <typename T>
    void setWidgetEnabled(T *widget, bool enabled)
    {
        if (widget)
            widget->SetEnabled(enabled);
    }

    // a fatal like getCodeDataObject's for the buttons the constructor looks up by hand (the original inlines the lookup and Fatal("Unable to find CodeData object '%s' from '%s'"))
    // is exactly getCodeDataObject(..., false)
}

const char *const SwgCuiAuctionListPane::PopupData::details = "details";
const char *const SwgCuiAuctionListPane::PopupData::buy = "buy";
const char *const SwgCuiAuctionListPane::PopupData::place_bid = "place_bid";
const char *const SwgCuiAuctionListPane::PopupData::sell_new = "sell_new";
const char *const SwgCuiAuctionListPane::PopupData::sell_from_stock = "sell_from_stock";
const char *const SwgCuiAuctionListPane::PopupData::offer = "offer";
const char *const SwgCuiAuctionListPane::PopupData::reject = "reject";
const char *const SwgCuiAuctionListPane::PopupData::withdraw = "withdraw";
const char *const SwgCuiAuctionListPane::PopupData::accept_bid = "accept_bid";
const char *const SwgCuiAuctionListPane::PopupData::retrieve = "retrieve";
const char *const SwgCuiAuctionListPane::PopupData::createWaypoint = "createWaypoint";

int SwgCuiAuctionListPane::getObjectFlags(int type)
{
    return type >= 0 && type < SwgCuiAuctionPaneTypes::T_numTypes ? s_objectFlags[type] : 0;
}

SwgCuiAuctionListPane::NetworkIdVector SwgCuiAuctionListPane::getIdsFromPopup(UIBaseObject &popup)
{
    UIString property;
    popup.GetProperty(auctionIdProperty(), property);                           // vtable +0x34

    Unicode::UnicodeStringVector tokens;
    Unicode::tokenize(property, tokens, nullptr, nullptr);

    NetworkIdVector ids;
    ids.reserve(tokens.size());
    for (Unicode::UnicodeStringVector::const_iterator it = tokens.begin(); it != tokens.end(); ++it)
        ids.push_back(NetworkId(UIUnicode::wideToNarrow(*it)));
    return ids;
}

void SwgCuiAuctionListPane::setIdsForPopup(UIBaseObject &popup, const NetworkIdVector &ids)
{
    std::string text;
    for (NetworkIdVector::const_iterator it = ids.begin(); it != ids.end(); ++it)
    {
        text += it->getValueString();
        text.push_back(' ');
    }
    popup.SetPropertyNarrow(auctionIdProperty(), text);
}

SwgCuiAuctionListPane::SwgCuiAuctionListPane(const char *debugName, UIPage &page, int type, SwgCuiAuctionListBase &listRoot, bool disableBuyInDetails)
: CuiMediator(debugName, page),
  UIEventCallback(),
  m_listRoot(&listRoot),
  m_callback(new MessageDispatch::Callback),
  m_filter(nullptr),
  m_type(type),
  m_auctionListType(SwgCuiAuctionPaneTypes::getAuctionListType(type)),
  m_view(nullptr),
  m_buttonBid(nullptr),
  m_buttonDetails(nullptr),
  m_buttonWithdraw(nullptr),
  m_buttonAccept(nullptr),
  m_unusedB0(nullptr),
  m_unusedB4(nullptr),
  m_buttonRetrieve(nullptr),
  m_buttonSell(nullptr),
  m_buttonSellFromStock(nullptr),
  m_buttonOffer(nullptr),
  m_buttonChangePrice(nullptr),
  m_buttonReject(nullptr),
  m_buttonCreateWaypoint(nullptr),
  m_textListStatus(nullptr),
  m_textPaging(nullptr),
  m_buttonPagePrev(nullptr),
  m_buttonPageNext(nullptr),
  m_disableBuyInDetails(disableBuyInDetails)
{
    const int objectFlags = s_objectFlags[type];

    if (objectFlags & OF_filter)
    {
        UIPage *pageFilter = nullptr;
        getCodeDataObject(TUIPage, pageFilter, "pageFilter", false);
        if (pageFilter)
        {
            // the type tree shows an "all" node on the vendor tabs (types 4 .. 8)
            const bool includeAllNode = type == SwgCuiAuctionPaneTypes::T_vendorSellerSelling || type == SwgCuiAuctionPaneTypes::T_vendorSellerOffers ||
                                        type == SwgCuiAuctionPaneTypes::T_vendorSellerStockroom || type == SwgCuiAuctionPaneTypes::T_vendorBuyerSelling ||
                                        type == SwgCuiAuctionPaneTypes::T_vendorBuyerOffers;
            const std::string filterDebugName = getMediatorDebugName() + c_filterSuffix;
            m_filter = new SwgCuiAuctionFilter(*pageFilter, filterDebugName.c_str(), includeAllNode);
            m_filter->fetch();
        }
    }

    UITable *table = nullptr;
    getCodeDataObject(TUITable, table, "table", false);
    m_view = new View(*this, *table, m_filter, type);

    getCodeDataObject(TUIText, m_textListStatus, "textListStatus", true);
    if (m_textListStatus)
    {
        m_textListStatus->SetPreLocalized(true);
        m_textListStatus->SetVisible(false);                                    // vtable +0xb4
    }

    if (objectFlags & OF_bid)
        getCodeDataObject(TUIButton, m_buttonBid, "buttonBid", false);
    if (objectFlags & OF_withdraw)
        getCodeDataObject(TUIButton, m_buttonWithdraw, "buttonWithdraw", false);
    if (objectFlags & OF_accept)
        getCodeDataObject(TUIButton, m_buttonAccept, "buttonAccept", false);
    if (objectFlags & OF_retrieve)
        getCodeDataObject(TUIButton, m_buttonRetrieve, "buttonRetrieve", false);
    if (objectFlags & OF_sell)
        getCodeDataObject(TUIButton, m_buttonSell, "buttonSell", false);
    if (objectFlags & OF_sellFromStock)
        getCodeDataObject(TUIButton, m_buttonSellFromStock, "buttonSellFromStock", false);
    if (objectFlags & OF_offer)
        getCodeDataObject(TUIButton, m_buttonOffer, "buttonOffer", false);
    if (objectFlags & OF_changePrice)
        getCodeDataObject(TUIButton, m_buttonChangePrice, "buttonChangePrice", false);
    if (objectFlags & OF_reject)
        getCodeDataObject(TUIButton, m_buttonReject, "buttonReject", false);
    if (objectFlags & OF_createWaypoint)
        getCodeDataObject(TUIButton, m_buttonCreateWaypoint, "buttonCreateWaypoint", false);

    getCodeDataObject(TUIText, m_textPaging, "textPaging", true);
    getCodeDataObject(TUIButton, m_buttonPagePrev, "buttonPagePrev", true);
    getCodeDataObject(TUIButton, m_buttonPageNext, "buttonPageNext", true);

    if (m_buttonBid)
        registerMediatorObject(*m_buttonBid, true);
    if (m_buttonWithdraw)
        registerMediatorObject(*m_buttonWithdraw, true);
    if (m_buttonAccept)
        registerMediatorObject(*m_buttonAccept, true);
    if (m_buttonRetrieve)
        registerMediatorObject(*m_buttonRetrieve, true);
    if (m_buttonSell)
        registerMediatorObject(*m_buttonSell, true);
    if (m_buttonSellFromStock)
        registerMediatorObject(*m_buttonSellFromStock, true);
    if (m_buttonOffer)
        registerMediatorObject(*m_buttonOffer, true);
    if (m_buttonChangePrice)
        registerMediatorObject(*m_buttonChangePrice, true);
    if (m_buttonReject)
        registerMediatorObject(*m_buttonReject, true);
    if (m_buttonCreateWaypoint)
        registerMediatorObject(*m_buttonCreateWaypoint, true);
    if (m_buttonPagePrev)
        registerMediatorObject(*m_buttonPagePrev, true);
    if (m_buttonPageNext)
        registerMediatorObject(*m_buttonPageNext, true);
    if (m_textPaging)
        m_textPaging->SetPreLocalized(true);
}

SwgCuiAuctionListPane::~SwgCuiAuctionListPane()
{
    delete m_callback;
    m_callback = nullptr;

    if (m_filter)
    {
        m_filter->release();
        m_filter = nullptr;
    }

    delete m_view;
    m_view = nullptr;

    m_buttonBid = nullptr;
}

void SwgCuiAuctionListPane::performActivate()
{
    if (m_filter)
        m_filter->activate();

    getPage().SetEnabled(true);

    m_view->setActive(true);

    requestUpdate(true, 0);

    m_callback->connect(*this, &SwgCuiAuctionListPane::onTraverseAuctionToView, static_cast<AuctionManagerClient::Messages::TraverseAuctionToView *>(nullptr));
    m_callback->connect(m_view->getTransceiverDoubleClick(), *this, &SwgCuiAuctionListPane::onViewDoubleClick);
    m_callback->connect(m_view->getTransceiverSelectionChanged(), *this, &SwgCuiAuctionListPane::onViewSelectionChanged);
    m_callback->connect(m_view->getTransceiverContextRequest(), *this, &SwgCuiAuctionListPane::onViewContextRequest);

    setIsUpdating(true);

    updateButtonStates();
}

void SwgCuiAuctionListPane::performDeactivate()
{
    UIMenuContext::PopContextWidgets(nullptr);

    if (m_filter)
        m_filter->deactivate();

    m_view->setActive(false);

    m_callback->disconnect(*this, &SwgCuiAuctionListPane::onTraverseAuctionToView, static_cast<AuctionManagerClient::Messages::TraverseAuctionToView *>(nullptr));
    m_callback->disconnect(m_view->getTransceiverSelectionChanged(), *this, &SwgCuiAuctionListPane::onViewSelectionChanged);
    m_callback->disconnect(m_view->getTransceiverDoubleClick(), *this, &SwgCuiAuctionListPane::onViewDoubleClick);
    m_callback->disconnect(m_view->getTransceiverContextRequest(), *this, &SwgCuiAuctionListPane::onViewContextRequest);

    setIsUpdating(false);
}

void SwgCuiAuctionListPane::requestUpdate(bool optional, int incrementIndex)
{
    int currentIndex = 0;
    bool hasMoreAuctions = false;
    static AuctionManagerClient::DataVector s_data;
    AuctionManagerClient::getAuctions(static_cast<AuctionManagerClient::AuctionListType>(m_auctionListType), s_data, currentIndex, hasMoreAuctions);

    bool shouldUpdate = !optional;
    if (!shouldUpdate)
    {
        // only the "all" and the vendor selling lists are optional; the others always ask
        if (m_auctionListType != AuctionManagerClient::T_all && m_auctionListType != AuctionManagerClient::T_vendorSelling)
            shouldUpdate = true;
        else if (!AuctionManagerClient::isListValid(static_cast<AuctionManagerClient::AuctionListType>(m_auctionListType)) && (!m_textListStatus || !m_filter))
            shouldUpdate = true;                                                // no list yet received and no filter + status text to wait for
    }

    if (shouldUpdate)
        m_view->requestUpdate(currentIndex + incrementIndex);

    updateTextListStatus();
}

const NetworkId &SwgCuiAuctionListPane::findSelectedAuction(bool warn) const
{
    return m_view->findSelectedAuction(warn);
}

// the original is a plain cdecl: ECX holds the pane and the jump goes to the view's findSelectedAuctions
const SwgCuiAuctionListPane::NetworkIdVector &SwgCuiAuctionListPane::findSelectedAuctions(bool warn) const
{
    return m_view->findSelectedAuctions(warn);
}

void SwgCuiAuctionListPane::showDetails(const NetworkId &id) const
{
    if (!id.isValid())
        return;

    AuctionManagerClient::setAuctionToView(id);
    CuiMediator *const details = CuiMediatorFactory::activateInWorkspace(c_workspaceDetails, false, true);
    if (details)
        SwgCuiAuctionHost::get().setDetailsBuyEnabled(*details, !m_disableBuyInDetails);
}

void SwgCuiAuctionListPane::startSale() const
{
    CuiMediatorFactory::deactivateInWorkspace(c_workspaceSell);
    AuctionManagerClient::setItemToSellFromStock(NetworkId::cms_invalid);
    CuiMediatorFactory::activateInWorkspace(c_workspaceSell, false, true);
}

void SwgCuiAuctionListPane::retrieve(const NetworkIdVector &ids) const
{
    for (NetworkIdVector::const_iterator it = ids.begin(); it != ids.end(); ++it)
        retrieve(*it);
}

void SwgCuiAuctionListPane::retrieve(const NetworkId &id) const
{
    if (id.isValid() && AuctionManagerClient::isItemRetrievable(id))
        CuiAuctionManager::handleItemRetrieve(id);
}

void SwgCuiAuctionListPane::withdraw(const NetworkIdVector &ids) const
{
    for (NetworkIdVector::const_iterator it = ids.begin(); it != ids.end(); ++it)
        withdraw(*it);
}

void SwgCuiAuctionListPane::withdraw(const NetworkId &id) const
{
    if (id.isValid() && AuctionManagerClient::isItemWithdrawable(id))
        CuiAuctionManager::handleWithdraw(id, false);
}

void SwgCuiAuctionListPane::acceptBid(const NetworkId &id)
{
    if (id.isValid())
        CuiAuctionManager::handleAcceptBid(id, false);                          // no arguments in the original
}

void SwgCuiAuctionListPane::enterBid() const
{
    enterBid(findSelectedAuction(true));
}

void SwgCuiAuctionListPane::enterBid(const NetworkId &auctionId) const
{
    if (!auctionId.isValid())
        return;

    const AuctionManagerClient::Data *const data = AuctionManagerClient::findAuction(auctionId);
    if (!data)
        return;

    AuctionManagerClient::setAuctionToBidOn(auctionId);
    const bool atCommodityMarket = AuctionManagerClient::isAtCommodityMarket();
    if (data->header.byte20 == 0 && atCommodityMarket)                          // header+0x20: the buy now flag
        CuiMediatorFactory::activateInWorkspace(c_workspaceBid, false, true);
    else
        CuiMediatorFactory::activateInWorkspace(c_workspaceBuy, false, true);
}

void SwgCuiAuctionListPane::setPrice(const NetworkId &id) const
{
    if (!id.isValid())
        return;
    AuctionManagerClient::setAuctionToSetPriceOn(id);
    CuiMediatorFactory::activateInWorkspace(c_workspaceSetPrice, false, true);
}

void SwgCuiAuctionListPane::reject(const NetworkId &id) const
{
    if (id.isValid())
        CuiAuctionManager::handleReject(id, false);
}

void SwgCuiAuctionListPane::createWaypoint(const NetworkId &id) const
{
    if (!id.isValid())
        return;

    const AuctionManagerClient::Data *const data = AuctionManagerClient::findAuction(id);
    if (!data)
        return;

    std::string planet;
    std::string region;
    std::string name;
    NetworkId marketId;
    int x = 0;
    int z = 0;
    AuctionManager::separateLocation(data->header.location, planet, region, name, marketId, x, z);

    const Unicode::String waypointName = CuiStringIdsAuction::waypoint_to_vendor().localize();
    SwgCuiAuctionHost::get().requestWaypoint(waypointName, planet, static_cast<float>(x), 0.0f, static_cast<float>(z));
}

void SwgCuiAuctionListPane::sellFromStock(const NetworkId &id) const
{
    if (!id.isValid())
        return;
    CuiMediatorFactory::deactivateInWorkspace(c_workspaceSell);
    AuctionManagerClient::setItemToSellFromStock(id);
    CuiMediatorFactory::activateInWorkspace(c_workspaceSell, false, true);
}

// the handler of the TraverseAuctionToView transceiver
void SwgCuiAuctionListPane::onTraverseAuctionToView(const bool &forward)
{
    m_view->traverseAuctionToView(forward);
    showDetails(findSelectedAuction(true));
}

void SwgCuiAuctionListPane::onViewDoubleClick(const View &view)
{
    if (view.getType() == m_type)
        showDetails(findSelectedAuction(true));
}

void SwgCuiAuctionListPane::onViewSelectionChanged(const View &view)
{
    if (view.getType() == m_type)
        updateButtonStates();
}

void SwgCuiAuctionListPane::onViewContextRequest(const View::Messages::ContextRequest::Payload &payload)
{
    const UIPoint &location = payload.second.second;
    const NetworkId &selectedAuctionId = payload.second.first;
    if (!selectedAuctionId.isValid())
        return;

    const AuctionManagerClient::Data *const data = AuctionManagerClient::findAuction(selectedAuctionId);
    if (!data)
        return;

    UIPopupMenu *const popup = UIPopupMenu::CreatePopupMenu(getPage());
    if (!popup)
        return;

    popup->AddItem(PopupData::details, CuiStringIdsAuction::details().localize());
    if (m_buttonBid)
    {
        if (data->header.byte20 == 0)
            popup->AddItem(PopupData::place_bid, CuiStringIdsAuction::place_bid().localize());
        else
            popup->AddItem(PopupData::buy, buyStringId().localize());
    }
    if (m_buttonSell)
        popup->AddItem(PopupData::sell_new, CuiStringIdsAuction::sell_new().localize());
    if (m_buttonSellFromStock)
        popup->AddItem(PopupData::sell_from_stock, CuiStringIdsAuction::sell_from_stock().localize());
    if (m_buttonOffer)
        popup->AddItem(PopupData::offer, CuiStringIdsAuction::offer().localize());
    if (m_buttonReject)
        popup->AddItem(PopupData::reject, CuiStringIdsAuction::reject().localize());
    if (m_buttonCreateWaypoint)
        popup->AddItem(PopupData::createWaypoint, CuiStringIdsAuction::waypoint_to_vendor().localize());
    if (m_buttonWithdraw && isSelectionWithdrawable())
        popup->AddItem(PopupData::withdraw, CuiStringIdsAuction::withdraw().localize());
    if (m_buttonAccept && isSelectionAcceptable())
        popup->AddItem(PopupData::accept_bid, CuiStringIdsAuction::accept_bid().localize());
    if (m_buttonRetrieve && isSelectionRetrievable())
        popup->AddItem(PopupData::retrieve, CuiStringIdsAuction::retrieve().localize());

    popup->SetLocation(location, false);
    popup->AddCallback(this);
    setIdsForPopup(*popup, findSelectedAuctions(false));
    UIMenuContext::PushContextWidget(popup, 0, true);
}

// the view reaches it through the thunk
void SwgCuiAuctionListPane::updateTextListStatus()
{
    if (!m_textListStatus && !m_textPaging)
        return;

    int currentIndex = 0;
    bool hasMoreAuctions = false;
    AuctionManagerClient::DataVector dv;
    AuctionManagerClient::getAuctions(static_cast<AuctionManagerClient::AuctionListType>(m_auctionListType), dv, currentIndex, hasMoreAuctions);

    const AuctionManagerClient::AuctionListType listType = static_cast<AuctionManagerClient::AuctionListType>(m_auctionListType);
    bool ready = true;
    if (!AuctionManagerClient::isListRequestOutstanding(listType))
    {
        if (!AuctionManagerClient::isListValid(listType))
        {
            if (m_textListStatus)
                m_textListStatus->SetLocalText(m_filter ? CuiStringIdsAuction::list_test_status_no_list_filter().localize() : CuiStringIdsAuction::list_test_status_no_list().localize());
            ready = false;
        }
        else if (dv.empty())
        {
            if (m_textListStatus)
                m_textListStatus->SetLocalText(CuiStringIdsAuction::list_test_status_no_entries().localize());
            ready = false;
        }
    }

    if (m_textListStatus)
        m_textListStatus->SetVisible(!ready);                                   // vtable +0xb4

    if (m_textPaging)
    {
        if (!ready)
            m_textPaging->SetVisible(false);
        else
        {
            m_textPaging->SetVisible(true);
            char buffer[128];
            std::snprintf(buffer, sizeof(buffer), c_pageStatusFormat, currentIndex + 1, currentIndex + static_cast<int>(dv.size()));
            m_textPaging->SetLocalText(CuiStringIdsAuction::page_text_prefix().localize() + UIUnicode::narrowToWide(std::string(buffer)));
        }
    }

    if (m_buttonPagePrev)
        m_buttonPagePrev->SetVisible(currentIndex > 0);
    if (m_buttonPageNext)
        m_buttonPageNext->SetVisible(hasMoreAuctions);
}

bool SwgCuiAuctionListPane::isSelectionWithdrawable() const
{
    const NetworkIdVector &ids = findSelectedAuctions(false);
    for (NetworkIdVector::const_iterator it = ids.begin(); it != ids.end(); ++it)
        if (AuctionManagerClient::isItemWithdrawable(*it))
            return true;
    return false;
}

bool SwgCuiAuctionListPane::isSelectionAcceptable() const
{
    const NetworkIdVector &ids = findSelectedAuctions(false);
    for (NetworkIdVector::const_iterator it = ids.begin(); it != ids.end(); ++it)
        if (AuctionManagerClient::isItemAcceptable(*it))
            return true;
    return false;
}

bool SwgCuiAuctionListPane::isSelectionRetrievable() const
{
    const NetworkIdVector &ids = findSelectedAuctions(false);
    for (NetworkIdVector::const_iterator it = ids.begin(); it != ids.end(); ++it)
        if (AuctionManagerClient::isItemRetrievable(*it))
            return true;
    return false;
}

void SwgCuiAuctionListPane::updateButtonStates()
{
    const AuctionManagerClient::Data *const data = AuctionManagerClient::findAuction(findSelectedAuction(false));

    if (m_buttonWithdraw)
        m_buttonWithdraw->SetEnabled(data && isSelectionWithdrawable());
    if (m_buttonAccept)
        m_buttonAccept->SetEnabled(data && isSelectionAcceptable());
    if (m_buttonRetrieve)
        m_buttonRetrieve->SetEnabled(data && isSelectionRetrievable());
    setWidgetEnabled(m_buttonDetails, data != nullptr);
    setWidgetEnabled(m_buttonSellFromStock, data != nullptr);
    setWidgetEnabled(m_buttonChangePrice, data != nullptr);
    setWidgetEnabled(m_buttonReject, data != nullptr);
    setWidgetEnabled(m_buttonCreateWaypoint, data != nullptr);
}

void SwgCuiAuctionListPane::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonBid)
        enterBid();
    else if (context == m_buttonDetails)
        showDetails(findSelectedAuction(true));
    else if (context == m_buttonWithdraw)
        withdraw(findSelectedAuctions(true));
    else if (context == m_buttonAccept)
        acceptBid(findSelectedAuction(true));
    else if (context == m_buttonRetrieve)
        retrieve(findSelectedAuctions(true));
    else if (context == m_buttonSell)
        startSale();
    else if (context == m_buttonSellFromStock)
        sellFromStock(findSelectedAuction(true));
    else if (context == m_buttonOffer)
        startSale();
    else if (context == m_buttonChangePrice)
        setPrice(findSelectedAuction(true));
    else if (context == m_buttonReject)
        reject(findSelectedAuction(true));
    else if (context == m_buttonCreateWaypoint)
        createWaypoint(findSelectedAuction(true));
    else if (context == m_buttonPagePrev)
        requestUpdate(false, -c_pageSize);
    else if (context == m_buttonPageNext)
        requestUpdate(false, c_pageSize);
}

void SwgCuiAuctionListPane::OnPopupMenuSelection(UIWidget *context)
{
    UIPopupMenu *const popup = dynamic_cast<UIPopupMenu *>(context);
    if (!popup)
        return;

    const NetworkIdVector ids = getIdsFromPopup(*popup);
    if (ids.empty())
        return;

    const NetworkId &id = ids.back();
    if (!AuctionManagerClient::findAuction(id))
        return;

    const std::string &selected = popup->GetSelectedName();
    if (selected == PopupData::details)
        showDetails(id);
    else if (selected == PopupData::buy || selected == PopupData::place_bid)
        enterBid(id);
    else if (selected == PopupData::sell_new || selected == PopupData::offer)
        startSale();
    else if (selected == PopupData::sell_from_stock)
        sellFromStock(id);
    else if (selected == PopupData::reject)
        reject(id);
    else if (selected == PopupData::createWaypoint)
        createWaypoint(id);
    else if (selected == PopupData::withdraw)
        withdraw(ids);
    else if (selected == PopupData::accept_bid)
        acceptBid(id);
    else if (selected == PopupData::retrieve)
        retrieve(ids);
}

void SwgCuiAuctionListPane::update(float deltaTimeSecs)
{
    if (m_view)
        m_view->update(deltaTimeSecs);
}

void SwgCuiAuctionListPane::saveSettings() const
{
    CuiMediator::saveSettings();
    if (m_filter)
        CuiSettings::saveInteger(getMediatorDebugName(), c_settingFilterType, m_filter->getSelectedObjectType());
}

void SwgCuiAuctionListPane::loadSettings()
{
    CuiMediator::loadSettings();
    if (m_filter)
    {
        int filterType = 0;
        if (CuiSettings::loadInteger(getMediatorDebugName(), c_settingFilterType, filterType))
            m_filter->setSelectedObjectType(filterType, false);
    }
}

// ---- the SwgCuiAuctionPaneLink face of the pane ---------------------------------------------------------------------------------------------------------------------------------
namespace
{
    // the list window holds panes through this interface (SwgCuiAuctionHost.h); the original holds the SwgCuiAuctionListPane itself and calls its CuiMediator members directly
    class PaneLink : public SwgCuiAuctionPaneLink
    {
    public:
        explicit PaneLink(SwgCuiAuctionListPane *pane) : m_pane(pane), m_refs(0) {}
        virtual void fetch() { ++m_refs; m_pane->fetch(); }
        virtual void release()                                                                    // the last release deletes the pane
        {
            SwgCuiAuctionListPane *const pane = m_pane;
            const bool last = --m_refs <= 0;
            pane->release();
            if (last)
                delete this;
        }
        virtual void activate() { m_pane->activate(); }
        virtual void deactivate() { m_pane->deactivate(); }
        virtual void requestUpdate(bool optional, int startingIndex) { m_pane->requestUpdate(optional, startingIndex); }
        virtual void showSelectedDetails() { m_pane->showDetails(m_pane->findSelectedAuction(true)); }
        SwgCuiAuctionListPane *getPane() const { return m_pane; }
    private:
        SwgCuiAuctionListPane *m_pane;
        int m_refs;
    };
}

SwgCuiAuctionPaneLink *SwgCuiAuctionListPane::createLink(const char *debugName, UIPage &page, int type, SwgCuiAuctionListBase &listRoot, bool disableBuyInDetails)
{
    return new PaneLink(new SwgCuiAuctionListPane(debugName, page, type, listRoot, disableBuyInDetails));
}

SwgCuiAuctionListPane *SwgCuiAuctionListPane::getPaneOfLink(SwgCuiAuctionPaneLink *link)
{
    PaneLink *const paneLink = dynamic_cast<PaneLink *>(link);
    return paneLink ? paneLink->getPane() : nullptr;
}

void SwgCuiAuctionListPane::checkLayout()
{
    // the offsets of the members relative to the first one (+0x88 in the original: this build's CuiMediator base is not 0x84 bytes, STL strings and vectors differ from STLport's)
#define SWG_PANE_OFFSET(member, offset) static_assert(offsetof(SwgCuiAuctionListPane, member) - offsetof(SwgCuiAuctionListPane, m_listRoot) == (offset) - 0x88, #member)
    SWG_PANE_OFFSET(m_callback, 0x8c);
    SWG_PANE_OFFSET(m_filter, 0x90);
    SWG_PANE_OFFSET(m_type, 0x94);
    SWG_PANE_OFFSET(m_auctionListType, 0x98);
    SWG_PANE_OFFSET(m_view, 0x9c);
    SWG_PANE_OFFSET(m_buttonBid, 0xa0);
    SWG_PANE_OFFSET(m_buttonDetails, 0xa4);
    SWG_PANE_OFFSET(m_buttonWithdraw, 0xa8);
    SWG_PANE_OFFSET(m_buttonAccept, 0xac);
    SWG_PANE_OFFSET(m_buttonRetrieve, 0xb8);
    SWG_PANE_OFFSET(m_buttonSell, 0xbc);
    SWG_PANE_OFFSET(m_buttonSellFromStock, 0xc0);
    SWG_PANE_OFFSET(m_buttonOffer, 0xc4);
    SWG_PANE_OFFSET(m_buttonChangePrice, 0xc8);
    SWG_PANE_OFFSET(m_buttonReject, 0xcc);
    SWG_PANE_OFFSET(m_buttonCreateWaypoint, 0xd0);
    SWG_PANE_OFFSET(m_textListStatus, 0xd4);
    SWG_PANE_OFFSET(m_textPaging, 0xd8);
    SWG_PANE_OFFSET(m_buttonPagePrev, 0xdc);
    SWG_PANE_OFFSET(m_buttonPageNext, 0xe0);
    SWG_PANE_OFFSET(m_disableBuyInDetails, 0xe4);
#undef SWG_PANE_OFFSET
}
