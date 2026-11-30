// CollisionWorldExternals.cpp -- see CollisionWorldExternals.h.
#include "CollisionWorldExternals.h"

#include "Appearance.h"
#include "ObjectExternals.h"
#include "Tweakable.h"

namespace
{
    bool defaultTerrainCoversObject(const Object *)
    {
        CollisionWorldExternals::unimplemented("TerrainObject::isChunkLoaded for an object");
        return true;
    }

    bool defaultTerrainIsPassable(const Vector &)
    {
        CollisionWorldExternals::unimplemented("TerrainObject::isPassable");
        return true;
    }

    void defaultTerrainAddChangedCallback(void (*)(const float *))
    {
        CollisionWorldExternals::unimplemented("TerrainObject changed callback registration");
    }

    bool defaultTerrainCollide(const Vector &, const Vector &, CollisionWorldExternals::TerrainHit &)
    {
        CollisionWorldExternals::unimplemented("TerrainObject::collide for a line of sight");
        return false;
    }

    bool defaultTerrainCollideGenerate(const Vector &, const Vector &, CollisionWorldExternals::TerrainHit &)
    {
        CollisionWorldExternals::unimplemented("TerrainObject generated line of sight collide");
        return false;
    }

    // dynamic_cast<Tweakable *>(appearance), then vtable slot 2 with (0, parameter0) and (1, parameter1).  An appearance that is not Tweakable is left alone.
    void defaultAppearanceSetTweakParameters(Appearance *appearance, float parameter0, float parameter1)
    {
        if (Tweakable *const tweakable = dynamic_cast<Tweakable *>(appearance))
        {
            tweakable->setTweakParameter(0, parameter0);
            tweakable->setTweakParameter(1, parameter1);
        }
    }

    CollisionWorldExternals::Hooks s_hooks;
}

CollisionWorldExternals::Hooks::Hooks()
    : terrainCoversObject(defaultTerrainCoversObject), terrainIsPassable(defaultTerrainIsPassable),
      terrainAddChangedCallback(defaultTerrainAddChangedCallback), terrainCollide(defaultTerrainCollide),
      terrainCollideGenerate(defaultTerrainCollideGenerate), appearanceSetTweakParameters(defaultAppearanceSetTweakParameters)
{
}

CollisionWorldExternals::Hooks &CollisionWorldExternals::hooks() { return s_hooks; }
void CollisionWorldExternals::resetHooks() { s_hooks = Hooks(); }
void CollisionWorldExternals::unimplemented(const char *what) { ObjectExternals::unimplemented(what); }
