// SwgCuiAuctionListPane.h -- one tab of the bazaar / vendor window: the table (through SwgCuiAuctionListView), the optional filter panel (SwgCuiAuctionFilter), and the buttons that act on the
// selected rows (bid / buy, withdraw, accept bid, retrieve, sell, sell from stock, offer, change price, reject, show on map, details) plus the paging buttons and the status texts.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLISTPANE_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLISTPANE_H

#include "AuctionManagerClientData.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "SwgCuiAuctionHost.h"
#include "SwgCuiAuctionListView.h"
#include "UIEventCallback.h"

#include <vector>

class SwgCuiAuctionFilter;
class SwgCuiAuctionListBase;
class UIButton;
class UIPopupMenu;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiAuctionListPane : public CuiMediator, public UIEventCallback
{
public:
    typedef SwgCuiAuctionListView View;
    typedef AuctionManagerClientData Data;
    typedef std::vector<NetworkId> NetworkIdVector;

    // the object flags of the flag table
    enum ObjectFlags
    {
        OF_filter = 0x0001,
        OF_bid = 0x0002,
        OF_withdraw = 0x0004,
        OF_accept = 0x0008,
        OF_retrieve = 0x0010,
        OF_sellFromStock = 0x0020,
        OF_sell = 0x0040,
        OF_changePrice = 0x0080,
        OF_reject = 0x0100,
        OF_offer = 0x0200,
        OF_createWaypoint = 0x0400
    };

    static const int c_pageSize = 100;                                  // the paging buttons add +-100

    // the names of the popup menu items (the std::string statics, initialised with the item names)
    struct PopupData
    {
        static const char *const details;          // "details"
        static const char *const buy;              // "buy"
        static const char *const place_bid;        // "place_bid"
        static const char *const sell_new;         // "sell_new"
        static const char *const sell_from_stock;  // "sell_from_stock"
        static const char *const offer;            // "offer"
        static const char *const reject;           // "reject"
        static const char *const withdraw;         // "withdraw"
        static const char *const accept_bid;       // "accept_bid"
        static const char *const retrieve;         // "retrieve"
        static const char *const createWaypoint;   // "createWaypoint"
    };

    SwgCuiAuctionListPane(const char *debugName, UIPage &page, int type, SwgCuiAuctionListBase &listRoot, bool disableBuyInDetails);

    // the object flags of a pane type; 0 outside 0..9
    static int getObjectFlags(int type);

    // what SwgCuiAuctionHost::createListPane returns: the pane behind the SwgCuiAuctionPaneLink interface of the list window (fetch, release, activate, deactivate)
    static SwgCuiAuctionPaneLink *createLink(const char *debugName, UIPage &page, int type, SwgCuiAuctionListBase &listRoot, bool disableBuyInDetails);
    // the pane behind the link the list window holds (the link adapter is private to the translation unit); null for any other link.  For tests and the host.
    static SwgCuiAuctionListPane *getPaneOfLink(SwgCuiAuctionPaneLink *link);

    virtual void OnButtonPressed(UIWidget *context);                    // UIEventCallback
    virtual void OnPopupMenuSelection(UIWidget *context);               // UIEventCallback
    virtual void update(float deltaTimeSecs);
    virtual void saveSettings() const;
    virtual void loadSettings();

    void onTraverseAuctionToView(const bool &forward);
    void onViewDoubleClick(const View &view);
    void onViewSelectionChanged(const View &view);
    void onViewContextRequest(const View::Messages::ContextRequest::Payload &payload);

    void requestUpdate(bool optional, int incrementIndex);

    const NetworkId &findSelectedAuction(bool warn) const;
    const NetworkIdVector &findSelectedAuctions(bool warn) const;

