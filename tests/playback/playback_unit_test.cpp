// playback_unit_test -- behaviour tests of the clientAnimation playback framework and the clientGame playback action templates.
//
// The expectations follow the behaviour of the original client.  Everything here runs on
// synthetic .pst files written to a temporary loose-file TreeFile.
#include "CrcStrings.h"
#include "ConfigClientAnimation.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GamePlaybackScript.h"
#include "GamePlaybackServices.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PassthroughPlaybackAction.h"
#include "PerThreadData.h"
#include "PlaybackAction.h"
#include "PlaybackActionTemplate.h"
#include "PlaybackScript.h"
#include "PlaybackScriptManager.h"
#include "PlaybackScriptTemplate.h"
#include "PlaybackScriptTemplateList.h"
#include "PlaybackTestSupport.h"
#include "PriorityPlaybackScriptManager.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "SetupClientAnimation.h"
#include "SetupClientGamePlayback.h"
#include "StopActionTemplate.h"
#include "TestHarness.h"
#include "TimerPlaybackAction.h"
#include "TimerPlaybackActionTemplate.h"
#include "Transform.h"
#include "UnreconstructedGameAction.h"
#include "WatcherAction.h"
#include "WatcherActionTemplate.h"

#include "AlignToHardpointActionTemplate.h"
#include "ArcTargetActionTemplate.h"
#include "ChangePostureActionTemplate.h"
#include "ChangeScaleActionTemplate.h"
#include "CloneWeaponActionTemplate.h"
#include "FaceTargetActionTemplate.h"
#include "FireProjectileActionTemplate.h"
#include "FireSetupActionTemplate.h"
#include "FireTurretActionTemplate.h"
#include "GrenadeLobActionTemplate.h"
#include "HardpointTargetActionTemplate.h"
#include "HomingTargetActionTemplate.h"
#include "PlayParticleSystemActionTemplate.h"
#include "PlaySkeletalAnimationActionTemplate.h"
#include "StartTrailsActionTemplate.h"
#include "StopTrailsActionTemplate.h"
#include "TemporaryAttachedObjectActionTemplate.h"
#include "ThrowSwordActionTemplate.h"
#include "UseLightningActionTemplate.h"
#include "WaitForBoltActionTemplate.h"

