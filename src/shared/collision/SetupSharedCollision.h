// SetupSharedCollision.h -- install hook of the collision library (extent bindings subset).
#ifndef SWG_SHARED_COLLISION_SETUPSHAREDCOLLISION_H
#define SWG_SHARED_COLLISION_SETUPSHAREDCOLLISION_H

class SetupSharedCollision
{
public:
    typedef void *PlayEffectHook;        // opaque here: function pointers of the effect / house callbacks
    typedef void *IsPlayerHouseHook;

    struct Data
    {
        Data() : installExtents(true), installCollisionWorld(true), playEffect(nullptr), isPlayerHouse(nullptr), serverSide(false), collisionWorldInstall(nullptr) {}
        bool installExtents;
        bool installCollisionWorld;
        PlayEffectHook playEffect;
        IsPlayerHouseHook isPlayerHouse;
        bool serverSide;
        void (*collisionWorldInstall)(bool serverSide);   // &CollisionWorld::install; a reconstruction seam, not part of the original data block
    };

    static void install(const Data &data);
    static bool isInstalled();

    static PlayEffectHook getPlayEffectHook();
    static IsPlayerHouseHook getIsPlayerHouseHook();
    static int getSpatialSweepAndResolveDefaultMask();
};

#endif
