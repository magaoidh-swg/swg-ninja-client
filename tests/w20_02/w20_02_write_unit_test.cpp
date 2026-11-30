// w20_02_write_unit_test -- the authoring side of the animation template types on SYNTHETIC data.
//
// What is tested (all expected bytes are built by hand with Synth::IffBuilder from the layouts the original write functions produce, NOT with the
// IffWriter under test):
//   * the base class defaults (supportsWriting = false, write = nothing, getConstUiFactory = null, garbageCollect = nothing),
//   * write / supportsWriting of YWAT, AGAT, TSCL, SSAT, SPAT, PBAT, DRAT, PXAT with its
//     two priority factories, and TransformMask::write, including the rule that a child that does not support writing is skipped,
//   * write(load(write(x))) == write(x) through the real loaders (the writer and the loader agree on every layout),
//   * garbageCollect (vtable slot 5) of every type: which children it reaches (PBAT reaches none), the proxy dropping its cached target, LogicalAnimationTableTemplate entries and
//     LogicalAnimationTableTemplateList::garbageCollect,
//   * the LogicalAnimationTableTemplate entry writer (FORM ANIM { INFO { name }, <template> }),
//   * the ui factory ownership (setUiFactory deletes the previous one, the type's remove deletes the registered one).
#include "ActionGeneratorSkeletalAnimationTemplate.h"
#include "AnimationPriorityMap.h"
#include "AnimationStateHierarchyTemplateList.h"
#include "Crc.h"
#include "DirectionSkeletalAnimationTemplate.h"
#include "EditableAnimationStateHierarchyTemplate.h"
#include "Fatal.h"
#include "IffWriter.h"
#include "LogicalAnimationTableTemplate.h"
#include "LogicalAnimationTableTemplateList.h"
#include "PerThreadData.h"
#include "PriorityBlendAnimationTemplate.h"
#include "ProxySkeletalAnimationTemplate.h"
#include "Random.h"
#include "SetupClientSkeletalAnimation.h"
#include "SetupStateGraph.h"
#include "SkeletalAnimationTemplate.h"
#include "SpeedSkeletalAnimationTemplate.h"
#include "StringSelectorSkeletalAnimationTemplate.h"
#include "SyntheticAnimations.h"
#include "TimeScaleSkeletalAnimationTemplate.h"
#include "TransformMask.h"
#include "VariantsTestSupport.h"
#include "YawSkeletalAnimationTemplate.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

// ---------------------------------------------------------------------------------------------------------------- virtual files
static std::map<std::string, std::vector<uint8_t> > g_files;
static bool mapReader(const char *path, std::vector<uint8_t> &bytes)
{
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
    if (it == g_files.end())
        return false;
    bytes = it->second;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------- the child test double
// FORM WTST { INFO { int32 id } }: a template that supports writing (or pretends not to), writes itself as that form and counts the calls it gets.
namespace
{
    class WritableTemplate : public SkeletalAnimationTemplate
    {
    public:
        explicit WritableTemplate(int id, bool writable = true, const CrcString &name = CrcLowerString::getEmpty()) : SkeletalAnimationTemplate(name), m_id(id), m_writable(writable) {}
        virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &, const TransformNameMap &) const { return nullptr; }
        virtual bool supportsWriting() const { return m_writable; }
        virtual void write(IffWriter &iff) const
        {
            ++writeCalls;
            iff.insertForm(TAG_STR("WTST"));
            iff.insertChunk(TAG_STR("INFO"));
            iff.insertChunkData<int32_t>(m_id);
            iff.exitChunk();
            iff.exitForm();
        }
        virtual void garbageCollect() const { ++gcCalls; }
        int id() const { return m_id; }
        mutable int writeCalls = 0;
        mutable int gcCalls = 0;
    protected:
        virtual ~WritableTemplate() {}
    private:
        int  m_id;
        bool m_writable;
    };

    SkeletalAnimationTemplate *createWritable(const CrcLowerString &name, Iff &iff)
    {
        SkelIff::enterForm(iff, TAG_STR("WTST"));
        SkelIff::enterChunk(iff, TAG_STR("INFO"));
        const int id = static_cast<int>(iff.read_int32());
        SkelIff::exitChunk(iff);
        SkelIff::exitForm(iff);
        return new WritableTemplate(id, true, name);       // the list keys named templates by the template's own name
    }

    void expectWritable(Synth::IffBuilder &w, int id)
    {
        w.beginForm("WTST");
        w.beginChunk("INFO");
        w.i32(id);
        w.endChunk();
        w.endForm();
    }

    std::vector<uint8_t> writeToBytes(const SkeletalAnimationTemplate &t, bool &balanced)
    {
        IffWriter w;
        t.write(w);
        balanced = w.isBalanced();
        return w.data();
    }

    // the oracle for the CRC ordered containers: ascending CRC of the (lower case) name, then the text
    std::vector<std::string> crcOrder(std::vector<std::string> names)
    {
        std::sort(names.begin(), names.end(), [](const std::string &a, const std::string &b)
        {
            const uint32_t ca = Crc::calculate(a.c_str());
            const uint32_t cb = Crc::calculate(b.c_str());
            return ca != cb ? ca < cb : std::strcmp(a.c_str(), b.c_str()) < 0;
        });
        return names;
    }

    // reload the bytes through the real loaders and write them again: the second write is identical to the first
    void checkRewrite(const std::vector<uint8_t> &bytes, const char *what)
    {
        Iff iff(bytes);
        const SkeletalAnimationTemplate *const reloaded = SkeletalAnimationTemplateList::fetch(iff);
        if (!reloaded)
        {
            ++g_failures;
            std::printf("FAIL reload of %s returned null\n", what);
            return;
        }
        bool balanced = false;
        const std::vector<uint8_t> again = writeToBytes(*reloaded, balanced);
        ++g_checks;
        if (!(balanced && again == bytes))
        {
            ++g_failures;
            std::printf("FAIL write(load(write(x))) differs for %s (%zu vs %zu bytes)\n", what, again.size(), bytes.size());
        }
        reloaded->release();
    }

    struct CountingFactory : public SkeletalAnimationTemplateUiFactory
    {
        explicit CountingFactory(int *counter) : m_counter(counter) {}
        virtual ~CountingFactory() { ++*m_counter; }
        int *m_counter;
    };
}

