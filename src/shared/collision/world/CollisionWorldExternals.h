// CollisionWorldExternals.h -- the seams between the collision world and the packages it sits on that are not part of it.
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONWORLDEXTERNALS_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONWORLDEXTERNALS_H

#include "Vector.h"

class Appearance;
class Object;

namespace CollisionWorldExternals
{
    // the CollisionInfo record the terrain collide functions fill (the point and the normal of the hit)
    struct TerrainHit
    {
        TerrainHit() : point(), normal() {}
        Vector point;
        Vector normal;
    };

    struct Hooks
    {
        Hooks();
        // Whether the terrain under the object is loaded (a virtual call on the object at terrain + 0x28).  Used by Footprint::checkFloating (false:
        // the object stops floating).  Default: logs UNIMPLEMENTED, answers true (keeps floating).
        bool (*terrainCoversObject)(const Object *object);
        // TerrainObject::isPassable(position_w) -- vtable +0xe0 of the terrain appearance.  Default: logs UNIMPLEMENTED, answers true.
        bool (*terrainIsPassable)(const Vector &position_w);
        // registers the function CollisionWorld::install passes (a rectangle x0, z0, x1, z1 of changed terrain).  Default: logs
        // UNIMPLEMENTED and drops the registration.
        void (*terrainAddChangedCallback)(void (*callback)(const float *rectangle));
        // TerrainObject::collide(start, end, info) -- true when the segment hits the terrain (used by queryInteraction).  Default: logs UNIMPLEMENTED, false.
        bool (*terrainCollide)(const Vector &start, const Vector &end, TerrainHit &hit);
        // the variant that is asked to generate the line of sight (queryInteraction with generateTerrainLos).  Default: logs UNIMPLEMENTED, false.
        bool (*terrainCollideGenerate)(const Vector &start, const Vector &end, TerrainHit &hit);
        // dynamic_cast<Tweakable *>(appearance) followed by two vtable slot 2 calls (DoorObject::alter sets the tweak parameters 0 and 1 of the frame, the
        // doors and the barrier appearance to the two open fractions).  Tweakable is the mixin of Tweakable.h.
        // Default: the original behaviour, the dynamic_cast to Tweakable and the two slot 2 calls; nothing for an appearance that is not Tweakable (every appearance
        // of this client, ForceFieldAppearance not being implemented).
        void (*appearanceSetTweakParameters)(Appearance *appearance, float parameter0, float parameter1);
    };

    Hooks &hooks();
    void resetHooks();
    void unimplemented(const char *what);   // logs once per distinct text through ObjectExternals::unimplemented
}

#endif
