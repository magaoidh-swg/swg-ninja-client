// w23_03_group_test -- the windows that read the player's group: SwgCuiSpaceGroup, SwgCuiSpaceGroupLaunch and SwgCuiSpaceAssignPlayerFormation's member lists
// over a real world of objects: a player CreatureObject in a NetworkScene whose group (set with the Core3 delta of the group variable) is a GroupObject made from a baseline
// package with members and ships (the wire layout), real ShipObjects, replayed GroupObject / CreatureObject transceiver messages and the answers of invited members.
// Expectations are derived by hand from the behaviour of the original client.
#include <winsock2.h>
#include <windows.h>

#include "TestHarness.h"
#include "CrashTrace.h"

#include "W1703Support.h"
#include "W2303Support.h"
#include "W2303World.h"

#include "Archive.h"
#include "ByteStream.h"
#include "CellProperty.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientGroupObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientShipObjectTemplate.h"
#include "Controller.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "BaselineMessages.h"
#include "Fatal.h"
#include "Game.h"
#include "GroupObject.h"
#include "GroupSpaceLaunch.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "ObjectSocialExternals.h"
#include "ObjectSocialInstall.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ShipChassisSlotType.h"
#include "ShipObject.h"
#include "ShipObjectInstall.h"
#include "SlotIdManager.h"
#include "StubGraphicsApi.h"
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceAssignPlayerFormation.h"
#include "SwgCuiSpaceGroup.h"
#include "SwgCuiSpaceGroupLaunch.h"
#include "Transceiver.h"
#include "Transform.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "UniverseObject.h"

#include <cmath>
#include <cstdio>
#include <iterator>
#include <set>
#include <string>
#include <vector>

using namespace W2303Test;
using namespace W2303World;
namespace GL = SwgCuiSpaceGroupLaunchNamespace;
namespace SG = SwgCuiSpaceGroupNamespace;

