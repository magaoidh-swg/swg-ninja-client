// FloorManager.h -- the path graph factory / writer / renderer hooks of floor meshes and the floor factory.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORMANAGER_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORMANAGER_H

class Appearance;
class BaseClass;
class DebugShapeRenderer;
class Floor;
class Iff;
class Object;

class FloorManager
{
public:
    typedef BaseClass *(*ObjectFactory)(Iff &iff);
    typedef void (*ObjectWriter)(const BaseClass *object, Iff &iff);
    typedef void (*ObjectRenderer)(const BaseClass *object, DebugShapeRenderer *renderer);

    static void setPathGraphFactory(ObjectFactory factory);
    static ObjectFactory getPathGraphFactory();
    static void setPathGraphWriter(ObjectWriter writer);
    static ObjectWriter getPathGraphWriter();
    static void setPathGraphRenderer(ObjectRenderer renderer);
    static ObjectRenderer getPathGraphRenderer();

    static Floor *createFloor(const char *floorMeshFilename, const Object *owner, const Appearance *appearance, bool objectFloor);

    // CollisionWorld::isServerSide: the query is installed by the collision world library, the default is a client
    static void setServerSideQuery(bool (*query)());
    static bool isServerSide();
};

#endif
