// structure_unit_test.cpp -- behaviour tests of the client structure classes that do not need the client assets.  Expectations derive from the
// behaviour of the original.
//   * ClientInstallationSynchronizedUi: package order, baseline / delta decoding, the messages the callbacks emit
//   * FactoryObject, BattlefieldMarkerObject, the install bindings
//   * TurretObject
#include "TestHarness.h"

#include "Archive.h"
#include "AxialBox.h"
#include "BoxExtent.h"
#include "Iff.h"
#include "IffSource.h"
#include "NoRenderAppearance.h"
#include "ObjectList.h"
#include "LotManager.h"
#include "LotManagerInstall.h"
#include "NoBuildNotification.h"
#include "Rectangle2d.h"
#include "StructureFootprint.h"
#include "World.h"
#include "ClientInstallationSynchronizedUi.h"
#include "ClientBattlefieldMarkerObjectTemplate.h"
#include "ClientFactoryObjectTemplate.h"
#include "ClientInstallationObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "ClientTangibleObjectTemplate.h"
#include "ClientWeaponObjectTemplate.h"
#include "ContainedByProperty.h"
#include "Fatal.h"
#include "InstallationObject.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ConfigSharedObject.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "StructureInstall.h"
#include "StructureVisualExternals.h"
#include "TurretObject.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    // ---- wire encoders independent of the implementation (little endian) -----------------------------------------------------------------
    struct Enc
    {
        std::vector<uint8_t> b;
        void u8(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void u16(unsigned v) { u8(v & 0xff); u8((v >> 8) & 0xff); }
        void u32(uint32_t v) { u16(v & 0xffff); u16(v >> 16); }
        void i64(int64_t v) { u32(static_cast<uint32_t>(v & 0xffffffffll)); u32(static_cast<uint32_t>((static_cast<uint64_t>(v) >> 32) & 0xffffffffu)); }
        void f32(float f) { uint32_t v; std::memcpy(&v, &f, 4); u32(v); }
        void str(const std::string &s) { u16(static_cast<unsigned>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    };

    struct Listener
    {
        int count = 0;
    };
    template <class M> struct CountingReceiver : public MessageDispatch::Transceiver<const ClientInstallationSynchronizedUi &, M>
    {
        CountingReceiver() : count(0), last(0) { this->listenForAny(); }
        virtual void receiveMessage(const ClientInstallationSynchronizedUi &source) { ++count; last = &source; }
        int count;
        const ClientInstallationSynchronizedUi *last;
    };

    struct Rig
    {
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::ExtractionRate> extractionRate;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::ExtractionRateMax> extractionRateMax;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::Active> active;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::ResourcePool> resourcePool;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::ResourcePoolsModified> resourcePoolsModified;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::Hopper> hopper;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::HopperMax> hopperMax;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::Condition> condition;
        CountingReceiver<ClientInstallationSynchronizedUi::Messages::InstallationSynchronizedUiReady> ready;
        void clear()
        {
            extractionRate.count = extractionRateMax.count = active.count = resourcePool.count = resourcePoolsModified.count = hopper.count = hopperMax.count =
                condition.count = ready.count = 0;
        }
    };

    // a full package 7 as the server sends it
    std::vector<uint8_t> makeBaseline(uint8_t poolsModified, const std::vector<int64_t> &pools, const std::vector<int64_t> &typeIds,
                                      const std::vector<std::string> &names, const std::vector<std::string> &parents, int64_t selectedPool, uint8_t active,
                                      int extractionMax, float extractionCur, float extractionInstalled, float hopperCur, int hopperMax, uint8_t hopperModified,
                                      const std::vector<std::pair<int64_t, float> > &contents, int8_t condition)
    {
        Enc e;
        e.u16(15);
        e.u8(poolsModified);
        e.u32(static_cast<uint32_t>(pools.size())); e.u32(0);
        for (size_t i = 0; i < pools.size(); ++i) e.i64(pools[i]);
        e.u32(static_cast<uint32_t>(typeIds.size())); e.u32(0);
        for (size_t i = 0; i < typeIds.size(); ++i) e.i64(typeIds[i]);
        e.u32(static_cast<uint32_t>(names.size())); e.u32(0);
        for (size_t i = 0; i < names.size(); ++i) e.str(names[i]);
        e.u32(static_cast<uint32_t>(parents.size())); e.u32(0);
        for (size_t i = 0; i < parents.size(); ++i) e.str(parents[i]);
        e.i64(selectedPool);
        e.u8(active);
        e.u32(static_cast<uint32_t>(extractionMax));
        e.f32(extractionCur);
        e.f32(extractionInstalled);
        e.f32(hopperCur);
        e.u32(static_cast<uint32_t>(hopperMax));
        e.u8(hopperModified);
        e.u32(static_cast<uint32_t>(contents.size())); e.u32(0);
        for (size_t i = 0; i < contents.size(); ++i) { e.i64(contents[i].first); e.f32(contents[i].second); }
        e.u8(static_cast<uint8_t>(condition));
        return e.b;
    }

    // a package 7 delta: u16 count, then {u16 variable index, delta}
    struct DeltaBuilder
    {
        Enc body;
        unsigned count = 0;
        Enc &begin(unsigned index) { ++count; body.u16(index); return body; }
        std::vector<uint8_t> finish()
        {
            Enc e;
            e.u16(count);
            e.b.insert(e.b.end(), body.b.begin(), body.b.end());
            return e.b;
        }
    };

    void feedBaseline(ClientSynchronizedUi &ui, const std::vector<uint8_t> &bytes)
    {
        Archive::ReadIterator it(bytes.data(), bytes.size());
        ui.applyBaselines(it);
        CHECK_EQ(it.getSize(), static_cast<size_t>(0));
    }
    void feedDelta(ClientSynchronizedUi &ui, const std::vector<uint8_t> &bytes)
    {
        Archive::ReadIterator it(bytes.data(), bytes.size());
        ui.applyDeltas(it);
        CHECK_EQ(it.getSize(), static_cast<size_t>(0));
    }

    std::string g_reportText;
    void captureSink(int, const char *text) { g_reportText += text; }

    // ---- ClientInstallationSynchronizedUi --------------------------------------------------------------------------------------------------
    void testSynchronizedUi()
    {
        std::printf("-- ClientInstallationSynchronizedUi and its callbacks\n");
        ClientObjectExternals::resetHooks();
        ClientTangibleObjectTemplate *t = new ClientTangibleObjectTemplate("object/tangible/test/shared_unit.iff");
        TangibleObject *owner = new TangibleObject(t);

        Rig rig;
        ClientInstallationSynchronizedUi *ui = new ClientInstallationSynchronizedUi(*owner);
        CHECK(ui->getOwner() == owner);
        // the package holds the fifteen variables in the wire order of the constructor
        CHECK_EQ(ui->getUiPackage().getVariableCount(), static_cast<size_t>(15));
        // defaults of the constructor
        CHECK(!ui->getActive());
        CHECK(!ui->getSelectedResourcePool().isValid());
        CHECK_EQ(ui->getExtractionRateMax(), 0);
        CHECK_EQ(ui->getExtractionRateCur(), 0.0f);
        CHECK_EQ(ui->getExtractionRateInstalled(), 0.0f);
        CHECK_EQ(ui->getHopperContentsCur(), 0.0f);
        CHECK_EQ(ui->getHopperContentsMax(), 0);
        CHECK_EQ(static_cast<int>(ui->getCondition()), 0);
        CHECK(ui->getResourcePools().empty() && ui->getResourceTypesId().empty() && ui->getResourceTypesName().empty() && ui->getResourceTypesParent().empty());
        CHECK(ui->getHopperContentsVector().empty());

        // ---- baseline: every changed callback variable announces itself once, then InstallationSynchronizedUiReady
        std::vector<std::pair<int64_t, float> > contents;
        contents.push_back(std::make_pair(static_cast<int64_t>(900001), 12.5f));
        contents.push_back(std::make_pair(static_cast<int64_t>(900002), 0.25f));
        const std::vector<uint8_t> baseline = makeBaseline(3, std::vector<int64_t>({1001, 1002, 1003}), std::vector<int64_t>({2001, 2002}),
                                                           std::vector<std::string>({"iron", "copper"}), std::vector<std::string>({"mineral", "metal"}), 1002, 1, 20,
                                                           7.5f, 9.0f, 100.5f, 4000, 2, contents, -5);
        feedBaseline(*ui, baseline);
        CHECK_EQ(ui->getResourcePools().size(), static_cast<size_t>(3));
        CHECK_EQ(ui->getResourcePools()[1].getValue(), 1002);
        CHECK_EQ(ui->getResourceTypesId().size(), static_cast<size_t>(2));
        CHECK_EQ(ui->getResourceTypesId()[1].getValue(), 2002);
        CHECK(ui->getResourceTypesName()[0] == "iron" && ui->getResourceTypesName()[1] == "copper");
        CHECK(ui->getResourceTypesParent()[0] == "mineral" && ui->getResourceTypesParent()[1] == "metal");
        CHECK_EQ(ui->getSelectedResourcePool().getValue(), 1002);
        CHECK(ui->getActive());
        CHECK_EQ(ui->getExtractionRateMax(), 20);
        CHECK_EQ(ui->getExtractionRateCur(), 7.5f);
        CHECK_EQ(ui->getExtractionRateInstalled(), 9.0f);
        CHECK_EQ(ui->getHopperContentsCur(), 100.5f);
        CHECK_EQ(ui->getHopperContentsMax(), 4000);
        CHECK_EQ(ui->getHopperContentsVector().size(), static_cast<size_t>(2));
        CHECK_EQ(ui->getHopperContentsVector()[0].first.getValue(), 900001);
        CHECK_EQ(ui->getHopperContentsVector()[0].second, 12.5f);
        CHECK_EQ(ui->getHopperContentsVector()[1].second, 0.25f);
        CHECK_EQ(static_cast<int>(ui->getCondition()), -5);
        CHECK(ui->hasResourcePool(NetworkId(1001)) && ui->hasResourcePool(NetworkId(1003)) && !ui->hasResourcePool(NetworkId(1004)) && !ui->hasResourcePool(NetworkId(0)));
        CHECK(ui->hasHopperContent(NetworkId(900002)) && !ui->hasHopperContent(NetworkId(1001)));

        // ready exactly once; one message per changed callback variable (extractionRate: Cur and Installed both changed; hopper: Cur and Modified)
        CHECK_EQ(rig.ready.count, 1);
        CHECK_EQ(rig.resourcePoolsModified.count, 1);
        CHECK_EQ(rig.resourcePool.count, 1);
        CHECK_EQ(rig.active.count, 1);
        CHECK_EQ(rig.extractionRateMax.count, 1);
        CHECK_EQ(rig.extractionRate.count, 2);
        CHECK_EQ(rig.hopper.count, 2);
        CHECK_EQ(rig.hopperMax.count, 1);
        CHECK_EQ(rig.condition.count, 0);   // the constructor never gives m_condition a source object (no setSourceObject at +0x23c): the Condition message is never sent
        CHECK(rig.ready.last == ui);

        // ---- a baseline repeating the same values announces nothing but the ready message
        rig.clear();
        feedBaseline(*ui, baseline);
        CHECK_EQ(rig.ready.count, 1);
        CHECK_EQ(rig.resourcePoolsModified.count + rig.resourcePool.count + rig.active.count + rig.extractionRate.count + rig.extractionRateMax.count + rig.hopper.count +
                     rig.hopperMax.count + rig.condition.count,
                 0);

        // ---- deltas
        rig.clear();
        {
            DeltaBuilder d;
            d.begin(6).u8(1);      // active: unchanged
            d.begin(7).u32(25);    // extractionRateMax
            d.begin(14).u8(0xf0);  // condition = -16
            feedDelta(*ui, d.finish());
        }
        CHECK_EQ(rig.active.count, 0);
        CHECK_EQ(rig.extractionRateMax.count, 1);
        CHECK_EQ(rig.condition.count, 0);
        CHECK_EQ(rig.ready.count, 0);   // deltas never announce the ready message
        CHECK_EQ(ui->getExtractionRateMax(), 25);
        CHECK_EQ(static_cast<int>(ui->getCondition()), -16);
        rig.clear();
        {
            DeltaBuilder d;
            d.begin(6).u8(0);         // active -> 0
            d.begin(8).f32(11.0f);    // extractionRateCur
            d.begin(9).f32(9.0f);     // extractionRateInstalled: unchanged
            d.begin(10).f32(50.0f);   // hopperContentsCur
            d.begin(11).u32(5000);    // hopperContentsMax
            d.begin(12).u8(3);        // hopperContentsModified
            d.begin(5).i64(1003);     // selected pool
            d.begin(0).u8(3);         // resourcePoolsModified: unchanged
            feedDelta(*ui, d.finish());
        }
        CHECK_EQ(rig.active.count, 1);
        CHECK(!ui->getActive());
        CHECK_EQ(rig.extractionRate.count, 1);
        CHECK_EQ(rig.hopper.count, 2);
        CHECK_EQ(rig.hopperMax.count, 1);
        CHECK_EQ(rig.resourcePool.count, 1);
        CHECK_EQ(rig.resourcePoolsModified.count, 0);
        CHECK_EQ(ui->getHopperContentsMax(), 5000);
        CHECK_EQ(ui->getSelectedResourcePool().getValue(), 1003);

        // a vector delta: INSERT 1004 at index 3, ERASE index 0 (after the baseline: command count 2, baseline update counter 0)
        {
            DeltaBuilder d;
            Enc &e = d.begin(1);
            e.u32(2); e.u32(2);   // two commands; the sender baseline counter after them is 2
            e.u8(1); e.u16(3); e.i64(1004);   // INSERT
            e.u8(0); e.u16(0);                // ERASE
            feedDelta(*ui, d.finish());
        }
        CHECK_EQ(ui->getResourcePools().size(), static_cast<size_t>(3));
        CHECK_EQ(ui->getResourcePools()[0].getValue(), 1002);
        CHECK_EQ(ui->getResourcePools()[2].getValue(), 1004);
        CHECK(ui->hasResourcePool(NetworkId(1004)) && !ui->hasResourcePool(NetworkId(1001)));

        // the profile output of the insert / erase hooks (s_profileNetworkTraffic, off by default)
        CHECK(!ClientInstallationSynchronizedUi::getProfileNetworkTraffic());
        FoundationDebug::setReportSink(&captureSink);
        g_reportText.clear();
        {
            DeltaBuilder d;
            Enc &e = d.begin(1);
            e.u32(1); e.u32(3);
            e.u8(1); e.u16(0); e.i64(777);
            feedDelta(*ui, d.finish());
        }
        CHECK(g_reportText.empty());
        ClientInstallationSynchronizedUi::setProfileNetworkTraffic(true);
        {
            DeltaBuilder d;
            Enc &e = d.begin(1);
            e.u32(1); e.u32(4);
            e.u8(1); e.u16(0); e.i64(778);   // INSERT at 0
            feedDelta(*ui, d.finish());
        }
        CHECK(g_reportText.find("Inserted the 0th pool 778") != std::string::npos);
        g_reportText.clear();
        {
            DeltaBuilder d;
            Enc &e = d.begin(3);
            e.u32(1); e.u32(1);
            e.u8(1); e.u16(2); e.str("gold");
            feedDelta(*ui, d.finish());
        }
        CHECK(g_reportText.find("Inserted the 2th name gold") != std::string::npos);
        ClientInstallationSynchronizedUi::setProfileNetworkTraffic(false);
        FoundationDebug::setReportSink(0);

        delete ui;
        delete owner;
        delete t;
    }

    // ---- the install bindings, FactoryObject, BattlefieldMarkerObject ----------------------------------------------------------------------
    std::map<int64_t, Object *> &idMap()
    {
        static std::map<int64_t, Object *> m;
        return m;
    }

    void installIdHooks()
    {
        ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { idMap()[o->getNetworkId().getValue()] = o; };
        ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o)
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(o->getNetworkId().getValue());
            if (i != idMap().end() && i->second == o)
                idMap().erase(i);
        };
        ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * {
            std::map<int64_t, Object *>::iterator i = idMap().find(id.getValue());
            return i == idMap().end() ? 0 : i->second;
        };
    }

    void testInstallAndObjects()
    {
        std::printf("-- StructureInstall, FactoryObject, BattlefieldMarkerObject\n");
        ClientObjectExternals::resetHooks();
        StructureInstall::installStructures();

        // InstallationObject gets its synchronized ui from the hook
        ClientInstallationObjectTemplate *it = new ClientInstallationObjectTemplate("object/installation/test/shared_unit.iff");
        InstallationObject *installation = new InstallationObject(it);
        CHECK(installation->getClientSynchronizedUi() != 0);
        CHECK(dynamic_cast<ClientInstallationSynchronizedUi *>(installation->getClientSynchronizedUi()) != 0);
        CHECK(dynamic_cast<ClientInstallationSynchronizedUi *>(installation->getClientSynchronizedUi())->getOwner() == installation);
        // the ui package is applied through ClientObject::applyBaselines (package 7)
        {
            const std::vector<uint8_t> baseline = makeBaseline(1, std::vector<int64_t>(), std::vector<int64_t>(), std::vector<std::string>(), std::vector<std::string>(), 0, 1, 3, 1.0f,
                                                               2.0f, 3.0f, 4, 0, std::vector<std::pair<int64_t, float> >(), 9);
            Archive::ByteStream package(baseline.data(), baseline.size());
            installation->applyBaselines(ClientObject::PI_ui, package);
            ClientInstallationSynchronizedUi *ui = dynamic_cast<ClientInstallationSynchronizedUi *>(installation->getClientSynchronizedUi());
            CHECK(ui->getActive());
            CHECK_EQ(ui->getExtractionRateMax(), 3);
            CHECK_EQ(static_cast<int>(ui->getCondition()), 9);
        }
        delete installation;
        delete it;

        // the object factory creates the classes of this library
        ClientFactoryObjectTemplate *ft = new ClientFactoryObjectTemplate("object/factory/test/shared_unit.iff");
        Object *crateObject = ClientObjectFactory::create(ClientObjectFactory::K_Factory, ft);
        CHECK(crateObject != 0);
        FactoryObject *crate = dynamic_cast<FactoryObject *>(crateObject);
        CHECK(crate != 0);
        ClientBattlefieldMarkerObjectTemplate *bt = new ClientBattlefieldMarkerObjectTemplate("object/battlefield_marker/test/shared_unit.iff");
        Object *markerObject = ClientObjectFactory::create(ClientObjectFactory::K_BattlefieldMarker, bt);
        CHECK(dynamic_cast<BattlefieldMarkerObject *>(markerObject) != 0);
        CHECK(dynamic_cast<TangibleObject *>(markerObject) != 0);
        delete markerObject;
        delete bt;

        // an empty crate has no contents
        CHECK(crate->getContainedTemplateName() == 0);
        CHECK(crate->getContainedObjectTemplate() == 0);
        CHECK(crate->getContainedObject() == 0);

        // a crate with a count but no volume container still answers NULL (the original would fault)
        {
            Archive::ByteStream delta;
            Archive::put(delta, static_cast<uint16_t>(1));
            Archive::put(delta, static_cast<uint16_t>(7));
            Archive::put(delta, static_cast<int32_t>(2));
            Archive::ReadIterator ri = delta.begin();
            crate->applyDeltas(ClientObject::PI_shared, ri);
            CHECK_EQ(crate->getCount(), 2);
            CHECK(crate->getContainedObject() == 0);
        }

        // with a volume container: the first item decides
        installIdHooks();
        crate->setNetworkId(NetworkId(5001));
        crate->addProperty(*new ContainedByProperty(*crate, 0));
        VolumeContainer *volume = new VolumeContainer(*crate, VolumeContainer::VL_NoVolumeLimit);
        crate->addProperty(*volume);
        ClientTangibleObjectTemplate *itemTemplate = new ClientTangibleObjectTemplate("object/tangible/test/shared_item.iff");
        TangibleObject *item = new TangibleObject(itemTemplate);
        item->setNetworkId(NetworkId(5002));
        item->addProperty(*new ContainedByProperty(*item, 0));
        item->addProperty(*new VolumeContainmentProperty(*item, 1));
        Container::ContainerErrorCode error = Container::CEC_Success;
        CHECK(volume->add(*item, error, false));
        CHECK(crate->getContainedObject() == item);
        CHECK(crate->getContainedObjectTemplate() == item->getObjectTemplate());
        CHECK(crate->getContainedTemplateName() != 0 && std::strcmp(crate->getContainedTemplateName(), item->getTemplateName()) == 0);

        // count 0 hides the contents again
        {
            Archive::ByteStream delta;
            Archive::put(delta, static_cast<uint16_t>(1));
            Archive::put(delta, static_cast<uint16_t>(7));
            Archive::put(delta, static_cast<int32_t>(0));
            Archive::ReadIterator ri = delta.begin();
            crate->applyDeltas(ClientObject::PI_shared, ri);
            CHECK(crate->getContainedObject() == 0 && crate->getContainedTemplateName() == 0 && crate->getContainedObjectTemplate() == 0);
        }
        Container::ContainerErrorCode removeError = Container::CEC_Success;
        volume->remove(*item, removeError);
        delete item;
        delete itemTemplate;
        delete crate;
        delete ft;
    }

    // ---- TurretObject -----------------------------------------------------------------------------------------------------------------------
    struct FakeProjectile : public Object
    {
        FakeProjectile() : Object() {}
        static int s_deleted;
        virtual ~FakeProjectile() { ++s_deleted; }
    };
    int FakeProjectile::s_deleted = 0;

    struct ProjectileLog
    {
        int created = 0;
        bool lastMiss = false;
        bool lastFlag = true;
        int expiration = 0, facing = 0, speed = 0, target = 0, world = 0;
        float lastExpiration = 0.0f, lastSpeed = 0.0f;
        Vector from, to;
        const Object *lastTarget = 0;
    };
    ProjectileLog g_log;
    struct WorldProjectile : public FakeProjectile
    {
        virtual void addToWorld() { ++g_log.world; }
    };

    Object *createProjectile(const ClientWeaponObjectTemplate &, bool miss, bool flag)
    {
        ++g_log.created;
        g_log.lastMiss = miss;
        g_log.lastFlag = flag;
        return new WorldProjectile;
    }

    void testTurret()
    {
        std::printf("-- TurretObject\n");
        TurretObject::Externals &ext = TurretObject::externals();
        ext.createProjectile = &createProjectile;
        ext.projectileSetExpirationTime = [](Object &, float v) { ++g_log.expiration; g_log.lastExpiration = v; };
        ext.projectileSetFacing = [](Object &, CellProperty *, const Vector &from, const Vector &to) { ++g_log.facing; g_log.from = from; g_log.to = to; };
        ext.projectileSetSpeed = [](Object &, float v) { ++g_log.speed; g_log.lastSpeed = v; };
        ext.projectileSetTarget = [](Object &, const Object *t) { ++g_log.target; g_log.lastTarget = t; };

#if defined(_M_IX86)   // the original's 32-bit size; x64 has 8-byte pointers (the layout asserts cover the portable part)
        CHECK_EQ(sizeof(TurretObject), static_cast<size_t>(0x108));   // Object 0xa0 + 0x68 bytes of members
#endif

        TurretObject *turret = new TurretObject(2.0f);
        Object *barrel = new Object;
        turret->setBarrel(barrel, -0.5f, 0.5f, 1.0f);
        CHECK(turret->getBarrel() == barrel);
        ClientWeaponObjectTemplate *wt = new ClientWeaponObjectTemplate("object/weapon/test/shared_turret.iff");
        wt->addReference();   // the turret releases its reference in the destructor; keep the template alive for the test
        Transform muzzle;
        muzzle.setPosition_p(Vector(0.0f, 0.0f, 1.0f));
        turret->setWeapon(wt, muzzle, 30.0f, 4.0f);

        // no projectile: alter does nothing but Object::alter
        CHECK_EQ(turret->alter(0.1f), 0.0f);
        CHECK_EQ(g_log.created, 0);

        // a target dead ahead (+z): the projectile is released at once, with the barrel hardpoint as the origin
        Object *target = new Object;
        target->setPosition_p(Vector(0.0f, 0.0f, 50.0f));
        const Object *const fired = turret->fire(target, true);
        CHECK(fired != 0 && fired == turret->getProjectile());
        CHECK_EQ(g_log.created, 1);
        CHECK(!g_log.lastMiss && !g_log.lastFlag);   // createProjectile(template, !hit, false)
        CHECK(turret->getTarget() == target);
        const float result = turret->alter(0.1f);
        CHECK_EQ(result, 0.0f);
        CHECK_EQ(g_log.world, 1);
        CHECK(turret->getProjectile() == 0);   // the watcher let go: the world owns the projectile now
        CHECK_EQ(g_log.expiration, 1); CHECK_EQ(g_log.lastExpiration, 4.0f);
        CHECK_EQ(g_log.speed, 1); CHECK_EQ(g_log.lastSpeed, 30.0f);
        CHECK_EQ(g_log.facing, 1);
        CHECK(g_log.lastTarget == target);
        CHECK(std::fabs(g_log.from.z - 1.0f) < 1e-5f && std::fabs(g_log.from.x) < 1e-5f);
        CHECK(std::fabs(g_log.to.z - 50.0f) < 1e-5f);

        // a target off to the side: the yaw is limited to 2 rad/s * dt and the projectile is held while the barrel does not point at the target
        const int createdBefore = g_log.created;
        target->setPosition_p(Vector(50.0f, 0.0f, 0.0f));   // 90 degrees to the right
        turret->fire(target, false);
        CHECK(g_log.lastMiss);
        CHECK_EQ(g_log.created, createdBefore + 1);
        turret->alter(0.1f);
        CHECK(turret->getProjectile() != 0);   // still held
        CHECK_EQ(g_log.world, 1);
        const Vector kAfter = turret->getObjectFrameK_w();
        CHECK(std::fabs(std::atan2(kAfter.x, kAfter.z) - 0.2f) < 1e-4f);   // yawed by 2.0 * 0.1
        // the barrel is a separate (unattached) object here: it never yaws with the turret, so it keeps pointing along +z and the shot is held until the
        // barrel itself faces the target
        // (the target lies on the barrel's +x axis: no pitch, the dot with +z stays 0, so the shot is held on every frame)
        for (int i = 0; i < 40; ++i)
            turret->alter(0.1f);
        CHECK(turret->getProjectile() != 0);
        CHECK_EQ(g_log.world, 1);

        // a target that is gone: the held projectile is deleted
        delete target;
        const int deletedBefore = FakeProjectile::s_deleted;
        if (turret->getProjectile())
        {
            turret->alter(0.1f);
            CHECK(turret->getProjectile() == 0);
            CHECK_EQ(FakeProjectile::s_deleted, deletedBefore + 1);
        }

        // fire() with no weapon template creates nothing
        TurretObject *bare = new TurretObject(1.0f);
        CHECK(bare->fire(0, true) == 0);
        delete bare;

        // in the client the barrel is a child of the turret: the destructor detaches it (which needs an attached object) before deleting it
        turret->addChildObject_o(barrel);
        CHECK(barrel->getAttachedTo() == turret);
        CHECK_EQ(turret->getNumberOfChildObjects(), 1);
        delete turret;   // releases the weapon template reference, detaches and deletes the barrel
        delete wt;
    }
}

