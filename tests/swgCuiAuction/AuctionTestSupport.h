// AuctionTestSupport.h -- TEST-ONLY helpers of the bazaar tests: a page loader with the widgets the bazaar pages use, the recording SwgCuiAuctionHost (pane links, type tree,
// player, clock, scene) and the /MsgBox page the message boxes of CuiAuctionManager are built from.
#ifndef SWG_TESTS_SWGCUIAUCTION_SUPPORT_H
#define SWG_TESTS_SWGCUIAUCTION_SUPPORT_H

#include "AbstractFile.h"
#include "AuctionManagerClient.h"
#include "LocalizationManager.h"
#include "SwgCuiAuctionHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIFontCharacter.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIScrollbar.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace AuctionTest
{
    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

    // the localization manager every test installs: every table is missing, so StringId::localize gives "[table]:text"
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
    inline void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }

    inline UITextboxStyle *sharedTextboxStyle()
    {
        static UITextboxStyle *style = nullptr;
        if (!style)
        {
            UITextStyle *font = new UITextStyle;
            font->SetName("fnt");
            font->SetProperty(UILowerString("Leading"), W("12"));
            for (int c = 32; c < 127; ++c)
            {
                UIFontCharacter *g = new UIFontCharacter;
                g->SetName("g" + std::to_string(c));
                g->SetProperty(UILowerString("Code"), W(std::to_string(c).c_str()));
                g->SetProperty(UILowerString("Advance"), W(std::to_string(5 + (c * 7) % 6).c_str()));
                g->SetProperty(UILowerString("SourceRect"), W("0,0,5,12"));
                g->Attach(nullptr);
                font->AddChild(g);
            }
            font->Attach(nullptr);
            style = new UITextboxStyle;
            style->SetName("tbs");
            style->SetTextStyle(0, font);
        }
        return style;
    }

    class StyledTextbox : public UITextbox
    {
    public:
        StyledTextbox() { SetStyle(sharedTextboxStyle()); SetSize(UISize(200, 20)); }
        virtual UIBaseObject *Clone() const { return new StyledTextbox; }
        virtual ~StyledTextbox() {}
    };

    class TestLoader : public UILoader
    {
    public:
        TestLoader()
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
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIScrollbar> m_scrollbar;
        UIStandardLoader<UIDataSource> m_dataSource;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        TestLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // the page tree of the bazaar list window ("/Auction.AuctionList")
    inline const char *listPageXml()
    {
        return "<Page Name='top' Size='600,400'><Page Name='list' Size='600,400'>"
               "<Data Name='CodeData' tabs='tabs' buttonExit='buttonExit' buttonDetails='buttonDetails' buttonRefresh='buttonRefresh' caption='caption' textStatus0='textStatus0' "
               "textStatus1='textStatus1' money='money' pageAll='pageAll' pageMyBids='pageMyBids' pageMySales='pageMySales' pageAvailable='pageAvailable' pageVendorSLocation='pageVendorSLocation'/>"
               "<DataSource Name='tabsData'/><TabbedPane Name='tabs' Size='500,30' DataSource='tabsData'/><Button Name='buttonExit'/><Button Name='buttonDetails'/><Button Name='buttonRefresh'/>"
               "<Text Name='caption' Size='200,20'/><Text Name='textStatus0' Size='200,20'/><Text Name='textStatus1' Size='200,20'/>"
               "<Page Name='money' Size='100,20'><Data Name='CodeData' textCash='textCash' textBank='textBank'/><Text Name='textCash'/><Text Name='textBank'/></Page>"
               "<Page Name='pageAll'/><Page Name='pageMyBids'/><Page Name='pageMySales'/><Page Name='pageAvailable'/><Page Name='pageVendorSLocation'/>"
               "</Page></Page>";
    }

    // the filter page: every widget optional
    inline const char *filterPageXml()
    {
        return "<Page Name='top' Size='400,300'><Page Name='filter' Size='400,300'>"
               "<Data Name='CodeData' radioGalaxy='radioGalaxy' radioPlanet='radioPlanet' radioCity='radioCity' radioMarket='radioMarket' textboxTextFilter='textboxTextFilter' "
               "textboxMinPriceFilter='textboxMinPriceFilter' textboxMaxPriceFilter='textboxMaxPriceFilter' includeEntranceFee='includeEntranceFee'/>"
               "<Checkbox Name='radioGalaxy'/><Checkbox Name='radioPlanet'/><Checkbox Name='radioCity'/><Checkbox Name='radioMarket'/>"
               "<Textbox Name='textboxTextFilter'/><Textbox Name='textboxMinPriceFilter'/><Textbox Name='textboxMaxPriceFilter'/><Checkbox Name='includeEntranceFee'/>"
               "</Page></Page>";
    }

    // the "/MsgBox" template the message boxes are cloned from
    inline void installMsgBoxPage()
    {
        UIPage *const root = loadPage("<Page Name='root' Size='800,600'><Page Name='MsgBox' Size='300,200'><Page Name='InnerPage' Size='300,200'>"
                                      "<Composite Name='comp' Size='280,150'><Composite Name='cButtons' Size='280,30'><Button Name='b'/></Composite>"
                                      "<Page Name='pText' Size='280,100'><Text Name='text' Size='260,100'/><Scrollbar Name='scroll'/></Page></Composite>"
                                      "<Page Name='bg' Size='300,20'><Page Name='mmc' Size='300,20'><Button Name='close'/></Page></Page>"
                                      "</Page></Page></Page>", nullptr);
        UIManager::gUIManager().SetRootPage(root);
    }

    // ---- the recording hosts ------------------------------------------------------------------------------------------------------------------------
    struct FakePane : public SwgCuiAuctionPaneLink
    {
        FakePane(const char *n, int t, bool d, std::vector<std::string> &l) : name(n), type(t), disableBuy(d), refs(0), active(false), log(l) {}
        virtual void fetch() { ++refs; }
        virtual void release() { if (--refs <= 0) log.push_back("delete:" + name); }
        virtual void activate() { active = true; log.push_back("activate:" + name); }
        virtual void deactivate() { active = false; log.push_back("deactivate:" + name); }
        virtual void requestUpdate(bool optional, int start) { log.push_back(std::string("requestUpdate:") + name + ":" + (optional ? "1" : "0") + ":" + std::to_string(start)); }
        virtual void showSelectedDetails() { log.push_back("showDetails:" + name); }
        std::string name;
        int type;
        bool disableBuy;
        int refs;
        bool active;
        std::vector<std::string> &log;
    };

    // a type tree over a flat list of (itemGot, templateCrc) nodes
    struct FakeTree : public SwgCuiAuctionTypeTree
    {
        struct Node { int got; int crc; };
        FakeTree() : selected(0), rebuilds(0), lastIncludeAll(false) {}
        virtual UIBaseObject *getWidgetObject() { return nullptr; }
        virtual int getSelectedRow() { return selected; }
        virtual const void *getRowToken(int row) { return row >= 0 && row < static_cast<int>(nodes.size()) ? &nodes[static_cast<size_t>(row)] : nullptr; }
        virtual bool getRowProperty(int row, bool templateCrc, int &value)
        {
            if (row < 0 || row >= static_cast<int>(nodes.size()))
                return false;
            value = templateCrc ? nodes[static_cast<size_t>(row)].crc : nodes[static_cast<size_t>(row)].got;
            return nodes[static_cast<size_t>(row)].got != -1;
        }
        virtual void rebuild(bool includeAll) { ++rebuilds; lastIncludeAll = includeAll; }
        virtual bool selectNodeByType(int got)
        {
            for (size_t i = 0; i < nodes.size(); ++i)
                if (nodes[i].got == got) { selected = static_cast<int>(i); return true; }
            return false;
        }
        virtual void selectRow(int row) { selected = row; }
        std::vector<Node> nodes;
        int selected;
        int rebuilds;
        bool lastIncludeAll;
    };

    struct FakeAuctionHost : public SwgCuiAuctionHost
    {
        FakeAuctionHost() : rangeOk(true), range(32.0f), playerOk(true), playerId(900), px(0), py(0), pz(0), scene("tatooine"), elapsed(0), tree(nullptr) {}
        virtual bool getRangeForMenuType(int type, float &r) { log.push_back("range:" + std::to_string(type)); r = range; return rangeOk; }
        virtual bool getPlayerNetworkId(NetworkId &id) { if (!playerOk) return false; id = NetworkId(playerId); return true; }
        virtual bool getPlayerPosition(float &x, float &y, float &z) { if (!playerOk) return false; x = px; y = py; z = pz; return true; }
        virtual std::string getNonInstanceSceneId() { return scene; }
        virtual Unicode::String getGameObjectTypeLocalizedName(int t) { return Unicode::narrowToWide("T" + std::to_string(t)); }
        virtual int getElapsedSeconds() { return elapsed; }
        virtual SwgCuiAuctionPaneLink *createListPane(const char *name, UIPage &, int type, SwgCuiAuctionListBase &, bool disableBuy)
        {
            FakePane *const p = new FakePane(name, type, disableBuy, log);
            panes.push_back(p);
            log.push_back("createPane:" + std::string(name) + ":" + std::to_string(type) + ":" + (disableBuy ? "1" : "0"));
            return p;
        }
        virtual SwgCuiAuctionTypeTree *createTypeTree(UIPage &)
        {
            if (!tree)
                return nullptr;
            SwgCuiAuctionTypeTree *const t = tree;
            tree = nullptr;
            return t;
        }
        bool rangeOk;
        float range;
        bool playerOk;
        int64_t playerId;
        float px, py, pz;
        std::string scene;
        int elapsed;
        FakeTree *tree;
        std::vector<std::string> log;
        std::vector<FakePane *> panes;
    };
}

#endif
