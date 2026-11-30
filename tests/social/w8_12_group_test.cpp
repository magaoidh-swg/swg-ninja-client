// w8_12_group_test -- SwgCuiGroup on a real UI tree, real GroupObject baselines (the wire layout) and the real SwgCuiStatusGround member panels.  The expected
// values are derived by hand from the behaviour of the original client.
#include "NmTestSupport.h"

#include "ClientGroupObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "CreatureBuildingExternals.h"
#include "CuiMediator.h"
#include "CuiMenuInfoHelper.h"
#include "GroupObject.h"
#include "NetworkIdArchive.h"
#include "ObjectSocialExternals.h"
#include "ObjectSocialInstall.h"
#include "PerThreadData.h"
#include "SocialHost.h"
#include "SocialTestSupport.h"
#include "StringIdArchive.h"
#include "SwgCuiGroup.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiMfdStatus.h"
#include "SwgCuiStatusGround.h"
#include "Transceiver.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"
#include "UniverseObject.h"
#include "Archive.h"
#include "Unicode.h"

#include <algorithm>
#include <filesystem>

namespace
{
    using namespace SocialTest;
    using nm::UStr;

    size_t basePackageCount(ClientObject &base, uint8_t packageId, Archive::ByteStream &bytes)
    {
        const Archive::AutoDeltaByteStream *pkg = base.getPackage(packageId);
        Archive::ByteStream tmp;
        pkg->pack(tmp);
        bytes.put(tmp.getBuffer() + 2, tmp.getSize() - 2);
        return pkg->getVariableCount();
    }

    void putMember(Archive::ByteStream &s, int64_t id, const char *name)
    {
        Archive::put(s, NetworkId(id));
        Archive::put(s, std::string(name));
    }

