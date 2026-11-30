// dynamics_unit_test.cpp -- behaviour tests of the Dynamics family, MovementTable, VehicleHoverDynamics, the clientGame dynamics and the
// dead reckoning models on inputs built by the test.  The expected values are computed by hand.
#include "TestHarness.h"

#include "AlterResult.h"
#include "AsteroidDynamics.h"
#include "DeadReckoningModelOmniDirectional.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "MovementTable.h"
#include "Object.h"
#include "PerThreadData.h"
#include "ProjectileDynamics.h"
#include "PulseDynamics.h"
#include "Random.h"
#include "RotationDynamics.h"
#include "SeesawDynamics.h"
#include "ShipWeaponBarrelDynamics.h"
#include "SimpleDynamics.h"
#include "SpringDynamics.h"
#include "StateDynamics.h"
#include "TrackingDynamics.h"
#include "Transform.h"
#include "UtilityDiag.h"
#include "VehicleHoverDynamics.h"
#include "Watcher.h"
#include "WingDynamics.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> g_fatals;
    std::vector<std::string> g_warnings;

    bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
    bool near(const Vector &a, const Vector &b, float eps = 1e-4f) { return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps); }

    Object *newObject(const Vector &position = Vector(0.0f, 0.0f, 0.0f))
    {
        Object *o = new Object();
        o->setPosition_p(position);
        return o;
    }
}

// ---- base layouts ------------------------------------------------------------------------------------------------------------------------------
static void testLayouts()
{
    // the static_asserts in the headers already fix every size; here the vtable-free data offsets that matter to binary compatibility are probed
    Object *owner = newObject();
    StateDynamics state(owner);
    CHECK(state.getOwner() == owner);
    CHECK(state.getState() == StateDynamics::S_off);
    CHECK_EQ(reinterpret_cast<uintptr_t>(&state) % 4, 0u);
    delete owner;
}

// SimpleDynamics -
static void testSimple()
{
    Object *owner = newObject(Vector(1.0f, 2.0f, 3.0f));
    SimpleDynamics dyn(owner);

    // zero velocity: nothing moves; result 0.0 (alter next frame,)
    CHECK_EQ(dyn.alter(1.0f), 0.0f);
    CHECK(near(owner->getPosition_p(), Vector(1.0f, 2.0f, 3.0f), 0.0f));

    // world space velocity on an unrotated owner: p += v * t
    dyn.setCurrentVelocity_w(Vector(2.0f, 0.0f, -4.0f));
    dyn.alter(0.5f);
    CHECK(near(owner->getPosition_p(), Vector(2.0f, 2.0f, 1.0f)));

    // object space velocity follows the owner's orientation: yaw 90 degrees turns +z into +x
    Object *turned = newObject();
    turned->yaw_o(1.5707964f);
    SimpleDynamics objectSpace(turned);
    objectSpace.setCurrentVelocity_o(Vector(0.0f, 0.0f, 10.0f));
    objectSpace.alter(1.0f);
    CHECK(near(turned->getPosition_p(), Vector(10.0f, 0.0f, 0.0f), 1e-3f));

    // parent space velocity is rotated into object space and back: it is a plain translation
    Object *parentSpace = newObject();
    parentSpace->yaw_o(0.7f);
    SimpleDynamics ps(parentSpace);
    ps.setCurrentVelocity_p(Vector(1.0f, 2.0f, 3.0f));
    ps.alter(2.0f);
    CHECK(near(parentSpace->getPosition_p(), Vector(2.0f, 4.0f, 6.0f), 1e-3f));

    // the getters Fatal when the velocity is non-zero and stored in another space
    FoundationDebug::setFatalHook([](const char *text) { g_fatals.push_back(text); });
    g_fatals.clear();
    (void)dyn.getCurrentVelocity_w();   // matching space: fine
    CHECK(g_fatals.empty());
    (void)dyn.getCurrentVelocity_p();
    (void)dyn.getCurrentVelocity_o();
    CHECK_EQ(g_fatals.size(), 2u);
    SimpleDynamics zero(owner);
    (void)zero.getCurrentVelocity_p();   // zero velocity never Fatals
    CHECK_EQ(g_fatals.size(), 2u);

    delete parentSpace;
    delete turned;
    delete owner;
}

