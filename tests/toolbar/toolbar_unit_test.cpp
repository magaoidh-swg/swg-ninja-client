// toolbar_unit_test.cpp -- unit tests of the HUD toolbar package with hand-derived expectations: CuiModifierManager (table load, dotted-name tree, durations,
// messages), the duration text, UIVolumePage packing, SwgCuiButtonBar and SwgCuiAttributeModifiers on pages built from text documents.
#include "CuiCoreTestSupport.h"

#include "AbstractFile.h"
#include "Callback.h"
#include "LocalizationManager.h"
#include "UnicodeUtils.h"
#include "Crc.h"
#include "Fatal.h"
#include "PerThreadData.h"
#include "CuiMediatorHost.h"
#include "CuiModifierManager.h"
#include "DataTableManager.h"
#include "IffSource.h"
#include "StringId.h"
#include "SwgCuiAttributeModifiers.h"
#include "SwgCuiButtonBar.h"
#include "SwgCuiToolbarHost.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UILoaderSetup.h"
#include "UIMessage.h"
#include "UIVolumePage.h"
#include "UITabbedPane.h"
#include "UIDataSource.h"
#include "UIText.h"
#include "CuiWorkspace.h"
#include "CuiDragInfo.h"
#include "SwgCuiToolbar.h"
#include "SwgCuiHudActionGround.h"
#include "SwgCuiHudWindowManager.h"
#include "SwgCuiHudWindowManagerGround.h"
#include "Object.h"
#include "NetworkId.h"
#include "Command.h"
#include "CommandTable.h"
#include "CrcString.h"

