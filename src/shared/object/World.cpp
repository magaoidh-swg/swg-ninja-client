// World.cpp -- see World.h.
#include "World.h"

#include "AppearanceTemplateList.h"
#include "ConfigSharedObject.h"
#include "Fatal.h"
#include "Message.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectList.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <typeinfo>
#include <utility>

const char *const World::Messages::OBJECT_ADDED = "World::ObjectAdded";
const char *const World::Messages::OBJECT_REMOVED = "World::ObjectRemoved";
const char *const World::Messages::OBJECT_REMOVING = "World::ObjectRemoving";
const char *const World::Messages::OBJECT_ADDED_PTR = "World::ObjectAddedPtr";

World::Emitter::~Emitter() {}

namespace
{
    typedef MessageDispatch::Message<std::pair<NetworkId, int>> ObjectMessage;   // "World::ObjectAdded" family
    typedef std::set<const Object *> ObjectSet;

    bool ms_installed = false;
    bool ms_valid = false;
    int ms_frameNumber = 0;
    ObjectList *ms_objectList[WOL_Count];
    ObjectList *ms_queuedObjectList = nullptr;
    LotManager *ms_lotManager = nullptr;
    World::Emitter ms_emitter;
    ObjectSet ms_objectSet;
    World::RemoveStatistics ms_lastRemoveStatistics;   // reconstruction diagnostics

    double milliseconds()
    {
        using namespace std::chrono;
        return duration_cast<duration<double, std::milli> >(steady_clock::now().time_since_epoch()).count();
    }

    // diagnostics: the time World::remove spends on each deletion, per C++ class (typeid of the most derived class)
    class RemoveTimer
    {
    public:
        RemoveTimer() : m_start(milliseconds()), m_deleted(0) {}

        void deleteObject(Object *object)
        {
            // the original's queued list loop skips a null entry (`if (object) delete object`); typeid(*nullptr) would throw std::bad_typeid
            if (!object)
                return;
            const char *const name = typeid(*object).name();
            const double before = milliseconds();
            delete object;
            std::pair<int, double> &entry = m_perClass[name];
            ++entry.first;
            entry.second += milliseconds() - before;
            ++m_deleted;
        }

        void finish(World::RemoveStatistics &statistics) const
        {
            statistics = World::RemoveStatistics();
            statistics.objectsDeleted = m_deleted;
            statistics.milliseconds = milliseconds() - m_start;
            for (std::map<const char *, std::pair<int, double> >::const_iterator i = m_perClass.begin(); i != m_perClass.end(); ++i)
            {
                World::RemoveStatistics::ClassTime entry;
                entry.name = i->first;
                entry.count = i->second.first;
                entry.milliseconds = i->second.second;
                statistics.slowest.push_back(entry);
            }
            std::sort(statistics.slowest.begin(), statistics.slowest.end(),
                      [](const World::RemoveStatistics::ClassTime &a, const World::RemoveStatistics::ClassTime &b) { return a.milliseconds > b.milliseconds; });
            if (statistics.slowest.size() > 8)
                statistics.slowest.resize(8);
        }

    private:
        double m_start;
        int m_deleted;
        std::map<const char *, std::pair<int, double> > m_perClass;
    };
}

int World::getFrameNumber() { return ms_frameNumber; }
const LotManager *World::getConstLotManager() { return ms_lotManager; }
LotManager *World::getLotManager() { return ms_lotManager; }

void World::snapAllObjectsToTerrain()
{
    for (int i = static_cast<int>(WOL_MarkerObjectsStart); i < static_cast<int>(WOL_MarkerObjectsEnd); ++i)
        snapObjectsToTerrain(i);
}

void World::snapObjectsToTerrain(int listIndex)
{
    for (int i = 0; i < getNumberOfObjects(listIndex); ++i)
        snapObjectToTerrain(getObject(listIndex, i), false);
}

// objects without a template are always snapped, others only when their (shared) object template asks for it
void World::snapObjectToTerrain(Object *object, bool alignToTerrain)
{
    ObjectExternals::Hooks &h = ObjectExternals::hooks();
    if (!h.terrainIsInstalled())
        return;
    if (!object->getObjectTemplate())
    {
        h.terrainPlaceObject(object, alignToTerrain, false);
        return;
    }
    if (h.objectTemplateSnapsToTerrain(object->getObjectTemplate()))
        h.terrainPlaceObject(object, alignToTerrain, true);
}

