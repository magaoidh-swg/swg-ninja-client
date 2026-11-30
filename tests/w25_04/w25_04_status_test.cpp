// w25_04_status_test -- the condition of a vehicle in the status / target window.
//
// A swoop bike from a deed is a CreatureObject (object type 'SCOT') of game object type GOT_vehicle_hover 0x10001 whose condition is the TangibleObject hit points
// (TANO3: damageTaken, maxHitPoints), not the HAM.  SwgCuiStatusGround::update sends such a creature to updateNonCreature, which reads the hit points from the
// object (max, damage taken) and shows them as the one bar.  The production describeTarget of the ground HUD (GroundHudBindings) left a creature's hit
// points at 0 / 0, so the window showed "0/0 (0)" with an empty bar for a vehicle.  The test builds the vehicle from a Core3 style TANO3 baseline (the
// byte layout of TangibleObjectMessage3: complexity, string id, name, volume, customization, components, options bitmask, use count, condition damage, max condition, visible),
// takes the production describeTarget through GroundHudBindings::install and drives a real SwgCuiStatusGround page with it.
#include "TestHarness.h"

#include "AbstractFile.h"
#include "Archive.h"
#include "ByteStream.h"
#include "Callback.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientTangibleObjectTemplate.h"
#include "ConfigFile.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "CuiCoreTestSupport.h"
#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "Fatal.h"
#include "GroundHudBindings.h"
#include "LocalMachineOptionManager.h"
#include "LocalizationManager.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "SharedObjectTemplate.h"
#include "StringId.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiStatusGround.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "UIVolumePage.h"
#include "W821Support.h"

#include <cstdint>
#include <cstdio>
#include <string>

using namespace W821;

// the game object type of a test template (private in SharedObjectTemplate, same idiom as the other object tests)
template <typename Tag, typename Tag::type Member> struct PrivateAccess { friend typename Tag::type privateMember(Tag) { return Member; } };
struct GameObjectTypeTag { typedef IntegerParam SharedObjectTemplate::*type; friend type privateMember(GameObjectTypeTag); };
template struct PrivateAccess<GameObjectTypeTag, &SharedObjectTemplate::m_gameObjectType>;