#include <cstdio>
#include <map>
#include <set>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
#define CHECK(c) do { if (!(c)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_EQ(a, b) do { const long long va_ = static_cast<long long>(a), vb_ = static_cast<long long>(b); if (va_ != vb_) { ++g_failures; std::printf("FAIL %s:%d  %s == %s  (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); } } while (0)

    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }

    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Image", &m_image);
            AddToken("VolumePage", &m_volume);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Text", &m_text);
        }
    private:
        UIStandardLoader<CuiTest::TestData> m_data;
        UIStandardLoader<CuiTest::TestButton> m_button;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIVolumePage> m_volume;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIText> m_text;
    };

    UIPage *load(const std::string &doc, const char *name)
    {
        static std::vector<UIBaseObject *> keepAlive;
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        keepAlive.push_back(tops.front());
        return dynamic_cast<UIPage *>(tops.front()->GetObjectFromPath(name));
    }

    // the modifiers table: name, name id, description id, icon style
    LayeredProvider g_provider;

    void installModifierTable(const std::vector<std::string> &names)
    {
        std::string rows;
        for (size_t i = 0; i < names.size(); ++i)
        {
            iffw::cstr(rows, names[i]);
            iffw::cstr(rows, "@ui_attrib_mod:n_" + std::to_string(i));
            iffw::cstr(rows, "@ui_attrib_mod:d_" + std::to_string(i));
            iffw::cstr(rows, "style_" + std::to_string(i));
        }
        std::string cols, types, rowsChunk;
        iffw::le32(cols, 4);
        iffw::cstr(cols, "name"); iffw::cstr(cols, "nameId"); iffw::cstr(cols, "descId"); iffw::cstr(cols, "iconStyle");
        for (int i = 0; i < 4; ++i)
            iffw::cstr(types, "s");
        iffw::le32(rowsChunk, static_cast<uint32_t>(names.size()));
        rowsChunk += rows;
        g_provider.files["datatables/modifiers/modifiers.iff"] =
            iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", rowsChunk)));
        IffSource::setProvider(&g_provider);
        if (DataTableManager::isInstalled())
            DataTableManager::remove();
        DataTableManager::install(false);
    }

    int g_added, g_removed, g_allRemoved;
    uint32_t g_lastAdded, g_lastRemoved;
    struct Listener
    {
        void onAdded(const uint32_t &id) { ++g_added; g_lastAdded = id; }
        void onRemoved(const uint32_t &id) { ++g_removed; g_lastRemoved = id; }
        void onAll(bool) { ++g_allRemoved; }
    };

    uint32_t crc(const char *s) { return Crc::calculate(s); }

    void testModifierManager()
    {
        std::printf("-- CuiModifierManager\n");
        MessageDispatch::Callback callback;
        Listener listener;
        callback.connect(listener, &Listener::onAdded, static_cast<CuiModifierManager::Messages::ModifierAdded *>(nullptr));
        callback.connect(listener, &Listener::onRemoved, static_cast<CuiModifierManager::Messages::ModifierRemoved *>(nullptr));
        callback.connect(listener, &Listener::onAll, static_cast<CuiModifierManager::Messages::AllModifiersRemoved *>(nullptr));

        CuiModifierManager::remove();
        CHECK(!CuiModifierManager::isInstalled());
        CuiModifierManager::addModifier(1, 5.0f);                            // not installed: nothing happens
        CHECK_EQ(g_added, 0);

        std::vector<std::string> names;
        names.push_back("buff.a.b");
        names.push_back("buff.a.c");
        names.push_back("buff.d");
        names.push_back("solo");
        installModifierTable(names);
        CuiModifierManager::install();
        CuiModifierManager::install();                                       // a second install is ignored
        CHECK(CuiModifierManager::isInstalled());
        CHECK_EQ(CuiModifierManager::getInfoCountForTest(), 4);
        CHECK_EQ(CuiModifierManager::getTreeNodeCountForTest(), 6);          // buff, buff.a and the four leaves

        const CuiModifierManager::ModifierInfo *const info = CuiModifierManager::getModifierInfo(crc("buff.a.c"));
        CHECK(info != nullptr);
        if (info)
        {
            CHECK(info->m_internalName == "buff.a.c");
            CHECK(info->m_iconStyle == "style_1");
            CHECK(info->m_name.getTable() == "ui_attrib_mod" && info->m_name.getText() == "n_1");
            CHECK(info->m_description.getText() == "d_1");
            CHECK_EQ(info->m_modId, crc("buff.a.c"));
        }
        CHECK(CuiModifierManager::getModifierInfo(crc("nothing")) == nullptr);

        CuiModifierManager::ModIdList list;
        CHECK(CuiModifierManager::getModifierList(crc("buff.a"), list));
        CHECK_EQ(list.size(), 2);
        CHECK(list.size() == 2 && ((list[0] == crc("buff.a.b") && list[1] == crc("buff.a.c")) || (list[0] == crc("buff.a.c") && list[1] == crc("buff.a.b"))));
        CHECK(CuiModifierManager::getModifierList(crc("buff"), list));
        CHECK_EQ(list.size(), 3);
        CHECK(CuiModifierManager::getModifierList(crc("solo"), list) && list.size() == 1 && list[0] == crc("solo"));
        CHECK(CuiModifierManager::getModifierList(crc("buff.d"), list) && list.size() == 1);
        CHECK(!CuiModifierManager::getModifierList(crc("missing"), list) && list.empty());

        CuiModifierManager::addModifier(crc("solo"), 10.0f);
        CHECK_EQ(g_added, 1);
        CHECK_EQ(g_lastAdded, crc("solo"));
        CHECK(CuiModifierManager::isActive(crc("solo")));
        CHECK(CuiModifierManager::getRemainingDuration(crc("solo")) == 10.0f);
        CHECK(CuiModifierManager::getRemainingDuration(crc("buff.d")) == 0.0f);
        CuiModifierManager::update(4.0f);
        CHECK(CuiModifierManager::getRemainingDuration(crc("solo")) == 6.0f);
        CuiModifierManager::update(10.0f);                                   // -4.0: overdue but within 5 seconds: kept
        CHECK(CuiModifierManager::isActive(crc("solo")));
        CHECK(CuiModifierManager::getRemainingDuration(crc("solo")) == -4.0f);
        CHECK_EQ(g_removed, 0);
        CuiModifierManager::update(1.0f);                                    // -5.0: removed (fcomp -5.0; test ah, 0x41; jp: below or equal expires)
        CHECK(!CuiModifierManager::isActive(crc("solo")));
        CHECK_EQ(g_removed, 1);
        CHECK_EQ(g_lastRemoved, crc("solo"));

        CuiModifierManager::addModifier(crc("buff.d"), -1.0f);               // "-1": the 2005 update counts it down like any other
        CuiModifierManager::update(1.0f);
        CHECK(CuiModifierManager::getRemainingDuration(crc("buff.d")) == -2.0f);
        CuiModifierManager::addModifier(crc("buff.a.b"), 3.0f);
        CuiModifierManager::addModifier(crc("buff.a.b"), 7.0f);              // replaced, announced again
        CHECK_EQ(g_added, 4);
        CHECK(CuiModifierManager::getRemainingDuration(crc("buff.a.b")) == 7.0f);
        CuiModifierManager::CurrentModifierList current;
        CHECK(CuiModifierManager::getCurrentModifiers(current) && current.size() == 2);
        CuiModifierManager::removeAllModifiers();
        CHECK_EQ(g_allRemoved, 1);
        CHECK(!CuiModifierManager::isActive(crc("buff.d")));
        CuiModifierManager::removeModifier(crc("never"));                    // still announces
        CHECK_EQ(g_removed, 2);

        // an unordered compare sets C0 and C3, the parity flag stays set and jp keeps the entry -- a NaN duration never expires
        CuiModifierManager::addModifier(crc("solo"), std::numeric_limits<float>::quiet_NaN());
        CuiModifierManager::update(100.0f);
        CHECK(CuiModifierManager::isActive(crc("solo")));
        CHECK_EQ(g_removed, 2);

        CuiModifierManager::remove();
        CHECK(!CuiModifierManager::isInstalled());
        CHECK(CuiModifierManager::getModifierInfo(crc("solo")) == nullptr);
        CHECK(CuiModifierManager::getRemainingDuration(crc("solo")) == 0.0f);
        CHECK(!CuiModifierManager::getCurrentModifiers(current));
    }

    UIString expectDuration(const std::vector<std::pair<int, const char *> > &parts, const std::vector<bool> &separatorAfter)
    {
        UIString out;
        for (size_t i = 0; i < parts.size(); ++i)
        {
            out += W(std::to_string(parts[i].first).c_str());
            out += static_cast<UIChar>(' ');
            out += StringId("ui", parts[i].second).localize();
            if (separatorAfter[i])
                out += W(", ");
        }
        return out;
    }

    void testFormatDuration()
    {
        std::printf("-- SwgCuiAttributeModifiers::formatDuration\n");
        typedef std::vector<std::pair<int, const char *> > Parts;
        // 1 day 2 hours 3 min 4 sec = 86400 + 7200 + 180 + 4
        {
            UIString got;
            SwgCuiAttributeModifiers::formatDuration(got, 86400 + 7200 + 180 + 4);
            Parts p;
            p.push_back(std::make_pair(1, "token_days"));
            p.push_back(std::make_pair(2, "token_hours"));
            p.push_back(std::make_pair(3, "token_minutes_abbrev"));
            p.push_back(std::make_pair(4, "token_seconds_abbrev"));
            CHECK(got == expectDuration(p, std::vector<bool>{ true, true, true, false }));
        }
        // 2 days and 5 minutes: the hours are zero, so the days are NOT followed by a separator (the original's behaviour)
        {
            UIString got;
            SwgCuiAttributeModifiers::formatDuration(got, 2 * 86400 + 300);
            Parts p;
            p.push_back(std::make_pair(2, "token_days"));
            p.push_back(std::make_pair(5, "token_minutes_abbrev"));
            CHECK(got == expectDuration(p, std::vector<bool>{ false, false }));
        }
        // 2 hours 30 seconds: no minutes, so no separator and the seconds follow directly
        {
            UIString got;
            SwgCuiAttributeModifiers::formatDuration(got, 7200 + 30);
            Parts p;
            p.push_back(std::make_pair(2, "token_hours"));
            p.push_back(std::make_pair(30, "token_seconds_abbrev"));
            CHECK(got == expectDuration(p, std::vector<bool>{ false, false }));
        }
        // 5 minutes: nothing after it
        {
            UIString got;
            SwgCuiAttributeModifiers::formatDuration(got, 300);
            Parts p;
            p.push_back(std::make_pair(5, "token_minutes_abbrev"));
            CHECK(got == expectDuration(p, std::vector<bool>{ false }));
        }
        // 1 minute 1 second: separator between
        {
            UIString got;
            SwgCuiAttributeModifiers::formatDuration(got, 61);
            Parts p;
            p.push_back(std::make_pair(1, "token_minutes_abbrev"));
            p.push_back(std::make_pair(1, "token_seconds_abbrev"));
            CHECK(got == expectDuration(p, std::vector<bool>{ true, false }));
        }
        {
            UIString got;
            SwgCuiAttributeModifiers::formatDuration(got, 0);
            CHECK(got.empty());
        }
    }

    void testVolumePage()
    {
        std::printf("-- UIVolumePage\n");
        UIPage *top = load("<Page Name='top' Size='300,300'><VolumePage Name='vp' Size='100,100' CellSize='20,20' CellPadding='2,2'/></Page>", "vp");
        CHECK(top != nullptr);
        if (!top)
            return;
        UIVolumePage *vp = dynamic_cast<UIVolumePage *>(top);
        CHECK(vp != nullptr);
        if (!vp)
            return;
        CHECK(vp->IsA(TUIVolumePage) && vp->IsA(TUIPage) && std::string(vp->GetTypeName()) == "VolumePage");
        CHECK_EQ(vp->GetCellSize().x, 20);
        CHECK_EQ(vp->GetCellPadding().y, 2);
        UIString prop;
        CHECK(vp->GetProperty(UIVolumePage::PropertyName::CellSize, prop) && prop == W("20,20"));
        CHECK(vp->SetProperty(UIVolumePage::PropertyName::CellAlignmentV, W("Bottom")) && vp->GetCellAlignmentVertical() == UIVolumePage::VA_Bottom);
        CHECK(!vp->SetProperty(UIVolumePage::PropertyName::CellAlignmentV, W("sideways")));
        vp->SetProperty(UIVolumePage::PropertyName::CellAlignmentV, W("top"));

        std::vector<UIPage *> kids;
        for (int i = 0; i < 5; ++i)
        {
            UIPage *p = new UIPage;
            p->SetName("k" + std::to_string(i));
            p->SetSize(UISize(20, 20));
            p->SetVisible(true);
            CHECK(vp->AddChild(p));
            kids.push_back(p);
        }
        vp->Pack();
        CHECK_EQ(vp->GetWidgetCount(), 5);
        // (2,2) (24,2) (46,2) (68,2), then the 112 > 100 test wraps to (2,24)
        const int expectX[5] = { 2, 24, 46, 68, 2 };
        const int expectY[5] = { 2, 2, 2, 2, 24 };
        for (int i = 0; i < 5; ++i)
        {
            CHECK_EQ(kids[i]->GetLocation().x, expectX[i]);
            CHECK_EQ(kids[i]->GetLocation().y, expectY[i]);
        }
        CHECK_EQ(vp->GetCellCount().x, 4);
        CHECK_EQ(vp->GetCellCount().y, 2);
        UISize extent;
        vp->GetScrollExtent(extent);
        CHECK_EQ(extent.x, 100);                                              // the content (92 x 46) is smaller than the page: the extent never shrinks below it
        CHECK_EQ(extent.y, 100);

        kids[1]->SetVisible(false);                                           // hidden children are skipped
        vp->Pack();
        CHECK_EQ(vp->GetWidgetCount(), 4);
        CHECK_EQ(kids[2]->GetLocation().x, 24);
        CHECK_EQ(vp->FindCellIndex(*kids[3]), 3);
        CHECK(vp->FindCell(2) == kids[2]);

        vp->SetSelection(kids[2]);
        CHECK(kids[2]->IsActivated() && vp->GetLastSelectedIndex() == 2);
        vp->SetSelection(kids[3]);
        CHECK(!kids[2]->IsActivated() && kids[3]->IsActivated());
        vp->Clear();
        CHECK_EQ(vp->GetChildCount(), 0);
        vp->Pack();
        CHECK_EQ(vp->GetCellCount().x, 0);

        // every child takes one padded cell whatever its own width, the cell count is maxWidth / padded cell (no padding
        // subtracted) and the scroll extent is the whole grid.  A 110 wide page with 30 wide children: x = 2, 24, 46, 68, then 90 + 22 > 110 wraps; 110 / 22 = 5 cells.
        {
            UIPage *top2 = load("<Page Name='top' Size='300,300'><VolumePage Name='vp' Size='110,20' CellSize='20,20' CellPadding='2,2'/></Page>", "vp");
            UIVolumePage *wide = top2 ? dynamic_cast<UIVolumePage *>(top2) : nullptr;
            CHECK(wide != nullptr);
            if (wide)
            {
                std::vector<UIPage *> cells;
                for (int i = 0; i < 6; ++i)
                {
                    UIPage *p = new UIPage;
                    p->SetName("w" + std::to_string(i));
                    p->SetSize(UISize(30, 20));
                    p->SetVisible(true);
                    CHECK(wide->AddChild(p));
                    cells.push_back(p);
                }
                wide->Pack();
                const int wx[6] = { 2, 24, 46, 68, 2, 24 };
                const int wy[6] = { 2, 2, 2, 2, 24, 24 };
                for (int i = 0; i < 6; ++i)
                {
                    CHECK_EQ(cells[i]->GetLocation().x, wx[i]);
                    CHECK_EQ(cells[i]->GetLocation().y, wy[i]);
                }
                CHECK_EQ(wide->GetCellCount().x, 5);
                CHECK_EQ(wide->GetCellCount().y, 2);
                UISize wideExtent;
                wide->GetScrollExtent(wideExtent);
                CHECK_EQ(wideExtent.x, 5 * 22 + 2);                                   // 112: the grid, wider than the 110 page
                CHECK_EQ(wideExtent.y, 2 * 22 + 2);
            }
        }
    }

    // ---- the pages ---------------------------------------------------------------------------------------------------------------------------------------
    int g_effExec, g_effCancel;
    std::string g_effLast;
    std::vector<std::string> g_messages;
    int g_inventoryCurrent, g_inventoryTotal;
    bool g_haveInventory, g_newMail;
    int g_quests;
    bool g_showPref;
    int g_prefSet;

    void installBarHooks()
    {
        SwgCuiToolbarHost::reset();
        SwgCuiToolbarHost::Services &s = SwgCuiToolbarHost::services();
        s.getInventoryVolume = [](int &c, int &t) { c = g_inventoryCurrent; t = g_inventoryTotal; return g_haveInventory; };
        s.getInventoryOverloadMargin = [] { return 3; };
        s.hasNewMail = [] { return g_newMail; };
        s.getQuestCount = [] { return g_quests; };
        s.isHudSceneTypeSpace = [] { return false; };
        s.showSystemStatusString = [](const Unicode::String &t) { g_messages.push_back(UIUnicode::wideToNarrow(t)); };
        s.executeEffector = [](UIBaseObject &e) { ++g_effExec; g_effLast = "exec:" + e.GetName(); };
        s.cancelEffector = [](UIBaseObject &e) { ++g_effCancel; g_effLast = "cancel:" + e.GetName(); };
        s.getShowModifiersWindow = [] { return g_showPref; };
        s.setShowModifiersWindow = [](bool b) { g_showPref = b; ++g_prefSet; };
    }

    void testButtonBar()
    {
        std::printf("-- SwgCuiButtonBar\n");
        CuiMediatorHost::reset();
        installBarHooks();
        g_effExec = g_effCancel = 0;
        g_messages.clear();
        g_haveInventory = false;
        g_newMail = false;
        g_quests = 0;

        UIPage *page = load("<Page Name='top' Size='400,100'><Page Name='bar' Size='200,30'>"
                            "<Data Name='CodeData'/><Button Name='buttonCommunity'/><Button Name='buttonMail'/><Button Name='buttoninventory'/><Button Name='buttonJournal'/>"
                            "<ColorEffector Name='effectorNewMail'/><ColorEffector Name='effectorInventoryFull'/><ColorEffector Name='effectorJournalMissionUpdate'/>"
                            "</Page></Page>", "bar");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiButtonBar *bar = new SwgCuiButtonBar(*page);
        bar->fetch();
        CHECK(bar->getMailButton() != nullptr && bar->getInventoryButton() != nullptr && bar->getJournalButton() != nullptr && bar->getCommunityButton() != nullptr);
        // performActivate / performDeactivate switch the per-frame update (the mail / inventory / journal effectors) on and off
        CHECK(!bar->isUpdating());
        bar->activate();
        CHECK(bar->isUpdating());
        bar->deactivate();
        CHECK(!bar->isUpdating());
        CHECK(!bar->isEffectingNewMail() && !bar->isEffectingInventoryFull() && bar->getJournalMissionCount() == 0);
        CHECK_EQ(g_effCancel, 2);                                             // the new-mail and the inventory-full effectors
        CHECK(g_effLast == "cancel:effectorInventoryFull");
        g_effCancel = 0;

        // no player / inventory: the inventory flash is switched off and nothing else happens
        bar->update(0.1f);
        CHECK_EQ(g_effCancel, 1);
        CHECK(g_effLast == "cancel:effectorInventoryFull");
        CHECK(!bar->isEffectingInventoryFull() && !bar->isEffectingNewMail());

        // within the limit: no flash, no message
        g_haveInventory = true;
        g_inventoryCurrent = 4;
        g_inventoryTotal = 5;
        bar->update(0.1f);
        CHECK(!bar->isEffectingInventoryFull() && g_messages.empty());

        // new mail: the mail effector runs once
        g_newMail = true;
        bar->update(0.1f);
        CHECK(bar->isEffectingNewMail() && g_effLast == "exec:effectorNewMail");
        const int execAfterMail = g_effExec;
        bar->update(0.1f);
        CHECK_EQ(g_effExec, execAfterMail);

        // over the limit by 1: the inventory flashes but the movement-lock message needs the margin (3)
        g_inventoryCurrent = 6;
        bar->update(0.1f);
        CHECK(bar->isEffectingInventoryFull() && g_messages.empty());
        CHECK(g_effLast == "exec:effectorInventoryFull");
        g_inventoryCurrent = 8;                                               // 3 + 5 <= 8: the message
        bar->update(0.1f);
        CHECK(g_messages.size() == 1);
        bar->update(0.1f);
        CHECK(g_messages.size() == 2);                                        // once per frame, as the original

        // back within the limit and the mail read
        g_inventoryCurrent = 5;
        g_newMail = false;
        bar->update(0.1f);
        CHECK(!bar->isEffectingInventoryFull() && !bar->isEffectingNewMail());

        // the journal effector follows the quest count
        g_quests = 2;
        bar->update(0.1f);
        CHECK(bar->isJournalMissionUpdate() && bar->getJournalMissionCount() == 2 && g_effLast == "exec:effectorJournalMissionUpdate");
        g_quests = 0;
        bar->update(0.1f);
        CHECK(!bar->isJournalMissionUpdate() && g_effLast == "cancel:effectorJournalMissionUpdate");

        // a context request on a page without a popup style opens nothing and lets the message through
        UIMessage msg;
        msg.Type = UIMessage::ContextRequest;
        CHECK(bar->OnMessage(page, msg));
        CHECK(bar->OnMessage(bar->getMailButton(), msg));

        CuiMediator::updateAll(0.0f);
        bar->release();
        CuiMediator::garbageCollect(true);
    }

    void testAttributeModifiers()
    {
        std::printf("-- SwgCuiAttributeModifiers\n");
        CuiMediatorHost::reset();
        installBarHooks();
        g_prefSet = 0;
        g_showPref = false;
        Callback::install();
        static Callback *prefs = new Callback;
        prefs->fetch();
        SwgCuiToolbarHost::services().getPreferencesCallback = [] { return prefs; };

        std::vector<std::string> names;
        names.push_back("buff.a.b");
        names.push_back("buff.a.c");
        names.push_back("solo");
        installModifierTable(names);
        CuiModifierManager::remove();
        CuiModifierManager::install();

        UIPage *page = load("<Page Name='top' Size='400,300'><Page Name='win' Size='200,100'>"
                            "<Data Name='CodeData'/><VolumePage Name='VolumePage' Size='100,60' CellSize='16,16' CellPadding='1,1'/>"
                            "<Image Name='sampleicon' Size='16,16'/></Page></Page>", "win");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiAttributeModifiers *w = new SwgCuiAttributeModifiers(*page);
        w->fetch();
        CHECK(w->getVolumePage() != nullptr && w->getSampleIcon() != nullptr);
        CHECK(!w->getSampleIcon()->IsVisible());
        CHECK(!w->isActive() && !w->hasEverBeenOpened());
        CHECK_EQ(prefs->getNumberOfReceivers(), 1);

        // the first modifier opens the window once and sets the preference
        CuiModifierManager::addModifier(crc("buff.a.b"), 30.0f);
        CHECK(w->hasIcon(crc("buff.a.b")) && w->getIconCount() == 1);
        CHECK(w->isActive() && w->hasEverBeenOpened());
        CHECK_EQ(g_prefSet, 1);
        CHECK(g_showPref);
        UIBaseObject *icon = w->getVolumePage()->GetChild("buff.a.b");
        CHECK(icon != nullptr && icon->IsA(TUIImage));
        if (UIImage *image = dynamic_cast<UIImage *>(icon))
        {
            CHECK(image->IsVisible());
            CHECK(!image->GetLocalTooltip().empty());                         // name, description and "time left" text
        }
        CuiModifierManager::addModifier(crc("buff.a.b"), 25.0f);              // announced again: no second icon, no second activation
        CHECK(w->getIconCount() == 1 && g_prefSet == 1);
        CuiModifierManager::addModifier(crc("buff.a.c"), 10.0f);
        CuiModifierManager::addModifier(crc("solo"), 5.0f);
        CHECK_EQ(w->getIconCount(), 3);
        CHECK_EQ(w->getVolumePage()->GetChildCount(), 3);

        // an unknown modifier id gets no icon widget (no table row), but is still recorded as "has an icon" (addIcon returns early, the set insert follows it)
        CuiModifierManager::addModifier(crc("ghost"), 5.0f);
        CHECK_EQ(w->getIconCount(), 4);
        CHECK_EQ(w->getVolumePage()->GetChildCount(), 3);
        CuiModifierManager::removeModifier(crc("ghost"));                     // not in the tree: the list is empty and the record stays
        CHECK_EQ(w->getIconCount(), 4);

        // removing a group removes the icons of every modifier below it
        CuiModifierManager::removeModifier(crc("buff.a"));
        CHECK(!w->hasIcon(crc("buff.a.b")) && !w->hasIcon(crc("buff.a.c")) && w->hasIcon(crc("solo")));
        CHECK(w->getVolumePage()->GetChild("buff.a.b") == nullptr && w->getVolumePage()->GetChild("solo") != nullptr);

        // the time is refreshed every frame
        CuiModifierManager::update(1.0f);
        w->update(1.0f);

        CuiModifierManager::removeAllModifiers();
        CHECK(w->getIconCount() == 0 && w->getVolumePage()->GetChildCount() == 0);

        // the preference callback shows / hides the window; close clears the preference
        g_showPref = false;
        prefs->performCallback();
        CHECK(!w->isActive());
        g_showPref = true;
        prefs->performCallback();
        CHECK(w->isActive());
        const int before = g_prefSet;
        w->close();
        CHECK(g_prefSet == before + 1 && !g_showPref);

        CuiMediator::updateAll(0.0f);
        w->release();
        CuiMediator::garbageCollect(true);
        CHECK_EQ(prefs->getNumberOfReceivers(), 0);
        CuiModifierManager::remove();
    }

    // ---- SwgCuiToolbar -----------------------------------------------------------------------------------------------------------------------------------
    std::map<std::string, int> g_intSettings;
    std::map<std::string, std::string> g_dataSettings;
    std::vector<std::string> g_performed;
    std::vector<std::string> g_acquired;
    bool g_performResult = true;
    std::set<std::string> g_playerCommands;

    // a command table entry as CommandTable::loadCommandRow leaves it (hash = normalizeAndCalculate(name), +0x6c visibleToClients)
    void addTestCommand(const char *name, int visibleToClients)
    {
        const uint32_t hash = CrcString::normalizeAndCalculate(name);
        Command &c = const_cast<Command &>(CommandTable::getCommand(hash));
        c.m_commandName = name;
        c.m_commandHash = hash;
        c.m_visibleToClients = visibleToClients;
    }

    void installToolbarHooks()
    {
        installBarHooks();
        SwgCuiToolbarHost::Services &s = SwgCuiToolbarHost::services();
        s.settingsSaveInteger = [](const std::string &o, const std::string &n, int v) { g_intSettings[o + "/" + n] = v; };
        s.settingsSaveData = [](const std::string &o, const std::string &n, const std::string &v) { g_dataSettings[o + "/" + n] = v; };
        s.settingsLoadInteger = [](const std::string &o, const std::string &n, int &v) { auto i = g_intSettings.find(o + "/" + n); if (i == g_intSettings.end()) return false; v = i->second; return true; };
        s.settingsLoadData = [](const std::string &o, const std::string &n, std::string &v) { auto i = g_dataSettings.find(o + "/" + n); if (i == g_dataSettings.end()) return false; v = i->second; return true; };
        s.performDragInfo = [](const CuiDragInfo &item) { g_performed.push_back(item.str); return g_performResult; };
        s.playerHasCommand = [](const std::string &c) { return g_playerCommands.count(c) != 0; };
        s.showCommandAcquiredMessage = [](const std::string &c) { g_acquired.push_back(c); };
        s.createColorEffector = [](const UIColor &, float) -> UIBaseObject * { UIBaseObject *e = new CuiTest::TestData; e->SetName("useEffector"); return e; };
        s.hasGameInputMap = [] { return true; };
        s.getKeyBindingString = [](const std::string &c, Unicode::String &b) { b = Unicode::narrowToWide("K:" + c); return true; };
    }

    std::string slotPages()
    {
        std::string out;
        for (int i = 0; i < 24; ++i)
            out += "<Page Name='" + std::to_string(i) + "' Size='24,24'/>";
        return out;
    }

    const std::string cs_toolbarPage =
        "<Page Name='top' Size='600,300'><Page Name='tb' Size='400,120'>"
        "<Data Name='CodeData'/>"
        "<VolumePage Name='volumePage' Size='300,60' CellSize='24,24' CellPadding='2,2'>" + slotPages() + "</VolumePage>"
        "<TabbedPane Name='tabs' Size='300,20'/>"
        "<Page Name='sampleItemPage' Size='24,24'/><Button Name='sampleItemButton' Size='24,24'/><Image Name='sampleSeparatorWidget' Size='4,24'/>"
        "<VolumePage Name='volumeKeyBindings' Size='300,20'><Text Name='k0'/><Text Name='k1'/></VolumePage>"
        "<Text Name='textPane' Size='100,20'/>"
        "</Page></Page>";

    void attachTabData(UIPage *owner)
    {
        UITabbedPane *tabs = dynamic_cast<UITabbedPane *>(owner->GetChild("tabs"));
        if (!tabs)
            return;
        UIDataSource *ds = new UIDataSource;
        ds->SetName("tabData");
        tabs->AddChild(ds);
        tabs->SetDataSource(ds);
    }

    void testToolbar()
    {
        std::printf("-- SwgCuiToolbar\n");
        CuiMediatorHost::reset();
        g_intSettings.clear();
        g_dataSettings.clear();
        g_performed.clear();
        g_acquired.clear();
        g_performResult = true;
        installToolbarHooks();

        UIPage *page = load(cs_toolbarPage.c_str(), "tb");
        CHECK(page != nullptr);
        if (!page)
            return;
        attachTabData(page);
        SwgCuiToolbar *tb = new SwgCuiToolbar(*page, false);
        tb->fetch();
        tb->activate();
        CHECK(SwgCuiToolbar::getActiveToolbar(false) == tb);
        // the original copies UIPoint::zero into +0xf0
        CHECK(tb->getLastSize().x == 0 && tb->getLastSize().y == 0);
        tb->update(0.0f);                                                     // the width differs: updateFromSizes records the page size
        CHECK(tb->getLastSize().x == page->GetSize().x && tb->getLastSize().y == page->GetSize().y);
        CHECK(tb->getVolumePage() != nullptr && tb->getTabs() != nullptr && tb->getTextPane() != nullptr);
        CHECK_EQ(tb->getPanes().size(), SwgCuiToolbar::DefaultPaneCount);
        for (size_t i = 0; i < tb->getPanes().size(); ++i)
            CHECK_EQ(tb->getPanes()[i].size(), SwgCuiToolbar::DefaultItemCountPerPane);

        // the defaults: attack on pane 1 slot 0, the posture commands on pane 0
        tb->setupDefaults();
        CHECK(tb->getToolbarItem(1, 0)->str == "/attack");
        CHECK(tb->getToolbarItem(0, 10)->str == "/follow" && tb->getToolbarItem(0, 11)->str == "/stopFollow");
        CHECK(tb->getToolbarItem(0, 0)->str == "/stand" && tb->getToolbarItem(2, 11)->str == "/mood none");
        CHECK(tb->getToolbarItem(0, 1)->str == "/kneel" && tb->getToolbarItem(0, 2)->str == "/sit");
        CHECK(tb->getToolbarItem(0, 5)->type == CuiDragInfoTypes::CDIT_none);
        // writes the one based pane number (active tab + 1) into the text pane
        CHECK(tb->getTextPane()->GetLocalText() == W("1"));
        CHECK(tb->getToolbarItem(0, 99) == nullptr && tb->getToolbarItem(9, 0) == nullptr);

        // pane switching wraps around the tab count
        tb->setupTabData();
        const int tabs = static_cast<int>(tb->getTabs()->GetTabCount());
        CHECK_EQ(tabs, SwgCuiToolbar::DefaultPaneCount);
        tb->switchToPane(0);
        tb->prevPane();
        CHECK_EQ(tb->getTabs()->GetActiveTab(), tabs - 1);
        tb->nextPane();
        CHECK_EQ(tb->getTabs()->GetActiveTab(), 0);
        tb->nextPane();
        CHECK_EQ(tb->getTabs()->GetActiveTab(), 1);
        tb->switchToPane(0);

        // setToolbarItem / performToolbarAction
        CuiDragInfo item;
        item.type = CuiDragInfoTypes::CDIT_command;
        item.str = "/dance";
        tb->setToolbarItem(0, 7, item);
        CHECK(tb->getToolbarItem(7)->str == "/dance");
        g_effExec = g_effCancel = 0;
        CHECK(tb->performToolbarAction(7));
        CHECK(!g_performed.empty() && g_performed.back() == "/dance");
        CHECK_EQ(g_effExec, 1);                                               // the use flash
        g_performResult = false;
        CHECK(!tb->performToolbarAction(7));
        g_performResult = true;
        const size_t performedBefore = g_performed.size();
        CHECK(!tb->performToolbarAction(8));                                  // empty slot: the negative sound, nothing performed
        CHECK_EQ(g_performed.size(), performedBefore);

        // a command acquired is put into the first free slot of the current pane, once -- only commands of the command table with visibleToClients >= 2
        // (not the null command; the original compares the field at +0x6c of the command with 2)
        CommandTable::clear();
        addTestCommand("newMove", 2);
        addTestCommand("hiddenMove", 1);
        tb->onCommandAdded(false, "ignored");
        CHECK(g_acquired.empty());
        tb->onCommandAdded(true, "notInTable");                              // the null command: nothing, not even the message
        tb->onCommandAdded(true, "hiddenMove");                              // visible to clients but not a toolbar command
        CHECK(g_acquired.empty());
        CHECK(tb->getToolbarItem(0, 5)->type == CuiDragInfoTypes::CDIT_none);
        tb->onCommandAdded(true, "newMove");
        CHECK(g_acquired.size() == 1 && g_acquired[0] == "newMove");
        CHECK(tb->getToolbarItem(0, 5)->str == "/newMove");                  // slot 5 is the first empty slot of pane 0
        tb->onCommandAdded(true, "newMove");                                   // already on the bar: not added twice
        CHECK(tb->getToolbarItem(0, 6)->type == CuiDragInfoTypes::CDIT_none);
        // a command lost is removed from every slot -- unless the player's command list still holds it (find on CreatureObject +0x2ac)
        g_playerCommands.insert("newMove");
        tb->onCommandRemoved(true, "newMove");
        CHECK(tb->getToolbarItem(0, 5)->str == "/newMove");
        g_playerCommands.clear();
        tb->onCommandRemoved(false, "newMove");                                // not the local player
        CHECK(tb->getToolbarItem(0, 5)->str == "/newMove");
        tb->onCommandRemoved(true, "newMove");
        CHECK(tb->getToolbarItem(0, 5)->type == CuiDragInfoTypes::CDIT_none);
        CommandTable::clear();

        // settings round trip: a second toolbar reads what the first saved
        tb->saveSettings();
        CHECK(!g_intSettings.empty());
        CuiMediator::updateAll(0.0f);
        tb->release();
        CuiMediator::garbageCollect(true);
        CHECK(SwgCuiToolbar::getActiveToolbar(false) == nullptr);

        UIPage *page2 = load(cs_toolbarPage.c_str(), "tb");
        CHECK(page2 != nullptr);
        if (!page2)
            return;
        attachTabData(page2);
        SwgCuiToolbar *again = new SwgCuiToolbar(*page2, false);
        again->fetch();
        again->loadSettings();
        CHECK(again->hasLocalSettings());
        CHECK(again->getToolbarItem(0, 7) && again->getToolbarItem(0, 7)->str == "/dance");
        CHECK(again->getToolbarItem(1, 0) && again->getToolbarItem(1, 0)->str == "/attack");
        CuiMediator::updateAll(0.0f);
        again->release();
        CuiMediator::garbageCollect(true);
    }

    // ---- SwgCuiHudActionGround / the window managers -----------------------------------------------------------------------------------------------------
    std::vector<std::string> g_wm;
    std::map<std::string, int> g_foreignMade;

    const std::string cs_hudPage =
        "<Page Name='top' Size='800,600'><Page Name='hud' Size='800,600'>"
        "<Data Name='CodeData'/>"
        "<ColorEffector Name='effectorEnable'/><ColorEffector Name='effectorDisable'/>"
        "<Page Name='SystemMessage'/><Page Name='SystemMessageNoob'/><Page Name='TargetsPage'/>"
        "<Page Name='CombatQueue'/><Page Name='incap'/><Page Name='ChatWindow'/>"
        "<Page Name='RadarPage'/><Page Name='AllTargets'/><Page Name='MfdStatusPage'/><Page Name='group'/>"
        "<Page Name='AttribMod'><Data Name='CodeData'/><VolumePage Name='VolumePage' Size='100,60' CellSize='16,16'/><Image Name='sampleicon' Size='16,16'/></Page>"
        "<Page Name='Toolbar' Size='400,120'><Data Name='CodeData'/><VolumePage Name='volumePage' Size='300,60' CellSize='24,24'>" + slotPages() + "</VolumePage><TabbedPane Name='tabs'/>"
        "<Page Name='sampleItemPage'/><Button Name='sampleItemButton'/><Image Name='sampleSeparatorWidget'/><VolumePage Name='volumeKeyBindings'/><Text Name='textPane'/></Page>"
        "<Page Name='ButtonBar' Size='200,30'><Data Name='CodeData'/><Button Name='buttonCommunity'/><Button Name='buttonMail'/><Button Name='buttoninventory'/><Button Name='buttonJournal'/>"
        "<ColorEffector Name='effectorNewMail'/><ColorEffector Name='effectorInventoryFull'/><ColorEffector Name='effectorJournalMissionUpdate'/></Page>"
        "<Page Name='workspace' Size='800,600'/></Page></Page>";

    void installWmHooks()
    {
        installToolbarHooks();
        g_wm.clear();
        g_foreignMade.clear();
        SwgCuiToolbarHost::Services &s = SwgCuiToolbarHost::services();
        s.createHudMediator = [](const char *kind, UIPage &page, bool) -> CuiMediator * { ++g_foreignMade[kind]; return new CuiTest::TestMediator(kind, page); };
        s.getHudOpacity = [] { return 0.5f; };
        s.isSpaceScene = [] { return false; };
        s.getShowNetStatus = [] { return false; };
        s.getShowExpMonitor = [] { return false; };
        s.getShowWaypointMonitor = [] { return false; };
        s.isDebugInfoPageEnabled = [] { return false; };
        s.activateImeIndicator = [](const char *n) { g_wm.push_back(std::string("ime:") + n); };
        s.objectExists = [](const NetworkId &id) { return id.getValue() == 77; };
        s.requestObject = [](const NetworkId &id) { g_wm.push_back("request:" + id.getValueString()); };
        s.windowAction = [](const char *what, CuiMediator *, const NetworkId &a, const NetworkId &b) { g_wm.push_back(std::string("action:") + what + ":" + a.getValueString() + ":" + b.getValueString()); };
        s.doSurvey = [] { g_wm.push_back("survey"); };
        s.findClosestSpaceTerminal = [](float, NetworkId &t) { t = NetworkId(5); return SwgCuiToolbarHost::Services::STS_found; };
        s.sendSpaceTerminalRequest = [](const NetworkId &t) { g_wm.push_back("terminalRequest:" + t.getValueString()); };
        s.addAction = [](const std::string &id, SwgCuiToolbarHost::Action *, bool) { g_wm.push_back("add:" + id); };
        s.removeAction = [](SwgCuiToolbarHost::Action *) { g_wm.push_back("remove"); };
    }

    void testHudActionGround()
    {
        std::printf("-- SwgCuiHudActionGround / SwgCuiHudWindowManager(Ground)\n");
        CuiMediatorHost::reset();
        SwgCuiHudWindowManagerGround::clearPendingLotteryRequests();
        installWmHooks();

        UIPage *page = load(cs_hudPage.c_str(), "hud");
        CHECK(page != nullptr);
        if (!page)
            return;
        attachTabData(dynamic_cast<UIPage *>(page->GetChild("Toolbar")));
        UIPage *workspacePage = dynamic_cast<UIPage *>(page->GetChild("workspace"));
        CHECK(workspacePage != nullptr);
        if (!workspacePage)
            return;
        CuiTest::TestMediator &hudMediator = *new CuiTest::TestMediator("hud", *page);
        hudMediator.fetch();
        CHECK(hudMediator.getCodeData() != nullptr);
        CHECK(page->GetChild("SystemMessage") != nullptr && page->GetChild("SystemMessage")->IsA(TUIPage));
        CHECK(hudMediator.getCodeDataObject(hudMediator.getCodeData(), TUIPage, "SystemMessage", true) != nullptr);
        CuiWorkspace workspace(*workspacePage, false);
        {
            SwgCuiHudWindowManagerGround wm(hudMediator, workspace);
            CHECK(wm.getToolbar() != nullptr && wm.getButtonBar() != nullptr);
            CHECK(wm.getRadar() != nullptr && wm.getAttributeModifiers() != nullptr && wm.getStatus() != nullptr);
            CHECK_EQ(g_foreignMade["SwgCuiSystemMessage"], 2);
            CHECK_EQ(g_foreignMade["SwgCuiTargets"], 1);
            CHECK_EQ(g_foreignMade["SwgCuiGroup"], 1);
            CHECK(wm.getOpacity() == -1.0f);

            wm.activate();
            CHECK(wm.isConnected());
            CHECK(workspace.getEnabled());
            CHECK(wm.getOpacity() == 0.5f && workspace.getOpacityEnabled() == 0.5f && workspace.getOpacityDisabled() == 0.25f);
            wm.deactivate();
            CHECK(!wm.isConnected() && !workspace.getEnabled());

            // the fade request is ignored for a zero time
            wm.setElementFade(wm.getRadar(), 0.0f);
            CHECK(wm.getFadingElement() == nullptr);
            wm.setElementFade(wm.getRadar(), 2.5f);
            CHECK(wm.getFadingElement() == wm.getRadar() && wm.getFadeTime() == 2.5f);

            // the action ids
            g_wm.clear();
            {
                SwgCuiHudActionGround action(wm);
                CHECK_EQ(g_wm.size(), 7);
                CHECK(g_wm[0] == "add:showSurvey" && g_wm[6] == "add:closeGroupLootLottery");
                g_wm.clear();
                CHECK(action.performAction("survey", Unicode::String()));
                CHECK(g_wm.size() == 1 && g_wm[0] == "survey");
                g_wm.clear();
                SwgCuiToolbarHost::services().isSpaceScene = [] { return true; };     // no ship choose window in a space scene (the factory is not populated here)
                CHECK(action.performAction("shipChoose", Unicode::String()));
                CHECK(g_wm.size() >= 1 && g_wm[0] == "terminalRequest:5");
                // no terminal within 16 m: the prose of goes to the chat as a fake system message
                g_wm.clear();
                SwgCuiToolbarHost::services().findClosestSpaceTerminal = [](float, NetworkId &) { return SwgCuiToolbarHost::Services::STS_none; };
                SwgCuiToolbarHost::services().sendFakeSystemMessage = [](const Unicode::String &t) { g_wm.push_back("fake:" + Unicode::wideToNarrow(t)); };
                CHECK(action.performAction("shipChoose", Unicode::String()));
                CHECK(g_wm.size() == 1 && g_wm[0] == "fake:You must be near a terminal to do this.");
                SwgCuiToolbarHost::services().findClosestSpaceTerminal = [](float, NetworkId &t) { t = NetworkId(5); return SwgCuiToolbarHost::Services::STS_found; };
                SwgCuiToolbarHost::services().sendFakeSystemMessage = nullptr;
                g_wm.clear();
                CHECK(action.performAction("spawnGroupLootLottery", Unicode::narrowToWide("123")));
                CHECK(g_wm.size() == 1 && g_wm[0] == "request:123");           // unknown container: the server is asked for it
                CHECK_EQ(SwgCuiHudWindowManagerGround::getPendingLotteryRequests(NetworkId(123)), 1);
                CHECK(action.performAction("spawnGroupLootLottery", Unicode::narrowToWide("123")));
                CHECK_EQ(SwgCuiHudWindowManagerGround::getPendingLotteryRequests(NetworkId(123)), 2);
                // the whole parameter string goes through NetworkId(std::string) (sscanf "%I64i"): "0x7b" is 123
                g_wm.clear();
                CHECK(action.performAction("spawnGroupLootLottery", Unicode::narrowToWide("0x7b")));
                CHECK(g_wm.size() == 1 && g_wm[0] == "request:123");
                CHECK_EQ(SwgCuiHudWindowManagerGround::getPendingLotteryRequests(NetworkId(123)), 3);
                g_wm.clear();
                CHECK(!action.performAction("somethingElse", Unicode::String()));    // the base router is not implemented: reported, answers false
                CHECK(SwgCuiToolbarHost::unimplementedReports().size() > 0);
                g_wm.clear();
            }
            CHECK(!g_wm.empty() && g_wm.back() == "remove");
        }
        // the lottery map: past 0x100 requests the entry is dropped
        SwgCuiHudWindowManagerGround::clearPendingLotteryRequests();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        UIPage *page2 = load(cs_hudPage.c_str(), "hud");
        CHECK(page2 != nullptr);
        if (!page2)
            return;
        attachTabData(dynamic_cast<UIPage *>(page2->GetChild("Toolbar")));
        UIPage *workspacePage2 = dynamic_cast<UIPage *>(page2->GetChild("workspace"));
        CuiTest::TestMediator &hudMediator2 = *new CuiTest::TestMediator("hud", *page2);
        hudMediator2.fetch();
        CuiWorkspace workspace2(*workspacePage2, false);
        {
            SwgCuiHudWindowManagerGround wm(hudMediator2, workspace2);
            for (int i = 0; i < 0x102; ++i)
                wm.spawnGroupLootLottery(NetworkId(9));
            CHECK_EQ(SwgCuiHudWindowManagerGround::getPendingLotteryRequests(NetworkId(9)), 0);
            wm.spawnGroupLootLottery(NetworkId(77));                          // known object: no request, the entry is forgotten
            CHECK_EQ(SwgCuiHudWindowManagerGround::getPendingLotteryRequests(NetworkId(77)), 0);
        }
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }
}

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (!LocalizationManager::isInstalled())                                  // every table is missing: StringId::localize gives "[table]:text"
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    UIVolumePage::registerLoader();
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        testModifierManager();
        testFormatDuration();
        testVolumePage();
        testButtonBar();
        testAttributeModifiers();
        testToolbar();
        testHudActionGround();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    if (g_failures)
    {
        std::printf("%d FAILURES\n", g_failures);
        return 1;
    }
    std::printf("toolbar_unit_test: all checks passed\n");
    return 0;
}
