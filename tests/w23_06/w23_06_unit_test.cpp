// w23_06_unit_test -- space combat: asset free behaviour tests.  The expectations are derived by hand from the original's arithmetic,
// never from the code under test.
//   the six SpaceDeath camera curves  the explosion schedule  Missile::computeVelocity, isCloseToTarget
//   the collision capsule, the launch velocity  the projectile transform of the CreateProjectileMessage branch
//   the UpdateMissileMessage update types  Countermeasure flight and life time  FireTurretBinding
#include "TestHarness.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientInstallationObjectTemplate.h"
#include "ClientWeaponObjectTemplate.h"
#include "ConfigSharedObject.h"
#include "Countermeasure.h"
#include "Fatal.h"
#include "FireTurretBinding.h"
#include "GameNetworkMessage.h"
#include "InstallationObject.h"
#include "MemoryBlockManager.h"
#include "Missile.h"
#include "MissileManager.h"
#include "Object.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ShipMessages.h"
#include "SpaceDeath.h"
#include "SpaceSceneReceiver.h"
#include "Transform.h"
#include "TurretObject.h"
#include "Vector.h"

#include <cmath>
#include <cstdio>
#include <deque>

namespace
{
    bool approx(double a, double b, double tolerance = 1e-5) { return std::fabs(a - b) <= tolerance * (1.0 + std::fabs(b)); }
    bool approxVector(const Vector &v, double x, double y, double z, double tolerance = 1e-5) { return approx(v.x, x, tolerance) && approx(v.y, y, tolerance) && approx(v.z, z, tolerance); }

    void testCameraCurves()
    {
        std::printf("-- SpaceDeath camera curves\n");
        // curve 0 with 3 points of radius 10: t = 0, 1/3, 2/3, 1; the scale grows by 1.1 after the first third (point index > 1)
        SpaceDeath::CurvePoints points;
        SpaceDeath::computeCameraCurvePoints(0, 3, 10.0f, points);
        CHECK_EQ(points.size(), static_cast<size_t>(4));
        if (points.size() == 4)
        {
            const double t[4] = { 0.0, 1.0 / 3.0, 2.0 / 3.0, 1.0 };
            const double scale[4] = { 1.0, 1.0, 1.1, 1.21 };
            for (int i = 0; i < 4; ++i)
            {
                CHECK(approx(points[i].first, t[i], 1e-6));
                const double x = std::cos(t[i]) * scale[i] * 10.0;
                CHECK(approxVector(points[i].second, x, x * 0.75, std::sin(t[i]) * scale[i] * 10.0));
            }
            CHECK(points[3].first == 1.0f);   // the sum 2/3 + 1/3 is clamped to 1
        }
        // curve 2: x negated, y = x * -0.75 (positive), growth 1.08
        SpaceDeath::computeCameraCurvePoints(2, 3, 4.0f, points);
        CHECK_EQ(points.size(), static_cast<size_t>(4));
        if (points.size() == 4)
        {
            const double x = -std::cos(2.0 / 3.0) * 1.08 * 4.0;
            CHECK(approxVector(points[2].second, x, x * -0.75, std::sin(2.0 / 3.0) * 1.08 * 4.0));
        }
        // curve 4: x = scale * cos * R * 0.25, y = cos * R * 0.5 (no scale), z = sin * scale * R
        SpaceDeath::computeCameraCurvePoints(4, 3, 8.0f, points);
        if (points.size() == 4)
        {
            const double c = std::cos(1.0), s = std::sin(1.0), scale = 1.09 * 1.09;
            CHECK(approxVector(points[3].second, scale * c * 8.0 * 0.25, c * 8.0 * 0.5, s * scale * 8.0));
        }
        // curve 5: x factor -0.25, z = sin * R without the scale
        SpaceDeath::computeCameraCurvePoints(5, 3, 8.0f, points);
        if (points.size() == 4)
        {
            const double c = std::cos(1.0), s = std::sin(1.0), scale = 1.07 * 1.07;
            CHECK(approxVector(points[3].second, scale * c * 8.0 * -0.25, c * 8.0 * 0.5, s * 8.0));
        }
        // 24 points (the constructor's count): 25 points, the times rise from 0 to (about) 1 and never pass 1
        for (int which = 0; which < SpaceDeath::CameraCurveCount; ++which)
        {
            SpaceDeath::computeCameraCurvePoints(which, 24, 30.0f, points);
            CHECK_EQ(points.size(), static_cast<size_t>(25));
            bool rising = true;
            for (size_t i = 1; i < points.size(); ++i)
                rising = rising && points[i].first >= points[i - 1].first && points[i].first <= 1.0f;
            CHECK(rising);
            CHECK(!points.empty() && points.back().first > 0.999f && points.front().first == 0.0f);
        }
        // 40 points: 1/40 accumulates past 1 before the last point, the clamp holds it at 1
        SpaceDeath::computeCameraCurvePoints(0, 40, 30.0f, points);
        CHECK(points.size() == 41 && points.back().first <= 1.0f);
        SpaceDeath::computeCameraCurvePoints(6, 24, 30.0f, points);
        CHECK(points.empty());
    }

