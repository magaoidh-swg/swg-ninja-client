// w25_04_vehicle_unit_test -- the vehicle path of the creature code with hand derived expectations (no assets, no executable image):
//   * CreatureObject::getRunSpeed / getWalkSpeed / getTurnRate / getAcceleration of a ridden hover vehicle come from the VehicleHoverDynamics of
//     its saddle object (SaddleManager::getSaddleObjectFromMount -> the dynamics at Object +0x30 -> the checked cast to VehicleHoverDynamics): run = scale * percent * the
//     dynamics' maximum speed, walk = half of that, turn rate = degrees(interpolation of the turn rates by speed / maximum speed, limited to 1) * turn scale, acceleration =
//     interpolation of the accelerations * acceleration percent (no acceleration scale); without a saddle, without hover dynamics, unmounted, with the override bypass or for a
//     creature that is no vehicle the template values apply.
//   * TangibleObject::filterLocalizedName decorates the name of a vehicle without hit points ("(destroyed) %TU") or disabled ("(disabled) %TU"), CreatureObject::
//     filterLocalizedName the name of a corpse ("corpse of %TU"); VehicleHoverBinding::install binds the hook (prose formatter) and the real strings are formatted.
#include "TestHarness.h"

#include "AbstractFile.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "CellProperty.h"
#include "CreatureBuildingInstall.h"
#include "CreatureMountExternals.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "SharedCreatureObjectTemplate.h"
#include "SharedObjectTemplate.h"
#include "TangibleNameDecoration.h"
#include "Transform.h"
#include "TreeFileFactory.h"
#include "UnicodeUtils.h"
#include "VehicleHoverBinding.h"
#include "VehicleHoverDynamics.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// the private template parameters the test sets (an explicit instantiation may name private members)
template <typename Tag, typename Tag::type Member> struct PrivateAccess { friend typename Tag::type privateMember(Tag) { return Member; } };
struct GameObjectTypeTag { typedef IntegerParam SharedObjectTemplate::*type; friend type privateMember(GameObjectTypeTag); };
template struct PrivateAccess<GameObjectTypeTag, &SharedObjectTemplate::m_gameObjectType>;
struct TurnRateTag { typedef FloatParam (SharedCreatureObjectTemplate::*type)[2]; friend type privateMember(TurnRateTag); };
template struct PrivateAccess<TurnRateTag, &SharedCreatureObjectTemplate::m_turnRate>;
struct AccelerationTag { typedef FloatParam (SharedCreatureObjectTemplate::*type)[2]; friend type privateMember(AccelerationTag); };
template struct PrivateAccess<AccelerationTag, &SharedCreatureObjectTemplate::m_acceleration>;

// the friend of CreatureObject: the values the server's baselines would set
struct CreatureObjectTestAccess
{
    static void setValues(CreatureObject &c, float walk, float run, float movementPercent, float accelPercent)
    {
        c.m_walkSpeed.set(walk);
        c.m_runSpeed.set(run);
        c.m_movementPercent.set(movementPercent);
        c.m_accelPercent.set(accelPercent);
    }
};

namespace
{
    // a hover dynamics whose parameters the test sets
    struct TestHover : public VehicleHoverDynamics
    {
        explicit TestHover(Object *owner) : VehicleHoverDynamics(owner, 0.0f, 0.5f) {}
        virtual ~TestHover() {}
        void setParameters(float speedMax, float turnRateMin, float turnRateMax, float accelMin, float accelMax)
        {
            m_speedMax = speedMax;
            m_turnRateMin = turnRateMin;
            m_turnRateMax = turnRateMax;
            m_accelMin = accelMin;
            m_accelMax = accelMax;
        }
    };

    struct PlainDynamics : public Dynamics
    {
        explicit PlainDynamics(Object *owner) : Dynamics(owner) {}
        virtual float alter(float) { return 0.0f; }
    };

    Object *g_saddle = nullptr;
    Object *saddleHook(Object &) { return g_saddle; }

    ClientCreatureObjectTemplate *g_template = nullptr;

    void setGameObjectType(int type) { (g_template->*privateMember(GameObjectTypeTag())).setValue(type); }