void World::install()
{
    ms_installed = true;
    for (int i = 0; i < static_cast<int>(WOL_Count); ++i)
        ms_objectList[i] = new ObjectList(100);
    ms_queuedObjectList = new ObjectList(100);
    ms_lotManager = static_cast<LotManager *>(ObjectExternals::hooks().lotManagerCreate(16384.0f, 8.0f));
    ms_frameNumber = 0;
    AppearanceTemplateList::setAllowTimedTemplates(true);
    ms_valid = true;
}

bool World::isValid() { return ms_valid; }
bool World::isInstalled() { return ms_installed; }

const World::RemoveStatistics &World::getLastRemoveStatistics() { return ms_lastRemoveStatistics; }

int World::getNumberOfObjectsInAllLists()
{
    int total = 0;
    for (int i = 0; i < static_cast<int>(WOL_Count); ++i)
        if (ms_objectList[i])
            total += ms_objectList[i]->getNumberOfObjects();
    return total;
}

// every object still in a list dies, except the ones attached to another object (their parent deletes them)
void World::remove()
{
    ms_valid = false;
    AppearanceTemplateList::setAllowTimedTemplates(false);

    // the deletions are timed per C++ class (reconstruction diagnostics; the order and the deletions themselves are the original's)
    RemoveTimer timer;

    for (int i = 0; i < static_cast<int>(WOL_Count); ++i)
    {
        ObjectList *const objectList = ms_objectList[i];
        while (!objectList->isEmpty())
        {
            const int lastObjectIndex = objectList->getNumberOfObjects() - 1;
            Object *const object = objectList->getObject(lastObjectIndex);
            objectList->removeObjectByIndex(object, lastObjectIndex);
            if (!object->getAttachedTo())
                timer.deleteObject(object);
        }
        delete objectList;
        ms_objectList[i] = nullptr;
    }

    while (!ms_queuedObjectList->isEmpty())
    {
        const int lastObjectIndex = ms_queuedObjectList->getNumberOfObjects() - 1;
        Object *const object = ms_queuedObjectList->getObject(lastObjectIndex);
        ms_queuedObjectList->removeObjectByIndex(object, lastObjectIndex);
        timer.deleteObject(object);
    }
    delete ms_queuedObjectList;
    ms_queuedObjectList = nullptr;
    timer.finish(ms_lastRemoveStatistics);

    ObjectExternals::hooks().lotManagerDestroy(ms_lotManager);
    ms_lotManager = nullptr;
    ms_installed = false;
}

void World::addObject(Object *object, int listIndex)
{
    ms_objectSet.insert(object);
    ms_objectList[listIndex]->addObject(object);

    // the notification of an addition happens AFTER the object is in the list
    {
        const ObjectMessage msg(World::Messages::OBJECT_ADDED, std::make_pair(object->getNetworkId(), listIndex));
        ms_emitter.emitMessage(msg);
    }
    {
        const MessageDispatch::Message<Object *> msg(World::Messages::OBJECT_ADDED_PTR, object);
        ms_emitter.emitMessage(msg);
    }

    // an initialised object gets its first alter through the alter scheduler
    if (object->isInitialized())
        ObjectExternals::hooks().alterSchedulerSchedule(object);
}

bool World::removeObject(const Object *object, int listIndex)
{
    ms_objectSet.erase(object);

    bool result;
    int index = 0;
    if (ms_objectList[listIndex]->find(object, &index))
    {
        const NetworkId id = object->getNetworkId();
        {
            const ObjectMessage msg(World::Messages::OBJECT_REMOVING, std::make_pair(id, listIndex));
            ms_emitter.emitMessage(msg);
        }
        ms_objectList[listIndex]->removeObjectByIndex(object, index);
        {
            const ObjectMessage msg(World::Messages::OBJECT_REMOVED, std::make_pair(id, listIndex));
            ms_emitter.emitMessage(msg);
        }
        result = true;
    }
    else
        result = false;

    // transferring an object from the world into a container must not leave it in the alter scheduler (it would be altered twice)
    if (Object::shouldObjectsAlterChildrenAndContents())
        ObjectExternals::hooks().alterSchedulerRemoveObject(const_cast<Object *>(object));
    return result;
}