// ---------------------------------------------------------------------------------------------------------------- base class defaults
static void testBaseDefaults()
{
    VariantsTest::Params params;
    VariantsTest::ScriptedTemplate *const base = new VariantsTest::ScriptedTemplate(params, "base");
    base->fetch();
    CHECK(!base->supportsWriting());
    IffWriter w;
    base->write(w);
    CHECK(w.data().empty() && w.isBalanced());
    CHECK(base->getConstUiFactory() == nullptr);
    base->garbageCollect();                                                // nothing to observe: it must simply return
    base->release();
}

// ---------------------------------------------------------------------------------------------------------------- YWAT
static void testYaw()
{
    YawSkeletalAnimationTemplate *const yaw = new YawSkeletalAnimationTemplate();
    yaw->fetch();
    CHECK(yaw->supportsWriting());

    bool balanced = false;
    {   // nothing set: both forms, no children
        Synth::IffBuilder e;
        e.beginForm("YWAT"); e.beginForm("0000"); e.endForm(); e.endForm();
        CHECK(writeToBytes(*yaw, balanced) == e.bytes() && balanced);
    }

    WritableTemplate *const left = new WritableTemplate(1);
    WritableTemplate *const right = new WritableTemplate(2);
    WritableTemplate *const none = new WritableTemplate(3, false);         // a child that cannot be written is skipped
    yaw->setYawLeftAnimationTemplate(left);
    yaw->setYawRightAnimationTemplate(right);
    yaw->setNoYawAnimationTemplate(none);

    Synth::IffBuilder e;
    e.beginForm("YWAT"); e.beginForm("0000");
    e.beginForm("YNEG"); expectWritable(e, 1); e.endForm();
    e.beginForm("YPOS"); expectWritable(e, 2); e.endForm();
    e.endForm(); e.endForm();
    const std::vector<uint8_t> bytes = writeToBytes(*yaw, balanced);
    CHECK(bytes == e.bytes() && balanced);
    CHECK(left->writeCalls == 1 && right->writeCalls == 1 && none->writeCalls == 0);
    checkRewrite(bytes, "YWAT");

    yaw->garbageCollect();                                                 // all three children, writable or not
    CHECK(left->gcCalls == 1 && right->gcCalls == 1 && none->gcCalls == 1);

    {   // only the "none" child set
        YawSkeletalAnimationTemplate *const onlyNone = new YawSkeletalAnimationTemplate();
        onlyNone->fetch();
        WritableTemplate *const n = new WritableTemplate(8);
        onlyNone->setNoYawAnimationTemplate(n);
        Synth::IffBuilder e2;
        e2.beginForm("YWAT"); e2.beginForm("0000"); e2.beginForm("NONE"); expectWritable(e2, 8); e2.endForm(); e2.endForm(); e2.endForm();
        CHECK(writeToBytes(*onlyNone, balanced) == e2.bytes());
        onlyNone->release();
    }
    yaw->release();
}