#include "lot_unit.inc"
#include "outline_unit.inc"

#include <windows.h>
static LONG WINAPI reportCrash(EXCEPTION_POINTERS *info)
{
    std::printf("CRASH exception %08lx at %p (module base %p, access address %p)\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, static_cast<void *>(GetModuleHandleA(0)),
                info->ExceptionRecord->NumberParameters > 1 ? reinterpret_cast<void *>(info->ExceptionRecord->ExceptionInformation[1]) : static_cast<void *>(0));
    std::fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main()
{
    SetUnhandledExceptionFilter(&reportCrash);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ConfigSharedObject::installDefaults();
    Object::install(false);   // the pool of the world transforms of attached objects (child objects)
    Transform::useSseMultiply(false);   // heap objects are not 16 byte aligned; the x87 multiply is the one the client uses on them
    //   the multiply function pointer (Object::addChildObject_p concatenates transforms)
    void (*const tests[])() = {&testSynchronizedUi,        &testInstallAndObjects,       &testTurret,
                               &lotunit::testStructureFootprint, &lotunit::testLotManager, &lotunit::testNotifications,
                               &outlineunit::testInstall,  &outlineunit::testEdgeGeometry, &outlineunit::testFootprintObject,
                               &outlineunit::testOutlineObject, &outlineunit::testPathObject, &outlineunit::testNotifications};
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i)
    {
        try
        {
            tests[i]();
        }
        catch (const std::exception &e)
        {
            std::printf("EXCEPTION in test %d: %s\n", static_cast<int>(i), e.what());
            CHECK(false);
        }
    }
    std::printf("structure_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