#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace
{
    // ---- captured Warning / Fatal text ----
    std::vector<std::string> g_reports;
    void sink(int, const char *text) { g_reports.push_back(text); }
    bool reported(const char *needle)
    {
        for (size_t i = 0; i < g_reports.size(); ++i)
            if (g_reports[i].find(needle) != std::string::npos)
                return true;
        return false;
    }

    Tag T(const char *s) { return TAG_STR(s); }

    // ---- test actions ----
    int g_actionLog[64];
    int g_actionLogCount = 0;
    void logEvent(int e) { if (g_actionLogCount < 64) g_actionLog[g_actionLogCount++] = e; }

    class ProbeTemplate : public PlaybackActionTemplate
    {
    public:
        ProbeTemplate() {}
        virtual PlaybackAction *createPlaybackAction() const;
        virtual bool update(float, PlaybackScript &) const { return false; }
        virtual void stop(PlaybackScript &) const { logEvent(900); }
    };

    // stalls for `stallUpdates` updates, optionally for good (hanging), logs everything it is told
    class ProbeAction : public PlaybackAction
    {
    public:
        ProbeAction(const ProbeTemplate &t, int id, int stallUpdates, float maxTime)
            : PlaybackAction(&t), m_id(id), m_stall(stallUpdates), m_maxTime(maxTime), m_updates(0) {}
        virtual ~ProbeAction() { logEvent(-m_id); }
        virtual void notifyActorAdded(PlaybackScript &, int actorIndex) { logEvent(100 * m_id + 10 + actorIndex); }
        virtual void notifyRemovingActor(PlaybackScript &, int actorIndex) { logEvent(100 * m_id + 20 + actorIndex); }
        virtual void cleanup(PlaybackScript &) { logEvent(100 * m_id + 30); }
        virtual bool update(float, PlaybackScript &) { ++m_updates; logEvent(100 * m_id + 40); return m_stall < 0 || m_updates <= m_stall; }
        virtual float getMaxReasonableUpdateTime() const { return m_maxTime; }
        int m_id;
        int m_stall;
        float m_maxTime;
        int m_updates;
    };

    PlaybackAction *ProbeTemplate::createPlaybackAction() const { return nullptr; }

    ProbeTemplate *g_probe = nullptr;

    // ---- synthetic .pst builders ----
    struct ActionSpec { std::string tag; std::vector<uint8_t> info; };

    // action template FORMs built from raw INFO payloads
    void addAction(IffBuilder &b, const char *tag, const char *version, const std::vector<uint8_t> &info)
    {
        b.beginForm(tag);
        b.beginForm(version);
        b.beginChunk("INFO");
        for (size_t i = 0; i < info.size(); ++i)
            b.u8(info[i]);
        b.end();
        b.end();
        b.end();
    }
    std::vector<uint8_t> i16s(std::initializer_list<int> v) { IffBuilder b; for (int x : v) b.i16(x); return b.bytes(); }
    std::vector<uint8_t> bytesOf(const IffBuilder &b) { return b.bytes(); }

    struct Pst
    {
        int version;                 // 1 or 2
        int actors;
        std::vector<int> activity;   // version 2 only
        std::vector<std::pair<std::string, std::string> > strings;
        std::vector<std::pair<std::string, float> > floats;
        std::vector<std::pair<std::string, int> > ints;
        // each thread: a list of raw action FORMs
        std::vector<std::vector<std::vector<uint8_t> > > threads;
    };

    std::vector<uint8_t> buildPst(const Pst &p, const char *pbscVersionOverride = nullptr)
    {
        IffBuilder b;
        b.beginForm("PBSC");
        const char *ver = pbscVersionOverride ? pbscVersionOverride : (p.version == 1 ? "0001" : "0002");
        b.beginForm(ver);
        b.beginChunk("INFO");
        b.i16(p.actors);
        if (p.version == 2)
            for (size_t i = 0; i < p.activity.size(); ++i)
                b.u8(p.activity[i]);
        b.end();
        b.beginForm("VAR ");
        if (!p.strings.empty())
        {
            b.beginChunk("STRN");
            for (size_t i = 0; i < p.strings.size(); ++i) { b.tag(p.strings[i].first.c_str()); b.cstr(p.strings[i].second.c_str()); }
            b.end();
        }
        if (!p.floats.empty())
        {
            b.beginChunk("FLOT");
            for (size_t i = 0; i < p.floats.size(); ++i) { b.tag(p.floats[i].first.c_str()); b.f32(p.floats[i].second); }
            b.end();
        }
        if (!p.ints.empty())
        {
            b.beginChunk("INT ");
            for (size_t i = 0; i < p.ints.size(); ++i) { b.tag(p.ints[i].first.c_str()); b.u32(static_cast<uint32_t>(p.ints[i].second)); }
            b.end();
        }
        b.end();
        b.beginForm("THDS");
        for (size_t t = 0; t < p.threads.size(); ++t)
        {
            b.beginForm("THRD");
            // raw FORM bytes are appended as is (they are complete FORMs)
            for (size_t a = 0; a < p.threads[t].size(); ++a)
            {
                const std::vector<uint8_t> &raw = p.threads[t][a];
                for (size_t i = 0; i < raw.size(); ++i)
                    b.u8(raw[i]);
            }
            b.end();
        }
        b.end();
        b.end();
        b.end();
        return b.bytes();
    }

    std::vector<uint8_t> timerAction(const char *variable)
    {
        IffBuilder b;
        b.beginForm("TIMR"); b.beginForm("0000"); b.beginChunk("INFO"); b.tag(variable); b.end(); b.end(); b.end();
        return b.bytes();
    }
    std::vector<uint8_t> watcherAction()
    {
        IffBuilder b;
        b.beginForm("WATR"); b.beginForm("0000"); b.end(); b.end();
        return b.bytes();
    }
    std::vector<uint8_t> stopAction(int thread, int action)
    {
        IffBuilder b;
        b.beginForm("STOP"); b.beginForm("0000"); b.beginChunk("INFO"); b.i16(thread); b.i16(action); b.end(); b.end(); b.end();
        return b.bytes();
    }
    std::vector<uint8_t> gameAction(const char *tag, const char *version, const std::vector<uint8_t> &info)
    {
        IffBuilder b;
        addAction(b, tag, version, info);
        return b.bytes();
    }

    LooseFileFixture *g_files = nullptr;
    int g_fileCounter = 0;

    // writes the script as playback/<name>.pst and fetches its template (reference +1)
    const PlaybackScriptTemplate *fetchScript(const std::string &name, const std::vector<uint8_t> &bytes)
    {
        const std::string path = "playback/" + name + ".pst";
        g_files->write(path, bytes);
        ConstCharCrcLowerString crcName(path.c_str());
        return PlaybackScriptTemplateList::fetch(crcName);
    }

    // ---- tests ----
    void testTemplateLoading()
    {
        Pst p;
        p.version = 2;
        p.actors = 3;
        p.activity = { 0, 1, 2 };
        p.strings = { { "STR1", "hello" }, { "STR2", "" }, { "STR1", "dup" } };
        p.floats = { { "FLT1", 1.5f }, { "TIME", 0.25f } };
        p.ints = { { "INT1", 7 }, { "NEG1", -3 } };
        p.threads.push_back({ timerAction("TIME"), watcherAction(), stopAction(1, 0) });
        p.threads.push_back({ timerAction("TIME") });
        const PlaybackScriptTemplate *t = fetchScript("load2", buildPst(p));
        CHECK(t != nullptr);
        if (!t)
            return;
        CHECK_EQ(t->getReferenceCount(), 1);
        CHECK_EQ(t->getSupportedActorCount(), 3);
        CHECK_EQ(static_cast<int>(t->getActorActivity(0)), 0);
        CHECK_EQ(static_cast<int>(t->getActorActivity(1)), 1);
        CHECK_EQ(static_cast<int>(t->getActorActivity(2)), 2);
        CHECK_EQ(t->getThreadCount(), 2);
        CHECK_EQ(t->getActionTemplateCount(0), 3);
        CHECK_EQ(t->getActionTemplateCount(1), 1);
        CHECK(dynamic_cast<const TimerPlaybackActionTemplate *>(t->getActionTemplate(0, 0)) != nullptr);
        CHECK(dynamic_cast<const WatcherActionTemplate *>(t->getActionTemplate(0, 1)) != nullptr);
        const StopActionTemplate *stop = dynamic_cast<const StopActionTemplate *>(t->getActionTemplate(0, 2));
        CHECK(stop != nullptr);
        if (stop)
        {
            CHECK_EQ(stop->getThreadIndex(), 1);
            CHECK_EQ(stop->getActionIndex(), 0);
        }
        // every loaded action template holds exactly the reference taken by the script template (`++template->refCount`)
        CHECK_EQ(t->getActionTemplate(0, 0)->getReferenceCount(), 1);
        // variables: the first value of a duplicated tag wins
        CHECK_EQ(static_cast<int>(t->getInitialStringVariables().size()), 2);
        CHECK(t->getInitialStringVariables().find(T("STR1"))->second == "hello");
        CHECK(t->getInitialStringVariables().find(T("STR2"))->second == "");
        CHECK_EQ(static_cast<int>(t->getInitialFloatVariables().size()), 2);
        CHECK(t->getInitialFloatVariables().find(T("FLT1"))->second == 1.5f);
        CHECK(t->getInitialIntVariables().find(T("NEG1"))->second == -3);

        // a second fetch returns the cached template with one more reference
        ConstCharCrcLowerString crcName("playback/load2.pst");
        const PlaybackScriptTemplate *again = PlaybackScriptTemplateList::fetch(crcName);
        CHECK(again == t);
        CHECK_EQ(t->getReferenceCount(), 2);
        CHECK_EQ(PlaybackScriptTemplateList::getTemplateCount(), 1);
        // the file name is matched case-insensitively through the CrcLowerString name
        CrcLowerString upper("PLAYBACK/Load2.PST");
        CHECK(PlaybackScriptTemplateList::fetch(upper) == t);
        t->release();
        t->release();
        CHECK_EQ(t->getReferenceCount(), 1);
        t->release();      // reference count < 1 -> stopTracking + destroy
        CHECK_EQ(PlaybackScriptTemplateList::getTemplateCount(), 0);

        // version 0001: every actor is AA_activeAlways, INFO has no activity bytes
        Pst q;
        q.version = 1;
        q.actors = 2;
        q.threads.push_back({ timerAction("TIME") });
        const PlaybackScriptTemplate *t1 = fetchScript("load1", buildPst(q));
        CHECK(t1 != nullptr);
        if (t1)
        {
            CHECK_EQ(t1->getSupportedActorCount(), 2);
            CHECK_EQ(static_cast<int>(t1->getActorActivity(0)), 1);
            CHECK_EQ(static_cast<int>(t1->getActorActivity(1)), 1);
            CHECK(t1->getInitialStringVariables().empty() && t1->getInitialFloatVariables().empty() && t1->getInitialIntVariables().empty());
            t1->release();
        }

        // a missing file: Warning + null
        g_reports.clear();
        ConstCharCrcLowerString missing("playback/doesnotexist.pst");
        CHECK(PlaybackScriptTemplateList::fetch(missing) == nullptr);
        CHECK(reported("specified PlaybackScriptTemplate file [playback/doesnotexist.pst] does not exist"));

        // an unknown action tag is a Fatal "unknown action template type [XXXX]"
        Pst bad;
        bad.version = 2;
        bad.actors = 1;
        bad.activity = { 1 };
        bad.threads.push_back({ gameAction("QQQQ", "0000", i16s({ 0 })) });
        g_files->write("playback/bad.pst", buildPst(bad));
        FoundationDebug::setThrowOnFatal(true);
        bool threw = false;
        try
        {
            ConstCharCrcLowerString name("playback/bad.pst");
            PlaybackScriptTemplateList::fetch(name);
        }
        catch (const FatalException &e)
        {
            threw = std::string(e.what()).find("unknown action template type [QQQQ]") != std::string::npos;
        }
        FoundationDebug::setThrowOnFatal(false);
        CHECK(threw);

        // an unsupported PBSC version is silently ignored by the retail constructor: an empty template results
        Pst odd;
        odd.version = 2;
        odd.actors = 1;
        odd.activity = { 1 };
        const PlaybackScriptTemplate *t9 = fetchScript("version9", buildPst(odd, "0009"));
        CHECK(t9 != nullptr);
        if (t9)
        {
            CHECK_EQ(t9->getThreadCount(), 0);
            CHECK_EQ(t9->getSupportedActorCount(), 0);
            t9->release();
        }
    }

    void testActionTemplateRegistration()
    {
        // registering an existing tag keeps the first function; deregistering erases it
        const int before = PlaybackScriptTemplate::getRegisteredActionTemplateCount();
        PlaybackScriptTemplate::registerActionTemplate(T("TST1"), &WatcherActionTemplate::create);
        PlaybackScriptTemplate::registerActionTemplate(T("TST1"), &StopActionTemplate::create);
        CHECK_EQ(PlaybackScriptTemplate::getRegisteredActionTemplateCount(), before + 1);
        CHECK(PlaybackScriptTemplate::isActionTemplateRegistered(T("TST1")));
        PlaybackScriptTemplate::deregisterActionTemplate(T("TST1"));
        PlaybackScriptTemplate::deregisterActionTemplate(T("TST1"));
        CHECK(!PlaybackScriptTemplate::isActionTemplateRegistered(T("TST1")));
        CHECK_EQ(PlaybackScriptTemplate::getRegisteredActionTemplateCount(), before);
        // the installed set: framework (STOP TIMR WATR) + the 20 game action tags
        const char *tags[] = { "STOP", "TIMR", "WATR", "ULAT", "THSW", "TOAT", "TSTP", "TSTR", "PSKA", "PPRT", "HTAT", "HPTA", "GRLB", "FTAT",
                               "FIPR", "WFBO", "FISU", "FACE", "CWAT", "SCAL", "CPSA", "ATAT", "ALHP" };
        for (size_t i = 0; i < sizeof(tags) / sizeof(tags[0]); ++i)
            CHECK(PlaybackScriptTemplate::isActionTemplateRegistered(T(tags[i])));
    }

    PlaybackScript *makeScript(const PlaybackScriptTemplate *t, int priority, const std::vector<Object *> &actors)
    {
        return t->createPlaybackScript(priority, actors);
    }

    void testScriptVariables()
    {
        Pst p;
        p.version = 2;
        p.actors = 2;
        p.activity = { 1, 2 };
        p.strings = { { "STR1", "a" } };
        p.floats = { { "FLT1", 2.0f } };
        p.ints = { { "INT1", 5 }, { "AEPS", -1 } };
        p.threads.push_back({ timerAction("FLT1") });
        const PlaybackScriptTemplate *t = fetchScript("vars", buildPst(p));
        CHECK(t != nullptr);
        if (!t)
            return;
        Object a, b;
        std::vector<Object *> actors;
        actors.push_back(&a);
        actors.push_back(&b);
        PlaybackScript *s = makeScript(t, 7, actors);
        CHECK(s != nullptr);
        CHECK_EQ(s->getPriority(), 7);
        CHECK_EQ(s->getSupportedActorCount(), 2);
        CHECK(s->getActor(0) == &a && s->getActor(1) == &b);
        CHECK(s->getActor(-1) == nullptr && s->getActor(2) == nullptr);      // silent null outside the vector
        CHECK_EQ(t->getReferenceCount(), 2);                                   // the script holds a reference

        std::string str;
        CHECK(s->getStringVariable(T("STR1"), str) && str == "a");
        CHECK(s->setStringVariable(T("STR1"), "changed") && s->getStringVariable(T("STR1"), str) && str == "changed");
        g_reports.clear();
        CHECK(!s->setStringVariable(T("NOPE"), "x"));            // unknown variable: false; the warning needs logUndefinedVariableAccess
        CHECK(g_reports.empty());
        PlaybackScript::setLogUndefinedVariableAccess(true);
        CHECK(!s->setStringVariable(T("NOPE"), "x"));
        CHECK(reported("caller tried to set unknown string variable [NOPE] on PlaybackScript from [playback/vars.pst]"));
        g_reports.clear();
        CHECK(!s->getStringVariable(T("NOPE"), str));
        CHECK(reported("caller tried to get unknown string variable [NOPE]"));
        g_reports.clear();
        float f = 0;
        CHECK(!s->getFloatVariable(T("NOPE"), f));
        CHECK(reported("caller tried to get unknown float variable [NOPE]"));
        CHECK(!s->setFloatVariable(T("NOPE"), 1.0f));
        CHECK(reported("caller tried to set unknown float variable [NOPE]"));
        int iv = 0;
        CHECK(!s->getIntVariable(T("NOPE"), iv));
        CHECK(reported("caller tried to get unknown int variable [NOPE]"));
        CHECK(!s->setIntVariable(T("NOPE"), 1));
        CHECK(reported("caller tried to set unknown int variable [NOPE]"));
        PlaybackScript::setLogUndefinedVariableAccess(false);

        CHECK(s->getFloatVariable(T("FLT1"), f) && f == 2.0f);
        CHECK(s->setFloatVariable(T("FLT1"), -4.5f) && s->getFloatVariable(T("FLT1"), f) && f == -4.5f);
        CHECK(s->getIntVariable(T("INT1"), iv) && iv == 5);
        CHECK(!s->setIntVariable(T("NEW1"), 9));                              // not created without allowCreate
        CHECK(s->setIntVariable(T("NEW1"), 9, true) && s->getIntVariable(T("NEW1"), iv) && iv == 9);
        CHECK(s->setIntVariable(T("NEW1"), 10) && s->getIntVariable(T("NEW1"), iv) && iv == 10);
        // the template's defaults are unaffected by the script's changes
        CHECK(t->getInitialIntVariables().find(T("INT1"))->second == 5);
        CHECK(t->getInitialIntVariables().find(T("NEW1")) == t->getInitialIntVariables().end());

        // isActorActive: actor 0 is AA_activeAlways, actor 1 AA_activeIfPostureChange -> int variable "DEPS" >= 0 required
        CHECK(s->isActorActive(0));
        CHECK(!s->isActorActive(1));                                          // no DEPS variable
        CHECK(s->setIntVariable(T("DEPS"), 0, true));
        CHECK(s->isActorActive(1));
        CHECK(s->setIntVariable(T("DEPS"), -1));
        CHECK(!s->isActorActive(1));
        CHECK_EQ(static_cast<int>(s->getActorActivity(1)), 2);

        // object variables hold watchers
        Object *extra = new Object();
        s->setObjectVariable(T("OBJ1"), nullptr);                             // null is ignored
        CHECK(s->getObjectVariable(T("OBJ1")) == nullptr);
        s->setObjectVariable(T("OBJ1"), extra);
        CHECK(s->getObjectVariable(T("OBJ1")) == extra);
        s->setObjectVariable(T("OBJ1"), &a);
        CHECK(s->getObjectVariable(T("OBJ1")) == &a);
        s->setObjectVariable(T("OBJ2"), extra);
        delete extra;                                                         // the watcher nulls
        CHECK(s->getObjectVariable(T("OBJ2")) == nullptr);
        CHECK(s->getObjectVariable(T("OBJ1")) == &a);

        // destroying an actor clears its slot (watcher) and the script keeps running
        Object *temp = new Object();
        std::vector<Object *> two;
        two.push_back(temp);
        two.push_back(&b);
        PlaybackScript *s2 = makeScript(t, 1, two);
        CHECK(s2->getActor(0) == temp);
        delete temp;
        CHECK(s2->getActor(0) == nullptr && s2->getActor(1) == &b);
        CHECK(!s2->isActorActive(0));
        delete s2;
        delete s;
        CHECK_EQ(t->getReferenceCount(), 1);
        t->release();
    }

    void testThreadsAndUpdate()
    {
        Pst p;
        p.version = 2;
        p.actors = 1;
        p.activity = { 1 };
        p.floats = { { "TIME", 1.0f }, { "ZERO", 0.0f }, { "NEG1", -1.0f } };
        p.threads.push_back({ timerAction("TIME"), timerAction("ZERO") });    // thread 0: 1 s wait then an instant timer
        p.threads.push_back({ timerAction("NEG1") });                         // thread 1: a negative duration ends at once
        p.threads.push_back({ timerAction("MISS") });                         // thread 2: unknown variable ends at once
        const PlaybackScriptTemplate *t = fetchScript("timers", buildPst(p));
        CHECK(t != nullptr);
        if (!t)
            return;
        Object a;
        std::vector<Object *> actors(1, &a);
        PlaybackScript *s = makeScript(t, 0, actors);
        CHECK_EQ(s->getThreadCount(), 3);
        CHECK_EQ(s->getActionCount(0), 2);
        CHECK_EQ(s->getActionCount(1), 1);
        CHECK(dynamic_cast<TimerPlaybackAction *>(s->getAction(0, 0)) != nullptr);
        // 0.25 s steps: the 1 s timer (thread 0) keeps the script alive for 4 updates
        CHECK(s->update(0.25f));       // 0.25 < 1
        CHECK(s->update(0.25f));       // 0.5
        CHECK(s->update(0.25f));       // 0.75
        CHECK(s->update(0.25f) == false);   // accumulated 1.0 is not < 1.0: action ends; ZERO timer (total 0, accumulated 0.25 > 0) ends too -> no active thread
        delete s;

        // the Timer reads its duration once: later variable changes are ignored
        PlaybackScript *s2 = makeScript(t, 0, actors);
        CHECK(s2->update(0.5f));
        CHECK(s2->setFloatVariable(T("TIME"), 100.0f));
        CHECK(s2->update(0.25f));
        CHECK(s2->update(0.25f) == false);
        delete s2;

        // abort: update returns false from then on
        PlaybackScript *s3 = makeScript(t, 0, actors);
        CHECK(!s3->hasBeenAborted());
        s3->abortPlayback();
        CHECK(s3->hasBeenAborted());
        CHECK(!s3->update(0.1f));
        delete s3;
        t->release();
    }

    // Builds a script whose actions are ProbeActions (not loadable from a file) through addThread/addAction.
    void testProbeActions()
    {
        Pst p;
        p.version = 2;
        p.actors = 2;
        p.activity = { 1, 1 };
        const PlaybackScriptTemplate *t = fetchScript("empty2", buildPst(p));
        CHECK(t != nullptr);
        if (!t)
            return;
        Object a, b;
        std::vector<Object *> actors;
        actors.push_back(&a);
        actors.push_back(&b);
        g_actionLogCount = 0;
        PlaybackScript *s = makeScript(t, 3, actors);
        CHECK_EQ(s->getThreadCount(), 0);
        const int th = s->addThread();
        CHECK_EQ(th, 0);
        CHECK_EQ(s->addThread(), 1);
        ProbeAction *a1 = new ProbeAction(*g_probe, 1, 1, 5.0f);       // stalls one update
        ProbeAction *a2 = new ProbeAction(*g_probe, 2, 0, 5.0f);       // finishes at once
        s->addAction(0, a1);                                           // notifyActorAdded for every present actor
        s->addAction(0, a2);
        CHECK_EQ(s->getActionCount(0), 2);
        CHECK(s->getAction(0, 1) == a2);
        CHECK(g_actionLogCount == 4 && g_actionLog[0] == 110 && g_actionLog[1] == 111 && g_actionLog[2] == 210 && g_actionLog[3] == 211);
        // update 1: a1 stalls the thread, a2 is not touched
        g_actionLogCount = 0;
        CHECK(s->update(0.1f));
        CHECK(g_actionLogCount == 1 && g_actionLog[0] == 140);
        // update 2: a1 finishes (second call returns false), a2 runs and finishes -> nothing active
        g_actionLogCount = 0;
        CHECK(!s->update(0.1f));
        CHECK(g_actionLogCount == 2 && g_actionLog[0] == 140 && g_actionLog[1] == 240);
        // destruction: cleanup on every action, then notifyRemovingActor per present actor, then the actions are deleted (-id)
        g_actionLogCount = 0;
        delete s;
        const int expected[] = { 130, 230, 120, 220, 121, 221, -1, -2 };
        CHECK_EQ(g_actionLogCount, 8);
        for (int i = 0; i < 8 && i < g_actionLogCount; ++i)
            CHECK_EQ(g_actionLog[i], expected[i]);

        // a hanging action: stalls forever; after accumulating more than getMaxReasonableUpdateTime the thread moves on
        PlaybackScript *s2 = makeScript(t, 3, actors);
        s2->addThread();
        s2->addAction(0, new ProbeAction(*g_probe, 5, -1, 1.0f));      // never finishes, max 1 second
        s2->addAction(0, new ProbeAction(*g_probe, 6, 1, 5.0f));       // stalls once
        g_actionLogCount = 0;
        CHECK(s2->update(0.5f));       // 0.5 <= 1.0
        CHECK(s2->update(0.5f));       // 1.0 <= 1.0 (the compare is "<=")
        CHECK(s2->update(0.5f));       // 1.5 > 1.0: the hanging action is skipped; action 6 runs (stalls)
        CHECK(g_actionLogCount == 4 && g_actionLog[0] == 540 && g_actionLog[1] == 540 && g_actionLog[2] == 540 && g_actionLog[3] == 640);
        CHECK(!s2->update(0.1f));      // action 6 finishes
        delete s2;

        // stopAction: the action's stop is called and the thread index moves past it
        PlaybackScript *s3 = makeScript(t, 3, actors);
        s3->addThread();
        s3->addAction(0, new ProbeAction(*g_probe, 7, -1, 5.0f));
        s3->addAction(0, new ProbeAction(*g_probe, 8, 0, 5.0f));
        g_actionLogCount = 0;
        CHECK(s3->update(0.1f));       // 7 stalls
        s3->stopAction(0, 0);          // not past it yet -> stop (PlaybackAction::stop -> template stop = event 900), index becomes 1
        CHECK(g_actionLog[g_actionLogCount - 1] == 900);
        const int logged = g_actionLogCount;
        s3->stopAction(0, 0);          // already past it: ignored
        CHECK_EQ(g_actionLogCount, logged);
        CHECK(!s3->update(0.1f));      // action 8 finishes
        delete s3;
        t->release();
    }

    void testFrameworkActions()
    {
        // StopActionTemplate: stops the action at (thread, action) and reports "finished" immediately; WatcherAction stalls while its object is alive
        Pst p;
        p.version = 2;
        p.actors = 1;
        p.activity = { 1 };
        p.floats = { { "TIME", 100.0f } };
        p.threads.push_back({ timerAction("TIME") });                          // thread 0: long timer
        p.threads.push_back({ stopAction(0, 0) });                              // thread 1: stops it
        const PlaybackScriptTemplate *t = fetchScript("stopper", buildPst(p));
        CHECK(t != nullptr);
        if (!t)
            return;
        Object a;
        std::vector<Object *> actors(1, &a);
        PlaybackScript *s = makeScript(t, 0, actors);
        // update: thread 0 starts the timer and stalls (counted active), then thread 1's Stop action stops it: thread 0's index moves past the timer
        CHECK(s->update(0.1f));
        CHECK(!s->update(0.1f));       // nothing left to run
        delete s;
        t->release();

        // the Watcher action stalls its thread while the watched object lives
        Pst w;
        w.version = 2;
        w.actors = 1;
        w.activity = { 1 };
        w.threads.push_back({ watcherAction() });
        const PlaybackScriptTemplate *tw = fetchScript("watcher", buildPst(w));
        CHECK(tw != nullptr);
        if (!tw)
            return;
        PlaybackScript *sw = makeScript(tw, 0, actors);
        WatcherAction *wa = dynamic_cast<WatcherAction *>(sw->getAction(0, 0));
        CHECK(wa != nullptr);
        if (wa)
        {
            CHECK(!sw->update(0.1f));                  // no watched object yet: not stalling
            Object *watched = new Object();
            wa->setWatcherObject(watched);
            CHECK(wa->getWatcherObject() == watched);
            PlaybackScript *sw2 = makeScript(tw, 0, actors);
            WatcherAction *wa2 = dynamic_cast<WatcherAction *>(sw2->getAction(0, 0));
            wa2->setWatcherObject(watched);
            CHECK(sw2->update(0.1f));                   // alive: stalls
            CHECK(sw2->update(0.1f));
            delete watched;
            CHECK(!sw2->update(0.1f));                  // gone: the thread continues and the script ends
            delete sw2;
        }
        delete sw;
        tw->release();
    }

    void testManager()
    {
        Pst p;
        p.version = 2;
        p.actors = 2;
        p.activity = { 1, 1 };
        p.floats = { { "TIME", 0.3f } };
        p.threads.push_back({ timerAction("TIME") });
        const PlaybackScriptTemplate *t = fetchScript("manager", buildPst(p));
        CHECK(t != nullptr);
        if (!t)
            return;
        Object a, b, c;
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 0);
        std::vector<Object *> ab;
        ab.push_back(&a);
        ab.push_back(&b);
        std::vector<Object *> bc;
        bc.push_back(&b);
        bc.push_back(&c);
        PlaybackScript *s1 = makeScript(t, 1, ab);
        PlaybackScript *s2 = makeScript(t, 1, bc);
        PlaybackScriptManager::addPlaybackScript(s1);
        PlaybackScriptManager::addPlaybackScript(s2);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 2);
        CHECK(PlaybackScriptManager::getPlaybackScript(1) == s2);
        PlaybackScriptManager::ConstPlaybackScriptVector found;
        PlaybackScriptManager::getPlaybackScriptsForActor(&b, found);
        CHECK_EQ(static_cast<int>(found.size()), 2);
        found.clear();
        PlaybackScriptManager::getPlaybackScriptsForActor(&a, found);
        CHECK(found.size() == 1 && found[0] == s1);
        CHECK(PlaybackScriptManager::getPlaybackScriptForActorAtIndex(1, &b) == s1);
        CHECK(PlaybackScriptManager::getPlaybackScriptForActorAtIndex(0, &b) == s2);
        CHECK(PlaybackScriptManager::getPlaybackScriptForActorAtIndex(0, &c) == nullptr);
        g_reports.clear();
        PlaybackScriptManager::getPlaybackScriptsForActor(nullptr, found);
        CHECK(reported("object arg is NULL."));
        CHECK(PlaybackScriptManager::getPlaybackScriptForActorAtIndex(-1, &a) == nullptr);
        CHECK(reported("actorIndex arg [-1] out of valid range."));

        // update: the 0.3 s timer ends in the second 0.2 s step; ended scripts are removed and deleted
        PlaybackScriptManager::update(0.2f);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 2);
        CHECK(!PlaybackScriptManager::isUpdating());
        PlaybackScriptManager::update(0.2f);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 0);
        CHECK_EQ(t->getReferenceCount(), 1);       // both scripts released their references when they were deleted

        // kill: deletes and unlists; an unmanaged script only warns
        PlaybackScript *s3 = makeScript(t, 1, ab);
        PlaybackScriptManager::addPlaybackScript(s3);
        PlaybackScriptManager::killPlaybackScript(s3);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 0);
        PlaybackScript *s4 = makeScript(t, 1, ab);
        g_reports.clear();
        PlaybackScriptManager::killPlaybackScript(s4);
        CHECK(reported("is not managed, ignoring request."));
        delete s4;

        // cleanup: deletes everything that is still managed
        PlaybackScriptManager::addPlaybackScript(makeScript(t, 1, ab));
        PlaybackScriptManager::addPlaybackScript(makeScript(t, 1, bc));
        CHECK_EQ(t->getReferenceCount(), 3);
        PlaybackScriptManager::cleanup();
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 0);
        CHECK_EQ(t->getReferenceCount(), 1);
        t->release();
    }

    void testPriorityManager()
    {
        // actor 0 is AA_activeAlways, actor 1 AA_notActive
        Pst p;
        p.version = 2;
        p.actors = 2;
        p.activity = { 1, 0 };
        p.floats = { { "TIME", 100.0f } };
        p.threads.push_back({ timerAction("TIME") });
        const PlaybackScriptTemplate *t = fetchScript("priority", buildPst(p));
        CHECK(t != nullptr);
        if (!t)
            return;
        Object a, b, c;
        std::vector<Object *> ab, ac, cb;
        ab.push_back(&a); ab.push_back(&b);
        ac.push_back(&a); ac.push_back(&c);
        cb.push_back(&c); cb.push_back(&b);

        // no conflict: accepted
        PlaybackScript *low = makeScript(t, 1, ab);
        CHECK(PriorityPlaybackScriptManager::submitPlaybackScript(low, false));
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 1);
        // a script that only shares the INACTIVE actor with the running one does not conflict
        PlaybackScript *sharesB = makeScript(t, 0, cb);
        CHECK(PriorityPlaybackScriptManager::submitPlaybackScript(sharesB, false));
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 2);
        // lower priority on the same active actor: rejected and deleted
        PlaybackScript *lower = makeScript(t, 0, ac);
        CHECK(!PriorityPlaybackScriptManager::submitPlaybackScript(lower, false));
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 2);
        CHECK_EQ(t->getReferenceCount(), 3);       // `lower` was deleted
        // higher priority: the conflicting script is killed and the new one plays
        PlaybackScript *high = makeScript(t, 5, ac);
        CHECK(PriorityPlaybackScriptManager::submitPlaybackScript(high, false));
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 2);
        CHECK(PlaybackScriptManager::getPlaybackScript(1) == high);
        // equal priority: a coin flip with Random::random() % 101 > 50 -> reject (0x32 < rand % 0x65)
        int accepted = 0, rejected = 0;
        for (int i = 0; i < 60; ++i)
        {
            Random::setSeed(1000 + static_cast<uint32_t>(i));
            RandomGenerator predictor(1000 + static_cast<uint32_t>(i));        // the same stream: first draw decides
            const int draw = predictor.random();
            const bool expectReject = (draw % 0x65) > 0x32;
            PlaybackScript *same = makeScript(t, 5, ac);
            const bool ok = PriorityPlaybackScriptManager::submitPlaybackScript(same, false);
            CHECK_EQ(ok, !expectReject);
            ok ? ++accepted : ++rejected;
        }
        CHECK(accepted > 5 && rejected > 5);
        // combat trumping disabled: everything is added
        ConfigClientAnimation::setDisableCombatTrumping(true);
        const int count = PlaybackScriptManager::getPlaybackScriptCount();
        CHECK(PriorityPlaybackScriptManager::submitPlaybackScript(makeScript(t, 0, ac), false));
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), count + 1);
        ConfigClientAnimation::setDisableCombatTrumping(false);
        // alwaysPlay: added without any checks; null is rejected
        CHECK(PriorityPlaybackScriptManager::submitPlaybackScript(makeScript(t, 0, ac), true));
        g_reports.clear();
        CHECK(!PriorityPlaybackScriptManager::submitPlaybackScript(nullptr, false));
        CHECK(reported("playbackScript is NULL, ignoring."));
        PlaybackScriptManager::cleanup();
        t->release();
    }

    // ---- game action templates: each class gets a synthetic INFO payload per version ----
    struct Info
    {
        IffBuilder b;
        Info &i16(int v) { b.i16(v); return *this; }
        Info &u32(const char *t) { b.tag(t); return *this; }
        Info &u8(int v) { b.u8(static_cast<unsigned>(v)); return *this; }
        std::vector<uint8_t> done() const { return b.bytes(); }
    };

    // a template loaded from a one-action script
    template <class T> const T *loadSingle(const std::string &name, const std::vector<uint8_t> &action, const PlaybackScriptTemplate **scriptOut)
    {
        Pst p;
        p.version = 2;
        p.actors = 2;
        p.activity = { 1, 1 };
        p.threads.push_back({ action });
        const PlaybackScriptTemplate *s = fetchScript(name, buildPst(p));
        *scriptOut = s;
        if (!s || s->getThreadCount() != 1 || s->getActionTemplateCount(0) != 1)
            return nullptr;
        return dynamic_cast<const T *>(s->getActionTemplate(0, 0));
    }

    void testGameTemplateLoaders()
    {
        const PlaybackScriptTemplate *s = nullptr;
        // UseLightning: 0000 (no appearance / beam), 0001 (appearance), 0002 (beam) -- pre-CU offsets
        {
            Info i;
            i.i16(3).i16(4).u32("HP00").u32("HP01").u32("LEVL").u32("TTIM").u32("GROW").u32("DEAD").u32("BSND").u32("LSND").u32("ESND");
            const UseLightningActionTemplate *u = loadSingle<UseLightningActionTemplate>("ulat0", gameAction("ULAT", "0000", i.done()), &s);
            CHECK(u != nullptr);
            if (u)
            {
                CHECK_EQ(u->getAttackerActorIndex(), 3);
                CHECK_EQ(u->getDefenderActorIndex(), 4);
                CHECK(u->getHardpointVariableTag(0) == T("HP00") && u->getHardpointVariableTag(1) == T("HP01"));
                CHECK(u->getLevelVariableTag() == T("LEVL") && u->getEndSoundVariableTag() == T("ESND"));
                CHECK(u->getAppearanceTemplateVariableTag() == T("NONE"));             // not in 0000
                CHECK(u->getBeamRotationRadiusVariableTag() == T("NONE") && u->getBeamDpsRotationRateVariableTag() == T("NONE"));
            }
            s->release();
            Info j;
            j.i16(1).i16(2).u32("APPR").u32("HP00").u32("HP01").u32("LEVL").u32("TTIM").u32("GROW").u32("DEAD").u32("BSND").u32("LSND").u32("ESND").u32("BRAD").u32("BRAT");
            u = loadSingle<UseLightningActionTemplate>("ulat2", gameAction("ULAT", "0002", j.done()), &s);
            CHECK(u != nullptr);
            if (u)
            {
                CHECK(u->getAppearanceTemplateVariableTag() == T("APPR"));
                CHECK(u->getBeamRotationRadiusVariableTag() == T("BRAD") && u->getBeamDpsRotationRateVariableTag() == T("BRAT"));
                CHECK(u->getHardpointVariableTag(1) == T("HP01"));
            }
            s->release();
        }
        // ---- PlaySkeletalAnimation: optional PSTR / FTRK chunks
        {
            IffBuilder b;
            b.beginForm("PSKA"); b.beginForm("0002");
            b.beginChunk("INFO"); b.i16(1).u32(0x414e494d); b.u8(1); b.end();
            b.beginChunk("PSTR"); b.tag("POST"); b.end();
            b.beginChunk("FTRK"); b.i16(1); b.end();
            b.end(); b.end();
            const PlaySkeletalAnimationActionTemplate *k = loadSingle<PlaySkeletalAnimationActionTemplate>("pska2", b.bytes(), &s);
            CHECK(k != nullptr);
            if (k)
            {
                CHECK_EQ(k->getActorIndex(), 1);
                CHECK(k->getActionNameVariable() == 0x414e494d);
                CHECK(k->getPostureChangeEnabled() && k->getPostureVariable() == T("POST"));
                CHECK(k->getFaceTrackingEnabled() && k->getFaceTrackTargetActorIndex() == 1);
                CHECK(k->getStopAnimationOnAbort());
            }
            s->release();
            IffBuilder c;
            c.beginForm("PSKA"); c.beginForm("0000");
            c.beginChunk("INFO"); c.i16(2).u32(0x414e494d).i16(99); c.end();
            c.end(); c.end();
            k = loadSingle<PlaySkeletalAnimationActionTemplate>("pska0", c.bytes(), &s);
            CHECK(k != nullptr);
            if (k)
            {
                CHECK_EQ(k->getActorIndex(), 2);
                CHECK(!k->getPostureChangeEnabled() && k->getPostureVariable() == T("NONE"));
                CHECK(!k->getFaceTrackingEnabled() && k->getFaceTrackTargetActorIndex() == -1);
                CHECK(!k->getStopAnimationOnAbort());
            }
            s->release();
        }
        // ---- GrenadeLob: 0000 sets constants, 0001 reads them
        {
            Info i;
            i.i16(0).i16(1).u32("HARD").u32("GRAV").u32("AIRT").u32("SITT").u32("HITV");
            const GrenadeLobActionTemplate *g = loadSingle<GrenadeLobActionTemplate>("grlb0", gameAction("GRLB", "0000", i.done()), &s);
            CHECK(g != nullptr);
            if (g)
            {
                CHECK_EQ(g->getThrowAnimationThreadIndex(), 0);
                CHECK_EQ(g->getThrowAnimationActionIndex(), 2);
                CHECK(g->getThrowAnimationMessageNameVariable() == T("AMSG"));
                CHECK(g->getIsHitVariable() == T("HITV"));
            }
            s->release();
            Info j;
            j.i16(0).i16(1).u32("HARD").u32("GRAV").u32("AIRT").u32("SITT").u32("HITV").i16(5).i16(6).u32("MSGN");
            g = loadSingle<GrenadeLobActionTemplate>("grlb1", gameAction("GRLB", "0001", j.done()), &s);
            CHECK(g != nullptr && g->getThrowAnimationThreadIndex() == 5 && g->getThrowAnimationActionIndex() == 6 && g->getThrowAnimationMessageNameVariable() == T("MSGN"));
            s->release();
        }
        // FireProjectile: the load derives targetMode: hit && target < 0 -> animation target, no track
        {
            Info i;
            i.i16(0).u32("HARD").u32("PNAM").u32("PVEL").i16(-1).u8(1).i16(2).i16(3);
            const FireProjectileActionTemplate *f = loadSingle<FireProjectileActionTemplate>("fipr", gameAction("FIPR", "0000", i.done()), &s);
            CHECK(f != nullptr);
            if (f)
            {
                CHECK(f->getHitSuccessful() && f->getTargetActorIndex() == -1);
                CHECK_EQ(f->getTargetMode(), static_cast<int>(FireProjectileActionTemplate::TM_animationTargetNoTrack));
                CHECK_EQ(f->getWatcherActionIndex(), 2);
                CHECK_EQ(f->getWatcherActionThread(), 3);
                CHECK_EQ(f->getMuzzleIndex(), 0);
                CHECK(!f->getUseEmitterTargetAsTargetActor());
            }
            s->release();
            Info j;
            j.i16(0).u32("HARD").u32("PNAM").u32("PVEL").i16(1).u8(1).i16(-1).i16(-1);
            f = loadSingle<FireProjectileActionTemplate>("fipr2", gameAction("FIPR", "0000", j.done()), &s);
            CHECK(f != nullptr && f->getTargetMode() == static_cast<int>(FireProjectileActionTemplate::TM_normal));
            s->release();
            // the programmatic constructor
            FireProjectileActionTemplate direct(true, 1, 4, T("PNAM"), T("PVEL"), 2, 7, 8, 3, true);
            CHECK(direct.getEmittingActorIndex() == 1 && direct.getMuzzleIndex() == 4 && direct.getTargetActorIndex() == 2);
            CHECK(direct.getWatcherActionIndex() == 7 && direct.getWatcherActionThread() == 8 && direct.getTargetMode() == 3);
            CHECK(direct.getHardpointNameVariable() == T("NONE") && direct.getUseEmitterTargetAsTargetActor());
            // the other programmatic constructors used by FireSetupActionTemplate::update
            PlaySkeletalAnimationActionTemplate anim(1, T("DHAC"), true, T("DEPS"));
            CHECK(anim.getActorIndex() == 1 && anim.getActionNameVariable() == T("DHAC") && anim.getPostureChangeEnabled() && anim.getPostureVariable() == T("DEPS"));
            CHECK(!anim.getFaceTrackingEnabled() && anim.getFaceTrackTargetActorIndex() == -1 && !anim.getStopAnimationOnAbort());
            WaitForBoltActionTemplate wait(0, 1, false);
            CHECK(wait.getAttackerActorIndex() == 0 && wait.getDefenderActorIndex() == 1 && !wait.getSubtractInitialWait());
        }
        // ---- WaitForBolt only knows version 0002 and Fatals on anything else
        {
            Info i;
            i.i16(1).i16(0);
            const WaitForBoltActionTemplate *w = loadSingle<WaitForBoltActionTemplate>("wfbo", gameAction("WFBO", "0002", i.done()), &s);
            CHECK(w != nullptr && w->getAttackerActorIndex() == 1 && w->getDefenderActorIndex() == 0 && w->getSubtractInitialWait());
            s->release();
            FoundationDebug::setThrowOnFatal(true);
            bool threw = false;
            try { loadSingle<WaitForBoltActionTemplate>("wfbo1", gameAction("WFBO", "0001", i.done()), &s); }
            catch (const FatalException &e) { threw = std::string(e.what()).find("WaitForBoltActionTemplate: unsupported version [0001].") != std::string::npos; }
            FoundationDebug::setThrowOnFatal(false);
            CHECK(threw);
        }
        // ---- ChangeScale: blend mode byte, ArcTarget: defaults per version, TemporaryAttachedObject: byte fields
        {
            Info i;
            i.i16(1).u8(0).u32("SCLV").u32("TIME");
            const ChangeScaleActionTemplate *c = loadSingle<ChangeScaleActionTemplate>("scal", gameAction("SCAL", "0000", i.done()), &s);
            CHECK(c != nullptr && c->getBlendMode() == ChangeScaleActionTemplate::BM_objectToTarget && c->getTargetScaleVariable() == T("SCLV"));
            s->release();
            Info a0;
            a0.u32("ARCT").u32("DIST").i16(0).i16(1);
            const ArcTargetActionTemplate *a = loadSingle<ArcTargetActionTemplate>("atat0", gameAction("ATAT", "0000", a0.done()), &s);
            CHECK(a != nullptr && a->getArcTimeVariable() == T("ARCT") && a->getArcHeightMultipleVariable() == T("AHML") && a->getDefenderActorIndex() == 1);
            s->release();
            Info a1;
            a1.u32("ARCT").u32("DIST").u32("HGHT").i16(0).i16(1);
            a = loadSingle<ArcTargetActionTemplate>("atat1", gameAction("ATAT", "0001", a1.done()), &s);
            CHECK(a != nullptr && a->getArcHeightMultipleVariable() == T("HGHT"));
            s->release();
            Info t0;
            t0.u8(1).u32("OBJT").u32("HARD").u8(2).u8(3).u8(4);
            const TemporaryAttachedObjectActionTemplate *to = loadSingle<TemporaryAttachedObjectActionTemplate>("toat", gameAction("TOAT", "0000", t0.done()), &s);
            CHECK(to != nullptr && to->getIsCreateCommand() && to->getActorIndex() == 2 && to->getCreateCommandThreadIndex() == 3 && to->getCreateCommandActionIndex() == 4);
            s->release();
        }
        // ---- the remaining templates: field order smoke test
        {
            Info i;
            i.i16(1).i16(2).u32("HARD");
            const HardpointTargetActionTemplate *h = loadSingle<HardpointTargetActionTemplate>("hpta", gameAction("HPTA", "0000", i.done()), &s);
            CHECK(h != nullptr && h->getAttackerActorIndex() == 1 && h->getDefenderActorIndex() == 2 && h->getHardpointNameVariable() == T("HARD"));
            s->release();
            const AlignToHardpointActionTemplate *al = loadSingle<AlignToHardpointActionTemplate>("alhp", gameAction("ALHP", "0000", i.done()), &s);
            CHECK(al != nullptr && al->getMoveActorIndex() == 1 && al->getAlignmentActorIndex() == 2 && al->getAlignmentHardpointNameVariable() == T("HARD"));
            s->release();
            Info t;
            t.u32("TRAV").u32("STRT").u32("ENDD").i16(0).i16(1);
            const HomingTargetActionTemplate *ho = loadSingle<HomingTargetActionTemplate>("htat", gameAction("HTAT", "0000", t.done()), &s);
            CHECK(ho != nullptr && ho->getTravelTimeVariable() == T("TRAV") && ho->getDefenderActorIndex() == 1);
            s->release();
            Info f0;
            f0.i16(0).i16(1).u32("SPED").u32("ANGL").u32("TTLV");
            const FaceTargetActionTemplate *fa = loadSingle<FaceTargetActionTemplate>("face0", gameAction("FACE", "0000", f0.done()), &s);
            CHECK(fa != nullptr && fa->getMaxTimeToLiveVariable() == T("TTLV") && fa->getIgnoreDeadReckoningDurationVariable() == T("IDRD"));
            s->release();
            Info p;
            p.i16(0).u32("HARD").u32("APPR").u32("TIME").u32("LOOP").u32("STAR").u32("STOP");
            const PlayParticleSystemActionTemplate *pp = loadSingle<PlayParticleSystemActionTemplate>("pprt", gameAction("PPRT", "0000", p.done()), &s);
            CHECK(pp != nullptr && pp->getHardpointNameTag() == T("HARD") && pp->getStopSoundNameTag() == T("STOP"));
            s->release();
            Info ts;
            ts.i16(2).u32("TRBF").u32("SWSH");
            const StartTrailsActionTemplate *st = loadSingle<StartTrailsActionTemplate>("tstr1", gameAction("TSTR", "0001", ts.done()), &s);
            CHECK(st != nullptr && st->getActorIndex() == 2 && st->getTrailBitfieldVariable() == T("TRBF") && st->getSwooshFilenameVariable() == T("SWSH"));
            s->release();
            Info sw;
            sw.i16(0).i16(1).u32("DAMG").u32("HARD").u32("YAWR").u32("THRS").u32("MISS").u32("HITX").u32("HITE").u32("HITD").u32("CATC").u32("CATS");
            const ThrowSwordActionTemplate *th = loadSingle<ThrowSwordActionTemplate>("thsw", gameAction("THSW", "0000", sw.done()), &s);
            CHECK(th != nullptr && th->getDamageVariable() == T("DAMG") && th->getHardpointNameVariable() == T("HARD") && th->getCatchSwordActionNameVariable() == T("CATS"));
            s->release();
            Info fu;
            fu.i16(0).i16(1).i16(2).i16(3).u32("ISHT");
            const FireTurretActionTemplate *ft = loadSingle<FireTurretActionTemplate>("ftat", gameAction("FTAT", "0000", fu.done()), &s);
            CHECK(ft != nullptr && ft->getWatcherThreadIndex() == 2 && ft->getWatcherActionIndex() == 3 && ft->getIsHitVariable() == T("ISHT"));
            s->release();
            Info fs;
            fs.i16(0).i16(1).i16(2).i16(3).i16(4);
            const FireSetupActionTemplate *fi = loadSingle<FireSetupActionTemplate>("fisu", gameAction("FISU", "0002", fs.done()), &s);
            CHECK(fi != nullptr && fi->getAttackerActorIndex() == 0 && fi->getDefenderActorIndex() == 1);
            s->release();
            Info cw;
            cw.i16(1).u32("FALL").u32("HARD");
            const CloneWeaponActionTemplate *cl = loadSingle<CloneWeaponActionTemplate>("cwat", gameAction("CWAT", "0000", cw.done()), &s);
            CHECK(cl != nullptr && cl->getFallbackObjectTemplateNameVariable() == T("FALL"));
            s->release();
            Info cp;
            cp.i16(1).u32("POST");
            const ChangePostureActionTemplate *cpa = loadSingle<ChangePostureActionTemplate>("cpsa", gameAction("CPSA", "0000", cp.done()), &s);
            CHECK(cpa != nullptr && cpa->getActorIndex() == 1);
            s->release();
            Info stp;
            stp.i16(4).i16(5);
            const StopTrailsActionTemplate *sp = loadSingle<StopTrailsActionTemplate>("tstp", gameAction("TSTP", "0000", stp.done()), &s);
            CHECK(sp != nullptr && sp->getStartTrailsThreadIndex() == 4 && sp->getStartTrailsActionIndex() == 5);
            s->release();
        }
    }

    // ---- unsupported template versions: the message (and the call used) differs per class in the retail constructors ----
    void testUnsupportedVersions()
    {
        struct Case { const char *tag; const char *message; };
        const Case fatalCases[] = {
            { "ULAT", "Unsupported UseLightningActionTemplate version [0009]." },
            { "PPRT", "PlayParticleSystemActionTemplate: unsupported version format [0009]." },
            { "WFBO", "WaitForBoltActionTemplate: unsupported version [0009]." },
            { "FISU", "FireSetupActionTemplate: unsupported version [0009]." },
            { "TIMR", "unsupported TimerPlaybackActionTemplate version [0009]." },
            { "STOP", "Unsupported StopActionTemplate version [0009]." },
        };
        for (size_t i = 0; i < sizeof(fatalCases) / sizeof(fatalCases[0]); ++i)
        {
            Pst p;
            p.version = 2; p.actors = 1; p.activity = { 1 };
            p.threads.push_back({ gameAction(fatalCases[i].tag, "0009", i16s({ 0, 0 })) });
            const std::string fileName = std::string("playback/odd_") + fatalCases[i].tag + ".pst";
            g_files->write(fileName, buildPst(p));
            FoundationDebug::setThrowOnFatal(true);
            bool threw = false;
            try
            {
                // ConstCharCrcLowerString keeps the pointer it is given (a "static" string): the name must outlive it. Built from a temporary
                // std::string it dangled (Release still found the old bytes in the freed block; the Debug heap fills it with 0xdd, so no file matched)
                ConstCharCrcLowerString name(fileName.c_str());
                PlaybackScriptTemplateList::fetch(name);
            }
            catch (const FatalException &e)
            {
                threw = std::string(e.what()).find(fatalCases[i].message) != std::string::npos;
            }
            FoundationDebug::setThrowOnFatal(false);
            CHECK(threw);
        }
        // HomingTarget reports through WarningStrictFatal: no Fatal, the template keeps its constructor defaults
        {
            const PlaybackScriptTemplate *s = nullptr;
            g_reports.clear();
            const HomingTargetActionTemplate *h = loadSingle<HomingTargetActionTemplate>("htat9", gameAction("HTAT", "0009", i16s({ 0, 0 })), &s);
            CHECK(h != nullptr);
            CHECK(reported("unsupported HomingTargetActionTemplate version [0009]."));
            if (h)
                CHECK(h->getAttackerActorIndex() == 0 && h->getDefenderActorIndex() == 1 && h->getTravelTimeVariable() == T("NONE"));
            if (s)
                s->release();
        }
        // classes without a message of their own simply keep their defaults
        {
            const PlaybackScriptTemplate *s = nullptr;
            const ThrowSwordActionTemplate *t = loadSingle<ThrowSwordActionTemplate>("thsw9", gameAction("THSW", "0009", i16s({ 0, 0 })), &s);
            CHECK(t != nullptr && t->getAttackerActorIndex() == -1 && t->getDamageVariable() == T("NONE"));
            if (s)
                s->release();
        }
        // RETAIL QUIRK: PlaySkeletalAnimationActionTemplate leaves two forms on its unsupported-version path, which also closes the THRD form:
        // the next THRD is then met as an "action" and rejected
        {
            Pst p;
            p.version = 2; p.actors = 1; p.activity = { 1 };
            p.threads.push_back({ gameAction("PSKA", "1234", i16s({ 0, 0 })) });
            p.threads.push_back({ gameAction("TSTP", "0000", i16s({ 0, 0 })) });
            g_files->write("playback/odd_pska.pst", buildPst(p));
            FoundationDebug::setThrowOnFatal(true);
            bool threw = false;
            try
            {
                ConstCharCrcLowerString name("playback/odd_pska.pst");
                PlaybackScriptTemplateList::fetch(name);
            }
            catch (const FatalException &e)
            {
                threw = std::string(e.what()).find("unknown action template type [THRD]") != std::string::npos;
            }
            FoundationDebug::setThrowOnFatal(false);
            CHECK(threw);
        }
    }

    // ---- update() of the game templates through the services seam ----
    struct PostureCall { int count; int posture; Object *object; } g_postureCall;
    bool hookSetPosture(Object &o, int posture) { ++g_postureCall.count; g_postureCall.posture = posture; g_postureCall.object = &o; return true; }
    int g_stopTrailsCalls = 0;
    void hookStopTrails(PlaybackAction &) { ++g_stopTrailsCalls; }

    void testGameTemplateUpdates()
    {
        const PlaybackScriptTemplate *s = nullptr;
        Object actor0, actor1;
        std::vector<Object *> actors;
        actors.push_back(&actor0);
        actors.push_back(&actor1);

        // ChangePosture: posture variable is read as an int script variable (0 when missing) and applied to the actor
        {
            IffBuilder act;
            addAction(act, "CPSA", "0000", Info().i16(1).u32("POST").done());
            Pst p;
            p.version = 2; p.actors = 2; p.activity = { 1, 1 };
            p.ints = { { "POST", 5 } };
            p.threads.push_back({ act.bytes() });
            s = fetchScript("posture", buildPst(p));
            CHECK(s != nullptr);
            GamePlaybackServices::Hooks hooks = {};
            hooks.setCreaturePosture = &hookSetPosture;
            GamePlaybackServices::setHooks(hooks);
            g_postureCall = PostureCall{ 0, -1, nullptr };
            PlaybackScript *script = s->createPlaybackScript(0, actors);
            CHECK(!script->update(0.1f));              // the action finishes at once
            CHECK_EQ(g_postureCall.count, 1);
            CHECK(g_postureCall.posture == 5 && g_postureCall.object == &actor1);
            CHECK(script->setIntVariable(T("POST"), -2));
            PlaybackScript *script2 = s->createPlaybackScript(0, actors);
            script2->setIntVariable(T("POST"), -2);
            script2->update(0.1f);
            CHECK_EQ(g_postureCall.count, 1);          // negative posture: nothing is set
            delete script2;
            delete script;
            GamePlaybackServices::clearHooks();
            // without the hook the call is reported as UNIMPLEMENTED instead of silently succeeding
            const int unimpl = GamePlaybackServices::getUnimplementedCallCount();
            PlaybackScript *script3 = s->createPlaybackScript(0, actors);
            script3->update(0.1f);
            CHECK_EQ(GamePlaybackServices::getUnimplementedCallCount(), unimpl + 1);
            delete script3;
            s->release();
        }
        // StopTrails: delegates to the StartTrails action at (thread, action) of the SAME script
        {
            IffBuilder startAct, stopAct;
            addAction(startAct, "TSTR", "0000", Info().i16(0).u32("TRBF").done());
            addAction(stopAct, "TSTP", "0000", Info().i16(0).i16(0).done());
            Pst p;
            p.version = 2; p.actors = 2; p.activity = { 1, 1 };
            p.threads.push_back({ startAct.bytes() });
            p.threads.push_back({ stopAct.bytes() });
            s = fetchScript("trails", buildPst(p));
            CHECK(s != nullptr);
            GamePlaybackServices::Hooks hooks = {};
            hooks.stopTrails = &hookStopTrails;
            GamePlaybackServices::setHooks(hooks);
            g_stopTrailsCalls = 0;
            PlaybackScript *script = s->createPlaybackScript(0, actors);
            script->update(0.1f);
            CHECK_EQ(g_stopTrailsCalls, 1);
            delete script;
            GamePlaybackServices::clearHooks();
            s->release();
        }
        // a game action whose runtime class is not implemented finishes immediately and reports UNIMPLEMENTED
        {
            IffBuilder act;
            addAction(act, "HPTA", "0000", Info().i16(0).i16(1).u32("HARD").done());
            Pst p;
            p.version = 2; p.actors = 2; p.activity = { 1, 1 };
            p.threads.push_back({ act.bytes() });
            s = fetchScript("unimpl", buildPst(p));
            PlaybackScript *script = s->createPlaybackScript(0, actors);
            CHECK(dynamic_cast<UnreconstructedGameAction *>(script->getAction(0, 0)) != nullptr);
            g_reports.clear();
            const int updates = UnreconstructedGameAction::getUpdateCount();
            CHECK(!script->update(0.1f));
            CHECK_EQ(UnreconstructedGameAction::getUpdateCount(), updates + 1);
            CHECK(reported("UNIMPLEMENTED HardpointTargetAction::update (action class not reconstructed)"));
            delete script;
            s->release();
        }
    }

    void testGamePlaybackScript()
    {
        // the two chair scripts of GamePlaybackScript::install; their .pst files must exist
        Pst p;
        p.version = 2; p.actors = 2; p.activity = { 1, 1 };
        p.threads.push_back({ timerAction("TIME") });
        p.floats = { { "TIME", 100.0f } };
        g_files->write("playback/change_posture_align.pst", buildPst(p));
        Pst q;
        q.version = 2; q.actors = 1; q.activity = { 1 };
        q.floats = { { "TIME", 100.0f } };
        q.threads.push_back({ timerAction("TIME") });
        g_files->write("playback/restore_scale.pst", buildPst(q));
        GamePlaybackScript::install();
        CHECK(GamePlaybackScript::isInstalled());
        CHECK_EQ(PlaybackScriptTemplateList::getTemplateCount(), 2);
        Object creature, chair;
        GamePlaybackScript::sitCreatureOnChair(creature, chair, 0);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 1);
        const PlaybackScript *sit = PlaybackScriptManager::getPlaybackScript(0);
        CHECK(sit->getPriority() == 100 && sit->getActor(0) == &creature && sit->getActor(1) == &chair);
        CHECK_EQ(sit->getSupportedActorCount(), 2);
        // standing up submits a priority 100 script for the same actor: equal priority, the first draw of the random stream decides
        Random::setSeed(2024);
        RandomGenerator predictor(2024);
        const bool expectReject = (predictor.random() % 0x65) > 0x32;
        GamePlaybackScript::standFromChair(creature);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), expectReject ? 1 : 1);
        const PlaybackScript *now = PlaybackScriptManager::getPlaybackScript(0);
        CHECK_EQ(now->getSupportedActorCount(), expectReject ? 2 : 1);   // rejected: the sit script keeps playing; accepted: the stand script replaced it
        PlaybackScriptManager::cleanup();
        GamePlaybackScript::remove();
        CHECK(!GamePlaybackScript::isInstalled());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&sink);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    Object::install(false);
    Random::install(1);

    LooseFileFixture files;
    g_files = &files;
    g_probe = new ProbeTemplate();
    g_probe->fetch();

    SetupClientAnimation::install(nullptr, &files.vfs());
    SetupClientGamePlayback::install(false);

    testActionTemplateRegistration();
    testTemplateLoading();
    testScriptVariables();
    testThreadsAndUpdate();
    testProbeActions();
    testFrameworkActions();
    testManager();
    testPriorityManager();
    testGameTemplateLoaders();
    testUnsupportedVersions();
    testGameTemplateUpdates();
    testGamePlaybackScript();

    std::printf("playback_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
