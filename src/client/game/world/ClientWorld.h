// ClientWorld.h -- the client's world: the sharedObject World plus the three sphere trees the tangible objects are kept in, the camera / light lists,
// the world queries (objects in range, by name, in a cell) and the collision queries.
//
#ifndef SWG_CLIENT_GAME_WORLD_CLIENTWORLD_H
#define SWG_CLIENT_GAME_WORLD_CLIENTWORLD_H

#include "CollisionInfo.h"
#include "ObjectNotification.h"
#include "Sphere.h"
#include "Unicode.h"
#include "Vector.h"
#include "World.h"

#include <cstdint>
#include <vector>

class Camera;
class CellProperty;
class ClientObject;
class Object;

// CollisionInfo (src/shared/collision) is the hit record shared by the world queries and the appearances.

class ClientWorld : public World
{
public:
    using ObjectVector = std::vector<Object *>;
    using CollisionDetectionFunction = void (*)(float);

    // bits of the collision query flag word, as test them
    enum CollisionFlags
    {
        CF_terrain                = 1 << 0,
        CF_terrainFlora           = 1 << 1,
        CF_tangible               = 1 << 2,
        CF_tangibleNotTargetable  = 1 << 3,
        CF_tangibleFlora          = 1 << 4,
        CF_childObjects           = 1 << 7,
        CF_skeletal               = 1 << 8,
        CF_skeletalOnly           = 1 << 9,
        CF_extentsOnly            = 1 << 10,
        CF_useScaleThreshold      = 1 << 11,
        CF_disablePortalCrossing  = 1 << 12
    };

    // The four notification singletons ClientObject / TangibleObject / ... attach to their objects.  Each one keeps the object in one world list
    // (and, for the tangible kinds, in one sphere tree).  Addresses: constructor / deleting destructor / destructor body, then the overrides.
    class TangibleNotification : public ObjectNotification
    {
    public:
        TangibleNotification();
        ~TangibleNotification() override;
        void addToWorld(Object &obj) const override;
        void removeFromWorld(Object &obj) const override;
        bool positionChanged(Object &obj, bool viaParent, Vector const &previous) const override;
        bool positionAndRotationChanged(Object &obj, bool viaParent, Vector const &previous) const override;
        void extentChanged(Object &obj) const override;
    };

    class TangibleNotTargetableNotification : public ObjectNotification
    {
    public:
        TangibleNotTargetableNotification();
        ~TangibleNotTargetableNotification() override;
        void addToWorld(Object &obj) const override;
        void removeFromWorld(Object &obj) const override;
        bool positionChanged(Object &obj, bool viaParent, Vector const &previous) const override;
        bool positionAndRotationChanged(Object &obj, bool viaParent, Vector const &previous) const override;
        void extentChanged(Object &obj) const override;
    };

    class TangibleFloraNotification : public ObjectNotification
    {
    public:
        TangibleFloraNotification();
        ~TangibleFloraNotification() override;
        void addToWorld(Object &obj) const override;
        void removeFromWorld(Object &obj) const override;
        bool positionChanged(Object &obj, bool viaParent, Vector const &previous) const override;
        bool positionAndRotationChanged(Object &obj, bool viaParent, Vector const &previous) const override;
        void extentChanged(Object &obj) const override;
    };

    class IntangibleNotification : public ObjectNotification
    {
    public:
        IntangibleNotification();
        ~IntangibleNotification() override;
        void addToWorld(Object &obj) const override;
        void removeFromWorld(Object &obj) const override;
    };

    // install, remove, update, updateIfYouKnowWhatYoureDoing (which calls update)
    static void install(CollisionDetectionFunction collisionDetectionFunction);
    static void remove();
    static void update(float elapsed);
    static void updateIfYouKnowWhatYoureDoing(float elapsed);
    static void defaultCollisionDetectionFunction(float elapsed);

    // draw; the camera list (a GameCamera calls addToWorld first); the light list, also read by index; the render hooks
    static void draw();
    static void addCamera(Object *cameraObject);
    static void removeCamera(Object *cameraObject);
    static void addLight(Object *lightObject, bool isChild = false);
    static void removeLight(Object *lightObject, bool isChild = false);
    static Object *getLight(int index);
    static Object const *getConstLight(int index);
    static void addRenderHookFunctions(Camera const *camera);
    static void removeRenderHookFunctions();

    // queries: by name, by localized abbreviation, in range, in a cell
    static Object *findObjectByName(char const *objectName, bool searchQueued = false);
    static Object *findObjectByLocalizedAbbrev(Vector const &center_w, Unicode::String const &abbrev, float range = -1.0f, bool searchQueued = false);
    static void findObjectsInRange(Vector const &center_w, float range, ObjectVector &found);
    static void getObjectsInCell(CellProperty const *cell, ObjectVector &found);

    // collide: a null exclude object falls back to the override one.  `parameters` goes on to Appearance::collide.
    // True (with `hit` filled) when the segment hits something.
    static bool collide(CellProperty const *startCell, Vector const &begin_w, Vector const &end_w, void const *parameters, CollisionInfo &hit,
                        unsigned flags = CF_terrain | CF_terrainFlora | CF_tangible | CF_tangibleNotTargetable | CF_tangibleFlora | CF_skeletal | CF_childObjects,
                        Object const *excludeObject = nullptr);
    static void setCollideOverrideExcludeObject(Object const *excluded);

    // the notification singletons
    static ObjectNotification const &getTangibleNotification();
    static ObjectNotification const &getTangibleNotTargetableNotification();
    static ObjectNotification const &getTangibleFloraNotification();
    static ObjectNotification const &getIntangibleNotification();
    // aims the ClientObjectExternals hooks at those singletons (install() calls it)
    static void bindClientObjectHooks();

    // counters and switches for the tests and diagnostics
    static int getTangibleSphereTreeObjectCount();
    static int getTangibleNotTargetableSphereTreeObjectCount();
    static int getTangibleFloraSphereTreeObjectCount();
    static bool isLoggingEnabled();

private:
    ClientWorld() = delete;
    ~ClientWorld() = delete;
    ClientWorld(ClientWorld const &) = delete;
    ClientWorld &operator=(ClientWorld const &) = delete;
};

#endif
