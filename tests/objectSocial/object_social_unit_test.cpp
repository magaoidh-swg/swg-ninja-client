// object_social_unit_test.cpp -- behaviour tests of GroupObject, GuildObject and ClientMissionObject.  Expectations derive from the behaviour of the
// original client, never from the code under test:
//   * the wire layouts are written byte by byte from the package registration order of the constructors;
//   * the CRC of the mission type names is computed by an independent local implementation of the MSB-first CRC-32;
//   * the type icon table is the original's.
// Everything that talks to another library goes through ObjectSocialExternals, here with instrumented fakes.
#include "TestHarness.h"

#include "ClientMissionObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientWaypointObject.h"
#include "GroupObject.h"
#include "GuildObject.h"
#include "ObjectSocialExternals.h"
#include "ObjectSocialInstall.h"
#include "ClientGroupObjectTemplate.h"
#include "ClientGuildObjectTemplate.h"
#include "ClientMissionObjectTemplate.h"
#include "LocationArchive.h"
#include "NetworkIdArchive.h"
#include "StringIdArchive.h"
#include "Archive.h"
#include "Unicode.h"
#include "WaypointArchive.h"
#include "AbstractFile.h"
#include "LocalizationManager.h"
#include "Transceiver.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace
{
    Unicode::String wide(const char *s)
    {
        Unicode::String r;
        while (*s)
            r.push_back(static_cast<Unicode::unicode_char_t>(*s++));
        return r;
    }

    // MSB-first CRC-32, polynomial 0x04C11DB7, init 0xFFFFFFFF, final xor 0xFFFFFFFF over the lower case bytes (CrcLowerString)
    uint32_t refCrc(const char *s)
    {
        uint32_t crc = 0xffffffffu;
        for (; *s; ++s)
        {
            unsigned c = static_cast<unsigned char>(*s);
            if (c >= 'A' && c <= 'Z')
                c += 32;
            crc ^= c << 24;
            for (int i = 0; i < 8; ++i)
                crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : (crc << 1);
        }
        return ~crc;
    }

    // the variables that the base class registers in a package, packed (without the leading u16 count)
    size_t basePackageCount(ClientObject &base, uint8_t packageId, Archive::ByteStream &bytes)
    {
        const Archive::AutoDeltaByteStream *pkg = base.getPackage(packageId);
        Archive::ByteStream tmp;
        pkg->pack(tmp);
        bytes.put(tmp.getBuffer() + 2, tmp.getSize() - 2);
        return pkg->getVariableCount();
    }

    // the localization manager with no tables: StringId::localize gives the bad string representation of the id
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
    void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }

    // ---- recording of the Transceiver messages
    struct GroupSink
    {
        std::vector<std::string> log;
        std::vector<NetworkId> added, removed, shipAdded;
        void onMembersChanged(const GroupObject &) { log.push_back("membersChanged"); }
        void onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &p) { log.push_back("memberAdded"); added.push_back(p.second->first); }
        void onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &p) { log.push_back("memberRemoved"); removed.push_back(p.second->first); }
        void onShipsChanged(const GroupObject &) { log.push_back("shipsChanged"); }
        void onShipAdded(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &p) { log.push_back("shipAdded"); shipAdded.push_back(p.second->first); }
        void onShipRemoved(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &) { log.push_back("shipRemoved"); }
        void onFormation(const GroupObject &) { log.push_back("formationCrc"); }
        void onLootMaster(const GroupObject &) { log.push_back("lootMaster"); }
        void onLootRule(const GroupObject &) { log.push_back("lootRule"); }
    };

    struct ProseRecord
    {
        std::vector<std::pair<bool, std::string> > calls;
    };
    ProseRecord &prose() { static ProseRecord p; return p; }
    NetworkId &fakeGroupId() { static NetworkId n; return n; }
    NetworkId &fakePlayerId() { static NetworkId n; return n; }
    NetworkId &fakeShipId() { static NetworkId n; return n; }
    bool fakePlayerGroupInfo(NetworkId &g, NetworkId &p) { g = fakeGroupId(); p = fakePlayerId(); return true; }
    NetworkId fakeContainingShip() { return fakeShipId(); }
    void fakeProse(bool joined, const std::string &name) { prose().calls.push_back(std::make_pair(joined, name)); }

    // ------------------------------------------------------------------------------------------------------------------------------
    GroupObject *makeGroup(ClientGroupObjectTemplate *&t)
    {
        t = new ClientGroupObjectTemplate("object/group/shared_group_object.iff");
        return dynamic_cast<GroupObject *>(t->createObject());
    }

    void putMember(Archive::ByteStream &s, int64_t id, const char *name)
    {
        Archive::put(s, NetworkId(id));
        Archive::put(s, std::string(name));
    }

    void testFactoryAndLayout()
    {
        std::printf("-- factory / package layout (constructors)\n");
        ObjectSocialExternals::resetHooks();
        ClientObjectExternals::resetHooks();
        ObjectSocialInstall::installObjectSocial();

        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        UniverseObject *universe = new UniverseObject(plain);
        IntangibleObject *intangible = new IntangibleObject(plain);

        ClientGroupObjectTemplate *gt = new ClientGroupObjectTemplate("object/group/shared_group_object.iff");
        Object *g = gt->createObject();
        CHECK(g != 0 && typeid(*g) == typeid(GroupObject));
        if (GroupObject *go = dynamic_cast<GroupObject *>(g))
        {
            // all seven variables of the group are "shared_np" variables
            CHECK_EQ(go->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), universe->getPackage(ClientObject::PI_sharedNp)->getVariableCount() + 7);
            CHECK_EQ(go->getPackage(ClientObject::PI_shared)->getVariableCount(), universe->getPackage(ClientObject::PI_shared)->getVariableCount());
            CHECK_EQ(go->getPackage(ClientObject::PI_clientServer)->getVariableCount(), universe->getPackage(ClientObject::PI_clientServer)->getVariableCount());
            CHECK_EQ(go->getGroupLevel(), static_cast<int16_t>(0));
            CHECK_EQ(go->getFormationNameCrc(), 0u);   // Crc::crcNull
            CHECK_EQ(go->getLootRule(), 0);
            CHECK(go->getLootMaster() == NetworkId::cms_invalid);
            CHECK(go->getGroupMembers().empty());
            CHECK(go->getLeader() == NetworkId::cms_invalid);
        }
        delete g;
        delete gt;

        ClientGuildObjectTemplate *ut = new ClientGuildObjectTemplate("object/guild/shared_guild_object.iff");
        Object *u = ut->createObject();
        CHECK(u != 0 && typeid(*u) == typeid(GuildObject));
        if (GuildObject *guild = dynamic_cast<GuildObject *>(u))
            CHECK_EQ(guild->getPackage(ClientObject::PI_shared)->getVariableCount(), universe->getPackage(ClientObject::PI_shared)->getVariableCount() + 1);
        delete u;
        delete ut;

        ClientMissionObjectTemplate *mt = new ClientMissionObjectTemplate("object/mission/shared_mission_object.iff");
        Object *m = mt->createObject();
        CHECK(m != 0 && typeid(*m) == typeid(ClientMissionObject));
        if (ClientMissionObject *mission = dynamic_cast<ClientMissionObject *>(m))
        {
            CHECK_EQ(mission->getPackage(ClientObject::PI_shared)->getVariableCount(), intangible->getPackage(ClientObject::PI_shared)->getVariableCount() + 12);
            CHECK_EQ(mission->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), intangible->getPackage(ClientObject::PI_sharedNp)->getVariableCount());
        }
        delete m;
        delete mt;
        delete intangible;
        delete universe;
        delete plain;
    }

    // ------------------------------------------------------------------------------------------------------------------------------
    void testGroupBaselinesAndDeltas()
    {
        std::printf("-- GroupObject baselines / deltas / callbacks\n");
        ObjectSocialExternals::resetHooks();
        ObjectSocialExternals::hooks().getPlayerGroupInfo = &fakePlayerGroupInfo;
        ObjectSocialExternals::hooks().sendGroupMemberProse = &fakeProse;
        prose().calls.clear();
        fakeGroupId() = NetworkId(0);
        fakePlayerId() = NetworkId(7);

        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        UniverseObject *universe = new UniverseObject(plain);

        ClientGroupObjectTemplate *gt = 0;
        GroupObject *g = makeGroup(gt);
        CHECK(g != 0);
        if (!g)
            return;
        g->setNetworkId(NetworkId(5000));
        fakeGroupId() = NetworkId(5000);   // the local player belongs to this group

        MessageDispatch::Callback cb;
        GroupSink sink;
        cb.connect(sink, &GroupSink::onMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(0));
        cb.connect(sink, &GroupSink::onMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(0));
        cb.connect(sink, &GroupSink::onMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(0));
        cb.connect(sink, &GroupSink::onShipsChanged, static_cast<GroupObject::Messages::MemberShipsChanged *>(0));
        cb.connect(sink, &GroupSink::onShipAdded, static_cast<GroupObject::Messages::MemberShipAdded *>(0));
        cb.connect(sink, &GroupSink::onShipRemoved, static_cast<GroupObject::Messages::MemberShipRemoved *>(0));
        cb.connect(sink, &GroupSink::onFormation, static_cast<GroupObject::Messages::FormationNameCrcChanged *>(0));
        cb.connect(sink, &GroupSink::onLootMaster, static_cast<GroupObject::Messages::LootMasterChanged *>(0));
        cb.connect(sink, &GroupSink::onLootRule, static_cast<GroupObject::Messages::LootRuleChanged *>(0));

        // baseline of package 6: members(3), ship formation members(3), name, level, formation crc, loot master, loot rule  (registration order)
        Archive::ByteStream s;
        const size_t base = basePackageCount(*universe, ClientObject::PI_sharedNp, s);
        // the base bytes are written first, then the group variables
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(base + 7));
        pkg.put(s.getBuffer(), s.getSize());
        Archive::put(pkg, static_cast<uint32_t>(3));   // members: count, baseline command count
        Archive::put(pkg, static_cast<uint32_t>(3));
        putMember(pkg, 7, "Player Seven");   // the local player, and the leader
        putMember(pkg, 11, "Ann Beta");
        putMember(pkg, 12, "Bob Gamma");
        Archive::put(pkg, static_cast<uint32_t>(3));   // ship formation members
        Archive::put(pkg, static_cast<uint32_t>(3));
        Archive::put(pkg, NetworkId(900)); Archive::put(pkg, static_cast<int32_t>(0));
        Archive::put(pkg, NetworkId(0));   Archive::put(pkg, static_cast<int32_t>(-1));
        Archive::put(pkg, NetworkId(900)); Archive::put(pkg, static_cast<int32_t>(4));
        Archive::put(pkg, std::string("The Gang"));    // name
        Archive::put(pkg, static_cast<int16_t>(23));   // level
        Archive::put(pkg, static_cast<uint32_t>(0x1234abcd));   // formation name crc
        Archive::put(pkg, NetworkId(11));              // loot master
        Archive::put(pkg, static_cast<uint32_t>(2));   // loot rule (lottery)

        g->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        g->applyBaselines(ClientObject::PI_sharedNp, ri);
        CHECK_EQ(ri.getSize(), static_cast<size_t>(0));
        CHECK_STR(g->getGroupName().c_str(), "The Gang");
        CHECK_EQ(g->getGroupLevel(), static_cast<int16_t>(23));
        CHECK_EQ(g->getFormationNameCrc(), 0x1234abcdu);
        CHECK(g->getLootMaster() == NetworkId(11));
        CHECK_EQ(g->getLootRule(), static_cast<int>(GroupObject::LR_lottery));
        CHECK_EQ(g->getGroupMembers().size(), static_cast<size_t>(3));
        CHECK(g->getLeader() == NetworkId(7));
        CHECK_EQ(g->getGroupShipFormationMembers().size(), static_cast<size_t>(3));
        // a baseline sends changed notifications, one per changed variable, and no member added / removed messages (the vector unpack only calls the changed handler)
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("membersChanged")), 1);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("shipsChanged")), 1);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("memberAdded")), 0);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("formationCrc")), 1);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("lootMaster")), 1);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("lootRule")), 1);
        CHECK(prose().calls.empty());

        // lookups
        bool leader = true;
        const GroupObject::GroupMember *m = g->findMember(NetworkId(11), leader);
        CHECK(m != 0 && m->second == "Ann Beta" && !leader);
        m = g->findMember(NetworkId(7), leader);
        CHECK(m != 0 && leader);
        leader = true;
        CHECK(g->findMember(NetworkId(99), leader) == 0);
        CHECK(leader);   // untouched on a miss
        CHECK_EQ(g->getIndexForMember(NetworkId(12)), 2);
        CHECK_EQ(g->getIndexForMember(NetworkId(99)), -1);
        CHECK(g->isGroupMember(NetworkId(12)));
        CHECK(!g->isGroupMember(NetworkId(13)));
        // findMemberByIndex skips the ignored id: index 0 -> 11 (skipping 7), index 1 -> 12
        m = g->findMemberByIndex(0, NetworkId(7));
        CHECK(m != 0 && m->first == NetworkId(11));
        m = g->findMemberByIndex(1, NetworkId(7));
        CHECK(m != 0 && m->first == NetworkId(12));
        CHECK(g->findMemberByIndex(2, NetworkId(7)) == 0);
        m = g->findMemberByIndex(2, NetworkId(555));
        CHECK(m != 0 && m->first == NetworkId(12));
        // by name: the first token against the start of the member name, case insensitive; or the whole decoded name
        leader = false;
        m = g->findMember(std::string("ann"), leader);
        CHECK(m != 0 && m->first == NetworkId(11));
        CHECK(leader);   // the retail find by name stores true for every match (the id search stores index == 0)
        m = g->findMember(std::string("BOB zzz"), leader);
        CHECK(m != 0 && m->first == NetworkId(12));
        m = g->findMember(std::string("player seven"), leader);
        CHECK(m != 0 && leader);
        CHECK(g->findMember(std::string("nobody"), leader) == 0);
        CHECK(g->findMember(std::string("   "), leader) == 0);   // no token
        // ships: the ship vector is indexed by the member index
        CHECK(g->getShipFromMember(NetworkId(7)) == NetworkId(900));
        CHECK(g->getShipFromMember(NetworkId(11)) == NetworkId(0));
        CHECK_EQ(g->getShipFormationSlotFromMember(NetworkId(12)), 4);
        CHECK_EQ(g->getShipFormationSlotFromMember(NetworkId(11)), -1);
        CHECK_EQ(g->getShipFormationSlotFromMember(NetworkId(99)), -1);
        CHECK(g->getShipFromMember(NetworkId(99)) == NetworkId::cms_invalid);
        m = g->findMemberFromFormationSlot(4);
        CHECK(m != 0 && m->first == NetworkId(12));
        CHECK(g->findMemberFromFormationSlot(2) == 0);
        {
            fakeShipId() = NetworkId::cms_invalid;
            const std::vector<GroupObject::ShipMemberData> ships = g->getMembersInShipsList();
            CHECK_EQ(ships.size(), static_cast<size_t>(1));
            if (!ships.empty())
            {
                CHECK(ships[0].m_ship == NetworkId(900));
                CHECK_EQ(ships[0].m_playerCount, 2);
                CHECK(ships[0].m_leader);
            }
            CHECK(g->findShipByIndex(0) == NetworkId(900));
            CHECK(g->findShipByIndex(1) == NetworkId::cms_invalid);
            CHECK(g->findShipByIndex(-1) == NetworkId::cms_invalid);
        }

        // deltas: insert / erase on the member list: handlers and the system messages
        sink.log.clear();
        prose().calls.clear();
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));    // one changed variable
            Archive::put(d, static_cast<uint16_t>(base + 0));   // the member vector
            Archive::put(d, static_cast<uint32_t>(1));    // one command
            Archive::put(d, static_cast<uint32_t>(4));    // target baseline command count
            Archive::put(d, static_cast<uint8_t>(1));     // INSERT
            Archive::put(d, static_cast<uint16_t>(3));
            putMember(d, 13, "Cat Delta");
            Archive::ReadIterator dit = d.begin();
            g->applyDeltas(ClientObject::PI_sharedNp, dit);
            CHECK_EQ(dit.getSize(), static_cast<size_t>(0));
        }
        CHECK_EQ(g->getGroupMembers().size(), static_cast<size_t>(4));
        CHECK_EQ(sink.added.size(), static_cast<size_t>(1));
        CHECK(!sink.added.empty() && sink.added[0] == NetworkId(13));
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("memberAdded")), 1);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("membersChanged")), 1);
        CHECK_EQ(prose().calls.size(), static_cast<size_t>(1));
        if (!prose().calls.empty())
            CHECK(prose().calls[0].first && prose().calls[0].second == "Cat Delta");
        // the local player joining the group does not produce the message about itself
        prose().calls.clear();
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::put(d, static_cast<uint16_t>(base + 0));
            Archive::put(d, static_cast<uint32_t>(1));
            Archive::put(d, static_cast<uint32_t>(5));
            Archive::put(d, static_cast<uint8_t>(1));
            Archive::put(d, static_cast<uint16_t>(4));
            putMember(d, 7, "Player Seven");   // the same id as the local player
            Archive::ReadIterator dit = d.begin();
            g->applyDeltas(ClientObject::PI_sharedNp, dit);
        }
        CHECK(prose().calls.empty());
        // erase index 1 (Ann Beta): the other_left message
        sink.log.clear();
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::put(d, static_cast<uint16_t>(base + 0));
            Archive::put(d, static_cast<uint32_t>(1));
            Archive::put(d, static_cast<uint32_t>(6));
            Archive::put(d, static_cast<uint8_t>(0));   // ERASE
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::ReadIterator dit = d.begin();
            g->applyDeltas(ClientObject::PI_sharedNp, dit);
        }
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("memberRemoved")), 1);
        CHECK(!sink.removed.empty() && sink.removed[0] == NetworkId(11));
        CHECK_EQ(prose().calls.size(), static_cast<size_t>(1));
        if (!prose().calls.empty())
            CHECK(!prose().calls[0].first && prose().calls[0].second == "Ann Beta");
        // a group the local player is not in produces no message
        prose().calls.clear();
        fakeGroupId() = NetworkId(1234);
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::put(d, static_cast<uint16_t>(base + 0));
            Archive::put(d, static_cast<uint32_t>(1));
            Archive::put(d, static_cast<uint32_t>(7));
            Archive::put(d, static_cast<uint8_t>(0));
            Archive::put(d, static_cast<uint16_t>(0));
            Archive::ReadIterator dit = d.begin();
            g->applyDeltas(ClientObject::PI_sharedNp, dit);
        }
        CHECK(prose().calls.empty());

        // loot rule / master / formation crc changes through deltas: one message each, none for an unchanged value
        sink.log.clear();
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(3));
            Archive::put(d, static_cast<uint16_t>(base + 6));   // loot rule 2 -> 3
            Archive::put(d, static_cast<uint32_t>(3));
            Archive::put(d, static_cast<uint16_t>(base + 5));   // loot master 11 -> 11 (unchanged)
            Archive::put(d, NetworkId(11));
            Archive::put(d, static_cast<uint16_t>(base + 4));   // formation crc -> 0
            Archive::put(d, static_cast<uint32_t>(0));
            Archive::ReadIterator dit = d.begin();
            g->applyDeltas(ClientObject::PI_sharedNp, dit);
        }
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("lootRule")), 1);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("lootMaster")), 0);
        CHECK_EQ(std::count(sink.log.begin(), sink.log.end(), std::string("formationCrc")), 1);
        CHECK_EQ(g->getLootRule(), 3);
        CHECK_EQ(g->getFormationNameCrc(), 0u);

        // the local player sits in the ship 900: that ship comes first
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::put(d, static_cast<uint16_t>(base + 1));
            Archive::put(d, static_cast<uint32_t>(0));   // no commands: only a changed notification path
            Archive::put(d, static_cast<uint32_t>(3));
            Archive::ReadIterator dit = d.begin();
            g->applyDeltas(ClientObject::PI_sharedNp, dit);
        }
        fakeShipId() = NetworkId(900);
        CHECK(g->getMembersInShipsList()[0].m_ship == NetworkId(900));

        delete g;
        delete gt;
        delete universe;
        delete plain;
    }

    // ------------------------------------------------------------------------------------------------------------------------------
    void testMembersInShipsOrdering()
    {
        std::printf("-- GroupObject::getMembersInShipsList ordering\n");
        ObjectSocialExternals::resetHooks();
        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        UniverseObject *universe = new UniverseObject(plain);
        ClientGroupObjectTemplate *gt = 0;
        GroupObject *g = makeGroup(gt);
        Archive::ByteStream s;
        const size_t base = basePackageCount(*universe, ClientObject::PI_sharedNp, s);
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(base + 7));
        pkg.put(s.getBuffer(), s.getSize());
        Archive::put(pkg, static_cast<uint32_t>(4)); Archive::put(pkg, static_cast<uint32_t>(4));
        putMember(pkg, 1, "A"); putMember(pkg, 2, "B"); putMember(pkg, 3, "C"); putMember(pkg, 4, "D");
        Archive::put(pkg, static_cast<uint32_t>(4)); Archive::put(pkg, static_cast<uint32_t>(4));
        Archive::put(pkg, NetworkId(30)); Archive::put(pkg, static_cast<int32_t>(0));   // A in ship 30
        Archive::put(pkg, NetworkId(10)); Archive::put(pkg, static_cast<int32_t>(1));   // B in ship 10
        Archive::put(pkg, NetworkId(30)); Archive::put(pkg, static_cast<int32_t>(2));   // C in ship 30
        Archive::put(pkg, NetworkId(20)); Archive::put(pkg, static_cast<int32_t>(3));   // D in ship 20
        Archive::put(pkg, std::string(""));
        Archive::put(pkg, static_cast<int16_t>(0));
        Archive::put(pkg, static_cast<uint32_t>(0));
        Archive::put(pkg, NetworkId(0));
        Archive::put(pkg, static_cast<uint32_t>(0));
        g->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        g->applyBaselines(ClientObject::PI_sharedNp, ri);

        // sorted by ship id (10, 20, 30) when the local player is in no ship
        fakeShipId() = NetworkId::cms_invalid;
        ObjectSocialExternals::hooks().getPlayerContainingShipId = &fakeContainingShip;
        std::vector<GroupObject::ShipMemberData> v = g->getMembersInShipsList();
        CHECK_EQ(v.size(), static_cast<size_t>(3));
        if (v.size() == 3)
        {
            CHECK(v[0].m_ship == NetworkId(10) && v[1].m_ship == NetworkId(20) && v[2].m_ship == NetworkId(30));
            CHECK_EQ(v[2].m_playerCount, 2);
            CHECK(v[2].m_leader && !v[0].m_leader && !v[1].m_leader);   // the leader (member A) is in ship 30
        }
        // the ship of the local player is moved to the front
        fakeShipId() = NetworkId(30);
        v = g->getMembersInShipsList();
        CHECK(v.size() == 3 && v[0].m_ship == NetworkId(30) && v[1].m_ship == NetworkId(10) && v[2].m_ship == NetworkId(20));
        CHECK(g->findShipByIndex(0) == NetworkId(30));
        CHECK(g->findShipByIndex(2) == NetworkId(20));
        delete g;
        delete gt;
        delete universe;
        delete plain;
    }

    // ------------------------------------------------------------------------------------------------------------------------------
    void testGuild()
    {
        std::printf("-- GuildObject\n");
        ObjectSocialExternals::resetHooks();
        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        UniverseObject *universe = new UniverseObject(plain);
        ClientGuildObjectTemplate *ut = new ClientGuildObjectTemplate("object/guild/shared_guild_object.iff");
        GuildObject *guild = dynamic_cast<GuildObject *>(ut->createObject());
        CHECK(guild != 0);
        if (!guild)
            return;
        CHECK_STR(GuildObject::getGuildAbbrev(5), "");   // before any baseline

        Archive::ByteStream s;
        const size_t base = basePackageCount(*universe, ClientObject::PI_shared, s);
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(base + 1));
        pkg.put(s.getBuffer(), s.getSize());
        // the set<string> in set order ("12:..." < "5:AAA" < "5:ABC" < "7:" < "x:no")
        Archive::put(pkg, static_cast<uint32_t>(5));
        Archive::put(pkg, static_cast<uint32_t>(5));
        Archive::put(pkg, std::string("12:Zed Corp"));
        Archive::put(pkg, std::string("5:AAA"));
        Archive::put(pkg, std::string("5:ABC"));
        Archive::put(pkg, std::string("7:"));
        Archive::put(pkg, std::string("x:no"));
        guild->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        guild->applyBaselines(ClientObject::PI_shared, ri);
        CHECK_EQ(ri.getSize(), static_cast<size_t>(0));
        CHECK_STR(GuildObject::getGuildAbbrev(12), "Zed Corp");
        CHECK_STR(GuildObject::getGuildAbbrev(5), "AAA");   // duplicate ids keep the first entry of the set order (map insert)
        CHECK_STR(GuildObject::getGuildAbbrev(7), "");
        CHECK_STR(GuildObject::getGuildAbbrev(0), "no");    // atoi("x:no") is 0
        CHECK_STR(GuildObject::getGuildAbbrev(99), "");
        CHECK(GuildObject::getGuildAbbrevUnicode(12) == wide("Zed Corp"));
        CHECK(GuildObject::getGuildAbbrevUnicode(99).empty());

        // a delta: erase "5:AAA" (set erase command), insert "9:New"
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::put(d, static_cast<uint16_t>(base + 0));
            Archive::put(d, static_cast<uint32_t>(2));
            Archive::put(d, static_cast<uint32_t>(7));
            Archive::put(d, static_cast<uint8_t>(0));   // ERASE
            Archive::put(d, std::string("5:AAA"));
            Archive::put(d, static_cast<uint8_t>(1));   // INSERT
            Archive::put(d, std::string("9:New"));
            Archive::ReadIterator dit = d.begin();
            guild->applyDeltas(ClientObject::PI_shared, dit);
            CHECK_EQ(dit.getSize(), static_cast<size_t>(0));
        }
        CHECK_STR(GuildObject::getGuildAbbrev(5), "ABC");
        CHECK_STR(GuildObject::getGuildAbbrev(9), "New");
        CHECK(GuildObject::getGuildAbbrevUnicode(9) == wide("New"));

        // the destructor clears both maps
        delete guild;
        CHECK_STR(GuildObject::getGuildAbbrev(12), "");
        CHECK(GuildObject::getGuildAbbrevUnicode(12).empty());
        delete ut;
        delete universe;
        delete plain;
    }

    // ------------------------------------------------------------------------------------------------------------------------------
    struct MissionSink
    {
        int entered, left;
        MissionSink() : entered(0), left(0) {}
        void onEntered(const ClientMissionObject &) { ++entered; }
        void onLeft(const ClientMissionObject &) { ++left; }
    };

    std::vector<std::string> &appearanceLog() { static std::vector<std::string> v; return v; }
    void fakeSetAppearance(ClientMissionObject &, const std::string &path) { appearanceLog().push_back(path); }

    struct WaypointFakes
    {
        NetworkId bag;
        int created, destroyed, added;
        bool addOk;
        ClientWaypointObject *lastCreated;
        ClientObjectTemplate *tmpl;
        WaypointFakes() : created(0), destroyed(0), added(0), addOk(true), lastCreated(0), tmpl(0) {}
    };
    WaypointFakes &wf() { static WaypointFakes w; return w; }
    NetworkId fakeMissionBag() { return wf().bag; }
    ClientWaypointObject *&foundWaypoint() { static ClientWaypointObject *p = 0; return p; }
    int &assignCount() { static int n = 0; return n; }
    NetworkId &fakeContainer() { static NetworkId n; return n; }
    ClientWaypointObject *fakeFindWaypoint(const NetworkId &) { return foundWaypoint(); }
    void fakeAssignWaypoint(ClientWaypointObject &, const Waypoint &) { ++assignCount(); }
    NetworkId fakeGetContainer(const ClientMissionObject &) { return fakeContainer(); }
    ClientWaypointObject *fakeCreateWaypoint(const Waypoint &)
    {
        ++wf().created;
        wf().lastCreated = new ClientWaypointObject(wf().tmpl);
        return wf().lastCreated;
    }
    bool fakeAddToContainer(ClientMissionObject &, ClientWaypointObject &)
    {
        ++wf().added;
        return wf().addOk;
    }
    void fakeDestroyWaypoint(ClientWaypointObject *wp)
    {
        ++wf().destroyed;
        delete wp;
    }

    void putStringId(Archive::ByteStream &s, const char *table, const char *text)
    {
        Archive::put(s, std::string(table));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, std::string(text));
    }

    void putLocation(Archive::ByteStream &s, float x, float y, float z, int64_t cell, uint32_t crc)
    {
        Archive::put(s, x); Archive::put(s, y); Archive::put(s, z);
        Archive::put(s, NetworkId(cell));
        Archive::put(s, crc);
    }

    void testMission()
    {
        std::printf("-- ClientMissionObject\n");
        ObjectSocialExternals::resetHooks();
        ClientObjectExternals::resetHooks();
        ObjectSocialExternals::hooks().setMissionAppearance = &fakeSetAppearance;
        appearanceLog().clear();

        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        IntangibleObject *intangible = new IntangibleObject(plain);
        ClientMissionObjectTemplate *mt = new ClientMissionObjectTemplate("object/mission/shared_mission_object.iff");
        ClientMissionObject *mission = dynamic_cast<ClientMissionObject *>(mt->createObject());
        CHECK(mission != 0);
        if (!mission)
            return;

        MessageDispatch::Callback cb;
        MissionSink sink;
        cb.connect(sink, &MissionSink::onEntered, static_cast<ClientMissionObject::Messages::EnteredMissionBag *>(0));
        cb.connect(sink, &MissionSink::onLeft, static_cast<ClientMissionObject::Messages::LeftMissionBag *>(0));

        // wire (registration order: difficulty, end location, creator, reward, start location, target crc, description, title, status, type,
        // target name, waypoint)
        Archive::ByteStream s;
        const size_t base = basePackageCount(*intangible, ClientObject::PI_shared, s);
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(base + 12));
        pkg.put(s.getBuffer(), s.getSize());
        Archive::put(pkg, static_cast<int32_t>(14));                   // difficulty
        putLocation(pkg, 100.5f, 0.0f, -200.25f, 0, 0xdeadbeefu);      // end location
        Archive::put(pkg, wide("Creator Name"));
        Archive::put(pkg, static_cast<int32_t>(1500));                 // reward
        putLocation(pkg, 1.0f, 2.0f, 3.0f, 77, 0x11223344u);           // start location
        Archive::put(pkg, static_cast<uint32_t>(0x0badf00d));          // target appearance crc
        putStringId(pkg, "mission/mission_destroy_neutral", "m1d");    // description
        putStringId(pkg, "mission/mission_destroy_neutral", "m1t");    // title
        Archive::put(pkg, static_cast<int32_t>(3));                    // status
        Archive::put(pkg, refCrc("space_survival"));                   // type
        Archive::put(pkg, std::string("Target Dummy"));
        Archive::put(pkg, Waypoint());                                 // waypoint (the invalid waypoint)

        mission->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        mission->applyBaselines(ClientObject::PI_shared, ri);
        CHECK_EQ(ri.getSize(), static_cast<size_t>(0));
        CHECK_EQ(mission->getDifficulty(), 14);
        CHECK_EQ(mission->getReward(), 1500);
        CHECK_EQ(mission->getStatus(), 3);
        CHECK_EQ(mission->getType(), refCrc("space_survival"));
        CHECK_EQ(mission->getTargetAppearanceCrc(), 0x0badf00du);
        CHECK(mission->getMissionCreator() == wide("Creator Name"));
        CHECK_STR(mission->getTargetName().c_str(), "Target Dummy");
        CHECK(mission->getEndLocation().getCoordinates().x == 100.5f && mission->getEndLocation().getCoordinates().z == -200.25f &&
              mission->getEndLocation().getSceneIdCrc() == 0xdeadbeefu);
        CHECK(mission->getStartLocation().getCell() == NetworkId(77));
        CHECK_STR(mission->getDescription().getText().c_str(), "m1d");
        CHECK_STR(mission->getTitle().getTable().c_str(), "mission/mission_destroy_neutral");
        // the status changed 0 -> 3: EnteredMissionBag; the type changed: the icon of the type (the escort icon for the space missions)
        CHECK_EQ(sink.entered, 1);
        CHECK_EQ(appearanceLog().size(), static_cast<size_t>(1));
        if (!appearanceLog().empty())
            CHECK_STR(appearanceLog()[0].c_str(), "appearance/ui_escort.spr");
        CHECK(mission->isSpaceMission());
        CHECK(!mission->isDuty());
        // updateName: a valid title becomes the object name
        CHECK(!mission->getObjectName().empty());

        // the type table: every type with its icon, isSpaceMission, isDuty
        struct TypeRow { const char *name; const char *icon; bool space; bool duty; };
        static const TypeRow rows[] = {
            {"destroy", "appearance/ui_destroy.spr", false, false},
            {"recon", "appearance/ui_recon.spr", false, false},
            {"deliver", "appearance/ui_deliver.spr", false, false},
            {"escorttocreator", "appearance/ui_escort.spr", false, false},
            {"escort", "appearance/ui_escort.spr", false, false},
            {"bounty", "appearance/ui_bounty.spr", false, false},
            {"survey", "appearance/ui_survey.spr", false, false},
            {"crafting", "appearance/ui_craft.spr", false, false},
            {"musician", "appearance/ui_perform.spr", false, false},
            {"dancer", "appearance/ui_perform.spr", false, false},
            {"entertainer", "appearance/ui_perform.spr", false, false},
            {"hunting", "appearance/ui_destroy.spr", false, false},
            {"space_assassination", "appearance/ui_escort.spr", true, false},
            {"space_delivery", "appearance/ui_escort.spr", true, false},
            {"space_delivery_duty", "appearance/ui_escort.spr", true, true},
            {"space_destroy", "appearance/ui_escort.spr", true, false},
            {"space_destroy_duty", "appearance/ui_escort.spr", true, true},
            {"space_surprise_attack", "appearance/ui_escort.spr", true, false},
            {"space_escort", "appearance/ui_escort.spr", true, false},
            {"space_escort_duty", "appearance/ui_escort.spr", true, true},
            {"space_inspection", "appearance/ui_escort.spr", true, false},
            {"space_patrol", "appearance/ui_escort.spr", true, false},
            {"space_recovery", "appearance/ui_escort.spr", true, false},
            {"space_recovery_duty", "appearance/ui_escort.spr", true, true},
            {"space_rescue", "appearance/ui_escort.spr", true, false},
            {"space_rescue_duty", "appearance/ui_escort.spr", true, true},
            {"space_battle", "appearance/ui_escort.spr", true, false},
            {"space_survival", "appearance/ui_escort.spr", true, false},
        };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
        {
            const TypeRow &r = rows[i];
            appearanceLog().clear();
            // a delta of the type variable (index base + 9): the type changes and the callback runs
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::put(d, static_cast<uint16_t>(base + 9));
            // the previous type is different from this one for every row because the loop alternates with a neutral value below
            Archive::put(d, refCrc(r.name));
            Archive::ReadIterator dit = d.begin();
            mission->applyDeltas(ClientObject::PI_shared, dit);
            CHECK_EQ(mission->getType(), refCrc(r.name));
            CHECK_EQ(mission->isSpaceMission(), r.space);
            CHECK_EQ(mission->isDuty(), r.duty);
            CHECK_EQ(ClientMissionObject::getTypeCrc(r.name), refCrc(r.name));
            CHECK_STR(ClientMissionObject::getTypeAppearancePath(refCrc(r.name)), r.icon);
            CHECK_EQ(appearanceLog().size(), static_cast<size_t>(1));   // the type changed, so the callback ran exactly once
            if (appearanceLog().size() == 1)
                CHECK_STR(appearanceLog()[0].c_str(), r.icon);
            // go through a neutral value so that the next row is always a change
            Archive::ByteStream n;
            Archive::put(n, static_cast<uint16_t>(1));
            Archive::put(n, static_cast<uint16_t>(base + 9));
            Archive::put(n, static_cast<uint32_t>(0x55aa55aa));
            Archive::ReadIterator nit = n.begin();
            mission->applyDeltas(ClientObject::PI_shared, nit);
        }
        // an unknown type keeps the destroy icon (the initial value of the string before the compare chain)
        CHECK_STR(ClientMissionObject::getTypeAppearancePath(0x12345678u), "appearance/ui_destroy.spr");
        CHECK(!mission->isSpaceMission() && !mission->isDuty());

        delete mission;
        delete mt;
        delete intangible;
        delete plain;
    }

    void testMissionBag()
    {
        std::printf("-- ClientMissionObject mission bag handling\n");
        ObjectSocialExternals::resetHooks();
        ClientObjectExternals::resetHooks();
        wf() = WaypointFakes();
        wf().tmpl = new ClientObjectTemplate("object/waypoint/shared_waypoint.iff");
        ObjectSocialExternals::hooks().getMissionBagId = &fakeMissionBag;
        ObjectSocialExternals::hooks().createClientWaypoint = &fakeCreateWaypoint;
        ObjectSocialExternals::hooks().addToMissionContainer = &fakeAddToContainer;
        ObjectSocialExternals::hooks().destroyWaypointObject = &fakeDestroyWaypoint;
        ObjectSocialExternals::hooks().setMissionAppearance = &fakeSetAppearance;
        ObjectSocialExternals::hooks().findWaypointObject = &fakeFindWaypoint;
        ObjectSocialExternals::hooks().assignWaypoint = &fakeAssignWaypoint;
        ObjectSocialExternals::hooks().getContainerId = &fakeGetContainer;
        foundWaypoint() = 0;
        assignCount() = 0;
        fakeContainer() = NetworkId::cms_invalid;

        ClientMissionObjectTemplate *mt = new ClientMissionObjectTemplate("object/mission/shared_mission_object.iff");
        ClientMissionObject *a = dynamic_cast<ClientMissionObject *>(mt->createObject());
        ClientMissionObject *b = dynamic_cast<ClientMissionObject *>(mt->createObject());
        ClientObjectTemplate *plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        IntangibleObject *intangible = new IntangibleObject(plain);
        MessageDispatch::Callback cb;
        MissionSink sink;
        cb.connect(sink, &MissionSink::onLeft, static_cast<ClientMissionObject::Messages::LeftMissionBag *>(0));

        // the visible waypoint (colour != invisible) of mission a, delivered through a baseline
        Archive::ByteStream s;
        const size_t base = basePackageCount(*intangible, ClientObject::PI_shared, s);
        // a registered waypoint (id 9000) of colour blue arrives with the waypoint variable (index base + 11)
        Waypoint blue(NetworkId(9000));
        blue.setColor(Waypoint::Blue);
        Archive::ByteStream d;
        Archive::put(d, static_cast<uint16_t>(1));
        Archive::put(d, static_cast<uint16_t>(base + 11));
        Archive::put(d, blue);
        Archive::ReadIterator dit = d.begin();
        a->applyDeltas(ClientObject::PI_shared, dit);
        CHECK_EQ(a->getWaypoint().getColor(), static_cast<unsigned char>(Waypoint::Blue));
        CHECK(a->getWaypoint().getNetworkId() == NetworkId(9000));

        // (1) the player is not set up yet (no mission bag): the move is deferred and nothing is created
        wf().bag = NetworkId::cms_invalid;
        a->containedByModified(NetworkId(100), NetworkId(200), false);
        CHECK_EQ(wf().created, 0);
        // (2) the player is set up: the deferred processing runs movedFromMissionBag for the missions whose container is not the bag
        wf().bag = NetworkId(100);
        ClientMissionObject::applyDeferredMissionObjectProcessing();
        CHECK_EQ(wf().created, 1);
        CHECK_EQ(wf().added, 1);
        CHECK_EQ(sink.left, 1);
        CHECK(a->getLocalWaypoint() == wf().lastCreated);
        // the deferred map was cleared: a second run does nothing
        const int created = wf().created;
        ClientMissionObject::applyDeferredMissionObjectProcessing();
        CHECK_EQ(wf().created, created);

        // (3) with the bag known: leaving the bag (old == bag, new != bag) moves the mission out; entering it (old != bag) does not
        b->containedByModified(NetworkId(300), NetworkId(100), false);
        CHECK_EQ(sink.left, 1);   // b's own waypoint is invisible: movedFromMissionBag only updates the name
        CHECK_EQ(wf().created, 1);
        b->containedByModified(NetworkId(100), NetworkId(100), false);
        CHECK_EQ(sink.left, 1);

        // (3b) the waypoint variable changes: the waypoint object that is registered for the old id is assigned the new value
        {
            wf().bag = NetworkId(100);
            ClientWaypointObject *registered = new ClientWaypointObject(wf().tmpl);
            foundWaypoint() = registered;
            Waypoint green(NetworkId(9001));
            green.setColor(Waypoint::Green);
            Archive::ByteStream w;
            Archive::put(w, static_cast<uint16_t>(1));
            Archive::put(w, static_cast<uint16_t>(base + 11));
            Archive::put(w, green);
            Archive::ReadIterator wit = w.begin();
            b->applyDeltas(ClientObject::PI_shared, wit);
            CHECK_EQ(assignCount(), 1);
            foundWaypoint() = 0;
            delete registered;
        }
        // (3c) no waypoint object for the old id; the mission is outside the mission bag: a client only waypoint is created and added to the mission; a previous
        // local waypoint is deleted first
        {
            const int createdBefore = wf().created, destroyedNow = wf().destroyed;
            fakeContainer() = NetworkId(555);   // the mission sits in some other container
            Waypoint red(NetworkId(9002));
            red.setColor(Waypoint::Orange);
            Archive::ByteStream w;
            Archive::put(w, static_cast<uint16_t>(1));
            Archive::put(w, static_cast<uint16_t>(base + 11));
            Archive::put(w, red);
            Archive::ReadIterator wit = w.begin();
            b->applyDeltas(ClientObject::PI_shared, wit);
            CHECK_EQ(wf().created, createdBefore + 1);
            CHECK(b->getLocalWaypoint() == wf().lastCreated);
            CHECK_EQ(wf().destroyed, destroyedNow);   // there was no local waypoint before
            // again: the previous local waypoint is destroyed, the new one stored
            ClientWaypointObject *previous = b->getLocalWaypoint();
            (void)previous;
            Waypoint yellow(NetworkId(9003));
            yellow.setColor(Waypoint::Yellow);
            Archive::ByteStream w2;
            Archive::put(w2, static_cast<uint16_t>(1));
            Archive::put(w2, static_cast<uint16_t>(base + 11));
            Archive::put(w2, yellow);
            Archive::ReadIterator wit2 = w2.begin();
            b->applyDeltas(ClientObject::PI_shared, wit2);
            CHECK_EQ(wf().destroyed, destroyedNow + 1);
            CHECK_EQ(wf().created, createdBefore + 2);
            CHECK(b->getLocalWaypoint() == wf().lastCreated);
            // adding to the mission fails: the new waypoint is deleted and the local waypoint is cleared (no use after free here)
            wf().addOk = false;
            Waypoint violet(NetworkId(9004));
            violet.setColor(Waypoint::Purple);
            Archive::ByteStream w3;
            Archive::put(w3, static_cast<uint16_t>(1));
            Archive::put(w3, static_cast<uint16_t>(base + 11));
            Archive::put(w3, violet);
            Archive::ReadIterator wit3 = w3.begin();
            b->applyDeltas(ClientObject::PI_shared, wit3);
            CHECK(b->getLocalWaypoint() == 0);
            wf().addOk = true;
            // contained by nothing (container invalid / NULL): NULL != bag object, so the client only waypoint is created as well
            {
                const int createdNull = wf().created;
                fakeContainer() = NetworkId::cms_invalid;
                Waypoint none(NetworkId(9006));
                none.setColor(Waypoint::Blue);
                Archive::ByteStream w5;
                Archive::put(w5, static_cast<uint16_t>(1));
                Archive::put(w5, static_cast<uint16_t>(base + 11));
                Archive::put(w5, none);
                Archive::ReadIterator wit5 = w5.begin();
                b->applyDeltas(ClientObject::PI_shared, wit5);
                CHECK_EQ(wf().created, createdNull + 1);
                CHECK(b->getLocalWaypoint() == wf().lastCreated);
            }
            fakeContainer() = wf().bag;   // inside the mission bag: nothing is created
            const int createdNow = wf().created;
            Waypoint white(NetworkId(9005));
            white.setColor(Waypoint::White);
            Archive::ByteStream w4;
            Archive::put(w4, static_cast<uint16_t>(1));
            Archive::put(w4, static_cast<uint16_t>(base + 11));
            Archive::put(w4, white);
            Archive::ReadIterator wit4 = w4.begin();
            b->applyDeltas(ClientObject::PI_shared, wit4);
            CHECK_EQ(wf().created, createdNow);
        }

        // (4) the local waypoint is destroyed with the mission
        const int destroyedBefore = wf().destroyed;
        CHECK(a->getLocalWaypoint() != 0);
        delete a;
        CHECK_EQ(wf().destroyed, destroyedBefore + 1);
        delete b;
        delete intangible;
        delete plain;
        delete mt;
        delete wf().tmpl;
        wf().tmpl = 0;
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    installLocalization();
    testFactoryAndLayout();
    testGroupBaselinesAndDeltas();
    testMembersInShipsOrdering();
    testGuild();
    testMission();
    testMissionBag();
    std::printf("object_social_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
