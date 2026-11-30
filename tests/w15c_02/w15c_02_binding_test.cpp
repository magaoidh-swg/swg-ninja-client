// w15c_02_binding_test.cpp -- the production bindings of the world and object wiring, without assets.  Every group asserts that a seam that used to log
// "UNIMPLEMENTED" now reaches the function that implements it, and that the function is the right one:
//   * CollisionCallbackManager -> CollisionWorld: the four callbacks CollisionWorld holds after the production binding +
//     CollisionCallbackManager::install are the manager's own functions, and intersectAndReflect over the bound CollisionProperty / extent queries returns the
//     geometry worked out by hand below
//   * the Guild and ManufactureSchematic create functions of the object factory
//   * the rotating dynamics of the interesting object disk, the clear flora notification, the door Tweakable parameters
//   * the resource container icon, the mount / saddle hooks and the lot manager terrain queries are bound (compared with the hook table defaults)
//   * the CuiPreferences bound "callback manager" hooks on their production owner ScreenHostsInternal::installChatPrefsHooks
#include "TestHarness.h"

#include "Appearance.h"
#include "CellProperty.h"
#include "ClientClearCollidableFloraNotification.h"
#include "ClientGroupObjectTemplate.h"
#include "ClientGuildObjectTemplate.h"
#include "ClientManufactureSchematicObjectTemplate.h"
#include "ClientMissionObject.h"
#include "ClientMissionObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "CollisionCallbackManager.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "CollisionWorldExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureMountExternals.h"
#include "CuiPreferences.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GroupObject.h"
#include "GuildObject.h"
#include "LotManager.h"
#include "ManufactureSchematicObject.h"
#include "MemoryBlockManager.h"
#include "MultiShape.h"
#include "NoRenderAppearance.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "ResourceContainerObject.h"
#include "RotationDynamics.h"
#include "SaddleExternals.h"
#include "ScreenHostsInternal.h"
#include "SetupClientGame.h"
#include "SimpleExtent.h"
#include "Sphere.h"
#include "StructureInstall.h"
#include "TerrainSeams.h"
#include "Transform.h"
#include "Tweakable.h"
#include "UtilityDiag.h"
#include "WorldObjectBindings.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    bool near(float a, float b, float tolerance = 1e-3f) { return std::fabs(a - b) <= tolerance; }

    // the number of pointer sized members of a hook table that differ between two snapshots (every member of the tables compared below is a function pointer)
    template <class Hooks>
    int differingMembers(const Hooks &a, const Hooks &b)
    {
        static_assert(sizeof(Hooks) % sizeof(void *) == 0, "a table of function pointers");
        const size_t count = sizeof(Hooks) / sizeof(void *);
        std::uintptr_t x[sizeof(Hooks) / sizeof(void *)];
        std::uintptr_t y[sizeof(Hooks) / sizeof(void *)];
        std::memcpy(x, &a, sizeof(Hooks));
        std::memcpy(y, &b, sizeof(Hooks));
        int differing = 0;
        for (size_t i = 0; i < count; ++i)
            if (x[i] != y[i])
                ++differing;
        return differing;
    }

    bool anyUnimplementedContains(const char *text)
    {
        const std::vector<std::string> &lines = UtilityDiag::recordedUnimplemented();
        for (size_t i = 0; i < lines.size(); ++i)
            if (lines[i].find(text) != std::string::npos)
                return true;
        return false;
    }

    // ---- CollisionCallbackManager -> CollisionWorld ----------------------------------------------------------------------------------------------------------
    bool canTest(Object *) { return true; }

    struct Thing
    {
        Thing(const Vector &position, float radius) : owner()
        {
            owner.setPosition_p(position);
            collision = new CollisionProperty(owner);
            owner.addProperty(*collision);
            collision->attachSourceExtent(new SimpleExtent(MultiShape(Sphere(Vector::zero, radius))));
        }
        Object owner;
        CollisionProperty *collision;
    };

    void testCollisionCallbackManager()
    {
        std::printf("-- CollisionCallbackManager -> CollisionWorld\n");
        UtilityDiag::setRecording(true);

        const CollisionWorld::RegisteredCallbacks before = CollisionWorld::getRegisteredCallbacks();
        CHECK(before.noCollisionDetectionThisFrame == nullptr && before.doCollisionDetectionOnHit == nullptr && before.doCollisionWithTerrain == nullptr);

        WorldObjectBindings::bindCollisionCallbackManager();
        CollisionCallbackManager::install();
        CollisionCallbackManager::registerCanTestCollisionDetectionOnObjectThisFrame(&canTest);

        const CollisionWorld::RegisteredCallbacks after = CollisionWorld::getRegisteredCallbacks();
        CHECK(after.noCollisionDetectionThisFrame == &CollisionCallbackManager::noCollisionDetectionThisFrame);
        CHECK(after.doCollisionDetectionOnHit == &CollisionCallbackManager::collisionDetectionOnHit);
        CHECK(after.doCollisionWithTerrain == &CollisionCallbackManager::doCollisionWithTerrain);
        CHECK(after.canTestCollisionDetectionOnObjectThisFrame == &canTest);
        CHECK(!anyUnimplementedContains("CollisionWorld"));
        CHECK(CollisionCallbackManager::isInstalled());

        // intersectAndReflect over the bound CollisionProperty::getQueryCapsule_w and BaseExtent::intersect.
        // The attacker is a sphere of radius 1 that moved from the origin to x = 10 (its last position is the identity transform); a wall sphere of radius 1 stands at
        // x = 6.  The query capsule runs from (0,0,0) to (10,0,0) with radius 1 + 1; the segment is extended by that radius to x = 12, hits the wall surface at x = 5
        // (time 5/12), the surface normal is -x, the attacker is moved back by 5 - 12 = -7 and bounces straight back (new reflection -x).
        Thing attacker(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        Thing wall(Vector(6.0f, 0.0f, 0.0f), 1.0f);
        attacker.owner.setPosition_p(Vector(10.0f, 0.0f, 0.0f));
        attacker.collision->setExtentsDirty(true);
        wall.collision->setExtentsDirty(true);
        CollisionCallbackManager::Result result;
        const bool hit = CollisionCallbackManager::intersectAndReflect(&attacker.owner, &wall.owner, result);
        CHECK(hit);
        if (hit)
        {
            CHECK(near(result.m_pointOfCollision_p.x, 5.0f) && near(result.m_pointOfCollision_p.y, 0.0f) && near(result.m_pointOfCollision_p.z, 0.0f));
            CHECK(near(result.m_normalOfSurface_p.x, -1.0f) && near(result.m_normalOfSurface_p.y, 0.0f) && near(result.m_normalOfSurface_p.z, 0.0f));
            CHECK(near(result.m_deltaToMoveBack_p.x, -7.0f) && near(result.m_deltaToMoveBack_p.y, 0.0f));
            CHECK(near(result.m_newReflection_p.x, -1.0f) && near(result.m_newReflection_p.y, 0.0f) && near(result.m_newReflection_p.z, 0.0f));
        }
        // a wall behind the attacker's path is missed
        Thing aside(Vector(6.0f, 8.0f, 0.0f), 1.0f);
        aside.collision->setExtentsDirty(true);
        CollisionCallbackManager::Result missResult;
        CHECK(!CollisionCallbackManager::intersectAndReflect(&attacker.owner, &aside.owner, missResult));
        // no TerrainObject exists: the terrain query answers false without a log line
        CollisionCallbackManager::Result terrainResult;
        CHECK(!CollisionCallbackManager::intersectAndReflectWithTerrain(&attacker.owner, terrainResult));
        CHECK(!anyUnimplementedContains("CollisionProperty query capsule"));
        UtilityDiag::setRecording(false);
    }

    // door Tweakable -
    class TweakAppearance : public NoRenderAppearance, public Tweakable
    {
    public:
        TweakAppearance() : NoRenderAppearance(nullptr), calls(0) { value[0] = value[1] = -1.0f; }
        virtual float getTweakParameter(int index) const { return index == 0 || index == 1 ? value[index] : 0.0f; }
        virtual void setTweakParameter(int index, float v)
        {
            ++calls;
            if (index == 0 || index == 1)
                value[index] = v;
        }
        float value[2];
        int calls;
    };

    void testDoorTweakable()
    {
        std::printf("-- DoorObject::alter Tweakable parameters\n");
        UtilityDiag::setRecording(true);
        CollisionWorldExternals::resetHooks();
        TweakAppearance tweakable;
        NoRenderAppearance plain(nullptr);
        CollisionWorldExternals::hooks().appearanceSetTweakParameters(&tweakable, 0.25f, 0.75f);
        CHECK(tweakable.calls == 2 && near(tweakable.value[0], 0.25f, 0.0f) && near(tweakable.value[1], 0.75f, 0.0f));   // slot 2 with (0, p0) and (1, p1)
        CollisionWorldExternals::hooks().appearanceSetTweakParameters(&plain, 0.5f, 0.5f);                                // dynamic_cast fails: nothing set, nothing logged
        CHECK(!anyUnimplementedContains("Tweakable"));
        UtilityDiag::setRecording(false);
    }

    // ---- object factory, rotating dynamics, notifications, resource icon ------------------------------------------------------------------------------------
    void testObjectFactories()
    {
        std::printf("-- object factory: GroupObject, GuildObject, ClientMissionObject and "
                    "ManufactureSchematicObject\n");
        WorldObjectBindings::bindObjectFactories();
        ClientGuildObjectTemplate guildTemplate("object/guild/test/shared_guild.iff");
        Object *const guild = guildTemplate.createObject();
        CHECK(guild != nullptr && dynamic_cast<GuildObject *>(guild) != nullptr);
        ClientManufactureSchematicObjectTemplate schematicTemplate("object/manufacture_schematic/test/shared_schematic.iff");
        Object *const schematic = schematicTemplate.createObject();
        CHECK(schematic != nullptr && dynamic_cast<ManufactureSchematicObject *>(schematic) != nullptr);
        CHECK(!ObjectExternals::wasUnimplementedLogged("createObject of GuildObject (ctor 0x70b5f0): the object class belongs to another part of the client, no create function registered"));
        CHECK(!ObjectExternals::wasUnimplementedLogged("createObject of ManufactureSchematicObject (ctor 0x701500): the object class belongs to another part of the client, no create function registered"));
        // the group and mission objects the server creates (the group window, the mission terminals and the datapad missions need them)
        ClientGroupObjectTemplate groupTemplate("object/group/test/shared_group.iff");
        Object *const group = groupTemplate.createObject();
        CHECK(group != nullptr && dynamic_cast<GroupObject *>(group) != nullptr);
        ClientMissionObjectTemplate missionTemplate("object/mission/test/shared_mission.iff");
        Object *const mission = missionTemplate.createObject();
        CHECK(mission != nullptr && dynamic_cast<ClientMissionObject *>(mission) != nullptr);
        CHECK(!ObjectExternals::wasUnimplementedLogged("createObject of GroupObject (ctor 0x67afc0): the object class belongs to another part of the client, no create function registered"));
        CHECK(!ObjectExternals::wasUnimplementedLogged("createObject of MissionObject (ctor 0x6c34b0): the object class belongs to another part of the client, no create function registered"));
        delete guild;
        delete schematic;
        delete group;
        delete mission;
    }

    void testRotatingDynamics()
    {
        std::printf("-- rotating dynamics of the interesting object disk\n");
        WorldObjectBindings::bindRotatingDynamics();
        Object disk;
        Dynamics *const dynamics = ClientObjectExternals::hooks().createRotatingDynamics(disk, 0.5f, 0.0f, 0.0f);
        CHECK(dynamics != nullptr && dynamic_cast<RotationDynamics *>(dynamics) != nullptr);
        if (!dynamics)
            return;
        disk.setDynamics(dynamics);   // the object owns it from now on
        CHECK(near(disk.getTransform_o2p().matrix[0][0], 1.0f, 0.0f));
        for (int i = 0; i < 10; ++i)
            disk.getDynamics()->alter(1.0f);   // the state ramps in over 5 s (StateDynamics), then runs at 0.5 rad / s: about 4 rad in total
        const float cosine = disk.getTransform_o2p().matrix[0][0];
        CHECK(cosine < 0.99f && cosine > -0.99f);
        CHECK(near(cosine, std::cos(0.5f * (0.2f + 0.4f + 0.6f + 0.8f + 1.0f + 5.0f)), 0.15f));   // ramp fractions k/5 of a second each, then five full seconds
    }

    void testNotificationsAndIcon()
    {
        std::printf("-- clear flora notification, resource container icon\n");
        ClientObjectExternals::resetHooks();
        StructureInstall::installStructures();
        const ObjectNotification *const flora = ClientObjectExternals::hooks().getClearFloraNotification();
        CHECK(flora == &ClientClearCollidableFloraNotification::getInstance());
        CHECK(ClientObjectExternals::hooks().getNoBuildNotification() != nullptr && ClientObjectExternals::hooks().getStructureFootprintNotification() != nullptr);
        // without a terrain or a template the notification does nothing
        Object bare;
        ClientClearCollidableFloraNotification::getInstance().addToWorld(bare);
        ClientClearCollidableFloraNotification::getInstance().removeFromWorld(bare);

        const ClientObjectExternals::Hooks defaults = ClientObjectExternals::hooks();
        WorldObjectBindings::bindResourceContainerIcon();
        CHECK(ClientObjectExternals::hooks().resourceContainerApplyIcon != defaults.resourceContainerApplyIcon);
        ClientObjectExternals::resetHooks();
        const ClientObjectExternals::Hooks fresh = ClientObjectExternals::hooks();
        WorldObjectBindings::bindRotatingDynamics();
        CHECK(ClientObjectExternals::hooks().createRotatingDynamics != fresh.createRotatingDynamics);
    }

    // ---- confirm only: mounts and lots ------------------------------------------------------------------------------------------------------------------------
    void testMountsAndLots()
    {
        std::printf("-- mounts (SetupClientGame::bindMountSeams) and lots (TerrainSeams::bind) are bound\n");
        CreatureMountExternals::resetHooks();
        SaddleExternals::resetHooks();
        const CreatureMountExternals::Hooks mountDefaults = CreatureMountExternals::hooks();
        const SaddleExternals::Hooks saddleDefaults = SaddleExternals::hooks();
        SetupClientGame::bindMountSeams();
        CHECK(differingMembers(mountDefaults, CreatureMountExternals::hooks()) == 16);   // every CreatureMountExternals hook (SetupClientGame.cpp mh.*)
        CHECK(differingMembers(saddleDefaults, SaddleExternals::hooks()) == 2);          // createHardpointObject, getHardpointObjectName (the hover hook is VehicleHoverBinding's)
        CHECK(CreatureMountExternals::hooks().isSpaceScene != nullptr && CreatureMountExternals::hooks().setGroundSceneCamera != nullptr);

        CHECK(LotManager::getTerrainQueries() == nullptr);
        TerrainSeams::bind();                                  // TerrainSeams.cpp:172 LotManager::setTerrainQueries(&s_lotQueries)
        CHECK(LotManager::getTerrainQueries() != nullptr);
    }

    // ---- the CuiPreferences bound "callback manager" ----------------------------------------------------------------------------------------------------------
    // the seams have one production owner, ScreenHostsInternal::installChatPrefsHooks (from ClientScreenHosts::installAll).
    // w15c_01_hooks_test drives the receivers with CuiPreferences installed; this group checks the uninstalled case.
    void testCallbackManagerBinding()
    {
        std::printf("-- callback manager seams on their production owner ChatPrefsHooks: callbackManager* / showInterestingAppearance\n");
        ClientObjectExternals::resetHooks();
        const ClientObjectExternals::Hooks defaults = ClientObjectExternals::hooks();
        ScreenHostsInternal::installChatPrefsHooks();
        const ClientObjectExternals::Hooks &h = ClientObjectExternals::hooks();
        CHECK(h.callbackManagerIsInstalled != defaults.callbackManagerIsInstalled && h.callbackManagerAdd != defaults.callbackManagerAdd &&
              h.callbackManagerRemove != defaults.callbackManagerRemove && h.showInterestingAppearance == &CuiPreferences::getShowInterestingAppearance);
        CHECK(h.callbackManagerIsInstalled() == CuiPreferences::isInstalled());
        CHECK(h.showInterestingAppearance());
        // CuiPreferences is not installed here: there is no callback to listen to, so nothing is attached (and removing is harmless)
        Object plain;
        h.callbackManagerAdd(plain);
        h.callbackManagerRemove(plain);
        CHECK(ScreenHostsInternal::getTangibleReceiverCount() == 0);
        ScreenHostsInternal::removeChatPrefsHooks();
        CHECK(ClientObjectExternals::hooks().callbackManagerAdd == defaults.callbackManagerAdd);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    SimpleExtent::install();
    FoundationDebug::setThrowOnFatal(true);
    Object::install(false);
    CellProperty::install();
    ObjectExternals::installSharedObjectHooks();
    CreatureBuildingInstall::installCreatureBuilding();
    try
    {
        testCollisionCallbackManager();
        testDoorTweakable();
        testObjectFactories();
        testRotatingDynamics();
        testNotificationsAndIcon();
        testMountsAndLots();
        testCallbackManagerBinding();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("w15c_02_binding_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
