// services_unit_test -- behaviour tests of the sharedUtility services.
//
// Expected values are written out by hand here; they are NOT produced by running the implementation.
#include "Fatal.h"
#include "CachedFileManager.h"
#include "Callback.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "ConfigSharedUtility.h"
#include "ExitChain.h"
#include "FileName.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "InteriorLayoutReaderWriter.h"
#include "LocalMachineOptionManager.h"
#include "MemoryBlockManager.h"
#include "OptionManager.h"
#include "PerThreadData.h"
#include "SetupSharedUtilityServices.h"
#include "TestSupport.h"
#include "WorldSnapshotReaderWriter.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace iffw;

// ---------------------------------------------------------------------------------------------------------------------
static void testFileName()
{
    CHECK(strcmp(FileName::getTableEntry(FileName::P_object).path, "object/") == 0 && strcmp(FileName::getTableEntry(FileName::P_object).ext, "iff") == 0, "object entry");
    CHECK(strcmp(FileName::getTableEntry(FileName::P_animation).path, "animation") == 0, "animation has no slash");
    CHECK(strcmp(FileName::getTableEntry(FileName::P_texture).ext, "dds") == 0, "texture dds");

    {   // Path constructor: prefix and extension are added unless already present
        FileName a(FileName::P_object, "weapon/blaster");           CHECK(strcmp(a, "object/weapon/blaster.iff") == 0, "[%s]", a.getString());
        FileName b(FileName::P_object, "object/weapon/blaster.iff"); CHECK(strcmp(b, "object/weapon/blaster.iff") == 0, "[%s]", b.getString());
        FileName c(FileName::P_texture, "ui/x");                     CHECK(strcmp(c, "texture/ui/x.dds") == 0, "[%s]", c.getString());
        FileName d(FileName::P_none, "anything.bin");                CHECK(strcmp(d, "anything.bin") == 0, "[%s]", d.getString());
        FileName e(FileName::P_shader, "foo", "xyz");                CHECK(strcmp(e, "shader/foo.xyz") == 0, "[%s]", e.getString());
        FileName f(FileName::P_terrain, "tatooine");                 CHECK(strcmp(f, "terrain/tatooine") == 0, "empty table extension: [%s]", f.getString());
        FileName g(FileName::P_terrain, "tatooine", "trn");          CHECK(strcmp(g, "terrain/tatooine.trn") == 0, "[%s]", g.getString());
        FileName h(FileName::P_sample, "sound.sam", "sam");          CHECK(strcmp(h, "sample/sound.sam") == 0, "extension already present: [%s]", h.getString());
        // the extension test needs filename longer than extension+1 characters
        FileName i(FileName::P_music, "a.mus");                      CHECK(strcmp(i, "music/a.mus") == 0, "[%s]", i.getString());
        FileName j(FileName::P_music, ".mus");                       CHECK(strcmp(j, "music/.mus.mus") == 0, "name too short for the dedupe test: [%s]", j.getString());
        FileName k(FileName::P_animationMap, "animationmap/walk");   CHECK(strcmp(k, "animationmap/walk.map") == 0, "[%s]", k.getString());
        FileName l(FileName::P_animation, "animation/run");          CHECK(strcmp(l, "animation/run") == 0, "prefix without slash [%s]", l.getString());
        FileName m(FileName::P_animation, "walk");                   CHECK(strcmp(m, "animationwalk") == 0, "prefix is concatenated verbatim [%s]", m.getString());
    }
    {   // (path, filename, ext)
        FileName a("a/b", "file", "ext");   CHECK(strcmp(a, "a/b/file.ext") == 0, "[%s]", a.getString());
        FileName b("", "file", "ext");      CHECK(strcmp(b, "file.ext") == 0, "[%s]", b.getString());
        FileName c("dir", "file");          CHECK(strcmp(c, "dir/file") == 0, "[%s]", c.getString());
        FileName d("dir", "file", "");      CHECK(strcmp(d, "dir/file") == 0, "[%s]", d.getString());
    }
    {   // set / copy semantics
        FileName a("first");   CHECK(strcmp(a, "first") == 0, "ctor(name)");
        a.set("second/name.x"); CHECK(strcmp(a, "second/name.x") == 0, "set");
        a.stripPathAndExt();    CHECK(strcmp(a, "name") == 0, "[%s]", a.getString());
    }
    {   // static strippers (buffer semantics: strncpy zero padding)
        char b1[] = "appearance/mesh/foo.msh";
        FileName::stripPathAndExt(b1, (int)strlen(b1));
        CHECK(strcmp(b1, "foo") == 0, "[%s]", b1);
        CHECK(b1[4] == 0 && b1[22] == 0, "zero padded to nameBufferLength");

        char b2[] = "a\\b\\c.d.e";
        FileName::stripPathAndExt(b2, (int)strlen(b2));
        CHECK(strcmp(b2, "c") == 0, "first dot after the last separator wins [%s]", b2);

        char b3[] = "noseparator.ext";
        FileName::stripPathAndExt(b3, (int)strlen(b3));
        CHECK(strcmp(b3, "noseparator") == 0, "[%s]", b3);

        char b4[] = "dir/file.ext";
        FileName::stripPath(b4, (int)strlen(b4) + 1);
        CHECK(strcmp(b4, "file.ext") == 0, "[%s]", b4);

        char b5[] = "justname";
        FileName::stripPath(b5, (int)strlen(b5) + 1);
        CHECK(strcmp(b5, "justname") == 0, "[%s]", b5);

        char b6[] = "object/creature/droid.iff";
        FileName::stripSpecificPathAndExt(FileName::P_object, b6, (int)strlen(b6));
        CHECK(strcmp(b6, "creature/droid") == 0, "[%s]", b6);

        char b7[] = "texture/ui/button.dds";
        FileName::stripSpecificPathAndExt(FileName::P_object, b7, (int)strlen(b7));
        CHECK(strcmp(b7, "texture/ui/button.dds") == 0, "wrong prefix: untouched [%s]", b7);

        char b8[] = "object/x.wrong";
        FileName::stripSpecificPathAndExt(FileName::P_object, b8, (int)strlen(b8));
        CHECK(strcmp(b8, "object/x.wrong") == 0, "wrong extension: untouched [%s]", b8);

        char b9[] = "terrain/tatooine";
        FileName::stripSpecificPathAndExt(FileName::P_terrain, b9, (int)strlen(b9));
        CHECK(strcmp(b9, "tatooine") == 0, "empty extension: only the prefix goes [%s]", b9);

        char b10[] = "terrain/tatooine.trn";
        FileName::stripSpecificPathAndExt(FileName::P_terrain, b10, (int)strlen(b10));
        CHECK(strcmp(b10, "terrain/tatooine.trn") == 0, "empty table extension but the name has one: untouched [%s]", b10);

        FileName viaMember("object/a/b.iff");
        viaMember.stripSpecificPathAndExt(FileName::P_object);
        CHECK(strcmp(viaMember, "a/b") == 0, "[%s]", viaMember.getString());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    struct Recorder : CallbackReceiver
    {
        std::vector<int> *log;
        int id;
        Recorder(std::vector<int> *l, int i) : log(l), id(i) {}
        virtual void performCallback() { log->push_back(id); }
    };
}

static void testCallback()
{
    MemoryBlockManager::install(false);
    CHECK(!Callback::isInstalled(), "not installed yet");
    Callback::install();
    CHECK(Callback::isInstalled(), "installed");
#if !defined(_ITERATOR_DEBUG_LEVEL) || _ITERATOR_DEBUG_LEVEL == 0
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
    CHECK(Callback::getMemoryBlockManager()->getElementSize() == 0x14, "element size");          // the original's 0x14 (sizeof(Callback))
#endif
#else
    CHECK(Callback::getMemoryBlockManager()->getElementSize() == static_cast<int>(sizeof(Callback)), "element size");   // debug containers are larger
#endif
    CHECK(strcmp(Callback::getMemoryBlockManager()->getName(), "Callback memoryBlockManager") == 0, "manager name");
    CHECK(Callback::getMemoryBlockManager()->getAllocatedCount() == 0, "nothing allocated");

    Callback *cb = new Callback();
    CHECK(Callback::getMemoryBlockManager()->getAllocatedCount() == 1, "one block element in use");
    CHECK(cb->getReferenceCount() == 0, "refcount starts at 0");

    std::vector<int> log;
    Recorder r1(&log, 1), r2(&log, 2), r3(&log, 3);
    cb->performCallback();
    CHECK(log.empty(), "no receivers: nothing fires");

    cb->attachReceiver(r1);
    cb->attachReceiver(r2);
    cb->attachReceiver(r3);
    cb->performCallback();
    CHECK(log.size() == 3 && log[0] == 1 && log[1] == 2 && log[2] == 3, "fires in attach order");

    log.clear();
    cb->attachReceiver(r2);                          // attached twice -> fires twice
    cb->performCallback();
    CHECK(log.size() == 4 && log[0] == 1 && log[1] == 2 && log[2] == 3 && log[3] == 2, "duplicates fire twice");

    log.clear();
    cb->detachReceiver(r2);                          // std::remove: every equal pointer goes
    cb->performCallback();
    CHECK(log.size() == 2 && log[0] == 1 && log[1] == 3, "detach removes all copies, keeps order");

    cb->detachReceiver(r2);                          // not attached: no effect
    CHECK(cb->getNumberOfReceivers() == 2, "detaching an unknown receiver does nothing");

    cb->fetch();
    cb->fetch();
    CHECK(cb->getReferenceCount() == 2, "fetch increments");
    cb->release();
    CHECK(cb->getReferenceCount() == 1 && Callback::getMemoryBlockManager()->getAllocatedCount() == 1, "release keeps it alive while count >= 1");
    cb->release();
    CHECK(Callback::getMemoryBlockManager()->getAllocatedCount() == 0, "last release destroys and returns the block");

    // release on a fresh object (count 0 -> -1 < 1): destroyed immediately
    Callback *c2 = new Callback();
    c2->release();
    CHECK(Callback::getMemoryBlockManager()->getAllocatedCount() == 0, "release at count 0 destroys");

    // receivers that detach themselves while the callback runs must not crash
    struct SelfDetach : CallbackReceiver
    {
        Callback *c; int *fired;
        SelfDetach(Callback *cc, int *f) : c(cc), fired(f) {}
        virtual void performCallback() { ++*fired; c->detachReceiver(*this); }
    };
    Callback *c3 = new Callback();
    int fired = 0;
    SelfDetach sd(c3, &fired);
    c3->attachReceiver(sd);
    c3->performCallback();
    c3->performCallback();
    CHECK(fired == 1, "self-detach fires once");
    c3->fetch();
    c3->release();

    Callback::remove();
    CHECK(!Callback::isInstalled(), "removed");
}

// ---------------------------------------------------------------------------------------------------------------------
static void testConfigSharedUtility()
{
    ConfigSharedUtility::installDefaults();
    CHECK(!ConfigSharedUtility::getDisableFileCaching(), "default disableFileCaching false");
    CHECK(strcmp(ConfigSharedUtility::getUseCacheFile(), "") == 0, "default cache is the empty string");
    CHECK(ConfigSharedUtility::getChunkSize() == 32, "default chunkSize 0x20");
    CHECK(!ConfigSharedUtility::getLogOptionManager(), "default logOptionManager false");

    ConfigFile cfg;
    cfg.loadString("[SharedUtility]\n\tdisableFileCaching=1\n\tcache=misc/cache.iff\n\tchunkSize=64\n\tlogOptionManager=true\n", ".");
    ConfigSharedUtility::install(cfg);
    CHECK(ConfigSharedUtility::getDisableFileCaching(), "disableFileCaching");
    CHECK(strcmp(ConfigSharedUtility::getUseCacheFile(), "misc/cache.iff") == 0, "cache key");
    CHECK(ConfigSharedUtility::getChunkSize() == 64, "chunkSize");
    CHECK(ConfigSharedUtility::getLogOptionManager(), "logOptionManager");
    ConfigSharedUtility::installDefaults();
}

// ---------------------------------------------------------------------------------------------------------------------
static std::string optionFile(const std::string &chunks, const char *version = "0002")
{
    return form("OPTN", form(version, chunks));
}
static std::string boolChunk(bool v, const char *section, const char *name)
{
    std::string p; p += (char)(v ? 1 : 0); cstr(p, section); cstr(p, name); return chunk("BOOL", p);
}
static std::string fltChunk(float v, const char *section, const char *name)
{
    std::string p; lef(p, v); cstr(p, section); cstr(p, name); return chunk("FLT ", p);
}
static std::string intChunk(int v, const char *section, const char *name)
{
    std::string p; le32(p, (uint32_t)v); cstr(p, section); cstr(p, name); return chunk("INT ", p);
}
static std::string strChunk(const char *v, const char *section, const char *name)
{
    std::string p; cstr(p, v); cstr(p, section); cstr(p, name); return chunk("STDS", p);
}
static std::string uniChunk(const std::u16string &v, const char *section, const char *name)
{
    std::string p; le32(p, (uint32_t)v.size()); for (size_t i = 0; i < v.size(); ++i) le16(p, v[i]); cstr(p, section); cstr(p, name); return chunk("UNIS", p);
}

static void testOptionManager()
{
    UtilityDiag::setRecording(true);
    LayeredProvider prov;
    IffSource::setProvider(&prov);
    OptionManager::setConfigFile(0);
    OptionManager::setOptionManagersEnabled(true);

    // --- registration without a saved file keeps the incoming value
    {
        OptionManager m;
        bool b = true; float f = 2.5f; int i = -7; std::string s = "abc"; std::u16string u = u"uni";
        m.registerOption(b, "Sec", "b"); m.registerOption(f, "Sec", "f"); m.registerOption(i, "Sec", "i");
        m.registerOption(s, "Sec", "s"); m.registerOption(u, "Sec", "u");
        CHECK(b && f == 2.5f && i == -7 && s == "abc" && u == u"uni", "defaults unchanged");
        CHECK(m.getNumberOfRegisteredOptions() == 5, "five registered");
    }

    // --- saved file loaded AFTER registration overwrites the variables
    prov.files["opt.iff"] = optionFile(boolChunk(false, "Sec", "b") + fltChunk(9.0f, "Sec", "f") + intChunk(42, "Sec", "i") +
                                       strChunk("hello", "Sec", "s") + uniChunk(u"wideé", "Sec", "u"));
    {
        OptionManager m;
        bool b = true; float f = 2.5f; int i = -7; std::string s = "abc"; std::u16string u = u"uni";
        m.registerOption(b, "Sec", "b"); m.registerOption(f, "Sec", "f"); m.registerOption(i, "Sec", "i");
        m.registerOption(s, "Sec", "s"); m.registerOption(u, "Sec", "u");
        m.load("opt.iff");
        CHECK(!b && f == 9.0f && i == 42 && s == "hello" && u == u"wideé", "load applies saved values (b=%d f=%g i=%d s=%s)", b, f, i, s.c_str());
        CHECK(m.getNumberOfSavedOptions() == 5, "five saved");
    }

    // --- loaded BEFORE registration: registerOption picks the saved value (findXxx)
    {
        OptionManager m;
        m.load("opt.iff");
        bool b = true; float f = 2.5f; int i = -7; std::string s = "abc"; std::u16string u = u"uni";
        m.registerOption(b, "Sec", "b"); m.registerOption(f, "Sec", "f"); m.registerOption(i, "Sec", "i");
        m.registerOption(s, "Sec", "s"); m.registerOption(u, "Sec", "u");
        CHECK(!b && f == 9.0f && i == 42 && s == "hello" && u == u"wideé", "register after load takes the saved value");
        CHECK(m.findFloat("Sec", "f", 1.0f) == 9.0f, "findFloat saved");
        CHECK(m.findFloat("Sec", "missing", 1.5f) == 1.5f, "findFloat default");
        CHECK(m.findFloat("Other", "f", 1.5f) == 1.5f, "findFloat section is part of the key");
    }

    // --- type, section and name must all match
    {
        OptionManager m;
        float f = 1.0f; int i = 5; bool b = true;
        m.registerOption(f, "Sec", "i");       // saved "i" is an INT: a float registration with the same name is not touched
        m.registerOption(i, "Sec", "f");       // saved "f" is a FLT
        m.registerOption(b, "Other", "b");     // different section
        m.load("opt.iff");
        CHECK(f == 1.0f && i == 5 && b, "mismatching type/section leave the variable alone");
    }

    // --- later duplicates win when applying the list; findXxx (register after load) takes the FIRST
    prov.files["dup.iff"] = optionFile(intChunk(1, "S", "n") + intChunk(2, "S", "n"));
    {
        OptionManager m;
        int n = 0;
        m.registerOption(n, "S", "n");
        m.load("dup.iff");
        CHECK(n == 2, "load-after-register: last duplicate wins (%d)", n);
        OptionManager m2;
        m2.load("dup.iff");
        int n2 = 0;
        m2.registerOption(n2, "S", "n");
        CHECK(n2 == 1, "register-after-load: first duplicate wins (%d)", n2);
    }

    // --- unknown chunks are skipped, loading continues
    prov.files["unk.iff"] = optionFile(chunk("WHAT", "xxxx") + intChunk(11, "S", "after"));
    {
        OptionManager m;
        int v = 0;
        m.registerOption(v, "S", "after");
        m.load("unk.iff");
        CHECK(v == 11, "unknown chunk skipped (%d)", v);
    }

    // --- old version: warning, nothing loaded
    prov.files["old.iff"] = optionFile(intChunk(3, "S", "n"), "0001");
    {
        UtilityDiag::resetRecorded();
        OptionManager m;
        int n = 0;
        m.registerOption(n, "S", "n");
        m.load("old.iff");
        CHECK(n == 0 && m.getNumberOfSavedOptions() == 0, "version 0001 not loaded");
        CHECK(UtilityDiag::recordedWarnings().size() == 1 &&
              UtilityDiag::recordedWarnings()[0] == "OptionManager::load: detected old version (not 0002), skipping load...", "warning text");
    }
    // --- newer / bogus versions: silently nothing
    prov.files["new.iff"] = optionFile(intChunk(3, "S", "n"), "0003");
    prov.files["notopt.iff"] = form("XXXX", form("0002", intChunk(3, "S", "n")));
    {
        UtilityDiag::resetRecorded();
        OptionManager m;
        int n = 0;
        m.registerOption(n, "S", "n");
        m.load("new.iff");
        m.load("notopt.iff");
        m.load("does-not-exist.iff");
        CHECK(n == 0 && UtilityDiag::recordedWarnings().empty(), "unsupported files load nothing, no warning");
    }

    // --- corrupt data (size beyond the end) is ignored without touching state
    {
        std::string bad = optionFile(intChunk(3, "S", "n"));
        bad.resize(bad.size() - 3);
        prov.files["bad.iff"] = bad;
        OptionManager m;
        int n = 0;
        m.registerOption(n, "S", "n");
        m.load("bad.iff");
        CHECK(n == 0, "truncated file ignored");
    }

    // --- ConfigFile beats the saved value, which beats the default; Unicode strings ignore the config
    {
        ConfigFile cfg;
        cfg.loadString("[Sec]\n\tb=1\n\tf=3.25\n\ti=77\n\ts=fromcfg\n\tu=ignored\n", ".");
        OptionManager::setConfigFile(&cfg);
        OptionManager m;
        m.load("opt.iff");
        bool b = false; float f = 0; int i = 0; std::string s; std::u16string u = u"default";
        m.registerOption(b, "Sec", "b"); m.registerOption(f, "Sec", "f"); m.registerOption(i, "Sec", "i");
        m.registerOption(s, "Sec", "s"); m.registerOption(u, "Sec", "u");
        CHECK(b && f == 3.25f && i == 77 && s == "fromcfg", "config file wins over the saved option (b=%d f=%g i=%d s=%s)", b, f, i, s.c_str());
        CHECK(u == u"wideé", "Unicode option has no config override");
        bool absent = true;
        m.registerOption(absent, "Sec", "not-in-config");
        CHECK(absent, "key missing in both: default");
        CHECK(m.findFloat("Sec", "f", 0.0f) == 3.25f, "findFloat also consults the config");
        OptionManager::setConfigFile(0);
    }

    // --- save: byte layout (FORM OPTN / FORM 0002, chunk = value, section, name)
    {
        OptionManager m;
        bool b = true; float f = 0.5f; int i = 3; std::string s = "txt"; std::u16string u = u"ab";
        m.registerOption(b, "A", "b"); m.registerOption(f, "A", "f"); m.registerOption(i, "B", "i");
        m.registerOption(s, "B", "s"); m.registerOption(u, "C", "u");
        const char *path = "services_test_options.iff";
        m.save(path);
        FILE *fp = fopen(path, "rb");
        std::string bytes;
        if (fp) { char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) bytes.append(buf, n); fclose(fp); }
        remove(path);
        const std::string expected = optionFile(boolChunk(true, "A", "b") + fltChunk(0.5f, "A", "f") + intChunk(3, "B", "i") +
                                                strChunk("txt", "B", "s") + uniChunk(u"ab", "C", "u"));
        CHECK(bytes == expected, "save writes exactly the documented stream (%zu vs %zu bytes)", bytes.size(), expected.size());

        // and the result loads back into a fresh manager
        prov.files["roundtrip.iff"] = bytes;
        OptionManager m2;
        bool b2 = false; float f2 = 0; int i2 = 0; std::string s2; std::u16string u2;
        m2.registerOption(b2, "A", "b"); m2.registerOption(f2, "A", "f"); m2.registerOption(i2, "B", "i");
        m2.registerOption(s2, "B", "s"); m2.registerOption(u2, "C", "u");
        m2.load("roundtrip.iff");
        CHECK(b2 && f2 == 0.5f && i2 == 3 && s2 == "txt" && u2 == u"ab", "round trip");
    }

    // --- disabled managers neither load nor save
    {
        OptionManager::setOptionManagersEnabled(false);
        OptionManager m;
        int n = 0;
        m.registerOption(n, "S", "n");
        m.load("dup.iff");
        CHECK(n == 0, "disabled: load is a no-op");
        const char *path = "services_test_disabled.iff";
        m.save(path);
        FILE *fp = fopen(path, "rb");
        CHECK(fp == nullptr, "disabled: save writes nothing");
        if (fp) { fclose(fp); remove(path); }
        OptionManager::setOptionManagersEnabled(true);
    }

    // --- Local / CurrentUser wrappers
    {
        prov.files["swgemu_machineoptions.iff"] = optionFile(fltChunk(0.25f, "SharedUtility/WorldSnapshot", "detailLevelBias") + intChunk(1234, "ClientGraphics", "windowX"));
        CHECK(!LocalMachineOptionManager::isInstalled(), "local not installed");
        LocalMachineOptionManager::install();
        CHECK(LocalMachineOptionManager::isInstalled(), "local installed");
        int windowX = -1; float bias = 1.0f;
        LocalMachineOptionManager::registerOption(windowX, "ClientGraphics", "windowX");
        LocalMachineOptionManager::registerOption(bias, "SharedUtility/WorldSnapshot", "detailLevelBias");
        CHECK(windowX == 1234 && bias == 0.25f, "install loads swgemu_machineoptions.iff (%d, %g)", windowX, bias);
        CHECK(LocalMachineOptionManager::findFloat("SharedUtility/WorldSnapshot", "detailLevelBias", 9.0f) == 0.25f, "findFloat wrapper");
        LocalMachineOptionManager::remove();
        CHECK(!LocalMachineOptionManager::isInstalled() && LocalMachineOptionManager::getManager() == nullptr, "local removed");

        CurrentUserOptionManager::install();
        CHECK(CurrentUserOptionManager::isInstalled(), "user installed");
        int v = 5;
        CurrentUserOptionManager::registerOption(v, "S", "n");
        CurrentUserOptionManager::save();                         // empty file name: nothing is written
        CHECK(CurrentUserOptionManager::getFileName().empty(), "no file name yet");
        CurrentUserOptionManager::setFileName("");                // empty: ignored
        CHECK(CurrentUserOptionManager::getFileName().empty(), "empty name ignored");
        prov.files["user.opt"] = optionFile(intChunk(99, "S", "n"));
        CurrentUserOptionManager::setFileName("user.opt");        // stores the name and loads
        CHECK(CurrentUserOptionManager::getFileName() == "user.opt" && v == 99, "setFilename loads (%d)", v);
        CurrentUserOptionManager::remove();
        CHECK(!CurrentUserOptionManager::isInstalled(), "user removed");
    }

    IffSource::setProvider(nullptr);
    UtilityDiag::setRecording(false);
}