    void showDetails(const NetworkId &id) const;
    void startSale() const;
    void retrieve(const NetworkId &id) const;
    void retrieve(const NetworkIdVector &ids) const;
    void withdraw(const NetworkId &id) const;
    void withdraw(const NetworkIdVector &ids) const;
    void acceptBid(const NetworkId &id);
    void enterBid() const;
    void enterBid(const NetworkId &auctionId) const;
    void setPrice(const NetworkId &id) const;
    void reject(const NetworkId &id) const;
    void createWaypoint(const NetworkId &id) const;
    void sellFromStock(const NetworkId &id) const;

    void updateButtonStates();
    void updateTextListStatus();

    bool isSelectionWithdrawable() const;
    bool isSelectionAcceptable() const;
    bool isSelectionRetrievable() const;

    // the popup menu helpers of the original TU: the ids of the selected rows travel in the "AuctionId" property of the popup menu
    static NetworkIdVector getIdsFromPopup(UIBaseObject &popup);
    static void setIdsForPopup(UIBaseObject &popup, const NetworkIdVector &ids);

    // test / host access
    int getType() const { return m_type; }
    int getAuctionListType() const { return m_auctionListType; }
    View *getView() const { return m_view; }
    SwgCuiAuctionFilter *getFilter() const { return m_filter; }
    UIButton *getButtonBid() const { return m_buttonBid; }
    UIButton *getButtonWithdraw() const { return m_buttonWithdraw; }
    UIButton *getButtonAccept() const { return m_buttonAccept; }
    UIButton *getButtonRetrieve() const { return m_buttonRetrieve; }
    UIButton *getButtonSell() const { return m_buttonSell; }
    UIButton *getButtonSellFromStock() const { return m_buttonSellFromStock; }
    UIButton *getButtonOffer() const { return m_buttonOffer; }
    UIButton *getButtonChangePrice() const { return m_buttonChangePrice; }
    UIButton *getButtonReject() const { return m_buttonReject; }
    UIButton *getButtonCreateWaypoint() const { return m_buttonCreateWaypoint; }
    UIText *getTextListStatus() const { return m_textListStatus; }
    UIText *getTextPaging() const { return m_textPaging; }
    UIButton *getButtonPagePrev() const { return m_buttonPagePrev; }
    UIButton *getButtonPageNext() const { return m_buttonPageNext; }
    bool getDisableBuyInDetails() const { return m_disableBuyInDetails; }

protected:
    virtual ~SwgCuiAuctionListPane();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAuctionListPane(const SwgCuiAuctionListPane &);
    SwgCuiAuctionListPane &operator=(const SwgCuiAuctionListPane &);

    // asserts the member offsets of the 32 bit original (never called)
    static void checkLayout();

    SwgCuiAuctionListBase *m_listRoot;                                  // +0x88
    MessageDispatch::Callback *m_callback;                              // +0x8c
    SwgCuiAuctionFilter *m_filter;                                      // +0x90
    int m_type;                                                         // +0x94
    int m_auctionListType;                                              // +0x98
    View *m_view;                                                       // +0x9c
    UIButton *m_buttonBid;                                              // +0xa0
    UIButton *m_buttonDetails;                                          // +0xa4 (never looked up)
    UIButton *m_buttonWithdraw;                                         // +0xa8
    UIButton *m_buttonAccept;                                           // +0xac
    void *m_unusedB0;                                                   // +0xb0 (not touched by any function)
    void *m_unusedB4;                                                   // +0xb4 (not touched by any function)
    UIButton *m_buttonRetrieve;                                         // +0xb8
    UIButton *m_buttonSell;                                             // +0xbc
    UIButton *m_buttonSellFromStock;                                    // +0xc0
    UIButton *m_buttonOffer;                                            // +0xc4
    UIButton *m_buttonChangePrice;                                      // +0xc8
    UIButton *m_buttonReject;                                           // +0xcc
    UIButton *m_buttonCreateWaypoint;                                   // +0xd0
    UIText *m_textListStatus;                                           // +0xd4
    UIText *m_textPaging;                                               // +0xd8
    UIButton *m_buttonPagePrev;                                         // +0xdc
    UIButton *m_buttonPageNext;                                         // +0xe0
    bool m_disableBuyInDetails;                                         // +0xe4
};

#endif