    void testExplosionSchedule()
    {
        std::printf("-- SpaceDeath explosion schedule\n");
        SpaceDeath::resetData();
        const SpaceDeath::Data &data = SpaceDeath::getData();
        CHECK(data.stageTime[2] == 6.0f && data.stageTime[3] == 1000.0f && data.minimumExplosions == 4 && data.maximumExplosions == 8);
        // draw 0: 0 % 5 + 4 = 4 explosions, spaced 6 / 4 = 1.5 with every gap 0.9 times the previous one
        std::deque<float> times;
        SpaceDeath::scheduleExplosions(0, times);
        CHECK_EQ(times.size(), static_cast<size_t>(4));
        if (times.size() == 4)
        {
            CHECK(approx(times[0], 1.5));
            CHECK(approx(times[1], 1.5 + 1.35));
            CHECK(approx(times[2], 1.5 + 1.35 + 1.215));
            CHECK(approx(times[3], 1.5 + 1.35 + 1.215 + 1.0935));
        }
        // draw 7: 7 % 5 + 4 = 6 explosions (spacing 1)
        times.clear();
        SpaceDeath::scheduleExplosions(7, times);
        CHECK_EQ(times.size(), static_cast<size_t>(6));
        if (times.size() == 6)
            CHECK(approx(times[1], 1.9));
        // orders the range; a range of one value
        SpaceDeath::Data one = data;
        one.minimumExplosions = 2;
        one.maximumExplosions = 2;
        SpaceDeath::setDataForTest(one);
        times.clear();
        SpaceDeath::scheduleExplosions(123456, times);
        CHECK_EQ(times.size(), static_cast<size_t>(2));
        SpaceDeath::resetData();
    }

