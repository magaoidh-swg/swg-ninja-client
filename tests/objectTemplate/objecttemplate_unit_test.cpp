// objecttemplate_unit_test -- behaviour of the object template core on synthetic, in-memory IFF files (no client assets needed).
//   CRC normalisation, CrcStringTable, DataResourceList registry, reference counting, parameter types
//   (single / range / die roll / weighted list / none), base-template fallback, delta types, list append, arrays,
//   struct lists, version flag, strict-mode diagnostics, corrupt input.
#include "OtTestSupport.h"
#include "CrcStringTable.h"
#include "SharedObjectTemplate.h"
#include "SharedObjectTemplateInterface.h"
#include "SharedStaticObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"
#include "SharedCreatureObjectTemplate.h"
#include "StructParam.h"
#include <algorithm>
#include <functional>

// ---- in-memory VFS ---------------------------------------------------------------------------------------------------------
static std::map<std::string, std::vector<uint8_t> > g_files;
static void putFile(const std::string &name, const std::vector<uint8_t> &bytes) { g_files[ObjectTemplateSupport::normalizeCrcString(name.c_str())] = bytes; }

// FORM STAT { [FORM DERV{XXXX base}] FORM <statVersion>{PCNT 0} FORM SHOT { [FORM DERV] FORM <shotVersion> { PCNT n, chunks } } }
static std::vector<uint8_t> statTemplate(const std::string &derv, int shotParamCount, const std::function<void(IffBuilder &)> &shotParams,
                                         const char *shotVersion = "0009", const char *statVersion = "0000")
{
    IffBuilder b;
    b.beginForm("STAT");
    if (!derv.empty()) { b.beginForm("DERV"); b.beginChunk("XXXX"); b.str(derv); b.end(); b.end(); }
    b.beginForm(statVersion); b.beginChunk("PCNT"); b.i32(0); b.end(); b.end();
    b.beginForm("SHOT");
    if (!derv.empty()) { b.beginForm("DERV"); b.beginChunk("XXXX"); b.str(derv); b.end(); b.end(); }
    b.beginForm(shotVersion);
    b.beginChunk("PCNT"); b.i32(shotParamCount); b.end();
    if (shotParams) shotParams(b);
    b.end();
    b.end();
    b.end();
    return b.bytes;
}

static void param(IffBuilder &b, const char *name, const std::function<void(IffBuilder &)> &payload)
{
    b.beginChunk("XXXX"); b.str(name); payload(b); b.end();
}

static const SharedStaticObjectTemplate *fetchStat(const char *name)
{
    const ObjectTemplate *t = ObjectTemplateList::fetch(name);
    return t ? dynamic_cast<const SharedStaticObjectTemplate *>(t) : 0;
}

static void testNormalizeAndCrc()
{
    using namespace ObjectTemplateSupport;
    CHECK_EQ_STR(normalizeCrcString("Object\\Creature//Player/./Shared_Human_Male.IFF"), "object/creature/player/shared_human_male.iff");
    CHECK_EQ_STR(normalizeCrcString("/leading/slash"), "leading/slash");
    CHECK_EQ_STR(normalizeCrcString("./x/../y.iff"), "x/y.iff");          // '.' after a slash or at the start is dropped
    CHECK_EQ_STR(normalizeCrcString("a.b.iff"), "a.b.iff");
    CHECK_EQ_STR(normalizeCrcString(""), "");
    // the CRC is the MSB-first CRC-32 of the normalised bytes: CRC-32/BZIP2 check value of "123456789"
    CHECK_EQ_INT(calculateCrc("123456789"), 0xFC891918u);
    CHECK_EQ_INT(calculateCrc(0), 0);
    CHECK_EQ_INT(normalizeAndCalculateCrc("A\\B"), calculateCrc("a/b"));
}