// StateDynamics / RotationDynamics -
static void testStateAndRotation()
{
    Object *owner = newObject();
    RotationDynamics rot(owner, Vector(2.0f, 0.0f, 0.0f));   // 2 rad/s yaw
    // off by default: no rotation
    rot.alter(1.0f);
    CHECK(near(owner->getObjectFrameK_p(), Vector(0.0f, 0.0f, 1.0f), 0.0f));

    // switching on ramps in over 5 seconds: after 2.5 s the elapsed ratio is 0.5, so the step is rate * 2.5 * 0.5
    rot.setState(true);
    CHECK(rot.getState() == StateDynamics::S_offToOn);
    rot.alter(2.5f);
    Transform expected;
    expected.yaw_l(2.0f * 2.5f * 0.5f);
    CHECK(near(owner->getObjectFrameK_p(), expected.getLocalFrameK_p(), 1e-5f));
    // the remaining 2.5 s finish the ramp (state on); the last step is the full rate*dt
    rot.alter(2.5f);
    CHECK(rot.getState() == StateDynamics::S_on);
    rot.alter(1.0f);
    expected.yaw_l(2.0f * 2.5f * 1.0f);   // second alter: ratio (2.5 + 2.5 >= 5) -> full step realAlter(elapsed)
    expected.yaw_l(2.0f * 1.0f);
    CHECK(near(owner->getObjectFrameK_p(), expected.getLocalFrameK_p(), 1e-4f));

    // switching off ramps out; afterwards nothing moves
    rot.setState(false);
    CHECK(rot.getState() == StateDynamics::S_onToOff);
    rot.alter(10.0f);
    CHECK(rot.getState() == StateDynamics::S_off);
    const Vector k = owner->getObjectFrameK_p();
    rot.alter(1.0f);
    CHECK(near(owner->getObjectFrameK_p(), k, 0.0f));
    delete owner;

    // a dynamics without an owner does nothing and still reports alter next frame
    StateDynamics orphan(nullptr);
    orphan.setState(true);
    CHECK_EQ(orphan.alter(1.0f), 0.0f);
}

// PulseDynamics -
static void testPulse()
{
    Object *owner = newObject();
    owner->setScale(Vector(2.0f, 2.0f, 2.0f));
    PulseDynamics *pulse = new PulseDynamics(owner, 0.5f, 1.5f, 1.0f);
    // size grows 1 -> 1.5 in 0.5 s, clamps at the maximum and reverses
    pulse->alter(0.25f);
    CHECK(near(owner->getScale().x, 2.0f * 1.25f));
    pulse->alter(0.5f);   // 1.75 -> clamped to 1.5, direction -1
    CHECK(near(owner->getScale().x, 2.0f * 1.5f));
    pulse->alter(1.0f);   // 0.5 (the minimum)
    CHECK(near(owner->getScale().x, 2.0f * 0.5f));
    // destroying the dynamics restores the base scale
    delete pulse;
    CHECK(near(owner->getScale().x, 2.0f, 0.0f));
    delete owner;
}

// TrackingDynamics
static void testTracking()
{
    TrackingDynamics::install();
    CHECK(TrackingDynamics::isInstalled());
    Object *owner = newObject();
    Object *target = newObject(Vector(100.0f, 0.0f, 0.0f));
    TrackingDynamics *dyn = new TrackingDynamics(owner, target, 10.0f, Vector(0.0f, 0.0f, 0.0f));
    CHECK(dyn->getTarget() == target);
    CHECK(near(dyn->getDistanceToTargetSquared(), 10000.0f, 1e-2f));
    dyn->alter(1.0f);   // velocity (10, 0, 0) toward the target
    CHECK(near(owner->getPosition_p(), Vector(10.0f, 0.0f, 0.0f), 1e-3f));
    CHECK(near(dyn->getDistanceToTargetSquared(), 90.0f * 90.0f, 1e-1f));

    // the watcher nulls the target when it is destroyed; without a target the velocity stays and the owner keeps flying
    delete target;
    CHECK(dyn->getTarget() == nullptr);
    CHECK_EQ(dyn->getDistanceToTargetSquared(), 0.0f);
    dyn->alter(1.0f);
    CHECK(near(owner->getPosition_p(), Vector(20.0f, 0.0f, 0.0f), 1e-3f));

    // block allocation goes through the MemoryBlockManager (element size 0x30)
    delete dyn;
    delete owner;
    TrackingDynamics::remove();
    CHECK(!TrackingDynamics::isInstalled());
}

