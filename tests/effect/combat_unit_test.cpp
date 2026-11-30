// combat_unit_test -- behaviour of the combat playback manager (ClientCombatPlaybackManager, ClientCombatActionInfo, the variable fillers and script selectors) on
// synthetic combat manager files, synthetic playback script templates and real CreatureObjects.  Expectations are hand derived from the behaviour of
// the original, not from the implementation.
#include "ClientCombatActionInfo.h"
#include "ClientCombatPlaybackManager.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "CombatPlaybackExternals.h"
#include "ConfigClientAnimation.h"
#include "CrcStrings.h"
#include "CreatureBuildingInstall.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "EffectTestSupport.h"
#include "ExitChain.h"
#include "RemoteCreatureController.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlaybackScript.h"
#include "PlaybackScriptManager.h"
#include "PlaybackScriptTemplate.h"
#include "PlaybackScriptTemplateList.h"
#include "PriorityPlaybackScriptManager.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "SetupClientAnimation.h"
#include "SetupClientGamePlayback.h"
#include "TemplateTags.h"
#include "TestHarness.h"
#include "Transform.h"

#include "Appearance.h"

#include <cmath>
#include <functional>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> g_reports;
    void sink(int, const char *text) { g_reports.push_back(text); }
    bool reported(const char *needle)
    {
        for (size_t i = 0; i < g_reports.size(); ++i)
            if (g_reports[i].find(needle) != std::string::npos)
                return true;
        return false;
    }

    uint32_t T(const char *s) { return TAG_STR(s); }
    uint32_t crcOf(const char *name) { return CrcLowerString::calculateCrc(name); }

    LooseFiles *g_files = nullptr;
    ClientCreatureObjectTemplate *g_creatureTemplate = nullptr;

    // ---- synthetic playback script templates: two actors (both active), a timer thread; the INT variable chunk lists the tags the template defines initially
    std::vector<uint8_t> buildPst(std::initializer_list<const char *> intTags)
    {
        IffBuilder b;
        b.beginForm("PBSC");
        b.beginForm("0002");
        b.beginChunk("INFO"); b.i16(2); b.u8(1); b.u8(1); b.end();
        b.beginForm("VAR ");
        b.beginChunk("STRN"); b.tag("AACT"); b.cstr("template"); b.end();
        b.beginChunk("INT ");
        for (const char *tag : intTags) { b.tag(tag); b.u32(5); }
        b.end();
        b.end();
        b.beginForm("THDS");
        b.beginForm("THRD");
        b.beginForm("TIMR"); b.beginForm("0000"); b.beginChunk("INFO"); b.tag("TIME"); b.end(); b.end(); b.end();
        b.end();
        b.end();
        b.end();
        b.end();
        return b.bytes();
    }

    // ---- combat manager builders
    void sngl(IffBuilder &b, const char *pst, int priority, const std::function<void(IffBuilder &)> &vars = nullptr)
    {
        b.beginForm("SNGL");
        b.beginChunk("NAME"); b.cstr(pst); b.u8(static_cast<unsigned>(priority)); b.end();
        if (vars)
        {
            b.beginForm("VARS");
            vars(b);
            b.end();
        }
        b.end();
    }
    void entryKey(IffBuilder &b, const char *key) { b.beginChunk("KEY "); b.cstr(key); b.end(); }

    std::vector<uint8_t> manager(const char *version, const std::function<void(IffBuilder &)> &body)
    {
        IffBuilder b;
        b.beginForm("CBTM");
        b.beginForm(version);
        if (body)
            body(b);
        b.end();
        b.end();
        return b.bytes();
    }

    CreatureObject *makeCreature(int posture)
    {
        CreatureObject *c = dynamic_cast<CreatureObject *>(g_creatureTemplate->createObject());
        c->setVisualPosture(static_cast<uint8_t>(posture));
        return c;
    }

    // Postures
    const int P_standing = 0, P_incapacitated = 13, P_dead = 14;

    // ---- hook probes
    Object *g_player = nullptr;
    Object *getPlayerHook() { return g_player; }
    std::set<const Appearance *> g_skeletal;
    bool isSkeletalHook(const Appearance &a) { return g_skeletal.count(&a) != 0; }
    std::set<const Object *> g_timedFlag;
    bool getTimedFlagHook(const Object &o) { return g_timedFlag.count(&o) != 0; }
    std::vector<const Object *> g_timedFlagStarts;
    void startTimedFlagHook(Object &o) { g_timedFlagStarts.push_back(&o); g_timedFlag.insert(&o); }
    std::vector<std::pair<CreatureController *, Object *> > g_controllerTargets;
    void controllerTargetHook(CreatureController &c, Object &target) { g_controllerTargets.push_back(std::make_pair(&c, &target)); }
    std::vector<std::pair<Object *, int> > g_specialMoves;
    void specialMoveHook(Object &o, int id) { g_specialMoves.push_back(std::make_pair(&o, id)); }

    void resetHooks()
    {
        CombatPlaybackExternals::resetHooks();
        CombatPlaybackExternals::resetConfig();
        CombatPlaybackExternals::Hooks &h = CombatPlaybackExternals::hooks();
        h.getPlayer = &getPlayerHook;
        h.isSkeletalAppearance = &isSkeletalHook;
        h.getCreatureTimedFlag = &getTimedFlagHook;
        h.startCreatureTimedFlag = &startTimedFlagHook;
        h.setCreatureControllerTarget = &controllerTargetHook;
        h.queueSpecialMoveEffect = &specialMoveHook;
        g_player = nullptr;
        g_timedFlag.clear();
        g_timedFlagStarts.clear();
        g_controllerTargets.clear();
        g_specialMoves.clear();
    }

    void installManager(const char *path, const std::vector<uint8_t> &bytes)
    {
        g_files->write(path, bytes);
        ClientCombatPlaybackManager::install(path);
    }

    int getInt(PlaybackScript *s, const char *tag, int missing = -9999)
    {
        int v;
        return s->getIntVariable(T(tag), v) ? v : missing;
    }

    // ---------------------------------------------------------------------------------------------------------------------
    void testLoadErrors()
    {
        std::printf("-- load errors / filler registration\n");
        // versions 0000 / 0001 are out of date: the text carries the file name; any other unknown version is reported with its text
        g_files->write("combat/old.iff", manager("0001", nullptr));
        g_reports.clear();
        ClientCombatPlaybackManager::install("combat/old.iff");
        CHECK(reported("ClientCombatPlaybackManager: file [combat/old.iff] out of date, version no longer supported."));
        CHECK_EQ(ClientCombatPlaybackManager::getScriptSelectorCount(), 0);
        ClientCombatPlaybackManager::remove();
        g_files->write("combat/zero.iff", manager("0000", nullptr));
        g_reports.clear();
        ClientCombatPlaybackManager::install("combat/zero.iff");
        CHECK(reported("[combat/zero.iff] out of date"));
        ClientCombatPlaybackManager::remove();
        g_files->write("combat/new.iff", manager("0003", nullptr));
        g_reports.clear();
        ClientCombatPlaybackManager::install("combat/new.iff");
        CHECK(reported("unsupported combat manager version [0003]"));
        ClientCombatPlaybackManager::remove();

        // the three built-in fillers register on install, deregister on remove
        g_files->write("combat/empty.iff", manager("0002", nullptr));
        ClientCombatPlaybackManager::install("combat/empty.iff");
        CHECK(ClientCombatPlaybackManager::isInstalled());
        CHECK_EQ(ClientCombatPlaybackManager::getVariableFillerBindingCount(), 3);
        g_reports.clear();
        ClientCombatPlaybackManager::registerVariableFiller(T("STRN"), nullptr);
        CHECK(reported("variable filler [0x5354524e] already registered"));
        CHECK_EQ(ClientCombatPlaybackManager::getVariableFillerBindingCount(), 3);
        ClientCombatPlaybackManager::deregisterVariableFiller(T("ZZZZ"));
        CHECK(reported("variable filler [0x5a5a5a5a] not registered"));
        ClientCombatPlaybackManager::remove();
        CHECK(!ClientCombatPlaybackManager::isInstalled());
        CHECK_EQ(ClientCombatPlaybackManager::getVariableFillerBindingCount(), 0);

        // a custom filler with a post load function: the post load runs once after the load
        static int s_postLoads = 0;
        struct Probe
        {
            static ClientCombatPlaybackManager::VariableFiller *create(Iff &) { return nullptr; }
            static void postLoad() { ++s_postLoads; }
        };
        s_postLoads = 0;
        g_files->write("combat/post.iff", manager("0002", nullptr));
        ClientCombatPlaybackManager::install("combat/post.iff");
        ClientCombatPlaybackManager::registerVariableFiller(T("PROB"), &Probe::create, &Probe::postLoad);
        CHECK_EQ(ClientCombatPlaybackManager::getVariableFillerBindingCount(), 4);
        ClientCombatPlaybackManager::remove();
        ClientCombatPlaybackManager::install("combat/post.iff");     // the filler is gone after remove: the post load does not run
        CHECK_EQ(s_postLoads, 0);
        ClientCombatPlaybackManager::remove();

        // duplicate keys: the first entry wins, the second is dropped with a warning that carries the key and its text
        std::vector<uint8_t> dup = manager("0002", [](IffBuilder &b) {
            b.beginForm("ENTR"); entryKey(b, "dup"); sngl(b, "playback/a.pst", 1); b.end();
            b.beginForm("ENTR"); entryKey(b, "dup"); sngl(b, "playback/b.pst", 2); b.end();
        });
        g_files->write("combat/dup.iff", dup);
        g_reports.clear();
        ClientCombatPlaybackManager::install("combat/dup.iff");
        CHECK_EQ(ClientCombatPlaybackManager::getScriptSelectorCount(), 1);
        char expected[160];
        std::snprintf(expected, sizeof(expected), "multiple entries map to same value key=[%d], string=[dup], dropping new entry.", static_cast<int>(crcOf("dup")));
        CHECK(reported(expected));
        CHECK(ClientCombatPlaybackManager::describeScriptSelector(ClientCombatPlaybackManager::lookupScriptSelector(crcOf("dup"))).find("playback/a.pst,1") != std::string::npos);
        ClientCombatPlaybackManager::remove();
    }

    // ---------------------------------------------------------------------------------------------------------------------
    void testSingleSelector()
    {
        std::printf("-- SingleScriptSelector: script creation\n");
        resetHooks();
        g_files->write("playback/a.pst", buildPst({ "AEPS", "DEPS", "DAMG" }));
        g_files->write("playback/b.pst", buildPst({}));
        installManager("combat/single.iff", manager("0002", [](IffBuilder &b) {
            b.beginForm("ENTR");
            entryKey(b, "act_single");
            sngl(b, "playback/a.pst", 7, [](IffBuilder &v) {
                v.beginChunk("STRN"); v.tag("AACT"); v.cstr("fire_single"); v.end();
                v.beginChunk("FLOT"); v.tag("FVAL"); v.f32(2.5f); v.end();
                v.beginChunk("INT "); v.tag("IVAL"); v.u32(42); v.end();
            });
            b.end();
        }));
        const ClientCombatPlaybackManager::ScriptSelector *selector = ClientCombatPlaybackManager::lookupScriptSelector(crcOf("act_single"));
        CHECK(selector != nullptr);
        CHECK(ClientCombatPlaybackManager::lookupScriptSelector(crcOf("nothing")) == nullptr);
        CHECK_EQ(ClientCombatPlaybackManager::getPreloadedPlaybackScriptTemplateCount(), 1);      // the names are preloaded, then cleared
        CHECK(ClientCombatPlaybackManager::getPendingPlaybackScriptTemplateNames().empty());

        CreatureObject *attacker = makeCreature(P_standing);
        CreatureObject *defender = makeCreature(P_standing);
        Object *weapon = new Object();

        // a hit: damage 25, the defender defense, the end posture only when it differs from the current one, the target and the weapon
        {
            const ClientCombatActionInfo info(attacker, weapon, P_standing, 0x13, 0, crcOf("act_single"), defender, P_incapacitated, ClientCombatActionInfo::DD_hit, 0);
            PlaybackScript *script = nullptr;
            selector->createPlaybackScript(info, script);
            CHECK(script != nullptr);
            if (script)
            {
                CHECK_STR(script->getPlaybackScriptTemplateName(), "playback/a.pst");
                CHECK_EQ(script->getPriority(), 7);
                CHECK_EQ(script->getSupportedActorCount(), 2);
                CHECK(script->getActor(0) == attacker && script->getActor(1) == defender);
                std::string s;
                CHECK(script->getStringVariable(T("AACT"), s) && s == "fire_single");        // the filler overwrote the template's "template"
                float f;
                CHECK(script->getFloatVariable(T("FVAL"), f) == false);                      // the template defines no FVAL: setFloatVariable fails (no create)
                CHECK_EQ(getInt(script, "IVAL"), -9999);
                CHECK_EQ(getInt(script, "DAMG"), 25);                                        // hit
                CHECK_EQ(getInt(script, "DDFS"), static_cast<int>(ClientCombatActionInfo::DD_hit));
                CHECK_EQ(getInt(script, "AEPS"), -1);                                        // the attacker already stands: no end posture for the script
                CHECK_EQ(getInt(script, "DEPS"), P_incapacitated);
                CHECK_EQ(getInt(script, "TRBF"), -9999);                                     // the template does not define TRBF and setIntVariable does not create it
                CHECK(script->getObjectVariable(T("ATRG")) == defender);
                CHECK(script->getObjectVariable(T("AWPN")) == weapon);
                delete script;
            }
        }
        // a miss: no damage; DDFS is created even if the template lacks it
        {
            const ClientCombatActionInfo info(attacker, nullptr, P_dead, 0, 0, crcOf("act_single"), nullptr, 0, ClientCombatActionInfo::DD_evade, 0);
            PlaybackScript *script = nullptr;
            selector->createPlaybackScript(info, script);
            CHECK(script != nullptr);
            if (script)
            {
                CHECK_EQ(script->getSupportedActorCount(), 1);                               // no defender: one actor
                CHECK_EQ(getInt(script, "DAMG"), 5);                                         // still the template's initial value
                CHECK_EQ(getInt(script, "DDFS"), static_cast<int>(ClientCombatActionInfo::DD_evade));
                CHECK_EQ(getInt(script, "AEPS"), P_dead);
                CHECK(script->getObjectVariable(T("ATRG")) == nullptr);
                CHECK(script->getObjectVariable(T("AWPN")) == nullptr);
                delete script;
            }
        }
        // priority boosts for the local player (config): only when the player hits (attacker) or is hit (defender)
        {
            CombatPlaybackExternals::config().playerAttackerCombatPriorityBoost = 11;
            CombatPlaybackExternals::config().playerDefenderCombatPriorityBoost = 22;
            struct Case { Object *player; ClientCombatActionInfo::DefenderDefense defense; int expected; };
            const Case cases[] = {
                { attacker, ClientCombatActionInfo::DD_hit, 7 + 11 },
                { defender, ClientCombatActionInfo::DD_hit, 7 + 22 },
                { attacker, ClientCombatActionInfo::DD_block, 7 },
                { defender, ClientCombatActionInfo::DD_evade, 7 },
                { weapon, ClientCombatActionInfo::DD_hit, 7 },
                { nullptr, ClientCombatActionInfo::DD_hit, 7 },
            };
            for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
            {
                g_player = cases[i].player;
                const ClientCombatActionInfo info(attacker, nullptr, P_standing, 0, 0, crcOf("act_single"), defender, P_standing, cases[i].defense, 0);
                PlaybackScript *script = nullptr;
                selector->createPlaybackScript(info, script);
                CHECK(script != nullptr);
                if (script)
                {
                    CHECK_EQ(script->getPriority(), cases[i].expected);
                    delete script;
                }
            }
            g_player = nullptr;
        }
        // a missing playback script template produces no script
        installManager("combat/missing.iff", manager("0002", [](IffBuilder &b) {
            b.beginForm("ENTR"); entryKey(b, "act_missing"); sngl(b, "playback/not_there.pst", 1); b.end();
        }));
        {
            PlaybackScript *script = reinterpret_cast<PlaybackScript *>(0x1);
            const ClientCombatActionInfo info(attacker, nullptr, 0, 0, 0, 0, defender, 0, ClientCombatActionInfo::DD_hit, 0);
            ClientCombatPlaybackManager::lookupScriptSelector(crcOf("act_missing"))->createPlaybackScript(info, script);
            CHECK(script == nullptr);
        }
        ClientCombatPlaybackManager::remove();
        delete attacker;
        delete defender;
        delete weapon;
    }

    // ---------------------------------------------------------------------------------------------------------------------
    void testSelectorTrees()
    {
        std::printf("-- type / posture / disposition / random selectors\n");
        resetHooks();
        g_files->write("playback/a.pst", buildPst({}));
        g_files->write("playback/b.pst", buildPst({}));
        g_files->write("playback/c.pst", buildPst({}));
        installManager("combat/trees.iff", manager("0002", [](IffBuilder &b) {
            // attacker type: TYPE 0 = skeletal -> a, TYPE 1 -> b (the last entry is the default)
            b.beginForm("ENTR");
            entryKey(b, "by_type");
            b.beginForm("ATYP");
            b.beginForm("ENTR"); b.beginChunk("TYPE"); b.i16(0); b.end(); sngl(b, "playback/a.pst", 1); b.end();
            b.beginForm("ENTR"); b.beginChunk("TYPE"); b.i16(1); b.end(); sngl(b, "playback/b.pst", 1); b.end();
            b.end();
            b.end();
            // defender end posture: 13 (incapacitated) -> a, -1 = default (first free slot) -> b.  14 (dead) falls back to the incapacitated entry
            b.beginForm("ENTR");
            entryKey(b, "by_posture");
            b.beginForm("DEPS");
            b.beginForm("ENTR"); b.beginChunk("POST"); b.i16(13); b.end(); sngl(b, "playback/a.pst", 1); b.end();
            b.beginForm("ENTR"); b.beginChunk("POST"); b.i16(-1); b.end(); sngl(b, "playback/b.pst", 1); b.end();
            b.end();
            b.end();
            // attacker end posture
            b.beginForm("ENTR");
            entryKey(b, "by_attacker_posture");
            b.beginForm("AEPS");
            b.beginForm("ENTR"); b.beginChunk("POST"); b.i16(5); b.end(); sngl(b, "playback/a.pst", 1); b.end();
            b.beginForm("ENTR"); b.beginChunk("POST"); b.i16(-1); b.end(); sngl(b, "playback/c.pst", 1); b.end();
            b.end();
            b.end();
            // defender disposition: DD_hit -> a, default -> b
            b.beginForm("ENTR");
            entryKey(b, "by_disposition");
            b.beginForm("DDSP");
            b.beginForm("ENTR"); b.beginChunk("DISP"); b.i16(1); b.end(); sngl(b, "playback/a.pst", 1); b.end();
            b.beginForm("ENTR"); b.beginChunk("DISP"); b.i16(-1); b.end(); sngl(b, "playback/b.pst", 1); b.end();
            b.end();
            b.end();
            // random: weights 1, 2, 1 -> cumulative 25 / 75 / 100 percent
            b.beginForm("ENTR");
            entryKey(b, "by_random");
            b.beginForm("RAND");
            b.beginForm("ENTR"); b.beginChunk("PROB"); b.u8(1); b.end(); sngl(b, "playback/a.pst", 1); b.end();
            b.beginForm("ENTR"); b.beginChunk("PROB"); b.u8(2); b.end(); sngl(b, "playback/b.pst", 1); b.end();
            b.beginForm("ENTR"); b.beginChunk("PROB"); b.u8(1); b.end(); sngl(b, "playback/c.pst", 1); b.end();
            b.end();
            b.end();
        }));

        CreatureObject *skeletal = makeCreature(P_standing);
        skeletal->setAppearance(new Appearance(nullptr));
        g_skeletal.insert(skeletal->getAppearance());
        Object *plain = new Object();
        plain->setAppearance(new Appearance(nullptr));
        CreatureObject *other = makeCreature(P_standing);

        auto create = [&](const char *key, Object *attacker, Object *defender, int attackerEnd, int defenderEnd, ClientCombatActionInfo::DefenderDefense defense) -> std::string {
            const ClientCombatActionInfo info(attacker, nullptr, attackerEnd, 0, 0, crcOf(key), defender, defenderEnd, defense, 0);
            PlaybackScript *script = nullptr;
            ClientCombatPlaybackManager::lookupScriptSelector(crcOf(key))->createPlaybackScript(info, script);
            std::string name = script ? script->getPlaybackScriptTemplateName() : "<none>";
            delete script;
            return name;
        };

        // type selector: skeletal attacker -> TYPE 0; a missing attacker -> the default entry (the last: TYPE 1); a non-skeletal appearance has the type index -1, which has no
        // entry: the default entry as well
        CHECK_EQ(ClientCombatPlaybackManager::getAppearanceTypeIndex(*skeletal), 0);
        CHECK_EQ(ClientCombatPlaybackManager::getAppearanceTypeIndex(*plain), -1);
        Object bare;
        CHECK_EQ(ClientCombatPlaybackManager::getAppearanceTypeIndex(bare), -1);
        CHECK_STR(ClientCombatPlaybackManager::getAppearanceTypeName(0), "skeletal");
        CHECK_STR(ClientCombatPlaybackManager::getAppearanceTypeName(-1), "non-skeletal");
        CHECK_EQ(create("by_type", skeletal, other, 0, 0, ClientCombatActionInfo::DD_hit), std::string("playback/a.pst"));
        CHECK_EQ(create("by_type", nullptr, other, 0, 0, ClientCombatActionInfo::DD_hit), std::string("playback/b.pst"));
        CHECK_EQ(create("by_type", plain, other, 0, 0, ClientCombatActionInfo::DD_hit), std::string("playback/b.pst"));

        // posture selectors
        CHECK_EQ(create("by_posture", skeletal, other, 0, 13, ClientCombatActionInfo::DD_hit), std::string("playback/a.pst"));
        CHECK_EQ(create("by_posture", skeletal, other, 0, 14, ClientCombatActionInfo::DD_hit), std::string("playback/a.pst"));     // dead -> incapacitated
        CHECK_EQ(create("by_posture", skeletal, other, 0, 3, ClientCombatActionInfo::DD_hit), std::string("playback/b.pst"));      // default
        CHECK_EQ(create("by_posture", skeletal, nullptr, 0, 13, ClientCombatActionInfo::DD_hit), std::string("playback/b.pst"));   // no defender: the default entry
        CHECK_EQ(create("by_attacker_posture", skeletal, other, 5, 0, ClientCombatActionInfo::DD_hit), std::string("playback/a.pst"));
        CHECK_EQ(create("by_attacker_posture", skeletal, other, 6, 0, ClientCombatActionInfo::DD_hit), std::string("playback/c.pst"));
        CHECK_EQ(create("by_attacker_posture", nullptr, other, 5, 0, ClientCombatActionInfo::DD_hit), std::string("playback/c.pst"));
        // disposition selector
        CHECK_EQ(create("by_disposition", skeletal, other, 0, 0, ClientCombatActionInfo::DD_hit), std::string("playback/a.pst"));
        CHECK_EQ(create("by_disposition", skeletal, other, 0, 0, ClientCombatActionInfo::DD_block), std::string("playback/b.pst"));
        CHECK_EQ(create("by_disposition", skeletal, other, 0, 0, ClientCombatActionInfo::DD_lightsaberCounterTarget), std::string("playback/b.pst"));

        // random selector: the roll is random() * (100 / 2^31) rounded to a float, compared with the cumulative percentages 25 / 75 / 100
        Random::remove();
        Random::install(4242);
        RandomGenerator reference(4242);
        const char *expectedNames[] = { "playback/a.pst", "playback/b.pst", "playback/c.pst" };
        int hist[3] = { 0, 0, 0 };
        for (int i = 0; i < 400; ++i)
        {
            const int32_t r = reference.random();
            const float roll = static_cast<float>(static_cast<double>(r) * (100.0 * std::pow(2.0, -31.0)));
            const int pick = roll < 25.0f ? 0 : roll < 75.0f ? 1 : 2;
            const std::string got = create("by_random", skeletal, other, 0, 0, ClientCombatActionInfo::DD_hit);
            CHECK_EQ(got, std::string(expectedNames[pick]));
            ++hist[pick];
        }
        CHECK(hist[0] > 60 && hist[0] < 140 && hist[1] > 140 && hist[1] < 260 && hist[2] > 60 && hist[2] < 140);

        g_skeletal.clear();
        ClientCombatPlaybackManager::remove();
        delete skeletal;
        delete other;
        delete plain;
    }

    // ---------------------------------------------------------------------------------------------------------------------
    void testHandleCombatAction()
    {
        std::printf("-- handleCombatAction / stopAllPlaybackScriptsForObject\n");
        resetHooks();
        g_files->write("playback/a.pst", buildPst({ "AEPS", "DEPS" }));
        installManager("combat/handle.iff", manager("0002", [](IffBuilder &b) {
            b.beginForm("ENTR"); entryKey(b, "act_hit"); sngl(b, "playback/a.pst", 10); b.end();
        }));

        CreatureObject *attacker = makeCreature(P_standing);
        CreatureObject *defender = makeCreature(P_standing);
        attacker->setController(new RemoteCreatureController(attacker));   // the creature controller the script aims at the target
        CHECK(attacker->getController() != nullptr && dynamic_cast<CreatureController *>(attacker->getController()) != nullptr);

        // both stand and stay up: the script plays, the attacker's controller aims at the target
        const int before = PlaybackScriptManager::getPlaybackScriptCount();
        {
            const ClientCombatActionInfo info(attacker, nullptr, P_standing, 0, 0, crcOf("act_hit"), defender, P_standing, ClientCombatActionInfo::DD_hit, 0);
            ClientCombatPlaybackManager::handleCombatAction(info);
        }
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), before + 1);
        CHECK_EQ(g_controllerTargets.size(), static_cast<size_t>(1));
        if (!g_controllerTargets.empty())
            CHECK(g_controllerTargets[0].first == attacker->getController() && g_controllerTargets[0].second == defender);
        CHECK(g_timedFlagStarts.empty());

        // ---- the defender goes down: its scripts stop (the running one has the defender as an actor), the timed flag starts, the new script plays regardless of priority
        {
            const ClientCombatActionInfo info(attacker, nullptr, P_standing, 0, 0, crcOf("act_hit"), defender, P_dead, ClientCombatActionInfo::DD_hit, 0);
            ClientCombatPlaybackManager::handleCombatAction(info);
        }
        CHECK_EQ(g_timedFlagStarts.size(), static_cast<size_t>(1));
        if (!g_timedFlagStarts.empty())
            CHECK(g_timedFlagStarts[0] == defender);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), before + 1);       // the first script was killed, the new one plays
        CHECK_EQ(g_controllerTargets.size(), static_cast<size_t>(2));

        // ---- the defender is down now (timed flag): the action only applies the posture change and plays nothing
        defender->setVisualPosture(P_incapacitated);
        const int playing = PlaybackScriptManager::getPlaybackScriptCount();
        g_timedFlag.clear();
        {
            const ClientCombatActionInfo info(attacker, nullptr, P_standing, 0, 0, crcOf("act_hit"), defender, P_standing, ClientCombatActionInfo::DD_hit, 0);
            ClientCombatPlaybackManager::handleCombatAction(info);
        }
        CHECK(playing >= 1);
        CHECK_EQ(static_cast<int>(defender->getVisualPosture()), P_standing);        // posture changed, no new script
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 0);                // stopAll killed the scripts of the defender

        // ---- stopAllPlaybackScriptsForObject: the other actors keep the end posture the killed script was going to give them
        {
            const ClientCombatActionInfo info(attacker, nullptr, P_incapacitated, 0, 0, crcOf("act_hit"), defender, P_standing, ClientCombatActionInfo::DD_hit, 0);
            g_timedFlag.clear();
            defender->setVisualPosture(P_standing);
            attacker->setVisualPosture(P_standing);
            ClientCombatPlaybackManager::handleCombatAction(info);                    // the attacker goes down: its script plays (alwaysPlay), AEPS = 13 for the attacker
        }
        CHECK(attacker != nullptr);
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 1);
        ClientCombatPlaybackManager::stopAllPlaybackScriptsForObject(*attacker);     // kills it; the defender (actor 1) gets DEPS if it was known and >= 0
        CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 0);
        CHECK_EQ(static_cast<int>(defender->getVisualPosture()), P_standing);        // DEPS was -1 (no change planned): the defender keeps its posture
        {
            // the defender is going down in the script (DEPS = 13): when the attacker's scripts are stopped the defender still gets that posture
            g_timedFlag.clear();
            const ClientCombatActionInfo info(attacker, nullptr, P_standing, 0, 0, crcOf("act_hit"), defender, P_incapacitated, ClientCombatActionInfo::DD_hit, 0);
            ClientCombatPlaybackManager::handleCombatAction(info);
            CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 1);
            CHECK_EQ(static_cast<int>(defender->getVisualPosture()), P_standing);
            ClientCombatPlaybackManager::stopAllPlaybackScriptsForObject(*attacker);
            CHECK_EQ(PlaybackScriptManager::getPlaybackScriptCount(), 0);
            CHECK_EQ(static_cast<int>(defender->getVisualPosture()), P_incapacitated);
            defender->setVisualPosture(P_standing);
            g_timedFlag.clear();
        }

        // ---- an unknown action: the warning and the details (attacker / defender names and types)
        g_reports.clear();
        {
            attacker->setDebugName("attacker_name");
            const ClientCombatActionInfo info(attacker, nullptr, P_standing, 0, 0, 0x12345678, defender, P_standing, ClientCombatActionInfo::DD_hit, 0);
            ClientCombatPlaybackManager::handleCombatAction(info);
        }
        CHECK(reported("failed to find a ScriptSelector instance mapped to attacker action id [305419896], action details follow."));
        CHECK(reported("-| attacker action id [305419896]."));
        CHECK(reported("-| attacker debugName [attacker_name]."));
        CHECK(reported("-| defender debugName [<no name>]."));
        CHECK(reported("-| attacker type [non-skeletal]."));

        // ---- special move effects: disabled by the install default; enabled they play only for the local player's fights
        CHECK(CombatPlaybackExternals::config().disableCombatSpecialMoveEffects);
        g_specialMoves.clear();
        defender->setVisualPosture(P_standing);
        g_timedFlag.clear();
        auto act = [&](int attackerEffect, int defenderEffect) {
            const ClientCombatActionInfo info(attacker, nullptr, P_standing, 0, attackerEffect, crcOf("act_hit"), defender, P_standing, ClientCombatActionInfo::DD_hit, defenderEffect);
            ClientCombatPlaybackManager::handleCombatAction(info);
        };
        g_player = attacker;
        act(7, 9);
        CHECK(g_specialMoves.empty());
        CombatPlaybackExternals::config().disableCombatSpecialMoveEffects = false;
        act(7, 9);
        CHECK_EQ(g_specialMoves.size(), static_cast<size_t>(2));
        if (g_specialMoves.size() == 2)
            CHECK(g_specialMoves[0].first == attacker && g_specialMoves[0].second == 7 && g_specialMoves[1].first == defender && g_specialMoves[1].second == 9);
        g_specialMoves.clear();
        act(0, 9);
        CHECK_EQ(g_specialMoves.size(), static_cast<size_t>(1));
        g_specialMoves.clear();
        g_player = nullptr;
        act(7, 9);
        CHECK(g_specialMoves.empty());                                               // neither combatant is the local player

        PlaybackScriptManager::cleanup();
        ClientCombatPlaybackManager::remove();
        delete attacker;
        delete defender;
    }

    void testActionInfo()
    {
        std::printf("-- ClientCombatActionInfo\n");
        CHECK_EQ(ClientCombatActionInfo::getPostureCount(), 15);
        CHECK_EQ(static_cast<int>(ClientCombatActionInfo::DD_count), 10);
        CHECK_EQ(static_cast<int>(ClientCombatActionInfo::DD_hit), 1);
        const ClientCombatActionInfo info(nullptr, nullptr, -5, 3, 4, 0xabcdef12, nullptr, -1, ClientCombatActionInfo::DD_block, 6);
        CHECK_EQ(info.getAttackerPostureEnd(), 0);                                   // negative postures are clamped to 0 by the constructor
        CHECK_EQ(info.getDefenderPostureEnd(), 0);
        CHECK_EQ(info.getAttackerTrailBits(), 3);
        CHECK_EQ(info.getAttackerClientEffectId(), 4);
        CHECK_EQ(info.getAttackerActionId(), 0xabcdef12u);
        CHECK_EQ(info.getDefenderClientEffectId(), 6);
        CHECK(info.getDefenderDefense() == ClientCombatActionInfo::DD_block);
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
    ObjectExternals::resetHooks();
    Object::install(false);
    Random::install(1);
    ClientObjectExternals::resetHooks();
    CreatureBuildingInstall::installCreatureBuilding();
    g_creatureTemplate = new ClientCreatureObjectTemplate("object/creature/test/shared_combat.iff");

    LooseFiles files("swg_combat_test");
    g_files = &files;
    SetupClientAnimation::install(nullptr, &files.vfs());
    SetupClientGamePlayback::install(false);
    PlaybackScriptTemplate::registerActionTemplate(TAG_STR("AMSG"), &createAmsg);
    ClientCombatPlaybackManager::setFileSystem(&files.vfs());
    resetHooks();

    testActionInfo();
    testLoadErrors();
    testSingleSelector();
    testSelectorTrees();
    testHandleCombatAction();

    std::printf("combat_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
