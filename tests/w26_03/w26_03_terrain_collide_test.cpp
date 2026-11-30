// w26_03_terrain_collide_test -- the terrain part of ClientWorld::collide (-> internalCollide) with the PRODUCTION binding
// SetupClientGame::bindClientWorldTerrain (the hooks SetupClientGame::install sets).  FreeChaseCamera::alter casts its rays with flags 0xcd
// (CF_terrain | CF_tangible | CF_tangibleNotTargetable | 0x40 | 0x80), the default CollideParameters and no exclude object; while the terrain hooks
// stay on their "no hit" defaults those rays go through the ground (the chase camera pitched under the player ends below the terrain).
// The terrain object is a real TerrainObject (its collide functions move the segment into the object frame and the hit back out) moved and turned in the world, carrying
// a flat test appearance (the plane y = 0 of its frame).  Expectations worked out by hand:
//   * CF_terrain: the hit is the terrain's, in world space, with the terrain object as the collision object (it writes *info = this)
//   * CF_terrainFlora (not part of the camera's 0xcd): the terrain object asks appearance slot 69 and leaves the object of the zeroed info alone
//   * no terrain object: no terrain query at all.
#include "TestHarness.h"

#include "CellProperty.h"
#include "ClientWorld.h"
#include "ClientWorldExternals.h"
#include "CollisionInfo.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PerThreadData.h"
#include "SetupClientGame.h"
#include "SimpleExtent.h"
#include "TerrainAppearance.h"
#include "TerrainObject.h"
#include "Transform.h"

#include <cmath>
#include <cstdio>

namespace
{
    const unsigned kCameraFlags = 0xcdu;   // FreeChaseCamera::alter (both the single ray and the offset rays)

    // the plane y = 0 of the object frame, hit from above; slot 69 (collideObjects) reports a "flora" hit half way down the segment
    class FlatTerrain : public TerrainAppearance
    {
    public:
        FlatTerrain() : TerrainAppearance(nullptr), collideCalls(0), objectCalls(0) {}
        bool collide(const Vector &start_o, const Vector &end_o, const void *, void *collisionInfo) const override
        {
            ++collideCalls;
            lastStart_o = start_o;
            lastEnd_o = end_o;
            if (!(start_o.y > 0.0f && end_o.y < 0.0f))
                return false;
            const float t = start_o.y / (start_o.y - end_o.y);
            CollisionInfo *const info = static_cast<CollisionInfo *>(collisionInfo);
            info->m_point = Vector(start_o.x + (end_o.x - start_o.x) * t, 0.0f, start_o.z + (end_o.z - start_o.z) * t);
            info->m_normal = Vector(0.0f, 1.0f, 0.0f);
            return true;
        }
        bool collideObjects(const Vector &start_o, const Vector &end_o, void *collisionInfo) const override
        {
            ++objectCalls;
            CollisionInfo *const info = static_cast<CollisionInfo *>(collisionInfo);
            info->m_point = Vector((start_o.x + end_o.x) * 0.5f, (start_o.y + end_o.y) * 0.5f, (start_o.z + end_o.z) * 0.5f);
            info->m_normal = Vector(1.0f, 0.0f, 0.0f);
            return true;
        }
        mutable int collideCalls;
        mutable int objectCalls;
        mutable Vector lastStart_o;
        mutable Vector lastEnd_o;
    };

    bool near(const Vector &a, const Vector &b, float epsilon = 1.0e-3f)
    {
        return std::fabs(a.x - b.x) < epsilon && std::fabs(a.y - b.y) < epsilon && std::fabs(a.z - b.z) < epsilon;
    }