// ---------------------------------------------------------------------------------------------------------------------
static int s_cachedCount = 0;
static std::vector<std::string> s_cached;
static void recordCached(const char *name) { ++s_cachedCount; s_cached.push_back(name); }

static int64_t s_fakeNow = 0;
static int64_t s_fakeStep = 0;
static bool fakeFreq(int64_t *f) { *f = 1000; return true; }
static bool fakeCounter(int64_t *c) { *c = s_fakeNow; s_fakeNow += s_fakeStep; return true; }
static void fakeSleep(unsigned) {}
static const Clock::Platform s_fakePlatform = { &fakeFreq, &fakeCounter, &fakeSleep };

static void testCachedFileManager()
{
    UtilityDiag::setRecording(true);
    Clock::setPlatform(&s_fakePlatform);
    s_fakeNow = 0; s_fakeStep = 0;
    Clock::install(false, false);

    LayeredProvider prov;
    std::string names;
    const char *list[] = { "texture/a.dds", "texture/missing.dds", "object/b.iff", "shader/c.sht" };
    for (size_t i = 0; i < 4; ++i) { names += list[i]; names += '\0'; }
    prov.files["cache/list.iff"] = form("CACH", chunk("0000", names));
    prov.files["texture/a.dds"] = "x";
    prov.files["object/b.iff"] = "x";
    prov.files["shader/c.sht"] = "x";
    IffSource::setProvider(&prov);

    // disabled by the caller / by config: no state, no exit-chain entry needed
    ConfigFile cfg;
    cfg.loadString("[SharedUtility]\n\tcache=cache/list.iff\n", ".");
    ConfigSharedUtility::install(cfg);
    CachedFileManager::install(false);
    CHECK(CachedFileManager::donePreloading() && CachedFileManager::getFilenamesLength() == 0, "allowFileCaching=false: nothing loaded");
    CHECK(CachedFileManager::getPercentDone() == 100, "no list: 100%%");

    ConfigFile cfgOff;
    cfgOff.loadString("[SharedUtility]\n\tcache=cache/list.iff\n\tdisableFileCaching=1\n", ".");
    ConfigSharedUtility::install(cfgOff);
    CachedFileManager::install(true);
    CHECK(CachedFileManager::donePreloading(), "disableFileCaching: nothing loaded");

    ConfigSharedUtility::install(cfg);
    CachedFileManager::setCacheFileFunction(&recordCached);
    CachedFileManager::install(true);
    CHECK(CachedFileManager::getCacheFileName() == "cache/list.iff", "cache file name remembered");
    CHECK(CachedFileManager::getFilenamesLength() == names.size(), "name block length %zu", CachedFileManager::getFilenamesLength());
    CHECK(!CachedFileManager::donePreloading() && CachedFileManager::getPercentDone() == 0, "not started: 0%%");

    // each timeMs() call advances the fake clock by 400 ms: slices of ~2-3 names
    s_fakeStep = 400;
    CachedFileManager::preloadSomeAssets();
    const size_t afterFirst = CachedFileManager::getCurrentPosition();
    CHECK(afterFirst > 0 && afterFirst < names.size(), "one slice does part of the work (pos %zu)", afterFirst);
    CHECK(CachedFileManager::getPercentDone() == (unsigned)(afterFirst * 100 / names.size()), "percent = pos*100/len");
    int guard = 0;
    while (!CachedFileManager::donePreloading() && guard++ < 10)
        CachedFileManager::preloadSomeAssets();
    CHECK(CachedFileManager::donePreloading(), "finished");
    CHECK(s_cached.size() == 3 && s_cached[0] == "texture/a.dds" && s_cached[1] == "object/b.iff" && s_cached[2] == "shader/c.sht",
          "only names that exist are cached, in list order (%zu)", s_cached.size());
    CHECK(CachedFileManager::getFilenamesLength() == 0 && CachedFileManager::getCurrentPosition() == 0, "name block released");
    CHECK(CachedFileManager::getPercentDone() == 100, "100%% after completion");
    CachedFileManager::preloadSomeAssets();                           // no-op when done
    CHECK(s_cached.size() == 3, "idempotent when done");

    // remove() frees the name block
    CachedFileManager::install(true);
    CachedFileManager::remove();
    CHECK(CachedFileManager::donePreloading() && CachedFileManager::getFilenamesLength() == 0, "remove clears the state");

    // without a cache hook the names are consumed and UNIMPLEMENTED is reported once
    UtilityDiag::resetRecorded();
    CachedFileManager::setCacheFileFunction(nullptr);
    CachedFileManager::install(true);
    s_fakeStep = 1;
    CachedFileManager::preloadSomeAssets();
    CHECK(CachedFileManager::donePreloading(), "consumed without a hook");
    CHECK(UtilityDiag::recordedUnimplemented().size() == 1, "UNIMPLEMENTED reported once (%zu)", UtilityDiag::recordedUnimplemented().size());
    CachedFileManager::remove();

    IffSource::setProvider(nullptr);
    ConfigSharedUtility::installDefaults();
    Clock::remove();
    Clock::setPlatform(nullptr);
    UtilityDiag::setRecording(false);
}

