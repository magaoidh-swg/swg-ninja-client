// w29_05_radial_ship_test -- the ship of a ship control device in the radial menu facts (CuiRadialMenuManager::performMenuAction, case 0x40 SHIP_MANAGE_COMPONENTS).
// The original looks the ship up in the container of the control device (game object type 0x80a): ContainerInterface::getContainer, the iteration,
// the first contained object whose ClientObject (vtable +0x40) answers asShipObject (vtable +0x74).  Without a ship the menu entry does nothing.  The
// production host (RadialMenuHost.cpp) has to fill ObjectFacts::shipInControlDevice, or opening a ship from the datapad does nothing.
// Hand-derived expectations: the real production host (describeObject) over real ClientObjects / VolumeContainers / ShipObjects.
#include "TestHarness.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientShipObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "ConfigSharedObject.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CuiRadialMenuManager.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ScreenHostsInternal.h"
#include "SharedObjectTemplate.h"
#include "ShipObject.h"
#include "ShipObjectInstall.h"
#include "SlotIdManager.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

// the game object type of a test template: the parameter is private in SharedObjectTemplate (an explicit instantiation is allowed to name it)
template <typename Tag, typename Tag::type Member> struct PrivateAccess { friend typename Tag::type privateMember(Tag) { return Member; } };
struct GameObjectTypeTag { typedef IntegerParam SharedObjectTemplate::*type; friend type privateMember(GameObjectTypeTag); };
template struct PrivateAccess<GameObjectTypeTag, &SharedObjectTemplate::m_gameObjectType>;

namespace
{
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

    void addSlot(std::string &data, const char *name)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    class CountingNotification : public ObjectNotification
    {
    public:
        virtual void addToWorld(Object &) const {}
    };

    Object *byId(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
    bool singlePlayer() { return true; }
    void containedBySetNetworkId(ContainedByProperty *p, const NetworkId &id, bool local) { p->setContainedBy(id, local); }
    int volumeGet(const Property *p) { return p ? static_cast<const VolumeContainmentProperty *>(p)->getVolume() : 0; }
    void volumeSet(Property *p, int v) { if (p) static_cast<VolumeContainmentProperty *>(p)->setVolume(v); }
    void recalc(Property *p) { static_cast<VolumeContainer *>(p)->recalculateVolume(); }
    void containerRemove(Property *c, ClientObject &item) { static_cast<Container *>(c)->internalItemRemoved(item); }
    void containerAdd(Property *c, ClientObject &item) { static_cast<Container *>(c)->depersistContents(item); }
    bool containerExposes(Property *c, ClientObject &item) { return static_cast<Container *>(c)->isContentItemExposedWith(item); }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Random::install(1);
        ConfigSharedObject::installDefaults();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        Object::install(false);
        FoundationDebug::setThrowOnFatal(true);
        FoundationDebug::setReportSink([](int, const char *) {});
        std::string slots;
        addSlot(slots, "ship_pilot");
        addSlot(slots, "ship_droid");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);

        ClientObjectExternals::resetHooks();
        ClientObjectExternals::Hooks &h = ClientObjectExternals::hooks();
        h.getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        h.getObjectById = &byId;
        h.getSinglePlayer = &singlePlayer;
        h.containedBySetNetworkId = &containedBySetNetworkId;
        h.volumeContainmentGetVolume = &volumeGet;
        h.volumeContainmentSetVolume = &volumeSet;
        h.volumeContainerRecalculate = &recalc;
        h.containerRemoveItem = &containerRemove;
        h.containerAddItem = &containerAdd;
        h.containerExposesItem = &containerExposes;
        ShipObjectInstall::installShipObject();
    }

    int64_t g_nextId = 5000;

    ClientObject *prepare(ClientObject *o, int volume)
    {
        o->setNetworkId(NetworkId(g_nextId++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        if (VolumeContainmentProperty *const existing = ContainerInterface::getVolumeContainmentProperty(*o))
            existing->setVolume(volume);
        else
            o->addProperty(*new VolumeContainmentProperty(*o, volume));
        o->setAppearance(new NoRenderAppearance(nullptr));
        return o;
    }

    ClientObject *makeHolder(int gameObjectType)
    {
        ClientObjectTemplate *const t = new ClientObjectTemplate("object/intangible/ship/shared_test_pcd.iff");
        (t->*privateMember(GameObjectTypeTag())).setValue(gameObjectType);
        ClientObject *const o = prepare(new ClientObject(t), 1);
        o->addProperty(*new VolumeContainer(*o, 100));
        return o;
    }

    ClientObject *makePlainItem()
    {
        return prepare(new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/test/shared_unit.iff")), 1);
    }

    ShipObject *makeShip()
    {
        ClientShipObjectTemplate *const t = new ClientShipObjectTemplate("object/ship/test/shared_ship.iff");
        ShipObject *const ship = dynamic_cast<ShipObject *>(t->createObject());
        if (ship)
            prepare(ship, 1);
        return ship;
    }

    NetworkId shipIn(const ClientObject &holder)
    {
        CuiRadialMenuManager::ObjectFacts facts;
        CuiRadialMenuManager::host().describeObject(holder, facts);
        return facts.shipInControlDevice;
    }

    void testShipInControlDevice()
    {
        std::printf("-- the ship of a ship control device (case 0x40)\n");
        ScreenHostsInternal::installRadialMenuHost();
        CHECK(static_cast<bool>(CuiRadialMenuManager::host().describeObject));

        // an empty control device: no ship, the menu entry does nothing
        ClientObject *const pcd = makeHolder(0x80a);
        CHECK(!shipIn(*pcd).isValid());

        // a control device that holds something that is not a ship: still none
        ClientObject *const junk = makePlainItem();
        CHECK(ContainerInterface::transferItemToVolumeContainer(*pcd, *junk));
        CHECK(!shipIn(*pcd).isValid());

        // the ship in it is found (the first ShipObject among the contents)
        ShipObject *const ship = makeShip();
        CHECK(ship != nullptr);
        if (!ship)
            return;
        CHECK(ContainerInterface::transferItemToVolumeContainer(*pcd, *ship));
        CHECK(shipIn(*pcd) == ship->getNetworkId());

        // a second ship behind it does not replace it: the walk stops at the first ship (the break, container order)
        ShipObject *const later = makeShip();
        if (later)
        {
            CHECK(ContainerInterface::transferItemToVolumeContainer(*pcd, *later));
            CHECK(shipIn(*pcd) == ship->getNetworkId());
        }

        // the lookup belongs to game object type 0x80a only: another holder of the same contents answers nothing
        ClientObject *const box = makeHolder(0x1);
        ShipObject *const ship2 = makeShip();
        if (ship2)
        {
            CHECK(ContainerInterface::transferItemToVolumeContainer(*box, *ship2));
            CHECK(!shipIn(*box).isValid());
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    testShipInControlDevice();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
