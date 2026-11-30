// w31_01_transform_timing_test.cpp -- the server sees the player's DataTransform messages at the original's rhythm whatever the frame
// rate.
//
// The real PlayerCreatureController (realAlter, conclude) of a player creature, driven frame by frame as Game::runGameLoopOnce does
// (Controller::alter then conclude), with the controller messages captured where they leave for the network (CreatureBuildingExternals::sendControllerMessage).
// The scenario of player_control_unit_test's cadence check: 5.5 s idle, 7 s straight at the capture's run speed (5.376 m/s), 7.5 s stopped, 12 s of silence.
// (5.5 s of idle time put the reliable timer's firings 2.5 s and 6.5 s into the move, away from the ends of the phases.)  The first unreliable interval of the
// move depends on where the timer was when the move began and is left out.
//
//   original30   the v1.0 path at the original's 30 frames a second (frames of 1/30 s and a little more, as the limiter makes them): the reference.  From the
//                original's arithmetic: the controller's alter time is the AlterScheduler's whole milliseconds (0.033 s of a 33.33 ms frame)
//                so the 0.2 s unreliable timer fires every 7 frames (233 ms), the first message of the move is the reliable one, three reliable ones while
//                moving (the 4 s timer runs on from the idle time), one unreliable and one reliable after the stop
//   improved     [ClientImprovements] on at 60 / 120 / 144 frames a second: the timers count the frames of the original's pacing (OriginalPacing): the same
//                number of messages of each kind as the reference, the median unreliable interval 0.2 s within one frame of the run, every interval the
//                reference's number of the original's frames (a reliable message that falls on the same frame of the original's pacing delays the unreliable
//                one by such a frame, in the original by one of its 1/30 s frames: the reference's intervals go from 5 to 7 of them), the same counters
//   v1_120       the v1.0 path at 120: the twin -- the timers are quantised to 1/120 s frames (24 or 25 of them: 200 or 208 ms)
// Over the whole run no two DataTransforms are closer than a frame of the original's pacing (conclude sends only on such a frame); the
// original's are never closer than its 1/30 s frame, and the scenario has the pair (reliable then unreliable) that is exactly one frame apart.  The unreliable
// intervals of the improved path are then the reference's frame for frame: the same sequence of whole numbers of the original's frames (5, 6, 7), each within
// the real frame it ends on (sending the delayed one a real frame later would give 0.2 s +- 2 real frames, where the original has 0.1667 / 0.2333 s).
#include "TestHarness.h"

