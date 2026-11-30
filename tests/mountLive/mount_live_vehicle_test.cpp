// mount_live_vehicle_test.cpp -- behaviour tests of the hover vehicle physics (no client assets): the terrain probes of
// VehicleHoverDynamics::alter over a terrain stub whose heights and normals are known, and VehicleHoverDynamicsClient
// driving a saddle object over it: the hover height and the bank the vehicle settles at are hand computed.
//
// The expectations are computed by hand from the behaviour of the original client (the sample points of the box extent, the damping by the height above the ground, the auto levelling of
// VehicleHoverDynamics::alter), never from the implementation under test.  The engine sounds run without an audio device (the sound ids stay invalid), which exercises the state machine.
#include "TestHarness.h"

#include "Appearance.h"
#include "BoxExtent.h"
#include "CellProperty.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Sphere.h"
#include "TerrainAppearance.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "VehicleHoverBinding.h"
#include "VehicleHoverDynamics.h"
#include "VehicleHoverDynamicsClient.h"
#include "VehicleHoverProbes.h"
#include "Vector.h"

#include <cmath>
#include <cstdio>
#include <exception>

// the friend of CreatureObject: the speeds a vehicle template would give (the template of the test is empty)
struct CreatureObjectTestAccess
{
    static void setSpeeds(CreatureObject &c, float walk, float run) { c.m_walkSpeed.set(walk); c.m_runSpeed.set(run); }
};

namespace
{
    // heights: base + slopeX * x + (z > stepZ ? stepHeight : 0); the normal of the slope in x (0 for the step), water at waterHeight when waterEnabled
    class FakeTerrain : public TerrainAppearance
    {
    public:
        FakeTerrain() : TerrainAppearance(nullptr), base(2.0f), slopeX(0.0f), stepZ(1.0e9f), stepHeight(0.0f), waterEnabled(false), waterHeight(0.0f) {}
        virtual bool getHeight(const Vector &p, float &h, Vector &n) const
        {
            h = base + slopeX * p.x + (p.z > stepZ ? stepHeight : 0.0f);
            const float len = std::sqrt(slopeX * slopeX + 1.0f);
            n = Vector(-slopeX / len, 1.0f / len, 0.0f);
            return true;
        }
        virtual bool getHeight(const Vector &p, float &h) const { Vector n; return getHeight(p, h, n); }
        virtual bool getWaterHeight(const Vector &, float &h) const
        {
            if (!waterEnabled)
                return false;
            h = waterHeight;
            return true;
        }
        virtual float getMapWidthInMeters() const { return 16384.0f; }
        void reset() { base = 2.0f; slopeX = 0.0f; stepZ = 1.0e9f; stepHeight = 0.0f; waterEnabled = false; waterHeight = 0.0f; }
        float base, slopeX, stepZ, stepHeight;
        bool waterEnabled;
        float waterHeight;
    };

    FakeTerrain *g_terrain = 0;
    TerrainObject *g_terrainObject = 0;

    bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

    // a vehicle object with a box extent appearance: min (-1, 0, -2), max (1, 1, 2), sphere radius `radius`
    struct TestVehicle
    {
        Object object;
        Appearance appearance;
        BoxExtent extent;
        TestVehicle(float radius) : appearance(nullptr), extent(Vector(-1.0f, 0.0f, -2.0f), Vector(1.0f, 1.0f, 2.0f), Sphere(Vector(0.0f, 0.5f, 0.0f), radius))
        {
            appearance.setExtent(&extent);
            object.setAppearance(&appearance);
        }
        ~TestVehicle() { object.stealAppearance(); }
    };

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
        TerrainObject::install();
        TerrainObject::setUseCache(false);
        g_terrainObject = new TerrainObject();
        g_terrain = new FakeTerrain();
        g_terrainObject->setAppearance(g_terrain);
        VehicleHoverBinding::install();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testHeightProbe()
    {
        std::printf("-- findMinimumHoverHeight over a terrain stub\n");
        g_terrain->reset();
        g_terrain->base = 2.0f;
        TestVehicle v(10.0f);
        v.object.setPosition_p(Vector(0.0f, 5.0f, 0.0f));
        float target = -1.0f;
        // flat ground at y = 2: every bottom point is 3 above the ground, the vehicle hovers at the ground (5 - 3)
        CHECK(VehicleHoverProbes::findMinimumHoverHeight(&v.object, target, Vector(0.0f, 0.0f, 0.0f)));
        CHECK(near(target, 2.0f));

        // water at 3 above the ground at 2: the lowest distance is to the water surface (5 - 3 = 2): the vehicle hovers at 3
        g_terrain->waterEnabled = true;
        g_terrain->waterHeight = 3.0f;
        CHECK(VehicleHoverProbes::findMinimumHoverHeight(&v.object, target, Vector(0.0f, 0.0f, 0.0f)));
        CHECK(near(target, 3.0f));
        g_terrain->waterEnabled = false;

        // a wall of terrain ahead (8 high for z > 8): the look-ahead points (moved by 10 in z) see ground at 8 for the centre and the far corners (distance 5 - 8 = -3,
        // so 5 - (-3) = 8 > 2) and the average of 2 and 8 is the answer
        g_terrain->stepZ = 8.0f;
        g_terrain->stepHeight = 6.0f;
        CHECK(VehicleHoverProbes::findMinimumHoverHeight(&v.object, target, Vector(0.0f, 0.0f, 10.0f)));
        CHECK(near(target, 5.0f));
        // without look ahead the wall is not seen
        CHECK(VehicleHoverProbes::findMinimumHoverHeight(&v.object, target, Vector(0.0f, 0.0f, 0.0f)));
        CHECK(near(target, 2.0f));
        g_terrain->stepHeight = 0.0f;
    }