// Spring / Seesaw
static void testSpringAndSeesaw()
{
    Random::install(5u);
    Object *owner = newObject();
    SeesawDynamics seesaw(owner, SeesawDynamics::T_yaw, 2.0f, 0.5f);
    seesaw.setState(true);
    for (int i = 0; i < 60; ++i)
    {
        seesaw.alter(0.1f);
        // the yaw angle always lies in [-magnitude, +magnitude]: the k frame's x component is sin(angle)
        CHECK(std::fabs(owner->getObjectFrameK_p().x) <= std::sin(0.5f) + 1e-4f);
    }
    delete owner;

    Object *springOwner = newObject();
    SpringDynamics spring(springOwner, Vector(1.0f, 2.0f, 3.0f), Vector(0.0f, 1.0f, 0.0f), 2.0f, 1.0f);
    spring.setPosition(Vector(10.0f, 0.0f, 0.0f));
    spring.setState(true);
    for (int i = 0; i < 40; ++i)
    {
        spring.alter(0.1f);
        const Vector p = springOwner->getPosition_p();
        CHECK(near(p.x, 11.0f, 1e-3f) && near(p.z, 3.0f, 1e-3f));
        CHECK(p.y >= 2.0f - 2.0f - 1e-3f && p.y <= 2.0f + 2.0f + 1e-3f);
    }
    delete springOwner;
}

// MovementTable -
namespace
{
    std::string be32(uint32_t v) { std::string s; for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); return s; }
    std::string le32(uint32_t v) { std::string s; for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); return s; }
    std::string chunk(const char *tag, const std::string &payload) { return std::string(tag, 4) + be32(static_cast<uint32_t>(payload.size())) + payload; }
    std::string form(const char *type, const std::string &children) { return std::string("FORM", 4) + be32(static_cast<uint32_t>(children.size() + 4)) + std::string(type, 4) + children; }
    std::string lef(float f) { uint32_t u; std::memcpy(&u, &f, 4); return le32(u); }

    // columns: names with type 'i' / 'f'; rows: values
    std::string table(const std::vector<std::pair<std::string, char> > &columns, const std::vector<std::vector<double> > &rows)
    {
        std::string cols = le32(static_cast<uint32_t>(columns.size())), types, data = le32(static_cast<uint32_t>(rows.size()));
        for (size_t c = 0; c < columns.size(); ++c)
        {
            cols += columns[c].first + '\0';
            types += std::string(1, columns[c].second) + '\0';
        }
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < columns.size(); ++c)
                data += columns[c].second == 'f' ? lef(static_cast<float>(rows[r][c])) : le32(static_cast<uint32_t>(static_cast<int>(rows[r][c])));
        return form("DTII", form("0001", chunk("COLS", cols) + chunk("TYPE", types) + chunk("ROWS", data)));
    }

    class Files : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end()) return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
}

