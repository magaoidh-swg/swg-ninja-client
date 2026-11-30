// SwgCuiAuctionListBase.h -- the shared window of the bazaar and the vendors: a tabbed pane with one list pane per tab, the caption, the exit / details / refresh buttons, the
// cash read-out and the "Retrieving n items." / "Withdrawing n items." status lines.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLISTBASE_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLISTBASE_H

#include "CuiAuctionManager.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "StringId.h"
#include "UIEventCallback.h"

#include <map>
#include <vector>

class CuiMoney;
class SwgCuiAuctionPaneLink;
class UIButton;
class UITabbedPane;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiAuctionListBase : public CuiMediator, public UIEventCallback
{
public:
    struct TabInfo
    {
        const char *name;
        int type;
        const char *page;
        const StringId *label;
        bool disableBuyInDetails;

        TabInfo() : name(nullptr), type(0), page(nullptr), label(nullptr), disableBuyInDetails(false) {}
        TabInfo(const char *_name, int _type, const char *_page, const StringId &_label, bool _disableBuyInDetails = false)
        : name(_name), type(_type), page(_page), label(&_label), disableBuyInDetails(_disableBuyInDetails) {}
    };

    typedef std::pair<int, Unicode::String> ResultInfo;
    typedef std::map<int, SwgCuiAuctionPaneLink *> PaneMap;

    static const int c_menuTypeTerminalAuctionUse = 0x2d;      // Cui::MenuInfoTypes::TERMINAL_AUCTION_USE (the argument)

    SwgCuiAuctionListBase(const char *name, UIPage &page);

    virtual void OnTabbedPaneChanged(UIWidget *context);       // UIEventCallback slot 22
    virtual void OnButtonPressed(UIWidget *context);           // UIEventCallback slot 11
    virtual void update(float deltaTimeSecs);
    virtual bool close();

    void onRetrieveRequested(const NetworkId &id);                                              // updateStatusText
    void onItemRetrieved(const CuiAuctionManager::Messages::Retrieved::Payload &payload);
    void onWithdrawRequested(const NetworkId &id);
    void onWithdrawn(const CuiAuctionManager::Messages::Withdrawn::Payload &payload);

    // test / host access
    UITabbedPane *getTabs() const { return m_tabs; }
    UIButton *getButtonRefresh() const { return m_buttonRefresh; }
    UIText *getCaption() const { return m_caption; }
    UIText *getTextStatus(int i) const { return m_textStatus[i]; }
    int getType() const { return m_type; }
    const std::vector<int> &getTabTypes() const { return *m_tabTypes; }
    const PaneMap &getPaneMap() const { return *m_paneMap; }
    CuiMoney *getMoney() const { return m_money; }

protected:
    virtual ~SwgCuiAuctionListBase();

    virtual void performActivate();
    virtual void performDeactivate();

    void setTabs(const TabInfo *tabInfos, int numTabs);

private:
    SwgCuiAuctionListBase(const SwgCuiAuctionListBase &);
    SwgCuiAuctionListBase &operator=(const SwgCuiAuctionListBase &);

    void setupCurrentTab();
    void requestUpdate(bool optional);
    void showDetails() const;
    void setActiveView(int type, bool forceDeactivate = false);
    void updateStatusText();
    void setupTabs();
    void clearPanes();

    MessageDispatch::Callback *m_callback;                     // +0x88
    UITabbedPane *m_tabs;                                      // +0x8c
    UIButton *m_buttonExit;                                    // +0x90
    UIButton *m_buttonDetails;                                 // +0x94
    UIButton *m_buttonRefresh;                                 // +0x98
    UIText *m_caption;                                         // +0x9c
    PaneMap *m_paneMap;                                        // +0xa0
    int m_type;                                                // +0xa4
    std::vector<int> *m_tabTypes;                              // +0xa8
    NetworkId m_confirmingWithdraw;                            // +0xb0
    NetworkId m_confirmingAccept;                              // +0xb8
    std::vector<TabInfo> *m_tabInfoVector;                     // +0xc0
    CuiMoney *m_money;                                         // +0xc4
    float m_elapsedTime;                                       // +0xc8
    UIText *m_textStatus[2];                                   // +0xcc, +0xd0
};

#endif
