// AlterScheduler.h -- decides which objects get Object::alter this frame and when the quiet ones are due again.
//
#ifndef SWG_SHARED_OBJECT_ALTERSCHEDULER_H
#define SWG_SHARED_OBJECT_ALTERSCHEDULER_H

#include <cstdint>

class Object;

class AlterScheduler
{
public:
    typedef uint64_t ScheduleTime;
    typedef void (*PostAlterHookFunction)(float elapsedTime);

    static void install();
    static void remove();
    static bool isInstalled();

    static void submitForAlter(Object &object);
    static bool removeObject(Object &object);
    static void setObjectSchedulePhase(Object &object, int schedulePhaseIndex);
    static void alter(float schedulerElapsedTime);
    static void alterAllAndConcludeOne(float elapsedTime, Object *objectToConclude);
    static void alterAndConclude(float elapsedTime);
    static void setPostAlterHookFunction(PostAlterHookFunction hook);
    static void initializeScheduleTimeMapIterator(Object &object);
    static bool isIteratorInScheduleTimeMap(void *const *iterator);

    static bool findObjectInAlterNextFrameList(const Object *object);
    static bool findObjectInAlterNowLists(const Object *object);
    static bool findObjectInConcludeList(const Object *object);
    static bool findObjectInScheduleTimeMap(const Object *object);
    static unsigned findObject(const Object *object);                          // bit 0 next frame list, bit 1 now lists, bit 2 map

    static void validateAlterNextFrameList();
    static void validateAlterNowLists();
    static void validateConcludeList();
    static void validateScheduleTimeMap();
    static void validateAllContainers();

    static float getTimeSinceLastFrame();
    static void setMostRecentAlterTime(Object &object);

    // test / diagnostics support
    static ScheduleTime getCurrentTime();
    static int getObjectsAlteredLastPass();
    static unsigned getScheduleMapSize();
    static bool getNextScheduleEntry(ScheduleTime &time, Object *&object, unsigned index);   // index-th map entry in order
    static void setTrackObjectInfo(bool track);                                // debug flag
    static void setAlwaysAlter(bool always);                                   // debug flag
    static int getObjectInfoCount();
    static void dumpScheduleMap();
    // [ClientImprovements] fastAlters (new code, no original counterpart): the entries of the schedule that wait in the next frame list (counted
    // in getScheduleMapSize; 0 unless a fast pass made them)
    static unsigned getNextFrameListSizeForTesting();
};

#endif
