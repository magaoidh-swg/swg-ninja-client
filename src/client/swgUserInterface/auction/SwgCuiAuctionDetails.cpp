// SwgCuiAuctionDetails.cpp -- see SwgCuiAuctionDetails.h.
#include "SwgCuiAuctionDetails.h"

#include "AuctionManagerClient.h"
#include "AuctionManagerClientData.h"
#include "ClientObject.h"
#include "ClientTextManager.h"
#include "Colors.h"
#include "CuiAuctionManager.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiPreferences.h"
#include "CuiStringIdsAuction.h"
#include "CuiUtils.h"
#include "CuiWidget3dObjectListViewer.h"
#include "Fatal.h"
#include "ObjectAttributeManager.h"
#include "SwgCuiAuctionHost.h"
#include "SwgCuiAuctionTransactions.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <string>

const char *const SwgCuiAuctionDetails::MediatorName = "WS_AuctionDetails";
const char *const SwgCuiAuctionDetails::PagePath = "/Auction.AuctionDetails";

SwgCuiAuctionDetails::SwgCuiAuctionDetails(UIPage &page)
: CuiMediator("SwgCuiAuctionDetails", page),
  UIEventCallback(),
  m_buttonExit(nullptr),
  m_buttonBid(nullptr),
  m_buttonRetrieve(nullptr),
  m_buttonSell(nullptr),
  m_buttonWithdraw(nullptr),
  m_buttonAccept(nullptr),
  m_buttonNext(nullptr),
  m_buttonPrev(nullptr),
  m_compositeText(nullptr),
  m_compositeDesc(nullptr),
  m_labelPrice(nullptr),
  m_textPrice(nullptr),
  m_textItemName(nullptr),
  m_textLocation(nullptr),
  m_textSeller(nullptr),
  m_textTime(nullptr),
  m_textType(nullptr),
  m_textDesc(nullptr),
  m_textAttribs(nullptr),
  m_viewer(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_itemId(),
  m_lastSecsRemaining(-1),
  m_elapsedTime(0.0f),
  m_buyButtonEnabled(true)
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    getCodeDataObject(TUIButton, m_buttonExit, "buttonExit", false);
    getCodeDataObject(TUIButton, m_buttonBid, "buttonBid", false);
    getCodeDataObject(TUIButton, m_buttonRetrieve, "buttonRetrieve", false);
    getCodeDataObject(TUIButton, m_buttonSell, "buttonSell", false);
    getCodeDataObject(TUIButton, m_buttonWithdraw, "buttonWithdraw", false);
    getCodeDataObject(TUIButton, m_buttonAccept, "buttonAccept", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIButton, m_buttonPrev, "buttonPrev", false);
    getCodeDataObject(TUIComposite, m_compositeText, "compositeText", false);
    getCodeDataObject(TUIComposite, m_compositeDesc, "compositeDesc", false);
    getCodeDataObject(TUIText, m_textPrice, "textPrice", false);
    getCodeDataObject(TUIText, m_labelPrice, "labelPrice", false);
    getCodeDataObject(TUIText, m_textItemName, "textItemName", false);
    getCodeDataObject(TUIText, m_textLocation, "textLocation", false);
    getCodeDataObject(TUIText, m_textSeller, "textSeller", false);
    getCodeDataObject(TUIText, m_textTime, "textTime", false);
    getCodeDataObject(TUIText, m_textType, "textType", false);
    getCodeDataObject(TUIText, m_textDesc, "textDesc", false);
    getCodeDataObject(TUIText, m_textAttribs, "textAttribs", false);

    {
        // The viewer is fetched with the widget type test (0xb); a page without the viewer leaves the pointer null (the original does not call Fatal here and would crash later).
        UIWidget *widget = nullptr;
        getCodeDataObject(TUIWidget, widget, "viewer", true);
        m_viewer = dynamic_cast<CuiWidget3dObjectListViewer *>(widget);
    }

    registerMediatorObject(*m_buttonExit, true);
    registerMediatorObject(*m_buttonBid, true);
    registerMediatorObject(*m_buttonRetrieve, true);
    registerMediatorObject(*m_buttonSell, true);
    registerMediatorObject(*m_buttonWithdraw, true);
    registerMediatorObject(*m_buttonAccept, true);
    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_buttonPrev, true);

    m_textPrice->SetPreLocalized(true);
    m_labelPrice->SetPreLocalized(true);
    m_textItemName->SetPreLocalized(true);
    m_textLocation->SetPreLocalized(true);
    m_textSeller->SetPreLocalized(true);
    m_textTime->SetPreLocalized(true);
    m_textType->SetPreLocalized(true);
    m_textDesc->SetPreLocalized(true);
    m_textAttribs->SetPreLocalized(true);
}

