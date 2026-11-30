// TransactionsTestSupport.h -- TEST-ONLY helpers of the bazaar window tests: synthetic pages with the widgets the bid / buy / details / set price windows ask for (the widget
// names are the CodeData names of the constructors), the recording SwgCuiAuctionHost with the player's money, and a fixture
// that installs the real AuctionManagerClient, CuiMediatorFactory and CuiMessageBox.
#ifndef SWG_TESTS_SWGCUIAUCTIONTRANSACTIONS_SUPPORT_H
#define SWG_TESTS_SWGCUIAUCTIONTRANSACTIONS_SUPPORT_H

#include "AuctionTestSupport.h"
#include "CuiAuctionManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsAuction.h"
#include "DataTableManager.h"
#include "TestHost.h"

namespace TxTest
{
    using namespace AuctionTest;


    // The tab control of the vendor page: the real UITabbedPane selects its first tab when the buttons are rebuilt (UITabbedPane::RecreateButtons, the tail that
    // calls SetActiveTab(0)); the synthetic page has no tab style, so the buttons are never built.  Link (called by SwgCuiAuctionListBase::setupTabs after the tabs
    // were appended) selects the first tab instead, which is what the client does.
    class SelectingTabbedPane : public UITabbedPane
    {
    public:
        SelectingTabbedPane() {}
        virtual UIBaseObject *Clone() const { return new SelectingTabbedPane; }
        virtual void Link()
        {
            UITabbedPane::Link();
            if (GetTabCount() > 0 && GetActiveTab() < 0)
                SetActiveTab(0);
        }
        virtual ~SelectingTabbedPane() {}
    };

    class SelectingLoader : public UILoader
    {
    public:
        SelectingLoader()
        {
            AddToken("Textbox", &m_textbox);
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("Composite", &m_composite);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Scrollbar", &m_scrollbar);
            AddToken("DataSource", &m_dataSource);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<StyledTextbox> m_textbox;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<SelectingTabbedPane> m_tabs;
        UIStandardLoader<UIScrollbar> m_scrollbar;
        UIStandardLoader<UIDataSource> m_dataSource;
    };