static void testMovementTable()
{
    Files files;
    // states: state 2 limits to slow (1), state 5 limits to stationary (0)
    files.files["datatables/movement/states.iff"] = table({ { "state", 'i' }, { "maxSpeedCategory", 'i' } }, { { 2, 1 }, { 5, 0 } });
    // rate modifiers: state 2 halves the speed, state 3 scales by 0.8
    files.files["datatables/movement/state_rate_modifiers.iff"] = table({ { "state", 'i' }, { "movementRateModifier", 'f' } }, { { 2, 0.5 }, { 3, 0.8 }, { 3, 0.25 } });
    // posture 0: stationary 0, slow 1, fast 2, move 1.0 ; posture 1: stationary 3, no slow, fast 4, move 2.0 ; posture 4: only stationary 7
    const std::vector<std::pair<std::string, char> > columns = { { "posture", 'i' }, { "stationary", 'i' }, { "slow", 'i' }, { "fast", 'i' }, { "movementScale", 'f' },
                                                                 { "accelerationScale", 'f' }, { "turnScale", 'f' }, { "canSeeHeightMod", 'f' } };
    files.files["datatables/movement/test.iff"] = table(columns, { { 0, 0, 1, 2, 1.0, 0.5, 0.25, 1.0 }, { 1, 3, -1, 4, 2.0, 1.5, 0.75, 0.5 }, { 4, 7, -1, -1, 0.0, 0.1, 0.2, 0.3 } });
    IffSource::setProvider(&files);
    DataTableManager::install(true);
    UtilityDiag::setRecording(true);

    MovementTable::install("datatables/movement/states.iff");
    CHECK(MovementTable::isInstalled());
    CHECK_EQ(MovementTable::getStateMoveLimit(0), 2);   // unlisted states default to fast
    CHECK_EQ(MovementTable::getStateMoveLimit(2), 1);
    CHECK_EQ(MovementTable::getStateMoveLimit(5), 0);
    float modifier = 0;
    CHECK(MovementTable::getStateRateModifier(3, modifier) && modifier == 0.8f);   // the first row of a duplicate wins (map insert)
    CHECK(!MovementTable::getStateRateModifier(7, modifier));
    CHECK(!DataTableManager::isOpen("datatables/movement/states.iff"));    // install closes its tables again
    CHECK(!DataTableManager::isOpen("datatables/movement/state_rate_modifiers.iff"));

    MovementTable mt("datatables/movement/test.iff", "object/mobile/shared_test.iff");
    CHECK_EQ(mt.getPostures().size(), 3u);
    const uint64_t s2 = static_cast<uint64_t>(1) << 2, s3 = static_cast<uint64_t>(1) << 3, s5 = static_cast<uint64_t>(1) << 5;

    // locomotion lookup (reverse array) and speeds
    signed char posture = 99;
    CHECK(mt.getLocomotionData(2, posture) == MovementTable::kFast && posture == 0);
    CHECK(mt.getLocomotionData(1, posture) == MovementTable::kSlow && posture == 0);
    CHECK(mt.getLocomotionData(3, posture) == MovementTable::kStationary && posture == 1);
    CHECK(mt.getLocomotionData(9, posture) == MovementTable::kInvalid && posture == -1);
    posture = 55;
    CHECK(mt.getLocomotionData(22, posture) == MovementTable::kInvalid && posture == 55);   // out of range: output untouched
    CHECK(mt.getPostureSpeed(0, 2) == MovementTable::kFast && mt.getPostureSpeed(0, 1) == MovementTable::kSlow && mt.getPostureSpeed(0, 0) == MovementTable::kStationary);
    CHECK(mt.getPostureSpeed(15, 0) == MovementTable::kInvalid);

    // locomotions limited by states
    CHECK_EQ(mt.getLocomotion(0, 0, MovementTable::kFast), 2);
    CHECK_EQ(mt.getLocomotion(0, s2, MovementTable::kFast), -1);    // state 2 caps at slow
    CHECK_EQ(mt.getLocomotion(0, s2, MovementTable::kSlow), 1);
    CHECK_EQ(mt.getLocomotion(0, s5, MovementTable::kSlow), -1);    // state 5 caps at stationary
    CHECK_EQ(mt.getLocomotion(0, s5, MovementTable::kStationary), 0);
    CHECK_EQ(mt.getLocomotion(2, 0, MovementTable::kFast), -1);     // posture missing from the table
    CHECK_EQ(mt.getLocomotion(1, 0, MovementTable::kSlow), -1);     // posture without a slow locomotion
    int fast, slow, stationary;
    mt.getAllLocomotions(0, s2, fast, slow, stationary);
    CHECK(fast == -1 && slow == 1 && stationary == 0);
    mt.getAllLocomotions(15, 0, fast, slow, stationary);
    CHECK(fast == -1 && slow == -1 && stationary == -1);

    // rates
    float move, accel, turn;
    CHECK(mt.getRates(1, move, accel, turn) && move == 2.0f && accel == 1.5f && turn == 0.75f);
    CHECK(!mt.getRates(2, move, accel, turn));
    CHECK(mt.hasMovingLocomotion(0, 0) && !mt.hasMovingLocomotion(4, 0) && !mt.hasMovingLocomotion(0, s5));
    CHECK_EQ(mt.getFastMoveRate(1, 0), 2.0f);
    CHECK_EQ(mt.getSlowMoveRate(1, 0), 0.0f);                 // no slow locomotion in posture 1
    CHECK(near(mt.getFastMoveRate(0, s3), 0.8f));              // state 3 modifier 0.8
    CHECK_EQ(mt.getFastMoveRate(0, s2), 0.0f);                 // state 2 caps below fast
    CHECK(near(mt.getSlowMoveRate(0, s2), 0.5f));              // 1.0 * state 2 modifier 0.5
    CHECK(near(MovementTable::getMovementRateModifierForStates(s2 | s3), 0.4f));
    CHECK_EQ(MovementTable::getMovementRateModifierForStates(0), 1.0f);
    float slowScale, fastScale;
    mt.getAllMovementRateScales(0, s2 | s3, slowScale, fastScale, accel, turn);
    CHECK(near(slowScale, 0.4f) && fastScale == 0.0f && accel == 0.5f && turn == 0.25f);
    mt.getAllMovementRateScales(2, 0, slowScale, fastScale, accel, turn);
    CHECK(slowScale == 0.0f && fastScale == 0.0f && accel == 0.0f && turn == 0.0f);
    CHECK_EQ(mt.getCanSeeHeightMod(1, 0), 0.5f);
    CHECK_EQ(mt.getCanSeeHeightMod(9, 0), 1.0f);               // missing posture / out of range

    // errors.  UtilityDiag::fatal forwards to the reconstructed Fatal: the formatted report goes to the fatal hook, and
    // because the hook returns, UtilityDiag::fatal then throws FatalException to keep its [[noreturn]] contract.
    FoundationDebug::setFatalHook([](const char *text) { g_fatals.push_back(text); });
    g_fatals.clear();
    bool fataled = false;
    try { MovementTable bad("datatables/movement/none.iff", "object/mobile/shared_bad.iff"); }
    catch (const UtilityDiag::FatalError &) { fataled = g_fatals.size() == 1 && g_fatals.back().find("Couldn't open movement datatable [datatables/movement/none.iff] for template [object/mobile/shared_bad.iff]") != std::string::npos; }
    CHECK(fataled);
    g_fatals.clear();
    fataled = false;
    try { MovementTable::install("datatables/movement/none.iff"); }
    catch (const UtilityDiag::FatalError &) { fataled = g_fatals.size() == 1 && g_fatals.back().find("Couldn't open movement state datatable [datatables/movement/none.iff]") != std::string::npos; }
    CHECK(fataled);
    g_fatals.clear();

    MovementTable::remove();
    DataTableManager::remove();
    IffSource::setProvider(nullptr);
}