    void testPlaneProbe()
    {
        std::printf("-- findMinimumHoverPlane over a terrain stub\n");
        g_terrain->reset();
        TestVehicle v(10.0f);
        v.object.setPosition_p(Vector(3.0f, 5.0f, 7.0f));
        float roll = 9.0f, pitch = 9.0f;
        // flat ground: the plane is level (the angles are atan2(-1, 0) + pi/2 in float: 4.4e-8)
        CHECK(VehicleHoverProbes::findMinimumHoverPlane(&v.object, roll, pitch, Vector(0.0f, 0.0f, 0.0f)));
        CHECK(near(roll, 0.0f, 1e-6f));
        CHECK(near(pitch, 0.0f, 1e-6f));

        // a slope of 0.5 in x: the normal (-0.5, 1, 0) / sqrt(1.25) leans to -x: roll = atan(0.5)
        g_terrain->slopeX = 0.5f;
        CHECK(VehicleHoverProbes::findMinimumHoverPlane(&v.object, roll, pitch, Vector(0.0f, 0.0f, 0.0f)));
        CHECK(near(roll, static_cast<float>(std::atan(0.5)), 1e-5f));
        CHECK(near(pitch, 0.0f, 1e-6f));
        // a slope the other way flips the roll
        g_terrain->slopeX = -0.5f;
        CHECK(VehicleHoverProbes::findMinimumHoverPlane(&v.object, roll, pitch, Vector(0.0f, 0.0f, 0.0f)));
        CHECK(near(roll, -static_cast<float>(std::atan(0.5)), 1e-5f));

        // the sphere radius 1.0 puts the vehicle 1.5 above the ground on average (the heights above ground of the five bottom points are 1.5, 1, 2, 2, 1): the angles are damped
        // by 1 / ((1.5 - 1) / (1 * 0.5) + 1) = 0.5
        g_terrain->slopeX = 0.5f;
        TestVehicle w(1.0f);
        w.object.setPosition_p(Vector(3.0f, 5.0f, 7.0f));
        CHECK(VehicleHoverProbes::findMinimumHoverPlane(&w.object, roll, pitch, Vector(0.0f, 0.0f, 0.0f)));
        CHECK(near(roll, 0.5f * static_cast<float>(std::atan(0.5)), 1e-5f));

        // a look-ahead of 10 over a wall of 6 (ground 2 up to z = 8, 8 beyond): the points ahead are higher than the vehicle (the centre and the far corners at 8 against the
        // vehicle at 5), the average lookahead slope vector is (0, 0.6, 10) and lowers the pitch to atan2(-0.6, 10)
        g_terrain->reset();
        g_terrain->stepZ = 8.0f;
        g_terrain->stepHeight = 6.0f;
        TestVehicle x(1.0f);
        x.object.setPosition_p(Vector(0.0f, 5.0f, 0.0f));
        CHECK(VehicleHoverProbes::findMinimumHoverPlane(&x.object, roll, pitch, Vector(0.0f, 0.0f, 10.0f)));
        CHECK(near(pitch, static_cast<float>(std::atan2(-0.6, 10.0)), 1e-5f));
        // the look ahead can only lower the pitch: with the wall below the vehicle (ground 2 beyond z = 8, 8 below) the pitch stays level
        g_terrain->reset();
        g_terrain->base = 2.0f;
        CHECK(VehicleHoverProbes::findMinimumHoverPlane(&x.object, roll, pitch, Vector(0.0f, 0.0f, 10.0f)));
        CHECK(near(pitch, 0.0f, 1e-6f) || pitch < 0.0f);
    }