    inline UIPage *loadSelectingPage(const std::string &doc, const char *pageName)
    {
        SelectingLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    inline std::string loc(const std::string &s) { return "[ui_auc]:" + s; }

    // the host of the windows: the recording FakeAuctionHost of AuctionTestSupport.h plus the money / command seams
    struct TxHost : public FakeAuctionHost
    {
        TxHost() : cash(0), bank(0), hasCreature(true), debugCalls(0), inventory(nullptr), datapad(nullptr) {}
        virtual bool getPlayerMoney(int &c, int &b) { c = cash; b = bank; return true; }
        virtual void populateMergedAttributes(ClientObject *, const ObjectAttributeManager::AttributeVector &serverList, ObjectAttributeManager::AttributeVector &merged)
        {
            ++debugCalls;
            merged = serverList;
        }
        virtual ClientObject *getPlayerInventory() { return inventory; }
        virtual ClientObject *getPlayerDatapad() { return datapad; }
        virtual bool hasPlayerCreature() { return hasCreature; }
        virtual bool playerHasCommand(const std::string &name) { commandsAsked.push_back(name); return commands.count(name) != 0; }

        int cash, bank;
        bool hasCreature;
        int debugCalls;
        ClientObject *inventory;
        ClientObject *datapad;
        std::set<std::string> commands;
        std::vector<std::string> commandsAsked;
    };

    inline AuctionManagerClient::AuctionHeaderVector &auctions();

    struct TxFixture
    {
        CommerceTest::TestHost amcHost;
        TxHost host;
        TxFixture()
        {
            installLocalization();
            if (!DataTableManager::isInstalled())
                DataTableManager::install(false);
            CuiMediatorFactory::install();
            CuiMessageBox::install();
            installMsgBoxPage();
            AuctionManagerClient::resetAllForTests();
            AuctionManagerClient::setHost(&amcHost);
            amcHost.sceneId = "tatooine";
            amcHost.playerPresent = true;
            amcHost.playerId = 900;
            CuiAuctionManager::TestAccess::resetForTests();
            CuiAuctionManager::setLastContainerItemId(NetworkId::cms_invalid);
            auctions().clear();
            SwgCuiAuctionHost::setHost(&host);
        }
        ~TxFixture()
        {
            SwgCuiAuctionHost::setHost(nullptr);
            CuiAuctionManager::setLastContainerItemId(NetworkId::cms_invalid);
            CuiAuctionManager::TestAccess::resetForTests();
            AuctionManagerClient::resetAllForTests();
            AuctionManagerClient::setHost(nullptr);
            CuiMessageBox::remove();
            CuiMediatorFactory::remove();
        }
    };

    inline NetAuctionItemDataHeader header(int64_t id, int highBid, bool buyNow, int itemType = 0, int timer = 3700, int64_t owner = 77, int32_t flags = 0)
    {
        NetAuctionItemDataHeader h;
        h.itemId = id;
        h.itemName = u"widget";
        h.highBid = highBid;
        h.byte20 = buyNow ? 1 : 0;
        h.timer = timer;
        h.location = "tatooine.mos_eisley.Bazaar.5000#100,200";
        h.ownerId = owner;
        h.ownerName = "seller";
        h.highBidderName = "bidder";
        h.itemType = itemType;
        h.resourceContainerClassCrc = flags;
        return h;
    }

    // receiveHeaders replaces a whole list: the helper keeps the headers of the test and sends them all every time
    inline AuctionManagerClient::AuctionHeaderVector &auctions()
    {
        static AuctionManagerClient::AuctionHeaderVector v;
        return v;
    }
    inline void addAuction(const NetAuctionItemDataHeader &h)
    {
        AuctionManagerClient::AuctionHeaderVector &v = auctions();
        v.push_back(h);
        AuctionManagerClient::receiveHeaders(v, 0, false);
    }
    inline void dropAuction(int64_t id)
    {
        AuctionManagerClient::AuctionHeaderVector &v = auctions();
        for (size_t i = 0; i < v.size(); ++i)
            if (v[i].itemId == id)
            {
                v.erase(v.begin() + static_cast<long>(i));
                break;
            }
        AuctionManagerClient::receiveHeaders(v, 0, false);
    }

    // ---- synthetic pages (page names are the CodeData targets) -----------------------------------------------------------------------------------------------
    inline const char *bidPageXml()
    {
        return "<Page Name='top' Size='600,400'><Page Name='bid' Size='300,200'>"
               "<Data Name='CodeData' textItemName='textItemName' textHighBid='textHighBid' textboxBid='textboxBid' textboxProxyBid='textboxProxyBid' buttonCancel='buttonCancel' buttonOk='buttonOk'/>"
               "<Text Name='textItemName' Size='200,20'/><Text Name='textHighBid' Size='100,20'/><Textbox Name='textboxBid'/><Textbox Name='textboxProxyBid'/>"
               "<Button Name='buttonCancel'/><Button Name='buttonOk'/></Page></Page>";
    }

    inline const char *buyPageXml()
    {
        return "<Page Name='top' Size='600,400'><Page Name='buy' Size='300,200'>"
               "<Data Name='CodeData' textItemName='textItemName' textInstant='textInstant' buttonCancel='buttonCancel' buttonOk='buttonOk'/>"
               "<Text Name='textItemName' Size='200,20'/><Text Name='textInstant' Size='100,20'/><Button Name='buttonCancel'/><Button Name='buttonOk'/></Page></Page>";
    }

    inline const char *setPricePageXml()
    {
        return "<Page Name='top' Size='600,400'><Page Name='price' Size='300,200'>"
               "<Data Name='CodeData' textItemName='textItemName' textboxPrice='textboxPrice' buttonCancel='buttonCancel' buttonOk='buttonOk'/>"
               "<Text Name='textItemName' Size='200,20'/><Textbox Name='textboxPrice'/><Button Name='buttonCancel'/><Button Name='buttonOk'/></Page></Page>";
    }

    inline const char *detailsPageXml()
    {
        return "<Page Name='top' Size='800,600'><Page Name='details' Size='500,400'>"
               "<Data Name='CodeData' buttonExit='buttonExit' buttonBid='buttonBid' buttonRetrieve='buttonRetrieve' buttonSell='buttonSell' buttonWithdraw='buttonWithdraw' "
               "buttonAccept='buttonAccept' buttonNext='buttonNext' buttonPrev='buttonPrev' compositeText='compositeText' compositeDesc='compositeDesc' textPrice='textPrice' "
               "labelPrice='labelPrice' textItemName='textItemName' textLocation='textLocation' textSeller='textSeller' textTime='textTime' textType='textType' textDesc='textDesc' "
               "textAttribs='textAttribs'/>"
               "<Button Name='buttonExit'/><Button Name='buttonBid'/><Button Name='buttonRetrieve'/><Button Name='buttonSell'/><Button Name='buttonWithdraw'/><Button Name='buttonAccept'/>"
               "<Button Name='buttonNext'/><Button Name='buttonPrev'/><Composite Name='compositeText' Size='200,100'/><Composite Name='compositeDesc' Size='200,100'/>"
               "<Text Name='textPrice'/><Text Name='labelPrice'/><Text Name='textItemName'/><Text Name='textLocation'/><Text Name='textSeller'/><Text Name='textTime'/>"
               "<Text Name='textType'/><Text Name='textDesc'/><Text Name='textAttribs'/></Page></Page>";
    }

    // the vendor window: the list page of the bazaar plus the six tab pages of the vendor tab tables
    inline const char *vendorPageXml()
    {
        return "<Page Name='top' Size='600,400'><Page Name='list' Size='600,400'>"
               "<Data Name='CodeData' tabs='tabs' buttonExit='buttonExit' buttonDetails='buttonDetails' buttonRefresh='buttonRefresh' caption='caption' textStatus0='textStatus0' "
               "textStatus1='textStatus1' money='money' pageVendorSSelling='pageVendorSSelling' pageVendorSOffers='pageVendorSOffers' pageVendorSStock='pageVendorSStock' "
               "pageVendorBSelling='pageVendorBSelling' pageVendorBOffers='pageVendorBOffers' pageAvailable='pageAvailable'/>"
               "<DataSource Name='tabsData'/><TabbedPane Name='tabs' Size='500,30' DataSource='tabsData'/><Button Name='buttonExit'/><Button Name='buttonDetails'/><Button Name='buttonRefresh'/>"
               "<Text Name='caption' Size='200,20'/><Text Name='textStatus0' Size='200,20'/><Text Name='textStatus1' Size='200,20'/>"
               "<Page Name='money' Size='100,20'><Data Name='CodeData' textCash='textCash' textBank='textBank'/><Text Name='textCash'/><Text Name='textBank'/></Page>"
               "<Page Name='pageVendorSSelling'/><Page Name='pageVendorSOffers'/><Page Name='pageVendorSStock'/><Page Name='pageVendorBSelling'/><Page Name='pageVendorBOffers'/>"
               "<Page Name='pageAvailable'/></Page></Page>";
    }
}

#endif