    // ---- Missile ----------------------------------------------------------------------------------------------------------------------------------------
    void testMissileKernels()
    {
        std::printf("-- Missile kernels\n");
        Transform at;
        at.setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        // fast enough: 10 m in 2 s is 5 m/s, faster than the speed 3: the straight velocity, speed out = its length
        Vector velocity(9.0f, 9.0f, 9.0f);
        float speed = -1.0f;
        Missile::computeVelocity(at, Vector(10.0f, 0.0f, 0.0f), 2.0f, 3.0f, Vector::unitY, velocity, speed);
        CHECK(approxVector(velocity, 5.0, 0.0, 0.0) && approx(speed, 5.0));
        // too slow: 2 m in 2 s with the speed 2: v = (1, 0, 0) plus the side v x (0, 1, 0) = (0, 0, 1)... normalized, times sqrt(4 - 1)
        //   side = (v.z * p.y - p.z * v.y, p.z * v.x - v.z * p.x, p.x * v.y - v.x * p.y) = (0, 0, -1)
        Missile::computeVelocity(at, Vector(2.0f, 0.0f, 0.0f), 2.0f, 2.0f, Vector::unitY, velocity, speed);
        CHECK(approxVector(velocity, 1.0, 0.0, -std::sqrt(3.0)) && speed == 2.0f);
        // the side parallel to the velocity: J x v of the identity frame = (0, 1, 0) x (1, 0, 0) -> z = J.x * v.y - J.y * v.x = -1
        Missile::computeVelocity(at, Vector(2.0f, 0.0f, 0.0f), 2.0f, 2.0f, Vector::unitX, velocity, speed);
        CHECK(approxVector(velocity, 1.0, 0.0, -std::sqrt(3.0)));
        // a time to impact of zero or less writes nothing
        velocity = Vector(7.0f, 7.0f, 7.0f);
        speed = 42.0f;
        Missile::computeVelocity(at, Vector(2.0f, 0.0f, 0.0f), 0.0f, 2.0f, Vector::unitY, velocity, speed);
        CHECK(velocity.x == 7.0f && speed == 42.0f);
        Missile::computeVelocity(at, Vector(2.0f, 0.0f, 0.0f), -1.0f, 2.0f, Vector::unitY, velocity, speed);
        CHECK(velocity.x == 7.0f && speed == 42.0f);

        // within 5 m of the target
        CHECK(Missile::isCloseToTarget(at, Vector(4.9f, 0.0f, 0.0f)));
        CHECK(!Missile::isCloseToTarget(at, Vector(0.0f, 5.0f, 0.0f)));
        CHECK(!Missile::isCloseToTarget(at, Vector(3.0f, 3.0f, 3.0f)));
        CHECK(Missile::getTargetDistanceSquared() == 25.0f && Missile::getCountermeasureDistanceSquared() == 225.0f);

        // the capsule of a frame: from the position along elapsed * velocity, radius 1
        const Capsule capsule = Missile::makeCollisionCapsule(Vector(1.0f, 2.0f, 3.0f), Vector(10.0f, 0.0f, 0.0f), 0.5f);
        CHECK(approxVector(capsule.getPointA(), 1.0, 2.0, 3.0) && approxVector(capsule.getPointB(), 6.0, 2.0, 3.0));
        CHECK(capsule.getRadius() == 1.0f && approx(capsule.getSegmentLength(), 5.0) && approxVector(capsule.getNormal(), 1.0, 0.0, 0.0));
        const Capsule still = Missile::makeCollisionCapsule(Vector(1.0f, 2.0f, 3.0f), Vector(0.0f, 0.0f, 0.0f), 0.5f);
        CHECK(still.getSegmentLength() == 0.0f && still.getNormal().x == 0.0f && still.getNormal().y == 0.0f && still.getNormal().z == 0.0f);

        // the launch velocity is K * speed
        Transform launcher;
        CHECK(approxVector(Missile::computeLaunchVelocity(launcher, 250.0f), 0.0, 0.0, 250.0));
        launcher.yaw_l(1.5707964f);   // K -> +X
        CHECK(approxVector(Missile::computeLaunchVelocity(launcher, 100.0f), 100.0, 0.0, 0.0, 1e-4));
    }

    void testProjectileAdvance()
    {
        std::printf("-- the projectile transform of the CreateProjectileMessage branch\n");
        Transform t;
        t.setPosition_p(Vector(10.0f, 20.0f, 30.0f));
        SpaceSceneReceiver::advanceProjectileTransform(t, 100.0f, 0.5f);
        CHECK(approxVector(t.getPosition_p(), 10.0, 20.0, 80.0));
        CHECK(t.getLocalFrameK_p().z == 1.0f);   // the rotation is not touched
        Transform turned;
        turned.yaw_l(-1.5707964f);   // K -> -X
        SpaceSceneReceiver::advanceProjectileTransform(turned, 40.0f, 0.25f);
        CHECK(approxVector(turned.getPosition_p(), -10.0, 0.0, 0.0, 1e-4));
        Transform none;
        SpaceSceneReceiver::advanceProjectileTransform(none, 100.0f, 0.0f);
        CHECK(approxVector(none.getPosition_p(), 0.0, 0.0, 0.0));
    }