static void testCrcStringTable()
{
    using namespace ObjectTemplateSupport;
    const char *names[] = { "object/a/shared_a.iff", "object/b/shared_b.iff", "object/c/shared_c.iff", "object/d/shared_d.iff" };
    std::vector<std::pair<uint32_t, std::string> > v;      // sorted by CRC as in the real file
    for (size_t i = 0; i < 4; ++i) v.push_back(std::make_pair(calculateCrc(names[i]), std::string(names[i])));
    std::sort(v.begin(), v.end());
    IffBuilder b;
    b.beginForm("CSTB");
    b.beginForm("0000");
    b.beginChunk("DATA"); b.i32(4); b.end();
    b.beginChunk("CRCT"); for (size_t i = 0; i < 4; ++i) b.i32((int32_t)(i == 2 ? 0xdeadbeefu : v[i].first)); b.end();   // entry 2 deliberately wrong: CRCT contents are not trusted
    std::vector<uint8_t> block; std::vector<uint32_t> offs;
    for (size_t i = 0; i < 4; ++i) { offs.push_back((uint32_t)block.size()); block.insert(block.end(), v[i].second.begin(), v[i].second.end()); block.push_back(0); }
    b.beginChunk("STRT"); for (size_t i = 0; i < 4; ++i) b.i32((int32_t)offs[i]); b.end();
    b.beginChunk("STNG"); b.bytes.insert(b.bytes.end(), block.begin(), block.end()); b.end();
    b.end(); b.end();
    putFile("misc/test_crc_table.iff", b.bytes);

    CrcStringTable t("misc/test_crc_table.iff");
    CHECK_EQ_INT(t.getNumberOfEntries(), 4);
    CHECK_EQ_INT(t.getStoredCrcAt(2), 0xdeadbeefu);                  // as stored
    CHECK_EQ_INT(t.getCrcAt(2), v[2].first);                         // recomputed from the string
    for (size_t i = 0; i < 4; ++i)
    {
        CrcStringTable::ConstCharCrcString r = t.lookUp(v[i].second.c_str());
        CHECK(!r.isEmpty());
        CHECK_EQ_STR(r.text, v[i].second);
        CHECK_EQ_INT(r.crc, v[i].first);
        CHECK_EQ_STR(t.lookUp(v[i].first).text, v[i].second);
    }
    CHECK(t.lookUp("object/not/shared_there.iff").isEmpty());
    CHECK_EQ_INT(t.lookUp("object/not/shared_there.iff").crc, 0);
    CHECK(t.lookUp((uint32_t)0).isEmpty());
    CrcStringTable empty;
    CHECK(empty.lookUp("x").isEmpty());
    CrcStringTable missing("misc/does_not_exist.iff");
    CHECK_EQ_INT(missing.getNumberOfEntries(), 0);
    std::vector<const char *> all; t.getAllStrings(all);
    CHECK_EQ_INT(all.size(), 4);
}

static void testRegistry()
{
    typedef ObjectTemplateList::CreateDataResourceFunc Fn;
    Fn original = ObjectTemplateList::assignBinding(TAG_STR("ZZZZ"), &SharedStaticObjectTemplate::create);
    CHECK(original == 0);                                                      // none before
    Fn prev = ObjectTemplateList::assignBinding(TAG_STR("ZZZZ"), &SharedTangibleObjectTemplate::create);
    CHECK(prev == &SharedStaticObjectTemplate::create);                        // assignBinding returns the previous binding
    Fn removed = ObjectTemplateList::removeBinding(TAG_STR("ZZZZ"));
    CHECK(removed == &SharedTangibleObjectTemplate::create);
    CHECK(ObjectTemplateList::removeBinding(TAG_STR("ZZZZ")) == 0);
    // all 30 tags are registered by installAll
    CHECK_EQ_INT(SharedObjectTemplates::registrations().size(), 30);
    for (size_t i = 0; i < SharedObjectTemplates::registrations().size(); ++i)
    {
        const SharedObjectTemplates::Registration &r = SharedObjectTemplates::registrations()[i];
        Fn f = ObjectTemplateList::removeBinding(TAG_STR(r.tag));
        CHECK(f != 0);
        ObjectTemplateList::registerTemplate(TAG_STR(r.tag), f);              // put it back
    }
}

