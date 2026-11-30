// SetupSharedCollision.cpp -- see SetupSharedCollision.h.
#include "SetupSharedCollision.h"

#include "BoxTree.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "SimpleExtent.h"

namespace
{
    bool s_installed = false;
    SetupSharedCollision::PlayEffectHook s_playEffect = nullptr;
    SetupSharedCollision::IsPlayerHouseHook s_isPlayerHouse = nullptr;
    int s_spatialSweepMask = 0;                                 // initial value not needed by the extents

    void remove()
    {
        s_installed = false;
        s_playEffect = nullptr;
        s_isPlayerHouse = nullptr;
    }
}

void SetupSharedCollision::install(const Data &data)
{
    s_installed = true;
    SimpleExtent::install();
    if (data.installCollisionWorld)
    {
        if (data.collisionWorldInstall)
            data.collisionWorldInstall(data.serverSide);
        else
            Warning("UNIMPLEMENTED: CollisionWorld::install is part of the collision-world package (no install function was given)");
        BoxTree::install();
    }
    if (!data.serverSide)
        s_spatialSweepMask = 3;   // SpatialDatabase::Q_Physicals
    s_playEffect = data.playEffect;
    s_isPlayerHouse = data.isPlayerHouse;
    ExitChain::add(remove, "SetupSharedCollision", 0, false);
}

bool SetupSharedCollision::isInstalled()
{
    return s_installed;
}

SetupSharedCollision::PlayEffectHook SetupSharedCollision::getPlayEffectHook()
{
    return s_playEffect;
}

SetupSharedCollision::IsPlayerHouseHook SetupSharedCollision::getIsPlayerHouseHook()
{
    return s_isPlayerHouse;
}

int SetupSharedCollision::getSpatialSweepAndResolveDefaultMask()
{
    return s_spatialSweepMask;
}
