// AlterScheduler.cpp -- see AlterScheduler.h.
#include "AlterScheduler.h"

#include "AlterResult.h"
#include "ConfigSharedObject.h"
#include "FastAlters.h"
#include "Fatal.h"
#include "Object.h"
#include "ObjectExternals.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <typeinfo>
#include <unordered_map>
#include <vector>

namespace
{
    typedef AlterScheduler::ScheduleTime ScheduleTime;
    typedef std::multimap<ScheduleTime, Object *> ScheduleTimeMap;

    // the value a ScheduleData's iterator slot holds while the object is not in the schedule map (the original stores the map header node there)
    char s_mapEnd;
    void *const cs_mapEnd = &s_mapEnd;

    // one heap box per scheduled object holds the multimap iterator that the 4 byte iterator slot of the ScheduleData refers to
    struct IteratorBox
    {
        ScheduleTimeMap::iterator iterator;
    };

    const float cs_schedulerTicksPerSecond = 1000.0f;
    const float cs_secondsPerSchedulerTick = 1.0f / cs_schedulerTicksPerSecond;
    const int cs_maxSchedulePhaseCount = 2;

    class ObjectInfo   // pool not reconstructed
    {
    public:
        explicit ObjectInfo(Object &object)
            : m_object(&object), m_networkIdString(object.getNetworkId().getValueString()), m_hasTemplateName(object.getObjectTemplateName() != nullptr),
              m_objectTemplateName(object.getObjectTemplateName() ? object.getObjectTemplateName() : "")
        {
        }
        const char *getNetworkIdString() const { return m_networkIdString.c_str(); }
        const char *getObjectTemplateName() const { return m_hasTemplateName ? m_objectTemplateName.c_str() : nullptr; }

    private:
        Object *m_object;
        std::string m_networkIdString;
        bool m_hasTemplateName;
        std::string m_objectTemplateName;
    };

    typedef std::map<Object *, ObjectInfo *> ObjectInfoMap;

    Object *s_alterNowListFirst[cs_maxSchedulePhaseCount];
    Object *s_alterNextFrameListFirst = nullptr;
    Object *s_concludeListFirst = nullptr;
    bool s_areListsValid = false;
    ScheduleTime s_currentTime = 0;
    float s_schedulerElapsedTime = 0.0f;
    int s_objectsAltered = 0;
    bool s_alwaysAlter = false;
    bool s_trackObjectInfo = false;
    ObjectInfoMap s_objectInfoMap;
    ScheduleTimeMap s_scheduleMap;
    AlterScheduler::PostAlterHookFunction s_postAlterHookFunction = nullptr;

    enum ConcludeStyle { CS_none = 0, CS_one = 1, CS_all = 2 };

    bool inMap(void *slot) { return slot != nullptr && slot != cs_mapEnd; }

    // ---- [ClientImprovements] fastAlters (ORIGINAL DESIGN, no counterpart in the original) -------------------------------------------------------------------
    // Nearly every object asks to be altered again in the next frame (alter result 0: its schedule map key is the current time).  The original path gives each of them
    // a std::multimap node and a heap box every frame and erases both at the start of the next pass (two allocations, two frees and the tree's rebalancing per
    // object and frame).  With fastAlters on, an entry whose key is the current time waits in this intrusive list instead (the nodes are recycled), in the order of
    // insertion -- the multimap's order among equal keys.  Every entry in the list has the key of the pass that made it (s_nextFrameKey), and the next pass takes
    // them all (its time is later).  The multimap keeps the other entries; no entry of the map has the list's key (an entry with the key of the current pass can
    // only be made in that pass, and in a fast pass it goes to the list), so the map's entries below the key, then the list, then the map's other entries are the
    // multimap's order (moveReadyObjectsFromScheduleMapToAlterNowLists, getNextScheduleEntry).  The object's iterator slot holds the node's address with bit 0 set
    // (heap boxes are aligned: bit 0 clear).
    struct NextFrameNode
    {
        Object *object;
        NextFrameNode *previous;
        NextFrameNode *next;
    };
    NextFrameNode *s_nextFrameHead = nullptr;
    NextFrameNode *s_nextFrameTail = nullptr;
    unsigned s_nextFrameCount = 0;
    ScheduleTime s_nextFrameKey = 0;
    NextFrameNode *s_freeNodes = nullptr;
    std::vector<NextFrameNode *> s_nodeBlocks;
    const unsigned kNodesPerBlock = 512;
    bool s_fastPass = false;   // FastAlters::isOn() when the running pass began