// ---------------------------------------------------------------------------------------------------------------------
static Transform makeTransform(float yawRadians, float x, float y, float z)
{
    Transform t;
    t.yaw_l(yawRadians);
    t.setPosition_p(x, y, z);
    return t;
}

static void testWorldSnapshot()
{
    MemoryBlockManager::install(false);
    PersistentCrcString::install();
    LayeredProvider prov;
    IffSource::setProvider(&prov);
    LocalMachineOptionManager::install();      // Node::install registers detailLevelBias there
    CHECK(!WorldSnapshotReaderWriter::Node::isInstalled(), "node manager not yet");
    WorldSnapshotReaderWriter::Node::install();
    CHECK(WorldSnapshotReaderWriter::Node::isInstalled(), "node manager installed");
    MemoryBlockManager *mbm = WorldSnapshotReaderWriter::Node::getMemoryBlockManager();
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
    CHECK(mbm->getElementSize() == 0x60 && strcmp(mbm->getName(), "WorldSnapshotReaderWriter::Node memoryBlockManager") == 0, "node block manager parameters");
#endif

    {
        WorldSnapshotReaderWriter ws;
        CHECK(ws.getNumberOfNodes() == 0 && ws.getTotalNumberOfNodes() == 0 && ws.getNumberOfObjectTemplateNames() == 0, "empty");

        const Transform t1 = makeTransform(0.5f, 10.0f, 20.0f, 30.0f);
        const Transform t2 = makeTransform(-1.0f, 1.0f, 2.0f, 3.0f);
        ConstCharCrcString dummy("x");
        TemporaryCrcString nameA("object/building/a.iff", true), nameB("object/cell/b.iff", true), nameA2("OBJECT\\building\\a.iff", true);
        ws.addObject(100, 0, nameA, 0, t1, 64.0f, 0xCAFEBABEu);
        ws.addObject(101, 100, nameB, 1, t2, 8.0f, 0);
        ws.addObject(102, 100, nameB, 2, t2, 8.0f, 0);
        ws.addObject(103, 101, nameA2, 0, t1, 4.0f, 0);       // same normalised name -> same index
        ws.addObject(200, 0, nameB, -1, t2, 1.0f, 0);

        CHECK(ws.getNumberOfNodes() == 2, "two roots");
        CHECK(ws.getTotalNumberOfNodes() == 5, "five nodes in total (%d)", ws.getTotalNumberOfNodes());
        CHECK(ws.getNumberOfObjectTemplateNames() == 2, "two distinct template names (%d)", ws.getNumberOfObjectTemplateNames());
        CHECK(strcmp(ws.getObjectTemplateName(0), "object/building/a.iff") == 0 && strcmp(ws.getObjectTemplateName(1), "object/cell/b.iff") == 0, "name table order");

        const WorldSnapshotReaderWriter::Node *root = ws.getNode(0);
        CHECK(root->getNetworkIdInt() == 100 && root->getNumberOfNodes() == 2 && root->getParent() == nullptr, "root");
        CHECK(root->getPortalLayoutCrc() == 0xCAFEBABEu && root->getRadius() == 64.0f && root->getObjectTemplateNameIndex() == 0, "root fields");
        CHECK(root->getTotalNumberOfNodes() == 4, "subtree size");
        const WorldSnapshotReaderWriter::Node *cell1 = root->getNode(0);
        CHECK(cell1->getNetworkIdInt() == 101 && cell1->getContainedByNetworkIdInt() == 100 && cell1->getCellIndex() == 1 && cell1->getParent() == root, "child links");
        CHECK(cell1->getNode(0)->getNetworkIdInt() == 103 && cell1->getNode(0)->getObjectTemplateNameIndex() == 0, "grandchild uses the shared name index");
        CHECK(memcmp(&root->getTransform_p(), &t1, sizeof(Transform)) == 0, "transform stored verbatim");

        CHECK(ws.find(102) != nullptr && ws.find(102)->getNetworkIdInt() == 102, "find");
        CHECK(ws.find(999) == nullptr, "find unknown");
        ws.removeNode(102);
        CHECK(ws.find(102) == nullptr, "removed node is not found");
        CHECK(ws.getTotalNumberOfNodes() == 5, "removeNode only marks: the tree is unchanged");
        ws.removeNode(31337);                                     // unknown id: nothing

        // unknown container is fatal
        CHECK_FATAL(ws.addObject(300, 777, nameA, 0, t1, 1.0f, 0), "Contained object 300 with unknown container 777!");

        // in-world flags
        root->addToWorld();
        CHECK(root->isInWorld(), "addToWorld");
        ws.removeFromWorld();
        CHECK(!root->isInWorld() && !cell1->isInWorld(), "removeFromWorld");

        // save -> load round trip
        IffWriter w;
        ws.save(w);
        CHECK(w.isBalanced(), "writer balanced");
        prov.files["snapshot/unit.ws"] = std::string(w.data().begin(), w.data().end());
        WorldSnapshotReaderWriter back;
        CHECK(back.load("unit"), "load by scene name");
        CHECK(back.getNumberOfNodes() == 2 && back.getTotalNumberOfNodes() == 5 && back.getNumberOfObjectTemplateNames() == 2, "round trip counts");
        CHECK(back.find(103) != nullptr && back.find(103)->getParent() == back.find(101), "round trip structure");
        CHECK(back.find(100)->getPortalLayoutCrc() == 0xCAFEBABEu && back.find(100)->getRadius() == 64.0f, "round trip fields");
        const Vector p = back.find(100)->getTransform_p().getPosition_p();
        CHECK(p.x == 10.0f && p.y == 20.0f && p.z == 30.0f, "position survives");
        // rotation survives within float precision (it goes through a quaternion)
        double maxDelta = 0;
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c)
            maxDelta = std::max(maxDelta, (double)std::fabs(back.find(100)->getTransform_p().matrix[r][c] - t1.matrix[r][c]));
        CHECK(maxDelta < 1e-5, "rotation round trip delta %g", maxDelta);

        CHECK(!back.load("no-such-scene"), "missing scene returns false");
        CHECK(back.getTotalNumberOfNodes() == 5, "failed load leaves the data untouched");

        // loading again replaces the old tree
        CHECK(back.load("unit") && back.getTotalNumberOfNodes() == 5, "reload");
        back.clear();
        CHECK(back.getNumberOfNodes() == 0 && back.getNumberOfObjectTemplateNames() == 0 && back.find(100) == nullptr, "clear");
    }
    CHECK(mbm->getAllocatedCount() == 0, "all nodes returned to the block manager (%d)", mbm->getAllocatedCount());

    // WSNP version 0000 loads nothing; unknown version loads nothing
    {
        prov.files["snapshot/v0.ws"] = form("WSNP", form("0000", ""));
        prov.files["snapshot/v9.ws"] = form("WSNP", form("0009", chunk("JUNK", "x")));
        WorldSnapshotReaderWriter a;
        CHECK(a.load("v0") && a.getNumberOfNodes() == 0, "0000 -> empty");
        CHECK(a.load("v9") && a.getNumberOfNodes() == 0, "0009 -> empty");
    }

    // detail level bias: registered option, callback, sphere
    {
        CHECK(WorldSnapshotReaderWriter::Node::getDetailLevelBias() == 0.0f, "default bias 0");
        static int s_changed = 0;
        struct CB { static void changed() { ++s_changed; } };
        WorldSnapshotReaderWriter::Node::setDetailLevelChangedFunction(&CB::changed);
        WorldSnapshotReaderWriter::Node::setDetailLevelBias(0.5f);
        CHECK(s_changed == 1 && WorldSnapshotReaderWriter::Node::getDetailLevelBias() == 0.5f, "setDetailLevelBias fires the callback");

        WorldSnapshotReaderWriter ws;
        const Transform t = makeTransform(0, 1.0f, 2.0f, 3.0f);
        TemporaryCrcString n("object/x.iff", true);
        ws.addObject(1, 0, n, 0, t, 100.0f, 0);
        ws.addObject(2, 0, n, 0, t, 512.0f, 0);
        ws.addObject(3, 0, n, 0, t, 600.0f, 0);

        const WorldSnapshotReaderWriter::Node *a = ws.getNode(0);
        Sphere s = a->getSphere();
        // r + (512 - r) * bias = 100 + 412 * 0.5 = 306
        CHECK(s.getRadius() == 306.0f && s.getCenter().x == 1.0f && s.getCenter().y == 2.0f && s.getCenter().z == 3.0f, "sphere bias 0.5: %g", s.getRadius());
        CHECK(ws.getNode(1)->getSphere().getRadius() == 512.0f, "radius 512 is not blended");
        CHECK(ws.getNode(2)->getSphere().getRadius() == 600.0f, "radius > 512 is not blended");
        WorldSnapshotReaderWriter::Node::setDetailLevelBias(2.0f);   // clamp to 1
        CHECK(a->getSphere().getRadius() == 512.0f, "bias clamped to 1");
        WorldSnapshotReaderWriter::Node::setDetailLevelBias(-3.0f);  // clamp to 0
        CHECK(a->getSphere().getRadius() == 100.0f, "bias clamped to 0");
        WorldSnapshotReaderWriter::Node::setDetailLevelChangedFunction(nullptr);
        WorldSnapshotReaderWriter::Node::setDetailLevelBias(0.0f);

        // computeDistanceSquaredTo = |p - c|^2 - r^2
        a->computeDistanceSquaredTo(Vector(4.0f, 6.0f, 3.0f));            // (3,4,0) -> 25 - 10000
        CHECK(a->getDistanceSquaredTo() == 25.0f - 10000.0f, "distanceSquaredTo %g", a->getDistanceSquaredTo());

        // spatial handle
        int dummy = 0;
        a->setSpatialSubdivisionHandle(&dummy);
        CHECK(a->getSpatialSubdivisionHandle() == &dummy, "handle stored");
        ws.removeNode(1);
        CHECK(a->getSpatialSubdivisionHandle() == nullptr && a->isDeleted(), "setDeleted clears the handle");
    }
    CHECK(mbm->getAllocatedCount() == 0, "no leaked nodes");

    // the detailLevelBias option is registered with LocalMachineOptionManager (saved value picked up at install time is not
    // possible here because Node::install ran after the manager had loaded; the registration itself is checked via save)
    WorldSnapshotReaderWriter::Node::remove();
    CHECK(!WorldSnapshotReaderWriter::Node::isInstalled(), "node manager removed");
    LocalMachineOptionManager::remove();
    IffSource::setProvider(nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
static void testInteriorLayout()
{
    PersistentCrcString::install();
    LayeredProvider prov;
    IffSource::setProvider(&prov);
    {
        InteriorLayoutReaderWriter il;
        const Transform ta = makeTransform(0.25f, 1.0f, 2.0f, 3.0f);
        const Transform tb = makeTransform(1.25f, -4.0f, 5.0f, 6.0f);
        il.addObject("r2", "object/tangible/table.iff", ta);
        il.addObject("r1", "object/tangible/chair.iff", tb);
        il.addObject("r2", "object/tangible/chair.iff", tb);
        il.addObject("R1", "object/tangible/lamp.iff", ta);        // cell names are normalised -> same cell as "r1"
        CHECK(il.getNumberOfCellNames() == 2 && il.getNumberOfObjects() == 4, "two cells, four objects");
        TemporaryCrcString r1("r1", true), r2("r2", true), r3("r3", true);
        CHECK(il.hasCellName(r1) && il.hasCellName(r2) && !il.hasCellName(r3), "hasCellName");
        CHECK(il.getNumberOfObjects(r1) == 2 && il.getNumberOfObjects(r2) == 2 && il.getNumberOfObjects(r3) == 0, "per cell counts");
        CHECK(strcmp(il.getObjectTemplateName(r1, 1).getString(), "object/tangible/lamp.iff") == 0, "objects keep insertion order");
        CHECK(memcmp(&il.getTransform_o2p(r2, 0), &ta, sizeof(Transform)) == 0, "transform");
        CHECK(il.getObjectTemplateName(r3, 0).isEmpty(), "missing cell -> empty name");
        CHECK(memcmp(&il.getTransform_o2p(r3, 0), &Transform::identity, sizeof(Transform)) == 0, "missing cell -> identity");

        // cells are ordered by (crc, string): the two names must come back in that order
        const CrcString &c0 = il.getCellName(0);
        const CrcString &c1 = il.getCellName(1);
        CHECK(c0 < c1, "getCellName iterates in CrcString order");

        std::vector<const CrcString *> names;
        il.getObjectTemplateNames(names);
        CHECK(names.size() == 3, "three distinct template names (%zu)", names.size());

        CHECK(il.save("services_test_layout.lay"), "save");
        FILE *fp = fopen("services_test_layout.lay", "rb");
        std::string bytes;
        if (fp) { char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) bytes.append(buf, n); fclose(fp); }
        remove("services_test_layout.lay");
        CHECK(bytes.size() > 12 && bytes.compare(0, 4, "FORM") == 0 && bytes.compare(8, 4, "INLY") == 0, "FORM INLY");
        prov.files["lay.lay"] = bytes;

        InteriorLayoutReaderWriter back;
        CHECK(back.load("lay.lay"), "load");
        CHECK(back.getNumberOfCellNames() == 2 && back.getNumberOfObjects() == 4, "round trip counts");
        CHECK(back.getNumberOfObjects(r1) == 2 && strcmp(back.getObjectTemplateName(r1, 0).getString(), "object/tangible/chair.iff") == 0, "round trip content");
        CHECK(memcmp(&back.getTransform_o2p(r1, 0), &tb, sizeof(Transform)) == 0, "round trip transform (bit exact: raw floats)");
        CHECK(!back.load("missing.lay"), "missing file");
        back.clear();
        CHECK(back.getNumberOfObjects() == 0 && back.getNumberOfCellNames() == 0, "clear");
        CHECK_FATAL(back.addObject("c", nullptr, ta), "");
    }
    IffSource::setProvider(nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
static void testSetup()
{
    LayeredProvider prov;
    prov.files["swgemu_machineoptions.iff"] = optionFile(fltChunk(0.75f, "SharedUtility/WorldSnapshot", "detailLevelBias"));
    IffSource::setProvider(&prov);
    static int dtSteps = 0;
    struct S { static void dataTables() { ++dtSteps; } };
    ConfigFile cfg;
    cfg.loadString("[SharedUtility]\n\tdisableFileCaching=1\n", ".");
    SetupSharedUtilityServices::install(cfg, true, &S::dataTables);
    CHECK(dtSteps == 1, "data table step runs between the two halves");
    CHECK(ConfigSharedUtility::getDisableFileCaching(), "config installed first");
    CHECK(LocalMachineOptionManager::isInstalled() && CurrentUserOptionManager::isInstalled(), "option managers installed");
    CHECK(WorldSnapshotReaderWriter::Node::isInstalled() && Callback::isInstalled(), "node + callback installed");
    CHECK(WorldSnapshotReaderWriter::Node::getDetailLevelBias() == 0.75f, "detailLevelBias comes from the machine options file (%g)", WorldSnapshotReaderWriter::Node::getDetailLevelBias());
    ExitChain::run();      // runs every remove() registered by the steps
    CHECK(!LocalMachineOptionManager::isInstalled() && !CurrentUserOptionManager::isInstalled(), "exit chain removed the option managers");
    CHECK(!WorldSnapshotReaderWriter::Node::isInstalled() && !Callback::isInstalled(), "exit chain removed node + callback");
    IffSource::setProvider(nullptr);
    OptionManager::setConfigFile(0);
    ConfigSharedUtility::installDefaults();
}

int main()
{
    FoundationDebug::setThrowOnFatal(true);   // UtilityDiag::fatal forwards to Fatal(): make it throw FatalException (retired throwing adapter)
    PerThreadData::install();
    testFileName();
    testCallback();
    testConfigSharedUtility();
    testOptionManager();
    testCachedFileManager();
    testWorldSnapshot();
    testInteriorLayout();
    testSetup();
    printf("services_unit_test: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