    void testMessageNames()
    {
        std::printf("-- the update types of UpdateMissileMessage (the jump table) and the receiver's names\n");
        CHECK_EQ(static_cast<int>(UpdateMissileMessage::UT_miss), 0);
        CHECK_EQ(static_cast<int>(UpdateMissileMessage::UT_hit), 1);
        CHECK_EQ(static_cast<int>(UpdateMissileMessage::UT_countermeasured), 2);
        CHECK_EQ(static_cast<int>(UpdateMissileMessage::UT_countermeasureFailed), 3);
        CHECK_STR(SpaceSceneReceiver::getMessageName(SpaceSceneReceiver::B_createProjectile), "CreateProjectileMessage");
        CHECK_STR(SpaceSceneReceiver::getMessageName(SpaceSceneReceiver::B_dogfightTaunt), "DogfightTauntPlayerMessage");
        CHECK_STR(SpaceSceneReceiver::getMessageName(SpaceSceneReceiver::B_hyperspace), "HyperspaceMessage");
        CHECK_STR(SpaceSceneReceiver::getMessageName(SpaceSceneReceiver::B_destroyShipComponent), "DestroyShipComponentMessage");
        // the message types are the crc of the names (GameNetworkMessage)
        CHECK_EQ(GameNetworkMessage::calculateType("CreateProjectileMessage"), CreateProjectileMessage(0, 0, 0, 0, Transform::identity, 0).getType());
    }