    bool isNextFrameSlot(void *slot) { return slot != cs_mapEnd && (reinterpret_cast<uintptr_t>(slot) & 1u) != 0; }
    NextFrameNode *nodeOfSlot(void *slot) { return reinterpret_cast<NextFrameNode *>(reinterpret_cast<uintptr_t>(slot) & ~static_cast<uintptr_t>(1)); }
    void *slotOfNode(NextFrameNode *node) { return reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(node) | 1u); }

    NextFrameNode *takeNode()
    {
        if (!s_freeNodes)
        {
            NextFrameNode *const block = new NextFrameNode[kNodesPerBlock];
            s_nodeBlocks.push_back(block);
            for (unsigned i = 0; i < kNodesPerBlock; ++i)
            {
                block[i].object = nullptr;
                block[i].previous = nullptr;
                block[i].next = s_freeNodes;
                s_freeNodes = &block[i];
            }
        }
        NextFrameNode *const node = s_freeNodes;
        s_freeNodes = node->next;
        return node;
    }

    void giveNodeBack(NextFrameNode *node)
    {
        node->object = nullptr;
        node->previous = nullptr;
        node->next = s_freeNodes;
        s_freeNodes = node;
    }

    void appendNextFrame(Object &object, ScheduleTime key)
    {
        NextFrameNode *const node = takeNode();
        node->object = &object;
        node->previous = s_nextFrameTail;
        node->next = nullptr;
        if (s_nextFrameTail)
            s_nextFrameTail->next = node;
        else
            s_nextFrameHead = node;
        s_nextFrameTail = node;
        s_nextFrameKey = key;
        ++s_nextFrameCount;
        *object.getScheduleTimeMapIterator() = slotOfNode(node);
    }

    void unlinkNextFrame(NextFrameNode *node)
    {
        if (node->previous)
            node->previous->next = node->next;
        else
            s_nextFrameHead = node->next;
        if (node->next)
            node->next->previous = node->previous;
        else
            s_nextFrameTail = node->previous;
        --s_nextFrameCount;
        giveNodeBack(node);
    }

    // verification (FastAlters::isVerifying): a copy of the original multimap that every insertion and erasure of either path also makes; each pass compares the order
    // in which the objects leave the schedule with the copy's (the original) order
    ScheduleTimeMap s_shadowMap;
    std::unordered_map<Object *, ScheduleTimeMap::iterator> s_shadowWhere;
    bool s_shadowValid = false;

    void shadowErase(Object &object)
    {
        if (!s_shadowValid)
            return;
        const std::unordered_map<Object *, ScheduleTimeMap::iterator>::iterator found = s_shadowWhere.find(&object);
        if (found == s_shadowWhere.end())
            return;
        s_shadowMap.erase(found->second);
        s_shadowWhere.erase(found);
    }

    void shadowInsert(Object &object, ScheduleTime key)
    {
        if (!s_shadowValid)
            return;
        s_shadowWhere[&object] = s_shadowMap.insert(ScheduleTimeMap::value_type(key, &object));
    }

    // every entry of the schedule in the multimap's order: the map's entries below the list's key, the list, the map's other entries (the visitor returns false
    // to stop)
    template <typename Visit>
    void forEachScheduleEntry(Visit visit)
    {
        ScheduleTimeMap::const_iterator it = s_scheduleMap.begin();
        if (s_nextFrameCount > 0)
        {
            for (; it != s_scheduleMap.end() && it->first < s_nextFrameKey; ++it)
                if (!visit(it->first, it->second))
                    return;
            for (const NextFrameNode *node = s_nextFrameHead; node; node = node->next)
                if (!visit(s_nextFrameKey, node->object))
                    return;
        }
        for (; it != s_scheduleMap.end(); ++it)
            if (!visit(it->first, it->second))
                return;
    }

    void buildShadow()
    {
        s_shadowMap.clear();
        s_shadowWhere.clear();
        forEachScheduleEntry([](ScheduleTime key, Object *object) {
            s_shadowWhere[object] = s_shadowMap.insert(ScheduleTimeMap::value_type(key, object));
            return true;
        });
        s_shadowValid = true;
    }

    void forgetShadow()
    {
        s_shadowValid = false;
        s_shadowMap.clear();
        s_shadowWhere.clear();
    }

    // erase the object's schedule map entry (if any) and mark the slot as "not in the map": the repeated pattern
    bool eraseFromScheduleMap(Object &object)
    {
        void **const slot = object.getScheduleTimeMapIterator();
        if (!inMap(*slot))
            return false;
        shadowErase(object);   // verification only
        if (isNextFrameSlot(*slot))
        {
            // an entry of the next frame list (made by a fast pass; erased the same way whatever the switch says now)
            unlinkNextFrame(nodeOfSlot(*slot));
            *slot = cs_mapEnd;
            return true;
        }
        IteratorBox *const box = static_cast<IteratorBox *>(*slot);
        s_scheduleMap.erase(box->iterator);
        delete box;
        *slot = cs_mapEnd;
        return true;
    }

    void validateObject(const Object *object)
    {
        if (!object)
            Fatal("validateObject(): alter scheduler found NULL object.");
        if (object->isDestroyed())
        {
            Warning("validateObject(): alter scheduler found destroyed object, pointer=[%p].", static_cast<const void *>(object));
            if (s_trackObjectInfo)
            {
                const ObjectInfoMap::const_iterator it = s_objectInfoMap.find(const_cast<Object *>(object));
                if (it != s_objectInfoMap.end() && it->second)
                {
                    Fatal("We tracked object info for pointer=[%p]: object id=[%s], object template=[%s].", static_cast<const void *>(object),
                          it->second->getNetworkIdString(), it->second->getObjectTemplateName());
                    return;
                }
            }
            Fatal("We either don't track object info or we had no object info for object pointer=[%p].", static_cast<const void *>(object));
        }
    }

    bool safeStringEqual(const char *a, const char *b)
    {
        if (a && b)
            return std::strcmp(a, b) == 0;
        return !a && !b;
    }

    void addObjectInfoAsNecessary(Object &object)
    {
        const ObjectInfoMap::iterator it = s_objectInfoMap.find(&object);
        if (it == s_objectInfoMap.end())
        {
            s_objectInfoMap.insert(ObjectInfoMap::value_type(&object, new ObjectInfo(object)));
            return;
        }
        ObjectInfo *const existing = it->second;
        bool replace = false;
        if (!safeStringEqual(existing->getNetworkIdString(), object.getNetworkId().getValueString().c_str()))
            replace = true;
        if (!safeStringEqual(existing->getObjectTemplateName(), object.getObjectTemplateName()))
            replace = true;
        if (replace)
        {
            delete existing;
            it->second = new ObjectInfo(object);
        }
    }

    void incrementSchedulerTimerByElapsedTime(float schedulerElapsedTime)
    {
        s_schedulerElapsedTime = schedulerElapsedTime;
        const ScheduleTime previousSchedulerTime = s_currentTime;
        // the product stays in an x87 register (exact) and is truncated by __ftol2; a float product would round e.g.
        // 0.016f * 1000 (15.99999987) up to 16 before the truncation
        s_currentTime += static_cast<ScheduleTime>(static_cast<int64_t>(static_cast<double>(schedulerElapsedTime) * cs_schedulerTicksPerSecond));
        if (previousSchedulerTime == s_currentTime)
        {
            WarningStrictFatal("doAlterConclude() called with elapsed time [%g] resulting in no forward time movement, bumping up elapsed time to [%g].",
                               static_cast<double>(schedulerElapsedTime), static_cast<double>(cs_secondsPerSchedulerTick));
            ++s_currentTime;
        }
    }

    // into the object's phase list of objects to alter now (and out of the schedule map)
    void addToAlterNowList(Object &object)
    {
        eraseFromScheduleMap(object);
        if (!object.isInAlterNowList())
        {
            const int phase = object.getAlterSchedulePhase();
            object.insertIntoAlterNowList(s_alterNowListFirst[phase]);
        }
    }

    // into the work list (and out of the phase list and the schedule map)
    void addToAlterNextFrameList(Object &object)
    {
        if (object.isInAlterNowList())
            object.removeFromAlterNowList();
        eraseFromScheduleMap(object);
        if (!object.isInAlterNextFrameList())
            object.insertIntoAlterNextFrameList(s_alterNextFrameListFirst);
    }

    void addToScheduleMap(Object &object, ScheduleTime nextAlterTime)
    {
        if (object.isInAlterNowList())
            object.removeFromAlterNowList();
        eraseFromScheduleMap(object);
        shadowInsert(object, nextAlterTime);   // verification only
        // fastAlters: an entry for the next frame (the key is the current time) goes to the next frame list; the guard keeps the list's key the only one
        // of its value (see above; no part of it fails in a fast pass)
        if (s_fastPass && nextAlterTime == s_currentTime && (s_nextFrameCount == 0 || s_nextFrameKey == nextAlterTime) &&
            s_scheduleMap.find(nextAlterTime) == s_scheduleMap.end())
        {
            appendNextFrame(object, nextAlterTime);
            return;
        }
        IteratorBox *const box = new IteratorBox;
        box->iterator = s_scheduleMap.insert(ScheduleTimeMap::value_type(nextAlterTime, &object));   // equal keys go behind the existing ones
        *object.getScheduleTimeMapIterator() = box;
    }

    // everything whose time has come moves from the schedule map to the phase lists
    void moveReadyObjectsFromScheduleMapToAlterNowLists()
    {
        // fastAlters: with entries in the next frame list, the multimap's order is the map's entries below the list's key, the list, the map's others;
        // the original's loop otherwise (the list is empty unless a fast pass made it, so with the switch off this is exactly the original's loop)
        const bool verify = FastAlters::isVerifying() && s_shadowValid;
        std::vector<Object *> expected;
        std::vector<Object *> taken;
        if (verify)
        {
            for (ScheduleTimeMap::const_iterator it = s_shadowMap.begin(); it != s_shadowMap.end() && (s_alwaysAlter || it->first <= s_currentTime); ++it)
                expected.push_back(it->second);
        }
        if (s_nextFrameCount > 0)
        {
            while (!s_scheduleMap.empty() && (s_alwaysAlter || s_scheduleMap.begin()->first <= s_currentTime) && s_scheduleMap.begin()->first < s_nextFrameKey)
            {
                Object *const object = s_scheduleMap.begin()->second;
                validateObject(object);
                if (verify)
                    taken.push_back(object);
                addToAlterNowList(*object);
            }
            if (s_alwaysAlter || s_nextFrameKey <= s_currentTime)
                while (s_nextFrameHead)
                {
                    Object *const object = s_nextFrameHead->object;
                    validateObject(object);
                    if (verify)
                        taken.push_back(object);
                    addToAlterNowList(*object);   // unlinks the node (eraseFromScheduleMap)
                }
        }
        while (!s_scheduleMap.empty() && (s_alwaysAlter || s_scheduleMap.begin()->first <= s_currentTime))
        {
            Object *const object = s_scheduleMap.begin()->second;
            validateObject(object);
            if (verify)
                taken.push_back(object);
            addToAlterNowList(*object);
        }
        if (verify)
            FastAlters::noteVerify(expected == taken, "AlterScheduler: the order of the objects whose alter time has come");
    }

    // the phase list becomes the work list
    void moveObjectsFromAlterNowListToAlterNextFrameList(int schedulePhaseIndex)
    {
        s_objectsAltered = 0;
        Object *object = s_alterNowListFirst[schedulePhaseIndex]->getNextFromAlterNowList();
        while (object)
        {
            validateObject(object);
            Object *const nextObject = object->getNextFromAlterNowList();
            addToAlterNextFrameList(*object);
            ++s_objectsAltered;
            object = nextObject;
        }
    }

    void alterSingleObject(Object *object, ConcludeStyle concludeStyle, Object *&nextObject)
    {
        validateObject(object);
        // the unsigned 64 bit tick difference is loaded exactly (fild + the 2^63 correction), multiplied by the float seconds per tick and rounded once
        // when it is stored (a float conversion of the difference first would round differences above 2^24 ticks twice)
        const float elapsedTime = static_cast<float>(static_cast<double>(s_currentTime - object->getMostRecentAlterTime()) * cs_secondsPerSchedulerTick);
        float alterResult = 0.0f;
        const bool alreadyProcessed = object->getMostRecentAlterTime() == s_currentTime;
        if (!alreadyProcessed)
        {
            FastAlters::noteObjectAltered();   // a count for the measurement (both paths)
            object->setMostRecentAlterTime(s_currentTime);
            object->setIsAltering(true);
            alterResult = object->alter(elapsedTime);
            if (FastAlters::isCensusOn())   // measurement (SWG_W34_01_CENSUS): which classes alter and what they ask for
                FastAlters::noteCensus(typeid(*object).name(), alterResult == 0.0f ? 0 : (alterResult == AlterResult::cms_keepNoAlter ? 2 : (alterResult == AlterResult::cms_kill ? 3 : 1)));
            object->setIsAltering(false);
            validateObject(object);
        }
        nextObject = object->getNextFromAlterNextFrameList();
        if (nextObject)
            validateObject(nextObject);
        if (alreadyProcessed)
            return;

        if (alterResult == AlterResult::cms_kill)
        {
            if (object->isInWorld())
                object->removeFromWorld();
            AlterScheduler::removeObject(*object);
            delete object;
            nextObject = s_alterNextFrameListFirst->getNextFromAlterNextFrameList();
            return;
        }

        object->removeFromAlterNextFrameList();
        if (concludeStyle == CS_all)
            object->insertIntoConcludeList(s_concludeListFirst);
        if (!object->isInAlterNowList())
        {
            // the delay stays in an x87 register (fild of the configured int, or the float result); the product with the ticks per second
            // is exact and truncated by __ftol2
            double effectiveAlterResult = alterResult;
            if (alterResult == AlterResult::cms_keepNoAlter)
            {
                const int futureAlterTime = ConfigSharedObject::getAlterSchedulerNoAlterScheduleDelay();
                if (futureAlterTime > 0)
                    effectiveAlterResult = static_cast<double>(futureAlterTime);
            }
            if (effectiveAlterResult != static_cast<double>(AlterResult::cms_keepNoAlter))
            {
                const ScheduleTime dt = static_cast<ScheduleTime>(static_cast<int64_t>(effectiveAlterResult * cs_schedulerTicksPerSecond));
                addToScheduleMap(*object, s_currentTime + dt);
            }
        }
    }

    void concludeAndRemoveAllConcludeEntries()
    {
        Object *object = s_concludeListFirst->getNextFromConcludeList();
        while (object)
        {
            validateObject(object);
            object->conclude();
            Object *const nextObject = object->getNextFromConcludeList();
            object->removeFromConcludeList();
            object = nextObject;
        }
    }

    void doAlterAndConcludeForAllObjects(float schedulerElapsedTime, ConcludeStyle concludeStyle, Object *objectToConclude)
    {
        // the fastAlters switch holds for a whole pass (the measurement's A/B flips it between frames); the verification's copy of the original map starts from the
        // schedule as it is when the verification begins
        s_fastPass = FastAlters::isOn();
        if (FastAlters::isVerifying())
        {
            if (!s_shadowValid)
                buildShadow();
        }
        else if (s_shadowValid)
            forgetShadow();
        incrementSchedulerTimerByElapsedTime(schedulerElapsedTime);
        moveReadyObjectsFromScheduleMapToAlterNowLists();
        for (int phase = 0; phase < cs_maxSchedulePhaseCount; ++phase)
        {
            moveObjectsFromAlterNowListToAlterNextFrameList(phase);
            Object *object = s_alterNextFrameListFirst->getNextFromAlterNextFrameList();
            while (object)
            {
                Object *next = nullptr;
                alterSingleObject(object, concludeStyle, next);
                object = next;
            }
        }
        if (s_postAlterHookFunction)
            s_postAlterHookFunction(schedulerElapsedTime);

        if (concludeStyle == CS_all)
        {
            concludeAndRemoveAllConcludeEntries();
            return;
        }
        if (concludeStyle == CS_one && objectToConclude)
        {
            validateObject(objectToConclude);
            objectToConclude->conclude();
        }
    }
}