// ---------------------------------------------------------------------------------------------------------------- AGAT
static void testActionGenerator()
{
    ActionGeneratorSkeletalAnimationTemplate *const ag = new ActionGeneratorSkeletalAnimationTemplate();
    ag->fetch();
    CHECK(ag->supportsWriting());
    bool balanced = false;
    {   // defaults 5 / 20, no actions, no loop
        Synth::IffBuilder e;
        e.beginForm("AGAT"); e.beginForm("0000");
        e.beginChunk("INFO"); e.f32(5.0f); e.f32(20.0f); e.endChunk();
        e.endForm(); e.endForm();
        CHECK(writeToBytes(*ag, balanced) == e.bytes() && balanced);
    }

    ag->setActionElapsedTimesForTesting(2.5f, 7.75f);
    ag->addNewAction(CrcLowerString("Wave"), 1.0f);
    ag->addNewAction(CrcLowerString("shrug"), 3.0f);
    WritableTemplate *const loop = new WritableTemplate(5);
    ag->setLoopingSkeletalAnimationTemplate(loop);

    Synth::IffBuilder e;
    e.beginForm("AGAT"); e.beginForm("0000");
    e.beginChunk("INFO"); e.f32(2.5f); e.f32(7.75f); e.endChunk();
    e.beginChunk("ACTN"); e.i16(2); e.str("wave"); e.f32(1.0f); e.str("shrug"); e.f32(3.0f); e.endChunk();       // names are lower cased by CrcLowerString; vector order
    e.beginForm("LOOP"); expectWritable(e, 5); e.endForm();
    e.endForm(); e.endForm();
    const std::vector<uint8_t> bytes = writeToBytes(*ag, balanced);
    CHECK(bytes == e.bytes() && balanced);
    checkRewrite(bytes, "AGAT");

    ag->garbageCollect();                                                  // the looping template
    CHECK(loop->gcCalls == 1);

    {   // a looping template that cannot be written is not written
        ActionGeneratorSkeletalAnimationTemplate *const other = new ActionGeneratorSkeletalAnimationTemplate();
        other->fetch();
        other->setLoopingSkeletalAnimationTemplate(new WritableTemplate(6, false));
        Synth::IffBuilder e2;
        e2.beginForm("AGAT"); e2.beginForm("0000");
        e2.beginChunk("INFO"); e2.f32(5.0f); e2.f32(20.0f); e2.endChunk();
        e2.endForm(); e2.endForm();
        CHECK(writeToBytes(*other, balanced) == e2.bytes());
        other->release();
    }
    ag->release();
}

// ---------------------------------------------------------------------------------------------------------------- TSCL
static void testTimeScale()
{
    TimeScaleSkeletalAnimationTemplate *const ts = new TimeScaleSkeletalAnimationTemplate();
    ts->fetch();
    CHECK(!ts->supportsWriting());                                         // no child
    ts->setFrameRateMultiplier(2.0f);
    WritableTemplate *const child = new WritableTemplate(9);
    ts->setChildTemplate(child);
    CHECK(ts->supportsWriting());

    bool balanced = false;
    Synth::IffBuilder e;
    e.beginForm("TSCL"); e.beginForm("0000");
    e.beginChunk("INFO"); e.f32(2.0f); e.endChunk();
    expectWritable(e, 9);
    e.endForm(); e.endForm();
    const std::vector<uint8_t> bytes = writeToBytes(*ts, balanced);
    CHECK(bytes == e.bytes() && balanced);
    checkRewrite(bytes, "TSCL");

    ts->garbageCollect();
    CHECK(child->gcCalls == 1);

    WritableTemplate *const stubborn = new WritableTemplate(10, false);
    ts->setChildTemplate(stubborn);
    CHECK(!ts->supportsWriting());                                         // follows the child
    ts->release();
}