namespace
{
    // ---- the world ----------------------------------------------------------------------------------------------------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
    MemoryProvider s_provider;

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    struct CountingNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };

    void setUpEnvironment()
    {
        PerThreadData::install();
        Random::install(1);
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        ObjectExternals::resetHooks();
        Object::install(false);
        StubGraphicsApi::install();
        ObjectExternals::installContainerHooks();
        ClientObjectExternals::resetHooks();
        ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
        ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
        ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };
        ClientObjectExternals::hooks().getSinglePlayer = []() { return Game::getSinglePlayer(); };
        FoundationDebug::setThrowOnFatal(true);
        FoundationDebug::setReportSink([](int, const char *) {});
        std::string slots;
        addSlot(slots, "ship_pilot", "");
        addSlot(slots, "ship_droid", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        CreatureBuildingInstall::installCreatureBuilding();
        ShipObjectInstall::installShipObject();
        ObjectSocialInstall::installObjectSocial();
    }

    ShipObject *g_playerShip = nullptr;
    ShipObject *containingShip() { return g_playerShip; }
    NetworkId containingShipId() { return g_playerShip ? g_playerShip->getNetworkId() : NetworkId::cms_invalid; }

    UIBaseObject *nth(const UIBaseObject::UIObjectList &list, size_t index)
    {
        if (index >= list.size())
            return nullptr;
        UIBaseObject::UIObjectList::const_iterator i = list.begin();
        std::advance(i, static_cast<std::ptrdiff_t>(index));
        return *i;
    }

    std::string textOf(const UIBaseObject *entry, const char *path)
    {
        const UIText *const text = dynamic_cast<const UIText *>(entry->GetObjectFromPath(path));
        return text ? N(text->GetText()) : std::string("<missing>");
    }

    // ---- the entry page of the space group window and the window page -----------------------------------------------------------------------------------------------------------
    const char *const kEntry =
        "<Page Name='sample' Size='200,30'>"
        "<Page Name='nameArrow' Size='200,15'><Text Name='name' Size='180,15'/><Page Name='indicator' Size='15,15'><Image Name='arrow' Size='15,15'/><Image Name='circle' Size='15,15'/></Page></Page>"
        "<Page Name='health' Size='200,15' Location='0,15'><Page Name='shield' Size='0,15'/><Page Name='spacer' Size='20,15'/><Page Name='armor' Size='0,15'/></Page>"
        "</Page>";

    std::string groupDoc()
    {
        return std::string("<Page Name='root' Size='800,600'><Page Name='GroupStatus' Size='200,40'>"
                           "<Data Name='CodeData' members='members' sample='sample' buttoncollapse='buttoncollapse' buttonexpand='buttonexpand'/>"
                           "<Composite Name='members' Size='200,0'/>") +
               kEntry + "<Button Name='buttoncollapse'/><Button Name='buttonexpand'/></Page></Page>";
    }

    UIPage *entryPage(UIPage *root)
    {
        return dynamic_cast<UIPage *>(root->GetObjectFromPath("sample"));
    }

    // ---- 1. the helper unit of the group window ---------------------------------------------------------------------------------------------------------------------------------
    void testEntryHelpers()
    {
        std::printf("-- the entry page helpers\n");
        StringTables tables;
        tables["group"]["out_of_range_suffix"] = " (far)";
        installLocalization(tables);
        setPrecision24(true);

        UIPage *const root = loadPage(groupDoc(), "GroupStatus");
        CHECK(root != nullptr);
        if (!root)
            return;
        UIPage *const entry = entryPage(root);
        CHECK(entry != nullptr);
        if (!entry)
            return;

        // the data property names
        CHECK_STR(SG::ShipNetworkID, "ShipNetworkID");
        CHECK_STR(SG::LocalizedDisplayName, "LocalizedDisplayName");
        CHECK_STR(SG::IsLeader, "IsLeader");
        CHECK_STR(SG::IsPlayerShip, "IsPlayerShip");
        CHECK_STR(SG::NumberOfPassengers, "NumberOfPassengers");

        // the defaults of the data record
        SwgCuiSpaceGroupData defaults;
        CHECK(defaults.ship == NetworkId() && defaults.name.empty() && sameBits(defaults.distanceFromPlayer, 0.0f) && defaults.numberOfPassengers == 1 && sameBits(defaults.shield, 0.0f) &&
              sameBits(defaults.armor, 0.0f) && !defaults.outOfRange && !defaults.leader && !defaults.playerShip);

        // populateMemberData: properties and the name text
        SwgCuiSpaceGroupData data;
        data.ship = NetworkId(4001);
        data.name = W("Falcon");
        data.distanceFromPlayer = 1234.5f;
        data.numberOfPassengers = 3;
        data.shield = 0.5f;
        data.armor = 0.25f;
        data.leader = true;
        data.playerShip = false;
        SG::populateMemberData(*entry, data);
        CHECK(SG::getShipNetworkId(*entry) == NetworkId(4001));
        CHECK(SG::getLocalizedDisplayName(*entry) == W("Falcon"));
        CHECK(SG::getIsLeader(*entry) && !SG::getIsPlayerShip(*entry) && SG::getNumberOfPassengers(*entry) == 3);
        // the leader mark, the name, the passengers (above one), the distance of another ship rounded to metres (1234.5 -> 1235 away from zero? the CRT rounds half to even: 1234)
        const std::string name = textOf(entry, "nameArrow.name");
        CHECK(name.find("\\#00ff44 (L) \\#.Falcon (3)") == 0);
        CHECK(name.find(" \\#ffffff(") != std::string::npos && name.find("m)\\#.") == name.size() - 5);
        // the player's own ship shows no distance, one passenger shows no count, no leader mark
        data.leader = false;
        data.playerShip = true;
        data.numberOfPassengers = 1;
        SG::populateMemberData(*entry, data);
        CHECK_EQ(textOf(entry, "nameArrow.name"), std::string("Falcon"));
        // out of range: the suffix of the table instead of the distance
        data.playerShip = false;
        data.outOfRange = true;
        SG::populateMemberData(*entry, data);
        CHECK_EQ(textOf(entry, "nameArrow.name"), std::string("Falcon (far)"));
        data.outOfRange = false;
        data.distanceFromPlayer = 500.0f;
        SG::populateMemberData(*entry, data);
        CHECK_EQ(textOf(entry, "nameArrow.name"), std::string("Falcon \\#ffffff(500m)\\#."));
        data.distanceFromPlayer = 0.4f;
        SG::populateMemberData(*entry, data);
        CHECK_EQ(textOf(entry, "nameArrow.name"), std::string("Falcon \\#ffffff(0m)\\#."));

        // setHealth: the bars are half of the free width (the health page without the spacer) times the fraction, truncated, and the limits of the page are pinned to the size
        UIPage *const pristineRoot = loadPage(groupDoc(), "GroupStatus");
        UIPage *const pristine = entryPage(pristineRoot);
        struct Case { float shield, armor; long shieldWidth, armorWidth; };
        const Case cases[] = { { 1.0f, 0.5f, 90, 45 }, { 0.0f, 1.0f, 0, 90 }, { 0.333f, 0.99f, 29, 89 }, { 2.0f, 0.0f, 180, 0 } };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            UIPage *const fresh = dynamic_cast<UIPage *>(pristine->DuplicateObject());
            SG::setHealth(*fresh, cases[i].shield, cases[i].armor);
            UIPage *const shield = dynamic_cast<UIPage *>(fresh->GetObjectFromPath("health.shield"));
            UIPage *const armor = dynamic_cast<UIPage *>(fresh->GetObjectFromPath("health.armor"));
            CHECK(shield && armor);
            if (shield && armor)
            {
                std::printf("   case %zu: shield %ld (min %ld max %ld) armor %ld (min %ld max %ld)\n", i, shield->GetSize().x, shield->GetMinimumSize().x, shield->GetMaximumSize().x,
                            armor->GetSize().x, armor->GetMinimumSize().x, armor->GetMaximumSize().x);
                CHECK_EQ(shield->GetSize().x, cases[i].shieldWidth);
                CHECK_EQ(armor->GetSize().x, cases[i].armorWidth);
                CHECK(shield->GetMinimumSize().x == cases[i].shieldWidth && shield->GetMaximumSize().x == cases[i].shieldWidth);
                CHECK(armor->GetMinimumSize().x == cases[i].armorWidth && armor->GetMaximumSize().x == cases[i].armorWidth);
            }
        }
        {   // the order of the calls of the original: the size is set first and clamped by the limits of the last call, then the limits follow; the bars catch up on the next call
            UIPage *const fresh = dynamic_cast<UIPage *>(pristine->DuplicateObject());
            UIPage *const shield = dynamic_cast<UIPage *>(fresh->GetObjectFromPath("health.shield"));
            SG::setHealth(*fresh, 1.0f, 1.0f);
            CHECK_EQ(shield->GetSize().x, 90L);
            SG::setHealth(*fresh, 0.5f, 1.0f);
            CHECK_EQ(shield->GetSize().x, 90L);                       // held at 90 by the limits of the first call
            SG::setHealth(*fresh, 0.5f, 1.0f);
            CHECK_EQ(shield->GetSize().x, 45L);
        }
        // an entry without the health page is left alone
        UIPage *const bare = loadPage("<Page Name='bare' Size='10,10'/>", nullptr);
        SG::setHealth(*bare, 1.0f, 1.0f);
        SG::populateMemberData(*bare, data);
        CHECK(SG::getShipNetworkId(*bare) == NetworkId(4001));
    }

    // ---- 2. the window over the group ---------------------------------------------------------------------------------------------------------------------------------------
    struct World
    {
        World() : scene("w23_03_group"), player(nullptr), shipOne(nullptr), shipTwo(nullptr), group(nullptr) {}
        NetworkScene scene;
        CreatureObject *player;
        ShipObject *shipOne, *shipTwo;
        GroupObject *group;
    };

    void buildWorld(World &w)
    {
        w.player = makeCreature(7, "Player Seven", Vector(0.0f, 0.0f, 0.0f));
        w.shipOne = makeShip(101, "Falcon", Vector(0.0f, 0.0f, 0.0f));
        w.shipTwo = makeShip(102, "Tie", Vector(300.0f, 400.0f, 0.0f));
        // armor 30 of 60 on the first ship, nothing installed on the second
        w.shipOne->clientSetComponentCrc(ShipChassisSlotType::SCST_armor_0, 0x1004u);
        w.shipOne->clientSetComponentArmorHitPoints(ShipChassisSlotType::SCST_armor_0, 30.0f, 60.0f);
        w.scene.setPlayer(w.player);
        Game::setScene(&w.scene);
        g_playerShip = w.shipOne;
        SpaceRadarServices::setShipGetters(&containingShip, &containingShip);
        ObjectSocialExternals::hooks().getPlayerContainingShipId = &containingShipId;
        // members 7 (the leader, in ship 101), 11 (ship 101), 12 (ship 102), 13 (no ship entry)
        std::vector<Member> members;
        const Member m[] = { { 7, "Player Seven" }, { 11, "Ann" }, { 12, "Bob" }, { 13, "Cyd" } };
        members.assign(m, m + 4);
        std::vector<ShipSlot> ships;
        const ShipSlot s[] = { { 101, 0 }, { 101, 1 }, { 102, 2 } };
        ships.assign(s, s + 3);
        w.group = makeGroup(5000, members, ships);
        setGroupOf(*w.player, 5000);
    }

    void destroyWorld(World &w)
    {
        SpaceRadarServices::setShipGetters(nullptr, nullptr);
        ObjectSocialExternals::resetHooks();
        g_playerShip = nullptr;
        Game::setScene(nullptr);
        w.scene.setPlayer(nullptr);
        delete w.player;
        delete w.group;
        delete w.shipOne;
        delete w.shipTwo;
        w.player = nullptr;
        w.group = nullptr;
        w.shipOne = w.shipTwo = nullptr;
    }

    void testGroupData()
    {
        std::printf("-- the group of the player: the ships list, the creature / group messages\n");
        World w;
        buildWorld(w);
        CHECK(w.player->getGroup().getObject() == w.group);
        CHECK(Game::getPlayerCreature() == w.player);
        const std::vector<GroupObject::ShipMemberData> list = w.group->getMembersInShipsList();
        CHECK_EQ(list.size(), static_cast<size_t>(2));
        if (list.size() == 2)
        {
            CHECK(list[0].m_ship == NetworkId(101) && list[0].m_playerCount == 2 && list[0].m_leader);           // the player's ship first
            CHECK(list[1].m_ship == NetworkId(102) && list[1].m_playerCount == 1 && !list[1].m_leader);
        }
        destroyWorld(w);
    }

    // CreatureObjectDeltaMessage4, the last variable of the client server np package: the mission critical set (a std::set of pairs; AutoDeltaSet delta: command count, baseline command count,
    // per command the command byte (ERASE 0, INSERT 1) and the pair)
    void changeMissionCritical(CreatureObject &creature, bool insert, int64_t first, int64_t second, uint32_t baselineCommandCount)
    {
        const uint32_t kCREO = 0x4352454F;
        const Archive::AutoDeltaByteStream *const package = creature.getPackage(ClientObject::PI_clientServerNp);
        W1703::Core3Delta d(static_cast<uint64_t>(creature.getNetworkId().getValue()), kCREO, 4);
        d.startUpdate(static_cast<uint16_t>(package->getVariableCount() - 1));
        d.insertInt(1);
        d.insertInt(baselineCommandCount);
        d.insertByte(insert ? 1 : 0);
        d.insertLong(static_cast<uint64_t>(first));
        d.insertLong(static_cast<uint64_t>(second));
        d.close();
        const Archive::ByteStream bytes = d.stream();
        Archive::ReadIterator ri = bytes.begin();
        const DeltasMessage message(ri);
        creature.applyDeltas(message.getPackageId(), message.getPayload());
    }

    void testMissionCritical()
    {
        std::printf("-- CreatureObject::isGroupMissionCriticalObject / getMissionCriticalObjects: the object is the second of the pair\n");
        World w;
        buildWorld(w);
        CHECK(w.player->getMissionCriticalObjects().empty());
        CHECK(!w.player->isGroupMissionCriticalObject(NetworkId(9001)));
        changeMissionCritical(*w.player, true, 5000, 9001, 1);
        CHECK_EQ(w.player->getMissionCriticalObjects().size(), static_cast<size_t>(1));
        CHECK(w.player->isGroupMissionCriticalObject(NetworkId(9001)));
        CHECK(!w.player->isGroupMissionCriticalObject(NetworkId(5000)));            // the first id of the pair is the group, not the object
        CHECK(!w.player->isGroupMissionCriticalObject(NetworkId(9002)));
        changeMissionCritical(*w.player, true, 5000, 9002, 2);
        CHECK_EQ(w.player->getMissionCriticalObjects().size(), static_cast<size_t>(2));
        CHECK(w.player->isGroupMissionCriticalObject(NetworkId(9001)) && w.player->isGroupMissionCriticalObject(NetworkId(9002)));
        // the set walks in the order of the pairs; the object of every pair is the second id (the node's +0x18, which the radar's draw list takes)
        int64_t seen[2] = { 0, 0 };
        int n = 0;
        for (std::set<CreatureObject::NetworkIdPair>::const_iterator i = w.player->getMissionCriticalObjects().begin(); i != w.player->getMissionCriticalObjects().end() && n < 2; ++i)
            seen[n++] = i->second.getValue();
        CHECK(n == 2 && seen[0] == 9001 && seen[1] == 9002);
        changeMissionCritical(*w.player, false, 5000, 9001, 3);
        CHECK(!w.player->isGroupMissionCriticalObject(NetworkId(9001)) && w.player->isGroupMissionCriticalObject(NetworkId(9002)));
        CHECK_EQ(w.player->getMissionCriticalObjects().size(), static_cast<size_t>(1));
        destroyWorld(w);
    }

    void testSpaceGroupWindow()
    {
        std::printf("-- SwgCuiSpaceGroup: the entries of the ships, collapse / expand, the messages, the circle of another ship\n");
        StringTables tables;
        tables["group"]["out_of_range_suffix"] = " (far)";
        installLocalization(tables);
        setPrecision24(true);
        World w;
        buildWorld(w);
        UIPage *const page = loadPage(groupDoc(), "GroupStatus");
        CHECK(page != nullptr);
        if (!page)
            return;
        page->SetSizeIncrement(UISize(1, 10));
        SwgCuiSpaceGroup *const window = new SwgCuiSpaceGroup(*page);
        window->fetch();
        CHECK_STR(SwgCuiSpaceGroup::MediatorName, "SwgCuiSpaceGroupStatus");
        CHECK(window->getMembers() && window->getSample() && window->getCollapseButton() && window->getExpandButton());
        CHECK(window->isDirty() && !window->isCollapsed() && window->getNumberOfMembers() == 0);

        window->activate();
        CHECK(window->isUpdating() && window->isDirty());
        window->update(0.1f);
        CHECK(!window->isDirty());
        CHECK_EQ(window->getNumberOfMembers(), 2);
        CHECK_EQ(window->getMembers()->GetChildCount(), 2);
        // the height: (size increment + sample height) * (entries + 1) = (10 + 30) * 3
        CHECK_EQ(page->GetSize().y, 120L);
        CHECK(window->isEnabled());                       // setEnabled(hasMembers)
        CHECK(!window->getSample()->IsVisible());
        CHECK(window->getCollapseButton()->IsVisible() && !window->getExpandButton()->IsVisible());

        UIBaseObject::UIObjectList kids;
        window->getMembers()->GetChildren(kids);
        UIPage *const first = dynamic_cast<UIPage *>(nth(kids, 0));
        UIPage *const second = dynamic_cast<UIPage *>(nth(kids, 1));
        CHECK(first && second);
        if (first && second)
        {
            CHECK(first->IsVisible() && second->IsVisible());
            CHECK(SG::getShipNetworkId(*first) == NetworkId(101) && SG::getIsPlayerShip(*first) && SG::getIsLeader(*first) && SG::getNumberOfPassengers(*first) == 2);
            CHECK(SG::getShipNetworkId(*second) == NetworkId(102) && !SG::getIsPlayerShip(*second) && !SG::getIsLeader(*second) && SG::getNumberOfPassengers(*second) == 1);
            CHECK_EQ(textOf(first, "nameArrow.name"), std::string("\\#00ff44 (L) \\#.Falcon (2)"));
            CHECK_EQ(textOf(second, "nameArrow.name"), std::string("Tie \\#ffffff(500m)\\#."));       // 300, 400, 0 away: 500 m
            // the armor of the first ship is 30 / 60 (the shield is not installed: 0): half of 180 times 0.5
            UIPage *const armor = dynamic_cast<UIPage *>(first->GetObjectFromPath("health.armor"));
            UIPage *const shield = dynamic_cast<UIPage *>(first->GetObjectFromPath("health.shield"));
            CHECK(armor && shield && armor->GetSize().x == 45 && shield->GetSize().x == 0);
            // the arrow marks the ships of the group that are not the player's (the circle appears when the camera sees the ship), there is no camera here
            UIWidget *const arrow1 = dynamic_cast<UIWidget *>(first->GetObjectFromPath("nameArrow.indicator.arrow"));
            UIWidget *const circle1 = dynamic_cast<UIWidget *>(first->GetObjectFromPath("nameArrow.indicator.circle"));
            UIWidget *const arrow2 = dynamic_cast<UIWidget *>(second->GetObjectFromPath("nameArrow.indicator.arrow"));
            UIWidget *const circle2 = dynamic_cast<UIWidget *>(second->GetObjectFromPath("nameArrow.indicator.circle"));
            CHECK(arrow1 && circle1 && arrow2 && circle2);
            if (arrow1 && circle1 && arrow2 && circle2)
            {
                CHECK(!arrow1->IsVisible() && !circle1->IsVisible());           // the player's ship: nothing
                CHECK(arrow2->IsVisible() && !circle2->IsVisible());            // another ship, no camera: the arrow stays on (sets it before it asks for the camera), no circle
            }
        }

        // collapse: only the player's ship stays; expand brings the others back
        window->OnButtonPressed(window->getCollapseButton());
        CHECK(window->isCollapsed() && window->isDirty());
        window->update(0.1f);
        CHECK_EQ(window->getNumberOfMembers(), 1);
        CHECK_EQ(window->getMembers()->GetChildCount(), 1);
        CHECK(!window->getCollapseButton()->IsVisible() && window->getExpandButton()->IsVisible());
        CHECK_EQ(page->GetSize().y, 80L);                // (10 + 30) * 2
        window->OnButtonPressed(window->getExpandButton());
        CHECK(!window->isCollapsed());
        window->update(0.1f);
        CHECK_EQ(window->getNumberOfMembers(), 2);
        window->OnButtonPressed(page);                     // any other widget: only the dirty flag
        CHECK(window->isDirty() && !window->isCollapsed());
        window->update(0.1f);

        // the messages of the group object and the creature only mark the window dirty
        window->onMembersChanged(*w.group);
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onMemberAdded(std::make_pair(w.group, &w.group->getGroupMembers()[0]));
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onMemberRemoved(std::make_pair(w.group, &w.group->getGroupMembers()[0]));
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onGroupChanged(*w.player);
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onMemberShipsChanged(*w.group);
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onMemberShipAdded(std::make_pair(w.group, &w.group->getGroupShipFormationMembers()[0]));
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onMemberShipRemoved(std::make_pair(w.group, &w.group->getGroupShipFormationMembers()[0]));
        CHECK(window->isDirty());
        window->update(0.1f);

        // the transceiver of the group object reaches the window while it is alive (the constructor connects the callbacks)
        {
            const std::pair<GroupObject *, const GroupObject::GroupMember *> payload(w.group, &w.group->getGroupMembers()[0]);
            MessageDispatch::Transceiver<const std::pair<GroupObject *, const GroupObject::GroupMember *> &, GroupObject::Messages::MemberAdded> emitter;
            emitter.emitMessage(payload);
            CHECK(window->isDirty());
            window->update(0.1f);
            CHECK(!window->isDirty());
        }

        // a ship that is out of range (not an object any more): the name from the entry, the suffix of the table
        delete w.shipTwo;
        w.shipTwo = nullptr;
        window->update(0.1f);                              // updateInformation of every entry
        window->getMembers()->GetChildren(kids);
        if (kids.size() == 2)
        {
            UIPage *const gone = dynamic_cast<UIPage *>(nth(kids, 1));
            CHECK(gone && textOf(gone, "nameArrow.name") == "Tie (far)");
            UIWidget *const circle = gone ? dynamic_cast<UIWidget *>(gone->GetObjectFromPath("nameArrow.indicator.circle")) : nullptr;
            CHECK(circle && !circle->IsVisible());          // no object: no circle
        }

        // nobody in the group: no entries, the window is disabled
        setGroupOf(*w.player, 0);
        window->update(0.1f);
        window->onGroupChanged(*w.player);
        window->update(0.1f);
        CHECK_EQ(window->getNumberOfMembers(), 0);
        CHECK(!window->isEnabled());

        window->deactivate();
        CHECK(!window->isUpdating());
        window->release();
        destroyWorld(w);
    }

    // ---- 3. the launch window --------------------------------------------------------------------------------------------------------------------------------------------------
    const char *const kLaunchRow =
        "<Page Name='sample' Size='300,24'><Text Name='name' Size='100,24'/>"
        "<Image Name='notInvited'/><Image Name='accepted'/><Image Name='kicked'/><Image Name='declined'/>"
        "<Button Name='btnInvite'/><Button Name='btnKick'/><Button Name='btnReInvite'/><Button Name='btnWaiting'/></Page>";

    std::string launchDoc()
    {
        return std::string("<Page Name='root' Size='800,600'><Page Name='spaceGroupLaunch' Size='300,200'>"
                           "<Data Name='CodeData' buttonCancel='buttonCancel' buttonOk='buttonOk' sample='sample' members='members'/>"
                           "<Button Name='buttonCancel'/><Button Name='buttonOk'/><Composite Name='members' Size='300,0'/>") +
               kLaunchRow + "</Page></Page>";
    }

    std::vector<int64_t> g_invites;
    void inviteSender(const NetworkId &member) { g_invites.push_back(member.getValue()); }

    bool visible(UIBaseObject *page, const char *name)
    {
        UIWidget *const w = dynamic_cast<UIWidget *>(page->GetChild(name));
        return w && w->IsVisible();
    }

    void testLaunchRows()
    {
        std::printf("-- the row pages of the launch window\n");
        UIPage *const root = loadPage(launchDoc(), "spaceGroupLaunch");
        CHECK(root != nullptr);
        if (!root)
            return;
        UIPage *const row = dynamic_cast<UIPage *>(root->GetObjectFromPath("sample"));
        CHECK(row != nullptr);
        if (!row)
            return;
        CHECK_STR(GL::HasMemberData, "HasMemberData");
        CHECK_STR(GL::NetworkID, "NetworkID");
        CHECK_STR(GL::ImageStateProperty, "ImageState");
        CHECK_STR(GL::ButtonStateProperty, "ButtonState");
        CHECK(!GL::getHasMemberData(*row));
        GL::setBaseData(*row, NetworkId(9001), W("Ann Beta"));
        CHECK(GL::getHasMemberData(*row));
        CHECK(GL::getNetworkId(*row) == NetworkId(9001));
        CHECK_EQ(N(dynamic_cast<UIText *>(row->GetChild("name"))->GetText()), std::string("Ann Beta"));
        CHECK(GL::getImageState(*row) == GL::IS_notInvited && GL::getButtonState(*row) == GL::BS_invite);
        // every widget below the row carries the member's data and its kind
        UIButton *const invite = dynamic_cast<UIButton *>(row->GetChild("btnInvite"));
        UIButton *const kick = dynamic_cast<UIButton *>(row->GetChild("btnKick"));
        UIButton *const reinvite = dynamic_cast<UIButton *>(row->GetChild("btnReInvite"));
        UIButton *const waiting = dynamic_cast<UIButton *>(row->GetChild("btnWaiting"));
        CHECK(invite && kick && reinvite && waiting);
        if (invite && kick && reinvite && waiting)
        {
            CHECK(GL::getHasMemberData(*invite) && GL::getNetworkId(*invite) == NetworkId(9001));
            CHECK(GL::getIsInviteButton(*invite) && !GL::getIsKickButton(*invite) && !GL::getIsReinviteButton(*invite) && !GL::getIsWaitingButton(*invite));
            CHECK(GL::getIsKickButton(*kick) && GL::getIsReinviteButton(*reinvite) && GL::getIsWaitingButton(*waiting));
            CHECK(GL::getInviteButton(*row) == invite && GL::getKickButton(*row) == kick && GL::getReInviteButton(*row) == reinvite);
        }
        // updateStatus shows the image and the button of the state and hides the others
        GL::updateStatus(*row);
        CHECK(visible(row, "notInvited") && !visible(row, "accepted") && !visible(row, "kicked") && !visible(row, "declined"));
        CHECK(visible(row, "btnInvite") && !visible(row, "btnKick") && !visible(row, "btnReInvite") && !visible(row, "btnWaiting"));
        GL::setImageState(*row, GL::IS_accepted);
        GL::setButtonState(*row, GL::BS_kick);
        GL::updateStatus(*row);
        CHECK(!visible(row, "notInvited") && visible(row, "accepted") && !visible(row, "kicked") && !visible(row, "declined"));
        CHECK(!visible(row, "btnInvite") && visible(row, "btnKick") && !visible(row, "btnReInvite") && !visible(row, "btnWaiting"));
        GL::setImageState(*row, GL::IS_kicked);
        GL::setButtonState(*row, GL::BS_reinvite);
        GL::updateStatus(*row);
        CHECK(visible(row, "kicked") && visible(row, "btnReInvite") && !visible(row, "btnKick"));
        GL::setImageState(*row, GL::IS_declinedImage);
        GL::setButtonState(*row, GL::BS_waiting);
        GL::updateStatus(*row);
        CHECK(visible(row, "declined") && visible(row, "btnWaiting") && !visible(row, "kicked"));
        GL::setImageState(*row, GL::IS_none);
        GL::setButtonState(*row, GL::BS_none);
        GL::updateStatus(*row);
        CHECK(!visible(row, "notInvited") && !visible(row, "accepted") && !visible(row, "kicked") && !visible(row, "declined"));
        CHECK(!visible(row, "btnInvite") && !visible(row, "btnKick") && !visible(row, "btnReInvite") && !visible(row, "btnWaiting"));
        // a row without data reads the defaults
        UIPage *const empty = loadPage("<Page Name='e' Size='1,1'/>", nullptr);
        CHECK(!GL::getHasMemberData(*empty) && GL::getNetworkId(*empty) == NetworkId() && GL::getImageState(*empty) == GL::IS_none && GL::getButtonState(*empty) == GL::BS_none);
    }

    void testLaunchWindow()
    {
        std::printf("-- SwgCuiSpaceGroupLaunch: populate, invite, answers, kick, reset, the accepted passengers\n");
        GroupSpaceLaunch::resetForTest();
        SwgCuiSpaceGroupLaunch::resetAcceptedMembers();
        SwgCuiSpaceGroupLaunch::inviteSender() = &inviteSender;
        g_invites.clear();

        World w;
        buildWorld(w);
        CreatureObject *const ann = makeCreature(11, "Ann", Vector(1.0f, 0.0f, 0.0f));
        CreatureObject *const bob = makeCreature(12, "Bob", Vector(2.0f, 0.0f, 0.0f));

        UIPage *const page = loadPage(launchDoc(), "spaceGroupLaunch");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceGroupLaunch *const window = new SwgCuiSpaceGroupLaunch(*page);
        window->fetch();
        CHECK_STR(SwgCuiSpaceGroupLaunch::MediatorName, "SwgCuiSpaceGroupLaunch");
        CHECK_STR(SwgCuiSpaceGroupLaunch::PagePath, "/space.spaceGroupLaunch");
        CHECK(window->getCancelButton() && window->getOkButton() && window->getSample() && window->getMembers());
        CHECK(window->isDirty() && window->isCloseable() && window->isCloseDeactivates());
        CHECK(SwgCuiSpaceGroupLaunch::getAcceptedMembers().empty());

        // activate: the window counts as open for the invitations of GroupManager (a launching player is no passenger)
        CHECK_EQ(GroupSpaceLaunch::getLaunchWindowCount(), 0);
        window->activate();
        CHECK(window->isUpdating() && window->isDirty());
        CHECK_EQ(GroupSpaceLaunch::getLaunchWindowCount(), 1);

        // the potential passengers (the members in the cell of the player: none here, the cell test needs a world cell) fill the list through populate
        SwgCuiSpaceGroupLaunch::CreatureWatcherSet members;
        members.insert(Watcher<CreatureObject>(ann));
        members.insert(Watcher<CreatureObject>(bob));
        window->populate(members);
        CHECK_EQ(window->getMembers()->GetChildCount(), 2);
        UIPage *const annRow = window->findMemberPage(NetworkId(11));
        UIPage *const bobRow = window->findMemberPage(NetworkId(12));
        CHECK(annRow && bobRow && annRow != bobRow);
        CHECK(window->findMemberPage(NetworkId(13)) == nullptr);
        CHECK(!window->getSample()->IsVisible());
        if (annRow && bobRow)
        {
            CHECK_EQ(N(dynamic_cast<UIText *>(annRow->GetChild("name"))->GetText()), std::string("Ann"));
            CHECK(annRow->IsVisible() && GL::getImageState(*annRow) == GL::IS_notInvited && GL::getButtonState(*annRow) == GL::BS_invite);

            // the invite button: the row waits, the message 0x436 leaves for the member
            UIWidget *const inviteAnn = GL::getInviteButton(*annRow);
            window->OnButtonPressed(inviteAnn);
            CHECK(GL::getButtonState(*annRow) == GL::BS_waiting && visible(annRow, "btnWaiting") && !visible(annRow, "btnInvite"));
            CHECK(g_invites.size() == 1 && g_invites[0] == 11);
            CHECK(GL::getButtonState(*bobRow) == GL::BS_invite);

            // the answers (the transceiver message): Ann accepts, Bob declines
            GroupSpaceLaunch::emitInvitationAnswered(NetworkId(11), true);
            CHECK(GL::getImageState(*annRow) == GL::IS_accepted && GL::getButtonState(*annRow) == GL::BS_kick && visible(annRow, "accepted") && visible(annRow, "btnKick"));
            CHECK(SwgCuiSpaceGroupLaunch::getAcceptedMembers().size() == 1 && SwgCuiSpaceGroupLaunch::getAcceptedMembers().count(NetworkId(11)) == 1);
            window->OnButtonPressed(GL::getInviteButton(*bobRow));
            GroupSpaceLaunch::emitInvitationAnswered(NetworkId(12), false);
            CHECK(GL::getImageState(*bobRow) == GL::IS_declinedImage && GL::getButtonState(*bobRow) == GL::BS_reinvite && visible(bobRow, "declined") && visible(bobRow, "btnReInvite"));
            CHECK_EQ(SwgCuiSpaceGroupLaunch::getAcceptedMembers().size(), static_cast<size_t>(1));
            CHECK(g_invites.size() == 2 && g_invites[1] == 12);

            // re-invite Bob: the invitation goes out again and the row waits
            window->OnButtonPressed(GL::getReInviteButton(*bobRow));
            CHECK(GL::getButtonState(*bobRow) == GL::BS_waiting && g_invites.size() == 3 && g_invites[2] == 12);
            GroupSpaceLaunch::emitInvitationAnswered(NetworkId(12), true);
            CHECK_EQ(SwgCuiSpaceGroupLaunch::getAcceptedMembers().size(), static_cast<size_t>(2));

            // kick Ann: removed from the passengers, the row offers a new invitation
            window->OnButtonPressed(GL::getKickButton(*annRow));
            CHECK(GL::getImageState(*annRow) == GL::IS_kicked && GL::getButtonState(*annRow) == GL::BS_reinvite);
            CHECK(SwgCuiSpaceGroupLaunch::getAcceptedMembers().size() == 1 && SwgCuiSpaceGroupLaunch::getAcceptedMembers().count(NetworkId(12)) == 1);

            // the answer of a member without a row is remembered all the same (the passengers are a set of ids)
            GroupSpaceLaunch::emitInvitationAnswered(NetworkId(99), true);
            CHECK(SwgCuiSpaceGroupLaunch::getAcceptedMembers().count(NetworkId(99)) == 1);
            GroupSpaceLaunch::emitInvitationAnswered(NetworkId(99), false);
            CHECK(SwgCuiSpaceGroupLaunch::getAcceptedMembers().count(NetworkId(99)) == 0);

            // a repopulation keeps the state of the rows the members had (name, state, buttons)
            window->populate(members);
            UIPage *const annRow2 = window->findMemberPage(NetworkId(11));
            UIPage *const bobRow2 = window->findMemberPage(NetworkId(12));
            CHECK(annRow2 && bobRow2 && annRow2 != annRow);
            if (annRow2 && bobRow2)
            {
                CHECK(GL::getImageState(*annRow2) == GL::IS_kicked && GL::getButtonState(*annRow2) == GL::BS_reinvite && visible(annRow2, "kicked") && visible(annRow2, "btnReInvite"));
                CHECK(GL::getImageState(*bobRow2) == GL::IS_accepted && GL::getButtonState(*bobRow2) == GL::BS_kick);
            }
        }

        // the group messages mark the window dirty; the update repopulates (nobody is in the player's cell in this world)
        window->update(0.1f);
        CHECK(!window->isDirty());
        window->onMembersChanged(*w.group);
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onGroupChanged(*w.player);
        CHECK(window->isDirty());
        window->update(0.1f);
        window->onMemberAdded(std::make_pair(w.group, &w.group->getGroupMembers()[0]));
        window->onMemberRemoved(std::make_pair(w.group, &w.group->getGroupMembers()[0]));
        CHECK(window->isDirty());
        window->update(0.1f);

        // OK keeps the passengers, cancel forgets them and the rows
        window->OnButtonPressed(window->getOkButton());
        CHECK(SwgCuiSpaceGroupLaunch::getAcceptedMembers().size() == 1);
        window->OnButtonPressed(window->getCancelButton());
        CHECK(SwgCuiSpaceGroupLaunch::getAcceptedMembers().empty());
        CHECK(window->findMemberPage(NetworkId(11)) == nullptr);
        // a button that is neither a row button nor OK / Cancel does nothing
        window->OnButtonPressed(nullptr);
        window->OnButtonPressed(page);

        window->deactivate();
        CHECK_EQ(GroupSpaceLaunch::getLaunchWindowCount(), 0);
        window->release();
        SwgCuiSpaceGroupLaunch::resetInviteSender();
        delete ann;
        delete bob;
        destroyWorld(w);
    }

    // ---- 4. the lists of the formation window ---------------------------------------------------------------------------------------------------------------------------------
    const char *const kFormationDoc =
        "<Page Name='root' Size='800,600'><Page Name='formation' Size='400,300'>"
        "<Data Name='CodeData' buttonDone='buttonDone' volumeMembers='volumeMembers' volumeFormations='volumeFormations' formationShips='formationShips' "
        "formationNameText='formationNameText' formationButtonNameSample='formationButtonNameSample' playerSample='playerSample' shipSample='shipSample'/>"
        "<Button Name='buttonDone'/><VolumePage Name='volumeMembers' Size='100,100'/><VolumePage Name='volumeFormations' Size='100,100'/>"
        "<Page Name='formationShips' Size='200,100'/><Text Name='formationNameText'/><Button Name='formationButtonNameSample'/>"
        "<Page Name='playerSample' Size='50,20'><Text Name='text'/></Page><Page Name='shipSample' Size='20,20'><Text Name='text'/></Page>"
        "</Page></Page>";

    void testFormationLists()
    {
        std::printf("-- SwgCuiSpaceAssignPlayerFormation::populateGroupMembersAndShips over the group\n");
        World w;
        buildWorld(w);
        UIPage *const page = loadPage(kFormationDoc, "formation");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceAssignPlayerFormation *const window = new SwgCuiSpaceAssignPlayerFormation(*page);
        window->fetch();
        window->populateGroupMembersAndShips();

        // one player page per member that has a ship (3 of the 4), one ship page per place of the formation (20)
        const SwgCuiSpaceAssignPlayerFormation::PageList &players = window->getPlayerData();
        const SwgCuiSpaceAssignPlayerFormation::PageList &ships = window->getPlayerShips();
        CHECK_EQ(players.size(), static_cast<size_t>(3));
        CHECK_EQ(ships.size(), static_cast<size_t>(20));
        CHECK(!window->getPlayerSample()->IsVisible() && !window->getShipSample()->IsVisible());
        CHECK_EQ(window->getVolumeMembers()->GetChildCount(), 3);
        CHECK_EQ(window->getFormationShips()->GetChildCount(), 20);
        namespace F = SwgCuiSpaceAssignPlayerFormationNamespace;
        if (players.size() == 3 && ships.size() == 20)
        {
            const char *const names[3] = { "Player Seven", "Ann", "Bob" };
            const int64_t ids[3] = { 7, 11, 12 };
            for (size_t i = 0; i < 3; ++i)
            {
                CHECK(F::isPlayer(players[i]) && players[i]->IsVisible());
                CHECK_EQ(F::getPlayerIndex(players[i]), static_cast<int>(i));
                CHECK(F::getPlayerNetworkId(players[i]) == NetworkId(ids[i]));
                CHECK_EQ(N(dynamic_cast<UIText *>(players[i]->GetChild("text"))->GetLocalText()), std::string(names[i]));
                // every player stands on the ship page of the same index
                CHECK_EQ(F::getPlayerCurrentShipIndex(players[i]), static_cast<int>(i));
                CHECK_EQ(F::getShipCurrentPlayerIndex(ships[i]), static_cast<int>(i));
                CHECK_EQ(N(dynamic_cast<UIText *>(ships[i]->GetChild("text"))->GetLocalText()), std::string(names[i]));
            }
            for (size_t i = 0; i < ships.size(); ++i)
            {
                CHECK(F::isShip(ships[i]) && ships[i]->IsVisible());
                CHECK_EQ(F::getShipIndex(ships[i]), static_cast<int>(i));
            }
            CHECK_EQ(F::getShipCurrentPlayerIndex(ships[3]), -1);
            CHECK(dynamic_cast<UIText *>(ships[3]->GetChild("text"))->GetLocalText().empty());
        }

        // a second call rebuilds the lists (the earlier pages are replaced)
        window->populateGroupMembersAndShips();
        CHECK(window->getPlayerData().size() == 3 && window->getPlayerShips().size() == 20);
        CHECK_EQ(window->getVolumeMembers()->GetChildCount(), 3);

        // without a group: no players, no ships
        setGroupOf(*w.player, 0);
        window->populateGroupMembersAndShips();
        CHECK(window->getPlayerData().empty() && window->getPlayerShips().empty());
        CHECK_EQ(window->getVolumeMembers()->GetChildCount(), 0);
        CHECK_EQ(window->getFormationShips()->GetChildCount(), 0);

        // activation requests the pointer and connects the group messages; deactivation lets them go
        window->activate();
        window->deactivate();
        window->release();
        destroyWorld(w);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    CrashTrace::install();
    setUpEnvironment();
    try
    {
        testEntryHelpers();
        testGroupData();
        testMissionCritical();
        testSpaceGroupWindow();
        testLaunchRows();
        testLaunchWindow();
        testFormationLists();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
    std::printf("w23_03_group_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
