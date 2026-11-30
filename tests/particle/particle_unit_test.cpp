// particle_unit_test -- behaviour tests of the clientParticle data classes on hand-built IFF images.
//
// Every loader version, the write -> load round trip of every class, the default values, the six emitter shapes (distribution properties and
// determinism with the global generator), colour ramp sampling (exact numbers), texture UVs, the config clamps and the error paths are exercised.  The
// numbers expected here follow the behaviour of the original client.
#include "crash_trace.h"
#include "AppearanceTemplateList.h"
#include "ColorRamp.h"
#include "ConfigClientParticle.h"
#include "ConfigFile.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LightningAppearanceTemplate.h"
#include "MemoryBlockManager.h"
#include "ParticleAttachmentDescription.h"
#include "ParticleDescriptionMesh.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleEffectAppearanceTemplate.h"
#include "ParticleEffectDescription.h"
#include "ParticleEmitterDescription.h"
#include "ParticleEmitterGroupDescription.h"
#include "ParticleEmitterShape.h"
#include "ParticleIff.h"
#include "ParticleTexture.h"
#include "ParticleTiming.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SoundTemplateList.h"
#include "SwooshAppearanceTemplate.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace
{
    int g_failures = 0;
    int g_checks = 0;
    const char *g_section = "";

    void report(const char *file, int line, const char *expr)
    {
        ++g_failures;
        std::printf("FAIL [%s] %s:%d: %s\n", g_section, file, line, expr);
    }
#define CHECK(cond) do { ++g_checks; if (!(cond)) report(__FILE__, __LINE__, #cond); } while (0)
#define CHECK_EQ(a, b) do { ++g_checks; if (!((a) == (b))) report(__FILE__, __LINE__, #a " == " #b); } while (0)

    uint32_t bitsOf(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
#define CHECK_BITS(a, b) do { ++g_checks; if (bitsOf(a) != bitsOf(b)) { report(__FILE__, __LINE__, #a " bit-equals " #b); std::printf("      %.9g vs %.9g\n", static_cast<double>(a), static_cast<double>(b)); } } while (0)

    // Fatal() becomes an exception we can count
    int g_fatals = 0;
    std::string g_lastFatal;
    struct FatalCatcher
    {
        FatalCatcher() { FoundationDebug::setThrowOnFatal(true); }
        ~FatalCatcher() { FoundationDebug::setThrowOnFatal(false); }
    };
    template <class F> bool throwsFatal(F f)
    {
        FatalCatcher c;
        try { f(); }
        catch (const FatalException &e) { ++g_fatals; g_lastFatal = e.what(); return true; }
        catch (const std::exception &e) { g_lastFatal = e.what(); return true; }
        return false;
    }

    using ParticleIff::Writer;
    Iff iffOf(const Writer &w) { CHECK(w.isClosed()); return Iff(w.bytes()); }

    WaveForm line(float a, float b, float lo = -10000.0f, float hi = 10000.0f)
    {
        WaveForm w;
        w.setValueMin(lo);
        w.setValueMax(hi);
        w.insert(WaveFormControlPoint(0.0f, a));
        w.insert(WaveFormControlPoint(1.0f, b));
        return w;
    }
    bool sameWave(const WaveForm &a, const WaveForm &b)
    {
        if (a.getControlPointCount() != b.getControlPointCount() || a.getInterpolationType() != b.getInterpolationType() || a.getSampleType() != b.getSampleType() ||
            bitsOf(a.getValueMin()) != bitsOf(b.getValueMin()) || bitsOf(a.getValueMax()) != bitsOf(b.getValueMax()))
            return false;
        WaveForm::ControlPointList::const_iterator i = a.getIteratorBegin(), j = b.getIteratorBegin();
        for (; i != a.getIteratorEnd(); ++i, ++j)
            if (bitsOf(i->getPercent()) != bitsOf(j->getPercent()) || bitsOf(i->getValue()) != bitsOf(j->getValue()) ||
                bitsOf(i->getRandomMin()) != bitsOf(j->getRandomMin()) || bitsOf(i->getRandomMax()) != bitsOf(j->getRandomMax()))
                return false;
        return true;
    }
    bool sameRamp(const ColorRamp &a, const ColorRamp &b)
    {
        if (a.getControlPointCount() != b.getControlPointCount() || a.getInterpolationType() != b.getInterpolationType() || a.getSampleType() != b.getSampleType())
            return false;
        ColorRamp::ControlPointList::const_iterator i = a.getIteratorBegin(), j = b.getIteratorBegin();
        for (; i != a.getIteratorEnd(); ++i, ++j)
            if (bitsOf(i->getPercent()) != bitsOf(j->getPercent()) || bitsOf(i->getRed()) != bitsOf(j->getRed()) ||
                bitsOf(i->getGreen()) != bitsOf(j->getGreen()) || bitsOf(i->getBlue()) != bitsOf(j->getBlue()))
                return false;
        return true;
    }
    void putWave(Writer &w, const WaveForm &wave) { std::vector<uint8_t> b; wave.write(b); w.insertBlock(b); }
    void putRamp(Writer &w, const ColorRamp &ramp) { ramp.write(w); }

    // ---------------------------------------------------------------------------------------------------------------------------------
    void testIffWriter()
    {
        g_section = "iff writer";
        Writer w;
        w.insertForm(TAG_STR("TEST"));
        w.insertForm(TAG_STR("0001"));
        w.insertChunk(TAG_STR("DATA"));
        w.insertChunkData(1.5f);
        w.insertChunkData(static_cast<int32_t>(-7));
        w.insertChunkData(static_cast<uint8_t>(9));
        w.insertChunkString("hello");
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        Iff iff = iffOf(w);
        CHECK(iff.enterForm(TAG_STR("TEST")));
        CHECK(iff.enterForm(TAG_STR("0001")));
        CHECK(iff.enterChunk(TAG_STR("DATA")));
        CHECK(iff.read_float() == 1.5f);
        CHECK_EQ(iff.read_int32(), -7);
        CHECK_EQ(iff.read_uint8(), 9);
        CHECK_EQ(iff.read_string(), std::string("hello"));
        CHECK_EQ(iff.getChunkLengthLeft(), 0u);
        CHECK_EQ(ParticleIff::tagName(TAG_STR("AB\x01Z")), std::string("AB?Z"));
        CHECK_EQ(ParticleIff::tagNumber(14), TAG_STR("0014"));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    void testColorRamp()
    {
        g_section = "ColorRamp";
        ColorRamp ramp;
        CHECK_EQ(ramp.getControlPointCount(), 0);
        ramp.insert(ColorRampControlPoint(1.0f, 0.0f, 1.0f, 0.0f));
        ramp.insert(ColorRampControlPoint(0.0f, 1.0f, 0.0f, 0.0f));
        ramp.insert(ColorRampControlPoint(0.5f, 0.25f, 0.5f, 0.75f));
        ramp.insert(ColorRampControlPoint(0.5f, 0.1f, 0.2f, 0.3f));   // equal percent goes behind
        CHECK_EQ(ramp.getControlPointCount(), 4);
        ColorRamp::ControlPointList::const_iterator it = ramp.getIteratorBegin();
        CHECK(it->getPercent() == 0.0f); ++it;
        CHECK(it->getRed() == 0.25f); ++it;
        CHECK(it->getRed() == 0.1f); ++it;
        CHECK(it->getPercent() == 1.0f);

        // linear sampling, exact values
        ColorRamp lin;
        lin.insert(ColorRampControlPoint(0.0f, 1.0f, 0.0f, 0.0f));
        lin.insert(ColorRampControlPoint(1.0f, 0.0f, 1.0f, 0.5f));
        float r, g, b;
        lin.getColorAtPercent(0.25f, r, g, b);
        CHECK(r == 0.75f && g == 0.25f && b == 0.125f);
        lin.getColorAtPercent(0.0f, r, g, b);
        CHECK(r == 1.0f && g == 0.0f && b == 0.0f);
        lin.getColorAtPercent(1.0f, r, g, b);
        CHECK(r == 0.0f && g == 1.0f && b == 0.5f);
        lin.getColorAtPercent(2.0f, r, g, b);   // outside every segment: black
        CHECK(r == 0.0f && g == 0.0f && b == 0.0f);

        // a spline through three points stays in range and hits the ends
        ColorRamp spl;
        spl.setInterpolationType(ColorRamp::IT_spline);
        spl.insert(ColorRampControlPoint(0.0f, 0.0f, 0.0f, 0.0f));
        spl.insert(ColorRampControlPoint(0.5f, 1.0f, 0.5f, 0.25f));
        spl.insert(ColorRampControlPoint(1.0f, 0.0f, 1.0f, 1.0f));
        spl.getColorAtPercent(0.0f, r, g, b);
        CHECK(r == 0.0f && g == 0.0f && b == 0.0f);
        spl.getColorAtPercent(0.5f, r, g, b);
        CHECK(std::fabs(r - 1.0f) < 1e-5f && std::fabs(g - 0.5f) < 1e-5f);
        for (int i = 0; i <= 20; ++i)
        {
            spl.getColorAtPercent(static_cast<float>(i) / 20.0f, r, g, b);
            CHECK(r >= 0.0f && r <= 1.0f && g >= 0.0f && g <= 1.0f && b >= 0.0f && b <= 1.0f);
        }

        // setControlPoint: end points pin their percent, interior points push their neighbours
        ColorRamp edit;
        for (int i = 0; i <= 4; ++i) edit.insert(ColorRampControlPoint(static_cast<float>(i) / 4.0f, 0.0f, 0.0f, 0.0f));
        ColorRamp::ControlPointList::iterator first = edit.getIteratorBegin();
        edit.setControlPoint(first, ColorRampControlPoint(0.3f, 1.0f, 1.0f, 1.0f));
        CHECK(edit.getIteratorBegin()->getPercent() == 0.0f && edit.getIteratorBegin()->getRed() == 1.0f);
        ColorRamp::ControlPointList::iterator last = edit.getIteratorEnd();
        --last;
        edit.setControlPoint(last, ColorRampControlPoint(0.2f, 0.5f, 0.5f, 0.5f));
        CHECK(last->getPercent() == 1.0f);
        ColorRamp::ControlPointList::iterator mid = edit.getIteratorBegin();
        ++mid; ++mid;   // the 0.5 point
        edit.setControlPoint(mid, ColorRampControlPoint(0.9f, 0.0f, 1.0f, 0.0f));
        CHECK(mid->getPercent() == 0.9f);
        ColorRamp::ControlPointList::const_iterator after = mid;
        ++after;
        CHECK(after->getPercent() == 1.0f || after->getPercent() == 0.9f);
        ColorRamp::ControlPointList::iterator rem = edit.getIteratorBegin();
        ++rem;
        const int before = edit.getControlPointCount();
        edit.remove(rem);
        CHECK_EQ(edit.getControlPointCount(), before - 1);

        // write -> load, both versions
        {
            Writer w;
            ramp.write(w);
            Iff iff = iffOf(w);
            ColorRamp back;
            back.load(iff);
            CHECK(sameRamp(ramp, back));
        }
        {
            Writer w;
            w.insertForm(TAG_STR("CLRR"));
            w.insertChunk(ParticleIff::tag0000());
            w.insertChunkData(static_cast<uint32_t>(1));
            w.insertChunkData(static_cast<uint32_t>(2));
            w.insertChunkData(0.0f); w.insertChunkData(0.1f); w.insertChunkData(0.2f); w.insertChunkData(0.3f);
            w.insertChunkData(1.0f); w.insertChunkData(0.4f); w.insertChunkData(0.5f); w.insertChunkData(0.6f);
            w.exitChunk();
            w.exitForm();
            Iff iff = iffOf(w);
            ColorRamp back;
            back.load(iff);
            CHECK_EQ(back.getInterpolationType(), ColorRamp::IT_spline);
            CHECK_EQ(back.getSampleType(), ColorRamp::ST_all);
            CHECK_EQ(back.getControlPointCount(), 2);
        }
        {
            Writer w;
            w.insertForm(TAG_STR("CLRR"));
            w.insertChunk(ParticleIff::tag0002());
            w.insertChunkData(static_cast<uint32_t>(1));
            w.exitChunk();
            w.exitForm();
            Iff iff = iffOf(w);
            ColorRamp back;
            CHECK(throwsFatal([&] { back.load(iff); }));
            CHECK(g_lastFatal.find("ColorRamp::load() - Unsupported data version: 0002") != std::string::npos);
        }

        // randomize: 3..9 points, ascending, in range, first at 0 and last at 1
        Random::install(5);
        ColorRamp rnd;
        rnd.randomize();
        CHECK(rnd.getControlPointCount() >= 3 && rnd.getControlPointCount() <= 9);
        CHECK(rnd.getIteratorBegin()->getPercent() == 0.0f);
        ColorRamp::ControlPointList::const_iterator lastIt = rnd.getIteratorEnd();
        --lastIt;
        CHECK(lastIt->getPercent() == 1.0f);

        // the iterator draws its sample percent from the global generator
        ColorRampControlPointIter ci;
        CHECK(ci.m_randomSamplePercent == -1.0f);
        ci.reset(lin.getIteratorBegin());
        CHECK(ci.m_randomSamplePercent >= 0.0f && ci.m_randomSamplePercent < 1.0f);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    void testTiming()
    {
        g_section = "ParticleTiming";
        ParticleTiming t;
        CHECK(t.getStartDelayMin() == 0.0f && t.getLoopCountMin() == -1 && t.getLoopCountMax() == -1);
        t.setStartDelay(1.0f, 2.0f);
        t.setLoopDelay(0.5f, 0.75f);
        t.setLoopCount(3, 5);
        Writer w;
        t.write(w);
        Iff iff = iffOf(w);
        ParticleTiming back;
        CHECK(back.load(iff));
        CHECK(back.getStartDelayMax() == 2.0f && back.getLoopDelayMin() == 0.5f && back.getLoopCountMin() == 3 && back.getLoopCountMax() == 5);

        // version 0000 with the data bug: a negative minimum loop count forces max to -1
        Writer w0;
        w0.insertForm(TAG_STR("PTIM"));
        w0.insertChunk(ParticleIff::tag0000());
        w0.insertChunkData(0.0f); w0.insertChunkData(1.0f); w0.insertChunkData(0.0f); w0.insertChunkData(1.0f);
        w0.insertChunkData(static_cast<int32_t>(-3)); w0.insertChunkData(static_cast<int32_t>(7));
        w0.exitChunk();
        w0.exitForm();
        Iff iff0 = iffOf(w0);
        ParticleTiming old;
        CHECK(old.load(iff0));
        CHECK_EQ(old.getLoopCountMin(), -3);
        CHECK_EQ(old.getLoopCountMax(), -1);

        // an unknown version or tag resets to the defaults and reports failure (no Fatal)
        Writer wb;
        wb.insertForm(TAG_STR("PTIM"));
        wb.insertChunk(ParticleIff::tag0002());
        wb.insertChunkData(0.0f);
        wb.exitChunk();
        wb.exitForm();
        Iff iffb = iffOf(wb);
        ParticleTiming bad;
        bad.setLoopCount(2, 2);
        CHECK(!bad.load(iffb));
        CHECK(bad.getLoopCountMin() == -1);
        Writer wc;
        wc.insertForm(TAG_STR("NOPE"));
        wc.exitForm();
        Iff iffc = iffOf(wc);
        CHECK(!bad.load(iffc));

        // randoms stay inside the ranges
        Random::install(11);
        t.setStartDelay(1.0f, 2.0f);
        for (int i = 0; i < 200; ++i)
        {
            const float d = t.getRandomStartDelay();
            CHECK(d >= 1.0f && d <= 2.0f);
            const int c = t.getRandomLoopCount();
            CHECK(c >= 3 && c <= 5);
        }
        ParticleTiming copy(t);
        CHECK(copy.getLoopCountMax() == 5);
        copy.reset();
        CHECK(copy.getLoopCountMax() == -1);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    void testTexture()
    {
        g_section = "ParticleTexture";
        ParticleTexture t;
        CHECK(t.getFrameCount() == 1 && t.getFramesPerColumn() == 1 && t.getFrameUVSize() == 1.0f && t.getFramesPerSecond() == -1.0f && t.isTextureVisible());
        t.setFrameCount(16);
        CHECK(t.getFramesPerColumn() == 4 && t.getFrameUVSize() == 0.25f);
        t.setFrameCount(4);
        CHECK(t.getFramesPerColumn() == 2 && t.getFrameUVSize() == 0.5f);
        t.setFrameCount(1);   // frameCount 1 keeps the previous grid
        CHECK(t.getFramesPerColumn() == 2);
        t.setFrameCount(8);   // invalid counts fall back to one column; the UV size is not recomputed
        CHECK(t.getFramesPerColumn() == 1);

        ParticleTexture a("", 16, 2, 9, -1.0f, true);
        float au, av, bu, bv, cu, cv, du, dv;
        a.getFrameUVs(5, au, av, bu, bv, cu, cv, du, dv);   // column 1, row 1
        CHECK(cu == 0.25f && cv == 0.25f && au == 0.5f && av == 0.5f && bu == au && bv == cv && du == cu && dv == av);
        a.getUVs(0.0f, 0.0f, au, av, bu, bv, cu, cv, du, dv);   // fps -1: start frame 2 at age 0
        CHECK(cu == 0.5f && cv == 0.0f);
        a.getUVs(0.999f, 0.0f, au, av, bu, bv, cu, cv, du, dv);   // frame 2 + trunc(8 * 0.999) = 9
        CHECK(cu == 0.25f && cv == 0.5f);
        ParticleTexture b("", 16, 2, 9, 4.0f, true);   // 4 fps over 8 frames: loop duration 2 s
        b.getUVs(0.0f, 0.5f, au, av, bu, bv, cu, cv, du, dv);   // wrapped age 0.5 -> trunc(0.5 / 2 * 8) = 2 -> frame 4
        CHECK(cu == 0.0f && cv == 0.25f);
        b.getUVs(0.0f, 2.5f, au, av, bu, bv, cu, cv, du, dv);   // wrapped to 0.5 as well
        CHECK(cu == 0.0f && cv == 0.25f);
        b.getUVs(0.0f, 0.0f, au, av, bu, bv, cu, cv, du, dv);   // age 0: start frame
        CHECK(cu == 0.5f && cv == 0.0f);

        // write -> load keeps everything; an unknown version leaves the object alone; a different form is not consumed
        ParticleTexture w1("", 4, 1, 3, 2.5f, false);
        Writer w;
        w1.write(w);
        Iff iff = iffOf(w);
        ParticleTexture back;
        back.load(iff);
        CHECK(back.getFrameCount() == 4 && back.getFrameStart() == 1 && back.getFrameEnd() == 3 && back.getFramesPerSecond() == 2.5f && !back.isTextureVisible());
        CHECK(back.getFramesPerColumn() == 2 && back.getFrameUVSize() == 0.5f);
        Writer wn;
        wn.insertForm(TAG_STR("NOPE"));
        wn.exitForm();
        Iff iffn = iffOf(wn);
        back.load(iffn);
        CHECK(back.getFrameCount() == 4);
        CHECK(!iffn.atEndOfForm());
        ParticleTexture copy(w1);
        CHECK(copy.getFrameCount() == 4);
        copy = a;
        CHECK(copy.getFrameCount() == 16 && copy.getFrameStart() == 2);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    void testShapes()
    {
        g_section = "emitter shapes";
        for (int s = 0; s < 6; ++s)
        {
            std::unique_ptr<ParticleEmitterShape> shape(ParticleEmitterShape::createEmitterShape(s));
            CHECK(shape.get() != nullptr);
            CHECK_EQ(static_cast<int>(shape->getEnum()), s);
            std::unique_ptr<ParticleEmitterShape> twin(shape->createEmitterShape());
            CHECK(twin.get() != nullptr && twin->getEnum() == shape->getEnum());
        }
        CHECK(ParticleEmitterShape::createEmitterShape(6) == nullptr);
        CHECK(ParticleEmitterShape::createEmitterShape(-1) == nullptr);

        Random::install(3);
        ParticleEmitterShapeCircle circle;
        ParticleEmitterShapeSphere sphere;
        ParticleEmitterShapeRectangle rect;
        ParticleEmitterShapeCube cube;
        ParticleEmitterShapeLine line;
        ParticleEmitterShapeX cross;
        int cubeAxes[3] = { 0, 0, 0 };
        for (int i = 0; i < 400; ++i)
        {
            Vector v = circle.getValue();
            CHECK(v.y == 0.0f && std::fabs(v.x * v.x + v.z * v.z - 1.0f) < 1e-5f);
            v = sphere.getValue();
            CHECK(std::fabs(v.x * v.x + v.y * v.y + v.z * v.z - 1.0f) < 1e-4f);
            v = rect.getValue();
            CHECK(v.y == 0.0f && (std::fabs(v.x) == 1.0f || std::fabs(v.z) == 1.0f) && std::fabs(v.x) <= 1.0f && std::fabs(v.z) <= 1.0f);
            v = cube.getValue();
            const bool fx = std::fabs(v.x) == 1.0f, fy = std::fabs(v.y) == 1.0f, fz = std::fabs(v.z) == 1.0f;
            CHECK(fx || fy || fz);
            CHECK(std::fabs(v.x) <= 1.0f && std::fabs(v.y) <= 1.0f && std::fabs(v.z) <= 1.0f);
            if (fx) ++cubeAxes[0];
            if (fy) ++cubeAxes[1];
            if (fz) ++cubeAxes[2];
            v = line.getValue();
            CHECK(v.x == 0.0f && v.y == 0.0f && std::fabs(v.z) == 1.0f);
            v = cross.getValue();
            CHECK(v.y == 0.0f && ((std::fabs(v.x) == 1.0f && v.z == 0.0f) || (std::fabs(v.z) == 1.0f && v.x == 0.0f)));
        }
        CHECK(cubeAxes[0] > 60 && cubeAxes[1] > 60 && cubeAxes[2] > 60);

        // same seed -> same sequence
        Random::install(77);
        Vector a1 = sphere.getValue(), a2 = cube.getValue();
        Random::install(77);
        Vector b1 = sphere.getValue(), b2 = cube.getValue();
        CHECK_BITS(a1.x, b1.x); CHECK_BITS(a1.y, b1.y); CHECK_BITS(a1.z, b1.z);
        CHECK_BITS(a2.x, b2.x); CHECK_BITS(a2.y, b2.y); CHECK_BITS(a2.z, b2.z);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    void testDescriptions()
    {
        g_section = "ParticleDescription";
        Random::install(9);
        ParticleDescriptionQuad quad;
        quad.initializeDefault();
        CHECK_EQ(quad.getParticleType(), ParticleDescription::PT_quad);
        CHECK(quad.getName() == "Default");
        CHECK(quad.getColor().getControlPointCount() == 2);
        CHECK(quad.getAlpha().getControlPointCount() == 4 && quad.getAlpha().getValueMax() == 1.0f && quad.getAlpha().getValueMin() == 0.0f);
        CHECK(sameWave(quad.getLength(), line(0.25f, 0.25f, -4096.0f, 4096.0f)));
        CHECK(sameWave(quad.getRotation(), line(0.0f, 0.0f, -4096.0f, 4096.0f)));
        CHECK(!quad.isLengthAndWidthLinked() && !quad.getUsesParticleRelativeRotation());

        quad.setName("spark");
        quad.setRandomRotationDirection(true);
        quad.setLengthAndWidthLinked(true);
        quad.setParticleTexture(ParticleTexture("", 4, 0, 3, 8.0f, true));
        quad.setParticleRelativeRotationX(line(0.0f, 90.0f, -4096.0f, 4096.0f));
        ParticleDescription::ParticleAttachmentDescriptions atts;
        ParticleAttachmentDescription att;
        att.setStartPercent(0.75f, 0.25f);   // swapped to ordered
        att.setSpawn(ParticleAttachmentDescription::S_whenParentDies);
        att.setKillAttachmentWhenParticleDies(false);
        atts.push_back(att);
        quad.setParticleAttachmentDescriptions(atts);
        CHECK(quad.getParticleAttachmentDescriptions().size() == 1);
        CHECK(quad.getParticleAttachmentDescriptions()[0].getStartPercentMin() == 0.25f && quad.getParticleAttachmentDescriptions()[0].getStartPercentMax() == 0.75f);

        {
            Writer w;
            quad.write(w);
            Iff iff = iffOf(w);
            ParticleDescriptionQuad back;
            CHECK(back.load(iff));
            CHECK(back.getName() == "spark" && back.isRandomRotationDirection() && back.isLengthAndWidthLinked());
            CHECK(sameRamp(back.getColor(), quad.getColor()) && sameWave(back.getAlpha(), quad.getAlpha()) && sameWave(back.getRotation(), quad.getRotation()));
            CHECK(sameWave(back.getParticleRelativeRotationX(), quad.getParticleRelativeRotationX()));
            CHECK(back.getUsesParticleRelativeRotation());   // the x rotation is not constant zero
            CHECK(back.getParticleTexture().getFrameCount() == 4 && back.getParticleTexture().getFramesPerSecond() == 8.0f);
            CHECK(back.getParticleAttachmentDescriptions().size() == 1 && back.getParticleAttachmentDescriptions()[0].getSpawn() == ParticleAttachmentDescription::S_whenParentDies);
            CHECK(!back.getParticleAttachmentDescriptions()[0].isKillAttachmentWhenParticleDies());
            ParticleDescription *clone = back.clone();
            CHECK(clone->getParticleType() == ParticleDescription::PT_quad && clone->getName() == "spark" && clone->getParticleAttachmentDescriptions().size() == 1);
            delete clone;
        }

        // the alpha ramp is clamped to [0,1] by every load
        {
            ParticleDescriptionQuad q2;
            q2.initializeDefault();
            q2.setAlpha(line(-3.0f, 7.0f, -4096.0f, 4096.0f));
            Writer w;
            q2.write(w);
            Iff iff = iffOf(w);
            ParticleDescriptionQuad back;
            back.load(iff);
            CHECK(back.getAlpha().getIteratorBegin()->getValue() == 0.0f);
            WaveForm::ControlPointList::const_iterator lastPoint = back.getAlpha().getIteratorEnd();
            --lastPoint;
            CHECK(lastPoint->getValue() == 1.0f);
        }

        // old format FORM PTCL / 0001 : everything in one form, relative rotation stays empty, shader empty
        {
            Writer w;
            w.insertForm(TAG_STR("PTCL"));
            w.insertForm(ParticleIff::tag0001());
            w.insertChunk(ParticleIff::tag0000());
            w.insertChunkString("old");
            w.insertChunkData(static_cast<uint8_t>(1));
            w.exitChunk();
            putWave(w, line(1.0f, 2.0f));
            putWave(w, line(3.0f, 4.0f));
            putWave(w, line(5.0f, 6.0f));
            ColorRamp cr;
            cr.insert(ColorRampControlPoint(0.0f, 1.0f, 1.0f, 1.0f));
            cr.insert(ColorRampControlPoint(1.0f, 0.0f, 0.0f, 0.0f));
            putRamp(w, cr);
            putWave(w, line(0.0f, 1.0f, 0.0f, 1.0f));
            putWave(w, line(1.0f, 1.0f));
            ParticleTexture("", 16, 0, 15, 30.0f, true).write(w);
            w.exitForm();
            w.exitForm();
            Iff iff = iffOf(w);
            ParticleDescriptionQuad back;
            CHECK(back.load(iff));
            CHECK(back.getName() == "old" && back.isRandomRotationDirection());
            CHECK(back.getRotation().getIteratorBegin()->getValue() == 1.0f && back.getWidth().getIteratorBegin()->getValue() == 5.0f);
            CHECK(back.getParticleRelativeRotationX().getControlPointCount() == 0);
            CHECK(back.getParticleTexture().getFrameCount() == 16);
        }
        // old format 0000: the second string overwrites the name and the texture is the empty default
        {
            Writer w;
            w.insertForm(TAG_STR("PTCL"));
            w.insertForm(ParticleIff::tag0000());
            w.insertChunk(ParticleIff::tag0000());
            w.insertChunkString("first");
            w.insertChunkString("second");
            w.insertChunkData(static_cast<uint8_t>(0));
            w.exitChunk();
            for (int i = 0; i < 3; ++i) putWave(w, line(0.0f, 0.0f));
            ColorRamp cr;
            cr.insert(ColorRampControlPoint(0.0f, 1.0f, 1.0f, 1.0f));
            cr.insert(ColorRampControlPoint(1.0f, 0.0f, 0.0f, 0.0f));
            putRamp(w, cr);
            putWave(w, line(0.0f, 1.0f, 0.0f, 1.0f));
            putWave(w, line(1.0f, 1.0f));
            w.exitForm();
            w.exitForm();
            Iff iff = iffOf(w);
            ParticleDescriptionQuad back;
            CHECK(back.load(iff));
            CHECK(back.getName() == "second");
            CHECK(back.getParticleTexture().getShaderPath().isEmpty());
        }
        // unknown tag -> defaults, false
        {
            Writer w;
            w.insertForm(TAG_STR("NOPE"));
            w.exitForm();
            Iff iff = iffOf(w);
            ParticleDescriptionQuad back;
            back.setName("changed");
            CHECK(!back.load(iff));
            CHECK(back.getName() == "Default");
        }

        // mesh
        ParticleDescriptionMesh mesh;
        mesh.initializeDefault();
        CHECK_EQ(mesh.getParticleType(), ParticleDescription::PT_mesh);
        CHECK(mesh.getMeshPath().isEmpty());
        mesh.setName("rock");
        mesh.m_scale = line(2.0f, 3.0f, -4096.0f, 4096.0f);
        {
            Writer w;
            mesh.write(w);
            Iff iff = iffOf(w);
            ParticleDescriptionMesh back;
            CHECK(back.load(iff));
            CHECK(back.getName() == "rock" && sameWave(back.m_scale, mesh.m_scale) && sameWave(back.m_rotationZ, mesh.m_rotationZ));
            ParticleDescription *clone = back.clone();
            CHECK(clone->getParticleType() == ParticleDescription::PT_mesh);
            delete clone;
        }
        CHECK(ParticleDescription::createDescription(0)->getParticleType() == ParticleDescription::PT_quad);
        CHECK(ParticleDescription::createDescription(1)->getParticleType() == ParticleDescription::PT_mesh);
        CHECK(ParticleDescription::createDescription(2) == nullptr);
        CHECK(ParticleDescription::getTag() == TAG_STR("PTCL"));
    }

    void testAttachment()
    {
        g_section = "ParticleAttachmentDescription";
        ParticleAttachmentDescription a;
        CHECK(a.getAttachmentPath().empty() && a.getStartPercentMin() == 0.0f && a.isKillAttachmentWhenParticleDies() && a.getSpawn() == ParticleAttachmentDescription::S_atPercent);
        // version 0000: five ignored ints, spawn forced to atPercent
        Writer w;
        w.insertForm(TAG_STR("PATT"));
        w.insertForm(ParticleIff::tag0000());
        w.insertChunk(ParticleIff::tag0000());
        w.insertChunkString("");
        w.insertChunkData(0.8f);   // first value is the maximum (right-to-left argument evaluation, then ordered)
        w.insertChunkData(0.2f);
        for (int i = 0; i < 5; ++i) w.insertChunkData(static_cast<int32_t>(i));
        w.insertChunkData(static_cast<uint8_t>(0));
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        Iff iff = iffOf(w);
        CHECK(a.load(iff));
        CHECK(a.getStartPercentMin() == 0.2f && a.getStartPercentMax() == 0.8f && !a.isKillAttachmentWhenParticleDies() && a.getSpawn() == ParticleAttachmentDescription::S_atPercent);
        CHECK(!a.isInfiniteLooping());
        // bad version -> initializeDefault, false
        Writer wb;
        wb.insertForm(TAG_STR("PATT"));
        wb.insertForm(ParticleIff::tag0003());
        wb.exitForm();
        wb.exitForm();
        Iff iffb = iffOf(wb);
        a.setStartPercent(0.4f, 0.5f);
        CHECK(!a.load(iffb));
        CHECK(a.getStartPercentMin() == 0.0f && a.getStartPercentMax() == 0.0f);
        // initializeDefault leaves the spawn alone
        a.setSpawn(ParticleAttachmentDescription::S_onCollision);
        a.initializeDefault();
        CHECK(a.getSpawn() == ParticleAttachmentDescription::S_onCollision);
        // copies re-run the setters
        ParticleAttachmentDescription c(a);
        CHECK(c.getSpawn() == ParticleAttachmentDescription::S_onCollision);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    // Emitter description: independent builders of every version from the read sequence of the original loaders
    struct Slot { char kind; const char *field; };   // kind: 'i' int32, 'f' float, 'b' byte, 'S' string
    // The file order of the chunk of each version (derived from the read sequence of the 15 original loaders).
    const char *const kChunkOrder[15] = {
        /*00*/ "i:dir i:shape b:loop f:life f:maxP b:oneShot b:rrot b:orientBool b:inherit b:visible i:count",
        /*01*/ "i:dir i:shape b:loop f:life f:maxP b:oneShot b:rrot i:orient b:inherit b:visible i:count",
        /*02*/ "i:dir i:shape b:loop f:life f:maxP b:oneShot b:rrot i:orient b:inherit b:visible i:count",
        /*03*/ "S:name i:dir i:shape b:loop f:life f:maxP b:oneShot b:rrot i:orient b:inherit b:visible i:count",
        /*04*/ "S:name i:dir i:shape b:loop f:life f:maxP b:oneShot b:rrot i:orient b:inherit b:visible i:count i:ptype",
        /*05*/ "S:name i:dir i:shape b:loop f:life f:maxP b:oneShot b:rrot i:orient b:inherit b:visible i:count i:ptype S:sound",
        /*06*/ "S:name i:dir i:shape b:loop f:life f:maxP b:oneShot b:rrot i:orient b:visible i:count i:ptype S:sound b:local",
        /*07*/ "S:name i:dir i:gen i:shape b:loop f:life f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground f:skip f:height f:fmin f:fmax f:umin f:umax f:wind",
        /*08*/ "S:name i:dir i:gen i:shape b:loop f:life f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground b:kill f:skip f:height f:fmin f:fmax f:umin f:umax f:wind",
        /*09*/ "S:name i:dir i:gen i:shape b:loop f:life f:lifeMax f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground b:kill f:skip f:height f:fmin f:fmax f:umin f:umax f:wind f:lodMin f:lodMax",
        /*10*/ "S:name i:dir i:gen i:shape b:loop f:life f:lifeMax f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground b:kill f:skip f:height f:fmin f:fmax f:umin f:umax f:wind f:lodMin f:lodMax b:flockB f:sepDist f:align f:coh f:sepGain f:cageW f:cageMin f:cageMax",
        /*11*/ "S:name i:dir i:gen i:shape b:loop f:life f:lifeMax f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground b:kill f:skip f:height f:fmin f:fmax f:umin f:umax f:wind f:lodMin f:lodMax b:flockB f:sepDist f:align f:coh f:sepGain f:cageW f:cageMin f:cageMax f:tod",
        /*12*/ "S:name i:dir i:gen i:shape b:loop f:life f:lifeMax f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground b:kill f:height f:fmin f:fmax f:umin f:umax f:wind f:lodMin f:lodMax i:flock f:sepDist f:align f:coh f:sepGain f:cageW f:cageH i:cageShape i:cageEdge f:hrad f:htime f:tod b:snap b:snapAlign f:snapH f:dirRad f:dirTime",
        /*13*/ "S:name i:dir i:gen i:shape b:loop f:life f:lifeMax f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground b:kill f:height f:fmin f:fmax f:umin f:umax f:wind f:lodMin f:lodMax i:flock f:sepDist f:align f:coh f:sepGain f:cageW f:cageH i:cageShape i:cageEdge f:hrad f:htime f:tod b:snap b:snapAlign f:snapH f:dirRad f:dirTime b:first",
        /*14*/ "S:name i:dir i:gen i:shape b:loop f:life f:lifeMax f:maxP b:oneShot i:osMin i:osMax b:rrot i:orient b:visible i:count i:ptype S:sound b:local b:ground b:kill f:height f:fmin f:fmax f:umin f:umax f:wind f:lodMin f:lodMax i:flock f:sepDist f:align f:coh f:sepGain f:cageW f:cageH i:cageShape i:cageEdge f:hrad f:htime f:tod b:snap b:snapAlign f:snapH f:dirRad f:dirTime b:first b:prio",
    };

    struct Value { char kind; float f; int32_t i; std::string s; };

    // a deterministic value for a field
    Value valueFor(const std::string &field, int version)
    {
        Value v; v.kind = 'f'; v.f = 0; v.i = 0;
        const unsigned h = static_cast<unsigned>(std::hash<std::string>()(field)) % 97u;
        if (field == "dir") { v.i = 1; }
        else if (field == "gen") { v.i = 1; }
        else if (field == "shape") { v.i = 4; }
        else if (field == "orient") { v.i = (version % 2) ? 3 : 1; }       // 3 is the later "face camera mesh": folded into 2
        else if (field == "ptype") { v.i = (version % 3 == 0) ? 1 : 0; }
        else if (field == "count") { v.i = 1; }
        else if (field == "osMin") { v.i = 3; }
        else if (field == "osMax") { v.i = 9; }
        else if (field == "flock") { v.i = 2; }
        else if (field == "cageShape") { v.i = 1; }
        else if (field == "cageEdge") { v.i = 1; }
        else if (field == "name") { v.s = "emitter"; }
        else if (field == "sound") { v.s = ""; }
        else { v.f = 0.25f + static_cast<float>(h) / 16.0f; v.i = static_cast<int32_t>(h & 1); }
        return v;
    }

    struct Expect
    {
        std::map<std::string, Value> values;
    };

    // build FORM EMTR / <version> with a description of the matching type; returns the values written
    void buildEmitter(Writer &w, int version, Expect &expect, const ParticleDescription &desc)
    {
        w.insertForm(TAG_STR("EMTR"));
        w.insertForm(ParticleIff::tagNumber(version));
        ParticleTiming timing;
        timing.setStartDelay(0.5f, 1.5f);
        timing.setLoopCount(2, 6);
        if (version >= 2) timing.write(w);
        WaveForm waves[16];
        for (int i = 0; i < 16; ++i)
        {
            waves[i] = line(static_cast<float>(i), static_cast<float>(i) + 0.5f, -1000.0f, 1000.0f);
            putWave(w, waves[i]);
        }
        w.insertChunk(ParticleIff::tag0000());
        const char *p = kChunkOrder[version];
        while (*p)
        {
            const char kind = p[0];
            const char *start = p + 2;
            const char *end = start;
            while (*end && *end != ' ') ++end;
            const std::string field(start, end);
            Value v = valueFor(field, version);
            if (field == "ptype") v.i = (desc.getParticleType() == ParticleDescription::PT_mesh) ? 1 : 0;
            v.kind = kind;
            expect.values[field] = v;
            switch (kind)
            {
                case 'i': w.insertChunkData(v.i); break;
                case 'f': w.insertChunkData(v.f); break;
                case 'b': w.insertChunkData(static_cast<uint8_t>(v.i & 1)); break;
                case 'S': w.insertChunkString(v.s.c_str()); break;
            }
            p = *end ? end + 1 : end;
        }
        w.exitChunk();
        desc.write(w);
        w.exitForm();
        w.exitForm();
    }

    void testEmitterVersions()
    {
        g_section = "ParticleEmitterDescription";
        Random::install(21);
        for (int version = 0; version <= 14; ++version)
        {
            ParticleDescriptionQuad quad;
            quad.initializeDefault();
            Writer w;
            Expect e;
            buildEmitter(w, version, e, quad);
            Iff iff = iffOf(w);
            ParticleEmitterDescription d;
            std::string label = std::string("version ") + std::to_string(version);
            g_section = label.c_str();
            d.load(iff);
            CHECK(iff.atEndOfForm());
            auto F = [&](const char *name) -> float { return e.values.at(name).f; };
            auto I = [&](const char *name) -> int32_t { return e.values.at(name).i; };
            auto has = [&](const char *name) { return e.values.count(name) != 0; };
            CHECK(d.m_timing.getLoopCountMin() == (version >= 2 ? 2 : -1));
            CHECK_EQ(static_cast<int>(d.m_emitterEmitDirection), I("dir"));
            CHECK_EQ(static_cast<int>(d.m_generationType), has("gen") ? I("gen") : 0);
            CHECK(d.m_emitterShape && static_cast<int>(d.m_emitterShape->getEnum()) == I("shape"));
            CHECK_EQ(d.m_emitterLoopImmediately, (I("loop") & 1) != 0);
            CHECK_BITS(d.getEmitterLifeTimeMin(), F("life"));
            CHECK_BITS(d.getEmitterLifeTimeMax(), has("lifeMax") ? F("lifeMax") : F("life"));
            CHECK_BITS(d.m_emitterMaxParticles, F("maxP"));
            CHECK_EQ(d.m_emitterOneShot, (I("oneShot") & 1) != 0);
            if (has("osMin"))
            {
                CHECK_EQ(d.m_emitterOneShotMin, I("osMin"));
                CHECK_EQ(d.m_emitterOneShotMax, I("osMax"));
            }
            else
            {
                const int expected = static_cast<int>(static_cast<double>(F("maxP")) - 1.0);
                CHECK_EQ(d.m_emitterOneShotMin, expected);
                CHECK_EQ(d.m_emitterOneShotMax, expected);
            }
            CHECK_EQ(d.m_particleRandomInitialRotation, (I("rrot") & 1) != 0);
            if (version == 0)
                CHECK_EQ(static_cast<int>(d.m_particleOrientation), (I("orientBool") & 1) ? 2 : 0);
            else
                CHECK_EQ(static_cast<int>(d.m_particleOrientation), I("orient") == 3 ? 2 : I("orient"));
            CHECK_EQ(d.m_particleVisible, (I("visible") & 1) != 0);
            CHECK(d.m_particleDescription && d.m_particleDescription->getParticleType() == ParticleDescription::PT_quad);
            // the weight curve is scaled by 0.28 only up to version 0006
            const WaveForm expectedWeight = line(15.0f, 15.5f, -1000.0f, 1000.0f);
            WaveForm scaled = expectedWeight;
            if (version <= 6) scaled.scaleAll(0.28f);
            CHECK(sameWave(d.m_particleWeight, scaled));
            CHECK(sameWave(d.m_emitterTranslationX, line(0.0f, 0.5f, -1000.0f, 1000.0f)));
            CHECK(sameWave(d.m_particleLifeTime, line(14.0f, 14.5f, -1000.0f, 1000.0f)));
            if (version >= 7)
            {
                CHECK_EQ(d.m_particleGroundCollision, (I("ground") & 1) != 0);
                CHECK_BITS(d.m_particleCollisionHeightAboveGround, F("height"));
                CHECK_BITS(d.m_particleForwardVelocityMaintainedMin, F("fmin"));
                CHECK_BITS(d.m_particleUpVelocityMaintainedMax, F("umax"));
                CHECK_BITS(d.m_windResistenceGlobalPercent, F("wind"));
            }
            if (version >= 6) CHECK_EQ(d.m_localSpaceParticles, (I("local") & 1) != 0);
            if (version >= 8) CHECK_EQ(d.m_particleKillParticlesOnCollision, (I("kill") & 1) != 0);
            if (version >= 9)
            {
                CHECK_BITS(d.getEmitterLodDistanceMin(), F("lodMin") < 0 ? ConfigClientParticle::getMinGlobalLodDistance() : F("lodMin"));
            }
            if (version >= 10)
            {
                CHECK_EQ(static_cast<int>(d.m_flockingType), version >= 12 ? I("flock") : ((I("flockB") & 1) ? 1 : 0));
                CHECK_BITS(d.m_flockingSeperationDistance, F("sepDist"));
                CHECK_BITS(d.m_flockingAlignmentGain, F("align"));
                CHECK_BITS(d.m_flockingCohesionGain, F("coh"));
                CHECK_BITS(d.m_flockingSeperationGain, F("sepGain"));
                CHECK_BITS(d.m_flockingCageWidth, F("cageW"));
                if (version >= 12)
                {
                    CHECK_BITS(d.m_flockingCageHeight, F("cageH"));
                    CHECK_EQ(static_cast<int>(d.m_flockingCageShape), I("cageShape"));
                    CHECK_EQ(static_cast<int>(d.m_flockingCageEdgeType), I("cageEdge"));
                    CHECK_BITS(d.m_flockingHeadingChangeRadian, F("hrad"));
                }
                else
                {
                    CHECK_BITS(d.m_flockingCageHeight, static_cast<float>(static_cast<double>(F("cageMax")) - static_cast<double>(F("cageMin"))));
                }
            }
            if (version >= 11) CHECK_BITS(d.m_particleTimeOfDayColorPercent, F("tod"));
            if (version >= 12)
            {
                CHECK_EQ(d.m_particleSnapToTerrainOnCreation, (I("snap") & 1) != 0);
                CHECK_BITS(d.m_particleChangeDirectionTime, F("dirTime"));
            }
            if (version >= 13) CHECK_EQ(d.m_firstParticleImmediately, (I("first") & 1) != 0);
            if (version >= 14) CHECK_EQ(d.m_usePriorityParticles, (I("prio") & 1) != 0);
        }

        g_section = "ParticleEmitterDescription";
        // a mesh description selected by the particle type, an unsupported version and an unsupported particle type
        {
            ParticleDescriptionMesh mesh;
            mesh.initializeDefault();
            Writer w;
            Expect e;
            buildEmitter(w, 14, e, mesh);
            Iff iff = iffOf(w);
            ParticleEmitterDescription d;
            d.load(iff);
            CHECK(d.m_particleDescription && d.m_particleDescription->getParticleType() == ParticleDescription::PT_mesh);
        }
        {
            Writer w;
            w.insertForm(TAG_STR("EMTR"));
            w.insertForm(ParticleIff::tagNumber(15));
            w.exitForm();
            w.exitForm();
            Iff iff = iffOf(w);
            ParticleEmitterDescription d;
            CHECK(throwsFatal([&] { d.load(iff); }));
            CHECK(g_lastFatal.find("ParticleEmitterDescription::load() - Unsupported data version: 0015") != std::string::npos);
        }

        // defaults / copy / assignment / write round trip
        ParticleEmitterDescription d;
        CHECK(d.m_emitterMaxParticles == 256.0f && d.m_emitterOneShotMin == 8 && d.m_particleVisible && d.getEmitterLifeTimeMin() == 4.0f);
        CHECK(d.m_flockingSeperationDistance == 5.0f && d.m_flockingSeperationGain == 0.4f && d.m_flockingAlignmentGain == 0.3f && d.m_flockingCohesionGain == 0.5f);
        CHECK(d.m_flockingCageWidth == 128.0f && d.m_flockingCageHeight == 10.0f);
        CHECK(d.isEmitterUsingGlobalLod() && !d.isEmitterUsingNoLod());
        d.initializeDefault();
        CHECK(sameWave(d.m_particleGenerationRate, [] { WaveForm w = line(8.0f, 8.0f); w.setValueMin(0.0f); return w; }()));
        CHECK(sameWave(d.m_particleLifeTime, [] { WaveForm w = line(2.0f, 2.0f); w.setValueMin(0.01f); return w; }()));
        CHECK(d.m_emitterSpread.getValueMax() == 180.0f);
        d.setSoundPath("sound/test.snd");
        CHECK(d.getSoundPath() == "sound/test.snd");
        d.setEmitterLifeTime(5.0f, 2.0f);
        CHECK(d.getEmitterLifeTimeMin() == 2.0f && d.getEmitterLifeTimeMax() == 5.0f);
        d.setEmitterLodDistance(300.0f, 100.0f);
        CHECK(d.getEmitterLodDistanceMin() == 100.0f && d.getEmitterLodDistanceMax() == 300.0f && !d.isEmitterUsingGlobalLod() && !d.isEmitterUsingNoLod());
        d.setEmitterLodDistanceNone();
        CHECK(d.isEmitterUsingNoLod());
        d.setEmitterLodDistanceGlobal();
        CHECK(d.getEmitterLodDistanceMin() == ConfigClientParticle::getMinGlobalLodDistance());
        d.m_timing.setLoopCount(-1, -1);
        CHECK(d.isInfiniteLooping());
        d.m_timing.setLoopCount(1, 1);
        CHECK(!d.isInfiniteLooping());
        d.m_particleKillParticlesOnCollision = true;
        d.m_flockingType = ParticleEmitterDescription::FT_ground;
        d.m_usePriorityParticles = true;
        d.m_emitterOneShotMax = 33;
        ParticleEmitterDescription copy(d);
        CHECK(copy.m_particleKillParticlesOnCollision && copy.m_flockingType == ParticleEmitterDescription::FT_ground && copy.m_emitterOneShotMax == 33 && copy.m_emitterShape != d.m_emitterShape);
        CHECK(copy.getSoundPath() == "sound/test.snd");
        ParticleEmitterDescription assigned;
        assigned = d;
        CHECK(assigned.m_usePriorityParticles && sameWave(assigned.m_particleLifeTime, d.m_particleLifeTime));
        Writer w;
        d.write(w);
        Iff iff = iffOf(w);
        ParticleEmitterDescription back;
        back.load(iff);
        CHECK(back.m_usePriorityParticles && back.m_emitterOneShotMax == 33 && back.m_flockingType == ParticleEmitterDescription::FT_ground);
        CHECK(sameWave(back.m_particleLifeTime, d.m_particleLifeTime) && back.getSoundPath() == "sound/test.snd");
        CHECK_BITS(back.m_flockingCageHeight, d.m_flockingCageHeight);
    }

    void testGroupAndEffect()
    {
        g_section = "ParticleEmitterGroupDescription / ParticleEffectDescription";
        Random::install(31);
        const int before = ParticleEmitterGroupDescription::getGlobalCount();
        {
            ParticleEmitterGroupDescription g;
            CHECK_EQ(ParticleEmitterGroupDescription::getGlobalCount(), before + 1);
            g.initializeDefault();
            CHECK_EQ(g.getParticleEmitterDescriptions().size(), 1u);
            ParticleEmitterGroupDescription::ParticleEmitterDescriptions more;
            more.push_back(ParticleEmitterDescription());
            more.push_back(ParticleEmitterDescription());
            more[0].m_emitterMaxParticles = 99.0f;
            g.setParticleEmitterDescriptions(more);
            CHECK(more.size() == 1 || more.empty());   // swapped with the old content
            CHECK_EQ(g.getParticleEmitterDescriptions().size(), 2u);
            ParticleTiming t; t.setLoopCount(4, 4); g.setTiming(t);
            Writer w;
            g.write(w);
            Iff iff = iffOf(w);
            ParticleEmitterGroupDescription back;
            back.load(iff);
            CHECK(back.getTiming().getLoopCountMin() == 4 && back.getParticleEmitterDescriptions().size() == 2 && back.getParticleEmitterDescriptions()[0].m_emitterMaxParticles == 99.0f);
            CHECK(back.isInfiniteLooping());   // the group loops 4 times but its default emitters loop forever
            ParticleEmitterGroupDescription copy(back);
            CHECK(copy.getParticleEmitterDescriptions().size() == 2);
            copy.clearParticleEmitterDescriptions();
            CHECK(copy.getParticleEmitterDescriptions().empty());
            ParticleEmitterGroupDescription assigned;
            assigned = back;
            CHECK(assigned.getTiming().getLoopCountMax() == 4);
            // version 0000 has no timing
            Writer w0;
            w0.insertForm(TAG_STR("EMGP"));
            w0.insertForm(ParticleIff::tag0000());
            w0.insertChunk(ParticleIff::tag0000());
            w0.insertChunkData(static_cast<int32_t>(0));
            w0.exitChunk();
            w0.exitForm();
            w0.exitForm();
            Iff iff0 = iffOf(w0);
            ParticleEmitterGroupDescription old;
            old.load(iff0);
            CHECK(old.getParticleEmitterDescriptions().empty() && old.getTiming().getLoopCountMin() == -1);
            Writer wb;
            wb.insertForm(TAG_STR("EMGP"));
            wb.insertForm(ParticleIff::tag0002());
            wb.exitForm();
            wb.exitForm();
            Iff iffb = iffOf(wb);
            ParticleEmitterGroupDescription bad;
            CHECK(throwsFatal([&] { bad.load(iffb); }));
            CHECK(g_lastFatal.find("ParticleEmitterGroupDescription::load() - Unsupported data version: 0002") != std::string::npos);
        }
        // the copy constructor of the original does not increment the counter the destructor decrements: one copy was made above
        CHECK_EQ(ParticleEmitterGroupDescription::getGlobalCount(), before - 1);

        ParticleEffectDescription e;
        CHECK(e.getScale() == 1.0f && e.getPlayBackRate() == 1.0f && e.getInitialPlayBackRate() == 1.0f && e.getInitialPlayBackRateTime() == 0.0f);
        e.initializeDefault();
        CHECK_EQ(e.getParticleEmitterGroupDescriptions().size(), 1u);
        e.setName("effect/x.prt");
        e.setScale(2.5f);
        e.setPlayBackRate(3.0f);
        e.setInitialPlayBackRate(4.0f);
        e.setInitialPlayBackRateTime(1.5f);
        ParticleTiming t; t.setLoopCount(-1, -1); e.setParticleTiming(t);
        CHECK(e.isInfiniteLooping());
        Writer w;
        e.write(w);
        Iff iff = iffOf(w);
        ParticleEffectDescription back;
        back.load(iff, "effect/y.prt");
        CHECK(back.getName() == "effect/y.prt" && back.getScale() == 2.5f && back.getPlayBackRate() == 3.0f && back.getInitialPlayBackRate() == 4.0f && back.getInitialPlayBackRateTime() == 1.5f);
        CHECK_EQ(back.getParticleEmitterGroupDescriptions().size(), 1u);
        ParticleEffectDescription copy(back);
        CHECK(copy.getName() == "effect/y.prt" && copy.getParticleEmitterGroupDescriptions().size() == 1);
        // versions 0000 / 0001
        for (int v = 0; v <= 1; ++v)
        {
            Writer w1;
            w1.insertForm(TAG_STR("PEFT"));
            w1.insertForm(ParticleIff::tagNumber(v));
            if (v == 1) ParticleTiming().write(w1);
            w1.insertChunk(ParticleIff::tag0000());
            w1.insertChunkData(static_cast<int32_t>(0));
            w1.exitChunk();
            w1.exitForm();
            w1.exitForm();
            Iff iff1 = iffOf(w1);
            ParticleEffectDescription old;
            old.load(iff1, nullptr);
            CHECK(old.getName().empty() && old.getParticleEmitterGroupDescriptions().empty() && old.getScale() == 1.0f);
        }
        Writer wb;
        wb.insertForm(TAG_STR("PEFT"));
        wb.insertForm(ParticleIff::tag0003());
        wb.exitForm();
        wb.exitForm();
        Iff iffb = iffOf(wb);
        ParticleEffectDescription bad;
        CHECK(throwsFatal([&] { bad.load(iffb, "x"); }));
        CHECK(g_lastFatal.find("Unsupported data version: 0003") != std::string::npos);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    struct MemoryFiles : AppearanceTemplateList::FileProvider
    {
        MemoryFiles() { exists = &MemoryFiles::existsImpl; readFile = &MemoryFiles::readImpl; isLoggingFiles = &MemoryFiles::loggingImpl; touchFile = &MemoryFiles::touchImpl; }
        static std::map<std::string, std::vector<uint8_t> > &files() { static std::map<std::string, std::vector<uint8_t> > f; return f; }
        static bool existsImpl(const char *p) { return files().count(p) != 0; }
        static bool readImpl(const char *p, std::vector<uint8_t> &out) { auto it = files().find(p); if (it == files().end()) return false; out = it->second; return true; }
        static bool loggingImpl() { return false; }
        static void touchImpl(const char *) {}
    };

    void testTemplates()
    {
        g_section = "templates";
        Random::install(41);
        MemoryFiles provider;
        AppearanceTemplateList::setFileProvider(&provider);
        AppearanceTemplateList::install(false, false);
        ParticleEffectAppearanceTemplate::install();
        LightningAppearanceTemplate::install();
        AppearanceTemplateList::assignBinding(TAG_STR("SWSH"), SwooshAppearanceTemplate::create);   // (install() reads the weapon tables from the data tables)

        // PEFT
        {
            ParticleEffectDescription e;
            e.initializeDefault();
            e.setScale(2.0f);
            Writer w;
            e.write(w);
            MemoryFiles::files()["appearance/test.prt"] = w.bytes();
            const AppearanceTemplate *t = AppearanceTemplateList::fetch("appearance/test.prt");
            const ParticleEffectAppearanceTemplate *p = dynamic_cast<const ParticleEffectAppearanceTemplate *>(t);
            CHECK(p != nullptr);
            if (p)
            {
                CHECK(p->getParticleEffectDescription()->getScale() == 2.0f && p->getParticleEffectDescription()->getName() == "appearance/test.prt");
                CHECK(p->isInfiniteLooping() == p->getParticleEffectDescription()->isInfiniteLooping());
                CHECK(p->createAppearance() == nullptr);   // UNIMPLEMENTED until the runtime package registers its factory
            }
            AppearanceTemplateList::release(t);
        }
        // LEFX : all three versions and the write round trip
        {
            LightningAppearanceTemplate src;
            src.setLargeBoltPercent(1.7f);
            CHECK(src.getLargeBoltPercent() == 1.0f);
            src.setLargeBoltPercent(-1.0f);
            CHECK(src.getLargeBoltPercent() == 0.0f);
            src.setLargeBoltPercent(0.25f);
            src.setLargeBoltColor(0.1f, 0.2f, 0.3f);
            src.setSmallBoltColor(0.4f, 0.5f, 0.6f);
            src.setLargeBoltAmplitude(line(0.0f, 1.0f));
            WaveForm amp;
            amp.insert(WaveFormControlPoint(0.0f, 0.0f));
            amp.insert(WaveFormControlPoint(0.25f, 2.0f));
            amp.insert(WaveFormControlPoint(0.75f, 3.0f));
            amp.insert(WaveFormControlPoint(1.0f, 0.5f));
            src.setLargeBoltAmplitude(amp);
            src.setSmallBoltAmplitude(amp);
            src.setStartAppearancePath("appearance/start.apt");
            src.setEndAppearancePath("appearance/end.apt");
            src.setSoundPath("sound/zap.snd");
            src.setStartAppearanceCount(LightningAppearanceTemplate::AC_onePerBolt);
            src.setLargeBoltArc(0.7f); src.setSmallBoltArc(0.8f);
            src.setLargeBoltShaderStretchDistance(1.5f); src.setSmallBoltShaderScrollSpeed(2.5f);
            src.setLargeBoltThickness(0.6f); src.setSmallBoltAlpha(0.35f); src.setSmallBoltChaos(2.0f);
            Writer w;
            src.write(w);
            MemoryFiles::files()["appearance/test.ltn"] = w.bytes();
            const AppearanceTemplate *t = AppearanceTemplateList::fetch("appearance/test.ltn");
            const LightningAppearanceTemplate *l = dynamic_cast<const LightningAppearanceTemplate *>(t);
            CHECK(l != nullptr);
            if (l)
            {
                CHECK(l->getLargeBoltPercent() == 0.25f && l->getLargeBoltColor().r == 0.1f && l->getLargeBoltColor().a == 1.0f && l->getSmallBoltColor().b == 0.6f);
                CHECK(l->getStartAppearancePath() == "appearance/start.apt" && l->getEndAppearancePath() == "appearance/end.apt" && l->getSoundPath() == "sound/zap.snd");
                CHECK(l->getStartAppearanceCount() == LightningAppearanceTemplate::AC_onePerBolt && l->getEndAppearanceCount() == LightningAppearanceTemplate::AC_single);
                CHECK(l->getLargeBoltArc() == 0.7f && l->getSmallBoltArc() == 0.8f && l->getLargeBoltShaderStretchDistance() == 1.5f && l->getSmallBoltShaderScrollSpeed() == 2.5f);
                CHECK(l->getLargeBoltThickness() == 0.6f && l->getSmallBoltAlpha() == 0.35f && l->getSmallBoltChaos() == 2.0f);
                CHECK(sameWave(l->getLargeBoltAmplitude(), amp));
                CHECK(l->getLargeBoltStartAmplitude() == 0.0f && l->getLargeBoltBaseAmplitude() == 2.0f && l->getLargeBoltStartUntil() == 0.25f && l->getLargeBoltEndFrom() == 0.75f && l->getLargeBoltEndAmplitude() == 0.5f);
                CHECK(l->getSmallBoltBaseAmplitude() == 2.0f && l->getSmallBoltEndFrom() == 0.75f);
                CHECK(l->createAppearance() == nullptr);
            }
            AppearanceTemplateList::release(t);

            // version 0000 builds the amplitude curve from one value and forces the counts to onePerBolt
            Writer w0;
            w0.insertForm(TAG_STR("LEFX"));
            w0.insertForm(ParticleIff::tag0000());
            ParticleTexture().write(w0);
            w0.insertChunk(ParticleIff::tag0000());
            w0.insertChunkData(0.5f);
            w0.insertChunkString("a"); w0.insertChunkString("b"); w0.insertChunkString("c");
            w0.insertChunkData(0.2f); w0.insertChunkData(0.9f); w0.insertChunkData(0.1f); w0.insertChunkData(0.2f); w0.insertChunkData(0.3f);
            w0.insertChunkData(1.5f); w0.insertChunkData(2.0f);   // chaos, amplitude
            w0.insertChunkData(0.05f); w0.insertChunkData(0.4f); w0.insertChunkData(0.4f); w0.insertChunkData(0.5f); w0.insertChunkData(0.6f);
            w0.insertChunkData(2.5f); w0.insertChunkData(4.0f);   // chaos, amplitude
            w0.insertChunkData(0.75f);                            // stretch for both
            w0.exitChunk();
            w0.exitForm();
            w0.exitForm();
            Iff iff0 = iffOf(w0);
            LightningAppearanceTemplate old("old", &iff0);
            CHECK(old.getStartAppearanceCount() == LightningAppearanceTemplate::AC_onePerBolt && old.getEndAppearanceCount() == LightningAppearanceTemplate::AC_onePerBolt);
            CHECK(old.getLargeBoltAmplitude().getControlPointCount() == 4 && old.getLargeBoltBaseAmplitude() == 2.0f && old.getSmallBoltBaseAmplitude() == 4.0f);
            CHECK(old.getLargeBoltShaderStretchDistance() == 0.75f && old.getSmallBoltShaderStretchDistance() == 0.75f && old.getLargeBoltChaos() == 1.5f && old.getSmallBoltChaos() == 2.5f);
            CHECK(old.getStartAppearancePath() == "a" && old.getSoundPath() == "c");
        }
        // SWSH
        {
            SwooshAppearanceTemplate src;
            src.setColor(0.1f, 0.2f, 0.3f);
            src.setAlpha(0.4f);
            src.setWidth(0.5f);
            src.setStartAppearancePath("appearance/s.apt");
            src.setEndAppearancePath("appearance/e.apt");
            src.setSoundPath("sound/s.snd");
            src.setFadeAlpha(SwooshAppearanceTemplate::FA_7);
            src.setTaperGeometry(SwooshAppearanceTemplate::TG_3);
            src.setMultiplyColorByAlpha(true);
            src.setStartAppearancePosition(SwooshAppearanceTemplate::AP_random);
            src.setEndAppearancePosition(SwooshAppearanceTemplate::AP_top);
            src.setSamplesPerSecond(1000.0f);
            CHECK(src.getSamplesPerSecond() == 256.0f);
            src.setSamplesPerSecond(0.0f);
            CHECK(src.getSamplesPerSecond() == 0.01f);
            src.setSamplesPerSecond(45.0f);
            src.setSamplePositionCount(1);
            CHECK(src.getSamplePositionCount() == 2u);
            src.setSamplePositionCount(99999);
            CHECK(src.getSamplePositionCount() == 4096u);
            src.setSamplePositionCount(20);
            src.setSplineSubQuads(-4);
            CHECK(src.getSplineSubQuads() == 0);
            src.setSplineSubQuads(100);
            CHECK(src.getSplineSubQuads() == 16);
            src.setSplineSubQuads(7);
            src.setShaderStretchDistance(1.25f);
            src.setShaderScrollSpeed(0.125f);
            Writer w;
            src.write(w);
            MemoryFiles::files()["appearance/test.swh"] = w.bytes();
            const AppearanceTemplate *t = AppearanceTemplateList::fetch("appearance/test.swh");
            const SwooshAppearanceTemplate *s = dynamic_cast<const SwooshAppearanceTemplate *>(t);
            CHECK(s != nullptr);
            if (s)
            {
                CHECK(s->getColor().a == 1.0f && s->getColor().r == 0.1f && s->getColor().b == 0.3f && s->getAlpha() == 0.4f && s->getWidth() == 0.5f);
                CHECK(s->getStartAppearancePath() == "appearance/s.apt" && s->getEndAppearancePath() == "appearance/e.apt" && s->getSoundPath() == "sound/s.snd");
                CHECK(s->getFadeAlpha() == SwooshAppearanceTemplate::FA_7 && s->getTaperGeometry() == SwooshAppearanceTemplate::TG_3 && s->isMultiplyColorByAlpha());
                CHECK(s->getStartAppearancePosition() == SwooshAppearanceTemplate::AP_random && s->getEndAppearancePosition() == SwooshAppearanceTemplate::AP_top);
                CHECK(s->getSamplesPerSecond() == 45.0f && s->getSamplePositionCount() == 20u && s->getSplineSubQuads() == 7);
                CHECK(s->getShaderStretchDistance() == 1.25f && s->getShaderScrollSpeed() == 0.125f);
                CHECK(s->createAppearance() == nullptr);
            }
            AppearanceTemplateList::release(t);
            // constructor defaults of the two constructors
            SwooshAppearanceTemplate def;
            CHECK(def.getWidth() == 0.06f && def.getColor().g == 0.0f && def.getFadeAlpha() == SwooshAppearanceTemplate::FA_4 && def.getSamplesPerSecond() == 30.0f);
            SwooshAppearanceTemplate named("appearance/n.swh");
            CHECK(named.getWidth() == 0.1f && named.getColor().g == 1.0f && named.getSamplePositionCount() == 10u && named.getSplineSubQuads() == 5);
            SwooshAppearanceTemplate::setFullVisibilitySpeed(3.0f);
            SwooshAppearanceTemplate::setNoVisibilitySpeed(1.0f);
            CHECK(SwooshAppearanceTemplate::getFullVisibilitySpeed() == 3.0f && SwooshAppearanceTemplate::getNoVisibilitySpeed() == 1.0f);
        }
        // hue conversion
        {
            float h, s, v;
            SwooshAppearanceTemplate::rgbToHsv(1.0f, 0.0f, 0.0f, h, s, v);
            CHECK(h == 0.0f && s == 1.0f && v == 1.0f);
            SwooshAppearanceTemplate::rgbToHsv(0.0f, 1.0f, 0.0f, h, s, v);
            CHECK(h == 120.0f);
            SwooshAppearanceTemplate::rgbToHsv(0.0f, 0.0f, 1.0f, h, s, v);
            CHECK(h == 240.0f);
            SwooshAppearanceTemplate::rgbToHsv(1.0f, 0.0f, 1.0f, h, s, v);
            CHECK(h == 300.0f);
            SwooshAppearanceTemplate::rgbToHsv(1.0f, 0.5f, 0.0f, h, s, v);
            CHECK(h == 30.0f);
            SwooshAppearanceTemplate::rgbToHsv(0.0f, 0.0f, 0.0f, h, s, v);
            CHECK(h == -1.0f && s == 0.0f && v == 0.0f);
            SwooshAppearanceTemplate::rgbToHsv(0.5f, 0.5f, 0.5f, h, s, v);
            CHECK(h == 0.0f && s == 0.0f && v == 0.5f);
            SwooshAppearanceTemplate::rgbToHsv(1.0f, 0.0f, 0.25f, h, s, v);
            CHECK(h > 340.0f && h < 360.0f);
        }
        AppearanceTemplateList::remove();
        AppearanceTemplateList::setFileProvider(nullptr);
    }

    void testConfig()
    {
        g_section = "ConfigClientParticle";
        ConfigClientParticle::resetForTest();
        CHECK(ConfigClientParticle::getMaxQuadParticles() == 2048 && ConfigClientParticle::getMaxMeshParticles() == 512 && ConfigClientParticle::getMaxParticleAttachments() == 1024);
        CHECK(ConfigClientParticle::getMinGlobalLodDistance() == 20.0f && ConfigClientParticle::getMaxGlobalLodDistance() == 200.0f && ConfigClientParticle::getSwooshCullDistance() == 256.0f);
        static bool enabled = true;
        ConfigClientParticle::setParticlesEnabledHook([](bool e) { enabled = e; });
        ConfigFile cfg;
        cfg.loadString("[ClientParticle]\ndisable=true\nmaxQuadParticles=100\nmaxMeshParticles=9999\nmaxParticleAttachments=-5\n"
                       "minGlobalLodDistance=50\nmaxGlobalLodDistance=3000\nswooshCullDistance=12.5\n", "");
        ConfigClientParticle::install(&cfg);
        CHECK(!enabled);
        CHECK(ConfigClientParticle::getMaxQuadParticles() == 100);
        CHECK(ConfigClientParticle::getMaxMeshParticles() == 512);          // larger than the limit: the limit stays
        CHECK(ConfigClientParticle::getMaxParticleAttachments() == 0);      // negative: zero
        CHECK(ConfigClientParticle::getMinGlobalLodDistance() == 50.0f && ConfigClientParticle::getMaxGlobalLodDistance() == 3000.0f);
        CHECK(ConfigClientParticle::getSwooshCullDistance() == 12.5f);
        ConfigClientParticle::setMinGlobalLodDistance(99999.0f);
        CHECK(ConfigClientParticle::getMinGlobalLodDistance() == 3000.0f && ConfigClientParticle::getMaxGlobalLodDistance() == 4096.0f);   // clamped to 4096, then swapped
        ConfigClientParticle::setMaxGlobalLodDistance(1.0f);   // clamped up to 10, then swapped below the min
        CHECK(ConfigClientParticle::getMaxGlobalLodDistance() >= ConfigClientParticle::getMinGlobalLodDistance());
        ConfigClientParticle::resetForTest();
        ConfigClientParticle::install(nullptr);
        CHECK(ConfigClientParticle::getMaxQuadParticles() == 2048);
        ConfigClientParticle::resetForTest();
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    CrashTrace::install();
    PerThreadData::install();
    MemoryBlockManager::install(false);
    PersistentCrcString::install();
    CrcLowerString::install();
    Random::install(1);
    SoundTemplateList::install();   // the emitter sound paths are fetched through it (no audio file system: the fetch yields NULL)
    try
    {
        testIffWriter();
        testColorRamp();
        testTiming();
        testTexture();
        testShapes();
        testDescriptions();
        testAttachment();
        testEmitterVersions();
        testGroupAndEffect();
        testTemplates();
        testConfig();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION in [%s]: %s\n", g_section, e.what());
        ++g_failures;
    }
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    std::printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures ? 1 : 0;
}
