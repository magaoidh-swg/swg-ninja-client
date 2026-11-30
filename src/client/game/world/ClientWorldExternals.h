// ClientWorldExternals.h -- the seams between ClientWorld (this library) and the neighbouring libraries it calls into.
//
#ifndef SWG_CLIENT_GAME_WORLD_CLIENTWORLDEXTERNALS_H
#define SWG_CLIENT_GAME_WORLD_CLIENTWORLDEXTERNALS_H

class Camera;
class CollisionInfo;
class Object;
class Vector;

namespace ClientWorldExternals
{
    struct Hooks
    {
        // Game::getPlayer (ClientWorld::update when concludePlayerOnly is set).  Default: NULL.
        Object *(*getPlayer)();
        // ClientCommandQueue::executeClientCommands (first step of ClientWorld::update).  Default: UNIMPLEMENTED, nothing executed.
        void (*executeClientCommands)();
        // DebugFlags::registerFlag(bool &flag, section, name, callback) / unregisterFlag(bool &flag).  Default: the flag is only remembered (see
        // getRegisteredFlags); it is not registered with DebugFlags.
        void (*registerDebugFlag)(bool *flag, const char *section, const char *name, void (*callback)());
        void (*unregisterDebugFlag)(bool *flag);
        // TerrainObject::getInstance->collide(start, end, info) / collideObjects reached through the terrain object
        // (TerrainObject::getConstInstance); the world cell part of ClientWorld::collide.  Default: no terrain (nothing is hit).
        bool (*hasTerrain)();
        bool (*terrainCollide)(const float start[3], const float end[3], CollisionInfo *collisionInfo);   // the result is a typed record (0x20 bytes on x86, 40 on x64), not "8 floats"
        bool (*terrainCollideObjects)(const float start[3], const float end[3], CollisionInfo *collisionInfo);
        // SharedObjectTemplate::getScaleThresholdBeforeExtentTest of the object's template (through the template's asSharedObjectTemplate); false when the object has no shared
        // template.  Used by ClientWorld::collide with CF_useScaleThreshold.  Default: the real
        // lookup (ObjectTemplate::asSharedObjectTemplate, SharedObjectTemplate::getScaleThresholdBeforeExtentTest).
        bool (*getScaleThresholdBeforeExtentTest)(const Object *object, float *outThreshold);
        // camera objects (GameCamera / Camera renderScene, Object::isActive): ClientWorld::draw
        bool (*renderCamera)(Object *camera);
        // the terrain render hooks that ClientWorld::addRenderHookFunctions registers on the world cell
        // preVisibilityTraversal, preDraw, exit.  Default: nothing is registered; UNIMPLEMENTED is logged when
        // hasTerrain() says a terrain exists (without one the original registers nothing either).
        void (*addTerrainRenderHooks)(const Camera *camera);
        void (*removeTerrainRenderHooks)();
    };

    Hooks &hooks();
    void resetHooks();
    // logs "UNIMPLEMENTED: <what>" once per distinct text
    void unimplemented(const char *what);
    // the flags registered through the default registerDebugFlag hook (section "/" name), in registration order
    const char *const *getRegisteredFlags(int *count);
}

#endif