static void testParamTypesAndFallback()
{
    // base: scale=2.0, containerVolumeLimit=100, snapToTerrain=true, appearance "appearance\base_app.iff" (backslash fix)
    putFile("object/static/base/shared_base_t.iff", statTemplate("", 4, [](IffBuilder &b) {
        param(b, "scale", [](IffBuilder &p) { p.floatSingle(2.0f); });
        param(b, "containerVolumeLimit", [](IffBuilder &p) { p.intSingle(100); });
        param(b, "snapToTerrain", [](IffBuilder &p) { p.boolSingle(true); });
        param(b, "appearanceFilename", [](IffBuilder &p) { p.stringSingle("appearance\\base_app.iff"); });
    }));
    // derived: overrides scale, adds to the volume limit (delta '+'), objectName StringId, and a parameter name unknown to the loader
    putFile("object/static/shared_derived_t.iff", statTemplate("object/static/base/shared_base_t.iff", 4, [](IffBuilder &b) {
        param(b, "scale", [](IffBuilder &p) { p.floatSingle(3.5f); });
        param(b, "containerVolumeLimit", [](IffBuilder &p) { p.intSingle(5, '+'); });
        param(b, "objectName", [](IffBuilder &p) { p.u8(1); p.stringSingle("tbl"); p.stringSingle("idx"); });
        param(b, "someFutureParameter", [](IffBuilder &p) { p.u8(1); p.u8(2); p.u8(3); });
    }));

    const SharedStaticObjectTemplate *d = fetchStat("object/static/shared_derived_t.iff");
    CHECK(d != 0);
    if (!d) return;
    CHECK(d->getBaseTemplate() != 0);
    CHECK_EQ_STR(d->getBaseTemplate()->getName(), "object/static/base/shared_base_t.iff");
    CHECK_EQ_INT(d->getId(), TAG_STR("STAT"));
    CHECK_NEAR(d->getScale(), 3.5f);                                  // own value
    CHECK_EQ_INT(d->getContainerVolumeLimit(), 105);                   // base 100 + delta 5
    CHECK_EQ_INT(d->getSnapToTerrain(), 1);                            // from the base
    CHECK_EQ_STR(d->getAppearanceFilename(), "appearance/base_app.iff");   // backslashes in a ".iff" string are replaced
    CHECK_EQ_STR(d->getObjectName().table, "tbl");
    CHECK_EQ_STR(d->getObjectName().index, "idx");
    CHECK_EQ_STR(d->getSlotDescriptorFilename(), "");                  // defined nowhere -> default
    bool noted = false;
    for (size_t i = 0; i < ObjectTemplateSupport::missingParameters().size(); ++i)
        if (ObjectTemplateSupport::missingParameters()[i].find("slotDescriptorFilename") != std::string::npos) noted = true;
    CHECK(noted);

    // reference counts: fetching the derived template holds one ref on it and one on the base (through addReference) plus
    // the one the derived template owns for m_baseData
    const ObjectTemplate *base = d->getBaseTemplate();
    CHECK_EQ_INT(d->getReferenceCount(), 1);
    CHECK_EQ_INT(base->getReferenceCount(), 2);
    d->addReference();
    CHECK_EQ_INT(d->getReferenceCount(), 2);
    CHECK_EQ_INT(base->getReferenceCount(), 3);
    d->releaseReference();
    CHECK_EQ_INT(base->getReferenceCount(), 2);
    CHECK_EQ_INT(ObjectTemplateList::getLoadedCount(), 2);
    d->releaseReference();                                             // last reference: both templates are destroyed
    CHECK_EQ_INT(ObjectTemplateList::getLoadedCount(), 0);
    CHECK(!ObjectTemplateList::isLoaded("object/static/shared_derived_t.iff"));
    CHECK(!ObjectTemplateList::isLoaded("object/static/base/shared_base_t.iff"));
}