// VehicleHoverDynamics -
namespace
{
    struct FakeCustomization
    {
        std::map<std::string, int> values;
        int callbacks, releases;
        VehicleHoverDynamics::CustomizationModifiedCallback callback;
        void *context;
    };
    FakeCustomization *g_fake;
    CustomizationData *toData(FakeCustomization *f) { return reinterpret_cast<CustomizationData *>(f); }
    FakeCustomization *fromData(CustomizationData *d) { return reinterpret_cast<FakeCustomization *>(d); }

    CustomizationData *fakeFetch(Object *) { return toData(g_fake); }
    void fakeAdd(CustomizationData *d, VehicleHoverDynamics::CustomizationModifiedCallback cb, void *context) { fromData(d)->callback = cb; fromData(d)->context = context; ++fromData(d)->callbacks; }
    void fakeRemove(CustomizationData *d, VehicleHoverDynamics::CustomizationModifiedCallback, void *) { --fromData(d)->callbacks; }
    void fakeRelease(CustomizationData *d) { ++fromData(d)->releases; }
    bool fakeGet(CustomizationData *d, const char *name, int &value)
    {
        std::map<std::string, int>::const_iterator i = fromData(d)->values.find(name);
        if (i == fromData(d)->values.end()) return false;
        value = i->second;
        return true;
    }
    bool fakeSet(CustomizationData *d, const char *name, int value)
    {
        if (!fromData(d)->values.count(name)) return false;
        fromData(d)->values[name] = value;
        return true;
    }
    int g_planeCalls = 0;
    bool fakePlane(Object *, float &roll, float &pitch, const Vector &) { ++g_planeCalls; roll = 0.0f; pitch = 0.0f; return true; }
    bool fakeHeight(Object *, float &targetY, const Vector &) { targetY = 1.0f; return true; }

    class Hover : public VehicleHoverDynamics
    {
    public:
        Hover(Object *owner, float yaw, float hover) : VehicleHoverDynamics(owner, yaw, hover) {}
        virtual ~Hover() {}
    };
}