// ---------------------------------------------------------------------------------------------------------------- SSAT
static void testStringSelector()
{
    StringSelectorSkeletalAnimationTemplate *const ss = new StringSelectorSkeletalAnimationTemplate();
    ss->fetch();
    CHECK(ss->supportsWriting());
    bool balanced = false;
    {   // empty: the default variable name, an empty ANMS form
        Synth::IffBuilder e;
        e.beginForm("SSAT"); e.beginForm("0000");
        e.beginChunk("INFO"); e.str("<unspecified>"); e.endChunk();
        e.beginForm("ANMS"); e.beginChunk("INFO"); e.i16(0); e.endChunk(); e.endForm();
        e.endForm(); e.endForm();
        CHECK(writeToBytes(*ss, balanced) == e.bytes() && balanced);
    }

    ss->setEnvironmentVariableName(CrcLowerString("wpn"));
    WritableTemplate *const a = new WritableTemplate(11);
    WritableTemplate *const b = new WritableTemplate(12);
    ss->addSelectionAnimationTemplateMapping(a, CrcLowerString("pistol"));
    ss->addSelectionAnimationTemplateMapping(a, CrcLowerString("rifle"));
    ss->addSelectionAnimationTemplateMapping(b, CrcLowerString("melee"));
    ss->setDefaultTemplate(b);

    // the VAL chunk lists the values in CRC order with the index of their template (a = 0, b = 1)
    const std::vector<std::string> order = crcOrder({ "pistol", "rifle", "melee" });
    std::map<std::string, int> indexOfValue;
    indexOfValue["pistol"] = 0; indexOfValue["rifle"] = 0; indexOfValue["melee"] = 1;

    Synth::IffBuilder e;
    e.beginForm("SSAT"); e.beginForm("0000");
    e.beginChunk("INFO"); e.str("wpn"); e.endChunk();
    e.beginForm("ANMS");
    e.beginChunk("INFO"); e.i16(2); e.endChunk();
    expectWritable(e, 11);
    expectWritable(e, 12);
    e.endForm();
    e.beginChunk("VAL "); e.i16(3);
    for (size_t i = 0; i < order.size(); ++i) { e.str(order[i]); e.i16(indexOfValue[order[i]]); }
    e.endChunk();
    e.beginChunk("DFLT"); e.i16(1); e.endChunk();
    e.endForm(); e.endForm();
    const std::vector<uint8_t> bytes = writeToBytes(*ss, balanced);
    CHECK(bytes == e.bytes() && balanced);
    CHECK(a->writeCalls == 1 && b->writeCalls == 1);
    checkRewrite(bytes, "SSAT");

    ss->garbageCollect();                                                  // every selection template
    CHECK(a->gcCalls == 1 && b->gcCalls == 1);

    {   // no default, no values: ANMS only
        StringSelectorSkeletalAnimationTemplate *const plain = new StringSelectorSkeletalAnimationTemplate();
        plain->fetch();
        plain->setEnvironmentVariableName(CrcLowerString("v"));
        plain->addSelectionAnimationTemplate(new WritableTemplate(13));
        Synth::IffBuilder e2;
        e2.beginForm("SSAT"); e2.beginForm("0000");
        e2.beginChunk("INFO"); e2.str("v"); e2.endChunk();
        e2.beginForm("ANMS"); e2.beginChunk("INFO"); e2.i16(1); e2.endChunk(); expectWritable(e2, 13); e2.endForm();
        e2.endForm(); e2.endForm();
        CHECK(writeToBytes(*plain, balanced) == e2.bytes());
        plain->release();
    }
    ss->release();
}

// ---------------------------------------------------------------------------------------------------------------- SPAT
static void testSpeed()
{
    SpeedSkeletalAnimationTemplate *const sp = new SpeedSkeletalAnimationTemplate();
    sp->fetch();
    CHECK(sp->supportsWriting());
    bool balanced = false;
    {
        Synth::IffBuilder e;
        e.beginForm("SPAT"); e.beginForm("0000"); e.beginChunk("INFO"); e.u8(0); e.endChunk(); e.endForm(); e.endForm();
        CHECK(writeToBytes(*sp, balanced) == e.bytes() && balanced);
    }
    WritableTemplate *const walk = new WritableTemplate(21);
    WritableTemplate *const skip = new WritableTemplate(22, false);
    WritableTemplate *const run = new WritableTemplate(23);
    sp->addSpeedChoiceAnimationTemplate(walk);
    sp->addSpeedChoiceAnimationTemplate(skip);
    sp->addSpeedChoiceAnimationTemplate(run);

    Synth::IffBuilder e;
    e.beginForm("SPAT"); e.beginForm("0000");
    e.beginChunk("INFO"); e.u8(2); e.endChunk();                           // only the choices that support writing are counted and written
    expectWritable(e, 21);
    expectWritable(e, 23);
    e.endForm(); e.endForm();
    const std::vector<uint8_t> bytes = writeToBytes(*sp, balanced);
    CHECK(bytes == e.bytes() && balanced && skip->writeCalls == 0);
    checkRewrite(bytes, "SPAT");

    sp->garbageCollect();                                                  // every choice
    CHECK(walk->gcCalls == 1 && skip->gcCalls == 1 && run->gcCalls == 1);
    sp->release();
}

// ---------------------------------------------------------------------------------------------------------------- PBAT
static void testPriorityBlend()
{
    PriorityBlendAnimationTemplate *const pb = new PriorityBlendAnimationTemplate();
    pb->fetch();
    CHECK(pb->supportsWriting());
    bool balanced = false;
    {   // primary index -1 -> the byte 0xff; two empty component forms
        Synth::IffBuilder e;
        e.beginForm("PBAT"); e.beginForm("0000");
        e.beginChunk("INFO"); e.u8(0xff); e.endChunk();
        e.beginForm("COMP"); e.endForm();
        e.beginForm("COMP"); e.endForm();
        e.endForm(); e.endForm();
        CHECK(writeToBytes(*pb, balanced) == e.bytes() && balanced);
    }
    WritableTemplate *const c0 = new WritableTemplate(31);
    WritableTemplate *const c1 = new WritableTemplate(32, false);
    pb->setPrimaryAnimationIndex(1);
    pb->setComponentAnimationTemplate(0, c0);
    pb->setComponentAnimationTemplate(1, c1);

    Synth::IffBuilder e;
    e.beginForm("PBAT"); e.beginForm("0000");
    e.beginChunk("INFO"); e.u8(1); e.endChunk();
    e.beginForm("COMP"); expectWritable(e, 31); e.endForm();
    e.beginForm("COMP"); e.endForm();                                       // the component that cannot be written leaves its (empty) COMP form
    e.endForm(); e.endForm();
    const std::vector<uint8_t> bytes = writeToBytes(*pb, balanced);
    CHECK(bytes == e.bytes() && balanced);
    checkRewrite(bytes, "PBAT");

    pb->garbageCollect();                                                  // slot 5 is the base default: the components are NOT reached
    CHECK(c0->gcCalls == 0 && c1->gcCalls == 0);
    pb->release();
}

