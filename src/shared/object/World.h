// World.h -- the process wide list of objects that are in the world, kept in five lists, plus the add / remove notifications.
//
#ifndef SWG_SHARED_OBJECT_WORLD_H
#define SWG_SHARED_OBJECT_WORLD_H

#include "Emitter.h"
#include "NetworkId.h"

#include <string>
#include <vector>

class LotManager;
class Object;

enum WorldObjectLists
{
    WOL_MarkerAllObjectListsStart,
    WOL_MarkerRenderedStart = WOL_MarkerAllObjectListsStart,
    WOL_MarkerObjectsStart = WOL_MarkerRenderedStart,
    WOL_Tangible = WOL_MarkerObjectsStart,
    WOL_TangibleNotTargetable,
    WOL_Intangible,
    WOL_TangibleFlora,
    WOL_MarkerObjectsEnd,
    WOL_MarkerRenderedEnd = WOL_MarkerObjectsEnd,
    WOL_Inactive = WOL_MarkerObjectsEnd,
    WOL_Count,
    WOL_MarkerAllObjectListsEnd = WOL_Count
};

class World
{
public:
    struct Messages
    {
        static const char *const OBJECT_ADDED;
        static const char *const OBJECT_REMOVING;
        static const char *const OBJECT_REMOVED;
        static const char *const OBJECT_ADDED_PTR;
    };

    struct Emitter : public MessageDispatch::Emitter
    {
        virtual ~Emitter();
    };

    static int getFrameNumber();
    static const LotManager *getConstLotManager();
    static LotManager *getLotManager();
    static void snapAllObjectsToTerrain();
    static void snapObjectsToTerrain(int listIndex);
    static void snapObjectToTerrain(Object *object, bool alignToTerrain = false);
    static void validate();
    static bool isValid();
    static bool existsInWorld(const Object *object);
    static bool isInstalled();
    static int getNumberOfObjects(int listIndex);
    static Object *getObject(int listIndex, int index);
    static const Object *getConstObject(int listIndex, int index);

    // in the original these are protected and reached through friend classes (Object::addToWorld / removeFromWorld, the game loop)
    static void addObject(Object *object, int listIndex);
    static bool removeObject(const Object *object, int listIndex);
    static void queueObject(Object *object);
    static Object *findClosestObjectTo(const Object *object, int listIndex);
    static const Object *findClosestConstObjectTo(const Object *object, int listIndex);
    static const Object *findNextObject(const Object *object, int listIndex);
    static int findObjectList(const Object *object);
    static const MessageDispatch::Emitter &getEmitter();
    static int getNumberOfQueuedObjects();
    static Object *getQueuedObject(int index);
    static const Object *getConstQueuedObject(int index);
    static bool existsInList(const Object *object, int listIndex);
    static void install();
    static void remove();
    static void beginFrame();
    static void endFrame();

    // reconstruction diagnostics, no original counterpart: what the last remove spent on deleting the objects of its lists, per C++ class (the slowest
    // classes first, at most 8).  The scene teardown logs it (a scene change once stalled for 30 s).
    struct RemoveStatistics
    {
        struct ClassTime
        {
            std::string name;
            int count = 0;
            double milliseconds = 0.0;
        };
        int objectsDeleted = 0;
        double milliseconds = 0.0;
        std::vector<ClassTime> slowest;
    };
    static const RemoveStatistics &getLastRemoveStatistics();
    static int getNumberOfObjectsInAllLists();

private:
    World();
    World(const World &);
    World &operator=(const World &);
};

#endif