void AlterScheduler::install()
{
    ObjectExternals::installAlterSchedulerHooks();
    for (int i = 0; i < cs_maxSchedulePhaseCount; ++i)
    {
        s_alterNowListFirst[i] = new Object;
        s_alterNowListFirst[i]->createScheduleDataIfNecessary(s_currentTime);
    }
    s_alterNextFrameListFirst = new Object;
    s_alterNextFrameListFirst->createScheduleDataIfNecessary(s_currentTime);
    s_concludeListFirst = new Object;
    s_concludeListFirst->createScheduleDataIfNecessary(s_currentTime);
    s_areListsValid = true;
}

bool AlterScheduler::isInstalled() { return s_areListsValid; }

// exit chain "AlterScheduler"
void AlterScheduler::remove()
{
    s_areListsValid = false;
    for (int i = 0; i < cs_maxSchedulePhaseCount; ++i)
    {
        delete s_alterNowListFirst[i];
        s_alterNowListFirst[i] = nullptr;
    }
    delete s_alterNextFrameListFirst;
    s_alterNextFrameListFirst = nullptr;
    delete s_concludeListFirst;
    s_concludeListFirst = nullptr;
    for (ObjectInfoMap::iterator it = s_objectInfoMap.begin(); it != s_objectInfoMap.end(); ++it)
        delete it->second;
    s_objectInfoMap.clear();
    if (!s_scheduleMap.empty())
    {
        // the original clears the map without touching the objects' iterator slots; free the iterator boxes so that nothing leaks
        for (ScheduleTimeMap::iterator it = s_scheduleMap.begin(); it != s_scheduleMap.end(); ++it)
        {
            void **const slot = it->second->getScheduleTimeMapIterator();
            if (inMap(*slot))
            {
                delete static_cast<IteratorBox *>(*slot);
                *slot = cs_mapEnd;
            }
        }
        s_scheduleMap.clear();
    }
    // the next frame list the same way (the slots say "not in the map"; the nodes go back to the free list and stay allocated)
    while (s_nextFrameHead)
    {
        NextFrameNode *const node = s_nextFrameHead;
        void **const slot = node->object->getScheduleTimeMapIterator();
        *slot = cs_mapEnd;
        unlinkNextFrame(node);
    }
    forgetShadow();
}