// ---------------------------------------------------------------------------------------------------------------- DRAT
static void testDirection()
{
    DirectionSkeletalAnimationTemplate *const dr = new DirectionSkeletalAnimationTemplate();
    dr->fetch();
    CHECK(dr->supportsWriting());
    bool balanced = false;
    {
        Synth::IffBuilder e;
        e.beginForm("DRAT"); e.beginForm("0000"); e.beginChunk("INFO"); e.u8(0); e.endChunk(); e.endForm(); e.endForm();
        CHECK(writeToBytes(*dr, balanced) == e.bytes() && balanced);
    }
    typedef DirectionSkeletalAnimationTemplate D;
    WritableTemplate *const right = new WritableTemplate(41);               // encoded direction 1
    WritableTemplate *const left = new WritableTemplate(42, false);         // encoded direction 2: cannot be written
    WritableTemplate *const forward = new WritableTemplate(43);             // encoded direction 4
    WritableTemplate *const backLeft = new WritableTemplate(44);            // encoded direction 10
    dr->setDirectionalAnimationTemplate(D::M_positive, D::M_zero, right);
    dr->setDirectionalAnimationTemplate(D::M_negative, D::M_zero, left);
    dr->setDirectionalAnimationTemplate(D::M_zero, D::M_positive, forward);
    dr->setDirectionalAnimationTemplate(D::M_negative, D::M_negative, backLeft);

    Synth::IffBuilder e;
    e.beginForm("DRAT"); e.beginForm("0000");
    e.beginChunk("INFO"); e.u8(3); e.endChunk();
    e.beginForm("DIR "); e.beginChunk("INFO"); e.u8(1); e.endChunk(); expectWritable(e, 41); e.endForm();
    e.beginForm("DIR "); e.beginChunk("INFO"); e.u8(4); e.endChunk(); expectWritable(e, 43); e.endForm();
    e.beginForm("DIR "); e.beginChunk("INFO"); e.u8(10); e.endChunk(); expectWritable(e, 44); e.endForm();
    e.endForm(); e.endForm();
    const std::vector<uint8_t> bytes = writeToBytes(*dr, balanced);
    CHECK(bytes == e.bytes() && balanced && left->writeCalls == 0);
    checkRewrite(bytes, "DRAT");

    dr->garbageCollect();                                                  // every directional template
    CHECK(right->gcCalls == 1 && left->gcCalls == 1 && forward->gcCalls == 1 && backLeft->gcCalls == 1);
    dr->release();
}

