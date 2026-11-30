// w11_02_unit_test -- ContainerInterface, CuiInventoryManager equip / unequip / pickup / drop, CuiDragManager,
// GameObjectTypes::doesPowerupApply and the containment loop (UpdateContainmentMessage -> ClientObject::updateContainment ->
// the item sits in the slot) on real ClientObjects with real SlottedContainer / VolumeContainer properties.  Every expectation is derived by hand,
// never from the code under test.  No assets: the slot ids come from an in-memory slot_definitions.iff.
#include "TestHarness.h"

#include "CachedNetworkId.h"
#include "ConfigSharedObject.h"
#include "CellProperty.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "ClientWeaponObjectTemplate.h"
#include "ContainedByProperty.h"
#include "ContainerInterface.h"
#include "Container.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CuiDragInfo.h"
#include "CuiDragManager.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "SharedObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"

// the game object type of a test template: the parameter is private in SharedObjectTemplate (an explicit instantiation is allowed to name it)
template <typename Tag, typename Tag::type Member> struct PrivateAccess { friend typename Tag::type privateMember(Tag) { return Member; } };
struct GameObjectTypeTag { typedef IntegerParam SharedObjectTemplate::*type; friend type privateMember(GameObjectTypeTag); };
template struct PrivateAccess<GameObjectTypeTag, &SharedObjectTemplate::m_gameObjectType>;
// the socket destinations of a test template (private in SharedTangibleObjectTemplate, same idiom)
struct SocketDestinationsTag { typedef std::vector<std::unique_ptr<IntegerParam> > SharedTangibleObjectTemplate::*type; friend type privateMember(SocketDestinationsTag); };
template struct PrivateAccess<SocketDestinationsTag, &SharedTangibleObjectTemplate::m_socketDestinations>;
struct SocketDestinationsLoadedTag { typedef bool SharedTangibleObjectTemplate::*type; friend type privateMember(SocketDestinationsLoadedTag); };
template struct PrivateAccess<SocketDestinationsLoadedTag, &SharedTangibleObjectTemplate::m_socketDestinationsLoaded>;

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------- slot definitions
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

    void addSlot(std::string &data, const char *name, const char *hardpoint = "")
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- hooks
    struct Command
    {
        uint32_t crc;
        int64_t target;
        std::string params;
    };
    std::vector<Command> g_commands;
    Object *g_player = nullptr;
    bool g_singlePlayer = true;
    int g_warnings = 0;

    class CountingNotification : public ObjectNotification
    {
    public:
        virtual void addToWorld(Object &) const {}
    };

    void countingSink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_warning)
            ++g_warnings;
        else if (flags == FoundationDebug::RF_fatal)
            std::printf("FATAL: %s\n", text);
        if (std::getenv("W1102_WARN") && flags == FoundationDebug::RF_warning)
            std::printf("WARNING: %s", text);
    }

    // the bindings SetupClientGame makes for the sharedObject classes
    void containedBySetNetworkId(ContainedByProperty *p, const NetworkId &id, bool local) { p->setContainedBy(id, local); }
    void slottedAddArrangement(Property *p, const ArrangementDescriptor::SlotIdVector &a) { if (p) static_cast<SlottedContainmentProperty *>(p)->addArrangement(a); }
    int slottedGetCurrent(const Property *p) { return p ? static_cast<const SlottedContainmentProperty *>(p)->getCurrentArrangement() : -1; }
    void slottedSetCurrent(Property *p, int arrangement, bool local) { if (p) static_cast<SlottedContainmentProperty *>(p)->setCurrentArrangement(arrangement, local); }
    int volumeGet(const Property *p) { return p ? static_cast<const VolumeContainmentProperty *>(p)->getVolume() : 0; }
    void volumeSet(Property *p, int v) { if (p) static_cast<VolumeContainmentProperty *>(p)->setVolume(v); }
    void recalc(Property *p) { static_cast<VolumeContainer *>(p)->recalculateVolume(); }
    void containerRemove(Property *c, ClientObject &item) { static_cast<Container *>(c)->internalItemRemoved(item); }
    void containerAdd(Property *c, ClientObject &item) { static_cast<Container *>(c)->depersistContents(item); }
    bool containerExposes(Property *c, ClientObject &item) { return static_cast<Container *>(c)->isContentItemExposedWith(item); }
    void cellAdd(Property *c, ClientObject &item) { static_cast<Container *>(c)->depersistContents(item); }
    void slottedAdd(Property *c, ClientObject &item, int arrangement) { static_cast<SlottedContainer *>(c)->depersistSlotContents(item, arrangement); }
    void slottedChange(Property *c, ClientObject &item, int o, int n) { static_cast<SlottedContainer *>(c)->updateArrangement(item, o, n); }
    Object *byId(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
    Object *thePlayer() { return g_player; }
    bool singlePlayer() { return g_singlePlayer; }
    void recordCommand(uint32_t crc, const NetworkId &target, const Unicode::String &params)
    {
        Command c;
        c.crc = crc;
        c.target = target.getValue();
        c.params = Unicode::wideToNarrow(params);
        g_commands.push_back(c);
    }

    void installHooks()
    {
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::Hooks &h = ClientObjectExternals::hooks();
        h.getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        h.getObjectById = &byId;
        h.getPlayer = &thePlayer;
        h.getSinglePlayer = &singlePlayer;
        // the property factories stay on their defaults (the objects of this test get their properties from the helpers below)
        h.containedBySetNetworkId = &containedBySetNetworkId;
        h.slottedContainmentAddArrangement = &slottedAddArrangement;
        h.slottedContainmentGetCurrentArrangement = &slottedGetCurrent;
        h.slottedContainmentSetCurrentArrangement = &slottedSetCurrent;
        h.volumeContainmentGetVolume = &volumeGet;
        h.volumeContainmentSetVolume = &volumeSet;
        h.volumeContainerRecalculate = &recalc;
        h.containerRemoveItem = &containerRemove;
        h.containerAddItem = &containerAdd;
        h.containerExposesItem = &containerExposes;
        h.cellAddItem = &cellAdd;
        h.slottedContainerAddItem = &slottedAdd;
        h.slottedContainerChangeArrangement = &slottedChange;
        h.enqueueCommand = &recordCommand;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the CuiManagersHost
    class TestHost : public CuiManagersHost
    {
    public:
        TestHost() : creature(nullptr), terrainValid(false), terrainHeight(0.0f) {}
        virtual ClientObject *findClientObject(const NetworkId &id)
        {
            Object *const o = NetworkIdManager::getObjectById(id);
            return o ? o->asClientObject() : nullptr;
        }
        virtual const Object *getContainedBy(const Object *obj)
        {
            const ContainedByProperty *p = obj ? obj->getContainedByProperty() : nullptr;
            return p ? p->getContainedBy() : nullptr;
        }
        virtual const Object *getPlayerCreatureObject() { return creature; }
        virtual Object *getPlayerCreatureMutable() { return creature; }
        virtual const Object *getCreatureInventory(const Object *c)
        {
            const ClientObject *const client = c ? c->asClientObject() : nullptr;
            const CreatureObject *const creo = client ? client->asCreatureObject() : nullptr;
            return creo ? creo->getInventory() : nullptr;
        }
        virtual bool getTerrainHeight(const Vector &, float &height)
        {
            height = terrainHeight;
            return terrainValid;
        }
        virtual uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params)
        {
            recordCommand(hash, target, params);
            return 1;
        }
        virtual bool isOfflineMode() { return g_singlePlayer; }
        Object *creature;
        bool terrainValid;
        float terrainHeight;
    };
    TestHost s_host;

    // ---------------------------------------------------------------------------------------------------------------------------------- objects
    int64_t g_nextId = 1000;

    ClientObjectTemplate *makeTemplate(int gameObjectType = 0)
    {
        ClientObjectTemplate *t = new ClientObjectTemplate("object/test/shared_unit.iff");
        if (gameObjectType)
            (t->*privateMember(GameObjectTypeTag())).setValue(gameObjectType);
        return t;
    }

    ClientTangibleObjectTemplate *makeTangibleTemplate(int gameObjectType = 0)
    {
        ClientTangibleObjectTemplate *t = new ClientTangibleObjectTemplate("object/tangible/test/shared_unit.iff");
        if (gameObjectType)
            (t->*privateMember(GameObjectTypeTag())).setValue(gameObjectType);
        return t;
    }

    // the slot arrangements of an item: the ClientObject constructor already adds the (empty) slotted containment property, the arrangements go into it
    void setArrangements(ClientObject &o, const std::vector<std::vector<const char *> > &arrangements)
    {
        if (arrangements.empty())
            return;
        SlottedContainmentProperty *scp = ContainerInterface::getSlottedContainmentProperty(static_cast<Object &>(o));
        const bool fresh = scp == nullptr;
        if (fresh)
            scp = new SlottedContainmentProperty(o);
        for (size_t a = 0; a < arrangements.size(); ++a)
        {
            SlottedContainmentProperty::SlotArrangement arrangement;
            for (size_t i = 0; i < arrangements[a].size(); ++i)
                arrangement.push_back(SlotIdManager::findSlotId(std::string(arrangements[a][i])));
            scp->addArrangement(arrangement);
        }
        if (fresh)
            o.addProperty(*scp);
    }

    // an item: contained-by, a volume containment of `volume` and the given slot arrangements
    ClientObject *makeItem(const std::vector<std::vector<const char *> > &arrangements, int volume = 1, int gameObjectType = 0, bool tangible = false)
    {
        ClientObject *o = tangible ? static_cast<ClientObject *>(new TangibleObject(makeTangibleTemplate(gameObjectType))) : new ClientObject(makeTemplate(gameObjectType));
        o->setNetworkId(NetworkId(g_nextId++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        if (VolumeContainmentProperty *const existing = ContainerInterface::getVolumeContainmentProperty(*o))
            existing->setVolume(volume);
        else
            o->addProperty(*new VolumeContainmentProperty(*o, volume));
        setArrangements(*o, arrangements);
        o->setAppearance(new NoRenderAppearance(nullptr));
        return o;
    }

    VolumeContainer *addVolume(ClientObject &owner, int capacity)
    {
        VolumeContainer *vc = new VolumeContainer(owner, capacity);
        owner.addProperty(*vc);
        return vc;
    }

    // a holder with a slotted container of the given slots
    SlottedContainer *addSlots(Object &owner, const std::vector<const char *> &names)
    {
        std::vector<SlotId> ids;
        for (size_t i = 0; i < names.size(); ++i)
            ids.push_back(SlotIdManager::findSlotId(std::string(names[i])));
        SlottedContainer *sc = new SlottedContainer(owner, ids);
        owner.addProperty(*sc);
        return sc;
    }

    ClientObject *makeHolder()
    {
        ClientObject *o = new ClientObject(makeTemplate());
        o->setNetworkId(NetworkId(g_nextId++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        o->setAppearance(new NoRenderAppearance(nullptr));
        return o;
    }

    std::vector<std::vector<const char *> > arr(const char *a, const char *b = nullptr, const char *c = nullptr)
    {
        std::vector<std::vector<const char *> > v;
        if (a) { v.push_back(std::vector<const char *>(1, a)); }
        if (b) { v.push_back(std::vector<const char *>(1, b)); }
        if (c) { v.push_back(std::vector<const char *>(1, c)); }
        return v;
    }

    int64_t idIn(SlottedContainer &sc, const char *slot)
    {
        Container::ContainerErrorCode e = Container::CEC_Success;
        return sc.getObjectInSlot(SlotIdManager::findSlotId(std::string(slot)), e).getNetworkId().getValue();
    }

    int64_t parentOf(ClientObject &o)
    {
        const ContainedByProperty *p = o.getContainedByProperty();
        return p ? p->getContainedByNetworkId().getValue() : -1;
    }

    uint32_t crc(const char *name) { return Crc::normalizeAndCalculate(name); }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Random::install(1);   // CreatureObject draws random values when it is created
        ConfigSharedObject::installDefaults();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        FoundationDebug::setStrict(false);
        FoundationDebug::setReportSink(&countingSink);
        std::string slots;
        const char *names[] = { "inventory", "hold_r", "hold_l", "chest2", "hat", "hp_hold_l", "rider" };   // the last two are looked up by CreatureObject::install
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            addSlot(slots, names[i], std::strcmp(names[i], "hold_r") == 0 ? "hold_r" : std::strcmp(names[i], "hp_hold_l") == 0 ? "hold_l" : "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        installHooks();
        CreatureBuildingInstall::installCreatureBuilding();
        CuiManagersHost::setHost(&s_host);
    }

    // ================================================================================================================================ ContainerInterface offline
    void testOfflineTransfers()
    {
        std::printf("-- ContainerInterface: offline transfers\n");
        g_singlePlayer = true;
        g_player = nullptr;

        // volume -> volume: the item leaves A, joins B, the transfer flag is cleared
        ClientObject *a = makeHolder(); addVolume(*a, 100);
        ClientObject *b = makeHolder(); addVolume(*b, 100);
        ClientObject *item = makeItem(arr(nullptr), 3);
        CHECK(ContainerInterface::transferItemToVolumeContainer(*a, *item));
        CHECK_EQ(parentOf(*item), a->getNetworkId().getValue());
        CHECK_EQ(ContainerInterface::getVolumeContainer(*static_cast<Object *>(a))->getNumberOfItems(), 1);
        CHECK(ContainerInterface::canTransferTo(*b, *item));
        CHECK(ContainerInterface::transferItemToVolumeContainer(*b, *item));
        CHECK_EQ(parentOf(*item), b->getNetworkId().getValue());
        CHECK_EQ(ContainerInterface::getVolumeContainer(*static_cast<Object *>(a))->getNumberOfItems(), 0);
        CHECK_EQ(ContainerInterface::getVolumeContainer(*static_cast<Object *>(b))->getNumberOfItems(), 1);
        CHECK(!item->getTransferInProgress());
        CHECK_EQ(ContainerInterface::getVolumeContainer(*static_cast<Object *>(b))->getCurrentVolume(), 3);

        // a destination without room: mayAdd answers CEC_Full, nothing moves (mayAdd runs before the source is touched)
        ClientObject *tiny = makeHolder(); addVolume(*tiny, 2);
        CHECK(!ContainerInterface::canTransferTo(*tiny, *item));
        CHECK(!ContainerInterface::transferItemToVolumeContainer(*tiny, *item));
        CHECK_EQ(parentOf(*item), b->getNetworkId().getValue());

        // a destination that is not a volume container warns and fails
        const int warnings = g_warnings;
        ClientObject *plain = makeHolder();
        CHECK(!ContainerInterface::canTransferTo(*plain, *item));
        CHECK(!ContainerInterface::transferItemToVolumeContainer(*plain, *item));
        CHECK(g_warnings > warnings);

        // slotted: arrangement 1 = hold_l
        ClientObject *holder = makeHolder();
        SlottedContainer *sc = addSlots(*holder, std::vector<const char *>{ "hold_r", "hold_l", "inventory" });
        ClientObject *sword = makeItem(arr("hold_r", "hold_l"));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*holder, *sword, 1));
        CHECK_EQ(idIn(*sc, "hold_l"), sword->getNetworkId().getValue());
        CHECK_EQ(idIn(*sc, "hold_r"), static_cast<int64_t>(0));
        CHECK_EQ(parentOf(*sword), holder->getNetworkId().getValue());
        CHECK_EQ(ContainerInterface::getSlottedContainmentProperty(*static_cast<Object *>(sword))->getCurrentArrangement(), 1);
        // the same slot again: occupied, so mayAdd fails and the second item stays where it was
        ClientObject *sword2 = makeItem(arr("hold_r", "hold_l"));
        CHECK(!ContainerInterface::transferItemToSlottedContainer(*holder, *sword2, 1));
        CHECK_EQ(parentOf(*sword2), static_cast<int64_t>(0));
        // a negative arrangement is refused with a warning before anything is looked at
        const int before = g_warnings;
        CHECK(!ContainerInterface::transferItemToSlottedContainer(*holder, *sword2, -1));
        CHECK(g_warnings > before);
        // the free slot works, and moving the item from a slot back into a volume container frees the slot
        CHECK(ContainerInterface::transferItemToSlottedContainer(*holder, *sword2, 0));
        CHECK_EQ(idIn(*sc, "hold_r"), sword2->getNetworkId().getValue());
        CHECK(ContainerInterface::transferItemToVolumeContainer(*a, *sword));
        CHECK_EQ(idIn(*sc, "hold_l"), static_cast<int64_t>(0));
        CHECK_EQ(parentOf(*sword), a->getNetworkId().getValue());

        // transferItemToUnknownContainer offline: volume first, then slotted, else false
        CHECK(ContainerInterface::transferItemToUnknownContainer(*b, *sword, -1, Transform::identity));
        CHECK_EQ(parentOf(*sword), b->getNetworkId().getValue());
        CHECK(ContainerInterface::transferItemToUnknownContainer(*holder, *sword, 1, Transform::identity));
        CHECK_EQ(idIn(*sc, "hold_l"), sword->getNetworkId().getValue());
        CHECK(!ContainerInterface::transferItemToUnknownContainer(*plain, *sword, 0, Transform::identity));

        // the world: out of the container, added to the world, placed at the transform
        Transform where;
        where.setPosition_p(Vector(1.5f, 2.0f, -3.0f));
        CHECK(ContainerInterface::transferItemToWorld(*sword, where));
        CHECK_EQ(parentOf(*sword), static_cast<int64_t>(0));
        CHECK_EQ(idIn(*sc, "hold_l"), static_cast<int64_t>(0));
        CHECK(sword->isInWorld());
        CHECK(sword->getTransform_o2p().getPosition_p().x == 1.5f && sword->getTransform_o2p().getPosition_p().y == 2.0f && sword->getTransform_o2p().getPosition_p().z == -3.0f);
        CHECK(!sword->getTransferInProgress());

        // sharedTransferBegin / handleTransferSource
        Container *source = reinterpret_cast<Container *>(1);
        CHECK(ContainerInterface::sharedTransferBegin(*sword, &source));
        CHECK(source == nullptr);                                   // in the world: no source, success
        CHECK(ContainerInterface::handleTransferSource(nullptr, *sword));
        CHECK(ContainerInterface::sharedTransferBegin(*sword2, &source));
        CHECK(source == static_cast<Container *>(sc));

        // the accessors
        CHECK(ContainerInterface::getContainer(static_cast<const Object &>(*holder)) == static_cast<const Container *>(sc));
        CHECK(ContainerInterface::getContainer(static_cast<const Object &>(*a)) == static_cast<const Container *>(ContainerInterface::getVolumeContainer(*static_cast<Object *>(a))));
        CHECK(ContainerInterface::getContainer(static_cast<const Object &>(*plain)) == nullptr);
        CHECK(ContainerInterface::getContainedByObject(*static_cast<Object *>(sword2)) == static_cast<Object *>(holder));
        CHECK(ContainerInterface::getFirstParentInWorld(*static_cast<Object *>(sword2)) == static_cast<Object *>(holder));   // nothing up the chain is in the world: the top of the chain
    }

    // ================================================================================================================================ ContainerInterface online
    void testOnlineTransfers()
    {
        std::printf("-- ContainerInterface: online transfers send commands\n");
        ClientObject *player = makeHolder();
        SlottedContainer *sc = addSlots(*player, std::vector<const char *>{ "hold_r", "hold_l", "inventory", "chest2" });
        ClientObject *bag = makeHolder(); addVolume(*bag, 100);
        ClientObject *sword = makeItem(arr("hold_r", "hold_l"));
        ClientObject *armor = makeItem(arr("chest2"), 1, 0x101);
        ClientObject *shirt = makeItem(arr("chest2"), 1, 0);
        g_player = player;
        g_singlePlayer = false;

        // to a volume container: "transferItemMisc", target = the item, params " <destination> -1 x y z" with %f, nothing moves locally
        g_commands.clear();
        CHECK(ContainerInterface::transferItemToVolumeContainer(*bag, *sword));
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemMisc"));
            CHECK_EQ(g_commands[0].target, sword->getNetworkId().getValue());
            CHECK(g_commands[0].params == " " + std::to_string(bag->getNetworkId().getValue()) + " -1 0.000000 0.000000 0.000000");
        }
        CHECK_EQ(parentOf(*sword), static_cast<int64_t>(0));

        // onto the player: a hand slot in the arrangement -> weapon; an armor type -> armor; anything else misc
        g_commands.clear();
        CHECK(ContainerInterface::transferItemToSlottedContainer(*player, *sword, 0));          // hold_r
        CHECK(ContainerInterface::transferItemToSlottedContainer(*player, *sword, 1));          // hold_l
        CHECK(ContainerInterface::transferItemToSlottedContainer(*player, *armor, 0));          // chest2, armor type 0x101
        CHECK(ContainerInterface::transferItemToSlottedContainer(*player, *shirt, 0));          // chest2, type 0
        CHECK_EQ(g_commands.size(), static_cast<size_t>(4));
        if (g_commands.size() == 4)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemWeapon"));
            CHECK_EQ(g_commands[1].crc, crc("transferItemWeapon"));
            CHECK_EQ(g_commands[2].crc, crc("transferItemArmor"));
            CHECK_EQ(g_commands[3].crc, crc("transferItemMisc"));
            CHECK_EQ(g_commands[2].target, armor->getNetworkId().getValue());
            CHECK(g_commands[0].params == " " + std::to_string(player->getNetworkId().getValue()) + " 0 0.000000 0.000000 0.000000");
            CHECK(g_commands[1].params == " " + std::to_string(player->getNetworkId().getValue()) + " 1 0.000000 0.000000 0.000000");
        }
        CHECK_EQ(idIn(*sc, "hold_r"), static_cast<int64_t>(0));                                  // the server has not answered yet

        // a destination that is not the player never sends the weapon / armor commands (tests the destination only)
        g_commands.clear();
        ClientObject *other = makeHolder();
        addSlots(*other, std::vector<const char *>{ "hold_r", "chest2" });
        CHECK(ContainerInterface::transferItemToSlottedContainer(*other, *sword, 0));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*other, *armor, 0));
        CHECK_EQ(g_commands.size(), static_cast<size_t>(2));
        if (g_commands.size() == 2)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemMisc"));
            CHECK_EQ(g_commands[1].crc, crc("transferItemMisc"));
        }

        // the world: the invalid id, -1 and the position
        g_commands.clear();
        Transform where;
        where.setPosition_p(Vector(1.5f, 2.0f, -3.0f));
        CHECK(ContainerInterface::transferItemToWorld(*sword, where));
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemMisc"));
            CHECK(g_commands[0].params == " 0 -1 1.500000 2.000000 -3.000000");
        }
        // a cell destination carries the transform too
        g_commands.clear();
        CHECK(ContainerInterface::transferItemToCell(*bag, *sword, where));
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
            CHECK(g_commands[0].params == " " + std::to_string(bag->getNetworkId().getValue()) + " -1 1.500000 2.000000 -3.000000");

        // no player (or a single player game): the online branch is not taken
        g_player = nullptr;
        g_commands.clear();
        CHECK(ContainerInterface::transferItemToVolumeContainer(*bag, *sword));
        CHECK(g_commands.empty());
        CHECK_EQ(parentOf(*sword), bag->getNetworkId().getValue());
        g_singlePlayer = true;
    }

    // ================================================================================================================================ CuiInventoryManager equip / unequip
    struct Avatar
    {
        ClientObject *holder;
        SlottedContainer *slots;
        ClientObject *inventory;
    };

    Avatar makeAvatar()
    {
        Avatar av;
        av.holder = makeHolder();
        av.slots = addSlots(*av.holder, std::vector<const char *>{ "inventory", "hold_r", "hold_l", "chest2", "hat" });
        av.inventory = makeHolder();
        addVolume(*av.inventory, 100);
        SlottedContainer::ContainerErrorCode e = Container::CEC_Success;
        (void)e;
        return av;
    }

    void putInventory(Avatar &av)
    {
        // the inventory object sits in the "inventory" slot (an arrangement with that slot)
        setArrangements(*av.inventory, arr("inventory"));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*av.holder, *av.inventory, 0));
    }

    void testEquipUnequipOffline()
    {
        std::printf("-- CuiInventoryManager: equip / unequip offline\n");
        g_singlePlayer = true;
        g_player = nullptr;
        Avatar av = makeAvatar();
        putInventory(av);
        VolumeContainer *invVol = ContainerInterface::getVolumeContainer(*static_cast<Object *>(av.inventory));
        CHECK_EQ(idIn(*av.slots, "inventory"), av.inventory->getNetworkId().getValue());

        // equipItem picks the least occupied arrangement: hold_r holds a blocker (occupancy 1), hold_l is free (0)
        ClientObject *blocker = makeItem(arr("hold_r"));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*av.holder, *blocker, 0));
        ClientObject *pistol = makeItem(arr("hold_r", "hold_l"));
        CHECK(CuiInventoryManager::equipItem(*pistol, *av.holder));
        CHECK_EQ(idIn(*av.slots, "hold_l"), pistol->getNetworkId().getValue());
        CHECK_EQ(idIn(*av.slots, "hold_r"), blocker->getNetworkId().getValue());
        CHECK_EQ(invVol->getNumberOfItems(), 0);

        // both hands taken: the arrangement with the fewest occupants (a tie between equally occupied single slot arrangements keeps the first) -- hold_r; the blocker goes
        // to the inventory and the call answers true
        ClientObject *rifle = makeItem(arr("hold_r", "hold_l"));
        CHECK(CuiInventoryManager::equipItem(*rifle, *av.holder));
        CHECK_EQ(idIn(*av.slots, "hold_r"), rifle->getNetworkId().getValue());
        CHECK_EQ(parentOf(*blocker), av.inventory->getNetworkId().getValue());
        CHECK_EQ(invVol->getNumberOfItems(), 1);
        CHECK_EQ(idIn(*av.slots, "hold_l"), pistol->getNetworkId().getValue());

        // equipItem with an explicit arrangement displaces whatever sits in the slots of that arrangement
        ClientObject *carbine = makeItem(arr("hold_r", "hold_l"));
        CHECK(CuiInventoryManager::equipItem(*carbine, *av.holder, 1));       // hold_l: pistol out
        CHECK_EQ(idIn(*av.slots, "hold_l"), carbine->getNetworkId().getValue());
        CHECK_EQ(parentOf(*pistol), av.inventory->getNetworkId().getValue());

        // unequipItem moves the item into the inventory slot object
        CHECK(CuiInventoryManager::unequipItem(*rifle, *av.holder));
        CHECK_EQ(idIn(*av.slots, "hold_r"), static_cast<int64_t>(0));
        CHECK_EQ(parentOf(*rifle), av.inventory->getNetworkId().getValue());

        // an item that fits nowhere
        ClientObject *junk = makeItem(arr(nullptr));
        CHECK(!CuiInventoryManager::equipItem(*junk, *av.holder));

        // no inventory in the slot: unequip answers false without a warning
        Avatar bare = makeAvatar();
        ClientObject *hat = makeItem(arr("hat"));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*bare.holder, *hat, 0));
        const int warnings = g_warnings;
        CHECK(!CuiInventoryManager::unequipItem(*hat, *bare.holder));
        CHECK_EQ(g_warnings, warnings);
        CHECK_EQ(idIn(*bare.slots, "hat"), hat->getNetworkId().getValue());

        // no inventory object: what blocks the arrangement is dropped into the world (transferItemToWorld at the creature's transform), then the item is equipped
        {
            Avatar bare2 = makeAvatar();
            ClientObject *old = makeItem(arr("hold_r"));
            CHECK(ContainerInterface::transferItemToSlottedContainer(*bare2.holder, *old, 0));
            Transform at;
            at.setPosition_p(Vector(5.0f, 6.0f, 7.0f));
            bare2.holder->setTransform_o2p(at);
            ClientObject *fresh = makeItem(arr("hold_r"));
            CHECK(CuiInventoryManager::equipItem(*fresh, *bare2.holder, 0));
            CHECK_EQ(idIn(*bare2.slots, "hold_r"), fresh->getNetworkId().getValue());
            CHECK_EQ(parentOf(*old), static_cast<int64_t>(0));
            CHECK(old->isInWorld());
            const Vector where = old->getTransform_o2p().getPosition_p();
            CHECK(where.x == 5.0f && where.y == 6.0f && where.z == 7.0f);
        }

        // a full inventory: the transfer fails and the warning of is logged
        Avatar full = makeAvatar();
        full.inventory->getProperty(VolumeContainer::getClassPropertyId());
        putInventory(full);
        ClientObject *cap = makeItem(arr("hat"), 5);
        CHECK(ContainerInterface::transferItemToSlottedContainer(*full.holder, *cap, 0));
        ContainerInterface::getVolumeContainer(*static_cast<Object *>(full.inventory))->debugDoNotUseSetCapacity(2);
        const int before = g_warnings;
        CHECK(!CuiInventoryManager::unequipItem(*cap, *full.holder));
        CHECK(g_warnings > before);
        CHECK_EQ(idIn(*full.slots, "hat"), cap->getNetworkId().getValue());
    }

    void testEquipOnline()
    {
        std::printf("-- CuiInventoryManager: equip online = the command queue (displaced objects first)\n");
        g_singlePlayer = true;
        g_player = nullptr;
        Avatar av = makeAvatar();
        putInventory(av);
        ClientObject *blocker = makeItem(arr("hold_r"));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*av.holder, *blocker, 0));
        g_player = av.holder;
        g_singlePlayer = false;
        g_commands.clear();

        ClientObject *pistol = makeItem(arr("hold_r"));
        CHECK(CuiInventoryManager::equipItem(*pistol, *av.holder, 0));
        // the blocker goes to the inventory object (misc), then the pistol is equipped (hold_r -> weapon)
        CHECK_EQ(g_commands.size(), static_cast<size_t>(2));
        if (g_commands.size() == 2)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemMisc"));
            CHECK_EQ(g_commands[0].target, blocker->getNetworkId().getValue());
            CHECK(g_commands[0].params == " " + std::to_string(av.inventory->getNetworkId().getValue()) + " -1 0.000000 0.000000 0.000000");
            CHECK_EQ(g_commands[1].crc, crc("transferItemWeapon"));
            CHECK_EQ(g_commands[1].target, pistol->getNetworkId().getValue());
            CHECK(g_commands[1].params == " " + std::to_string(av.holder->getNetworkId().getValue()) + " 0 0.000000 0.000000 0.000000");
        }
        // nothing moved until the server answers
        CHECK_EQ(idIn(*av.slots, "hold_r"), blocker->getNetworkId().getValue());

        // unequip: the volume transfer command to the inventory
        g_commands.clear();
        CHECK(CuiInventoryManager::unequipItem(*blocker, *av.holder));
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemMisc"));
            CHECK_EQ(g_commands[0].target, blocker->getNetworkId().getValue());
            CHECK(g_commands[0].params == " " + std::to_string(av.inventory->getNetworkId().getValue()) + " -1 0.000000 0.000000 0.000000");
        }

        // the server's reply (UpdateContainmentMessage -> ClientObject::updateContainment): the pistol lands in hold_r, the blocker leaves for the inventory
        blocker->updateContainment(av.inventory->getNetworkId(), -1);
        blocker->alter(0.0f);                                                  // the container change is applied by the object's alter
        CHECK_EQ(parentOf(*blocker), av.inventory->getNetworkId().getValue());
        CHECK_EQ(idIn(*av.slots, "hold_r"), static_cast<int64_t>(0));
        pistol->updateContainment(av.holder->getNetworkId(), 0);
        pistol->alter(0.0f);
        CHECK_EQ(parentOf(*pistol), av.holder->getNetworkId().getValue());
        CHECK_EQ(idIn(*av.slots, "hold_r"), pistol->getNetworkId().getValue());
        CHECK_EQ(ContainerInterface::getSlottedContainmentProperty(*static_cast<Object *>(pistol))->getCurrentArrangement(), 0);
        g_singlePlayer = true;
        g_player = nullptr;
    }

    // ================================================================================================================================ pickup / drop
    CreatureObject *makeCreature(ClientCreatureObjectTemplate *&t)
    {
        t = new ClientCreatureObjectTemplate("object/creature/test/shared_c.iff");
        CreatureObject *creature = dynamic_cast<CreatureObject *>(t->createObject());
        if (!creature)
            return nullptr;
        creature->setNetworkId(NetworkId(g_nextId++));
        if (!creature->getContainedByProperty())
            creature->addProperty(*new ContainedByProperty(*creature, nullptr));
        return creature;
    }

    void testPickupDrop()
    {
        std::printf("-- CuiInventoryManager: pickupObject / dropObject / equipObject / unequipObject\n");
        g_singlePlayer = true;
        g_player = nullptr;
        ClientCreatureObjectTemplate *ct = nullptr;
        CreatureObject *creature = makeCreature(ct);
        CHECK(creature != nullptr);
        if (!creature)
            return;
        SlottedContainer *slots = addSlots(*creature, std::vector<const char *>{ "inventory", "hold_r", "hold_l", "chest2", "hat" });
        ClientObject *inventory = makeHolder();
        addVolume(*inventory, 100);
        setArrangements(*inventory, arr("inventory"));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*creature, *inventory, 0));
        s_host.creature = creature;
        CHECK(creature->getInventory() == inventory);

        // pickup: a world object goes into the inventory; what the inventory already holds is left alone; an unknown id does nothing
        ClientObject *loot = makeItem(arr(nullptr), 2, 0, true);
        CuiInventoryManager::pickupObject(loot->getNetworkId());
        CHECK_EQ(parentOf(*loot), inventory->getNetworkId().getValue());
        g_commands.clear();
        CuiInventoryManager::pickupObject(loot->getNetworkId());
        CHECK_EQ(parentOf(*loot), inventory->getNetworkId().getValue());
        CuiInventoryManager::pickupObject(NetworkId(424242));
        CHECK(g_commands.empty());

        // equipObject: the tangible goes to the least occupied arrangement; unequipObject brings it back to the inventory
        ClientObject *hat = makeItem(arr("hat"), 1, 0, true);
        CuiInventoryManager::equipObject(hat->getNetworkId());
        CHECK_EQ(idIn(*slots, "hat"), hat->getNetworkId().getValue());
        CuiInventoryManager::unequipObject(hat->getNetworkId());
        CHECK_EQ(idIn(*slots, "hat"), static_cast<int64_t>(0));
        CHECK_EQ(parentOf(*hat), inventory->getNetworkId().getValue());
        // a plain ClientObject is not a TangibleObject: ignored
        ClientObject *plain = makeItem(arr("hat"));
        CuiInventoryManager::equipObject(plain->getNetworkId());
        CHECK_EQ(idIn(*slots, "hat"), static_cast<int64_t>(0));

        // drop: the player stands at (100, 7, -50) facing +z; the object lands one meter in front; the terrain height replaces the y
        creature->setPosition_p(Vector(100.0f, 7.0f, -50.0f));
        const Vector k = creature->getObjectFrameK_p();
        CuiInventoryManager::dropObject(loot->getNetworkId());
        CHECK_EQ(parentOf(*loot), static_cast<int64_t>(0));
        {
            const Vector p = loot->getTransform_o2p().getPosition_p();
            CHECK(p.x == 100.0f + k.x && p.y == 7.0f + k.y && p.z == -50.0f + k.z);
            CHECK(std::fabs(k.z - 1.0f) < 1e-6f);
        }
        s_host.terrainValid = true;
        s_host.terrainHeight = 12.5f;
        CuiInventoryManager::dropObject(hat->getNetworkId());
        CHECK_EQ(parentOf(*hat), static_cast<int64_t>(0));
        {
            const Vector p = hat->getTransform_o2p().getPosition_p();
            CHECK(p.x == 100.0f + k.x && p.z == -50.0f + k.z);
            CHECK(std::fabs(p.y - 12.5f) < 1e-4f);
        }
        s_host.terrainValid = false;
        // the object must be on the player: a world object is not dropped
        ClientObject *far = makeItem(arr(nullptr), 1, 0, true);
        g_commands.clear();
        CuiInventoryManager::dropObject(far->getNetworkId());
        CHECK_EQ(parentOf(*far), static_cast<int64_t>(0));
        CHECK(g_commands.empty());

        // online the pickup is a command, not a move
        g_player = creature;
        g_singlePlayer = false;
        ClientObject *bait = makeItem(arr(nullptr), 1, 0, true);
        g_commands.clear();
        CuiInventoryManager::pickupObject(bait->getNetworkId());
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemMisc"));
            CHECK_EQ(g_commands[0].target, bait->getNetworkId().getValue());
            CHECK(g_commands[0].params == " " + std::to_string(inventory->getNetworkId().getValue()) + " -1 0.000000 0.000000 0.000000");
        }
        CHECK_EQ(parentOf(*bait), static_cast<int64_t>(0));
        g_singlePlayer = true;
        g_player = nullptr;

        // dragging an item onto a creature that is not a player: /giveItem (target = the item, params = the creature); onto a player the drag starts a trade (not run here)
        ClientCreatureObjectTemplate *nt = nullptr;
        CreatureObject *npc = makeCreature(nt);
        if (npc)
        {
            ClientObject *gift = makeItem(arr(nullptr), 1, 0, true);
            g_singlePlayer = false;
            g_player = creature;
            g_commands.clear();
            CHECK(CuiDragManager::handleDrop(*gift, *npc, std::string()));
            CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
            if (g_commands.size() == 1)
            {
                CHECK_EQ(g_commands[0].crc, crc("giveItem"));
                CHECK_EQ(g_commands[0].target, gift->getNetworkId().getValue());
                CHECK(g_commands[0].params == std::to_string(npc->getNetworkId().getValue()));
            }
            g_singlePlayer = true;
            g_player = nullptr;
            delete npc;
            delete nt;
        }
        s_host.creature = nullptr;
        delete creature;
        delete ct;
    }

    // ================================================================================================================================ CuiDragManager
    void testDragManager()
    {
        std::printf("-- CuiDragManager: findTarget / handleDrop / isDropOk\n");
        g_singlePlayer = true;
        g_player = nullptr;
        ClientObject *src = makeItem(arr(nullptr), 1, 0x2005);

        // the same object, a creature, a volume container of the accepted types
        CuiDragManager::TargetInfo ti;
        CHECK(!CuiDragManager::findTarget(*src, *src, ti));
        ClientObject *chest = makeHolder(); addVolume(*chest, 100);
        ClientObject *chestObj = new ClientObject(makeTemplate(0x2005));
        chestObj->setNetworkId(NetworkId(g_nextId++));
        chestObj->addProperty(*new ContainedByProperty(*chestObj, nullptr));
        addVolume(*chestObj, 100);
        chestObj->setAppearance(new NoRenderAppearance(nullptr));
        CHECK(CuiDragManager::findTarget(*src, *chestObj, ti));
        CHECK(ti.volumeContainerObject == chestObj && ti.creature == nullptr && !ti.powerup);
        // a volume container of an other type (0): not a drop target by itself
        CHECK(!CuiDragManager::findTarget(*src, *chest, ti));
        // misc container types 0x2006 / 0x200b / 0x2015 / 0x2027 and the special pairs
        const int accepted[] = { 0x2006, 0x200b, 0x2015, 0x2027 };
        for (size_t i = 0; i < sizeof(accepted) / sizeof(accepted[0]); ++i)
        {
            ClientObject *c = new ClientObject(makeTemplate(accepted[i]));
            c->setNetworkId(NetworkId(g_nextId++));
            c->addProperty(*new ContainedByProperty(*c, nullptr));
            addVolume(*c, 10);
            c->setAppearance(new NoRenderAppearance(nullptr));
            CHECK(CuiDragManager::findTarget(*src, *c, ti));
        }
        ClientObject *mine = new ClientObject(makeTemplate(0x1005));
        mine->setNetworkId(NetworkId(g_nextId++));
        mine->addProperty(*new ContainedByProperty(*mine, nullptr));
        addVolume(*mine, 10);
        mine->setAppearance(new NoRenderAppearance(nullptr));
        ClientObject *heavyMine = makeItem(arr(nullptr), 1, 0x20005);
        CHECK(CuiDragManager::findTarget(*heavyMine, *mine, ti));
        CHECK(!CuiDragManager::findTarget(*src, *mine, ti));

        // dropping into the container the object is in / into itself / into its own subcontainer is refused (and warns when asked to)
        CHECK(ContainerInterface::transferItemToVolumeContainer(*chestObj, *src));
        CHECK(!CuiDragManager::findTarget(*src, *chestObj, ti, false));
        const int w0 = g_warnings;
        CHECK(!CuiDragManager::findTarget(*src, *chestObj, ti, true));
        CHECK(g_warnings > w0);
        ClientObject *bag = new ClientObject(makeTemplate(0x2005));
        bag->setNetworkId(NetworkId(g_nextId++));
        bag->addProperty(*new ContainedByProperty(*bag, nullptr));
        addVolume(*bag, 10);
        bag->setAppearance(new NoRenderAppearance(nullptr));

        // the slot name path: a slotted destination with the named slot
        ClientObject *holder = makeHolder();
        addSlots(*holder, std::vector<const char *>{ "hold_r", "hat" });
        ClientObject *thing = makeItem(arr("hat"));
        ti.slotName = "hat";
        CHECK(CuiDragManager::findTarget(*thing, *holder, ti));
        CHECK(ti.slottedContainerObject == holder);
        ti = CuiDragManager::TargetInfo();
        ti.slotName = "nonexistent_slot";
        CHECK(!CuiDragManager::findTarget(*thing, *holder, ti));
        ti = CuiDragManager::TargetInfo();
        ti.slotName = "chest2";            // a valid slot id that the holder does not have
        CHECK(!CuiDragManager::findTarget(*thing, *holder, ti));

        // powerups: the pair must be (armor powerup range, armor range) or (weapon powerup range, weapon range) and the table must allow it
        ClientObject *weaponPowerup = makeItem(arr(nullptr), 1, 0x80002);
        ClientObject *pistol = makeItem(arr(nullptr), 1, 0x2000b);
        ClientObject *rifle = makeItem(arr(nullptr), 1, 0x20001);
        ClientObject *armorPowerup = makeItem(arr(nullptr), 1, 0x100001);
        ClientObject *chestArmor = makeItem(arr(nullptr), 1, 0x101);
        ti = CuiDragManager::TargetInfo();
        CHECK(CuiDragManager::findTarget(*weaponPowerup, *pistol, ti) && ti.powerup);
        CHECK(!CuiDragManager::findTarget(*weaponPowerup, *rifle, ti) && !ti.powerup);
        CHECK(CuiDragManager::findTarget(*armorPowerup, *chestArmor, ti) && ti.powerup);
        CHECK(!CuiDragManager::findTarget(*armorPowerup, *pistol, ti));

        // gem sockets: a TangibleObject source whose template is a ClientTangibleObjectTemplate with the destination's
        // game object type among its socket destinations is a valid target (no container, no powerup); the same socket list on a ClientWeaponObjectTemplate (a
        // SharedTangibleObjectTemplate, not a ClientTangibleObjectTemplate) fails the template cast, and a type not in the list fails the compare
        {
            const auto setSockets = [](SharedTangibleObjectTemplate &t, const std::vector<int> &types)
            {
                std::vector<std::unique_ptr<IntegerParam> > &list = t.*privateMember(SocketDestinationsTag());
                for (size_t i = 0; i < types.size(); ++i)
                {
                    list.push_back(std::unique_ptr<IntegerParam>(new IntegerParam));
                    list.back()->setValue(types[i]);
                }
                t.*privateMember(SocketDestinationsLoadedTag()) = true;
            };
            ClientTangibleObjectTemplate *gemTemplate = makeTangibleTemplate(0);
            setSockets(*gemTemplate, std::vector<int>{ 0x101, 0x2000b });
            ClientWeaponObjectTemplate *weaponTemplate = new ClientWeaponObjectTemplate("object/weapon/test/shared_unit.iff");
            setSockets(*weaponTemplate, std::vector<int>{ 0x101, 0x2000b });
            const auto makeTangible = [](const SharedObjectTemplate *t)
            {
                TangibleObject *o = new TangibleObject(t);
                o->setNetworkId(NetworkId(g_nextId++));
                if (!o->getContainedByProperty())
                    o->addProperty(*new ContainedByProperty(*o, nullptr));
                o->setAppearance(new NoRenderAppearance(nullptr));
                return o;
            };
            TangibleObject *gem = makeTangible(gemTemplate);
            TangibleObject *weaponGem = makeTangible(weaponTemplate);
            ti = CuiDragManager::TargetInfo();
            CHECK(CuiDragManager::findTarget(*gem, *pistol, ti) && !ti.powerup && ti.volumeContainerObject == nullptr && ti.slottedContainerObject == nullptr);
            CHECK(CuiDragManager::findTarget(*gem, *chestArmor, ti));
            CHECK(!CuiDragManager::findTarget(*gem, *rifle, ti));                // 0x20001 is not a socket destination
            CHECK(!CuiDragManager::findTarget(*weaponGem, *pistol, ti));         // not a ClientTangibleObjectTemplate
            CHECK(!CuiDragManager::findTarget(*weaponGem, *chestArmor, ti));
        }

        // handleDrop: a volume container destination (offline: the item moves)
        ClientObject *drag = makeItem(arr(nullptr), 1, 0);
        ClientObject *dest = new ClientObject(makeTemplate(0x2005));
        dest->setNetworkId(NetworkId(g_nextId++));
        dest->addProperty(*new ContainedByProperty(*dest, nullptr));
        addVolume(*dest, 10);
        dest->setAppearance(new NoRenderAppearance(nullptr));
        g_commands.clear();
        CHECK(CuiDragManager::handleDrop(*drag, *dest, std::string()));
        CHECK_EQ(parentOf(*drag), dest->getNetworkId().getValue());
        CHECK(g_commands.empty());
        // online: the same drop is a command
        g_player = holder;
        g_singlePlayer = false;
        ClientObject *drag2 = makeItem(arr(nullptr), 1, 0);
        CHECK(CuiDragManager::handleDrop(*drag2, *dest, std::string()));
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
        {
            CHECK_EQ(g_commands[0].crc, crc("transferItemMisc"));
            CHECK_EQ(g_commands[0].target, drag2->getNetworkId().getValue());
        }
        g_commands.clear();

        // no container, not a powerup: /giveItem (target = the item, params = the destination); a powerup: /applyPowerup; an impossible drop: nothing
        ClientObject *npc = makeHolder();
        CHECK(!CuiDragManager::handleDrop(*weaponPowerup, *weaponPowerup, std::string()));
        // findTarget refuses a plain destination, so handleDrop does not send anything (/giveItem only follows a creature or powerup target)
        g_commands.clear();
        CHECK(!CuiDragManager::handleDrop(*drag2, *npc, std::string()));
        CHECK(g_commands.empty());
        CHECK(CuiDragManager::handleDrop(*weaponPowerup, *pistol, std::string()));
        CHECK_EQ(g_commands.size(), static_cast<size_t>(1));
        if (g_commands.size() == 1)
        {
            CHECK_EQ(g_commands[0].crc, crc("applyPowerup"));
            CHECK_EQ(g_commands[0].target, weaponPowerup->getNetworkId().getValue());
            CHECK(g_commands[0].params == std::to_string(pistol->getNetworkId().getValue()));
        }
        g_singlePlayer = true;
        g_player = nullptr;

        // isDropOk: only the object drag type, the rest warns "bad type"
        CuiDragInfo info;
        info.type = CuiDragInfoTypes::CDIT_command;
        const int w1 = g_warnings;
        CHECK(!CuiDragManager::isDropOk(info, *dest, std::string()));
        CHECK(g_warnings > w1);
        info.type = CuiDragInfoTypes::CDIT_object;
        CHECK(!CuiDragManager::isDropOk(info, *dest, std::string()));        // no object behind the info
    }

    void testPowerupTable()
    {
        std::printf("-- GameObjectTypes::doesPowerupApply\n");
        using GameObjectTypes::doesPowerupApply;
        // the weapon powerup table: 0x80001 -> 0x20001 0x20007 0x20008 0x20009; 0x80002 -> 0x20002 0x2000a 0x2000b 0x2000c; 0x80003..0x80006 -> one type each
        CHECK(doesPowerupApply(0x80001, 0x20001) && doesPowerupApply(0x80001, 0x20007) && doesPowerupApply(0x80001, 0x20008) && doesPowerupApply(0x80001, 0x20009));
        CHECK(!doesPowerupApply(0x80001, 0x20002) && !doesPowerupApply(0x80001, 0x2000a));
        CHECK(doesPowerupApply(0x80002, 0x20002) && doesPowerupApply(0x80002, 0x2000a) && doesPowerupApply(0x80002, 0x2000b) && doesPowerupApply(0x80002, 0x2000c));
        CHECK(!doesPowerupApply(0x80002, 0x20001));
        CHECK(doesPowerupApply(0x80003, 0x20003) && !doesPowerupApply(0x80003, 0x20004));
        CHECK(doesPowerupApply(0x80004, 0x20004) && doesPowerupApply(0x80005, 0x20005) && doesPowerupApply(0x80006, 0x20006));
        CHECK(!doesPowerupApply(0x80005, 0x20006));
        // a weapon powerup without a table entry applies to any weapon type; the ranges must match
        CHECK(doesPowerupApply(0x80007, 0x20001) && doesPowerupApply(0x80000, 0x20009));
        CHECK(!doesPowerupApply(0x80001, 0x101) && !doesPowerupApply(0x80001, 0x30001));
        // armor powerups (range 0x100000) apply to armor (range 0x100)
        CHECK(doesPowerupApply(0x100001, 0x101) && doesPowerupApply(0x100000, 0x100));
        CHECK(!doesPowerupApply(0x100001, 0x20001) && !doesPowerupApply(0x100001, 0x201));
        CHECK(!doesPowerupApply(0x20001, 0x20001) && !doesPowerupApply(0x2, 0x101));
    }
}

#ifdef _WIN32
#include <windows.h>
namespace
{
    LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
    {
        std::fprintf(stderr, "CRASH code=%08lx eip=%p base=%p\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, static_cast<void *>(GetModuleHandleA(0)));
        return EXCEPTION_CONTINUE_SEARCH;
    }
}
#endif

int main()
{
#ifdef _WIN32
    SetUnhandledExceptionFilter(&crashFilter);
#endif
    std::setvbuf(stdout, 0, _IONBF, 0);
    setUpEnvironment();
    void (*const tests[])() = { &testPowerupTable, &testOfflineTransfers, &testOnlineTransfers, &testEquipUnequipOffline, &testEquipOnline, &testPickupDrop, &testDragManager };
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i)
    {
        try
        {
            tests[i]();
        }
        catch (const FatalException &e)
        {
            std::printf("FAIL test %d threw FatalException: %s\n", static_cast<int>(i), e.what());
            ++TestHarness::failures();
        }
    }
    std::printf("w11_02_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