void AlterScheduler::submitForAlter(Object &object)
{
    if (!object.getUseAlterScheduler())
        return;
    validateObject(&object);
    if (s_trackObjectInfo)
        addObjectInfoAsNecessary(object);
    object.createScheduleDataIfNecessary(s_currentTime);
    addToAlterNowList(object);
}

// true when the object was known to the scheduler in any list or in the map
bool AlterScheduler::removeObject(Object &object)
{
    if (!object.hasScheduleData())
        return false;
    bool result = false;
    if (object.isInAlterNextFrameList())
    {
        object.removeFromAlterNextFrameList();
        result = true;
    }
    if (object.isInAlterNowList())
    {
        object.removeFromAlterNowList();
        result = true;
    }
    if (object.isInConcludeList())
    {
        object.removeFromConcludeList();
        result = true;
    }
    if (eraseFromScheduleMap(object))
        result = true;
    return result;
}

void AlterScheduler::setObjectSchedulePhase(Object &object, int schedulePhaseIndex)
{
    object.createScheduleDataIfNecessary(s_currentTime);
    object.setAlterSchedulePhase(schedulePhaseIndex);
}

void AlterScheduler::alter(float schedulerElapsedTime) { doAlterAndConcludeForAllObjects(schedulerElapsedTime, CS_none, nullptr); }
void AlterScheduler::alterAllAndConcludeOne(float elapsedTime, Object *objectToConclude) { doAlterAndConcludeForAllObjects(elapsedTime, CS_one, objectToConclude); }
void AlterScheduler::alterAndConclude(float elapsedTime) { doAlterAndConcludeForAllObjects(elapsedTime, CS_all, nullptr); }
void AlterScheduler::setPostAlterHookFunction(PostAlterHookFunction hook) { s_postAlterHookFunction = hook; }

