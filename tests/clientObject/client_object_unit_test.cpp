// client_object_unit_test.cpp -- behaviour tests of the clientGame object classes that do not need the client assets.
// Expectations follow the behaviour of the original and the wire layouts of the baseline packages.
#include "TestHarness.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "ClientObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "ClientWaypointObject.h"
#include "ClientWeaponObjectTemplate.h"
#include "InstallationObject.h"
#include "IntangibleObject.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "ResourceContainerObject.h"
#include "StaticObject.h"
#include "TangibleObject.h"
#include "UniverseObject.h"
#include "WeaponObject.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace
{
    // ---- a template without a file: every parameter is "not loaded" (defaults) -------------------------------------------------------------
    template <class T> T *makeTemplate(const char *name) { return new T(name); }

    class CountingNotification : public ObjectNotification
    {
    public:
        CountingNotification() : added(0) {}
        virtual void addToWorld(Object &) const { ++added; }
        mutable int added;
    };

    struct NameListener : public MessageDispatch::Transceiver<const ClientObject::Messages::NameChanged::Payload &, ClientObject::Messages::NameChanged>
    {
        NameListener() : count(0) { listenForAny(); }
        virtual void receiveMessage(const ClientObject &) { ++count; }
        int count;
    };
    struct ComplexityListener : public MessageDispatch::Transceiver<const ClientObject &, ClientObject::Messages::ComplexityChange>
    {
        ComplexityListener() : count(0) { listenForAny(); }
        virtual void receiveMessage(const ClientObject &) { ++count; }
        int count;
    };
    struct BankListener : public MessageDispatch::Transceiver<const ClientObject &, ClientObject::Messages::BankBalance>
    {
        BankListener() : count(0) { listenForAny(); }
        virtual void receiveMessage(const ClientObject &) { ++count; }
        int count;
    };
    struct DamageListener : public MessageDispatch::Transceiver<const TangibleObject::Messages::DamageMsg &, TangibleObject::Messages::DamageTaken>
    {
        DamageListener() : count(0), lastDamage(0) { listenForAny(); }
        virtual void receiveMessage(const TangibleObject::Messages::DamageMsg &m) { ++count; lastDamage = m.second; }
        int count;
        int lastDamage;
    };

    std::vector<uint8_t> bytesOf(const Archive::ByteStream &b) { return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize()); }

    // ---- a TANO shared package (package 3) as the server sends it ------------------------------------------------------------------------
    Archive::ByteStream makeTano3(float complexity, const char *nameTable, const char *nameKey, const Unicode::String &customName, int volume,
                                  const char *appearanceData, const std::vector<int> &components, uint32_t options, int count, int damage, int maxHp, bool visible)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(11));
        Archive::put(s, complexity);
        Archive::put(s, std::string(nameTable));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, std::string(nameKey));
        Archive::put(s, customName);
        Archive::put(s, static_cast<int32_t>(volume));
        Archive::put(s, std::string(appearanceData));
        Archive::put(s, static_cast<uint32_t>(components.size()));
        Archive::put(s, static_cast<uint32_t>(0));   // baselineCommandCount (update counter)
        for (size_t i = 0; i < components.size(); ++i)
            Archive::put(s, static_cast<int32_t>(components[i]));
        Archive::put(s, options);
        Archive::put(s, static_cast<int32_t>(count));
        Archive::put(s, static_cast<int32_t>(damage));
        Archive::put(s, static_cast<int32_t>(maxHp));
        Archive::put(s, static_cast<uint8_t>(visible ? 1 : 0));
        return s;
    }

    Unicode::String wide(const char *s)
    {
        Unicode::String r;
        while (*s)
            r.push_back(static_cast<Unicode::unicode_char_t>(*s++));
        return r;
    }

    // ---- tests -------------------------------------------------------------------------------------------------------------------------------
    void testFakeNetworkIds()
    {
        std::printf("-- fake network ids\n");
        const NetworkId a = ClientObject::getNextFakeNetworkId();
        const NetworkId b = ClientObject::getNextFakeNetworkId();
        CHECK_EQ(a.getValue(), 1000000000000000LL);   // the initial value 0x00038d7ea4c68000
        CHECK_EQ(b.getValue(), 1000000000000001LL);
        CHECK(ClientObject::isFakeNetworkId(a));
        CHECK(ClientObject::isFakeNetworkId(NetworkId(1000000000000000LL)));
        CHECK(!ClientObject::isFakeNetworkId(NetworkId(999999999999999LL)));
        CHECK(!ClientObject::isFakeNetworkId(NetworkId(0)));
        CHECK(!ClientObject::isFakeNetworkId(NetworkId(-1)));
        CHECK(ClientObject::isFakeNetworkId(NetworkId(0x7fffffffffffffffLL)));
    }

    void testClientObjectLayout()
    {
        std::printf("-- ClientObject construction, package membership and registration order\n");
        ClientObjectExternals::resetHooks();
        CountingNotification tangibleNotification;
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        (void)tangibleNotification;

        ClientObjectTemplate *t = makeTemplate<ClientObjectTemplate>("object/test/shared_unit.iff");
        ClientObject *o = new ClientObject(t);
        // package sizes: shared 3 = complexity, nameStringId, objectName, volume; client-server 1 = bank, cash; shared_np 6 = authServerProcessId
        CHECK_EQ(o->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(4));
        CHECK_EQ(o->getPackage(ClientObject::PI_clientServer)->getVariableCount(), static_cast<size_t>(2));
        CHECK_EQ(o->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(1));
        CHECK_EQ(o->getPackage(ClientObject::PI_clientServerNp)->getVariableCount(), static_cast<size_t>(0));
        CHECK_EQ(o->getPackage(ClientObject::PI_firstParentClientServer)->getVariableCount(), static_cast<size_t>(0));
        CHECK_EQ(o->getPackage(ClientObject::PI_firstParentClientServerNp)->getVariableCount(), static_cast<size_t>(0));
        CHECK(o->getPackage(ClientObject::PI_ui) == 0);

        // no scene and no single player -> the constructor hands out a fake network id and a volume of one
        CHECK(ClientObject::isFakeNetworkId(o->getNetworkId()));
        CHECK_EQ(o->getVolume(), 1);
        CHECK(o->asClientObject() == o);
        CHECK(o->asTangibleObject() == 0 && o->asStaticObject() == 0 && o->asCreatureObject() == 0 && o->asShipObject() == 0);
        CHECK(!o->isInitialized() && !o->isTargettable() && !o->isSettingBaselines());
        CHECK_EQ(ClientObject::findClientObjectByUniqueId(o->getUniqueId()), o);
        CHECK(ClientObject::findClientObjectByUniqueId(0xfffffff0u) == 0);

        // the unique id counts up from the previous object
        ClientObject *o2 = new ClientObject(t);
        CHECK_EQ(o2->getUniqueId(), o->getUniqueId() + 1);
        delete o2;
        CHECK(ClientObject::findClientObjectByUniqueId(o->getUniqueId() + 1) == 0);   // erase in the destructor

        // names: the localized name falls back to the template name when there is no object name and an invalid string id
        CHECK(o->getObjectNameStringId().isInvalid());
        CHECK(o->getObjectName().empty());
        const Unicode::String localized = o->getLocalizedName();
        CHECK(localized == wide("object/test/shared_unit.iff"));
        o->setObjectName(wide("Han Solo"));
        CHECK(o->getLocalizedName() == wide("Han Solo"));
        CHECK(o->getLocalizedFirstName() == wide("Han"));
        o->setObjectName(wide(" Solo"));
        CHECK(o->getLocalizedFirstName() == Unicode::String());   // the text before the first blank is empty
        o->setObjectName(wide("Chewbacca"));
        CHECK(o->getLocalizedFirstName() == wide("Chewbacca"));

        delete o;
        delete t;
    }

    void testBaselinesAndDeltas()
    {
        std::printf("-- TangibleObject baselines / deltas (TANO 3 / 6)\n");
        ClientObjectExternals::resetHooks();
        ClientTangibleObjectTemplate *t = makeTemplate<ClientTangibleObjectTemplate>("object/tangible/test/shared_unit.iff");
        TangibleObject *o = new TangibleObject(t);

        CHECK_EQ(o->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(11));
        CHECK_EQ(o->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(2));
        CHECK(o->asTangibleObject() == o);

        NameListener nameListener;
        ComplexityListener complexityListener;
        BankListener bankListener;
        DamageListener damageListener;

        const std::vector<int> components = {3, 7, 11};   // a std::set on the client side: packs back in ascending order
        Archive::ByteStream package = makeTano3(1.5f, "obj_n", "bag", wide("A Bag"), 10, "appearance-data", components, 0x1c, 3, 25, 100, true);
        Archive::ReadIterator ri = package.begin();
        o->beginBaselines();
        CHECK(o->isSettingBaselines());
        o->applyBaselines(ClientObject::PI_shared, ri);
        CHECK_EQ(ri.getSize(), static_cast<size_t>(0));   // every byte consumed

        CHECK_EQ(o->getComplexity(), 1.5f);
        CHECK(o->getObjectNameStringId().getTable() == "obj_n" && o->getObjectNameStringId().getText() == "bag");
        CHECK(o->getObjectName() == wide("A Bag"));
        CHECK_EQ(o->getVolume(), 10);
        CHECK(o->getAppearanceData() == "appearance-data");
        CHECK_EQ(o->getVisibleComponents().size(), static_cast<size_t>(3));
        CHECK(o->getVisibleComponents().count(3) == 1 && o->getVisibleComponents().count(7) == 1 && o->getVisibleComponents().count(11) == 1);
        CHECK_EQ(o->getCondition(), 0x1cu);
        CHECK_EQ(o->getCount(), 3);
        CHECK_EQ(o->getDamageTaken(), 25);
        CHECK_EQ(o->getMaxHitPoints(), 100);
        CHECK(o->getVisible());
        CHECK_EQ(nameListener.count, 2);          // the name string id and the object name changed through unpack (callbacks fire from the unpack)
        CHECK_EQ(complexityListener.count, 1);
        CHECK_EQ(damageListener.count, 0);        // not initialised yet: nothing is sent
        CHECK(o->getLocalizedName() == wide("A Bag"));

        // the package packs back to the same bytes
        Archive::ByteStream again;
        o->getPackage(ClientObject::PI_shared)->pack(again);
        CHECK(bytesOf(again) == bytesOf(package));

        // TANO6: authServerProcessId, defenders
        {
            Archive::ByteStream p6;
            Archive::put(p6, static_cast<uint16_t>(2));
            Archive::put(p6, static_cast<uint32_t>(0x76));
            Archive::put(p6, static_cast<uint32_t>(2));
            Archive::put(p6, static_cast<uint32_t>(0));
            Archive::put(p6, static_cast<int64_t>(123456789012345LL));
            Archive::put(p6, static_cast<int64_t>(-5));
            Archive::ReadIterator r6 = p6.begin();
            o->applyBaselines(ClientObject::PI_sharedNp, r6);
            CHECK_EQ(r6.getSize(), static_cast<size_t>(0));
            CHECK_EQ(o->getAuthServerProcessId(), 0x76ul);
            CHECK_EQ(o->getDefenders().size(), static_cast<size_t>(2));
            CHECK(o->getDefenders()[0] == NetworkId(123456789012345LL) && o->getDefenders()[1] == NetworkId(-5));
        }

        // client-server package 1: bank, cash (CREO1 starts with the same two operands)
        {
            Archive::ByteStream p1;
            Archive::put(p1, static_cast<uint16_t>(2));
            Archive::put(p1, static_cast<int32_t>(5000));
            Archive::put(p1, static_cast<int32_t>(250));
            o->applyBaselines(ClientObject::PI_clientServer, p1);
            CHECK_EQ(o->getBankBalance(), 5000);
            CHECK_EQ(o->getCashBalance(), 250);
            CHECK_EQ(bankListener.count, 1);
        }

        o->endBaselines();
        CHECK(o->isInitialized() && !o->isSettingBaselines());

        // deltas: operand indexes follow the registration order (3 = volume, 8 = damageTaken, 9 = maxHitPoints)
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(3));
            Archive::put(d, static_cast<uint16_t>(3));
            Archive::put(d, static_cast<int32_t>(12));
            Archive::put(d, static_cast<uint16_t>(8));
            Archive::put(d, static_cast<int32_t>(40));
            Archive::put(d, static_cast<uint16_t>(9));
            Archive::put(d, static_cast<int32_t>(200));
            Archive::ReadIterator dr = d.begin();
            o->applyDeltas(ClientObject::PI_shared, dr);
            CHECK_EQ(dr.getSize(), static_cast<size_t>(0));
            CHECK_EQ(o->getVolume(), 12);
            CHECK_EQ(o->getDamageTaken(), 40);
            CHECK_EQ(o->getMaxHitPoints(), 200);
            CHECK_EQ(damageListener.count, 1);       // initialised and the damage grew
            CHECK_EQ(damageListener.lastDamage, 15);
            CHECK_EQ(o->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(11));
        }
        // a delta that lowers the damage sends no message
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(1));
            Archive::put(d, static_cast<uint16_t>(8));
            Archive::put(d, static_cast<int32_t>(30));
            o->applyDeltas(ClientObject::PI_shared, d);
            CHECK_EQ(o->getDamageTaken(), 30);
            CHECK_EQ(damageListener.count, 1);
        }
        // the package of an unknown id is ignored
        {
            Archive::ByteStream d;
            Archive::put(d, static_cast<uint16_t>(0));
            o->applyBaselines(2, d);
            o->applyDeltas(5, d);
            CHECK_EQ(o->getDamageTaken(), 30);
        }

        delete o;
        delete t;
    }

    void testTangibleState()
    {
        std::printf("-- TangibleObject condition / hit points / damage level\n");
        ClientObjectExternals::resetHooks();
        ClientTangibleObjectTemplate *t = makeTemplate<ClientTangibleObjectTemplate>("object/tangible/test/shared_unit2.iff");
        TangibleObject *o = new TangibleObject(t);
        o->endBaselines();

        CHECK_EQ(o->getDamageLevel(), 0.0f);        // no hit points -> 0
        o->setMaxHitPoints(200);
        o->setDamageTaken(50);
        CHECK_EQ(o->getDamageLevel(), 0.25f);
        o->setDamageTaken(200);
        CHECK_EQ(o->getDamageLevel(), 1.0f);

        // setCondition / clearCondition only call the condition handler directly in single player
        o->setCondition(0x41);
        CHECK_EQ(o->getCondition(), 0x41u);
        CHECK(o->hasCondition(0x40) && o->hasCondition(0x1) && !o->hasCondition(0x80));
        o->clearCondition(0x40);
        CHECK_EQ(o->getCondition(), 0x01u);
        o->setCount(5);
        CHECK_EQ(o->getCount(), 0);   // setCount only changes the count in single player mode

        // the pvp state is not server driven through the packages
        CHECK_EQ(o->getPvpFlags(), 0u);
        CHECK(!o->isAttackable());
        CHECK(o->getInteriorLayout() == 0);

        // while the UNtargettable override (+0x3bc) is set the object is never targettable, else the template's `targetable` parameter
        // (default false) decides
        CHECK(!o->isTargettable());
        o->setUntargettableOverride(true);
        CHECK(o->getUntargettableOverride());
        CHECK(!o->isTargettable());
        o->setUntargettableOverride(false);
        CHECK(!o->isTargettable());

        // child condition propagation needs children: none here
        o->setCondition(0x4000);
        CHECK(o->hasCondition(0x4000));
        delete o;

        // single player: the constructor gives the object 1000 HIT POINTS (m_maxHitPoints +0x2d4 / value +0x2e0), the count stays 0
        ClientObjectExternals::hooks().getSinglePlayer = []() { return true; };
        TangibleObject *single = new TangibleObject(t);
        CHECK_EQ(single->getMaxHitPoints(), 1000);
        CHECK_EQ(single->getCount(), 0);
        CHECK(ClientObject::isFakeNetworkId(single->getNetworkId()));   // single player objects get a fake network id
        single->setCount(7);                                              // only single player changes the count
        CHECK_EQ(single->getCount(), 7);
        delete single;
        ClientObjectExternals::resetHooks();
        delete t;
    }

    void testWeaponRange()
    {
        std::printf("-- WeaponObject range table\n");
        ClientObjectExternals::resetHooks();
        ClientWeaponObjectTemplate *t = makeTemplate<ClientWeaponObjectTemplate>("object/weapon/test/shared_unit.iff");
        WeaponObject *w = new WeaponObject(t);
        int v = 12345;
        // all zero from the constructor: range 0 <= 0 and first == 0 -> value at zero
        CHECK(w->getRangeValue(0.0f, v) && v == 0);
        v = 12345;
        CHECK(!w->getRangeValue(1.0f, v) && v == 12345);   // second block: 1 > 0 but 1 > second (0)

        w->setRangeTable(10.0f, 20.0f, 100, 50, 0);
        CHECK(w->getRangeValue(0.0f, v) && v == 100);
        CHECK(w->getRangeValue(5.0f, v) && v == 75);
        CHECK(w->getRangeValue(10.0f, v) && v == 50);
        CHECK(w->getRangeValue(10.5f, v) && v == 50 + static_cast<int>((0 - 50) / 10.0 * 0.5));
        CHECK(w->getRangeValue(15.0f, v) && v == 25);
        CHECK(w->getRangeValue(20.0f, v) && v == 0);
        v = 777;
        CHECK(!w->getRangeValue(20.5f, v) && v == 777);
        CHECK(!w->getRangeValue(-0.5f, v) && v == 777);
        CHECK(!w->getRangeValue(std::numeric_limits<float>::quiet_NaN(), v) && v == 777);
        CHECK(w->getRangeValue(0.0f, v) && v == 100);
        // truncation towards zero (__ftol)
        w->setRangeTable(3.0f, 9.0f, 10, 20, 5);
        CHECK(w->getRangeValue(1.0f, v) && v == 10 + static_cast<int>(10.0 / 3.0 * 1.0));      // 13
        CHECK(w->getRangeValue(4.0f, v) && v == 20 + static_cast<int>(-15.0 / 6.0 * 1.0));     // 20 - trunc(2.5) = 18
        // equal ranges: the second block returns the last value
        w->setRangeTable(4.0f, 4.0f, 1, 2, 3);
        CHECK(w->getRangeValue(4.0f, v) && v == 1 + static_cast<int>(1.0 / 4.0 * 4.0));   // first block (range <= first)
        delete w;
        delete t;
    }

    void testSimpleClasses()
    {
        std::printf("-- Static / Intangible / Universe / Installation / ResourceContainer / Waypoint construction and package layout\n");
        ClientObjectExternals::resetHooks();
        {
            ClientObjectTemplate *base = makeTemplate<ClientObjectTemplate>("object/static/test/shared_x.iff");
            StaticObject *s = new StaticObject(base);
            CHECK(s->asStaticObject() == s);
            CHECK_EQ(s->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(4));   // STAO 3 = ClientObject's four
            CHECK_EQ(s->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(1));
            s->endBaselines();
            CHECK(s->isInitialized());
            delete s;
            delete base;
        }
        {
            ClientObjectTemplate *base = makeTemplate<ClientObjectTemplate>("object/intangible/test/shared_x.iff");
            IntangibleObject *i = new IntangibleObject(base);
            CHECK_EQ(i->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(5));   // ITNO 3 = + count/status
            Archive::ByteStream p;
            Archive::put(p, static_cast<uint16_t>(5));
            Archive::put(p, 0.0f);
            Archive::put(p, std::string("obj_n")); Archive::put(p, static_cast<uint32_t>(0)); Archive::put(p, std::string("datapad"));
            Archive::put(p, wide("Pad"));
            Archive::put(p, static_cast<int32_t>(1));
            Archive::put(p, static_cast<int32_t>(4));
            i->applyBaselines(ClientObject::PI_shared, p);
            CHECK_EQ(i->getCount(), 4);
            CHECK(i->getObjectName() == wide("Pad"));
            delete i;
            delete base;
        }
        {
            ClientObjectTemplate *base = makeTemplate<ClientObjectTemplate>("object/universe/test/shared_x.iff");
            UniverseObject *u = new UniverseObject(base);
            CHECK_EQ(u->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(4));
            delete u;
            delete base;
        }
        {
            ClientTangibleObjectTemplate *base = makeTemplate<ClientTangibleObjectTemplate>("object/installation/test/shared_x.iff");
            InstallationObject *inst = new InstallationObject(base);
            CHECK_EQ(inst->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(14));   // TANO 11 + activated, power, powerRate
            std::vector<int> none;
            Archive::ByteStream p = makeTano3(0.0f, "t", "n", Unicode::String(), 1, "", none, 0, 0, 0, 0, true);
            // rewrite the declared count (14) and append INSO's operands: bool, float, float
            Archive::ByteStream q;
            Archive::put(q, static_cast<uint16_t>(14));
            q.put(p.getBuffer() + 2, p.getSize() - 2);
            Archive::put(q, static_cast<uint8_t>(1));
            Archive::put(q, 12.5f);
            Archive::put(q, 0.75f);
            Archive::ReadIterator qr = q.begin();
            inst->applyBaselines(ClientObject::PI_shared, qr);
            CHECK_EQ(qr.getSize(), static_cast<size_t>(0));
            CHECK(inst->getActivated() && inst->getPower() == 12.5f && inst->getPowerRate() == 0.75f);
            delete inst;
            delete base;
        }
        {
            ClientTangibleObjectTemplate *base = makeTemplate<ClientTangibleObjectTemplate>("object/resource_container/test/shared_x.iff");
            ResourceContainerObject *rc = new ResourceContainerObject(base);
            CHECK_EQ(rc->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(13));   // TANO 11 + quantity, resourceType
            CHECK_EQ(rc->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(5));  // authServerProcessId, defenders, maxQuantity, parentName, resourceName
            CHECK(rc->getUpdateResourceTypeManager());
            std::vector<int> none;
            Archive::ByteStream p = makeTano3(0.0f, "t", "n", Unicode::String(), 1, "", none, 0, 0, 0, 0, true);
            Archive::ByteStream q;
            Archive::put(q, static_cast<uint16_t>(13));
            q.put(p.getBuffer() + 2, p.getSize() - 2);
            Archive::put(q, static_cast<uint32_t>(500));
            Archive::put(q, static_cast<int64_t>(4242));
            Archive::ReadIterator qr = q.begin();
            rc->applyBaselines(ClientObject::PI_shared, qr);
            CHECK_EQ(qr.getSize(), static_cast<size_t>(0));
            CHECK_EQ(rc->getQuantity(), 500);
            CHECK(rc->getResourceType() == NetworkId(4242));
            delete rc;
            delete base;
        }
        {
            ClientObjectTemplate *base = makeTemplate<ClientObjectTemplate>("object/waypoint/test/shared_x.iff");
            ClientWaypointObject *w = new ClientWaypointObject(base);
            CHECK_EQ(w->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(12));   // ITNO 5 + 7 waypoint operands
            CHECK(w->isWaypointVisible() && !w->isWaypointActive());
            // apart from a kill the waypoint always asks to be altered next frame (0.0), whatever ClientObject::alter returned
            CHECK(w->alter(0.25f) == 0.0f);
            delete w;
            delete base;
        }
        {
            // only the base waypoint template is a "regular" waypoint; the name comparison is _stricmp
            const size_t before = ClientWaypointObject::getRegularWaypointCount();
            ClientObjectTemplate *other = makeTemplate<ClientObjectTemplate>("object/waypoint/test/shared_x.iff");
            ClientObjectTemplate *regular = makeTemplate<ClientObjectTemplate>("Object/Waypoint/SHARED_waypoint.iff");
            ClientWaypointObject *a = new ClientWaypointObject(other);
            CHECK_EQ(ClientWaypointObject::getRegularWaypointCount(), before);
            ClientWaypointObject *b = new ClientWaypointObject(regular);
            CHECK_EQ(ClientWaypointObject::getRegularWaypointCount(), before + 1);
            delete b;
            CHECK_EQ(ClientWaypointObject::getRegularWaypointCount(), before);   // the destructor removes the watcher
            delete a;
            delete regular;
            delete other;
        }
    }

    void testFactory()
    {
        std::printf("-- ClientObjectFactory / Client*ObjectTemplate::createObject\n");
        ClientObjectExternals::resetHooks();
        ClientObjectTemplate *t = makeTemplate<ClientObjectTemplate>("object/test/shared_x.iff");
        Object *o = t->createObject();
        CHECK(o != 0 && typeid(*o) == typeid(ClientObject));
        delete o;
        delete t;
        // an object class without a registered create function: NULL + UNIMPLEMENTED
        ObjectExternals::resetHooks();
        Object *none = ClientObjectFactory::create(ClientObjectFactory::K_Creature, 0);
        CHECK(none == 0);
        CHECK(ObjectExternals::wasUnimplementedLogged("createObject of CreatureObject (ctor 0x42ecf0): the object class belongs to another part of the client, no create function registered"));
        CHECK_EQ(ClientObjectFactory::getOriginalConstructor(ClientObjectFactory::K_Creature), 0x42ecf0u);
        CHECK_EQ(ClientObjectFactory::getOriginalObjectSize(ClientObjectFactory::K_Ship), 0xdb8u);
    }
}

int main()
{
    testFakeNetworkIds();
    testClientObjectLayout();
    testBaselinesAndDeltas();
    testTangibleState();
    testWeaponRange();
    testSimpleClasses();
    testFactory();
    std::printf("client_object_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
