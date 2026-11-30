// SwgCuiAuctionSell.h -- the "sell an item" window ("WS_AuctionSell", page "/Auction.AuctionSell"): the inventory and the datapad of the player as two tabbed container
// views with the item info, and the sale form (instant sale or auction with the minimum bid and the duration in days / hours / minutes, the premium check box, the
// vendor price, the description).  At a vendor the window sells a stockroom item (the id the details window put into AuctionManagerClient::setItemToSellFromStock) and shows
// the stock item instead of the containers.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONSELL_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONSELL_H

#include "AuctionManagerClient.h"
#include "AuctionManagerClientData.h"
#include "CuiContainerSelectionChanged.h"
#include "CuiIconManagerCallback.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "SwgCuiInventoryContainerFilter.h"
#include "UIEventCallback.h"

class ClientObject;
class CuiWidget3dObjectListViewer;
class SwgCuiContainerProviderDefault;
class SwgCuiInventoryContainer;
class SwgCuiInventoryInfo;
class UIButton;
class UICheckbox;
class UIPage;
class UITabbedPane;
class UIText;
class UITextbox;
namespace MessageDispatch { class Callback; }

class SwgCuiAuctionSell : public CuiMediator, public UIEventCallback
{
public:
    typedef AuctionManagerClientData Data;

    static const char *const MediatorName;      // "WS_AuctionSell"
    static const char *const PagePath;          // "/Auction.AuctionSell"

    // SwgCuiAuctionSellNamespace::IconCallback: double clicking a container item opens it in the same view
    class IconCallback : public CuiIconManagerCallback
    {
    public:
        IconCallback(SwgCuiAuctionSell &sell, bool isInventory) : m_sell(&sell), m_isInventory(isInventory) {}
        virtual ~IconCallback() {}
        virtual void overrideTooltip(const ClientObject &obj, Unicode::String &str) const;                           // empty
        virtual bool overrideDoubleClick(const UIWidget &viewer) const;                                              // always true
    private:
        SwgCuiAuctionSell *m_sell;                                                                                    // +4
        bool m_isInventory;                                                                                           // +8
    };

    // SwgCuiAuctionSellNamespace::ContainerFilter: owns the IconCallback
    class ContainerFilter : public SwgCuiInventoryContainerFilter
    {
    public:
        ContainerFilter(SwgCuiAuctionSell &sell, bool isInventory);
        virtual ~ContainerFilter();
    };

    explicit SwgCuiAuctionSell(UIPage &page);

    virtual void OnTabbedPaneChanged(UIWidget *context);    // UIEventCallback slot 22
    virtual void OnButtonPressed(UIWidget *context);        // UIEventCallback slot 11
    virtual void OnTextboxChanged(UIWidget *context);       // UIEventCallback slot 20

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------
    void ok();
    void handleVendorOk();
    void handleAuctionOk();
    void onCreateAuctionResponse(const AuctionManagerClient::Messages::CreateAuctionResponse::Payload &payload);
    void onObjectIconDoubleClick(ClientObject &obj, bool isInventory);
    void onSelectionChanged(const CuiContainerSelectionChanged::Payload &payload);
    void onDetailsReceived(const Data &data);
    void populateDetails(const Data &data);

    SwgCuiInventoryContainer *getContainerInventory() const { return m_containerInventory; }
    SwgCuiInventoryContainer *getContainerDatapad() const { return m_containerDatapad; }
    SwgCuiInventoryInfo *getInfo() const { return m_info; }
    UIText *getTextDesc() const { return m_textDesc; }
    UICheckbox *getCheckInstantSale() const { return m_checkInstantSale; }
    UICheckbox *getCheckAuction() const { return m_checkAuction; }
    UITextbox *getTextboxInstantSale() const { return m_textboxInstantSale; }
    UITextbox *getTextboxMinBid() const { return m_textboxMinBid; }
    UITextbox *getTextboxDays() const { return m_textboxDays; }
    UITextbox *getTextboxHours() const { return m_textboxHours; }
    UITextbox *getTextboxMins() const { return m_textboxMins; }
    UITextbox *getTextboxVendorPrice() const { return m_textboxVendorPrice; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIPage *getPageRight() const { return m_pageRight; }
    UIText *getTextDescStock() const { return m_textDescStock; }
    UIText *getTextObjectNameStock() const { return m_textObjectNameStock; }
    CuiWidget3dObjectListViewer *getViewerStock() const { return m_viewerStock; }
    UICheckbox *getCheckPremium() const { return m_checkPremium; }
    UITabbedPane *getTabs() const { return m_tabs; }

protected:
    virtual ~SwgCuiAuctionSell();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAuctionSell(const SwgCuiAuctionSell &);
    SwgCuiAuctionSell &operator=(const SwgCuiAuctionSell &);

    SwgCuiInventoryContainer *m_containerInventory;     // +0x88
    SwgCuiInventoryContainer *m_containerDatapad;       // +0x8c
    SwgCuiInventoryInfo *m_info;                        // +0x90
    UIText *m_textDesc;                                 // +0x94
    UICheckbox *m_checkInstantSale;                     // +0x98
    UICheckbox *m_checkAuction;                         // +0x9c
    UITextbox *m_textboxInstantSale;                    // +0xa0
    UITextbox *m_textboxMinBid;                         // +0xa4
    UITextbox *m_textboxDays;                           // +0xa8
    UITextbox *m_textboxHours;                          // +0xac
    UITextbox *m_textboxMins;                           // +0xb0
    UITextbox *m_textboxVendorPrice;                    // +0xb4
    UIButton *m_buttonOk;                               // +0xb8
    UIButton *m_buttonCancel;                           // +0xbc
    UIPage *m_pageRight;                                // +0xc0
    UIText *m_textDescStock;                            // +0xc4
    UIText *m_textObjectNameStock;                      // +0xc8
    CuiWidget3dObjectListViewer *m_viewerStock;         // +0xcc
    UICheckbox *m_checkPremium;                         // +0xd0
    MessageDispatch::Callback *m_callback;              // +0xd4
    NetworkId m_unusedItemId;                           // 0xd8 (default constructed, never read)
    SwgCuiContainerProviderDefault *m_containerProviderInventory;   // +0xe0
    SwgCuiContainerProviderDefault *m_containerProviderDatapad;     // +0xe4
    ContainerFilter *m_containerFilterInventory;        // +0xe8
    ContainerFilter *m_containerFilterDatapad;          // +0xec
    UITabbedPane *m_tabs;                               // +0xf0
};

#endif