    void testTerrainCollide()
    {
        const CellProperty *const world = CellProperty::getWorldCellProperty();
        TerrainObject *const terrain = new TerrainObject();
        FlatTerrain *const appearance = new FlatTerrain();
        terrain->setAppearance(appearance);
        terrain->setPosition_p(Vector(5.0f, 3.0f, -2.0f));   // the ground is at world height 3
        terrain->yaw_o(1.5707964f);                           // a quarter turn: the segment must be moved into the object frame and the hit back out
        CHECK(TerrainObject::getConstInstance() == terrain);

        // a camera ray: from the focus point 10 m above the ground, backwards and down (the camera pitched under the player)
        const Vector focus(5.0f, 13.0f, -2.0f);
        const Vector behind(5.0f, -7.0f, -22.0f);

        std::printf("-- the default hooks: the ray goes through the ground (the bug)\n");
        ClientWorldExternals::resetHooks();
        {
            CollisionInfo info;
            CHECK(!ClientWorld::collide(world, focus, behind, nullptr, info, kCameraFlags, nullptr));
            CHECK_EQ(appearance->collideCalls, 0);
        }

        std::printf("-- SetupClientGame::bindClientWorldTerrain: the camera ray stops at the ground\n");
        SetupClientGame::bindClientWorldTerrain();
        {
            CollisionInfo info;
            CHECK(ClientWorld::collide(world, focus, behind, nullptr, info, kCameraFlags, nullptr));
            CHECK_EQ(appearance->collideCalls, 1);
            CHECK_EQ(appearance->objectCalls, 0);                                   // 0xcd has no CF_terrainFlora
            CHECK(near(info.m_point, Vector(5.0f, 3.0f, -12.0f)));                  // half way: the plane y = 3 of the world
            CHECK(near(info.m_normal, Vector(0.0f, 1.0f, 0.0f)));
            CHECK(info.m_object == terrain);                                        // *info = this
            // the appearance saw the segment in its own frame: the start 10 m above its origin, the end 20 m along its x axis (the quarter turn), 10 m under it
            CHECK(near(appearance->lastStart_o, Vector(0.0f, 10.0f, 0.0f)));
            CHECK(std::fabs(appearance->lastEnd_o.y + 10.0f) < 1.0e-3f && std::fabs(std::fabs(appearance->lastEnd_o.x) - 20.0f) < 1.0e-3f &&
                  std::fabs(appearance->lastEnd_o.z) < 1.0e-3f);
            if (!near(info.m_point, Vector(5.0f, 3.0f, -12.0f)))
                std::printf("   hit (%f %f %f)\n", info.m_point.x, info.m_point.y, info.m_point.z);
        }

        std::printf("-- a ray that stays above the ground: the terrain is asked, nothing is hit\n");
        {
            CollisionInfo info;
            CHECK(!ClientWorld::collide(world, focus, Vector(5.0f, 8.0f, -22.0f), nullptr, info, kCameraFlags, nullptr));
            CHECK_EQ(appearance->collideCalls, 2);
        }

        std::printf("-- CF_terrainFlora (appearance slot 69), the collision object stays unset\n");
        {
            CollisionInfo info;
            CHECK(ClientWorld::collide(world, focus, behind, nullptr, info, ClientWorld::CF_terrainFlora, nullptr));
            CHECK_EQ(appearance->objectCalls, 1);
            CHECK_EQ(appearance->collideCalls, 2);                                  // no CF_terrain
            CHECK(near(info.m_point, Vector(5.0f, 3.0f, -12.0f)));                  // the mid point of the segment, back in world space
            CHECK(info.m_object == nullptr);
        }

        std::printf("-- without a terrain object the terrain is not asked\n");
        delete terrain;
        CHECK(TerrainObject::getConstInstance() == nullptr);
        {
            CollisionInfo info;
            CHECK(!ClientWorld::collide(world, focus, behind, nullptr, info, kCameraFlags | ClientWorld::CF_terrainFlora, nullptr));
        }
        ClientWorldExternals::resetHooks();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        PerThreadData::install();
        Transform::install();
        Transform::useSseMultiply(false);
        MemoryBlockManager::install(false);
        SimpleExtent::install();
        Object::install(false);
        CellProperty::install();
        TerrainObject::install();
        TerrainObject::setUseCache(false);
        testTerrainCollide();
        CellProperty::remove();
        Object::remove();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    std::printf("w26_03_terrain_collide_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