SwgCuiAuctionDetails::~SwgCuiAuctionDetails()
{
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiAuctionDetails::performActivate()
{
    float range = 0.0f;
    if (SwgCuiAuctionHost::get().getRangeForMenuType(SwgCuiAuctionTransactions::c_menuTypeTerminalAuctionUse, range))
    {
        setAssociatedObjectId(AuctionManagerClient::getMarketObjectId());
        setMaxRangeFromObject(range);
    }

    CuiManager::requestPointer(true);

    if (m_viewer)
        m_viewer->setPaused(false);

    m_callback->connect(*this, &SwgCuiAuctionDetails::onDetailsReceived, static_cast<AuctionManagerClient::Messages::DetailsReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiAuctionDetails::onAuctionToViewChanged, static_cast<AuctionManagerClient::Messages::AuctionToViewChanged *>(nullptr));

    onAuctionToViewChanged(NetworkId::cms_invalid);

    setIsUpdating(true);
}

void SwgCuiAuctionDetails::performDeactivate()
{
    CuiManager::requestPointer(false);

    if (m_viewer)
        m_viewer->setPaused(true);

    m_callback->disconnect(*this, &SwgCuiAuctionDetails::onAuctionToViewChanged, static_cast<AuctionManagerClient::Messages::AuctionToViewChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAuctionDetails::onDetailsReceived, static_cast<AuctionManagerClient::Messages::DetailsReceived *>(nullptr));

    m_itemId = NetworkId::cms_invalid;
    setIsUpdating(false);
}

void SwgCuiAuctionDetails::setBuyButtonEnabled(bool enabled)
{
    m_buyButtonEnabled = enabled;
}

void SwgCuiAuctionDetails::populate(const Data &data)
{
    m_itemId = AuctionHeader::itemId(data.header);

    UIString str;
    UIUtils::FormatInteger(str, data.header.highBid);
    m_textPrice->SetLocalText(str);

    const NetworkId itemId = AuctionHeader::itemId(data.header);
    const bool isRetrievable = AuctionManagerClient::isItemRetrievable(itemId);
    bool isWithdrawable = false;
    bool isAcceptable = false;
    if (!isRetrievable && AuctionManagerClient::isItemWithdrawable(itemId))
    {
        isWithdrawable = true;
        isAcceptable = AuctionManagerClient::isItemAcceptable(itemId);
    }

    m_buttonRetrieve->SetVisible(isRetrievable);                                                                           // vtable +0xb4
    m_buttonWithdraw->SetVisible(isWithdrawable);
    m_buttonAccept->SetVisible(isAcceptable);
    m_buttonBid->SetVisible(!isRetrievable && !isWithdrawable && !isAcceptable);

    if (AuctionManagerClient::isAtCommodityMarket())
    {
        m_buttonWithdraw->SetText(CuiStringIdsAuction::withdraw().localize());
        m_buttonSell->SetVisible(false);
        if (data.header.byte20 != 0)                                                                                       // data + 0x28: instant sale
        {
            m_textPrice->SetTextColor(UIColor::green);
            m_labelPrice->SetLocalText(CuiStringIdsAuction::details_instant_sale().localize());
            m_buttonBid->SetText(CuiStringIdsAuction::buy().localize());
        }
        else
        {
            m_textPrice->SetTextColor(UIColor::yellow);
            m_labelPrice->SetLocalText(CuiStringIdsAuction::details_high_bid().localize());
            m_buttonBid->SetText(CuiStringIdsAuction::place_bid().localize());
        }
        updateTimeRemaining(data.header.timer);
    }
    else
    {
        m_buttonBid->SetText(CuiStringIdsAuction::buy().localize());
        m_textPrice->SetTextColor(UIColor::green);
        m_labelPrice->SetLocalText(CuiStringIdsAuction::details_vendor_price().localize());
        m_textTime->SetVisible(false);

        if (AuctionManagerClient::isInStockroom(itemId))
        {
            m_buttonSell->SetVisible(true);
        }
        else
        {
            if (m_buttonWithdraw->IsVisible())
            {
                NetworkId playerId;
                if (SwgCuiAuctionHost::get().getPlayerNetworkId(playerId))                                                 // Game::getPlayer
                {
                    if (playerId == AuctionHeader::ownerId(data.header))                                                   // data + 0x38
                        m_buttonWithdraw->SetText(CuiStringIdsAuction::withdraw().localize());
                    else
                        m_buttonWithdraw->SetText(CuiStringIdsAuction::reject().localize());
                }
            }
            m_buttonSell->SetVisible(false);
        }
    }

    data.constructLocalizedName(str);
    m_textItemName->SetLocalText(str);

    Unicode::String location;
    AuctionManagerClient::localizeLocation(data.header.location, location, true, false);
    m_textLocation->SetLocalText(location);
    m_textSeller->SetLocalText(Unicode::narrowToWide(data.header.ownerName));

    m_compositeText->Pack();                                                                                               // vtable +0xec

    populateDetails(data);
}

void SwgCuiAuctionDetails::populateDetails(const Data &data)
{
    if (m_viewer)
        m_viewer->clearObjects();

    m_textType->SetLocalText(SwgCuiAuctionHost::get().getGameObjectTypeLocalizedName(data.header.itemType));

    if (!data.hasDetails)
    {
        m_textAttribs->SetLocalText(CuiStringIdsAuction::waiting_details().localize());
        m_textDesc->SetLocalText(Unicode::String());
        AuctionManagerClient::requestDetails(AuctionHeader::itemId(data.header));
    }
    else
    {
        UIString str;

        ObjectAttributeManager::AttributeVector merged;                                                                   // the file static, cleared first
        ClientObject *const displayObject = AuctionManagerClient::getClientObjectForAuction(m_itemId);
        if (!displayObject)
        {
            merged = data.details.propertyList;
        }
        else
        {
            if (m_viewer)
                m_viewer->addObject(displayObject);
            SwgCuiAuctionHost::get().populateMergedAttributes(displayObject, data.details.propertyList, merged);
        }
        ObjectAttributeManager::formatAttributes(merged, str, false);

        if (CuiPreferences::getDebugExamine())
        {
            const std::string yellow = Unicode::wideToNarrow(ClientTextManager::getColorCode(PackedRgb::solidYellow));
            const std::string reset = Unicode::wideToNarrow(ClientTextManager::getResetTagCode());
            std::string debugString;
            char text[256];

            std::snprintf(text, sizeof(text), "%soid: %s%s\n", yellow.c_str(), reset.c_str(), AuctionHeader::itemId(data.header).getValueString().c_str());
            debugString += text;
            std::snprintf(text, sizeof(text), "%slocation oid: %s%s\n", yellow.c_str(), reset.c_str(), data.locationId.getValueString().c_str());
            debugString += text;
            std::snprintf(text, sizeof(text), "%sowner oid: %s%s\n", yellow.c_str(), reset.c_str(), AuctionHeader::ownerId(data.header).getValueString().c_str());
            debugString += text;
            std::snprintf(text, sizeof(text), "%shigh bidder oid: %s%s\n", yellow.c_str(), reset.c_str(), AuctionHeader::highBidderId(data.header).getValueString().c_str());
            debugString += text;

            const Unicode::String wide = Unicode::narrowToWide(debugString);
            str.insert(str.begin(), wide.begin(), wide.end());                                                             // the debug lines go first
        }

        m_textAttribs->SetLocalText(str);
        m_textDesc->SetLocalText(data.details.userDescription);                                                            // data + 0x80

        if (m_viewer)
        {
            m_viewer->setCameraForceTarget(true);
            m_viewer->recomputeZoom();
            m_viewer->setCameraForceTarget(false);
        }
    }

    m_compositeDesc->Pack();                                                                                               // vtable +0xec
}

void SwgCuiAuctionDetails::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonExit)
    {
        closeThroughWorkspace();
        return;
    }

    if (context == m_buttonBid)
    {
        const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(m_itemId);
        if (data)
        {
            AuctionManagerClient::setAuctionToBidOn(m_itemId);
            if (data->header.byte20 != 0)                                                                                  // data + 0x28
                CuiMediatorFactory::activateInWorkspace("WS_AuctionBuy", false, true);
            else
                CuiMediatorFactory::activateInWorkspace("WS_AuctionBid", false, true);
        }
        return;
    }

    if (context == m_buttonRetrieve)
    {
        CuiAuctionManager::handleItemRetrieve(m_itemId);
        return;
    }

    if (context == m_buttonSell)
    {
        CuiMediatorFactory::deactivateInWorkspace("WS_AuctionSell");
        AuctionManagerClient::setItemToSellFromStock(m_itemId);
        CuiMediatorFactory::activateInWorkspace("WS_AuctionSell", false, true);
        closeThroughWorkspace();
        return;
    }

    if (context == m_buttonNext)
    {
        AuctionManagerClient::traverseAuctionToView(true);
        return;
    }

    if (context == m_buttonPrev)
    {
        AuctionManagerClient::traverseAuctionToView(false);
        return;
    }

    if (context == m_buttonWithdraw)
    {
        if (m_itemId.isValid())
            CuiAuctionManager::handleWithdraw(m_itemId, false);
        return;
    }

    if (context == m_buttonAccept && m_itemId.isValid())
        CuiAuctionManager::handleAcceptBid(m_itemId, false);
}