    // a group object with the members 7 (the local player and the leader), 11 and 12; `lootMaster` and `rule` as given
    GroupObject *makeGroup(int64_t lootMaster, uint32_t rule, int64_t groupId = 5000)
    {
        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        UniverseObject *universe = new UniverseObject(plain);
        ClientGroupObjectTemplate *gt = new ClientGroupObjectTemplate("object/group/shared_group_object.iff");
        GroupObject *g = dynamic_cast<GroupObject *>(gt->createObject());
        g->setNetworkId(NetworkId(groupId));
        Archive::ByteStream s;
        const size_t base = basePackageCount(*universe, ClientObject::PI_sharedNp, s);
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(base + 7));
        pkg.put(s.getBuffer(), s.getSize());
        Archive::put(pkg, static_cast<uint32_t>(3));
        Archive::put(pkg, static_cast<uint32_t>(3));
        putMember(pkg, 7, "Player Seven");
        putMember(pkg, 11, "Ann Beta");
        putMember(pkg, 12, "Bob Gamma");
        Archive::put(pkg, static_cast<uint32_t>(0));   // ship formation members
        Archive::put(pkg, static_cast<uint32_t>(0));
        Archive::put(pkg, std::string("The Gang"));
        Archive::put(pkg, static_cast<int16_t>(23));
        Archive::put(pkg, static_cast<uint32_t>(0x1234abcd));
        Archive::put(pkg, NetworkId(lootMaster));
        Archive::put(pkg, rule);
        g->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        g->applyBaselines(ClientObject::PI_sharedNp, ri);
        return g;
    }

    const char *const kGroupDoc =
        "<Page Name='top' Size='800,600'><Page Name='group' Size='300,40'>"
        "<Data Name='CodeData' sample='sample' composite='composite'/><Composite Name='composite' Size='300,0'/>@SAMPLE@</Page></Page>";

    std::string groupDoc()
    {
        std::string doc = kGroupDoc;
        doc.replace(doc.find("@SAMPLE@"), 8, statusPageXml("sample"));
        return doc;
    }

    // the status panel needs the HUD services only to describe the target it shows; none is needed here
    std::string cellOf(const UIString &s) { return N(s); }

    // a workspace that records what CuiWorkspace::positionMediator is asked and, like the real one may, moves the page elsewhere
    class MovingWorkspace : public CuiWorkspaceHost
    {
    public:
        explicit MovingWorkspace(UIPage &page) : m_page(page) {}
        int calls = 0;
        bool squash = false;
        UIRect rect;
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &) const { return false; }
        virtual void addMediator(CuiMediator &) {}
        virtual void focusMediator(CuiMediator &, bool) {}
        virtual void close(CuiMediator &) {}
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return m_page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &) { return nullptr; }
        virtual void autoPositionMovingRect(UIWidget &page, const UIRect &r, bool s)
        {
            ++calls;
            rect = r;
            squash = s;
            page.SetLocation(UIPoint(33, 44), false);
        }

    private:
        UIPage &m_page;
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    {
        std::error_code ec;
        const std::filesystem::path scratch = std::filesystem::temp_directory_path(ec) / "swg_w812_group_test";
        std::filesystem::create_directories(scratch, ec);
        std::filesystem::current_path(scratch, ec);
    }
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *text) { std::printf("FATAL: %s\n", text); });
    FoundationDebug::setReportSink(&nm::warnSink);

    std::map<std::string, std::map<std::string, std::string> > tables;
    tables["group"]["out_of_range_suffix"] = " (far)";
    nm::installLocalization(tables);
    nm::TestHost managers;
    CuiManagersHost::setHost(&managers);
    ClientObjectExternals::resetHooks();
    ObjectSocialExternals::resetHooks();
    ObjectSocialInstall::installObjectSocial();
    SwgCuiHudServices::reset();
    CuiMenuInfoHelper::services().getLocalizedLabel = [](int type, int) { return W("label") + W(std::to_string(type)); };   // CuiMenuInfoTypes::getLocalizedLabel

    // ---- the pure text rules ---------------------------------------------------------------------------------------------------------------------------------
    std::printf("-- loot rule codes and member prefixes\n");
    CHECK(N(SwgCuiGroup::getLootRuleCode(0)) == "FF" && N(SwgCuiGroup::getLootRuleCode(1)) == "ML" && N(SwgCuiGroup::getLootRuleCode(2)) == "LO" && N(SwgCuiGroup::getLootRuleCode(3)) == "RN",
          "the four loot rule codes (table)");
    CHECK(SwgCuiGroup::getLootRuleCode(4).empty() && SwgCuiGroup::getLootRuleCode(99).empty() && SwgCuiGroup::getLootRuleCode(-1).empty(), "an unknown rule has no code");
    GroupObject *g = makeGroup(11, 2);
    CHECK(g->getLeader() == NetworkId(7) && g->getLootMaster() == NetworkId(11) && g->getLootRule() == 2, "the baseline: leader 7, loot master 11, lottery");
    std::printf("-- the group level of CreatureObject::getLevel (the short at group + 0x328)\n");
    {
        int level = -1;
        CHECK(CreatureBuildingExternals::hooks().getGroupLevel(*g, level) && level == 23, "installObjectSocial binds the group level: the group answers its baseline level 23 (%d)", level);
        UniverseObject *notAGroup = new UniverseObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        int other = -1;
        CHECK(!CreatureBuildingExternals::hooks().getGroupLevel(*notAGroup, other) && other == -1, "an object that is not a group answers nothing (the creature keeps its own level)");
    }
    CHECK(N(SwgCuiGroup::formatMemberPrefix(g, NetworkId(7))) == "\\#00ff44 (L) \\#.", "the leader: [%s]", N(SwgCuiGroup::formatMemberPrefix(g, NetworkId(7))).c_str());
    CHECK(N(SwgCuiGroup::formatMemberPrefix(g, NetworkId(11))) == "\\#00ff44 (LO) \\#.", "the loot master: [%s]", N(SwgCuiGroup::formatMemberPrefix(g, NetworkId(11))).c_str());
    CHECK(SwgCuiGroup::formatMemberPrefix(g, NetworkId(12)).empty(), "any other member: nothing");
    CHECK(SwgCuiGroup::formatMemberPrefix(nullptr, NetworkId(7)).empty(), "no group: nothing");
    GroupObject *both = makeGroup(7, 1, 5001);
    CHECK(N(SwgCuiGroup::formatMemberPrefix(both, NetworkId(7))) == "\\#00ff44 (L:ML) \\#.", "leader and loot master: [%s]", N(SwgCuiGroup::formatMemberPrefix(both, NetworkId(7))).c_str());
    GroupObject *ffa = makeGroup(12, 0, 5002);
    CHECK(N(SwgCuiGroup::formatMemberPrefix(ffa, NetworkId(12))) == "\\#00ff44 (FF) \\#.", "free for all master: [%s]", N(SwgCuiGroup::formatMemberPrefix(ffa, NetworkId(12))).c_str());
    CHECK(N(SwgCuiGroup::formatOutOfRangeName("Ann Beta")) == "Ann Beta\\#aaaaaa (far)\\#.", "the out of range name: [%s]", N(SwgCuiGroup::formatOutOfRangeName("Ann Beta")).c_str());

    // ---- the window ------------------------------------------------------------------------------------------------------------------------------------------------
    std::printf("-- SwgCuiGroup\n");
    RecordingHost host;
    host.group = g;
    host.playerId = NetworkId(7);
    host.inWorld.push_back(NetworkId(12));
    SocialHost::setHost(&host);

    UIPage *page = loadPage(groupDoc(), "group");
    CHECK(page != nullptr, "the group page loads");
    if (!page)
        return 1;
    page->SetSizeIncrement(UISize(1, 40));
    SwgCuiGroup *window = new SwgCuiGroup(*page);
    window->fetch();
    CHECK(window->getComposite() != nullptr && window->getSample() != nullptr && window->getSample() != page->GetObjectFromPath("sample"), "the sample is a held duplicate");
    CHECK(window->getMemberPanelCount() == 0 && !window->isSpaceWindow() && !window->isUserResized() && !window->isMouseDown() && !window->getContextTarget().isValid(), "nothing shown yet");

    window->activate(nullptr);
    CHECK(window->getMemberPanelCount() == 2, "one panel per OTHER member: %d", static_cast<int>(window->getMemberPanelCount()));
    CHECK(window->getComposite()->GetChildCount() == 2, "two pages in the composite");
    if (window->getMemberPanelCount() == 2)
    {
        SwgCuiStatusGround *a = dynamic_cast<SwgCuiStatusGround *>(window->getMemberPanel(0));
        SwgCuiStatusGround *b = dynamic_cast<SwgCuiStatusGround *>(window->getMemberPanel(1));
        CHECK(a && b && a->getTargetId() == NetworkId(11) && b->getTargetId() == NetworkId(12), "panels for 11 and 12 (the player 7 has none)");
        if (a && b)
        {
            CHECK(N(a->getNamePrefix()) == "\\#00ff44 (LO) \\#.", "the loot master's prefix: [%s]", N(a->getNamePrefix()).c_str());
            CHECK(b->getNamePrefix().empty(), "no prefix for member 12");
            CHECK(N(a->getLastName()) == "Ann Beta", "an absent member's last name is its name: [%s]", N(a->getLastName()).c_str());
            CHECK(N(a->getNameText()->GetLocalText()) == "\\#00ff44 (LO) \\#.Ann Beta\\#aaaaaa (far)\\#.", "an absent member's name is greyed with the out of range suffix (after the prefix): [%s]",
                  N(a->getNameText()->GetLocalText()).c_str());
            CHECK(a->getShowDistance() && b->getShowDistance(), "the panels show the distance (vtable +0x4c)");
            UIPage &pa = a->getPage();
            UINarrowString id;
            CHECK(pa.GetPropertyNarrow(UILowerString("MemberId"), id) && id == "11", "the page carries the member id");
            CHECK(pa.GetSize().x == window->getComposite()->GetSize().x && pa.GetLocation().x == 0, "the page is as wide as the composite");
        }
    }
    CHECK(page->IsVisible(), "the window is visible while the player is in a group");
    CHECK(page->GetSize().y == 40, "the height grows by (panels - 1) rows from 0: %d", static_cast<int>(page->GetSize().y));

    // a member joins: three panels; the page grows by one row
    {
        // the group object is rebuilt with four members (the baseline path is the same as above): easier than a delta
        GroupObject *four = nullptr;
        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        UniverseObject *universe = new UniverseObject(plain);
        ClientGroupObjectTemplate *gt = new ClientGroupObjectTemplate("object/group/shared_group_object.iff");
        four = dynamic_cast<GroupObject *>(gt->createObject());
        four->setNetworkId(NetworkId(5003));
        Archive::ByteStream s;
        const size_t base = basePackageCount(*universe, ClientObject::PI_sharedNp, s);
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(base + 7));
        pkg.put(s.getBuffer(), s.getSize());
        Archive::put(pkg, static_cast<uint32_t>(4));
        Archive::put(pkg, static_cast<uint32_t>(4));
        putMember(pkg, 7, "Player Seven");
        putMember(pkg, 11, "Ann Beta");
        putMember(pkg, 12, "Bob Gamma");
        putMember(pkg, 13, "Cat Delta");
        Archive::put(pkg, static_cast<uint32_t>(0));
        Archive::put(pkg, static_cast<uint32_t>(0));
        Archive::put(pkg, std::string("The Gang"));
        Archive::put(pkg, static_cast<int16_t>(23));
        Archive::put(pkg, static_cast<uint32_t>(0));
        Archive::put(pkg, NetworkId(11));
        Archive::put(pkg, static_cast<uint32_t>(2));
        four->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        four->applyBaselines(ClientObject::PI_sharedNp, ri);
        // the window sits in a workspace: asks it to place the page (positionMediator with squash), then puts the page back at its old location
        MovingWorkspace workspace(*page);
        window->setContainingWorkspace(&workspace);
        const UIPoint before = page->GetLocation();
        host.group = four;
        window->refresh();
        window->setContainingWorkspace(nullptr);
        CHECK(window->getMemberPanelCount() == 3 && window->getComposite()->GetChildCount() == 3, "a third member: three panels");
        CHECK(page->GetSize().y == 80, "...and one more row of height: %d", static_cast<int>(page->GetSize().y));
        CHECK(workspace.calls == 1 && workspace.squash, "positionMediator: one placement, squash (push 1): %d", workspace.calls);
        CHECK(workspace.rect == UIRect(before.x, before.y, before.x + 300, before.y + 80), "...of the rect (location, location + the new size): %d,%d,%d,%d",
              static_cast<int>(workspace.rect.left), static_cast<int>(workspace.rect.top), static_cast<int>(workspace.rect.right), static_cast<int>(workspace.rect.bottom));
        CHECK(page->GetLocation() == before, "puts the page back at the location read before the call: %d,%d", static_cast<int>(page->GetLocation().x),
              static_cast<int>(page->GetLocation().y));

        // the user resizes the window: it no longer follows the member count
        UIRect rect(0, 0, 300, 999);
        window->OnWidgetRectChanging(page, rect);
        CHECK(window->isUserResized(), "OnWidgetRectChanging: the bottom changed -> user resized");
        host.group = g;
        window->refresh();
        CHECK(window->getMemberPanelCount() == 2 && page->GetSize().y == 80, "back to two members: the height is left alone once the user resized");

        // messages of the group object: the changed group of the player refreshes, another one does not
        host.group = four;
        window->onMembersChanged(*g);
        CHECK(window->getMemberPanelCount() == 2, "a MembersChanged of ANOTHER group (5000 vs 5003) is ignored");
        window->onMembersChanged(*four);
        CHECK(window->getMemberPanelCount() == 3, "a MembersChanged of the player's group refreshes");
        host.group = g;
        window->onLootChanged(*g);
        CHECK(window->getMemberPanelCount() == 2, "LootMasterChanged / LootRuleChanged refresh too");
    }

    // -- a refresh for the other interface (space vs ground) does nothing
    host.space = true;
    host.group = nullptr;
    window->refresh();
    CHECK(window->getMemberPanelCount() == 2, "a ground window ignores a refresh while the space interface is current");
    host.space = false;

    // -- messages on the member pages
    std::printf("-- SwgCuiGroup::OnMessage\n");
    host.group = g;
    window->refresh();
    UIPage &pageA = window->getMemberPanel(0)->getPage();   // member 11, not in the world
    UIPage &pageB = window->getMemberPanel(1)->getPage();   // member 12, in the world
    UIMessage down;
    down.Type = UIMessage::LeftMouseDown;
    CHECK(!window->OnMessage(&pageB, down) && window->isMouseDown() && pageB.IsActivated(), "left mouse down: pressed, consumed");
    UIMessage up;
    up.Type = UIMessage::LeftMouseUp;
    up.MouseCoords = UIPoint(5, 5);
    host.log.clear();
    CHECK(!window->OnMessage(&pageB, up), "left mouse up inside an in-world member's page selects it (consumed)");
    CHECK(!window->isMouseDown() && !pageB.IsActivated() && std::count(host.log.begin(), host.log.end(), std::string("lookAt:12")) == 1, "the look at target is set to 12");
    CHECK(window->OnMessage(&pageB, up), "a mouse up without a mouse down is not handled");
    window->OnMessage(&pageA, down);
    host.log.clear();
    CHECK(window->OnMessage(&pageA, up) && host.log.empty(), "mouse up on an absent member: not handled, no target");
    window->OnMessage(&pageB, down);
    UIMessage farUp = up;
    farUp.MouseCoords = UIPoint(5000, 5000);
    CHECK(window->OnMessage(&pageB, farUp), "mouse up outside the page is not handled");
    UIMessage other;
    other.Type = UIMessage::MouseMove;
    CHECK(window->OnMessage(&pageB, other), "other messages pass");
    UIWidget *orphan = new UIPage;
    CHECK(window->OnMessage(orphan, down), "a message of a widget outside the composite passes");

    UIMessage context;
    context.Type = UIMessage::ContextRequest;
    context.MouseCoords = UIPoint(2, 3);
    host.log.clear();
    CHECK(!window->OnMessage(&pageB, context), "context request on an in-world member: the object menu (consumed)");
    CHECK(host.log.size() == 1 && host.log[0].find("objectMenu:12@") == 0 && host.log[0].find(":popup") != std::string::npos, "CuiRadialMenuManager::createMenu with usePopup: %s", host.log.empty() ? "-" : host.log[0].c_str());

    // the group popup of an absent member: the leader may dismiss / disband
    UIMenuContext::PopContextWidgets(nullptr);
    CHECK(!window->OnMessage(&pageA, context), "context request on an absent member (consumed)");
    CHECK(window->getContextTarget() == NetworkId(11), "the member the menu belongs to is remembered");
    UIPopupMenu *popup = nullptr;
    if (UIMenuContext::GetContextPage() && UIMenuContext::GetContextPage()->GetChildCount() == 1)
        popup = dynamic_cast<UIPopupMenu *>(UIMenuContext::GetContextPage()->GetChildrenRef().front());
    CHECK(popup != nullptr && popup->GetItemCount() == 2, "the leader's menu has two items (kick, disband)");
    if (popup && popup->GetDataSourceContainer())
    {
        std::vector<std::string> names;
        UIBaseObject::UIObjectList items;
        popup->GetDataSourceContainer()->GetChildren(items);
        for (UIBaseObject::UIObjectList::const_iterator i = items.begin(); i != items.end(); ++i)
            names.push_back((*i)->GetName());
        CHECK(names.size() == 2 && names[0] == "group_kick" && names[1] == "group_disband", "items group_kick, group_disband");
    }
    UIMenuContext::PopContextWidgets(nullptr);

    // a non leader gets "leave group"
    host.playerId = NetworkId(12);
    UIMenuContext::PopContextWidgets(nullptr);
    window->OnMessage(&pageA, context);
    popup = nullptr;
    if (UIMenuContext::GetContextPage() && UIMenuContext::GetContextPage()->GetChildCount() == 1)
        popup = dynamic_cast<UIPopupMenu *>(UIMenuContext::GetContextPage()->GetChildrenRef().front());
    CHECK(popup != nullptr && popup->GetItemCount() == 1, "a non leader's menu has one item (leave)");
    UIMenuContext::PopContextWidgets(nullptr);
    host.playerId = NetworkId(7);

    // no panels or no group: the message is not handled (no menu), the target is still remembered
    {
        host.group = nullptr;
        UIMenuContext::PopContextWidgets(nullptr);
        CHECK(window->OnMessage(&pageA, context), "without a group object no menu is shown: the message passes");
        CHECK(UIMenuContext::GetContextPage() == nullptr || UIMenuContext::GetContextPage()->GetChildCount() == 0, "no popup");
        host.group = g;
    }

    // -- the popup selection runs the commands
    std::printf("-- SwgCuiGroup::OnPopupMenuSelection\n");
    {
        UIPopupMenu *menu = new UIPopupMenu(page);
        menu->AddCallback(window);
        UIButton *kick = new UIButton;
        kick->SetName("group_kick");
        UIButton *disband = new UIButton;
        disband->SetName("group_disband");
        UIButton *leave = new UIButton;
        leave->SetName("group_leave");
        UIButton *unknown = new UIButton;
        unknown->SetName("something");

        managers.commands.clear();
        window->OnPopupMenuSelection(menu);   // no context target: nothing
        CHECK(managers.commands.empty(), "without a remembered member nothing is sent");

        window->OnMessage(&pageA, context);   // remembers 11
        UIMenuContext::PopContextWidgets(nullptr);
        menu->OnButtonPressed(kick);
        CHECK(managers.commands.size() == 1 && managers.commands[0].byName && managers.commands[0].name == "dismissGroupMember" && managers.commands[0].target == 11 && managers.commands[0].params.empty(),
              "group_kick -> dismissGroupMember on member 11");
        CHECK(!window->getContextTarget().isValid(), "the remembered member is cleared");

        window->OnMessage(&pageA, context);
        UIMenuContext::PopContextWidgets(nullptr);
        managers.commands.clear();
        menu->OnButtonPressed(disband);
        CHECK(managers.commands.size() == 1 && managers.commands[0].name == "disband" && managers.commands[0].target == 0, "group_disband -> disband without a target");

        window->OnMessage(&pageA, context);
        UIMenuContext::PopContextWidgets(nullptr);
        managers.commands.clear();
        menu->OnButtonPressed(leave);
        CHECK(managers.commands.size() == 1 && managers.commands[0].name == "leaveGroup" && managers.commands[0].target == 0, "group_leave -> leaveGroup");

        window->OnMessage(&pageA, context);
        UIMenuContext::PopContextWidgets(nullptr);
        managers.commands.clear();
        menu->OnButtonPressed(unknown);
        CHECK(managers.commands.empty() && !window->getContextTarget().isValid(), "an unknown item sends nothing but still clears the member");
    }

    // -- the focus mark
    std::printf("-- SwgCuiGroup::updateFocus\n");
    {
        host.lookAt = NetworkId(12);
        window->updateFocus();
        UIWidget *iconA = dynamic_cast<UIWidget *>(pageA.GetChild("IconFocus"));
        UIWidget *iconB = dynamic_cast<UIWidget *>(pageB.GetChild("IconFocus"));
        CHECK(iconA && iconB && !iconA->IsVisible() && iconB->IsVisible(), "the focus mark shows on the look at target (12) only");
        host.lookAt = NetworkId(11);
        window->updateFocus();
        CHECK(iconA->IsVisible() && !iconB->IsVisible(), "...and follows the target");
        host.lookAt = NetworkId::cms_invalid;
        window->updateFocus();
        CHECK(!iconA->IsVisible() && !iconB->IsVisible(), "no target: no mark");
    }

    // -- leaving the group clears the window
    std::printf("-- SwgCuiGroup::clear / visibility\n");
    {
        host.group = nullptr;
        window->refresh();
        CHECK(window->getMemberPanelCount() == 0 && window->getComposite()->GetChildCount() == 0 && !page->IsVisible(), "no group: no panels, the window is hidden");
        CHECK(!window->isUserResized() && !window->isMouseDown(), "clear resets the user resized and the mouse flags");
        host.playerCreature = false;
        window->refresh();
        CHECK(window->getMemberPanelCount() == 0, "no player creature: cleared too");
        host.playerCreature = true;
        host.group = g;
        window->refresh();
        CHECK(window->getMemberPanelCount() == 2 && page->IsVisible(), "back in a group: panels and visibility return");
    }

    window->deactivate();
    CHECK(!window->isActive(), "deactivated");
    window->release();
    CuiMediator::garbageCollect(true);

    std::printf("w8_12_group_test: %d checks, %d failures\n", nm::checks(), nm::failures());
    return nm::failures() == 0 ? 0 : 1;
}