static void testDeltas()
{
    putFile("object/static/base/shared_delta_base.iff", statTemplate("", 2, [](IffBuilder &b) {
        param(b, "containerVolumeLimit", [](IffBuilder &p) { p.intSingle(100); });
        param(b, "scale", [](IffBuilder &p) { p.floatSingle(10.0f); });
    }));
    struct Case { const char *name; char delta; int iv; float fv; int expectI; float expectF; };
    const Case cases[] = {
        { "plus",   '+', 5,  2.5f, 105, 12.5f },
        { "minus",  '-', 5,  2.5f, 95,  7.5f },
        // percent deltas use the original's arithmetic: Integer base + __ftol(value *
        // 0.01f * base); 0.01f is 0.0099999998 so 20 * 0.01f * 100 = 19.9999996 truncates to 19 (the expression
        // base + base * (value / 100.0f) would give 120 / 80). Float: (value * 0.01f + 1) * base and base - value * 0.01f * base.
        { "pctup",  '=', 20, 20.0f, 119, 12.0f },
        { "pctdn",  '_', 20, 20.0f, 81,  8.0f },
        { "plain",  ' ', 7,  7.0f, 7, 7.0f },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        const Case c = cases[i];
        const std::string n = std::string("object/static/shared_delta_") + c.name + ".iff";
        putFile(n, statTemplate("object/static/base/shared_delta_base.iff", 2, [c](IffBuilder &b) {
            param(b, "containerVolumeLimit", [c](IffBuilder &p) { p.intSingle(c.iv, c.delta); });
            param(b, "scale", [c](IffBuilder &p) { p.floatSingle(c.fv, c.delta); });
        }));
        const SharedStaticObjectTemplate *t = fetchStat(n.c_str());
        CHECK(t != 0);
        if (!t) continue;
        CHECK_EQ_INT(t->getContainerVolumeLimit(), c.expectI);
        CHECK_NEAR(t->getScale(), c.expectF);
        t->releaseReference();
    }
    CHECK_EQ_INT(ObjectTemplateList::getLoadedCount(), 0);

    // enum parameters (containerType getter, gameObjectType, ...) have no delta handling in the
    // original: a '+' delta byte is stored but the getter returns the template's own value
    putFile("object/static/base/shared_enum_base.iff", statTemplate("", 1, [](IffBuilder &b) {
        param(b, "containerType", [](IffBuilder &p) { p.intSingle(3); });
    }));
    putFile("object/static/shared_enum_delta.iff", statTemplate("object/static/base/shared_enum_base.iff", 1, [](IffBuilder &b) {
        param(b, "containerType", [](IffBuilder &p) { p.intSingle(2, '+'); });
    }));
    {
        const SharedStaticObjectTemplate *t = fetchStat("object/static/shared_enum_delta.iff");
        CHECK(t != 0);
        if (t)
        {
            CHECK_EQ_INT(t->getContainerType(), 2);
            t->releaseReference();
        }
    }
    CHECK_EQ_INT(ObjectTemplateList::getLoadedCount(), 0);
}

static void testRangeDieRollWeighted()
{
    putFile("object/static/shared_multi.iff", statTemplate("", 6, [](IffBuilder &b) {
        // containerVolumeLimit: RANGE 10..20
        param(b, "containerVolumeLimit", [](IffBuilder &p) { p.u8(3); p.u8(' '); p.i32(10); p.i32(20); });
        // collisionMaterialFlags: DIE_ROLL 2 dice, 6 sides, base 3  -> min 5, max 15
        param(b, "collisionMaterialFlags", [](IffBuilder &p) { p.u8(4); p.u8(' '); p.i32(2); p.i32(6); p.i32(3); });
        // collisionActionFlags: WEIGHTED_LIST { 30: 111, 70: 222 }
        param(b, "collisionActionFlags", [](IffBuilder &p) { p.u8(2); p.u8(' '); p.i32(2); p.i32(30); p.u8(1); p.u8(' '); p.i32(111); p.i32(70); p.u8(1); p.u8(' '); p.i32(222); });
        // scale: RANGE 1.5 .. 2.5
        param(b, "scale", [](IffBuilder &p) { p.u8(3); p.u8(' '); p.f32(1.5f); p.f32(2.5f); });
        // snapToTerrain: weighted list of bools
        param(b, "snapToTerrain", [](IffBuilder &p) { p.u8(2); p.i32(2); p.i32(50); p.boolSingle(true); p.i32(50); p.boolSingle(false); });
        // surfaceType: NONE -> not loaded
        param(b, "surfaceType", [](IffBuilder &p) { p.u8(0); p.u8(' '); });
    }));
    const SharedStaticObjectTemplate *t = fetchStat("object/static/shared_multi.iff");
    CHECK(t != 0);
    if (!t) return;
    CHECK_EQ_INT(t->getContainerVolumeLimitMin(), 10);
    CHECK_EQ_INT(t->getContainerVolumeLimitMax(), 20);
    ObjectTemplateSupport::setRandomInt([](int lo, int hi) { return lo + (hi - lo) / 2; });
    CHECK_EQ_INT(t->getContainerVolumeLimit(), 15);                    // range roll through the hook
    CHECK_EQ_INT(t->getCollisionMaterialFlagsMin(), 5);                // base + numDice
    CHECK_EQ_INT(t->getCollisionMaterialFlagsMax(), 15);               // base + numDice * dieSides
    ObjectTemplateSupport::setRandomInt([](int, int) { return 20; });  // 20 <= 30 -> first entry
    CHECK_EQ_INT(t->getCollisionActionFlags(), 111);
    ObjectTemplateSupport::setRandomInt([](int, int) { return 31; });  // 31 - 30 > 0 -> second entry
    CHECK_EQ_INT(t->getCollisionActionFlags(), 222);
    ObjectTemplateSupport::setRandomInt([](int, int) { return 100; });
    CHECK_EQ_INT(t->getSnapToTerrain(), 0);
    ObjectTemplateSupport::setRandomInt(ObjectTemplateSupport::RandomIntFunc());
    CHECK_NEAR(t->getScaleMin(), 1.5f);
    CHECK_NEAR(t->getScaleMax(), 2.5f);
    CHECK_EQ_INT(t->getSurfaceType(), 0);                              // NONE: not loaded, no base -> default
    t->releaseReference();
}