static void testVehicleHover()
{
    FoundationDebug::setReportSink([](int flags, const char *text) { if (flags == FoundationDebug::RF_warning) g_warnings.push_back(text); });
    VehicleHoverDynamics::Externals &ex = VehicleHoverDynamics::externals();
    const VehicleHoverDynamics::Externals saved = ex;
    FakeCustomization fake;
    fake.callbacks = fake.releases = 0;
    fake.callback = nullptr;
    fake.context = nullptr;
    static const char *const names[14] = { "/private/index_speed_max", "/private/index_turn_rate_min", "/private/index_turn_rate_max", "/private/index_accel_min",
                                           "/private/index_accel_max", "/private/index_decel", "/private/index_slope_mod", "/private/index_damp_roll",
                                           "/private/index_damp_pitch", "/private/index_damp_height", "/private/index_glide", "/private/index_banking",
                                           "/private/index_hover_height", "/private/index_auto_level" };
    static const int ints[14] = { 100, 10, 20, 30, 40, 5, 6, 70, 80, 90, 25, 45, 15, 50 };
    for (int i = 0; i < 14; ++i)
        fake.values[names[i]] = ints[i];
    g_fake = &fake;
    ex.fetchCustomizationData = &fakeFetch;
    ex.addModifiedCallback = &fakeAdd;
    ex.removeModifiedCallback = &fakeRemove;
    ex.releaseCustomizationData = &fakeRelease;
    ex.getRangedIntValue = &fakeGet;
    ex.setRangedIntValue = &fakeSet;
    ex.findMinimumHoverPlane = &fakePlane;
    ex.findMinimumHoverHeight = &fakeHeight;

    Object *motor = newObject();
    Object *vehicle = newObject();
    vehicle->attachToObject_p(motor, true);
    Hover *hover = new Hover(vehicle, 0.0f, 1.5f);
    CHECK(hover->getCustomizationData() == toData(&fake));
    CHECK_EQ(fake.callbacks, 1);
    CHECK_EQ(hover->getHoverHeight(), 1.5f);
    CHECK_EQ(hover->getDampRoll(), 2.0f);
    CHECK_EQ(hover->getDampPitch(), 3.0f);
    CHECK_EQ(hover->getDampHeight(), 4.0f);
    CHECK_EQ(hover->getGlide(), 2.5f);
    CHECK_EQ(hover->getAutoLevel(), 0.5f);
    CHECK(near(hover->getRollTurn(), 0.78539819f, 1e-6f));   // PI / 4

    // each variable is (float)value * scale: 0.1 for most, PI/180 for the turn rates and banking, 0.01 for auto level
    hover->readParamsFromCustomizationData();
    CHECK(near(hover->getSpeedMax(), 10.0f, 1e-4f));
    CHECK(near(hover->getTurnRateMin(), 10.0f * 3.14159274f / 180.0f, 1e-5f));
    CHECK(near(hover->getTurnRateMax(), 20.0f * 3.14159274f / 180.0f, 1e-5f));
    CHECK(near(hover->getAccelMin(), 3.0f) && near(hover->getAccelMax(), 4.0f));
    CHECK(near(hover->getDampRoll(), 7.0f) && near(hover->getDampPitch(), 8.0f) && near(hover->getDampHeight(), 9.0f) && near(hover->getGlide(), 2.5f));
    CHECK(near(hover->getRollTurn(), 45.0f * 3.14159274f / 180.0f, 1e-5f));
    CHECK(near(hover->getHoverHeight(), 1.5f) && near(hover->getAutoLevel(), 0.5f));
    // turn rate interpolation and acceleration: speed 5 of 10 is half way
    hover->setCurrentSpeed(5.0f);
    const float turnMin = hover->getTurnRateMin(), turnMax = hover->getTurnRateMax();
    CHECK(near(hover->getTurnRateForSpeedRadians(5.0f), (turnMin + turnMax) * 0.5f, 1e-5f));
    CHECK(near(hover->getTurnRateForSpeedDegrees(5.0f), 15.0f, 1e-3f));
    CHECK(near(hover->getAccelForSpeed(5.0f), 3.5f) && near(hover->getAccelForSpeed(50.0f), 4.0f) && near(hover->getAccelForSpeed(0.0f), 3.0f));

    // a missing variable warns and leaves the destination alone
    g_warnings.clear();
    fake.values.erase("/private/index_glide");
    float glide = -1.0f, dummy;
    VehicleHoverDynamics::readParamsFromCustomizationData(toData(&fake), dummy, dummy, dummy, dummy, dummy, dummy, dummy, dummy, dummy, dummy, glide, dummy, dummy, dummy);
    CHECK_EQ(glide, -1.0f);
    CHECK_EQ(g_warnings.size(), 1u);
    CHECK(!g_warnings.empty() && g_warnings[0].find("VehicleHoverDynamics customization param [/private/index_glide] not found") != std::string::npos);
    fake.values["/private/index_glide"] = 25;

    // write the initial parameters (value = (int)(parameter / scale), turn rates given in degrees)
    VehicleHoverDynamics::setInitialParams(toData(&fake), 12.0f, 90.0f, 180.0f, 2.0f, 3.5f);
    // __ftol truncates: 12.0 / 0.1f (0.10000000149) = 119.99999982 -> 119 (a quirk of the original, reproduced)
    CHECK_EQ(fake.values["/private/index_speed_max"], 119);
    CHECK_EQ(fake.values["/private/index_accel_min"], 19);
    CHECK_EQ(fake.values["/private/index_accel_max"], 34);
    const int turnMinStored = fake.values["/private/index_turn_rate_min"];
    CHECK(turnMinStored >= 89 && turnMinStored <= 91);   // degrees -> radians -> back through the PI/180 scale

    // the modified callback sets the changed flag only for our own data
    CHECK(!hover->isCustomizationDataChanged());
    fake.callback(toData(&fake), fake.context);
    CHECK(hover->isCustomizationDataChanged());
    hover->readParamsFromCustomizationData();
    CHECK(!hover->isCustomizationDataChanged());
    fake.callback(reinterpret_cast<CustomizationData *>(&g_warnings), fake.context);
    CHECK(!hover->isCustomizationDataChanged());

    // alter: no time -> nothing; a speed max of zero -> nothing; otherwise the probes are asked
    CHECK_EQ(hover->alter(0.0f), AlterResult::cms_keepNoAlter);
    CHECK_EQ(hover->alter(-1.0f), AlterResult::cms_keepNoAlter);
    g_planeCalls = 0;
    hover->alter(0.05f);
    CHECK_EQ(g_planeCalls, 1);

    // destruction deregisters the callback and releases the data
    delete hover;
    CHECK_EQ(fake.callbacks, 0);
    CHECK_EQ(fake.releases, 1);
    delete vehicle;
    delete motor;
    ex = saved;
    g_fake = nullptr;
}