    void testCountermeasure()
    {
        std::printf("-- Countermeasure\n");
        MissileManager::installEmptyForTest();
        // no scatter: it faces the direction and flies along it at its speed for 10 seconds
        Countermeasure *const countermeasure = new Countermeasure(Vector(10.0f, 0.0f, 0.0f), Vector(0.0f, 0.0f, -1.0f), 0, 20.0f, 0.0f);
        CHECK(countermeasure->getLifetime() == 10.0f && countermeasure->getSpeed() == 20.0f);
        CHECK(approxVector(countermeasure->getPosition_p(), 10.0, 0.0, 0.0));
        CHECK(approxVector(countermeasure->getTransform_o2p().getLocalFrameK_p(), 0.0, 0.0, -1.0, 1e-5));
        float result = countermeasure->alter(0.5f);
        CHECK(result == 0.0f);
        CHECK(approxVector(countermeasure->getPosition_p(), 10.0, 0.0, -10.0, 1e-4));
        CHECK(approx(countermeasure->getElapsedTime(), 0.5));
        for (int i = 0; i < 18; ++i)
            result = countermeasure->alter(0.5f);
        CHECK(!countermeasure->getKill() && approx(countermeasure->getElapsedTime(), 9.5));
        result = countermeasure->alter(0.5f);   // 10 s: killed, the elapsed time starts over
        CHECK(countermeasure->getKill() && countermeasure->getElapsedTime() == 0.0f);
        CHECK(result == AlterResult::cms_kill);
        delete countermeasure;

        // a scatter angle turns it away from the direction (two draws of the global generator)
        Countermeasure *const scattered = new Countermeasure(Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 0.0f, 1.0f), 0, 5.0f, 0.5f);
        const Vector k = scattered->getTransform_o2p().getLocalFrameK_p();
        CHECK(k.z > std::cos(0.75) && !(k.x == 0.0f && k.y == 0.0f));
        delete scattered;
        MissileManager::remove();
    }

    int g_turretProjectiles = 0;
    bool g_turretMiss = false;
    Object *createTurretProjectile(const ClientWeaponObjectTemplate &, bool miss, bool)
    {
        ++g_turretProjectiles;
        g_turretMiss = miss;
        return new Object;
    }

    void testFireTurret()
    {
        std::printf("-- FireTurretBinding\n");
        TurretObject::externals().createProjectile = &createTurretProjectile;
        TurretObject::externals().projectileSetExpirationTime = [](Object &, float) {};
        TurretObject::externals().projectileSetFacing = [](Object &, CellProperty *, const Vector &, const Vector &) {};
        TurretObject::externals().projectileSetSpeed = [](Object &, float) {};
        TurretObject::externals().projectileSetTarget = [](Object &, const Object *) {};

        Object *firedObject = reinterpret_cast<Object *>(1);
        bool needsDefender = true;
        Object plain;
        Object defender;
        // not an installation (the dynamic_cast to InstallationObject, RTTI)
        CHECK(FireTurretBinding::fireTurret(plain, &defender, true, firedObject, needsDefender) == GamePlaybackServices::TFR_notInstallation);
        CHECK(firedObject == 0 && !needsDefender);

        ClientInstallationObjectTemplate *const installationTemplate = new ClientInstallationObjectTemplate("object/installation/test/shared_unit.iff");
        InstallationObject *const installation = new InstallationObject(installationTemplate);
        // an installation without children, then with a child that is not a turret
        CHECK(FireTurretBinding::fireTurret(*installation, &defender, true, firedObject, needsDefender) == GamePlaybackServices::TFR_noTurret);
        installation->addChildObject_o(new Object());
        CHECK(FireTurretBinding::fireTurret(*installation, &defender, true, firedObject, needsDefender) == GamePlaybackServices::TFR_noTurret);
        CHECK(firedObject == 0 && !needsDefender);

        TurretObject *const turret = new TurretObject(2.0f);
        installation->addChildObject_o(turret);
        // a turret but no defender: the script needs one (aborted by the playback library)
        CHECK(FireTurretBinding::fireTurret(*installation, 0, true, firedObject, needsDefender) == GamePlaybackServices::TFR_noTurret);
        CHECK(needsDefender && firedObject == 0);
        // a turret without a weapon fires nothing but takes the target
        CHECK(FireTurretBinding::fireTurret(*installation, &defender, false, firedObject, needsDefender) == GamePlaybackServices::TFR_fired);
        CHECK(turret->getTarget() == &defender && firedObject == 0 && !needsDefender);
        CHECK_EQ(g_turretProjectiles, 0);

        // with a weapon: TurretObject::fire creates the projectile (createProjectile(template, !hit, false)), which goes back as the fired object
        ClientWeaponObjectTemplate *const weaponTemplate = new ClientWeaponObjectTemplate("object/weapon/test/shared_w23_06_turret.iff");
        weaponTemplate->addReference();   // the turret releases its reference in the destructor
        Transform muzzle;
        muzzle.setPosition_p(Vector(0.0f, 0.0f, 1.0f));
        turret->setWeapon(weaponTemplate, muzzle, 30.0f, 4.0f);
        CHECK(FireTurretBinding::fireTurret(*installation, &defender, false, firedObject, needsDefender) == GamePlaybackServices::TFR_fired);
        CHECK_EQ(g_turretProjectiles, 1);
        CHECK(g_turretMiss);   // isHit false -> a miss
        CHECK(firedObject != 0 && firedObject == turret->getProjectile());
        CHECK(FireTurretBinding::fireTurret(*installation, &defender, true, firedObject, needsDefender) == GamePlaybackServices::TFR_fired);
        CHECK(!g_turretMiss && g_turretProjectiles == 2 && firedObject == turret->getProjectile());
        delete installation;

        FireTurretBinding::install();
        CHECK(FireTurretBinding::isInstalled() && GamePlaybackServices::getHooks().fireTurret == &FireTurretBinding::fireTurret);
        // the playback library's wrapper reaches the binding
        Object *viaWrapper = reinterpret_cast<Object *>(1);
        CHECK(GamePlaybackServices::fireTurret(plain, &defender, true, viaWrapper, needsDefender) == GamePlaybackServices::TFR_notInstallation && viaWrapper == 0);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ConfigSharedObject::installDefaults();
    CellProperty::install();
    Object::install(false);              // the pool of the world transforms of attached objects
    Transform::useSseMultiply(false);    // heap objects are not 16 byte aligned (Object::addChildObject_o concatenates transforms)
    Random::install(2306);

    testCameraCurves();
    testExplosionSchedule();
    testMissileKernels();
    testProjectileAdvance();
    testMessageNames();
    testCountermeasure();
    testFireTurret();

    std::printf("w23_06_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