static void testTangibleListsAndStructs()
{
    auto tangible = [](const std::string &derv, const std::function<void(IffBuilder &)> &stotParams, int stotCount) {
        IffBuilder b;
        b.beginForm("STOT");
        if (!derv.empty()) { b.beginForm("DERV"); b.beginChunk("XXXX"); b.str(derv); b.end(); b.end(); }
        b.beginForm("0009"); b.beginChunk("PCNT"); b.i32(stotCount); b.end();
        stotParams(b);
        b.end();
        b.beginForm("SHOT"); b.beginForm("0009"); b.beginChunk("PCNT"); b.i32(0); b.end(); b.end(); b.end();
        b.end();
        return b.bytes;
    };
    auto intList = [](IffBuilder &b, const char *name, bool append, std::vector<int> v) {
        b.beginChunk("XXXX"); b.str(name); b.u8(append ? 1 : 0); b.i32((int32_t)v.size());
        for (size_t i = 0; i < v.size(); ++i) b.intSingle(v[i]);
        b.end();
    };
    auto strList = [](IffBuilder &b, const char *name, bool append, std::vector<std::string> v) {
        b.beginChunk("XXXX"); b.str(name); b.u8(append ? 1 : 0); b.i32((int32_t)v.size());
        for (size_t i = 0; i < v.size(); ++i) b.stringSingle(v[i]);
        b.end();
    };
    // struct list: chunk[name, append, count, type=1, tag] FORM PCCV{...} chunk[type=1, tag] FORM ... chunk[]
    auto palette = [](IffBuilder &b, bool append, std::vector<std::pair<std::string, int> > v) {
        b.beginChunk("XXXX"); b.str("paletteColorCustomizationVariables"); b.u8(append ? 1 : 0); b.i32((int32_t)v.size());
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (i == 0) { b.u8(1); b.i32((int32_t)TAG_STR("PCCV")); b.end(); }
            b.beginForm("PCCV");
            b.beginChunk("PCNT"); b.i32(3); b.end();
            b.beginChunk("XXXX"); b.str("variableName"); b.stringSingle(v[i].first); b.end();
            b.beginChunk("XXXX"); b.str("palettePathName"); b.stringSingle("palette/x.pal"); b.end();
            b.beginChunk("XXXX"); b.str("defaultPaletteIndex"); b.intSingle(v[i].second); b.end();
            b.end();
            b.beginChunk("XXXX");                                    // continuation chunk: next element's header, or empty after the last
            if (i + 1 < v.size()) { b.u8(1); b.i32((int32_t)TAG_STR("PCCV")); b.end(); }
            else b.end();
        }
        if (v.empty()) b.end();
    };
    putFile("object/tangible/base/shared_tb.iff", tangible("", [&](IffBuilder &b) {
        intList(b, "socketDestinations", true, std::vector<int>{ 1, 2 });
        strList(b, "certificationsRequired", false, std::vector<std::string>{ "a" });
        palette(b, false, std::vector<std::pair<std::string, int> >{ std::make_pair("/private/index_color_0", 4) });
        param(b, "targetable", [](IffBuilder &p) { p.boolSingle(true); });
    }, 4));
    putFile("object/tangible/shared_td.iff", tangible("object/tangible/base/shared_tb.iff", [&](IffBuilder &b) {
        intList(b, "socketDestinations", true, std::vector<int>{ 3 });
        strList(b, "certificationsRequired", false, std::vector<std::string>{ "b", "c" });
        palette(b, true, std::vector<std::pair<std::string, int> >{ std::make_pair("/private/index_color_1", 9), std::make_pair("/private/index_color_2", 11) });
    }, 3));

    ObjectTemplateSupport::clearLoadProblems();
    ObjectTemplateSupport::setStrictLoad(true);
    const ObjectTemplate *t = ObjectTemplateList::fetch("object/tangible/shared_td.iff");
    ObjectTemplateSupport::setStrictLoad(false);
    CHECK(t != 0);
    for (size_t i = 0; i < ObjectTemplateSupport::loadProblems().size(); ++i) std::printf("  problem: %s\n", ObjectTemplateSupport::loadProblems()[i].c_str());
    CHECK_EQ_INT(ObjectTemplateSupport::loadProblems().size(), 0);
    const SharedTangibleObjectTemplate *d = t ? dynamic_cast<const SharedTangibleObjectTemplate *>(t) : 0;
    CHECK(d != 0);
    if (!d) return;
    CHECK_EQ_INT(d->getSocketDestinationsCount(), 3);                   // append: base {1,2} + own {3}
    CHECK_EQ_INT(d->getSocketDestinations(0), 1);
    CHECK_EQ_INT(d->getSocketDestinations(1), 2);
    CHECK_EQ_INT(d->getSocketDestinations(2), 3);
    CHECK_EQ_INT(d->getCertificationsRequiredCount(), 2);               // no append: own list replaces the base's
    CHECK_EQ_STR(d->getCertificationsRequired(0), "b");
    CHECK_EQ_STR(d->getCertificationsRequired(1), "c");
    CHECK_EQ_INT(d->getPaletteColorCustomizationVariablesCount(), 3);   // base 1 + own 2 (append)
    if (d->getPaletteColorCustomizationVariablesCount() == 3)
    {
        CHECK_EQ_STR(d->getPaletteColorCustomizationVariables(0)->getVariableName(), "/private/index_color_0");
        CHECK_EQ_INT(d->getPaletteColorCustomizationVariables(0)->getDefaultPaletteIndex(), 4);
        CHECK_EQ_STR(d->getPaletteColorCustomizationVariables(1)->getVariableName(), "/private/index_color_1");
        CHECK_EQ_INT(d->getPaletteColorCustomizationVariables(2)->getDefaultPaletteIndex(), 11);
        CHECK(d->getPaletteColorCustomizationVariables(3) == 0);
    }
    CHECK_EQ_INT(d->getTargetable(), 1);                                // inherited
    CHECK_EQ_INT(d->getRangedIntCustomizationVariablesCount(), 0);      // never defined: empty
    t->releaseReference();
    CHECK_EQ_INT(ObjectTemplateList::getLoadedCount(), 0);
}

