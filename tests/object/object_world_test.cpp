// object_world_test -- ObjectList and World behaviour (no client install needed).
//
//  * ObjectList: a seeded random program of add / remove / removeObjectByIndex / removeAll / prepareToAlter+alter (with objects that remove themselves or others
//    during their alter, or ask to be killed) runs next to a plain reference model (swap-with-last removal order, alter-safe snapshot with NULLed entries,
//    kill removes and deletes, AlterResult accumulation).
//  * World: install / add / remove / queue / begin+endFrame / find* / remove with the add and remove notifications observed through a MessageDispatch receiver:
//    ObjectAdded comes after the object is in its list, ObjectRemoving while it still is, ObjectRemoved after it left; the alter scheduler hook is called for an
//    initialised object on add and, when containers alter their contents, on every remove.
#include "TestHarness.h"

#include "AlterResult.h"
#include "AppearanceTemplateList.h"
#include "Message.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectList.h"
#include "PerThreadData.h"
#include "Receiver.h"
#include "Transform.h"
#include "World.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
    struct Rng
    {
        uint32_t s;
        explicit Rng(uint32_t seed) : s(seed ? seed : 1) {}
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        int below(int n) { return n <= 0 ? 0 : static_cast<int>(next() % static_cast<uint32_t>(n)); }
    };

    int g_deleted = 0;
    std::vector<int> g_alterLog;

    // an object whose alter result and side effects are scripted
    class TestObject : public Object
    {
    public:
        TestObject(int tag, float result) : m_tag(tag), m_result(result), m_initialized(true), m_list(nullptr), m_removeTarget(nullptr), m_removeSelf(false) {}
        virtual ~TestObject() { ++g_deleted; }
        virtual bool isInitialized() const { return m_initialized; }
        virtual float alter(float)
        {
            g_alterLog.push_back(m_tag);
            if (m_list && m_removeTarget)
                m_list->removeObject(m_removeTarget);
            if (m_list && m_removeSelf)
                m_list->removeObject(this);
            return m_result;
        }
        int m_tag;
        float m_result;
        bool m_initialized;
        ObjectList *m_list;
        Object *m_removeTarget;
        bool m_removeSelf;
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testObjectListModel()
    {
        for (uint32_t seed = 1; seed <= 300; ++seed)
        {
            Rng rng(seed * 7919u);
            ObjectList list(rng.below(4) * 10);
            std::vector<Object *> model;
            std::vector<TestObject *> pool;
            for (int i = 0; i < 14; ++i)
                pool.push_back(new TestObject(i, AlterResult::cms_keepNoAlter));
            std::set<Object *> alive(pool.begin(), pool.end());
            g_deleted = 0;

            for (int step = 0; step < 60; ++step)
            {
                const int op = rng.below(10);
                TestObject *obj = pool[size_t(rng.below(int(pool.size())))];
                if (!alive.count(obj))
                    continue;
                const bool inModel = std::find(model.begin(), model.end(), obj) != model.end();
                if (op < 3)
                {
                    if (!inModel)
                    {
                        list.addObject(obj);
                        model.push_back(obj);
                    }
                }
                else if (op < 5)
                {
                    list.removeObject(obj);
                    auto it = std::find(model.begin(), model.end(), obj);
                    if (it != model.end())
                    {
                        *it = model.back();
                        model.pop_back();
                    }
                }
                else if (op == 5)
                {
                    int idx = -1;
                    CHECK(list.find(obj, &idx) == inModel);
                    if (inModel)
                    {
                        CHECK_EQ(idx, int(std::find(model.begin(), model.end(), obj) - model.begin()));
                        list.removeObjectByIndex(obj, idx);
                        model[size_t(idx)] = model.back();
                        model.pop_back();
                    }
                }
                else if (op == 6 && rng.below(6) == 0)
                {
                    list.removeAll(false);
                    model.clear();
                }
                else if (op >= 7)
                {
                    // alter pass: script the objects that are in the list
                    std::vector<Object *> snapshot = model;
                    float expected = AlterResult::cms_keepNoAlter;
                    std::vector<int> expectLog;
                    std::vector<TestObject *> killed;
                    for (size_t i = 0; i < snapshot.size(); ++i)
                    {
                        TestObject *t = static_cast<TestObject *>(snapshot[i]);
                        t->m_list = &list;
                        const int kind = rng.below(6);
                        t->m_initialized = rng.below(8) != 0;
                        t->m_removeSelf = false;
                        t->m_removeTarget = nullptr;
                        t->m_result = AlterResult::cms_keepNoAlter;
                        if (kind == 0) t->m_result = AlterResult::cms_kill;
                        else if (kind == 1) t->m_result = 0.5f + float(rng.below(4));
                        else if (kind == 2 && snapshot.size() > 1) t->m_removeTarget = snapshot[size_t(rng.below(int(snapshot.size())))];
                        else if (kind == 3) t->m_removeSelf = true;
                    }
                    // reference: snapshot with NULLed entries
                    std::vector<Object *> safe = snapshot;
                    std::vector<Object *> live = model;
                    auto modelRemove = [&](Object *o) {
                        auto it = std::find(live.begin(), live.end(), o);
                        if (it != live.end())
                        {
                            *it = live.back();
                            live.pop_back();
                        }
                        for (size_t q = 0; q < safe.size(); ++q) if (safe[q] == o) { safe[q] = nullptr; break; }
                    };
                    for (size_t i = 0; i < safe.size(); ++i)
                    {
                        TestObject *t = static_cast<TestObject *>(safe[i]);
                        if (!t || !t->m_initialized) continue;
                        expectLog.push_back(t->m_tag);
                        // side effects of the scripted alter
                        if (t->m_removeTarget) modelRemove(t->m_removeTarget);
                        if (t->m_removeSelf) modelRemove(t);
                        if (t->m_result == AlterResult::cms_kill)
                        {
                            if (safe[i] != nullptr) modelRemove(t);
                            killed.push_back(t);
                        }
                        else
                            AlterResult::incorporateAlterResult(expected, t->m_result);
                    }
                    g_alterLog.clear();
                    const int before = g_deleted;
                    list.prepareToAlter();
                    const float result = list.alter(0.1f);
                    CHECK(g_alterLog == expectLog);
                    CHECK(result == expected);
                    CHECK_EQ(g_deleted - before, int(killed.size()));
                    for (size_t k = 0; k < killed.size(); ++k) alive.erase(killed[k]);
                    model = live;
                    // dead objects must not stay in the pool vector as live
                }
                CHECK_EQ(list.getNumberOfObjects(), int(model.size()));
                CHECK_EQ(list.isEmpty(), model.empty());
                for (int i = 0; i < list.getNumberOfObjects(); ++i)
                {
                    CHECK(list.getObject(i) == model[size_t(i)]);
                    CHECK(list[i] == model[size_t(i)]);
                }
            }
            list.removeAll(false);
            for (std::set<Object *>::iterator it = alive.begin(); it != alive.end(); ++it)
                delete *it;
        }
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    std::vector<std::string> g_events;
    int g_scheduleCalls = 0, g_removeCalls = 0;
    std::vector<Object *> g_scheduled, g_unscheduled;

    class Recorder : public MessageDispatch::Receiver
    {
    public:
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            char buf[160];
            if (message.isType(World::Messages::OBJECT_ADDED_PTR))
            {
                Object *o = static_cast<const MessageDispatch::Message<Object *> &>(message).getValue();
                std::snprintf(buf, sizeof(buf), "addedPtr %lld inList=%d", static_cast<long long>(o->getNetworkId().getValue()), World::existsInList(o, WOL_Tangible) ? 1 : 0);
                g_events.push_back(buf);
                return;
            }
            const std::pair<NetworkId, int> &v = static_cast<const MessageDispatch::Message<std::pair<NetworkId, int>> &>(message).getValue();
            const char *name = message.isType(World::Messages::OBJECT_ADDED) ? "added" : message.isType(World::Messages::OBJECT_REMOVING) ? "removing" : "removed";
            Object *o = nullptr;
            for (int l = 0; l < WOL_Count && !o; ++l)
                for (int i = 0; i < World::getNumberOfObjects(l); ++i)
                    if (World::getObject(l, i)->getNetworkId() == v.first) { o = World::getObject(l, i); break; }
            std::snprintf(buf, sizeof(buf), "%s id=%lld list=%d present=%d", name, static_cast<long long>(v.first.getValue()), v.second, o ? 1 : 0);
            g_events.push_back(buf);
        }
    };

    void fakeSchedule(Object *o) { ++g_scheduleCalls; g_scheduled.push_back(o); g_events.push_back("schedule"); }
    void fakeRemove(Object *o) { ++g_removeCalls; g_unscheduled.push_back(o); g_events.push_back("alterRemove"); }

    class Counted : public Object
    {
    public:
        virtual ~Counted() { ++g_deleted; }
    };

    Object *newObject(int64_t id)
    {
        Object *o = new Counted();
        o->setNetworkId(NetworkId(id));
        return o;
    }

    void testWorld()
    {
        ObjectExternals::resetHooks();
        ObjectExternals::hooks().alterSchedulerSchedule = &fakeSchedule;
        ObjectExternals::hooks().alterSchedulerRemoveObject = &fakeRemove;
        Object::install(true);   // containers alter their contents: World::removeObject informs the alter scheduler

        AppearanceTemplateList::install(false, false);
        World::install();
        CHECK(World::isInstalled() && World::isValid());
        CHECK_EQ(World::getFrameNumber(), 0);
        for (int l = 0; l < WOL_Count; ++l) CHECK_EQ(World::getNumberOfObjects(l), 0);

        Recorder rec;
        rec.connectToEmitter(World::getEmitter(), World::Messages::OBJECT_ADDED);
        rec.connectToEmitter(World::getEmitter(), World::Messages::OBJECT_ADDED_PTR);
        rec.connectToEmitter(World::getEmitter(), World::Messages::OBJECT_REMOVING);
        rec.connectToEmitter(World::getEmitter(), World::Messages::OBJECT_REMOVED);

        Object *a = newObject(101), *b = newObject(102), *c = newObject(103), *d = newObject(104);
        a->setPosition_p(Vector(0, 0, 0));
        b->setPosition_p(Vector(10, 0, 0));
        c->setPosition_p(Vector(3, 0, 0));
        d->setPosition_p(Vector(-20, 0, 0));

        // add: message after insertion, then the scheduler
        g_events.clear();
        World::addObject(a, WOL_Tangible);
        CHECK(g_events.size() == 3);
        if (g_events.size() == 3)
        {
            CHECK_STR(g_events[0].c_str(), "added id=101 list=0 present=1");
            CHECK_STR(g_events[1].c_str(), "addedPtr 101 inList=1");
            CHECK_STR(g_events[2].c_str(), "schedule");
        }
        CHECK(World::existsInWorld(a) && World::existsInList(a, WOL_Tangible) && !World::existsInList(a, WOL_Intangible));
        World::addObject(b, WOL_Tangible);
        World::addObject(c, WOL_Tangible);
        World::addObject(d, WOL_Intangible);
        CHECK_EQ(World::getNumberOfObjects(WOL_Tangible), 3);
        CHECK_EQ(World::getNumberOfObjects(WOL_Intangible), 1);
        CHECK_EQ(g_scheduleCalls, 4);
        CHECK_EQ(World::findObjectList(a), int(WOL_Tangible));
        CHECK_EQ(World::findObjectList(d), int(WOL_Intangible));
        Object *stranger = newObject(999);
        CHECK_EQ(World::findObjectList(stranger), int(WOL_Count));
        CHECK(!World::existsInWorld(stranger));

        // find helpers
        CHECK(World::findNextObject(nullptr, WOL_Tangible) == a);
        CHECK(World::findNextObject(a, WOL_Tangible) == b);
        CHECK(World::findNextObject(c, WOL_Tangible) == a);
        CHECK(World::findNextObject(stranger, WOL_Tangible) == a);
        CHECK(World::findNextObject(a, WOL_Inactive) == nullptr);
        CHECK(World::findClosestObjectTo(a, WOL_Tangible) == c);
        CHECK(World::findClosestObjectTo(b, WOL_Tangible) == c);
        CHECK(World::findClosestObjectTo(a, WOL_Inactive) == nullptr);
        CHECK(World::findClosestConstObjectTo(d, WOL_Tangible) == a);

        // remove: removing while still listed, removed after; the order of the remaining list follows the swap-with-last rule
        g_events.clear();
        g_unscheduled.clear();
        CHECK(World::removeObject(a, WOL_Tangible));
        CHECK(g_events.size() == 3);
        if (g_events.size() == 3)
        {
            CHECK_STR(g_events[0].c_str(), "removing id=101 list=0 present=1");
            CHECK_STR(g_events[1].c_str(), "removed id=101 list=0 present=0");
            CHECK_STR(g_events[2].c_str(), "alterRemove");
        }
        CHECK(!World::existsInWorld(a));
        CHECK_EQ(World::getNumberOfObjects(WOL_Tangible), 2);
        CHECK(World::getObject(WOL_Tangible, 0) == c && World::getObject(WOL_Tangible, 1) == b);
        // removing an object from the wrong list: no notification, false, the scheduler is still informed
        g_events.clear();
        CHECK(!World::removeObject(b, WOL_Intangible));
        CHECK(g_events.size() == 1 && g_events[0] == "alterRemove");
        CHECK(!World::existsInWorld(b));   // the set entry is erased regardless (the erase comes first)
        CHECK_EQ(World::getNumberOfObjects(WOL_Tangible), 2);

        // an uninitialised object is not scheduled
        class Uninit : public Object { public: virtual bool isInitialized() const { return false; } };
        Uninit *u = new Uninit;
        u->setNetworkId(NetworkId(150));
        const int scheduledBefore = g_scheduleCalls;
        World::addObject(u, WOL_TangibleFlora);
        CHECK_EQ(g_scheduleCalls, scheduledBefore);

        // queue + frame
        Object *q = newObject(160);
        World::queueObject(q);
        CHECK_EQ(World::getNumberOfQueuedObjects(), 1);
        CHECK(World::getQueuedObject(0) == q && World::getConstQueuedObject(0) == q);
        CHECK(!q->isInWorld());
        World::beginFrame();
        CHECK(q->isInWorld());
        CHECK_EQ(World::getNumberOfQueuedObjects(), 0);
        World::endFrame();
        World::endFrame();
        CHECK_EQ(World::getFrameNumber(), 2);

        // terrain: nothing happens without a terrain, and a template-less object is placed when a terrain exists
        World::snapAllObjectsToTerrain();
        static int placed = 0;
        ObjectExternals::hooks().terrainIsInstalled = [] { return true; };
        ObjectExternals::hooks().terrainPlaceObject = [](Object *, bool, bool) { ++placed; };
        World::snapObjectsToTerrain(WOL_Tangible);
        CHECK_EQ(placed, 2);
        ObjectExternals::hooks().terrainIsInstalled = [] { return false; };

        // remove(): everything still listed is deleted, except objects attached to another object (their parent deletes them)
        Object *parent = newObject(170);
        Object *child = newObject(171);
        child->attachToObject_p(parent, true);
        World::addObject(parent, WOL_Intangible);
        Object *queuedLeft = newObject(172);
        World::queueObject(queuedLeft);
        // take a few objects out first so that the test can delete them itself
        World::removeObject(c, WOL_Tangible);
        World::removeObject(d, WOL_Intangible);
        World::removeObject(u, WOL_TangibleFlora);
        World::removeObject(q, WOL_Tangible);
        CHECK_EQ(World::getNumberOfObjects(WOL_Tangible), 1);   // b is still listed
        CHECK_EQ(World::getNumberOfObjects(WOL_Intangible), 1);
        g_deleted = 0;
        World::remove();
        CHECK(!World::isInstalled() && !World::isValid());
        CHECK_EQ(g_deleted, 4);   // b, the parent, its child (through the parent) and the queued object; children are never in the world lists themselves
        delete a; delete c; delete d; delete u; delete q; delete stranger;

        AppearanceTemplateList::remove();
        ObjectExternals::resetHooks();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    testObjectListModel();
    std::printf("testObjectListModel done\n");
    testWorld();
    std::printf("testWorld done\n");
    std::printf("object_world_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