namespace
{
    typedef SwgCuiHudServices::TargetInfo TargetInfo;

    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    void collect()
    {
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ---- a Core3 style TANO3 baseline (the shared package of a vehicle) ----------------------------------------------------------------------------------------
    // Strings are the Archive forms (an ascii string: u16 length + bytes; a unicode string: u32 length + UTF-16).  The bytes follow Core3's TangibleObjectMessage3 (11 operands).  The CREO3 tail (posture, faction rank, creature link,
    // height, shock wounds, state bitmask, wounds) follows for a creature, the 7 more operands of CreatureObjectMessage3.
    Archive::ByteStream vehicleBaseline3(int conditionDamage, int maxCondition, uint32_t optionsBitmask, uint64_t states)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(0x12));    // operand count: 11 of TANO3 + 7 of CREO3
        Archive::put(s, 1.0f);                           // complexity
        Archive::put(s, std::string("monster_name"));    // StringId: table, 0, name
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, std::string("speederbike_swoop"));
        Archive::put(s, std::u16string());                // custom name
        Archive::put(s, static_cast<int32_t>(1));        // volume
        Archive::put(s, std::string());                   // customization string
        Archive::put(s, static_cast<uint32_t>(0));       // visible components: size, update counter
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(optionsBitmask));
        Archive::put(s, static_cast<int32_t>(0));        // use count
        Archive::put(s, static_cast<int32_t>(conditionDamage));
        Archive::put(s, static_cast<int32_t>(maxCondition));
        Archive::put(s, static_cast<uint8_t>(1));        // visible
        Archive::put(s, static_cast<uint8_t>(0));        // posture
        Archive::put(s, static_cast<uint8_t>(0));        // faction rank
        Archive::put(s, static_cast<int64_t>(0));        // creature link id
        Archive::put(s, 1.0f);                           // height
        Archive::put(s, static_cast<int32_t>(0));        // shock wounds
        Archive::put(s, static_cast<uint64_t>(states));  // state bitmask
        // wounds: size, update counter, the values.  Core3 fills the wound list of every creature, a vehicle too, with 9 zeros (CreatureObjectImplementation::loadTemplateData);
        // the list was sent empty here, so describeTarget's HAM reads (9 attributes) asserted in AutoDeltaVector::get in Debug and read past the end in Release
        Archive::put(s, static_cast<uint32_t>(9));
        Archive::put(s, static_cast<uint32_t>(0));
        for (int i = 0; i < 9; ++i)
            Archive::put(s, static_cast<int32_t>(0));
        return s;
    }

    ClientCreatureObjectTemplate *g_vehicleTemplate = nullptr;
    ClientCreatureObjectTemplate *g_creatureTemplate = nullptr;
    ClientTangibleObjectTemplate *g_tangibleTemplate = nullptr;
    int64_t g_nextId = 5000;

    CreatureObject *makeCreature(ClientCreatureObjectTemplate *t)
    {
        CreatureObject *const c = dynamic_cast<CreatureObject *>(t->createObject());
        c->setNetworkId(NetworkId(g_nextId++));
        return c;
    }

    void applyBaseline3(CreatureObject &c, const Archive::ByteStream &baseline)
    {
        Archive::ReadIterator ri = baseline.begin();
        c.applyBaselines(ClientObject::PI_shared, ri);
    }

    // the status page of the retail layout (see tests/hudGroundChat)
    const char *const kStatusDoc =
        "<Page Name='top' Size='800,600'><Page Name='status' Size='300,100'>"
        "<Data Name='CodeData' pageH='bars.barH' pageM='bars.barM' pageA='bars.barA' textName='textName' iconPosture='iconPosture' iconDifficulty='iconDifficulty' "
        "volumeStates='states' sampleStateIcon='sampleStateIcon' directionArrow='arrow'/>"
        "<Text Name='textName' Size='100,20'/><Image Name='iconPosture' Size='16,16'/><Image Name='iconDifficulty' Size='16,16'/><Image Name='arrow' Size='16,16'/>"
        "<Image Name='sampleStateIcon' Size='16,16'/><Page Name='states' Size='100,20'></Page>"
        "<Page Name='bars' Size='300,60'>@BARS@</Page></Page></Page>";

    std::string statusDoc()
    {
        std::string doc = kStatusDoc;
        const std::string bars = barXml("barH") + barXml("barM") + barXml("barA");
        doc.replace(doc.find("@BARS@"), 6, bars);
        return doc;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testBaseline()
    {
        std::printf("-- the Core3 baseline of a swoop bike\n");
        CreatureObject *const swoop = makeCreature(g_vehicleTemplate);
        applyBaseline3(*swoop, vehicleBaseline3(250, 1500, 0x1080, 0));
        CHECK_EQ(swoop->getMaxHitPoints(), 1500);
        CHECK_EQ(swoop->getDamageTaken(), 250);
        CHECK_EQ(static_cast<unsigned long>(swoop->getCondition()), 0x1080ul);   // MOUNT (0x1000) | 0x80
        CHECK_EQ(swoop->getGameObjectType(), 0x10001);
        delete swoop;
    }

    void testDescribeTarget()
    {
        std::printf("-- the production describeTarget of the ground HUD\n");
        CreatureObject *const swoop = makeCreature(g_vehicleTemplate);
        applyBaseline3(*swoop, vehicleBaseline3(250, 1500, 0x1080, 0));
        TargetInfo info;
        CHECK(SwgCuiHudServices::services().describeTarget != nullptr);
        if (!SwgCuiHudServices::services().describeTarget)
            return;
        CHECK(SwgCuiHudServices::services().describeTarget(swoop->getNetworkId(), info));
        CHECK(info.exists);
        CHECK_EQ(info.objectType, SwgCuiHudServices::kCreatureObjectType);   // 'SCOT': a creature ...
        CHECK(info.isCreature);
        CHECK(info.isVehicle);                                               // ... that is a vehicle (GameObjectTypes::isTypeOf(type, 0x10000))
        CHECK_EQ(info.maxHitPoints, 1500);
        CHECK_EQ(info.hitPoints, 1250);

        // a creature that is no vehicle shows its HAM: the hit points are not used (the window takes updateCreature)
        CreatureObject *const bantha = makeCreature(g_creatureTemplate);
        applyBaseline3(*bantha, vehicleBaseline3(0, 0, 0, 0));
        CHECK(SwgCuiHudServices::services().describeTarget(bantha->getNetworkId(), info));
        CHECK(info.isCreature);
        CHECK(!info.isVehicle);
        CHECK_EQ(info.maxHitPoints, 0);

        // a tangible that is no creature (a ship, a building ...): the hit points as before
        TangibleObject *const crate = new TangibleObject(g_tangibleTemplate);
        crate->setNetworkId(NetworkId(g_nextId++));
        crate->setMaxHitPoints(1000);
        crate->setDamageTaken(400);
        CHECK(SwgCuiHudServices::services().describeTarget(crate->getNetworkId(), info));
        CHECK(!info.isCreature);
        CHECK(info.isTangible);
        CHECK_EQ(info.maxHitPoints, 1000);
        CHECK_EQ(info.hitPoints, 600);

        delete crate;
        delete bantha;
        delete swoop;
    }

    void testStatusWindow()
    {
        std::printf("-- the status window of a vehicle\n");
        UIPage *const page = loadPage(statusDoc(), "status");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiStatusGround *const status = new SwgCuiStatusGround(*page);
        status->fetch();
        CHECK(status->getBar(0) && status->getBar(1) && status->getBar(2));
        if (!(status->getBar(0) && status->getBar(1) && status->getBar(2)))
            return;

        CreatureObject *const swoop = makeCreature(g_vehicleTemplate);
        applyBaseline3(*swoop, vehicleBaseline3(250, 1500, 0x1080, 0));
        status->setTargetId(swoop->getNetworkId());
        status->update(0.1f);

        // the one bar: the hit points left, the whole bar scaled by the maximum; the attribute bars of a creature (action, mind) are off
        CHECK(status->getBar(0)->isActive());
        CHECK(!status->getBar(1)->isActive());
        CHECK(!status->getBar(2)->isActive());
        CHECK_STR(N(status->getBar(0)->getValueText()->GetLocalText()).c_str(), "1250");
        CHECK_STR(N(status->getBar(0)->getPage().GetLocalTooltip()).c_str(), "1250/1500 (1500)");
        // a vehicle target is a creature object (type SCOT), so the bar takes the colour of the health attribute: red
        UIPage *const current = child(status->getBar(0)->getPage(), "frame.current");
        CHECK(current != nullptr);
        if (current)
            CHECK(current->GetColor() == UIColor(255, 0, 0, 255));

        // the damage taken changes (a delta): the bar follows
        swoop->setDamageTaken(900);
        status->update(0.1f);
        CHECK_STR(N(status->getBar(0)->getValueText()->GetLocalText()).c_str(), "600");
        CHECK_STR(N(status->getBar(0)->getPage().GetLocalTooltip()).c_str(), "600/1500 (1500)");
        swoop->setDamageTaken(1500);
        status->update(0.1f);
        CHECK_STR(N(status->getBar(0)->getPage().GetLocalTooltip()).c_str(), "0/1500 (1500)");

        status->release();
        collect();
        delete swoop;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (!LocalizationManager::isInstalled())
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
        Transform::install();
        Callback::install();
        CurrentUserOptionManager::install();
        LocalMachineOptionManager::install();
        if (!Object::isInstalled())
            Object::install(false);
        ObjectExternals::installSharedObjectHooks();
        CreatureBuildingInstall::installCreatureBuilding();
        ClientObjectExternals::resetHooks();

        g_vehicleTemplate = new ClientCreatureObjectTemplate("object/mobile/vehicle/shared_w25_04_swoop.iff");
        (g_vehicleTemplate->*privateMember(GameObjectTypeTag())).setValue(0x10001);   // GOT_vehicle_hover
        g_creatureTemplate = new ClientCreatureObjectTemplate("object/mobile/shared_w25_04_bantha.iff");
        (g_creatureTemplate->*privateMember(GameObjectTypeTag())).setValue(0x401);
        g_tangibleTemplate = new ClientTangibleObjectTemplate("object/tangible/test/shared_w25_04_crate.iff");

        CuiMediatorHost::reset();
        SwgCuiHudServices::reset();
        ConfigFile config;
        config.loadString("[ClientGame]\n\tdisableMovementInventoryOverload=5\n\tdebugPrint=1\n\thudDisabled=0\n", ".", "<status test>");
        GroundHudBindings::install(config);

        testBaseline();
        testDescribeTarget();
        testStatusWindow();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    std::printf("w25_04_status_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