void World::queueObject(Object *object) { ms_queuedObjectList->addObject(object); }
int World::getNumberOfObjects(int listIndex) { return ms_objectList[listIndex]->getNumberOfObjects(); }
Object *World::getObject(int listIndex, int index) { return ms_objectList[listIndex]->getObject(index); }
const Object *World::getConstObject(int listIndex, int index) { return ms_objectList[listIndex]->getObject(index); }
int World::getNumberOfQueuedObjects() { return ms_queuedObjectList->getNumberOfObjects(); }
Object *World::getQueuedObject(int index) { return ms_queuedObjectList->getObject(index); }
const Object *World::getConstQueuedObject(int index) { return getQueuedObject(index); }

// the object after the given one (wrapping around); the first one when the given object is NULL or not in the list
const Object *World::findNextObject(const Object *object, int listIndex)
{
    ObjectList &list = *ms_objectList[listIndex];
    if (list.getNumberOfObjects() == 0)
        return nullptr;
    if (!object)
        return list.getObject(0);
    int i = 0;
    for (; i < list.getNumberOfObjects(); ++i)
        if (list.getObject(i) == object)
            break;
    if (i == list.getNumberOfObjects())
        return list.getObject(0);
    return list.getObject((i + 1) % list.getNumberOfObjects());
}

// the first list that holds the object (WOL_Count when none does)
int World::findObjectList(const Object *object)
{
    int listIndex = WOL_MarkerAllObjectListsStart;
    while (listIndex < WOL_MarkerAllObjectListsEnd)
    {
        if (existsInList(object, listIndex))
            break;
        ++listIndex;
    }
    return listIndex;
}

// squared distance between the appearance sphere centers (the world positions of objects without an appearance)
Object *World::findClosestObjectTo(const Object *object, int listIndex)
{
    Object *closestObject = nullptr;
    float shortestDistance = 3.4028235e38f;   // REAL_MAX
    ObjectList &list = *ms_objectList[listIndex];
    for (int i = 0; i < list.getNumberOfObjects(); ++i)
    {
        if (object == list.getObject(i))
            continue;
        Object *const objectToCheck = list.getObject(i);
        const Vector position1 = object->getAppearance() ? object->getAppearanceSphereCenter_w() : object->getPosition_w();
        const Vector position2 = objectToCheck->getAppearance() ? objectToCheck->getAppearanceSphereCenter_w() : objectToCheck->getPosition_w();
        // the differences and the sum stay in x87 registers ((dz*dz + dy*dy) + dx*dx); the sum is compared unrounded and rounded to float only
        // when it is stored as the new shortest distance
        const double dx = static_cast<double>(position1.x) - position2.x;
        const double dy = static_cast<double>(position1.y) - position2.y;
        const double dz = static_cast<double>(position1.z) - position2.z;
        const double magnitudeBetweenSquared = (dz * dz + dy * dy) + dx * dx;
        if (magnitudeBetweenSquared < shortestDistance)
        {
            shortestDistance = static_cast<float>(magnitudeBetweenSquared);
            closestObject = objectToCheck;
        }
    }
    return closestObject;
}

const Object *World::findClosestConstObjectTo(const Object *object, int listIndex) { return findClosestObjectTo(object, listIndex); }

// the original asks every listed object whether it is in the world and ignores the answer
void World::validate()
{
    for (int i = 0; i < static_cast<int>(WOL_Count); ++i)
        for (int j = 0; j < getNumberOfObjects(i); ++j)
            (void)getObject(i, j)->isInWorld();
}

// objects queued during the frame join the world now
void World::beginFrame()
{
    if (ConfigSharedObject::getValidateWorld())
        validate();
    for (int i = 0; i < ms_queuedObjectList->getNumberOfObjects(); ++i)
        ms_queuedObjectList->getObject(i)->addToWorld();
    ms_queuedObjectList->removeAll(false);
}

void World::endFrame() { ++ms_frameNumber; }

const MessageDispatch::Emitter &World::getEmitter() { return ms_emitter; }

bool World::existsInList(const Object *object, int listIndex)
{
    int index;
    return ms_objectList[listIndex]->find(object, &index);
}

bool World::existsInWorld(const Object *object) { return ms_objectSet.find(object) != ms_objectSet.end(); }