void AlterScheduler::initializeScheduleTimeMapIterator(Object &object) { *object.getScheduleTimeMapIterator() = cs_mapEnd; }

bool AlterScheduler::isIteratorInScheduleTimeMap(void *const *iterator) { return inMap(*iterator); }

bool AlterScheduler::findObjectInAlterNextFrameList(const Object *object)
{
    for (Object *search = s_alterNextFrameListFirst->getNextFromAlterNextFrameList(); search; search = search->getNextFromAlterNextFrameList())
        if (search == object)
            return true;
    return false;
}

bool AlterScheduler::findObjectInAlterNowLists(const Object *object)
{
    for (int phase = 0; phase < cs_maxSchedulePhaseCount; ++phase)
        for (Object *search = s_alterNowListFirst[phase]->getNextFromAlterNowList(); search; search = search->getNextFromAlterNowList())
            if (search == object)
                return true;
    return false;
}

bool AlterScheduler::findObjectInConcludeList(const Object *object)
{
    for (Object *search = s_concludeListFirst->getNextFromConcludeList(); search; search = search->getNextFromConcludeList())
        if (search == object)
            return true;
    return false;
}

bool AlterScheduler::findObjectInScheduleTimeMap(const Object *object)
{
    // the next frame list's entries are entries of the schedule map (the list is empty unless fastAlters made it)
    bool found = false;
    forEachScheduleEntry([object, &found](ScheduleTime, Object *entry) {
        found = entry == object;
        return !found;
    });
    return found;
}

