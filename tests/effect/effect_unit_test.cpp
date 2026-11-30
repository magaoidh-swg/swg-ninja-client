// effect_unit_test -- behaviour of the client effect templates (.cef loaders, reference counting, the template list), the ClientEventManager map and the
// ClientEffectManager bookkeeping.  Everything runs on synthetic files in a temporary loose-file TreeFile; the expectations are derived by hand from the
// behaviour of the original client.
#include "ClientEffect.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientEventManager.h"
#include "CrcStrings.h"
#include "EffectTestSupport.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "Plane.h"
#include "PerThreadData.h"
#include "TestHarness.h"
#include "Transform.h"

#include <cstring>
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

    // ---- fake asset lists: every name gets a distinct non-null token; the calls are logged in order ----
    std::vector<std::string> g_assetLog;
    std::map<std::string, int> g_tokens;
    int g_nextToken = 1;
    const void *tokenFor(const std::string &kind, const std::string &name)
    {
        const std::string key = kind + ":" + name;
        if (!g_tokens.count(key))
            g_tokens[key] = g_nextToken++;
        return reinterpret_cast<const void *>(static_cast<uintptr_t>(0x1000 + 16 * g_tokens[key]));
    }
    std::string nameOf(const std::string &kind, const void *token)
    {
        for (std::map<std::string, int>::const_iterator i = g_tokens.begin(); i != g_tokens.end(); ++i)
            if (i->first.compare(0, kind.size() + 1, kind + ":") == 0 && reinterpret_cast<const void *>(static_cast<uintptr_t>(0x1000 + 16 * i->second)) == token)
                return i->first.substr(kind.size() + 1);
        return "?";
    }

    const AppearanceTemplate *fakeFetchAppearance(const char *name) { g_assetLog.push_back(std::string("fetchApp ") + name); return static_cast<const AppearanceTemplate *>(tokenFor("app", name)); }
    void fakeReleaseAppearance(const AppearanceTemplate *t) { g_assetLog.push_back("releaseApp " + nameOf("app", t)); }
    const SoundTemplate *fakeFetchSound(const char *name) { g_assetLog.push_back(std::string("fetchSnd ") + name); return static_cast<const SoundTemplate *>(tokenFor("snd", name)); }
    void fakeReleaseSound(const SoundTemplate *t) { g_assetLog.push_back("releaseSnd " + nameOf("snd", t)); }
    const ForceFeedbackEffectTemplate *fakeFetchFfb(const std::string &name) { g_assetLog.push_back("fetchFfb " + name); return static_cast<const ForceFeedbackEffectTemplate *>(tokenFor("ffb", name)); }
    void fakeReleaseFfb(const ForceFeedbackEffectTemplate *t) { g_assetLog.push_back("releaseFfb " + nameOf("ffb", t)); }

    bool logIs(const std::vector<std::string> &expected)
    {
        if (g_assetLog != expected)
        {
            std::printf("  asset log:");
            for (size_t i = 0; i < g_assetLog.size(); ++i) std::printf(" [%s]", g_assetLog[i].c_str());
            std::printf("\n  expected :");
            for (size_t i = 0; i < expected.size(); ++i) std::printf(" [%s]", expected[i].c_str());
            std::printf("\n");
            return false;
        }
        return true;
    }

    void installFakes()
    {
        ClientEffectExternals::resetHooks();
        ClientEffectExternals::Hooks &h = ClientEffectExternals::hooks();
        h.fetchAppearanceTemplate = &fakeFetchAppearance;
        h.releaseAppearanceTemplate = &fakeReleaseAppearance;
        h.fetchSoundTemplate = &fakeFetchSound;
        h.releaseSoundTemplate = &fakeReleaseSound;
        h.fetchForceFeedbackTemplate = &fakeFetchFfb;
        h.releaseForceFeedbackTemplate = &fakeReleaseFfb;
    }

    // ---- .cef builders ----
    struct Cpap { std::string name; float time; bool soft; float minScale, maxScale, minRate, maxRate; };

    void addCpap(IffBuilder &b, int version, const Cpap &c)
    {
        b.beginChunk("CPAP");
        b.cstr(c.name.c_str());
        b.f32(c.time);
        if (version >= 2) b.u8(c.soft ? 1 : 0);
        if (version >= 3) { b.f32(c.minScale); b.f32(c.maxScale); b.f32(c.minRate); b.f32(c.maxRate); }
        b.end();
    }

    std::vector<uint8_t> buildCef(int version, const std::vector<Cpap> &cpaps, bool withExtras, const char *versionTag = nullptr)
    {
        IffBuilder b;
        b.beginForm("CLEF");
        char tag[5];
        std::snprintf(tag, sizeof(tag), "%04d", version);
        b.beginForm(versionTag ? versionTag : tag);
        for (size_t i = 0; i < cpaps.size(); ++i)
            addCpap(b, version, cpaps[i]);
        if (withExtras)
        {
            b.beginChunk("PSND"); b.cstr("sound/fx_boom.snd"); b.end();
            b.beginChunk("CLGT"); b.u8(255); b.u8(128); b.u8(7); b.f32(1.5f); b.f32(1.0f); b.f32(0.25f); b.f32(0.125f); b.f32(40.0f); b.end();
            b.beginChunk("ZZZZ"); b.u32(0xdeadbeef); b.u32(0x12345678); b.end();    // unknown command: skipped
            b.beginChunk("CAMS"); b.f32(0.5f); b.f32(30.0f); b.f32(2.0f); b.f32(25.0f); b.end();
            b.beginChunk("FFBK"); b.cstr("ffb/rumble.ffe"); b.u32(3); b.f32(12.0f); b.end();
            b.beginChunk("PSND"); b.cstr("sound/fx_second.snd"); b.end();
        }
        b.end();
        b.end();
        return b.bytes();
    }

    LooseFiles *g_files = nullptr;

    void testTemplateVersions()
    {
        std::printf("-- template versions\n");
        std::vector<Cpap> cpaps;
        Cpap a = { "appearance/pt_a.prt", 2.5f, true, 0.5f, 1.5f, 0.75f, 1.25f };
        Cpap b2 = { "appearance/pt_b.prt", 0.0f, false, 2.0f, 4.0f, 1.0f, 3.0f };
        cpaps.push_back(a);
        cpaps.push_back(b2);

        // ---- version 0001: name + time only; every other CPAP field keeps its constructor default (scales and rates 1.0, no soft terminate)
        g_files->write("clienteffect/v1.cef", buildCef(1, cpaps, true));
        g_assetLog.clear();
        const ClientEffectTemplate *t1 = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/v1.cef"));
        CHECK(t1 != nullptr);
        CHECK_EQ(t1->getReferenceCount(), 1);                                  // returns the template with the caller's reference
        CHECK_STR(t1->getName(), "clienteffect/v1.cef");
        CHECK_EQ(t1->getCreateAppearanceFuncs().size(), static_cast<size_t>(2));
        CHECK_STR(t1->getCreateAppearanceFuncs()[0].appearanceTemplateName.c_str(), "appearance/pt_a.prt");
        CHECK(t1->getCreateAppearanceFuncs()[0].timeInSeconds == 2.5f);
        CHECK(!t1->getCreateAppearanceFuncs()[0].softParticleTerminate);
        CHECK(t1->getCreateAppearanceFuncs()[0].minScale == 1.0f && t1->getCreateAppearanceFuncs()[0].maxScale == 1.0f);
        CHECK(t1->getCreateAppearanceFuncs()[0].minPlaybackRate == 1.0f && t1->getCreateAppearanceFuncs()[0].maxPlaybackRate == 1.0f);
        CHECK(t1->getCreateAppearanceFuncs()[0].appearanceTemplate == tokenFor("app", "appearance/pt_a.prt"));
        CHECK(t1->getCreateAppearanceFuncs()[1].timeInSeconds == 0.0f);
        CHECK_EQ(t1->getPlaySoundFuncs().size(), static_cast<size_t>(2));
        CHECK_STR(t1->getPlaySoundFuncs()[0].soundTemplateName.c_str(), "sound/fx_boom.snd");
        CHECK_STR(t1->getPlaySoundFuncs()[1].soundTemplateName.c_str(), "sound/fx_second.snd");
        CHECK_EQ(t1->getCreateLightFuncs().size(), static_cast<size_t>(1));
        {
            const ClientEffectTemplate::CreateLightFunc &l = t1->getCreateLightFuncs()[0];
            CHECK(l.r == 255 && l.g == 128 && l.b == 7);
            CHECK(l.timeInSeconds == 1.5f && l.constantAttenuation == 1.0f && l.linearAttenuation == 0.25f && l.quadraticAttenuation == 0.125f && l.range == 40.0f);
        }
        CHECK_EQ(t1->getCameraShakeFuncs().size(), static_cast<size_t>(1));
        {
            const ClientEffectTemplate::CameraShakeFunc &c = t1->getCameraShakeFuncs()[0];
            CHECK(c.magnitudeInMeters == 0.5f && c.frequencyInHz == 30.0f && c.timeInSeconds == 2.0f && c.falloffRadius == 25.0f);
        }
        CHECK_EQ(t1->getForceFeedbackFuncs().size(), static_cast<size_t>(1));
        CHECK_STR(t1->getForceFeedbackFuncs()[0].forceFeedbackFile.c_str(), "ffb/rumble.ffe");
        CHECK(t1->getForceFeedbackFuncs()[0].iterations == 3 && t1->getForceFeedbackFuncs()[0].range == 12.0f);
        // asset fetch order = file order (the unknown ZZZZ chunk is skipped and fetches nothing)
        CHECK(logIs({ "fetchApp appearance/pt_a.prt", "fetchApp appearance/pt_b.prt", "fetchSnd sound/fx_boom.snd", "fetchFfb ffb/rumble.ffe", "fetchSnd sound/fx_second.snd" }));

        // ---- the cache: a second fetch is the same object with one more reference; the file is not read again
        g_assetLog.clear();
        const ClientEffectTemplate *t1b = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/v1.cef"));
        CHECK(t1b == t1);
        CHECK_EQ(t1->getReferenceCount(), 2);
        CHECK(g_assetLog.empty());
        CHECK_EQ(ClientEffectTemplateList::getTemplateCount(), 1);

        // ---- release: the template survives until the last reference; then it leaves the list and releases its assets (appearances, sounds, force feedback)
        t1b->release();
        CHECK_EQ(t1->getReferenceCount(), 1);
        CHECK_EQ(ClientEffectTemplateList::getTemplateCount(), 1);
        g_assetLog.clear();
        t1->release();
        CHECK_EQ(ClientEffectTemplateList::getTemplateCount(), 0);
        CHECK(logIs({ "releaseApp appearance/pt_a.prt", "releaseApp appearance/pt_b.prt", "releaseSnd sound/fx_boom.snd", "releaseSnd sound/fx_second.snd", "releaseFfb ffb/rumble.ffe" }));

        // ---- version 0002: the soft terminate byte
        g_files->write("clienteffect/v2.cef", buildCef(2, cpaps, false));
        const ClientEffectTemplate *t2 = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/v2.cef"));
        CHECK(t2 != nullptr);
        CHECK_EQ(t2->getCreateAppearanceFuncs().size(), static_cast<size_t>(2));
        CHECK(t2->getCreateAppearanceFuncs()[0].softParticleTerminate);
        CHECK(!t2->getCreateAppearanceFuncs()[1].softParticleTerminate);
        CHECK(t2->getCreateAppearanceFuncs()[0].minScale == 1.0f && t2->getCreateAppearanceFuncs()[0].maxPlaybackRate == 1.0f);
        t2->release();

        // ---- version 0003: scale and playback rate ranges
        g_files->write("clienteffect/v3.cef", buildCef(3, cpaps, false));
        const ClientEffectTemplate *t3 = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/v3.cef"));
        CHECK(t3 != nullptr);
        {
            const ClientEffectTemplate::CreateAppearanceFunc &f = t3->getCreateAppearanceFuncs()[0];
            CHECK(f.timeInSeconds == 2.5f && f.softParticleTerminate && f.minScale == 0.5f && f.maxScale == 1.5f && f.minPlaybackRate == 0.75f && f.maxPlaybackRate == 1.25f);
            const ClientEffectTemplate::CreateAppearanceFunc &g = t3->getCreateAppearanceFuncs()[1];
            CHECK(g.timeInSeconds == 0.0f && !g.softParticleTerminate && g.minScale == 2.0f && g.maxScale == 4.0f && g.minPlaybackRate == 1.0f && g.maxPlaybackRate == 3.0f);
        }
        t3->release();

        // ---- an unsupported version: the form is skipped (the original only formats the location), the template is empty but valid
        g_files->write("clienteffect/v4.cef", buildCef(4, cpaps, true, "0004"));
        g_assetLog.clear();
        const ClientEffectTemplate *t4 = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/v4.cef"));
        CHECK(t4 != nullptr);
        CHECK(t4->getCreateAppearanceFuncs().empty() && t4->getPlaySoundFuncs().empty() && t4->getCreateLightFuncs().empty() && t4->getCameraShakeFuncs().empty() && t4->getForceFeedbackFuncs().empty());
        CHECK(g_assetLog.empty());
        t4->release();
    }

    void testListFailures()
    {
        std::printf("-- template list failures\n");
        g_reports.clear();
        CHECK(ClientEffectTemplateList::fetch(CrcLowerString("")) == nullptr);
        CHECK(reported("ClientEffectTemplateList::fetch called with empty filename"));
        g_reports.clear();
        CHECK(ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/missing.cef")) == nullptr);
        CHECK(reported("specified ClientEffectTemplate file [clienteffect/missing.cef] does not exist"));
        CHECK_EQ(ClientEffectTemplateList::getTemplateCount(), 0);
        // the names are case insensitive (CrcLowerString keys)
        std::vector<Cpap> none;
        g_files->write("clienteffect/case.cef", buildCef(1, none, false));
        const ClientEffectTemplate *a = ClientEffectTemplateList::fetch(CrcLowerString("ClientEffect/CASE.cef"));
        const ClientEffectTemplate *b = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/case.cef"));
        CHECK(a != nullptr && a == b);
        CHECK_EQ(a->getReferenceCount(), 2);
        b->release();
        a->release();
    }

    void testEffectFactories()
    {
        std::printf("-- effect factories / reference counts\n");
        std::vector<Cpap> none;
        g_files->write("clienteffect/factory.cef", buildCef(1, none, false));
        Object target;
        const CrcLowerString hardpoint("hold_r");
        ClientEffect *e = ClientEffectTemplateList::createClientEffect(CrcLowerString("clienteffect/factory.cef"), &target, hardpoint);
        CHECK(e != nullptr);
        // the effect holds one reference, the factory's own was released again
        const ClientEffectTemplate *t = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/factory.cef"));
        CHECK_EQ(t->getReferenceCount(), 2);
        t->release();
        ObjectClientEffect *oe = dynamic_cast<ObjectClientEffect *>(e);
        CHECK(oe != nullptr);
        CHECK(oe && oe->getObject() == &target);
        CHECK(oe && &oe->getHardpoint() == &hardpoint);                   // a reference to the caller's string, not a copy
        CHECK(e->getScaleOverride() == -1.0f);                            // 0xbf800000
        CHECK(e->getUseRenderEnableFlags());
        e->setUniformScale(2.5f);
        e->setUseRenderEnableFlags(false);
        CHECK(e->getScaleOverride() == 2.5f);
        CHECK(!e->getUseRenderEnableFlags());
        delete e;                                                         // releases its reference: the template leaves the list
        CHECK_EQ(ClientEffectTemplateList::getTemplateCount(), 0);

        Transform transform;
        transform.setPosition_p(Vector(1.0f, 2.0f, 3.0f));
        e = ClientEffectTemplateList::createClientEffect(CrcLowerString("clienteffect/factory.cef"), &target, transform);
        oe = dynamic_cast<ObjectClientEffect *>(e);
        CHECK(oe != nullptr);
        CHECK(oe && oe->getHardpoint().isEmpty());                        // the transform constructor uses the empty CrcLowerString
        CHECK(oe && oe->getTransform().getPosition_p().x == 1.0f && oe->getTransform().getPosition_p().z == 3.0f);
        delete e;

        e = ClientEffectTemplateList::createClientEffect(CrcLowerString("clienteffect/factory.cef"), reinterpret_cast<const CellProperty *>(static_cast<uintptr_t>(0x4000)), Vector(4.0f, 5.0f, 6.0f), Vector(0.0f, 1.0f, 0.0f));
        PositionClientEffect *pe = dynamic_cast<PositionClientEffect *>(e);
        CHECK(pe != nullptr);
        CHECK(pe && pe->getPosition().y == 5.0f && pe->getUp().y == 1.0f);
        delete e;
        CHECK(ClientEffectTemplateList::createClientEffect(CrcLowerString("clienteffect/missing.cef"), &target, hardpoint) == nullptr);
    }

    void testManagerBookkeeping()
    {
        std::printf("-- ClientEffectManager bookkeeping\n");
        ClientEffectManager::install();
        CHECK(ClientEffectManager::isInstalled());

        // a managed particle system on an owner without hardpoint follows the stored transform on every heartbeat
        Object *owner = new Object();
        Object *particle = new Object();
        Transform stored;
        stored.setPosition_p(Vector(3.0f, 4.0f, 5.0f));
        ClientEffectManager::addManagedParticleSystem(particle, owner, CrcLowerString::getEmpty(), stored, 10.0f, false);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), 1);
        CHECK(ClientEffectManager::getManagedParticleSystemObject(0) == particle);
        ClientEffectManager::sendHeartbeat(1.5f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), 1);
        CHECK(ClientEffectManager::getManagedParticleSystemTime(0) == 8.5f);
        CHECK(particle->getTransform_o2p().getPosition_p().x == 3.0f && particle->getTransform_o2p().getPosition_p().y == 4.0f && particle->getTransform_o2p().getPosition_p().z == 5.0f);

        // ---- the particle is deleted when its time is up (no soft terminate)
        ClientEffectManager::sendHeartbeat(8.5f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), 0);

        // ---- soft terminate without a ParticleEffectAppearance: deleted as soon as the time is up
        particle = new Object();
        ClientEffectManager::addManagedParticleSystem(particle, nullptr, CrcLowerString::getEmpty(), Transform::identity, 2.0f, true);
        ClientEffectManager::sendHeartbeat(1.0f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), 1);
        CHECK(ClientEffectManager::getManagedParticleSystemSoftTerminate(0));
        ClientEffectManager::sendHeartbeat(1.0f);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), 0);

        // ---- a missing hardpoint (owner without appearance) keeps the particle where it is
        particle = new Object();
        particle->setPosition_p(Vector(9.0f, 9.0f, 9.0f));
        const CrcLowerString hardpoint("muzzle");
        ClientEffectManager::addManagedParticleSystem(particle, owner, hardpoint, stored, 5.0f, false);
        ClientEffectManager::sendHeartbeat(0.5f);
        CHECK(particle->getTransform_o2p().getPosition_p().x == 9.0f);
        CHECK(ClientEffectManager::getManagedParticleSystemTime(0) == 4.5f);

        // ownership transfer: same owner is a no-op; the partition plane (n. p + d >= 0) selects by the stored transform position
        Object *newOwner = new Object();
        ClientEffectManager::transferOwnerShipOfAllClientEffects(owner, owner, nullptr, false);
        Plane behind(Vector(1.0f, 0.0f, 0.0f), -100.0f);    // x - 100 >= 0: the stored transform (x = 3) is on the negative side
        ClientEffectManager::transferOwnerShipOfAllClientEffects(owner, newOwner, &behind, false);
        ClientEffectManager::removeAllClientEffectsForObject(newOwner);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), 1);     // not transferred: the plane excluded it
        // remove everything of `owner`: the managed record is dropped, the particle object is only deleted when it is in the world
        ClientEffectManager::removeAllClientEffectsForObject(owner);
        CHECK_EQ(ClientEffectManager::getManagedParticleSystemCount(), 0);
        delete particle;     // not in the world: the manager leaves it alone (the original leaks it)

        // ---- lights: a record without a light is dropped on the first heartbeat (the light Watcher is null)
        ClientEffectManager::addManagedLight(nullptr, owner, CrcLowerString::getEmpty(), Transform::identity, 5.0f);
        CHECK_EQ(ClientEffectManager::getManagedLightCount(), 1);
        ClientEffectManager::sendHeartbeat(0.1f);
        CHECK_EQ(ClientEffectManager::getManagedLightCount(), 0);

        // ---- shaders are only stored
        ClientEffectManager::addManagerShader(nullptr, 1.0f);
        CHECK_EQ(ClientEffectManager::getManagedShaderCount(), 1);

        // ---- playClientEffect refuses null objects / cells and unknown templates
        const CrcLowerString name("clienteffect/missing.cef");
        CHECK(!ClientEffectManager::playClientEffect(name, static_cast<Object *>(nullptr), hardpoint));
        CHECK(!ClientEffectManager::playClientEffect(name, static_cast<Object *>(nullptr), Transform::identity));
        CHECK(!ClientEffectManager::playClientEffect(name, static_cast<const CellProperty *>(nullptr), Vector::zero, Vector::unitY));
        CHECK(!ClientEffectManager::playClientEffect(name, owner, hardpoint));          // template does not exist

        // ---- an effect without commands plays (nothing happens) and reports success
        std::vector<Cpap> none;
        g_files->write("clienteffect/empty.cef", buildCef(3, none, false));
        CHECK(ClientEffectManager::playClientEffect(CrcLowerString("clienteffect/empty.cef"), owner, CrcLowerString::getEmpty()));
        CHECK(ClientEffectManager::playClientEffect(CrcLowerString("clienteffect/empty.cef"), owner, Transform::identity));
        // the door's call through the PlayEffectHook (DoorObject::alter 0x129083a): the name a PersistentCrcString, not a CrcLowerString (0x523020 hands it to 0x5f4280 as a CrcString)
        CHECK(ClientEffectManager::playClientEffect(PersistentCrcString("clienteffect/empty.cef", true), owner, CrcLowerString::getEmpty()));
        CHECK_EQ(ClientEffectTemplateList::getTemplateCount(), 0);                         // the effects released the template again

        delete newOwner;
        delete owner;
        ClientEffectManager::remove();
        CHECK(!ClientEffectManager::isInstalled());
    }

    std::vector<std::string> g_boundSounds;
    bool boundLookup(const Object &, const CrcString &eventType, std::string &effectName)
    {
        const std::string e = eventType.getString();
        if (e == "ev_effect") { effectName = "clienteffect/empty.cef"; return true; }
        if (e == "ev_sound") { effectName = "sound/fx.snd"; return true; }
        if (e == "ev_voice") { effectName = "voice/line.snd"; return true; }
        if (e == "ev_other") { effectName = "xxx/other"; return true; }
        if (e == "ev_none") { effectName.clear(); return true; }
        return false;
    }
    void boundPlaySound(const char *name, const Vector &, const CellProperty *) { g_boundSounds.push_back(name); }

    void testEventManager()
    {
        std::printf("-- ClientEventManager\n");
        IffBuilder b;
        b.beginForm("ESDM");
        b.beginForm("0000");
        b.beginChunk("EMAP"); b.cstr("footstep"); b.cstr("grass"); b.cstr("clienteffect/step_grass.cef"); b.end();
        b.beginChunk("EMAP"); b.cstr("Footstep"); b.cstr("sand"); b.cstr("clienteffect/step_sand.cef"); b.end();
        b.beginChunk("EMAP"); b.cstr("blasterhit"); b.cstr("building"); b.cstr("clienteffect/hit_building.cef"); b.end();
        b.beginChunk("EMAP"); b.cstr("footstep"); b.cstr("grass"); b.cstr("clienteffect/step_grass_override.cef"); b.end();    // later entries replace
        b.end();
        b.end();
        g_files->write("misc/client_event_source_dest_map.iff", b.bytes());

        ClientEventManager::setFileSystem(&g_files->vfs());
        ClientEventManager::install();
        CHECK(ClientEventManager::isInstalled());
        CHECK_EQ(ClientEventManager::getSourceCount(), 2);       // footstep, blasterhit (names are lower cased)
        CHECK_EQ(ClientEventManager::getEntryCount(), 3);
        std::string effect;
        CHECK(ClientEventManager::lookup("footstep", "grass", effect) && effect == "clienteffect/step_grass_override.cef");
        CHECK(ClientEventManager::lookup("FOOTSTEP", "Sand", effect) && effect == "clienteffect/step_sand.cef");
        CHECK(!ClientEventManager::lookup("footstep", "water", effect));

        // an event without a mapping inserts empty entries (operator[]) and plays nothing
        CHECK(!ClientEventManager::playEvent(CrcLowerString("footstep"), CrcLowerString("water"), static_cast<const CellProperty *>(nullptr), Vector::zero, Vector::unitY));
        CHECK_EQ(ClientEventManager::getEntryCount(), 4);

        // playEvent on objects: null objects fail before anything else; the event binding comes from the ClientDataFile hook, which is unbound by default
        Object o;
        CHECK(!ClientEventManager::playEvent(CrcLowerString("fire"), static_cast<Object *>(nullptr), CrcLowerString::getEmpty()));
        CHECK(!ClientEventManager::playEvent(CrcLowerString("fire"), &o, static_cast<const Object *>(nullptr), CrcLowerString::getEmpty()));
        CHECK(!ClientEventManager::playEvent(CrcLowerString("fire"), static_cast<Object *>(nullptr), &o, CrcLowerString::getEmpty()));
        ClientEffectExternals::resetUnimplementedLog();
        CHECK(!ClientEventManager::playEvent(CrcLowerString("fire"), &o, CrcLowerString::getEmpty()));      // default hook: UNIMPLEMENTED, no client data
        CHECK_EQ(ClientEffectExternals::getUnimplementedCount(), 1);

        // with a ClientDataFile binding: 'c...' plays a client effect (success follows the effect), 's...' / 'v...' play a sound at the object, others fail
        ClientEffectExternals::hooks().getEffectForEvent = &boundLookup;
        ClientEffectExternals::hooks().playSound = &boundPlaySound;
        ClientEffectManager::install();
        std::vector<Cpap> none;
        g_files->write("clienteffect/empty.cef", buildCef(3, none, false));
        CHECK(ClientEventManager::playEvent(CrcLowerString("ev_effect"), &o, CrcLowerString::getEmpty()));              // transform version (empty hardpoint)
        CHECK(ClientEventManager::playEvent(CrcLowerString("ev_effect"), &o, &o, CrcLowerString("hold_r")));            // hardpoint version
        CHECK(ClientEventManager::playEvent(CrcLowerString("ev_sound"), &o, CrcLowerString::getEmpty()));
        CHECK(ClientEventManager::playEvent(CrcLowerString("ev_voice"), &o, CrcLowerString::getEmpty()));
        CHECK(g_boundSounds.size() == 2 && g_boundSounds[0] == "sound/fx.snd" && g_boundSounds[1] == "voice/line.snd");
        CHECK(!ClientEventManager::playEvent(CrcLowerString("ev_other"), &o, CrcLowerString::getEmpty()));
        CHECK(!ClientEventManager::playEvent(CrcLowerString("ev_none"), &o, CrcLowerString::getEmpty()));
        CHECK(!ClientEventManager::playEvent(CrcLowerString("ev_unbound"), &o, CrcLowerString::getEmpty()));
        CrcLowerString name;
        ClientEventManager::getEffectName(CrcLowerString("ev_effect"), o, name);
        CHECK_STR(name.getString(), "clienteffect/empty.cef");
        ClientEventManager::getEffectName(CrcLowerString("ev_unbound"), o, name);
        CHECK(name.isEmpty());

        ClientEffectManager::remove();
        ClientEventManager::remove();
        CHECK(!ClientEventManager::isInstalled());
        installFakes();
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

    LooseFiles files("swg_effect_test");
    g_files = &files;
    ClientEffectTemplateList::setFileSystem(&files.vfs());
    ClientEffectTemplateList::install();
    installFakes();

    testTemplateVersions();
    testListFailures();
    testEffectFactories();
    testManagerBookkeeping();
    testEventManager();

    ClientEffectTemplateList::remove();
    std::printf("effect_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