void SwgCuiAuctionDetails::onDetailsReceived(const Data &data)
{
    if (AuctionHeader::itemId(data.header) == m_itemId)
        populateDetails(data);
}

void SwgCuiAuctionDetails::onAuctionToViewChanged(const AuctionManagerClient::Messages::AuctionToViewChanged::Payload &)
{
    AuctionManagerClientData data;
    if (!AuctionManagerClient::getAuctionData(AuctionManagerClient::getAuctionToView(), data))
    {
        deactivate();
        return;
    }

    UIBaseObject *const parent = getPage().GetParent();
    if (parent)
        parent->MoveChild(&getPage(), UIBaseObject::Top);                                                                  // vtable +0x64 (page, 2)

    populate(data);
}

// the last value is never stored: the text is rebuilt every second until the type text is visible
void SwgCuiAuctionDetails::updateTimeRemaining(int secsRemaining)
{
    if (secsRemaining != m_lastSecsRemaining || !m_textType->IsVisible())
    {
        Unicode::String text;
        CuiUtils::FormatTimeDuration(text, secsRemaining, true, true, true, true, false);
        m_textTime->SetLocalText(text);
        m_textTime->SetVisible(true);                                                                                      // vtable +0xb4
    }
}

void SwgCuiAuctionDetails::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    m_elapsedTime += deltaTimeSecs;
    if (m_elapsedTime >= 1.0f)
    {
        m_elapsedTime = 0.0f;
        if (m_itemId != NetworkId::cms_invalid)
        {
            const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(m_itemId);
            if (data)
                updateTimeRemaining(data->header.timer);                                                                   // data + 0x24
        }
    }

    if (m_buttonBid && m_buttonBid->IsVisible() && !m_buyButtonEnabled)
        m_buttonBid->SetVisible(false);
}