static void testCreatureArrays()
{
    IffBuilder b;
    b.beginForm("SCOT");
    b.beginForm("0013"); b.beginChunk("PCNT"); b.i32(2); b.end();
    // acceleration: array of 2 floats, but the file carries 3 (the extra one is read and dropped)
    b.beginChunk("XXXX"); b.str("acceleration"); b.i32(3); b.floatSingle(1.0f); b.floatSingle(2.0f); b.floatSingle(99.0f); b.end();
    // speed: only 1 element present; element 1 stays unloaded
    b.beginChunk("XXXX"); b.str("speed"); b.i32(1); b.floatSingle(7.0f); b.end();
    b.end();
    b.beginForm("STOT"); b.beginForm("0009"); b.beginChunk("PCNT"); b.i32(0); b.end(); b.end();
    b.beginForm("SHOT"); b.beginForm("0009"); b.beginChunk("PCNT"); b.i32(0); b.end(); b.end(); b.end();
    b.end();
    b.end();
    putFile("object/creature/shared_arr.iff", b.bytes);
    ObjectTemplateSupport::clearLoadProblems();
    ObjectTemplateSupport::setStrictLoad(true);
    const ObjectTemplate *t = ObjectTemplateList::fetch("object/creature/shared_arr.iff");
    ObjectTemplateSupport::setStrictLoad(false);
    CHECK(t != 0);
    CHECK_EQ_INT(ObjectTemplateSupport::loadProblems().size(), 0);
    const SharedCreatureObjectTemplate *c = t ? dynamic_cast<const SharedCreatureObjectTemplate *>(t) : 0;
    CHECK(c != 0);
    if (!c) return;
    CHECK_EQ_INT(c->getTemplateVersion(), TAG_STR("0013"));
    CHECK_NEAR(c->getAcceleration(0), 1.0f);
    CHECK_NEAR(c->getAcceleration(1), 2.0f);
    CHECK_NEAR(c->getSpeed(0), 7.0f);
    CHECK_NEAR(c->getSpeed(1), 0.0f);                                   // not loaded, no base -> default
    CHECK_NEAR(c->getAcceleration(2), 0.0f);                            // out of range
    CHECK_EQ_INT(c->getAccelerationCount(), 2);
    t->releaseReference();
}