    void testSampleBox()
    {
        std::printf("-- sampleBoxExtent\n");
        BoxExtent box(Vector(-1.0f, 0.0f, -2.0f), Vector(1.0f, 1.0f, 2.0f), Sphere(Vector(0.0f, 0.5f, 0.0f), 3.0f));
        Transform t = Transform::identity;
        t.matrix[0][3] = 10.0f;
        t.matrix[1][3] = 20.0f;
        t.matrix[2][3] = 30.0f;
        float out[30];
        CHECK(VehicleHoverProbes::sampleBoxExtent(box, t, out, Vector(1.0f, 2.0f, 3.0f)));
        // the centre, then the corners (+x +z, -x +z, -x -z, +x -z) on the bottom face (y = min y = 0), translated by (10, 20, 30); ten to fifteen are the same moved by the look ahead
        const float expected[15] = { 10, 20, 30, 11, 20, 32, 9, 20, 32, 9, 20, 28, 11, 20, 28 };
        for (int i = 0; i < 15; ++i)
        {
            CHECK(near(out[i], expected[i]));
            CHECK(near(out[15 + i], expected[i] + ((i % 3 == 0) ? 1.0f : (i % 3 == 1) ? 2.0f : 3.0f)));
        }
        BoxExtent flat(Vector(-1.0f, 0.0f, -2.0f), Vector(-1.0f, 1.0f, 2.0f), Sphere(Vector(0.0f, 0.5f, 0.0f), 3.0f));
        CHECK(!VehicleHoverProbes::sampleBoxExtent(flat, t, out, Vector(0.0f, 0.0f, 0.0f)));    // an equal x extent fails
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    ClientCreatureObjectTemplate *g_creatureTemplate = 0;

    CreatureObject *makeCreature()
    {
        if (!g_creatureTemplate)
            g_creatureTemplate = new ClientCreatureObjectTemplate("object/creature/test/shared_c.iff");
        return dynamic_cast<CreatureObject *>(g_creatureTemplate->createObject());
    }

    void testClientDynamics(float slopeX, float expectedRoll)
    {
        std::printf("-- VehicleHoverDynamicsClient over a terrain with slope %g\n", slopeX);
        g_terrain->reset();
        g_terrain->base = 2.0f;
        g_terrain->slopeX = slopeX;

        CreatureObject *const vehicle = makeCreature();
        CreatureObjectTestAccess::setSpeeds(*vehicle, 6.0f, 10.0f);
        TestVehicle saddle(10.0f);
        vehicle->addChildObject_o(&saddle.object);
        VehicleHoverDynamicsClient *const dynamics = new VehicleHoverDynamicsClient(&saddle.object, 0.0f, 0.5f, "");
        saddle.object.setDynamics(dynamics);
        CHECK(dynamics->getThrusterParticles().empty());
        CHECK(dynamics->getGroundEffects().empty());
        CHECK_EQ(dynamics->getAlterCount(), 0);

        // the vehicle parameters come from the creature at the third alter (getMinimumMovementSpeed, getAcceleration, getTurnRate with the mount override ignored)
        dynamics->alter(0.05f);
        dynamics->alter(0.05f);
        CHECK(near(dynamics->getSpeedMax(), 0.0f));          // not yet
        dynamics->alter(0.05f);
        CHECK_EQ(dynamics->getAlterCount(), 3);
        const float expectedSpeed = vehicle->getMinimumMovementSpeed(true);
        CHECK(expectedSpeed > 0.0f);
        CHECK(near(dynamics->getSpeedMax(), expectedSpeed));
        const double toRadians = static_cast<double>(3.1415927f) * static_cast<double>(0.0055555557f);
        CHECK(near(dynamics->getTurnRateMin(), static_cast<float>(vehicle->getTurnRateExact(0.0f, true) * toRadians), 1e-6f));
        CHECK(near(dynamics->getTurnRateMax(), static_cast<float>(vehicle->getTurnRateExact(expectedSpeed, true) * toRadians), 1e-6f));
        CHECK(near(dynamics->getAccelMin(), static_cast<float>(vehicle->getAccelerationExact(0.0f, true)), 1e-6f));
        CHECK(near(dynamics->getAccelMax(), static_cast<float>(vehicle->getAccelerationExact(expectedSpeed, true)), 1e-6f));

        // the vehicle settles at the ground plus the hover height, banked by half the slope angle (the auto levelling force 0.5 at zero speed: roll = slope - 0.5 * slope)
        for (int i = 0; i < 240; ++i)
            dynamics->alter(0.05f);
        const Vector position = saddle.object.getTransform_o2w().getPosition_p();
        // the saddle's world y: it follows the ground height under its centre ... the ground below the saddle is 2 (flat) or 2 + slope * x (x = 0 for the centre)
        // the ground below the five bottom points: the vehicle hovers above the highest of them.  On the slope the bike is rolled by expectedRoll, which lifts the corners on
        // the +x side by sin(roll) while the ground under them (x = cos(roll)) is slope * cos(roll) higher: the bottom point with the least distance is that +x corner
        const double roll = expectedRoll;
        const double expectedY = (slopeX > 0.0f ? 2.0 + slopeX * std::cos(roll) - std::sin(roll) : 2.0) + 0.5;
        CHECK(near(position.y, static_cast<float>(expectedY), 3e-3f));
        CHECK(near(dynamics->getRoll(), expectedRoll, 2e-3f));
        CHECK(near(dynamics->getPitch(), 0.0f, 2e-3f));
        CHECK(near(dynamics->getLastSpeedFraction(), 0.0f));

        saddle.object.setDynamics(0);                                       // deletes the dynamics
        saddle.object.detachFromObject(Object::DF_none);
        delete vehicle;
    }

    void testEngineSounds()
    {
        std::printf("-- the engine sound state machine (no audio device: the sounds stay invalid)\n");
        g_terrain->reset();
        CreatureObject *const vehicle = makeCreature();
        CreatureObjectTestAccess::setSpeeds(*vehicle, 6.0f, 10.0f);
        TestVehicle saddle(10.0f);
        vehicle->addChildObject_o(&saddle.object);
        VehicleHoverDynamicsClient dynamics(&saddle.object, 0.0f, 0.5f, "");
        for (int i = 0; i < 3; ++i)
            dynamics.alter(0.05f);
        const float speedMax = dynamics.getSpeedMax();
        CHECK(speedMax > 0.0f);

        VehicleHoverDynamicsClient::EngineSoundSet &set = dynamics.getEngineSounds();
        set.setSoundName(set.m_sound[VehicleHoverDynamicsClient::SLOT_idle], "sound/vehicle_idle.snd");
        set.setSoundName(set.m_sound[VehicleHoverDynamicsClient::SLOT_accel], "sound/vehicle_accel.snd");
        set.setSoundName(set.m_sound[VehicleHoverDynamicsClient::SLOT_decel], "sound/vehicle_decel.snd");
        set.setSoundName(set.m_sound[VehicleHoverDynamicsClient::SLOT_run], "sound/vehicle_run.snd");
        CHECK_EQ(set.m_state, 0);
        set.update(0.1f, 0.0f);                                             // slow: the target is idle and the state is idle
        CHECK_EQ(set.m_targetState, 0);
        CHECK_EQ(set.m_state, 0);
        set.update(0.1f, speedMax * 0.09f);                                 // below a tenth of the maximum speed is still slow
        CHECK_EQ(set.m_targetState, 0);
        set.update(0.1f, speedMax * 0.5f);                                  // fast: idle -> accelerating
        CHECK_EQ(set.m_targetState, 3);
        CHECK_EQ(set.m_state, 1);
        set.update(0.1f, speedMax * 0.5f);                                  // the accelerating sound does not exist: goes on to running
        CHECK_EQ(set.m_state, 3);
        set.update(0.1f, speedMax * 0.5f);                                  // running stays running
        CHECK_EQ(set.m_state, 3);
        set.update(0.1f, 0.0f);                                             // slow again: running -> decelerating
        CHECK_EQ(set.m_targetState, 0);
        CHECK_EQ(set.m_state, 2);
        set.update(0.1f, 0.0f);
        CHECK_EQ(set.m_state, 0);
        set.update(0.1f, speedMax * 0.5f);                                  // accelerating, then the speed drops again before the sound ends: reverse (needs a playing sound, so it stays)
        CHECK_EQ(set.m_state, 1);

        saddle.object.detachFromObject(Object::DF_none);
        delete vehicle;
    }
}

#ifdef _WIN32
#include <windows.h>
namespace
{
    LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
    {
        std::fprintf(stderr, "CRASH code=%08lx eip=%p base=%p%c", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, GetModuleHandleA(0), 10);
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
    try
    {
        setUpEnvironment();
        testSampleBox();
        testHeightProbe();
        testPlaneProbe();
        testClientDynamics(0.0f, 0.0f);
        testClientDynamics(0.5f, 0.5f * static_cast<float>(std::atan(0.5)));
        testEngineSounds();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("mount_live_vehicle_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