unsigned AlterScheduler::findObject(const Object *object)
{
    unsigned result = findObjectInAlterNextFrameList(object) ? 1u : 0u;
    if (findObjectInAlterNowLists(object))
        result |= 2u;
    if (findObjectInScheduleTimeMap(object))
        result |= 4u;
    return result;
}

// the release build walks the list validating every object
void AlterScheduler::validateAlterNextFrameList()
{
    for (Object *object = s_alterNextFrameListFirst->getNextFromAlterNextFrameList(); object; object = object->getNextFromAlterNextFrameList())
        validateObject(object);
}

void AlterScheduler::validateAlterNowLists()
{
    for (int phase = 0; phase < cs_maxSchedulePhaseCount; ++phase)
        for (Object *object = s_alterNowListFirst[phase]->getNextFromAlterNowList(); object; object = object->getNextFromAlterNowList())
            validateObject(object);
}

void AlterScheduler::validateConcludeList()
{
    for (Object *object = s_concludeListFirst->getNextFromConcludeList(); object; object = object->getNextFromConcludeList())
        validateObject(object);
}

void AlterScheduler::validateScheduleTimeMap()
{
    forEachScheduleEntry([](ScheduleTime, Object *object) {   // with the next frame list's entries, in the multimap's order
        validateObject(object);
        return true;
    });
}