static void testVersionFlagAndBadInput()
{
    // STAT with a version form other than its current one (0000) -> m_versionOk == false (DataLint warning only; the template still loads)
    putFile("object/static/shared_oldver.iff", statTemplate("", 0, nullptr, "0009", "0001"));
    const SharedStaticObjectTemplate *a = fetchStat("object/static/shared_oldver.iff");
    CHECK(a != 0);
    if (a) { CHECK_EQ_INT(a->getTemplateVersion(), TAG_STR("0001")); CHECK(!a->isVersionOk()); a->releaseReference(); }
    putFile("object/static/shared_curver.iff", statTemplate("", 0, nullptr, "0009", "0000"));
    const SharedStaticObjectTemplate *b = fetchStat("object/static/shared_curver.iff");
    CHECK(b != 0);
    if (b) { CHECK_EQ_INT(b->getTemplateVersion(), TAG_STR("0000")); CHECK(b->isVersionOk()); b->releaseReference(); }

    // missing file, unknown root tag, not an IFF, truncated IFF: fetch returns 0 and does not crash
    ObjectTemplateSupport::clearLoadProblems();
    CHECK(ObjectTemplateList::fetch("object/static/shared_missing.iff") == 0);
    CHECK(ObjectTemplateList::fetch("") == 0);
    IffBuilder u; u.beginForm("QQQQ"); u.beginChunk("DATA"); u.i32(1); u.end(); u.end();
    putFile("object/static/shared_unknown_tag.iff", u.bytes);
    CHECK(ObjectTemplateList::fetch("object/static/shared_unknown_tag.iff") == 0);
    putFile("object/static/shared_garbage.iff", std::vector<uint8_t>{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 });
    CHECK(ObjectTemplateList::fetch("object/static/shared_garbage.iff") == 0);
    std::vector<uint8_t> trunc = statTemplate("", 1, [](IffBuilder &bb) { param(bb, "scale", [](IffBuilder &p) { p.floatSingle(1.0f); }); });
    trunc.resize(trunc.size() - 9);
    putFile("object/static/shared_trunc.iff", trunc);
    CHECK(ObjectTemplateList::fetch("object/static/shared_trunc.iff") == 0);
    CHECK(ObjectTemplateSupport::loadProblems().size() >= 3);
    CHECK_EQ_INT(ObjectTemplateList::getLoadedCount(), 0);

    // missing base template: warning only; the derived template loads with no base and uses defaults
    putFile("object/static/shared_orphan.iff", statTemplate("object/static/base/shared_does_not_exist.iff", 1, [](IffBuilder &bb) { param(bb, "scale", [](IffBuilder &p) { p.floatSingle(4.0f); }); }));
    ObjectTemplateSupport::clearLoadProblems();
    const SharedStaticObjectTemplate *o = fetchStat("object/static/shared_orphan.iff");
    CHECK(o != 0);
    if (o)
    {
        CHECK(o->getBaseTemplate() == 0);
        CHECK_NEAR(o->getScale(), 4.0f);
        bool warned = false;
        for (size_t i = 0; i < ObjectTemplateSupport::loadProblems().size(); ++i)
            if (ObjectTemplateSupport::loadProblems()[i].find("unable to load base template") != std::string::npos) warned = true;
        CHECK(warned);
        o->releaseReference();
    }

    // strict mode records unknown parameters and unread bytes; non-strict stays silent (the original exitChunk(true))
    putFile("object/static/shared_strict.iff", statTemplate("", 2, [](IffBuilder &bb) {
        param(bb, "bogusName", [](IffBuilder &p) { p.u8(1); });
        param(bb, "scale", [](IffBuilder &p) { p.floatSingle(1.0f); p.u8(7); p.u8(8); });     // two trailing non-zero bytes
    }));
    ObjectTemplateSupport::clearLoadProblems();
    const SharedStaticObjectTemplate *s1 = fetchStat("object/static/shared_strict.iff");
    CHECK(s1 != 0);
    CHECK_EQ_INT(ObjectTemplateSupport::loadProblems().size(), 0);
    if (s1) s1->releaseReference();
    ObjectTemplateSupport::setStrictLoad(true);
    const SharedStaticObjectTemplate *s2 = fetchStat("object/static/shared_strict.iff");
    ObjectTemplateSupport::setStrictLoad(false);
    CHECK(s2 != 0);
    CHECK_EQ_INT(ObjectTemplateSupport::loadProblems().size(), 3);   // unknown name, its unread byte, 2 trailing bytes of scale
    if (s2) s2->releaseReference();
}