// ---------------------------------------------------------------------------------------------------------------- PXAT + factories + TransformMask
static void testProxyAndMask()
{
    // animation/priority_map.iff-like file and a transform mask with a duplicate and a mixed case name
    {
        Synth::IffBuilder w;
        w.beginForm("APRM"); w.beginForm("0000"); w.beginChunk("INFO");
        w.str("base"); w.i16(2); w.str("combat"); w.i16(5); w.str("emote"); w.i16(-3);
        w.endChunk(); w.endForm(); w.endForm();
        g_files["animation/w20_priority_map.iff"] = w.bytes();
    }
    AnimationPriorityMap::remove();
    AnimationPriorityMap::install("animation/w20_priority_map.iff");
    {
        Synth::IffBuilder w;
        w.beginForm("XFMS"); w.beginForm("0000"); w.beginChunk("INGR"); w.i16(4); w.str("Arm_L"); w.str("hand_l"); w.str("arm_l"); w.str("spine"); w.endChunk(); w.endForm(); w.endForm();
        g_files["appearance/mask/w20_arm.iff"] = w.bytes();
    }

    // TransformMask::write: the names in set (CRC) order, each once, lower case
    const TransformMask *const mask = TransformMaskList::fetch(CrcLowerString("appearance/mask/w20_arm.iff"));
    CHECK(mask->getInGroupTransformCount() == 3);
    {
        const std::vector<std::string> names = crcOrder({ "arm_l", "hand_l", "spine" });
        Synth::IffBuilder e;
        e.beginForm("XFMS"); e.beginForm("0000"); e.beginChunk("INGR"); e.i16(3);
        for (size_t i = 0; i < names.size(); ++i) e.str(names[i]);
        e.endChunk(); e.endForm(); e.endForm();
        IffWriter w;
        mask->write(w);
        CHECK(w.data() == e.bytes() && w.isBalanced());
        // the empty (default) mask writes an empty list
        const TransformMask *const empty = TransformMaskList::fetch(CrcLowerString("appearance/mask/none.iff"));
        Synth::IffBuilder e2;
        e2.beginForm("XFMS"); e2.beginForm("0000"); e2.beginChunk("INGR"); e2.i16(0); e2.endChunk(); e2.endForm(); e2.endForm();
        IffWriter w2;
        empty->write(w2);
        CHECK(w2.data() == e2.bytes());
        empty->release();
    }

    bool balanced = false;
    ProxySkeletalAnimationTemplate *const px = new ProxySkeletalAnimationTemplate();
    px->fetch();
    CHECK(px->supportsWriting());
    px->setTargetAnimationTemplateName(CrcLowerString("appearance/animation/Walk.ans"));
    {   // no priority factory
        Synth::IffBuilder e;
        e.beginForm("PXAT"); e.beginForm("0000"); e.beginChunk("INFO"); e.str("appearance/animation/walk.ans"); e.endChunk(); e.endForm(); e.endForm();
        const std::vector<uint8_t> bytes = writeToBytes(*px, balanced);
        CHECK(bytes == e.bytes() && balanced);
        checkRewrite(bytes, "PXAT (no priority)");
    }
    {   // uniform priority: chunk PUNF { locomotion group, transform group }
        px->setUniformPriority(CrcLowerString("combat"), CrcLowerString("base"));
        Synth::IffBuilder e;
        e.beginForm("PXAT"); e.beginForm("0000");
        e.beginChunk("INFO"); e.str("appearance/animation/walk.ans"); e.endChunk();
        e.beginChunk("PUNF"); e.str("base"); e.str("combat"); e.endChunk();
        e.endForm(); e.endForm();
        const std::vector<uint8_t> bytes = writeToBytes(*px, balanced);
        CHECK(bytes == e.bytes() && balanced);
        checkRewrite(bytes, "PXAT (uniform)");
    }
    {   // masked priority: chunk PPTR { locomotion group, mask name, in group, out group }
        px->setMaskedPriority(CrcLowerString("appearance/mask/w20_arm.iff"), CrcLowerString("base"), CrcLowerString("emote"), CrcLowerString("combat"));
        Synth::IffBuilder e;
        e.beginForm("PXAT"); e.beginForm("0000");
        e.beginChunk("INFO"); e.str("appearance/animation/walk.ans"); e.endChunk();
        e.beginChunk("PPTR"); e.str("combat"); e.str("appearance/mask/w20_arm.iff"); e.str("base"); e.str("emote"); e.endChunk();
        e.endForm(); e.endForm();
        const std::vector<uint8_t> bytes = writeToBytes(*px, balanced);
        CHECK(bytes == e.bytes() && balanced);
        checkRewrite(bytes, "PXAT (masked)");
    }
    px->release();
    mask->release();

    // garbageCollect: the proxy drops the target it fetched lazily
    {
        Synth::IffBuilder target;
        expectWritable(target, 51);
        g_files["appearance/animation/w20_target.ans"] = target.bytes();
        ProxySkeletalAnimationTemplate *const lazy = new ProxySkeletalAnimationTemplate();
        lazy->fetch();
        lazy->setTargetAnimationTemplateName(CrcLowerString("appearance/animation/w20_target.ans"));
        const size_t before = SkeletalAnimationTemplateList::getNamedTemplateCount();
        VariantsTest::NameListMap names(2);
        AnimationEnvironment environment;
        SkeletalAnimation *const animation = lazy->fetchSkeletalAnimation(environment, names);    // fetches the target; the test double makes no animation
        CHECK(animation == nullptr);
        CHECK(SkeletalAnimationTemplateList::getNamedTemplateCount() == before + 1);              // the target is cached (and held by the proxy)
        lazy->garbageCollect();
        CHECK(SkeletalAnimationTemplateList::getNamedTemplateCount() == before);                  // released: nothing keeps it
        lazy->garbageCollect();                                                                     // a second call is harmless
        CHECK(SkeletalAnimationTemplateList::getNamedTemplateCount() == before);
        lazy->release();
    }
}

