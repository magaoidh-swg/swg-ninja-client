// w12_04_overlay_seams_test -- the target bracket seams of SwgCuiAllTargets bound to the world (src/client/cuiGame/hosts/CombatHudSeams.cpp), with expectations
// derived by hand (no client install needed):
//   * every seam has a function after the installs: getTargetingCamera, getTargetScreenCenter,
//     findObjectsInSphere, getTargetCandidate, isTargetSeenFromCamera, projectTargetToScreen, get / setTargetTextHeight,
//     getTargetAccuracy, isSphereInView, getTargetSphere, getCameraClipPlanes, getWaypoints, setCommandIcon, createStatusPanel,
//     createReticle, and NetworkScene::drawHud
//   * the hit chance estimate: the posture / movement modifier tables for every posture, aiming, the clamp to 0 .. 1, the target's own modifier
//   * the camera seams over a camera with a known frustum (isSphereInView, the clip planes, the camera frame), the candidate record of an object, the sphere of an object
#include "TestHarness.h"

#include "AbstractFile.h"
#include "Callback.h"
#include "Camera.h"
#include "ClientController.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientWaypointObject.h"
#include "CombatHudHost.h"
#include "CombatHudSeams.h"
#include "ConfigFile.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "CuiCombatBindings.h"
#include "Fatal.h"
#include "Game.h"
#include "GroundHudBindings.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiGroundRadarHost.h"
#include "StubGraphicsApi.h"
#include "Transform.h"
#include "UnicodeUtils.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return nullptr; }
    };

    bool isClose(float a, float b, float tolerance = 1e-5f) { return std::fabs(a - b) <= tolerance; }

    class TestCamera : public Camera
    {
    public:
        virtual void drawScene() const {}
    };

    // a controller whose speed the test sets (CreatureController's is the constant 0.0)
    class SpeedController : public ClientController
    {
    public:
        explicit SpeedController(Object *owner) : ClientController(owner), speed(0.0f) {}
        virtual float getTransformSendSpeed() const { return speed; }
        float speed;
    };

    void testBound()
    {
        std::printf("-- the seams are bound\n");
        CombatHud::Services &s = CombatHud::services();
        CHECK(static_cast<bool>(s.getTargetingCamera));
        CHECK(static_cast<bool>(s.getTargetScreenCenter));
        CHECK(static_cast<bool>(s.findObjectsInSphere));
        CHECK(static_cast<bool>(s.getTargetCandidate));
        CHECK(static_cast<bool>(s.isTargetSeenFromCamera));
        CHECK(static_cast<bool>(s.projectTargetToScreen));
        CHECK(static_cast<bool>(s.getTargetTextHeight));
        CHECK(static_cast<bool>(s.setTargetTextHeight));
        CHECK(static_cast<bool>(s.getTargetAccuracy));
        CHECK(static_cast<bool>(s.isSphereInView));
        CHECK(static_cast<bool>(s.getTargetSphere));
        CHECK(static_cast<bool>(s.getCameraClipPlanes));
        CHECK(static_cast<bool>(s.getWaypoints));
        CHECK(static_cast<bool>(s.setCommandIcon));
        CHECK(static_cast<bool>(s.createStatusPanel));
        CHECK(static_cast<bool>(s.createReticle));
        CHECK(NetworkScene::getDrawHudFunction() != nullptr);
        CHECK(static_cast<bool>(SwgCuiGroundRadarHost::services().getActiveWaypoints));
        CHECK(static_cast<bool>(SwgCuiGroundRadarHost::services().getWaypointColor));
    }

    void testWaypointList()
    {
        std::printf("-- getWaypoints / radar list: nothing is active\n");
        std::vector<CombatHud::WaypointInfo> list;
        CombatHud::getWaypoints(list);
        CHECK(list.empty());
        std::vector<const ClientWaypointObject *> radar;
        SwgCuiGroundRadarHost::services().getActiveWaypoints(radar);
        CHECK(radar.empty());
    }

    // the tables (nine floats each) per posture group, hand-decoded from the image
    void testPostureModifier()
    {
        std::printf("-- the posture / movement modifier and its four tables\n");
        using namespace CombatHudSeams;
        const float *t = kShooterOther;
        // upright, blocking, flying, ridingCreature, knockedDown: idle t[0], moving t[2], running t[3]; flying adds t[8]
        const unsigned char group1[5] = { 0, 4, 6, 11, 12 };
        for (int i = 0; i < 5; ++i)
        {
            const float base = group1[i] == 6 ? t[8] : 0.0f;
            CHECK(isClose(postureModifier(group1[i], t, false, false), base + t[0]));
            CHECK(isClose(postureModifier(group1[i], t, false, true), base + t[2]));
            CHECK(isClose(postureModifier(group1[i], t, true, true), base + t[3]));
            CHECK(isClose(postureModifier(group1[i], t, true, false), base + t[3]));      // "running" decides before "moving"
        }
        // crouched, climbing, sitting, drivingVehicle: t[4] still, t[5] moving
        const unsigned char group2[4] = { 1, 5, 8, 10 };
        for (int i = 0; i < 4; ++i)
        {
            CHECK(isClose(postureModifier(group2[i], t, false, false), t[4]));
            CHECK(isClose(postureModifier(group2[i], t, false, true), t[5]));
            CHECK(isClose(postureModifier(group2[i], t, true, true), t[5]));
        }
        // prone, lyingDown: t[6] still, t[7] moving
        CHECK(isClose(postureModifier(2, t, false, false), t[6]));
        CHECK(isClose(postureModifier(7, t, false, true), t[7]));
        // sneaking: t[1]; everything else (skillAnimating 9, incapacitated 13, dead 14, 15 ...): 0
        CHECK(isClose(postureModifier(3, t, true, true), t[1]));
        CHECK(isClose(postureModifier(9, t, true, true), 0.0f));
        CHECK(isClose(postureModifier(13, t, false, false), 0.0f));
        CHECK(isClose(postureModifier(14, t, false, false), 0.0f));

        // the values themselves (the IEEE words read from the image)
        CHECK(isClose(kShooterRanged[1], -0.06f) && isClose(kShooterRanged[2], -0.2f) && isClose(kShooterRanged[3], -0.3f) && isClose(kShooterRanged[4], 0.15f) && isClose(kShooterRanged[6], 0.3f));
        CHECK(isClose(kShooterOther[1], -0.2f) && isClose(kShooterOther[2], -0.5f) && isClose(kShooterOther[3], -0.15f) && isClose(kShooterOther[4], 0.1f) && isClose(kShooterOther[7], -0.4f));
        CHECK(isClose(kTargetRanged[0], 0.1f) && isClose(kTargetRanged[3], -0.15f) && isClose(kTargetRanged[6], -0.15f));
        CHECK(isClose(kTargetOther[3], 0.1f) && isClose(kTargetOther[6], 0.3f) && isClose(kTargetOther[7], 0.45f) && isClose(kTargetOther[8], 0.4f));
    }

    void testAccuracy(CreatureObject &shooter, CreatureObject &target)
    {
        std::printf("-- the hit chance estimate over two creatures (no weapon: the other tables)\n");
        SpeedController *shooterController = new SpeedController(&shooter);
        SpeedController *const targetController = new SpeedController(&target);
        shooter.setController(shooterController);
        target.setController(targetController);
        // the creatures of a template without a walk speed walk at 0: any speed above zero is both "moving" and "running" (the speed above the walk speed)
        const float walk = static_cast<float>(shooter.getWalkSpeedExact(false));
        CHECK(walk == 0.0f);
        float accuracy = -1.0f;

        // upright and still: 0.35 (the target is null: only the shooter counts)
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, static_cast<const Object *>(nullptr), 10.0f, accuracy));
        CHECK(isClose(accuracy, 0.35f));
        // the target is still too: its table entry for upright / still is 0
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, &target, 10.0f, accuracy));
        CHECK(isClose(accuracy, 0.35f));
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, &target, -4.0f, accuracy));          // a negative distance counts as 0
        CHECK(isClose(accuracy, 0.35f));

        // aiming (state 3) adds 0.25
        shooter.setState(3, true);
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, static_cast<const Object *>(nullptr), 10.0f, accuracy));
        CHECK(isClose(accuracy, 0.60f));
        shooter.setState(3, false);

        // the shooter runs (speed above the walk speed): upright table [3] = -0.15
        shooterController->speed = 1.0f;
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, static_cast<const Object *>(nullptr), 1.0f, accuracy));
        CHECK(isClose(accuracy, 0.35f - 0.15f));
        // kneeling while moving: table [5] = 0; the 0.35 stays
        shooter.setVisualPosture(1);
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, static_cast<const Object *>(nullptr), 1.0f, accuracy));
        CHECK(isClose(accuracy, 0.35f));
        // prone and moving: [7] = -0.4 -> below zero clamps to 0
        shooter.setVisualPosture(2);
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, static_cast<const Object *>(nullptr), 1.0f, accuracy));
        CHECK(accuracy == 0.0f);
        shooter.setVisualPosture(0);
        shooterController->speed = 0.0f;

        // the shooter's posture (still): the table entries
        const float expectedShooter[15] = { 0.0f, 0.1f, -0.3f, -0.2f, 0.0f, 0.1f, -0.1f, -0.3f, 0.1f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f };   // t[0], t[4], t[6], t[1], t[0], t[4], t[0]+t[8], t[6], t[4], 0, t[4], t[0], t[0], 0, 0
        for (int posture = 0; posture < 15; ++posture)
        {
            shooter.setVisualPosture(static_cast<uint8_t>(posture));
            float clampedExpected = 0.35f + expectedShooter[posture];
            if (clampedExpected < 0.0f)
                clampedExpected = 0.0f;
            CHECK(CombatHudSeams::getTargetAccuracy(shooter, static_cast<const Object *>(nullptr), 10.0f, accuracy));
            CHECK(isClose(accuracy, clampedExpected, 1e-5f));
        }
        shooter.setVisualPosture(0);

        // the target's posture and movement add their own entries of the target table
        target.setVisualPosture(2);                                                            // prone, still: [6] = +0.3
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, &target, 10.0f, accuracy));
        CHECK(isClose(accuracy, 0.65f));
        target.setVisualPosture(0);
        targetController->speed = 1.0f;                                                        // upright, running: [3] = +0.1
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, &target, 10.0f, accuracy));
        CHECK(isClose(accuracy, 0.45f));
        // 1.0 is the ceiling: aiming (+0.25) at a target lying down and moving ([7] = +0.45) is 1.05
        shooter.setState(3, true);
        target.setVisualPosture(7);
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, &target, 10.0f, accuracy));
        CHECK(accuracy == 1.0f);
        shooter.setState(3, false);
        target.setVisualPosture(0);
        targetController->speed = 0.0f;

        // the bound seam asks Game for the player creature (the shooter here)
        CHECK(CombatHud::getTargetAccuracy(9200, 10.0f, accuracy));
        CHECK(isClose(accuracy, 0.35f));

        // without a controller there is no estimate and the output stays as it was, but the original returns AL = 0xb0 (`mov al, 0xb0`): true
        shooter.setController(nullptr);                                                        // (deletes the controller)
        accuracy = 0.123f;
        CHECK(CombatHudSeams::getTargetAccuracy(shooter, static_cast<const Object *>(nullptr), 10.0f, accuracy));
        CHECK(accuracy == 0.123f);
        CHECK(CombatHud::getTargetAccuracy(9200, 10.0f, accuracy));
        CHECK(accuracy == 0.123f);
        shooterController = new SpeedController(&shooter);
        shooter.setController(shooterController);
    }

    void testCameraSeams(CreatureObject &player, CreatureObject &target)
    {
        std::printf("-- the camera seams over a camera at the origin looking along +z (90 degrees horizontal field of view)\n");
        TestCamera camera;
        camera.setViewport(0, 0, 800, 600);
        std::printf("   [1]\n");
        camera.setNearPlane(1.0f);
        std::printf("   [2]\n");
        camera.setFarPlane(1000.0f);
        std::printf("   [3]\n");
        camera.setHorizontalFieldOfView(1.5707963f);
        std::printf("   [4]\n");
        CombatHudSeams::setCameraForTest(&camera);

        CombatHud::CameraFrame frame;
        std::printf("   [5]\n");
        CHECK(CombatHud::getTargetingCamera(frame) && frame.valid);
        std::printf("   [6]\n");
        CHECK(isClose(frame.matrix[0][0], 1.0f) && isClose(frame.matrix[1][1], 1.0f) && isClose(frame.matrix[2][2], 1.0f));
        std::printf("   [7]\n");
        CHECK(isClose(frame.matrix[0][3], 0.0f) && isClose(frame.matrix[1][3], 0.0f) && isClose(frame.matrix[2][3], 0.0f));
        std::printf("   [8]\n");
        Transform moved;
        moved.setPosition_p(Vector(4.0f, 5.0f, 6.0f));
        camera.setTransform_o2p(moved);
        std::printf("   [9]\n");
        CHECK(CombatHud::getTargetingCamera(frame));
        std::printf("   [10]\n");
        CHECK(isClose(frame.matrix[0][3], 4.0f) && isClose(frame.matrix[1][3], 5.0f) && isClose(frame.matrix[2][3], 6.0f));
        std::printf("   [11]\n");
        camera.setTransform_o2p(Transform());
        std::printf("   [12]\n");

        // isSphereInView (Camera::testVisibility_w): in front within the 90 degree cone, beside it, behind
        const float ahead[3] = { 0.0f, 0.0f, 10.0f };
        const float aside[3] = { 100.0f, 0.0f, 10.0f };
        const float behind[3] = { 0.0f, 0.0f, -10.0f };
        CHECK(CombatHud::isSphereInView(ahead, 1.0f));
        std::printf("   [13]\n");
        CHECK(!CombatHud::isSphereInView(aside, 1.0f));
        std::printf("   [14]\n");
        CHECK(CombatHud::isSphereInView(aside, 95.0f));                                       // a big sphere reaches into the view
        std::printf("   [15]\n");
        CHECK(!CombatHud::isSphereInView(behind, 1.0f));
        std::printf("   [16]\n");

        // the clip planes (the camera's volume +0x170): six planes of the frustum, each with a unit normal pointing out
        std::vector<CombatHud::ClipPlane> planes;
        CombatHud::getCameraClipPlanes(planes);
        std::printf("   [17]\n");
        CHECK(planes.size() >= 4);
        std::printf("   [18]\n");
        for (size_t i = 0; i < planes.size(); ++i)
        {
            const float length = std::sqrt(planes[i].a * planes[i].a + planes[i].b * planes[i].b + planes[i].c * planes[i].c);
            CHECK(isClose(length, 1.0f, 1e-3f));
        std::printf("   [19]\n");
        }
        // a point in the middle of the view is inside every plane (a*x + b*y + c*z + d <= 0)
        bool inside = true;
        for (size_t i = 0; i < planes.size(); ++i)
            if (planes[i].a * 0.0f + planes[i].b * 0.0f + planes[i].c * 10.0f + planes[i].d > 0.0f)
                inside = false;
        CHECK(inside);
        std::printf("   [20]\n");

        // the sphere of an object: the appearance sphere (none: the position, radius 0)
        target.setPosition_p(Vector(2.0f, 3.0f, 40.0f));
        float center[3] = { 0.0f, 0.0f, 0.0f };
        float radius = -1.0f;
        CHECK(CombatHud::getTargetSphere(9200, center, radius));
        std::printf("   [21]\n");
        CHECK(isClose(center[0], 2.0f) && isClose(center[1], 3.0f) && isClose(center[2], 40.0f) && radius == 0.0f);
        std::printf("   [22]\n");
        CHECK(!CombatHud::getTargetSphere(424242, center, radius));
        std::printf("   [23]\n");
        CHECK(!CombatHud::getTargetSphere(CombatHud::InvalidObjectId, center, radius));
        std::printf("   [24]\n");

        // the candidate record (the area scan's entry)
        const CombatHud::TargetCandidate candidate = CombatHud::getTargetCandidate(9200);
        CHECK(candidate.id == 9200 && candidate.facts.exists && candidate.facts.isTangible && candidate.facts.isCreature);
        std::printf("   [25]\n");
        CHECK(candidate.inVisibleCell);                                                       // contained by nothing
        std::printf("   [26]\n");
        CHECK(isClose(candidate.position[0], 2.0f) && isClose(candidate.position[2], 40.0f));
        std::printf("   [27]\n");
        CHECK(candidate.radius == 0.0f);
        std::printf("   [28]\n");
        CHECK(candidate.primaryDefender == CombatHud::InvalidObjectId);
        std::printf("   [29]\n");
        CHECK(!CombatHud::getTargetCandidate(777777).facts.exists);
        std::printf("   [30]\n");

        // the text height of the name tags is a per object offset
        CHECK_EQ(CombatHud::getTargetTextHeight(9200), 0);
        CombatHud::setTargetTextHeight(9200, -37);
        std::printf("   [31]\n");
        CHECK_EQ(CombatHud::getTargetTextHeight(9200), -37);
        CombatHud::setTargetTextHeight(9200, 0);
        std::printf("   [32]\n");

        // nothing is found around the origin in an empty world
        std::vector<CombatHud::ObjectId> found;
        const float origin[3] = { 0.0f, 0.0f, 0.0f };
        CombatHud::findObjectsInSphere(origin, 500.0f, found);
        std::printf("   [33]\n");
        CHECK(found.empty());
        std::printf("   [34]\n");

        // without the camera of a ground scene the seams answer "nothing"
        CombatHudSeams::setCameraForTest(nullptr);
        CHECK(!CombatHud::getTargetingCamera(frame));
        std::printf("   [35]\n");
        CHECK(!CombatHud::isSphereInView(ahead, 1.0f));
        std::printf("   [36]\n");
        planes.clear();
        CombatHud::getCameraClipPlanes(planes);
        std::printf("   [37]\n");
        CHECK(planes.empty());
        std::printf("   [38]\n");
        int x = 0, y = 0;
        CHECK(!CombatHud::projectTargetToScreen(9200, x, y));
        std::printf("   [39]\n");
        CHECK(!CombatHud::isTargetSeenFromCamera(9200));
        std::printf("   [40]\n");
        (void)player;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *text) { std::printf("REPORT %s\n", text); });
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    ClientObjectExternals::resetHooks();
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
    CreatureBuildingInstall::installCreatureBuilding();
    Callback::install();
    struct NullNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static NullNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };

    CombatHud::reset();
    ConfigFile clientConfig;
    clientConfig.loadString("[ClientGame]\n\thudDisabled=0\n", ".", "<w12_04>");
    GroundHudBindings::install(clientConfig);                    // getObjectFacts, getPlayerCreatureId ...
    ScreenHostsInternal::installTargetingHost();                  // createStatusPanel
    ScreenHostsInternal::installCombatHudSeams();
    CuiCombatBindings::installCombatHud();                        // createReticle
    CombatHud::clearUnimplementedReports();

    testBound();
    testWaypointList();
    testPostureModifier();

    ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_w12_04.iff");
    CreatureObject *const player = new CreatureObject(&creatureTemplate);
    player->setNetworkId(NetworkId(9100));
    CreatureObject *const target = new CreatureObject(&creatureTemplate);
    target->setNetworkId(NetworkId(9200));
    NetworkScene scene("w12_04");
    scene.setPlayer(player);
    Game::setScene(&scene);

    testAccuracy(*player, *target);
    testCameraSeams(*player, *target);

    // none of the seams logged UNIMPLEMENTED
    for (std::set<std::string>::const_iterator it = CombatHud::unimplementedReports().begin(); it != CombatHud::unimplementedReports().end(); ++it)
        std::printf("   unexpected UNIMPLEMENTED: %s\n", it->c_str());
    CHECK(CombatHud::unimplementedReports().empty());

    Game::setScene(nullptr);
    delete target;
    delete player;
    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