static void testInterfaceAndMisc()
{
    struct Impl : SharedObjectTemplateInterface
    {
        SharedObjectTemplate const *getSharedTemplate(Object const *) const { return 0; }
        bool isShipObject(Object const *) const { return true; }
        uint32_t getShipChassisType(Object const *) const { return 7; }
        uint32_t getShipComponentCrc(Object const *, int slot) const { return (uint32_t)slot * 2; }
    } impl;
    SharedObjectTemplateInterface &i = impl;
    CHECK(i.isShipObject(0));
    CHECK_EQ_INT(i.getShipChassisType(0), 7);
    CHECK_EQ_INT(i.getShipComponentCrc(0, 21), 42);
    // createObject is not implemented: it must say so instead of faking an object
    ObjectTemplateSupport::clearUnimplementedReports();
    putFile("object/static/shared_obj.iff", statTemplate("", 0, nullptr));
    const SharedStaticObjectTemplate *t = fetchStat("object/static/shared_obj.iff");
    CHECK(t != 0);
    if (t)
    {
        CHECK(t->createObject() == 0);
        bool reported = false;
        for (size_t k = 0; k < ObjectTemplateSupport::unimplementedReports().size(); ++k)
            if (ObjectTemplateSupport::unimplementedReports()[k].find("createObject") != std::string::npos) reported = true;
        CHECK(reported);
        CHECK(t->derivesFrom("object/static/shared_obj.iff"));
        CHECK(!t->derivesFrom("object/static/other.iff"));
        t->releaseReference();
    }
}

int main()
{
    ObjectTemplateSupport::setFileOpener([](const std::string &n, std::vector<uint8_t> &out) {
        std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(ObjectTemplateSupport::normalizeCrcString(n.c_str()));
        if (it == g_files.end()) return false;
        out = it->second;
        return true;
    });
    SharedObjectTemplates::installAll();
    ObjectTemplateList::install(false);

    testNormalizeAndCrc();
    testCrcStringTable();
    testRegistry();
    testParamTypesAndFallback();
    testDeltas();
    testRangeDieRollWeighted();
    testTangibleListsAndStructs();
    testCreatureArrays();
    testVersionFlagAndBadInput();
    testInterfaceAndMisc();

    CHECK_EQ_INT(ObjectTemplateList::getLoadedCount(), 0);
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