// ---------------------------------------------------------------------------------------------------------------- LAT entries
static void testLogicalAnimationTable()
{
    EditableAnimationStateHierarchyTemplate *const ash = new EditableAnimationStateHierarchyTemplate();
    LogicalAnimationTableTemplate *const lat = new LogicalAnimationTableTemplate(*ash);
    lat->fetch();
    WritableTemplate *const walk = new WritableTemplate(61);
    WritableTemplate *const idle = new WritableTemplate(62, false);
    WritableTemplate *const run = new WritableTemplate(63);
    lat->setAnimationTemplate(CrcLowerString("walk"), walk);
    lat->setAnimationTemplate(CrcLowerString("idle"), idle);
    lat->setAnimationTemplate(CrcLowerString("run"), run);

    // FORM LATT { FORM 0000 { INFO { ash name; int16 writable entry count }, FORM ANIM { INFO { name }, <template> } ... } } in the CRC order of the entries
    std::map<std::string, int> idOfName;
    idOfName["walk"] = 61; idOfName["run"] = 63;
    const std::vector<std::string> order = crcOrder({ "walk", "run" });
    Synth::IffBuilder e;
    e.beginForm("LATT"); e.beginForm("0000");
    e.beginChunk("INFO"); e.str(lat->getProperAshReferenceName()); e.i16(2); e.endChunk();
    for (size_t i = 0; i < order.size(); ++i)
    {
        e.beginForm("ANIM");
        e.beginChunk("INFO"); e.str(order[i]); e.endChunk();
        expectWritable(e, idOfName[order[i]]);
        e.endForm();
    }
    e.endForm(); e.endForm();
    IffWriter w;
    lat->write(w);                                                         // per writable entry
    CHECK(w.data() == e.bytes() && w.isBalanced());
    CHECK(walk->writeCalls == 1 && run->writeCalls == 1 && idle->writeCalls == 0);

    lat->garbageCollect();                                                 // per entry: the writable or not template's slot 5
    CHECK(walk->gcCalls == 1 && idle->gcCalls == 1 && run->gcCalls == 1);
    lat->release();

    // the list: LogicalAnimationTableTemplateList::garbageCollect reaches the entries of every cached table
    LogicalAnimationTableTemplateList::garbageCollect();                   // nothing cached: harmless
    {
        EditableAnimationStateHierarchyTemplate emptyAsh;
        IffWriter ashWriter;
        emptyAsh.write(ashWriter);
        g_files["appearance/w20_gc.ash"] = ashWriter.data();
        Synth::IffBuilder latFile;
        latFile.beginForm("LATT"); latFile.beginForm("0000");
        latFile.beginChunk("INFO"); latFile.str("appearance/w20_gc.ash"); latFile.i16(2); latFile.endChunk();
        const std::vector<std::string> fileOrder = crcOrder({ "alpha", "beta" });            // a table is written in the CRC order of its entries
        for (size_t i = 0; i < fileOrder.size(); ++i)
        {
            latFile.beginForm("ANIM"); latFile.beginChunk("INFO"); latFile.str(fileOrder[i]); latFile.endChunk();
            expectWritable(latFile, fileOrder[i] == "alpha" ? 71 : 72);
            latFile.endForm();
        }
        latFile.endForm(); latFile.endForm();
        g_files["appearance/w20_gc.lat"] = latFile.bytes();

        const LogicalAnimationTableTemplate *const cached = LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/w20_gc.lat", true));
        CHECK(cached != nullptr);
        if (cached)
        {
            const SkeletalAnimationTemplate *const alpha = cached->fetchConstAnimationTemplate(CrcLowerString("alpha"));
            const SkeletalAnimationTemplate *const beta = cached->fetchConstAnimationTemplate(CrcLowerString("beta"));
            CHECK(alpha && beta);
            const WritableTemplate *const wa = dynamic_cast<const WritableTemplate *>(alpha);
            const WritableTemplate *const wb = dynamic_cast<const WritableTemplate *>(beta);
            CHECK(wa && wb && wa->id() == 71 && wb->id() == 72 && wa->gcCalls == 0 && wb->gcCalls == 0);
            LogicalAnimationTableTemplateList::garbageCollect();
            CHECK(wa && wb && wa->gcCalls == 1 && wb->gcCalls == 1);
            LogicalAnimationTableTemplateList::garbageCollect();
            CHECK(wa && wb && wa->gcCalls == 2 && wb->gcCalls == 2);
            // the table written back is the table read
            IffWriter back;
            cached->write(back);
            CHECK(back.data() == g_files["appearance/w20_gc.lat"]);
            if (alpha) alpha->release();
            if (beta) beta->release();
            cached->release();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------- ui factories
static void testUiFactories()
{
    int destroyed = 0;
    // one factory per type: the getter returns it, replacing deletes the previous one, setting the same pointer again deletes nothing
    CountingFactory *const f1 = new CountingFactory(&destroyed);
    YawSkeletalAnimationTemplate::setUiFactory(f1);
    YawSkeletalAnimationTemplate *const yaw = new YawSkeletalAnimationTemplate();
    yaw->fetch();
    CHECK(yaw->getConstUiFactory() == f1);
    YawSkeletalAnimationTemplate::setUiFactory(f1);
    CHECK(destroyed == 0 && yaw->getConstUiFactory() == f1);
    CountingFactory *const f2 = new CountingFactory(&destroyed);
    YawSkeletalAnimationTemplate::setUiFactory(f2);
    CHECK(destroyed == 1 && yaw->getConstUiFactory() == f2);
    yaw->release();

    ActionGeneratorSkeletalAnimationTemplate::setUiFactory(new CountingFactory(&destroyed));
    // TimeScale only stores the pointer: the factory it replaces is not deleted, the type's remove deletes the last one
    int timeScaleDestroyed = 0;
    CountingFactory *const timeScaleFirst = new CountingFactory(&timeScaleDestroyed);
    TimeScaleSkeletalAnimationTemplate::setUiFactory(timeScaleFirst);
    CountingFactory *const timeScaleSecond = new CountingFactory(&timeScaleDestroyed);
    TimeScaleSkeletalAnimationTemplate::setUiFactory(timeScaleSecond);
    CHECK(timeScaleDestroyed == 0);
    delete timeScaleFirst;                                                                    // the caller's to free
    CHECK(timeScaleDestroyed == 1);
    StringSelectorSkeletalAnimationTemplate::setUiFactory(new CountingFactory(&destroyed));
    SpeedSkeletalAnimationTemplate::setUiFactory(new CountingFactory(&destroyed));
    PriorityBlendAnimationTemplate::setUiFactory(new CountingFactory(&destroyed));
    DirectionSkeletalAnimationTemplate::setUiFactory(new CountingFactory(&destroyed));
    ProxySkeletalAnimationTemplate::setUiFactory(new CountingFactory(&destroyed));
    {
        // (the destructors are protected: the templates are reference counted)
        std::vector<SkeletalAnimationTemplate *> templates;
        templates.push_back(new ActionGeneratorSkeletalAnimationTemplate());
        templates.push_back(new TimeScaleSkeletalAnimationTemplate());
        templates.push_back(new StringSelectorSkeletalAnimationTemplate());
        templates.push_back(new SpeedSkeletalAnimationTemplate());
        templates.push_back(new PriorityBlendAnimationTemplate());
        templates.push_back(new DirectionSkeletalAnimationTemplate());
        templates.push_back(new ProxySkeletalAnimationTemplate());
        for (size_t i = 0; i < templates.size(); ++i)
        {
            templates[i]->fetch();
            CHECK(templates[i]->getConstUiFactory() != nullptr);
            for (size_t j = 0; j < i; ++j)
                CHECK(templates[i]->getConstUiFactory() != templates[j]->getConstUiFactory());                       // a factory per type
        }
        for (size_t i = 0; i < templates.size(); ++i)
            templates[i]->release();
    }
    CHECK(destroyed == 1);

    // the type's remove deletes the registered factory (the 8 removes are re-installed by SetupClientSkeletalAnimation for the later tests)
    YawSkeletalAnimationTemplate::remove();
    ActionGeneratorSkeletalAnimationTemplate::remove();
    TimeScaleSkeletalAnimationTemplate::remove();
    StringSelectorSkeletalAnimationTemplate::remove();
    SpeedSkeletalAnimationTemplate::remove();
    PriorityBlendAnimationTemplate::remove();
    DirectionSkeletalAnimationTemplate::remove();
    ProxySkeletalAnimationTemplate::remove();
    CHECK(destroyed == 8);                       // Yaw's first, then the registered ones of Yaw, AGAT, SSAT, SPAT, PBAT, DRAT and PXAT
    CHECK(timeScaleDestroyed == 2);              // TSCL's registered one
    YawSkeletalAnimationTemplate *const after = new YawSkeletalAnimationTemplate();
    after->fetch();
    CHECK(after->getConstUiFactory() == nullptr);
    after->release();
}

int main()
{
    PerThreadData::install();
    Random::install(1);
    SkelIff::setFileReader(mapReader);
    SetupClientSkeletalAnimation::Data data;
    SetupClientSkeletalAnimation::install(data);
    SetupStateGraph::install();
    CHECK(SkeletalAnimationTemplateList::registerCreateFunction(TAG_STR("WTST"), createWritable));
    CHECK(SkeletalAnimationTemplateList::hasCreateFunction(TAG(Y, W, A, T)) && SkeletalAnimationTemplateList::hasCreateFunction(TAG(P, X, A, T)));

    testBaseDefaults();
    testYaw();
    testActionGenerator();
    testTimeScale();
    testStringSelector();
    testSpeed();
    testPriorityBlend();
    testDirection();
    testProxyAndMask();
    testLogicalAnimationTable();
    testUiFactories();

    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_STR("WTST"));
    SetupClientSkeletalAnimation::remove();
    PerThreadData::remove();
    std::printf("%s: %d checks, %d failures\n", g_failures ? "FAILED" : "PASSED", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