// ---- clientGame dynamics ---------------------------------------------------------------------------------------------------------------------------
static void testClientDynamics()
{
    // ShipWeaponBarrelDynamics: idle until fired, recoils at recoilRate up to the maximum, returns at recoilReturnRate
    Object *barrel = newObject();
    Transform home;
    home.setPosition_p(Vector(0.0f, 1.0f, 0.0f));
    ShipWeaponBarrelDynamics recoil(barrel, home, 0.5f, 5.0f, 1.0f);
    recoil.alter(1.0f);
    CHECK(near(barrel->getPosition_p(), Vector(0.0f, 0.0f, 0.0f), 0.0f));   // not fired, not changed: the transform is never touched
    recoil.onFired();
    recoil.alter(0.05f);   // 0.25 of recoil
    CHECK(near(barrel->getPosition_p(), Vector(0.0f, 1.0f, -0.25f)));
    recoil.alter(0.3f);    // reaches 0.5 after 0.05 s, the remaining 0.25 s return at 1.0/s -> 0.25
    CHECK(near(barrel->getPosition_p(), Vector(0.0f, 1.0f, -0.25f)));
    recoil.alter(1.0f);    // fully returned
    CHECK(near(barrel->getPosition_p(), Vector(0.0f, 1.0f, 0.0f)));
    delete barrel;

    // AsteroidDynamics: the first alter is ignored, afterwards velocity and spin apply
    Object *rock = newObject();
    AsteroidDynamics asteroid(rock, Vector(1.0f, 0.0f, 0.0f), Vector(0.0f, 0.0f, 0.0f));
    CHECK_EQ(asteroid.alter(5.0f), 0.0f);
    CHECK(near(rock->getPosition_p(), Vector(0.0f, 0.0f, 0.0f), 0.0f));
    asteroid.alter(2.0f);
    CHECK(near(rock->getPosition_p(), Vector(2.0f, 0.0f, 0.0f)));
    delete rock;

    // WingDynamics with an installed condition hook
    static bool opened = false;
    WingDynamics::externals().isWingsOpened = [](const Object *) { return opened; };
    Object *ship = newObject();
    Object *wing = newObject();
    wing->attachToObject_p(ship, false);
    WingDynamics wingDynamics(wing, 1.0f, 2.0f, nullptr);
    wingDynamics.alter(0.5f);   // closed and staying closed
    CHECK(near(wing->getObjectFrameI_p(), Vector(1.0f, 0.0f, 0.0f), 0.0f));
    opened = true;
    wingDynamics.alter(0.1f);   // starts transitioning (no motion yet)
    CHECK(near(wing->getObjectFrameI_p(), Vector(1.0f, 0.0f, 0.0f), 0.0f));
    wingDynamics.alter(1.0f);   // half way: roll 0.5 rad
    Transform half;
    half.roll_l(0.5f);
    CHECK(near(wing->getObjectFrameI_p(), half.getLocalFrameI_p(), 1e-5f));
    wingDynamics.alter(1.5f);   // finished: roll 1.0 rad
    Transform full;
    full.roll_l(1.0f);
    CHECK(near(wing->getObjectFrameI_p(), full.getLocalFrameI_p(), 1e-5f));
    delete wing;
    delete ship;

    // ProjectileDynamics allocates from the MemoryBlockManager
    ProjectileDynamics::install();
    Object *shot = newObject();
    ProjectileDynamics *projectile = new ProjectileDynamics(shot);
    projectile->setCurrentVelocity_w(Vector(0.0f, 0.0f, 100.0f));
    projectile->alter(0.5f);
    CHECK(near(shot->getPosition_p(), Vector(0.0f, 0.0f, 50.0f)));
    delete projectile;
    delete shot;
    ProjectileDynamics::remove();
}