#include "AlterScheduler.h"
#include "CellProperty.h"
#include "ScheduleData.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "GameScheduler.h"
#include "HighFrameRate.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "MessageQueueDataTransform.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerCreatureController.h"
#include "SlotIdManager.h"
#include "Transform.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    // ---- environment (the set up of player_control_unit_test / creature_building_unit_test) ------------------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        bool exists(const std::string &p) const override { return files.count(p) != 0; }
        bool read(const std::string &p, std::vector<uint8_t> &out) const override
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
    MemoryProvider s_provider;

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();
    }

    Archive::ByteStream makeCreo4(float runSpeed, float walkSpeed)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(14));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        put(s, NetworkId(0));
        Archive::put(s, runSpeed);
        Archive::put(s, 0.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, walkSpeed);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        return s;
    }

    struct Player
    {
        ClientCreatureObjectTemplate *tmpl = nullptr;
        CreatureObject *creature = nullptr;
        PlayerCreatureController *controller = nullptr;
    };

    Player makePlayer(int64_t id)
    {
        Player p;
        p.tmpl = new ClientCreatureObjectTemplate("object/creature/test/shared_player_c.iff");
        p.creature = dynamic_cast<CreatureObject *>(p.tmpl->createObject());
        p.creature->setNetworkId(NetworkId(id));
        Archive::ByteStream np = makeCreo4(5.376f, 1.549f);
        Archive::ReadIterator ri = np.begin();
        p.creature->beginBaselines();
        p.creature->applyBaselines(ClientObject::PI_clientServerNp, ri);
        p.creature->endBaselines();
        p.controller = new PlayerCreatureController(p.creature);
        p.creature->setController(p.controller);
        p.controller->setAuthoritative(true);
        p.creature->addToWorld();
        return p;
    }

    void destroy(Player &p)
    {
        delete p.creature;
        delete p.tmpl;
        p = Player();
    }

    // ---- the messages that leave the controller --------------------------------------------------------------------------------------------------------------------
    struct Sent
    {
        int message = 0;
        uint32_t flags = 0;
        uint32_t counter = 0;
        double time = 0.0;      // the run's time of the frame that sent it
        float z = 0.0f;
    };
    std::vector<Sent> g_sent;
    double g_time = 0.0;

    void capture(const ControllerSendRequest &request, bool)
    {
        Sent s;
        s.message = request.message;
        s.flags = request.flags;
        s.time = g_time;
        if (const MessageQueueDataTransform *t = dynamic_cast<const MessageQueueDataTransform *>(request.data))
        {
            s.counter = t->getSyncStamp();
            s.z = t->getTransform().matrix[2][3];
        }
        g_sent.push_back(s);
    }
    uint32_t syncStamp() { return static_cast<uint32_t>(g_time * 1000.0); }

    struct Phase
    {
        int unreliable = 0;
        int reliable = 0;
        std::vector<double> intervals;   // between consecutive unreliable messages (from the second to the third on)
    };

    struct Result
    {
        Phase idle, moving, stopped, silence;
        double medianInterval = 0.0;
        double minInterval = 0.0;
        double maxInterval = 0.0;
        bool countersConsecutive = true;
        double minSpacing = 1.0e9;      // the shortest time between two consecutive DataTransforms of any kind, over the whole run
        int closePairs = 0;             // consecutive DataTransforms less than 25 ms apart (closer than any frame of the original's 30 frames a second)
    };

    Phase summarize(size_t from, size_t to)
    {
        Phase p;
        const Sent *previous = nullptr;
        for (size_t i = from; i < to; ++i)
        {
            if (g_sent[i].message != 0x71)
                continue;
            if (g_sent[i].flags == 0x23u)
                ++p.reliable;
            else if (g_sent[i].flags == 0x21u)
            {
                ++p.unreliable;
                if (previous && p.unreliable > 2)
                    p.intervals.push_back(g_sent[i].time - previous->time);
                previous = &g_sent[i];
            }
        }
        return p;
    }

    // `dt` seconds a frame for `seconds`; when `move`, the creature moves at the run speed.  The controller's alter time comes from the AlterScheduler, as in
    // the client (ClientWorld::update -> AlterScheduler -> alterSingleObject): the whole milliseconds the scheduler advanced
    // in the frame (it truncates the frame time) * 0.001f.  The v1.0 path: the frame's own milliseconds; the improved path: those of
    // HighFrameRate::stepSchedulerTicks, and no alter / conclude in a frame that brings none (ClientWorld::update does not call the scheduler then)
    void runFor(Player &p, double seconds, float dt, bool move, bool improved)
    {
        const int frames = static_cast<int>(std::ceil(seconds / dt - 1e-9));
        for (int i = 0; i < frames; ++i)
        {
            g_time += dt;
            if (move)
            {
                p.creature->move_p(Vector(0.0f, 0.0f, 5.376f * dt));
                p.controller->slot15(5.376f);
            }
            const int64_t ticks = improved ? HighFrameRate::stepSchedulerTicks(dt) : HighFrameRate::originalSchedulerTicks(dt);
            if (ticks <= 0)
                continue;
            p.controller->alter(HighFrameRate::objectTimeForTicks(ticks));
            p.controller->conclude();
        }
    }

    Result run(float dt, bool improved)
    {
        Result r;
        PlayerCreatureController::resetStaticState();
        HighFrameRate::setActiveForTesting(improved);
        HighFrameRate::resetSchedulerTicks();
        g_time = 0.0;
        g_sent.clear();
        Player p = makePlayer(1004);
        CreatureBuildingExternals::hooks().sendControllerMessage = &capture;
        CreatureBuildingExternals::hooks().getSyncStamp = &syncStamp;
        size_t mark = 0;
        runFor(p, 5.5, dt, false, improved);
        r.idle = summarize(mark, g_sent.size());
        mark = g_sent.size();
        p.controller->slot15(5.376f);
        runFor(p, 7.0, dt, true, improved);
        r.moving = summarize(mark, g_sent.size());
        for (size_t i = mark + 1; i < g_sent.size(); ++i)
            if (g_sent[i].counter != g_sent[i - 1].counter + 1)
                r.countersConsecutive = false;
        mark = g_sent.size();
        p.controller->slot15(0.0f);
        runFor(p, 7.5, dt, false, improved);
        r.stopped = summarize(mark, g_sent.size());
        mark = g_sent.size();
        runFor(p, 12.0, dt, false, improved);
        r.silence = summarize(mark, g_sent.size());
        if (!r.moving.intervals.empty())
        {
            std::vector<double> sorted(r.moving.intervals);
            std::sort(sorted.begin(), sorted.end());
            r.medianInterval = sorted[sorted.size() / 2];
            r.minInterval = sorted.front();
            r.maxInterval = sorted.back();
        }
        const Sent *previousTransform = nullptr;
        for (size_t i = 0; i < g_sent.size(); ++i)
        {
            if (g_sent[i].message != 0x71)
                continue;
            if (previousTransform)
            {
                const double spacing = g_sent[i].time - previousTransform->time;
                if (spacing < r.minSpacing)
                    r.minSpacing = spacing;
                if (spacing < 0.025)
                    ++r.closePairs;
            }
            previousTransform = &g_sent[i];
        }
        destroy(p);
        HighFrameRate::setActiveForTesting(false);
        return r;
    }

    void print(const char *name, double rate, const Result &r)
    {
        std::printf("%-10s %5.0f frames a second: idle %d+%d, moving %d unreliable + %d reliable (interval median %.4f s, %.4f .. %.4f s), after the stop %d+%d, "
                    "then %d+%d; shortest spacing of two transforms %.4f s (%d under 25 ms)\n",
                    name, rate, r.idle.unreliable, r.idle.reliable, r.moving.unreliable, r.moving.reliable, r.medianInterval, r.minInterval, r.maxInterval,
                    r.stopped.unreliable, r.stopped.reliable, r.silence.unreliable, r.silence.reliable, r.minSpacing, r.closePairs);
    }

    // the GameScheduler (60 ticks a second; GameScheduler::alter adds _ftol(frame time * 60) a frame)
    // The real GameScheduler fed as Game::runGameLoopOnce feeds it: on the v1.0 path every frame with its time, on the improved path the frames of the original's
    // pacing (OriginalPacing) only.  The callback: CombatVisualsInstall::setupSpecialMoveEffect's 0.75 s (45 ticks)
    int g_gameCallbacks = 0;
    double g_gameCallbackTime = -1.0;
    void onGameCallback(const void *)
    {
        ++g_gameCallbacks;
        if (g_gameCallbackTime < 0.0)
            g_gameCallbackTime = g_time;
    }

    double runGameScheduler(float frameSeconds, bool improved)
    {
        if (!GameScheduler::isInstalled())
            GameScheduler::install();
        HighFrameRate::setActiveForTesting(improved);
        g_gameCallbacks = 0;
        g_gameCallbackTime = -1.0;
        g_time = 0.0;
        OriginalPacing pacing;
        GameScheduler::addCallback(&onGameCallback, nullptr, 0.75f);
        const float dt = frameSeconds;
        for (int i = 0; i < 400; ++i)
        {
            g_time += dt;
            if (!improved)
                GameScheduler::alter(dt);
            else
            {
                const float originalFrame = pacing.step(dt);
                if (originalFrame > 0.0f)
                    GameScheduler::alter(originalFrame);
            }
        }
        HighFrameRate::setActiveForTesting(false);
        return g_gameCallbackTime;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();

    // what ClientWorld::update hands the real AlterScheduler (HighFrameRate::schedulerTimeForTicks) advances its clock by exactly the ticks it was made for
    {
        // before any object exists (the runs below drive the controller directly, without a scheduler); removed again after the check.  The list heads are
        // Objects with ScheduleData (object_alter_scheduler_test's set up)
        if (!ScheduleData::isInstalled())
            ScheduleData::install();
        AlterScheduler::install();
        bool exact = true;
        const float frameTimes[] = { 0.0004f, 0.0069444f, 1.0f / 120.0f, 0.0166667f, 0.0333340f, 0.25f };
        for (const float frameTime : frameTimes)
            for (int64_t ticks = 1; ticks <= 400; ++ticks)
            {
                const AlterScheduler::ScheduleTime before = AlterScheduler::getCurrentTime();
                AlterScheduler::alter(HighFrameRate::schedulerTimeForTicks(ticks, frameTime));
                if (AlterScheduler::getCurrentTime() - before != static_cast<AlterScheduler::ScheduleTime>(ticks))
                    exact = false;
            }
        CHECK(exact);
        AlterScheduler::remove();
    }

    // the original's frames: the limiter ends a frame at the first counter value at least 1/30 s after the last (a little more than 1/30 s)
    const float originalFrame = 0.0333340f;
    const Result reference = run(originalFrame, false);
    print("original30", 30.0, reference);
    CHECK_EQ(reference.idle.unreliable + reference.idle.reliable, 0);
    CHECK_EQ(reference.moving.reliable, 3);
    // the controller's alter time is the scheduler's whole milliseconds, 0.033 s of a 33.33 ms frame: the 0.2 s timer reaches 0.2 after
    // 7 frames (6 * 0.033 = 0.198), 0.2333 s of real time -- the 4.2 - 4.4 unreliable DataTransforms a second the original sends while walking.
    // Feeding the controller the frame time itself would give 6 frames, 5 a second.
    CHECK(reference.moving.unreliable >= 210 / 7 - 1);                         // one every 7 frames of the 210 of the move (one of them shares the reliable's)
    CHECK(std::fabs(reference.medianInterval - 7.0 * originalFrame) < 1e-6);
    CHECK_EQ(reference.stopped.unreliable, 1);
    CHECK_EQ(reference.stopped.reliable, 1);
    CHECK_EQ(reference.silence.unreliable + reference.silence.reliable, 0);
    CHECK(reference.countersConsecutive);
    // conclude sends at most one DataTransform a frame, so the original's are never closer than its frame; the scenario has the pair the rule
    // makes (a reliable and an unreliable one due together: the second follows a frame later)
    CHECK(reference.minSpacing >= originalFrame - 1e-6);
    CHECK(reference.minSpacing <= originalFrame + 1e-6);
    CHECK_EQ(reference.closePairs, 0);

    const double rates[] = { 60.0, 120.0, 144.0 };
    for (const double rate : rates)
    {
        const float dt = static_cast<float>(1.0 / rate);
        const Result r = run(dt, true);
        print("improved", rate, r);
        CHECK_EQ(r.idle.unreliable + r.idle.reliable, 0);
        CHECK(std::abs(r.moving.unreliable - reference.moving.unreliable) <= 1);
        CHECK_EQ(r.moving.reliable, reference.moving.reliable);
        // the reference's median: 7 frames of the original (of the emulation's 1/30 s + 20 us instead of the reference's 33.334 ms), within the real frame
        CHECK(std::fabs(r.medianInterval - reference.medianInterval) <= 1.0 / rate + 7.0 * (OriginalPacing::kFrameSeconds - originalFrame) + 1e-6);
        // The unreliable intervals are the original's, frame for frame.  Each one is a whole number of the original's frames (within the
        // real frame it ends on), and the sequence of those numbers is the reference's: 7, and 8 then 6 where a reliable message took the timer's frame (if
        // the delayed unreliable message left one real frame later and the timers counted 1/30 s + 20 us a frame instead of the
        // scheduler's 0.033 s, the result would be 0.2 s +- 2 real frames where the original has 0.2333 s)
        CHECK(r.minInterval >= reference.minInterval - 1.0 / rate - 1e-6);
        CHECK(r.maxInterval <= reference.maxInterval + 1.0 / rate + 1e-6);
        CHECK(r.moving.intervals.size() == reference.moving.intervals.size());
        bool sameFrames = r.moving.intervals.size() == reference.moving.intervals.size();
        bool onFrames = true;
        for (size_t i = 0; i < r.moving.intervals.size(); ++i)
        {
            const double frames = std::floor(r.moving.intervals[i] / OriginalPacing::kFrameSeconds + 0.5);
            if (std::fabs(r.moving.intervals[i] - frames * OriginalPacing::kFrameSeconds) > 1.0 / rate + 1e-6)
                onFrames = false;
            if (i < reference.moving.intervals.size() && frames != std::floor(reference.moving.intervals[i] / originalFrame + 0.5))
                sameFrames = false;
        }
        CHECK(onFrames);
        CHECK(sameFrames);
        CHECK_EQ(r.stopped.unreliable, reference.stopped.unreliable);
        CHECK_EQ(r.stopped.reliable, reference.stopped.reliable);
        CHECK_EQ(r.silence.unreliable + r.silence.reliable, 0);
        CHECK(r.countersConsecutive);
        // the same pair is a frame of the original's pacing apart (it ends on a real frame: at least that frame less one real frame), never one real frame
        CHECK(r.minSpacing >= OriginalPacing::kFrameSeconds - 1.0 / rate - 1e-6);
        CHECK_EQ(r.closePairs, 0);
    }

    // the twin: the v1.0 path at 120 -- the controller gets the scheduler's 8 ms of every 8.33 ms frame, so the 0.2 s timer fires every 25 frames (25 * 0.008 =
    // 0.2), 0.2083 s of real time: 4.8 a second where the original sends 4.3
    const Result v1 = run(static_cast<float>(1.0 / 120.0), false);
    print("v1_120", 120.0, v1);
    CHECK(std::fabs(v1.medianInterval - 25.0 / 120.0) < 1e-4);

    // the GameScheduler's 0.75 s callback.  The original at 30 frames a second: 2 ticks a frame, 45 ticks after 23 frames (0.767 s).  The v1.0 path above 60
    // frames a second: _ftol(1/120 * 60) = 0 ticks a frame, the callback never runs.  The improved path: as the original, within a frame of its pacing
    {
        const double original = runGameScheduler(originalFrame, false);
        std::printf("GameScheduler: the 0.75 s callback ran after %.4f s at 30 frames a second (v1.0)\n", original);
        CHECK(std::fabs(original - 23.0 * originalFrame) < 1e-4);
        const double v1At120 = runGameScheduler(1.0f / 120.0f, false);
        std::printf("GameScheduler: v1.0 at 120 frames a second: %s\n", v1At120 < 0.0 ? "the callback never ran (0 ticks a frame)" : "ran");
        CHECK(v1At120 < 0.0);
        const float improvedFrames[] = { 1.0f / 60.0f, 1.0f / 120.0f, 1.0f / 144.0f, 1.0f / 240.0f };
        for (const float frameSeconds : improvedFrames)
        {
            const double at = runGameScheduler(frameSeconds, true);
            std::printf("GameScheduler: improved at %.0f frames a second: the callback ran after %.4f s\n", 1.0 / frameSeconds, at);
            CHECK(at > 0.0 && std::fabs(at - 23.0 * OriginalPacing::kFrameSeconds) <= static_cast<double>(frameSeconds) + 1e-4);
        }
    }


    std::printf("w31_01_transform_timing_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
