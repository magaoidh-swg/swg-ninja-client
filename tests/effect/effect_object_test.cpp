// effect_object_test -- PositionClientEffect::execute and ObjectClientEffect::execute on real sharedObject Objects / Appearances in a
// ClientWorld, with the asset lists, audio and game state replaced by recording fakes.  The light commands are not covered here: they need the real dpvs.dll
// through RenderWorld.  The expectations are derived by hand from the behaviour of the original client, not from the implementation.
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientWorld.h"
#include "EffectTestSupport.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "MemoryBlockManagedObject.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "TestHarness.h"
#include "Transform.h"

#include <windows.h>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> g_reports;
    void sink(int, const char *text) { g_reports.push_back(text); std::printf("[report] %s", text); }

    // ---- fake assets: one real AppearanceTemplate per name, plain Appearances
    std::map<std::string, AppearanceTemplate *> g_appTemplates;
    const AppearanceTemplate *fetchApp(const char *name)
    {
        AppearanceTemplate *&t = g_appTemplates[name];
        if (!t) { t = new AppearanceTemplate(name); t->incrementReference(); }   // one reference of its own: the real AppearanceTemplateList::release (Appearance destructor) never sees the count reach 0
        t->incrementReference();
        return t;
    }
    void releaseApp(const AppearanceTemplate *t) { t->decrementReference(); }
    const SoundTemplate *fetchSnd(const char *) { return nullptr; }
    void releaseSnd(const SoundTemplate *) {}
    const ForceFeedbackEffectTemplate *fetchFfb(const std::string &name) { return reinterpret_cast<const ForceFeedbackEffectTemplate *>(static_cast<uintptr_t>(0x2000 + name.size())); }
    void releaseFfb(const ForceFeedbackEffectTemplate *) {}

    struct SoundCall { std::string name; Vector position; const CellProperty *cell; Object *object; std::string hardpoint; bool attached; };
    std::vector<SoundCall> g_sounds;
    void playSoundHook(const char *name, const Vector &position, const CellProperty *cell)
    {
        SoundCall c = { name, position, cell, nullptr, "", false };
        g_sounds.push_back(c);
    }
    void attachSoundHook(const char *name, Object &object, const char *hardpoint)
    {
        SoundCall c = { name, Vector::zero, nullptr, &object, hardpoint ? hardpoint : "<null>", true };
        g_sounds.push_back(c);
    }
    struct FfbCall { const ForceFeedbackEffectTemplate *tmpl; int iterations; };
    std::vector<FfbCall> g_ffb;
    bool playFfbHook(const ForceFeedbackEffectTemplate *t, int iterations)
    {
        FfbCall c = { t, iterations };
        g_ffb.push_back(c);
        return true;
    }
    Object *g_player = nullptr;
    Object *getPlayerHook() { return g_player; }

    void installFakes()
    {
        ClientEffectExternals::resetHooks();
        ClientEffectExternals::Hooks &h = ClientEffectExternals::hooks();
        h.fetchAppearanceTemplate = &fetchApp;
        h.releaseAppearanceTemplate = &releaseApp;
        h.fetchSoundTemplate = &fetchSnd;
        h.releaseSoundTemplate = &releaseSnd;
        h.fetchForceFeedbackTemplate = &fetchFfb;
        h.releaseForceFeedbackTemplate = &releaseFfb;
        h.playForceFeedbackTemplate = &playFfbHook;
        h.playSound = &playSoundHook;
        h.attachSound = &attachSoundHook;
        h.getPlayerCreature = &getPlayerHook;
    }

    // ---- .cef builder
    struct CpapSpec { const char *name; float time; bool soft; float minScale, maxScale, minRate, maxRate; };
    std::vector<uint8_t> buildCef(const std::vector<CpapSpec> &cpaps, const std::vector<const char *> &sounds, bool withFfb)
    {
        IffBuilder b;
        b.beginForm("CLEF");
        b.beginForm("0003");
        for (size_t i = 0; i < cpaps.size(); ++i)
        {
            b.beginChunk("CPAP");
            b.cstr(cpaps[i].name);
            b.f32(cpaps[i].time);
            b.u8(cpaps[i].soft ? 1 : 0);
            b.f32(cpaps[i].minScale); b.f32(cpaps[i].maxScale); b.f32(cpaps[i].minRate); b.f32(cpaps[i].maxRate);
            b.end();
        }
        for (size_t i = 0; i < sounds.size(); ++i)
        {
            b.beginChunk("PSND"); b.cstr(sounds[i]); b.end();
        }
        if (withFfb)
        {
            b.beginChunk("FFBK"); b.cstr("ffb/rumble.ffe"); b.u32(2); b.f32(10.0f); b.end();
        }
        b.end();
        b.end();
        return b.bytes();
    }

    LooseFiles *g_files = nullptr;

    // the appearance scale of the first child appearance of a managed particle system object
    Vector scaleOf(Object *o) { return o->getAppearance()->getScale(); }

    void clearManager()
    {
        // drop the records and the particle objects of the previous scenario
        ClientEffectManager::sendHeartbeat(1.0e6f);
    }

    void testObjectEffect()
    {
        std::printf("-- ObjectClientEffect::execute\n");
        std::vector<CpapSpec> cpaps;
        CpapSpec a = { "appearance/pt_a.prt", 3.0f, true, 2.0f, 2.0f, 0.5f, 0.5f };
        CpapSpec b = { "appearance/pt_b.prt", 1.0f, false, 0.5f, 1.5f, 1.0f, 1.0f };
        cpaps.push_back(a);
        cpaps.push_back(b);
        std::vector<const char *> sounds;
        sounds.push_back("sound/fx_a.snd");
        sounds.push_back("sound/fx_b.snd");
        g_files->write("clienteffect/obj.cef", buildCef(cpaps, sounds, true));

        Object target;
        target.setPosition_p(Vector(10.0f, 0.0f, 0.0f));
        Object player;
        player.setPosition_p(Vector(14.0f, 0.0f, 0.0f));
        g_player = &player;

        Transform t;
        t.setPosition_p(Vector(0.0f, 2.0f, 0.5f));
        g_sounds.clear();
        g_ffb.clear();
        Random::setSeed(12345);
        const int before = ClientEffectManager::getManagedParticleSystemCount();
        CHECK(ClientEffectManager::playClientEffect(CrcLowerString("clienteffect/obj.cef"), &target, t));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 2);

        Object *p0 = ClientEffectManager::getManagedParticleSystemObject(before);
        Object *p1 = ClientEffectManager::getManagedParticleSystemObject(before + 1);
        CHECK(p0 && p1);
        if (p0 && p1)
        {
            // attached to the target as child objects with the hardpoint transform = the effect's transform
            CHECK(p0->getParent() == &target && p1->getParent() == &target);
            CHECK(p0->getTransform_o2p().getPosition_p().y == 2.0f && p0->getTransform_o2p().getPosition_p().z == 0.5f);
            CHECK(p0->getAppearance() != nullptr);
            // scale: min == max is not random; min < max is random in [min, max]
            CHECK(scaleOf(p0).x == 2.0f && scaleOf(p0).y == 2.0f && scaleOf(p0).z == 2.0f);
            const float s1 = scaleOf(p1).x;
            CHECK(s1 >= 0.5f && s1 <= 1.5f && scaleOf(p1).y == s1 && scaleOf(p1).z == s1);
            CHECK(ClientEffectManager::getManagedParticleSystemTime(before) == 3.0f && ClientEffectManager::getManagedParticleSystemTime(before + 1) == 1.0f);
            CHECK(ClientEffectManager::getManagedParticleSystemSoftTerminate(before) && !ClientEffectManager::getManagedParticleSystemSoftTerminate(before + 1));
        }
        // sounds: attached to the object without a hardpoint, in file order
        CHECK_EQ(g_sounds.size(), static_cast<size_t>(2));
        if (g_sounds.size() == 2)
        {
            CHECK(g_sounds[0].attached && g_sounds[0].name == "sound/fx_a.snd" && g_sounds[0].object == &target && g_sounds[0].hardpoint == "<null>");
            CHECK(g_sounds[1].name == "sound/fx_b.snd");
        }
        // force feedback: the player is 4 m away, the range is 10 m
        CHECK_EQ(g_ffb.size(), static_cast<size_t>(1));
        if (!g_ffb.empty())
            CHECK_EQ(g_ffb[0].iterations, 2);
        // beyond the range nothing plays
        player.setPosition_p(Vector(30.0f, 0.0f, 0.0f));
        g_ffb.clear();
        CHECK(ClientEffectManager::playClientEffect(CrcLowerString("clienteffect/obj.cef"), &target, t));
        CHECK(g_ffb.empty());

        // a programmatic scale override beats the data
        {
            Object *const last = nullptr;
            (void)last;
            ClientEffect *e = ClientEffectTemplateList::createClientEffect(CrcLowerString("clienteffect/obj.cef"), &target, t);
            CHECK(e != nullptr);
            const int count = ClientEffectManager::getManagedParticleSystemCount();
            e->setUniformScale(3.5f);
            e->execute();
            delete e;
            Object *q0 = ClientEffectManager::getManagedParticleSystemObject(count);
            Object *q1 = ClientEffectManager::getManagedParticleSystemObject(count + 1);
            CHECK(scaleOf(q0).x == 3.5f && scaleOf(q1).x == 3.5f);
            // an override <= 0 is ignored (the test `== -1.0 || <= 0.0` falls back to the data)
            e = ClientEffectTemplateList::createClientEffect(CrcLowerString("clienteffect/obj.cef"), &target, t);
            e->setUniformScale(0.0f);
            e->execute();
            delete e;
            Object *r0 = ClientEffectManager::getManagedParticleSystemObject(count + 2);
            CHECK(scaleOf(r0).x == 2.0f);
        }

        // sounds with a hardpoint name on an object without an appearance: the effect is abandoned before anything is created
        const int managed = ClientEffectManager::getManagedParticleSystemCount();
        g_sounds.clear();
        CHECK(ClientEffectManager::playClientEffect(CrcLowerString("clienteffect/obj.cef"), &target, CrcLowerString("hold_r")));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), managed);
        CHECK(g_sounds.empty());

        clearManager();
        g_player = nullptr;
    }

    void testPositionEffect()
    {
        std::printf("-- PositionClientEffect::execute\n");
        std::vector<CpapSpec> cpaps;
        CpapSpec a = { "appearance/pt_c.prt", 4.0f, false, 1.0f, 1.0f, 1.0f, 1.0f };
        cpaps.push_back(a);
        std::vector<const char *> sounds;
        sounds.push_back("sound/fx_pos.snd");
        g_files->write("clienteffect/pos.cef", buildCef(cpaps, sounds, true));

        CellProperty *const world = CellProperty::getWorldCellProperty();
        CHECK(world != nullptr);
        g_sounds.clear();
        g_ffb.clear();
        const int before = ClientEffectManager::getManagedParticleSystemCount();
        CHECK(ClientEffectManager::playClientEffect(CrcLowerString("clienteffect/pos.cef"), world, Vector(5.0f, 6.0f, 7.0f), Vector::unitY));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 1);
        Object *p = ClientEffectManager::getManagedParticleSystemObject(before);
        CHECK(p != nullptr);
        if (p)
        {
            CHECK(p->isInWorld());                                              // addToWorld (virtual slot 2)
            CHECK(p->getParentCell() == world);
            CHECK(p->getPosition_w().x == 5.0f && p->getPosition_w().y == 6.0f && p->getPosition_w().z == 7.0f);
            CHECK(p->getParent() == nullptr);
        }
        CHECK_EQ(g_sounds.size(), static_cast<size_t>(1));
        if (!g_sounds.empty())
            CHECK(!g_sounds[0].attached && g_sounds[0].position.x == 5.0f && g_sounds[0].position.y == 6.0f && g_sounds[0].cell == world);
        // no player: no force feedback
        CHECK(g_ffb.empty());

        // the managed object leaves the world when its time is up
        ClientEffectManager::sendHeartbeat(3.0f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 1);
        ClientEffectManager::sendHeartbeat(1.5f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before);

        // PlayClientEffectLocMessage: the exterior position is put on the terrain (height + delta); without a terrain the original plays at the origin
        ClientEffectExternals::hooks().getTerrainHeight = [](const Vector &, float &height) { height = 100.0f; return true; };
        CHECK(ClientEffectManager::handlePlayClientEffectLoc("clienteffect/pos.cef", Vector(5.0f, 0.0f, 7.0f), 1.5f, true, nullptr));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 1);
        Object *loc = ClientEffectManager::getManagedParticleSystemObject(before);
        CHECK(loc != nullptr && loc->getPosition_w().x == 5.0f && loc->getPosition_w().y == 101.5f && loc->getPosition_w().z == 7.0f);
        ClientEffectExternals::hooks().getTerrainHeight = [](const Vector &, float &) { return false; };
        CHECK(ClientEffectManager::handlePlayClientEffectLoc("clienteffect/pos.cef", Vector(5.0f, 0.0f, 7.0f), 1.5f, true, nullptr));
        Object *origin = ClientEffectManager::getManagedParticleSystemObject(before + 1);
        CHECK(origin != nullptr && origin->getPosition_w().x == 0.0f && origin->getPosition_w().y == 0.0f && origin->getPosition_w().z == 0.0f);
        // an interior cell the message names but that is unknown / has no cell property: nothing plays
        CHECK(!ClientEffectManager::handlePlayClientEffectLoc("clienteffect/pos.cef", Vector(1.0f, 2.0f, 3.0f), 0.0f, false, nullptr));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 2);
        Object notACell;
        CHECK(!ClientEffectManager::handlePlayClientEffectLoc("clienteffect/pos.cef", Vector(1.0f, 2.0f, 3.0f), 0.0f, false, &notACell));
        ClientEffectManager::sendHeartbeat(100.0f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before);

        // in a space scene (Game::isSpace true) the world cell effect plays at the message position as is: no terrain lookup, no delta
        static bool s_terrainAsked = false;
        ClientEffectExternals::hooks().getTerrainHeight = [](const Vector &, float &height) { s_terrainAsked = true; height = 100.0f; return true; };
        ClientEffectExternals::hooks().isSpace = []() { return true; };
        CHECK(ClientEffectManager::handlePlayClientEffectLoc("clienteffect/pos.cef", Vector(5.0f, 2.0f, 7.0f), 1.5f, true, nullptr));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 1);
        Object *spaceLoc = ClientEffectManager::getManagedParticleSystemObject(before);
        CHECK(spaceLoc != nullptr && spaceLoc->getPosition_w().x == 5.0f && spaceLoc->getPosition_w().y == 2.0f && spaceLoc->getPosition_w().z == 7.0f);
        CHECK(!s_terrainAsked);
        ClientEffectExternals::hooks().isSpace = []() { return false; };
        ClientEffectManager::sendHeartbeat(100.0f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before);

        // PlayClientEffectObjectMessage / ...TransformMessage go through playClientEffect with the names converted to CrcLowerStrings
        Object holder;
        CHECK(ClientEffectManager::handlePlayClientEffectObject("clienteffect/pos.cef", "", &holder));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 1);
        Transform moved;
        moved.setPosition_p(Vector(0.0f, 3.0f, 0.0f));
        CHECK(ClientEffectManager::handlePlayClientEffectObjectTransform("CLIENTEFFECT/POS.CEF", moved, &holder));
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before + 2);
        CHECK(!ClientEffectManager::handlePlayClientEffectObject("clienteffect/pos.cef", "", nullptr));
        ClientEffectManager::sendHeartbeat(100.0f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), before);
    }
}

static LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
{
    std::printf("CRASH %08lx at %p (module base %p)\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, static_cast<void *>(GetModuleHandleA(nullptr)));
    std::fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main()
{
    SetUnhandledExceptionFilter(&crashFilter);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&sink);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().cellPropertyGetOwner = [](const CellProperty *cell) { return &const_cast<CellProperty *>(cell)->getOwner(); };
    ObjectExternals::hooks().getWorldCellProperty = &CellProperty::getWorldCellProperty;
    Object::install(true);
    CellProperty::install();
    MemoryBlockManagedObject::install();
    Random::install(1);
    ClientWorld::install(&ClientWorld::defaultCollisionDetectionFunction);

    LooseFiles files("swg_effect_object_test");
    g_files = &files;
    ClientEffectTemplateList::setFileSystem(&files.vfs());
    ClientEffectTemplateList::install();
    ClientEffectManager::install();
    installFakes();

    testObjectEffect();
    testPositionEffect();

    std::printf("effect_object_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), TestHarness::failures() == 0 ? 0u : 1u);
    return TestHarness::failures() == 0 ? 0 : 1;
}