// DeadReckoningModelOmniDirectional -
static void testDeadReckoning()
{
    DeadReckoningModelOmniDirectional model;
    Transform start, end;
    start.setPosition_p(Vector(0.0f, 0.0f, 0.0f));
    end.yaw_l(1.0f);
    end.setPosition_p(Vector(10.0f, 0.0f, 0.0f));
    model.set(start, Vector(0.0f, 0.0f, 1.0f), end, Vector(0.0f, 0.0f, 1.0f));

    Transform t;
    model.computeTransform(0.0f, t);
    CHECK(near(t.getPosition_p(), Vector(0.0f, 0.0f, 0.0f), 1e-5f));
    CHECK(near(t.getLocalFrameK_p(), start.getLocalFrameK_p(), 1e-5f));
    model.computeTransform(1.0f, t);
    CHECK(near(t.getPosition_p(), Vector(10.0f, 0.0f, 0.0f), 1e-5f));
    CHECK(near(t.getLocalFrameK_p(), end.getLocalFrameK_p(), 1e-4f));
    model.computeTransform(0.5f, t);
    Transform midway;
    midway.yaw_l(0.5f);
    CHECK(near(t.getLocalFrameK_p(), midway.getLocalFrameK_p(), 1e-4f));
    CHECK(t.getPosition_p().x > 4.0f && t.getPosition_p().x < 6.0f);

    // the path length of a (nearly) straight path is at least the distance between the endpoints
    CHECK(model.computeLength() >= 10.0f - 1e-3f && model.computeLength() < 12.0f);
    // velocity: linear interpolation, t clamped to [0, 1]
    model.set(start, Vector(0.0f, 0.0f, 0.0f), end, Vector(4.0f, 0.0f, 8.0f));
    Vector v;
    model.computeVelocity(0.25f, v);
    CHECK(near(v, Vector(1.0f, 0.0f, 2.0f)));
    model.computeVelocity(5.0f, v);
    CHECK(near(v, Vector(4.0f, 0.0f, 8.0f)));
    model.computeVelocity(-1.0f, v);
    CHECK(near(v, Vector(0.0f, 0.0f, 0.0f)));

    // a path shorter than the normalise threshold jumps to the end transform
    Transform close = end;
    close.setPosition_p(Vector(1e-7f, 0.0f, 0.0f));
    model.set(start, Vector(0.0f, 0.0f, 0.0f), close, Vector(0.0f, 0.0f, 0.0f));
    model.computeTransform(0.3f, t);
    CHECK(std::memcmp(&t, &close, sizeof(Transform)) == 0);

    // a default constructed model has identity transforms and zero velocities
    DeadReckoningModel base;
    CHECK(std::memcmp(&base.getStartTransform(), &Transform::identity, sizeof(Transform)) == 0);
    CHECK(base.getEndVelocity().x == 0.0f);
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    WatchedByList::install();
    Object::install(false);
    testLayouts();
    std::printf("testLayouts done\n");
    testSimple();
    std::printf("testSimple done\n");
    testStateAndRotation();
    std::printf("testStateAndRotation done\n");
    testPulse();
    std::printf("testPulse done\n");
    testTracking();
    std::printf("testTracking done\n");
    testSpringAndSeesaw();
    std::printf("testSpringAndSeesaw done\n");
    testMovementTable();
    std::printf("testMovementTable done\n");
    testVehicleHover();
    std::printf("testVehicleHover done\n");
    testClientDynamics();
    std::printf("testClientDynamics done\n");
    testDeadReckoning();
    std::printf("testDeadReckoning done\n");
    Object::remove();
    std::printf("dynamics_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