    bool nearly(double a, double b, double relative = 1.0e-12) { return std::fabs(a - b) <= relative * std::fmax(1.0, std::fmax(std::fabs(a), std::fabs(b))); }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        if (!Object::isInstalled())
            Object::install(false);
        ObjectExternals::installSharedObjectHooks();
        CreatureBuildingInstall::installCreatureBuilding();
        ClientObjectExternals::resetHooks();
        g_template = new ClientCreatureObjectTemplate("object/creature/test/shared_w25_04.iff");
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testHoverGetters()
    {
        std::printf("-- the speeds, turn rate and acceleration of a ridden hover vehicle\n");
        setGameObjectType(0);   // (the CreatureObject constructor looks at the type of vehicles)
        CreatureObject *const vehicle = dynamic_cast<CreatureObject *>(g_template->createObject());
        CHECK(vehicle != nullptr);
        if (!vehicle)
            return;
        // the template: turn rate 90 / 45 degrees per second (index 1 = at walking speed or slower, index 0 = faster), acceleration 3 / 1.5
        FloatParam(&turnParams)[2] = g_template->*privateMember(TurnRateTag());
        FloatParam(&accelParams)[2] = g_template->*privateMember(AccelerationTag());
        turnParams[0].setValue(45.0f);
        turnParams[1].setValue(90.0f);
        accelParams[0].setValue(1.5f);
        accelParams[1].setValue(3.0f);
        setGameObjectType(0x10001);   // GOT_vehicle_hover

        // the creature's own values: walk 3, run 6, movement scale 1.5, percent 0.5, turn scale 2, acceleration scale 4, percent 0.75
        CreatureObjectTestAccess::setValues(*vehicle, 3.0f, 6.0f, 0.5f, 0.75f);
        vehicle->setMovementScale(1.5f);
        vehicle->setTurnScale(2.0f);
        vehicle->setAccelScale(4.0f);

        // the saddle object with hover dynamics: maximum speed 10, turn rate 0.5 .. 2.5 radians per second, acceleration 2 .. 10
        Object saddle;
        TestHover *const hover = new TestHover(&saddle);
        hover->setParameters(10.0f, 0.5f, 2.5f, 2.0f, 10.0f);
        saddle.setDynamics(hover);
        CreatureMountExternals::hooks().getSaddleObject = &saddleHook;
        g_saddle = &saddle;
        const double toDegrees = 180.0 / 3.1415927410125732;

        // not mounted: the creature's own values
        CHECK(!vehicle->hasState(CreatureObject::S_mountedCreature));
        CHECK(nearly(vehicle->getRunSpeedExact(false), 1.5 * 0.5 * 6.0));        // 4.5
        CHECK(nearly(vehicle->getWalkSpeedExact(false), 1.5 * 0.5 * 3.0));       // 2.25
        CHECK(nearly(vehicle->getTurnRateExact(2.0f, false), 90.0 * 2.0));       // speed 2 <= walk speed 2.25: the walking turn rate times the turn scale
        CHECK(nearly(vehicle->getTurnRateExact(3.0f, false), 45.0 * 2.0));       // faster than walking
        CHECK(nearly(vehicle->getAccelerationExact(2.0f, false), 3.0 * 0.75 * 4.0));
        CHECK(nearly(vehicle->getAccelerationExact(3.0f, false), 1.5 * 0.75 * 4.0));

        // ridden: the dynamics decide
        vehicle->setStates(static_cast<uint64_t>(1) << CreatureObject::S_mountedCreature);
        CHECK(vehicle->hasState(CreatureObject::S_mountedCreature));
        CHECK(nearly(vehicle->getRunSpeedExact(false), 1.5 * 0.5 * 10.0));        // 7.5
        CHECK(nearly(vehicle->getWalkSpeedExact(false), 1.5 * 0.5 * 5.0));        // 3.75: half of the dynamics' maximum speed
        CHECK(vehicle->getRunSpeed(false) == 7.5f);
        CHECK(vehicle->getWalkSpeed(false) == 3.75f);
        CHECK(nearly(vehicle->getMinimumMovementSpeed(false), 3.75));
        // turn rate: the interpolation parameter is speed / maximum speed (limited to 1); degrees = radians * 180 / pi; times the turn scale
        CHECK(nearly(vehicle->getTurnRateExact(0.0f, false), 0.5 * toDegrees * 2.0));                       // the minimum
        CHECK(nearly(vehicle->getTurnRateExact(5.0f, false), (0.5 + (2.5 - 0.5) * 0.5) * toDegrees * 2.0));   // half way
        CHECK(nearly(vehicle->getTurnRateExact(10.0f, false), 2.5 * toDegrees * 2.0));                      // the maximum
        CHECK(nearly(vehicle->getTurnRateExact(25.0f, false), 2.5 * toDegrees * 2.0));                      // above the maximum speed: limited
        CHECK(vehicle->getTurnRate(5.0f, false) == static_cast<float>((0.5 + (2.5 - 0.5) * 0.5) * toDegrees * 2.0));
        // acceleration: the interpolation times the acceleration percent, NOT the acceleration scale
        CHECK(nearly(vehicle->getAccelerationExact(0.0f, false), 2.0 * 0.75));
        CHECK(nearly(vehicle->getAccelerationExact(5.0f, false), (2.0 + (10.0 - 2.0) * 0.5) * 0.75));       // 4.5
        CHECK(nearly(vehicle->getAccelerationExact(10.0f, false), 10.0 * 0.75));
        CHECK(nearly(vehicle->getAccelerationExact(40.0f, false), 10.0 * 0.75));
        CHECK(vehicle->getAcceleration(5.0f, false) == 4.5f);

        // the override bypass (VehicleHoverDynamicsClient::alter reads the creature's own values this way)
        CHECK(nearly(vehicle->getRunSpeedExact(true), 1.5 * 0.5 * 6.0));
        CHECK(nearly(vehicle->getWalkSpeedExact(true), 1.5 * 0.5 * 3.0));
        CHECK(nearly(vehicle->getTurnRateExact(2.0f, true), 90.0 * 2.0));
        CHECK(nearly(vehicle->getAccelerationExact(2.0f, true), 3.0 * 0.75 * 4.0));
        CHECK(nearly(vehicle->getMinimumMovementSpeed(true), 2.25));

        // a vehicle that has not computed its parameters yet (maximum speed 0): no speed, no turn rate (the interpolation returns 0 for a maximum speed that is not positive)
        hover->setParameters(0.0f, 0.5f, 2.5f, 2.0f, 10.0f);
        CHECK(vehicle->getRunSpeedExact(false) == 0.0);
        CHECK(vehicle->getWalkSpeedExact(false) == 0.0);
        CHECK(vehicle->getTurnRateExact(5.0f, false) == 0.0);
        CHECK(vehicle->getAccelerationExact(5.0f, false) == 0.0);
        hover->setParameters(10.0f, 0.5f, 2.5f, 2.0f, 10.0f);

        // no saddle object / a saddle without dynamics / a saddle with dynamics of another kind: the template values
        g_saddle = nullptr;
        CHECK(nearly(vehicle->getRunSpeedExact(false), 4.5));
        CHECK(nearly(vehicle->getWalkSpeedExact(false), 2.25));
        CHECK(nearly(vehicle->getTurnRateExact(2.0f, false), 180.0));
        CHECK(nearly(vehicle->getAccelerationExact(2.0f, false), 9.0));
        Object bareSaddle;
        g_saddle = &bareSaddle;
        CHECK(nearly(vehicle->getRunSpeedExact(false), 4.5));
        CHECK(nearly(vehicle->getTurnRateExact(2.0f, false), 180.0));
        Object plainSaddle;
        plainSaddle.setDynamics(new PlainDynamics(&plainSaddle));
        g_saddle = &plainSaddle;
        CHECK(nearly(vehicle->getRunSpeedExact(false), 4.5));
        CHECK(nearly(vehicle->getWalkSpeedExact(false), 2.25));
        CHECK(nearly(vehicle->getAccelerationExact(2.0f, false), 9.0));

        // a mounted creature that is no vehicle (a dewback): the saddle dynamics are not asked
        g_saddle = &saddle;
        setGameObjectType(0x401);
        CHECK(nearly(vehicle->getRunSpeedExact(false), 4.5));
        CHECK(nearly(vehicle->getWalkSpeedExact(false), 2.25));
        CHECK(nearly(vehicle->getTurnRateExact(2.0f, false), 180.0));
        CHECK(nearly(vehicle->getAccelerationExact(2.0f, false), 9.0));
        // the base GOT_vehicle (0x10000) counts as a vehicle as well
        setGameObjectType(0x10000);
        CHECK(nearly(vehicle->getRunSpeedExact(false), 7.5));

        g_saddle = nullptr;
        CreatureMountExternals::resetHooks();
        saddle.setDynamics(0);
        delete vehicle;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    struct Record
    {
        int calls;
        std::string table, key;
    };
    Record g_record;
    void recordingHook(const TangibleObject &, const char *table, const char *key, Unicode::String &name)
    {
        ++g_record.calls;
        g_record.table = table;
        g_record.key = key;
        name = Unicode::narrowToWide("<") + name + Unicode::narrowToWide(">");
    }

    void testDecorationDecision()
    {
        std::printf("-- which name decoration a vehicle gets\n");
        setGameObjectType(0);   // (the CreatureObject constructor looks at the type of vehicles)
        CreatureObject *const vehicle = dynamic_cast<CreatureObject *>(g_template->createObject());
        CHECK(vehicle != nullptr);
        if (!vehicle)
            return;
        ClientObjectExternals::hooks().tangibleDecorateName = &recordingHook;

        struct Case
        {
            int type;
            int hitPoints;
            unsigned int condition;
            const char *expectedKey;   // NULL: not decorated
        };
        const unsigned int invulnerable = 0x100, disabled = 0x200;
        const Case cases[] = {
            { 0x10001, 0, 0, "vehicle_destroyed_name_prose" },                  // no hit points, not invulnerable: destroyed
            { 0x10000, 0, 0, "vehicle_destroyed_name_prose" },
            { 0x10001, 0, disabled, "vehicle_destroyed_name_prose" },           // (the disabled bit does not matter without hit points)
            { 0x10001, 0, invulnerable, nullptr },                              // invulnerable: neither
            { 0x10001, 0, invulnerable | disabled, nullptr },
            { 0x10001, 1500, 0, nullptr },                                      // healthy
            { 0x10001, 1500, disabled, "vehicle_disabled_name_prose" },         // hit points and the disabled bit: disabled
            { 0x10001, 1, disabled, "vehicle_disabled_name_prose" },
            { 0x10001, 1500, disabled | invulnerable, nullptr },
            { 0x10001, -3, disabled, nullptr },                                 // negative hit points: not disabled (and not "no hit points")
            { 0x10001, -3, 0, nullptr },
            { 0x401, 0, 0, nullptr },                                           // not a vehicle
            { 0x401, 1500, disabled, nullptr },
            { 0x20000, 0, 0, nullptr },
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            setGameObjectType(cases[i].type);
            vehicle->setMaxHitPoints(cases[i].hitPoints);
            vehicle->clearCondition(0xffffffffu);
            vehicle->setCondition(cases[i].condition);
            g_record.calls = 0;
            g_record.key.clear();
            Unicode::String name = Unicode::narrowToWide("Swoop");
            vehicle->TangibleObject::filterLocalizedName(name);
            if (cases[i].expectedKey)
            {
                CHECK_EQ(g_record.calls, 1);
                CHECK_STR(g_record.key.c_str(), cases[i].expectedKey);
                CHECK_STR(g_record.table.c_str(), "shared");
                CHECK_STR(Unicode::wideToNarrow(name).c_str(), "<Swoop>");
            }
            else
            {
                CHECK_EQ(g_record.calls, 0);
                CHECK_STR(Unicode::wideToNarrow(name).c_str(), "Swoop");
            }
        }

        // a corpse: CreatureObject::filterLocalizedName (the visual posture 14), obj_n:corpse_name_prose
        setGameObjectType(0x401);
        vehicle->setMaxHitPoints(0);
        vehicle->clearCondition(0xffffffffu);
        vehicle->setVisualPosture(CreatureObject::P_dead);
        CHECK(vehicle->isDead());
        g_record.calls = 0;
        Unicode::String name = Unicode::narrowToWide("Bantha");
        vehicle->filterLocalizedName(name);
        CHECK_EQ(g_record.calls, 1);
        CHECK_STR(g_record.table.c_str(), "obj_n");
        CHECK_STR(g_record.key.c_str(), "corpse_name_prose");
        CHECK_STR(Unicode::wideToNarrow(name).c_str(), "<Bantha>");
        vehicle->setVisualPosture(CreatureObject::P_upright);
        g_record.calls = 0;
        name = Unicode::narrowToWide("Bantha");
        vehicle->filterLocalizedName(name);
        CHECK_EQ(g_record.calls, 0);

        ClientObjectExternals::resetHooks();
        delete vehicle;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void put32(std::vector<uint8_t> &v, uint32_t x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<uint8_t>(x >> (8 * i)));
    }
    struct Entry
    {
        uint32_t id;
        std::string text, name;
    };
    std::vector<uint8_t> makeStf(const std::vector<Entry> &entries)
    {
        std::vector<uint8_t> v;
        put32(v, 0xabcd);
        v.push_back(1);
        put32(v, 100);
        put32(v, static_cast<uint32_t>(entries.size()));
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, 0);
            put32(v, static_cast<uint32_t>(entries[i].text.size()));
            for (size_t k = 0; k < entries[i].text.size(); ++k)
            {
                v.push_back(static_cast<uint8_t>(entries[i].text[k]));
                v.push_back(0);
            }
        }
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, static_cast<uint32_t>(entries[i].name.size()));
            for (size_t k = 0; k < entries[i].name.size(); ++k)
                v.push_back(static_cast<uint8_t>(entries[i].name[k]));
        }
        return v;
    }

    void testBoundDecoration()
    {
        std::printf("-- the bound name decoration (prose formatter) over string tables with the texts of the client\n");
        MemoryFileFactory *const files = new MemoryFileFactory;
        std::vector<Entry> shared;
        shared.push_back({ 1, "(disabled) %TU", "vehicle_disabled_name_prose" });
        shared.push_back({ 2, "(destroyed) %TU", "vehicle_destroyed_name_prose" });
        files->add("string/en/shared.stf", makeStf(shared));
        std::vector<Entry> objN;
        objN.push_back({ 1, "corpse of %TU", "corpse_name_prose" });
        files->add("string/en/obj_n.stf", makeStf(objN));
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(files, locales, false);

        ClientObjectExternals::resetHooks();
        VehicleHoverBinding::install();
        CHECK(ClientObjectExternals::hooks().tangibleDecorateName == &TangibleNameDecoration::decorate);

        setGameObjectType(0);   // (the CreatureObject constructor looks at the type of vehicles)
        CreatureObject *const vehicle = dynamic_cast<CreatureObject *>(g_template->createObject());
        CHECK(vehicle != nullptr);
        if (vehicle)
        {
            setGameObjectType(0x10001);
            vehicle->clearCondition(0xffffffffu);

            // a swoop bike whose baseline has not arrived yet (no hit points): "(destroyed) <name>"
            vehicle->setMaxHitPoints(0);
            Unicode::String name = Unicode::narrowToWide("Swoop bike");
            vehicle->TangibleObject::filterLocalizedName(name);
            CHECK_STR(Unicode::wideToNarrow(name).c_str(), "(destroyed) Swoop bike");

            // the server sets the hit points: healthy, no decoration; then the disabled bit
            vehicle->setMaxHitPoints(1500);
            name = Unicode::narrowToWide("Swoop bike");
            vehicle->TangibleObject::filterLocalizedName(name);
            CHECK_STR(Unicode::wideToNarrow(name).c_str(), "Swoop bike");
            vehicle->setCondition(0x200);
            name = Unicode::narrowToWide("Swoop bike");
            vehicle->TangibleObject::filterLocalizedName(name);
            CHECK_STR(Unicode::wideToNarrow(name).c_str(), "(disabled) Swoop bike");

            // a corpse
            setGameObjectType(0x401);
            vehicle->clearCondition(0xffffffffu);
            vehicle->setVisualPosture(CreatureObject::P_dead);
            name = Unicode::narrowToWide("Bantha");
            vehicle->filterLocalizedName(name);
            CHECK_STR(Unicode::wideToNarrow(name).c_str(), "corpse of Bantha");
            delete vehicle;
        }
        ClientObjectExternals::resetHooks();
        LocalizationManager::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        setUpEnvironment();
        testHoverGetters();
        testDecorationDecision();
        testBoundDecoration();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    std::printf("w25_04_vehicle_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