void AlterScheduler::validateAllContainers()
{
    validateAlterNextFrameList();
    validateAlterNowLists();
    validateConcludeList();
    validateScheduleTimeMap();
}

float AlterScheduler::getTimeSinceLastFrame() { return s_schedulerElapsedTime; }

void AlterScheduler::setMostRecentAlterTime(Object &object)
{
    if (object.hasScheduleData())
        object.setMostRecentAlterTime(s_currentTime);
}

AlterScheduler::ScheduleTime AlterScheduler::getCurrentTime() { return s_currentTime; }
int AlterScheduler::getObjectsAlteredLastPass() { return s_objectsAltered; }
unsigned AlterScheduler::getScheduleMapSize() { return static_cast<unsigned>(s_scheduleMap.size()) + s_nextFrameCount; }   // the map plus the next frame list

bool AlterScheduler::getNextScheduleEntry(ScheduleTime &time, Object *&object, unsigned index)
{
    if (s_nextFrameCount > 0)
    {
        // the index-th entry in the multimap's order (see forEachScheduleEntry)
        unsigned position = 0;
        bool found = false;
        forEachScheduleEntry([&](ScheduleTime key, Object *entry) {
            if (position++ != index)
                return true;
            time = key;
            object = entry;
            found = true;
            return false;
        });
        return found;
    }
    if (index >= s_scheduleMap.size())
        return false;
    ScheduleTimeMap::const_iterator it = s_scheduleMap.begin();
    std::advance(it, static_cast<std::ptrdiff_t>(index));
    time = it->first;
    object = it->second;
    return true;
}

unsigned AlterScheduler::getNextFrameListSizeForTesting() { return s_nextFrameCount; }
void AlterScheduler::setTrackObjectInfo(bool track) { s_trackObjectInfo = track; }
void AlterScheduler::setAlwaysAlter(bool always) { s_alwaysAlter = always; }
int AlterScheduler::getObjectInfoCount() { return static_cast<int>(s_objectInfoMap.size()); }

void AlterScheduler::dumpScheduleMap()
{
    FoundationDebug::reportf(FoundationDebug::RF_log, "Dumping schedule map: %d entries.\n", static_cast<int>(getScheduleMapSize()));
    int i = 1;
    forEachScheduleEntry([&i](ScheduleTime key, Object *object) {   // with the next frame list's entries, in the multimap's order
        if (object)
            FoundationDebug::reportf(FoundationDebug::RF_log, "%d: object id [%s], ptr=[%p], last alter [%d], next alter [%d].\n", i,
                                     object->getNetworkId().getValueString().c_str(), static_cast<void *>(object),
                                     static_cast<int>(object->getMostRecentAlterTime()), static_cast<int>(key));
        ++i;
        return true;
    });
}
