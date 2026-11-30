// particle_runtime_unit_test -- behaviour tests of the clientParticle runtime (emitters, groups, effect appearance, particle pools, lightning, swoosh) on hand-built effects.
//
// The expected values are derived independently of the implementation (arithmetic on the documented behaviour, exact spline weights,
// counting arguments).
#include "crash_trace.h"
#include "AlterResult.h"
#include "Appearance.h"
#include "ConfigClientParticle.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "IffSource.h"
#include "LightningAppearance.h"
#include "LightningAppearanceTemplate.h"
#include "LightningBolt.h"
#include "LightningManager.h"
#include "MemoryBlockManagedObject.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ParticleAttachment.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEffectAppearanceTemplate.h"
#include "ParticleEffectDescription.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterDescription.h"
#include "ParticleEmitterGroup.h"
#include "ParticleEmitterGroupDescription.h"
#include "ParticleIff.h"
#include "ParticleManager.h"
#include "ParticleMesh.h"
#include "ParticleQuad.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SetupClientParticle.h"
#include "StubGraphicsApi.h"
#include "SwooshAppearance.h"
#include "SwooshAppearanceTemplate.h"
#include "Transform.h"

#include <float.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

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
#define CHECK_EQ(a, b) do { ++g_checks; if (!((a) == (b))) { report(__FILE__, __LINE__, #a " == " #b); std::printf("      %g vs %g\n", static_cast<double>(a), static_cast<double>(b)); } } while (0)
#define CHECK_NEAR(a, b, eps) do { ++g_checks; if (!(std::fabs(static_cast<double>(a) - static_cast<double>(b)) <= (eps))) { report(__FILE__, __LINE__, #a " ~= " #b); std::printf("      %.9g vs %.9g\n", static_cast<double>(a), static_cast<double>(b)); } } while (0)

    using ParticleIff::Writer;

    WaveForm constantWave(float value, float lo = -10000.0f, float hi = 10000.0f)
    {
        WaveForm w;
        w.setValueMin(lo);
        w.setValueMax(hi);
        w.insert(WaveFormControlPoint(0.0f, value));
        w.insert(WaveFormControlPoint(1.0f, value));
        return w;
    }

    // a ParticleEffectAppearanceTemplate with one group holding one emitter, built through the loader of the data package (write -> load)
    struct EffectBuilder
    {
        ParticleEmitterDescription emitter;
        ParticleTiming groupTiming;
        EffectBuilder()
        {
            emitter.initializeDefault();
            emitter.m_emitterEmitDirection = ParticleEmitterDescription::ED_omni;
            emitter.setEmitterLifeTime(4.0f, 4.0f);
            emitter.setEmitterLodDistanceNone();          // no distance based LOD: the camera does not influence the particle count
            emitter.m_particleGenerationRate = constantWave(8.0f, 0.0f);
            emitter.m_particleLifeTime = constantWave(2.0f, 0.01f);
            emitter.m_particleEmitSpeed = constantWave(1.0f, 0.0f);
            emitter.m_emitterShapeSize = constantWave(1.0f, 0.0f);
            emitter.m_particleWeight = constantWave(0.0f);
            emitter.m_timing.setLoopCount(-1, -1);
            groupTiming.setLoopCount(-1, -1);
        }
        // the templates live for the whole process like those of the AppearanceTemplateList (the test never deletes one: the destructor of AppearanceTemplate releases its
        // extents through ObjectExternals hooks of the object package that this test does not install)
        const ParticleEffectAppearanceTemplate *build(const char *name)
        {
            ParticleEmitterGroupDescription group;
            group.initializeDefault();
            ParticleEmitterGroupDescription::ParticleEmitterDescriptions emitters;
            emitters.push_back(emitter);
            group.setParticleEmitterDescriptions(emitters);
            group.setTiming(groupTiming);
            ParticleEffectDescription::ParticleEmitterGroupDescriptions groups;
            groups.push_back(group);
            ParticleEffectDescription effect;
            effect.initializeDefault();
            effect.setParticleEmitterGroupDescriptions(groups);
            ParticleTiming timing;
            timing.setLoopCount(-1, -1);
            effect.setParticleTiming(timing);
            Writer writer;
            effect.write(writer);
            Iff iff(writer.bytes());
            return new ParticleEffectAppearanceTemplate(name, &iff);
        }
    };

    struct World
    {
        Object owner;
        std::unique_ptr<ParticleEffectAppearance> effect;
        explicit World(const ParticleEffectAppearanceTemplate &t) : effect(static_cast<ParticleEffectAppearance *>(t.createAppearance())) { effect->setOwner(&owner); }
        int particles() const { return effect->getParticleCount(); }
        void run(float seconds, float step) { for (float t = 0.0f; t < seconds - 1.0e-6f; t += step) effect->alter(step); }
    };

    void testEmission()
    {
        g_section = "ParticleEmitter: generation";
        Random::install(5);

        // a rate emitter: 8 particles per second, each living 2 s -> 8 after one second, about rate * life in the steady state
        {
            EffectBuilder b;
            const ParticleEffectAppearanceTemplate *t = b.build("unit/rate.prt");
            World w(*t);
            CHECK_EQ(w.particles(), 0);
            w.run(1.0f, 0.05f);
            CHECK_NEAR(w.particles(), 7.5, 0.5);
            w.run(2.5f, 0.05f);   // t = 3.5 s, before the emitter's 4 s loop restarts it: born between 1.5 s and 3.5 s
            CHECK_NEAR(w.particles(), 16, 2);
        }

        // a one-shot emitter: the burst of 5 comes with the first alter, every particle is gone after its 2 s life, the emitter then bursts again at its loop
        {
            EffectBuilder b;
            b.emitter.m_emitterOneShot = true;
            b.emitter.m_emitterOneShotMin = b.emitter.m_emitterOneShotMax = 5;
            const ParticleEffectAppearanceTemplate *t = b.build("unit/oneshot.prt");
            World w(*t);
            w.effect->alter(0.05f);
            CHECK_EQ(w.particles(), 5);
            w.run(2.5f, 0.05f);
            CHECK_EQ(w.particles(), 0);
            int maxAfterLoop = 0;
            for (int i = 0; i < 80; ++i)
            {
                w.effect->alter(0.05f);
                if (i > 20)
                    maxAfterLoop = std::max(maxAfterLoop, w.particles());
            }
            CHECK_EQ(maxAfterLoop, 5);
        }

        // the emitter never holds more particles than m_emitterMaxParticles (rate emitter) and a one-shot burst that would exceed it is not emitted at all
        {
            EffectBuilder b;
            b.emitter.m_emitterMaxParticles = 3.0f;
            b.emitter.m_particleGenerationRate = constantWave(100.0f, 0.0f);
            const ParticleEffectAppearanceTemplate *t = b.build("unit/cap.prt");
            World w(*t);
            int maxSeen = 0;
            for (int i = 0; i < 100; ++i)
            {
                w.effect->alter(0.02f);
                maxSeen = std::max(maxSeen, w.particles());
            }
            CHECK_EQ(maxSeen, 3);

            EffectBuilder c;
            c.emitter.m_emitterOneShot = true;
            c.emitter.m_emitterOneShotMin = c.emitter.m_emitterOneShotMax = 4;
            c.emitter.m_emitterMaxParticles = 3.0f;
            const ParticleEffectAppearanceTemplate *t2 = c.build("unit/cap2.prt");
            World w2(*t2);
            w2.run(1.0f, 0.05f);
            CHECK_EQ(w2.particles(), 0);
        }
    }

    void testPlaybackAndPause()
    {
        g_section = "ParticleEffectAppearance: playback rate, pause, enable";
        EffectBuilder b;
        const ParticleEffectAppearanceTemplate *t = b.build("unit/playback.prt");

        World normal(*t);
        World fast(*t);
        fast.effect->setPlayBackRate(2.0f);
        normal.effect->alter(1.0f);
        fast.effect->alter(1.0f);
        const ParticleEmitterGroup *const g1 = normal.effect->getEmitterGroup(0);
        const ParticleEmitterGroup *const g2 = fast.effect->getEmitterGroup(0);
        CHECK(g1 != nullptr && g2 != nullptr);
        CHECK_NEAR(g1->getCurrentTime(), 1.0, 1.0e-4);
        CHECK_NEAR(g2->getCurrentTime(), 2.0, 1.0e-4);

        World paused(*t);
        paused.effect->setPaused(true);
        paused.effect->alter(1.0f);
        CHECK_EQ(paused.effect->getEmitterGroup(0)->getCurrentTime(), 0.0f);
        CHECK_EQ(paused.particles(), 0);
        paused.effect->setPaused(false);
        paused.effect->alter(0.5f);
        CHECK_NEAR(paused.effect->getEmitterGroup(0)->getCurrentTime(), 0.5, 1.0e-4);

        // a disabled effect emits nothing
        World w(*t);
        CHECK(w.effect->isEnabled());
        w.effect->setEnabled(false);
        CHECK(!w.effect->isEnabled());
        w.run(1.0f, 0.05f);
        CHECK_EQ(w.particles(), 0);
        w.effect->setEnabled(true);
        w.run(1.0f, 0.05f);
        CHECK(w.particles() > 0);
    }

    void testGlobalSwitches()
    {
        g_section = "ParticleManager / ParticleEffectAppearance statics";
        EffectBuilder b;
        const ParticleEffectAppearanceTemplate *t = b.build("unit/switch.prt");
        World w(*t);
        CHECK(ParticleManager::isParticlesEnabled());
        ParticleManager::setParticlesEnabled(false);
        CHECK(w.effect->alter(0.1f) >= AlterResult::cms_kill);
        ParticleManager::setParticlesEnabled(true);
        CHECK(w.effect->alter(0.1f) < AlterResult::cms_kill);

        // the per effect LOD bias is clamped to 0 .. 1 as well
        w.effect->setLodBias(2.0f);
        CHECK_EQ(w.effect->getLodBias(), 1.0f);
        w.effect->setLodBias(-3.0f);
        CHECK_EQ(w.effect->getLodBias(), 0.0f);
        w.effect->setLodBias(0.5f);
        CHECK_EQ(w.effect->getLodBias(), 0.5f);
        w.effect->setLodBias(1.0f);

        ParticleEffectAppearance::setGlobalLodBias(2.0f);
        CHECK_EQ(ParticleEffectAppearance::getGlobalLodBias(), 1.0f);
        ParticleEffectAppearance::setGlobalLodBias(-1.0f);
        CHECK_EQ(ParticleEffectAppearance::getGlobalLodBias(), 0.0f);
        ParticleEffectAppearance::setGlobalLodBias(0.25f);
        CHECK_EQ(ParticleEffectAppearance::getGlobalLodBias(), 0.25f);
        ParticleEffectAppearance::setGlobalLodBias(1.0f);

        ParticleEffectAppearance::setGlobalWind(Vector(1.0f, 2.0f, 3.0f));
        CHECK(ParticleEffectAppearance::getGlobalWind().x == 1.0f && ParticleEffectAppearance::getGlobalWind().y == 2.0f && ParticleEffectAppearance::getGlobalWind().z == 3.0f);
        ParticleEffectAppearance::setGlobalWind(Vector::zero);
    }

    void testGravity()
    {
        g_section = "ParticleEmitter: gravity";
        // a particle with weight 1 falls 9.8 * dt per frame: the velocity changes y by exactly weight * dt * -9.8
        EffectBuilder b;
        b.emitter.m_emitterOneShot = true;
        b.emitter.m_emitterOneShotMin = b.emitter.m_emitterOneShotMax = 1;
        b.emitter.m_particleEmitSpeed = constantWave(0.0f, 0.0f);
        b.emitter.m_emitterShapeSize = constantWave(0.0f, 0.0f);
        b.emitter.m_particleWeight = constantWave(1.0f);
        b.emitter.m_particleLifeTime = constantWave(100.0f, 0.01f);
        const ParticleEffectAppearanceTemplate *t = b.build("unit/gravity.prt");
        World w(*t);
        w.effect->alter(0.1f);
        const ParticleEmitter *const emitter = w.effect->getEmitterGroup(0)->getEmitter(0);
        CHECK_EQ(emitter->getParticleCount(), 1);
        const float y0 = emitter->getParticle(0).getVelocity().y;
        w.effect->alter(0.1f);
        const float y1 = emitter->getParticle(0).getVelocity().y;
        CHECK_NEAR(y1 - y0, -0.98, 1.0e-5);
        w.effect->alter(0.1f);
        CHECK_NEAR(emitter->getParticle(0).getVelocity().y - y1, -0.98, 1.0e-5);
    }

    void testExtent()
    {
        g_section = "ParticleEmitter: extents";
        EffectBuilder b;
        b.emitter.m_particleEmitSpeed = constantWave(3.0f, 0.0f);
        b.emitter.m_particleGenerationRate = constantWave(40.0f, 0.0f);
        const ParticleEffectAppearanceTemplate *t = b.build("unit/extent.prt");
        World w(*t);
        Transform placed;
        placed.setPosition_p(Vector(10.0f, 0.0f, -5.0f));
        w.owner.setTransform_o2p(placed);
        w.run(1.5f, 0.05f);
        const ParticleEmitter *const emitter = w.effect->getEmitterGroup(0)->getEmitter(0);
        CHECK(emitter->getParticleCount() > 10);
        const BoxExtent &box = emitter->getExtent();
        for (int i = 0; i < emitter->getParticleCount(); ++i)
        {
            const Vector &p = emitter->getParticle(i).getPosition();
            CHECK(p.x >= box.getLeft() && p.x <= box.getRight() && p.y >= box.getBottom() && p.y <= box.getTop() && p.z >= box.getBack() && p.z <= box.getFront());
        }
        // the group encloses the emitter
        const BoxExtent &groupBox = w.effect->getEmitterGroup(0)->getExtent();
        CHECK(groupBox.getLeft() <= box.getLeft() && groupBox.getRight() >= box.getRight() && groupBox.getBottom() <= box.getBottom() && groupBox.getTop() >= box.getTop());
        // the emitter sits where the owner is
        CHECK_NEAR(w.effect->getEmitterGroup(0)->getObject()->getTransform_o2w().matrix[0][3], 10.0, 1.0e-4);
    }

    void testFiniteLooping()
    {
        g_section = "ParticleEmitter: finite looping";
        EffectBuilder b;
        b.emitter.m_emitterOneShot = true;
        b.emitter.m_emitterOneShotMin = b.emitter.m_emitterOneShotMax = 3;
        b.emitter.setEmitterLifeTime(1.0f, 1.0f);
        b.emitter.m_particleLifeTime = constantWave(0.5f, 0.01f);
        b.emitter.m_timing.setLoopCount(0, 0);
        b.groupTiming.setLoopCount(0, 0);
        const ParticleEffectAppearanceTemplate *t = b.build("unit/finite.prt");
        World w(*t);
        w.effect->alter(0.05f);
        CHECK(w.effect->hasAliveParticles());
        w.run(6.0f, 0.05f);
        CHECK_EQ(w.particles(), 0);
        CHECK(!w.effect->hasAliveParticles());
    }

    void testPools()
    {
        g_section = "Particle pools";
        // quads: a normal particle may fill the pool up to the configured maximum, a priority particle up to twice that
        const int maxQuads = ConfigClientParticle::getMaxQuadParticles();
        CHECK(!ParticleQuad::isParticlePoolFull(false));
        std::vector<ParticleQuad *> quads;
        while (!ParticleQuad::isParticlePoolFull(false) && static_cast<int>(quads.size()) < maxQuads * 3)
            quads.push_back(new ParticleQuad);
        CHECK_EQ(static_cast<int>(quads.size()), maxQuads);
        CHECK(ParticleQuad::isParticlePoolFull(false));
        CHECK(!ParticleQuad::isParticlePoolFull(true));
        while (!ParticleQuad::isParticlePoolFull(true) && static_cast<int>(quads.size()) < maxQuads * 3)
            quads.push_back(new ParticleQuad);
        CHECK_EQ(static_cast<int>(quads.size()), maxQuads * 2);
        for (size_t i = 0; i < quads.size(); ++i)
            delete quads[i];
        CHECK(!ParticleQuad::isParticlePoolFull(true));
        CHECK_EQ(ParticleQuad::getGlobalCount(), 0);

        std::vector<ParticleMesh *> meshes;
        const int maxMeshes = ConfigClientParticle::getMaxMeshParticles();
        while (!ParticleMesh::isParticlePoolFull() && static_cast<int>(meshes.size()) < maxMeshes * 2)
            meshes.push_back(new ParticleMesh);
        CHECK_EQ(static_cast<int>(meshes.size()), maxMeshes);
        for (size_t i = 0; i < meshes.size(); ++i)
            delete meshes[i];
        CHECK(!ParticleMesh::isParticlePoolFull());

        CHECK(!ParticleAttachment::isPoolFull());
    }

    // ---- lightning --------------------------------------------------------------------------------------------------------------------------------------
    void testLightning()
    {
        g_section = "Lightning";
        Random::install(11);
        LightningAppearance::install();
        CHECK_EQ(LightningManager::getBoltCount(), 50);
        for (int i = 0; i < LightningManager::getBoltCount(); ++i)
        {
            const LightningBolt *const shape = LightningManager::getBolt(i);
            for (int j = 0; j < LightningBolt::getNumberOfPoints(); ++j)
            {
                const Vector &p = shape->getPoint(j);
                CHECK(std::fabs(p.x) <= 1.0f && std::fabs(p.y) <= 1.0f && std::fabs(p.z) <= 1.0f);
            }
        }
        // out of range indices are clamped
        CHECK(LightningManager::getBolt(-5) == LightningManager::getBolt(0));
        CHECK(LightningManager::getBolt(1000) == LightningManager::getBolt(49));
        CHECK(&LightningManager::getBolt(3)->getPoint(1000) == &LightningManager::getBolt(3)->getPoint(99));

        // the curve through the end points: exact at the ends, the Catmull-Rom weights at t = 0.5 are (-1/16, 9/16, 9/16, -1/16)
        {
            const Vector s(0.0f, 0.0f, 0.0f);
            const Vector e(4.0f, 2.0f, -6.0f);
            const Vector a = LightningBolt::getCurvePoint(s, e, 0.0f, 0.5f);
            const Vector z = LightningBolt::getCurvePoint(s, e, 1.0f, 0.5f);
            CHECK(a.x == 0.0f && a.y == 0.0f && a.z == 0.0f);
            CHECK(z.x == 4.0f && z.y == 2.0f && z.z == -6.0f);
            const Vector flat = LightningBolt::getCurvePoint(s, e, 0.5f, 0.0f);   // arc 0: the outer control points coincide with the ends
            CHECK(flat.x == 2.0f && flat.y == 1.0f && flat.z == -3.0f);
            // arc 0.5, end points (0,0,0) (3,4,0): L = 5 * 4 * 0.5 = 10, the outer control points hang 10 below, the curve bows up by 2 * (1/16) * 10 = 1.25
            const Vector bow = LightningBolt::getCurvePoint(Vector(0.0f, 0.0f, 0.0f), Vector(3.0f, 4.0f, 0.0f), 0.5f, 0.5f);
            CHECK_NEAR(bow.x, 1.5, 1.0e-6);
            CHECK_NEAR(bow.y, 3.25, 1.0e-6);
            CHECK_NEAR(bow.z, 0.0, 1.0e-6);
            // t is clamped to [0, 1]
            const Vector before = LightningBolt::getCurvePoint(s, e, -3.0f, 0.5f);
            CHECK(before.x == 0.0f && before.y == 0.0f);
        }

        // the manager's bolt timers run with alter()
        {
            const LightningBolt *const shape = LightningManager::getBolt(0);
            const float before = shape->getTime();
            LightningManager::alter(0.25f);
            CHECK_NEAR(shape->getTime() - before, 0.25, 1.0e-6);
        }

        // an appearance with two bolts
        {
            LightningAppearanceTemplate &tmpl = *new LightningAppearanceTemplate;   // process lifetime (see EffectBuilder::build)
            tmpl.setLargeBoltPercent(1.0f);
            std::unique_ptr<LightningAppearance> lightning(static_cast<LightningAppearance *>(tmpl.createAppearance()));
            CHECK(lightning != nullptr);
            Object owner;
            lightning->setOwner(&owner);
            CHECK_EQ(lightning->getBoltCount(), 0);
            lightning->setBolt(0, Vector(0.0f, 0.0f, 0.0f), Vector(10.0f, 0.0f, 0.0f));
            lightning->setBolt(1, Vector(0.0f, 4.0f, 0.0f), Vector(10.0f, 4.0f, 8.0f));
            CHECK_EQ(lightning->getBoltCount(), 2);
            // before the first alter the offsets are zero: the averages are the mean of the end points
            Vector s = lightning->getAverageStartPosition();
            Vector e = lightning->getAverageEndPosition();
            CHECK(s.x == 0.0f && s.y == 2.0f && s.z == 0.0f);
            CHECK(e.x == 10.0f && e.y == 2.0f && e.z == 4.0f);
            // setting the same bolt again only moves its end points
            lightning->setBolt(1, Vector(0.0f, 4.0f, 0.0f), Vector(10.0f, 4.0f, 8.0f));
            CHECK_EQ(lightning->getBoltCount(), 2);

            float result = 1.0f;
            for (int i = 0; i < 30; ++i)
                result = lightning->alter(1.0f / 30.0f);
            CHECK_EQ(result, 0.0f);
            CHECK_NEAR(lightning->getAge(), 1.0, 1.0e-4);
            const BoxExtent &box = lightning->getBoxExtent();
            CHECK(box.getRight() > box.getLeft() && box.getSphere().getRadius() > 4.0f);
            // the bolt wanders around its end points but stays near the line
            s = lightning->getAverageStartPosition();
            CHECK(std::fabs(s.x) < 3.0f && std::fabs(s.y - 2.0f) < 3.0f && std::fabs(s.z) < 3.0f);

            lightning->setPaused(true);
            const float age = lightning->getAge();
            lightning->alter(1.0f);
            CHECK_EQ(lightning->getAge(), age);
        }
    }

    // ---- swoosh -----------------------------------------------------------------------------------------------------------------------------------------
    void testSwoosh()
    {
        g_section = "Swoosh";
        SwooshAppearance::install();
        SwooshAppearanceTemplate &tmpl = *new SwooshAppearanceTemplate;   // process lifetime; defaults: 30 samples per second, 10 positions
        CHECK_EQ(tmpl.getSamplePositionCount(), 10u);

        Object owner;
        Object reference;
        std::unique_ptr<SwooshAppearance> swoosh(new SwooshAppearance(&tmpl, &reference));
        swoosh->setOwner(&owner);
        CHECK_EQ(swoosh->getSampleCount(), 0u);
        float result = 1.0f;
        unsigned previousCount = 0;
        for (int k = 0; k < 4; ++k)
        {
            Transform t;
            t.setPosition_p(Vector(static_cast<float>(k), 0.0f, 0.0f));
            reference.setTransform_o2p(t);
            result = swoosh->alter(1.0f / 30.0f);
            CHECK(swoosh->getSampleCount() >= previousCount);
            previousCount = swoosh->getSampleCount();
        }
        CHECK(previousCount >= 3);
        CHECK_EQ(result, 0.0f);
        for (int k = 4; k < 30; ++k)
        {
            Transform t;
            t.setPosition_p(Vector(static_cast<float>(k), 0.0f, 0.0f));
            reference.setTransform_o2p(t);
            swoosh->alter(1.0f / 30.0f);
        }
        CHECK_EQ(swoosh->getSampleCount(), 10u);       // the ring holds the template's 10 positions
        // the bounding box follows the trail: the newest ten samples lie between x = 20 and x = 29
        const BoxExtent &box = swoosh->getBoxExtent();
        CHECK(box.getRight() >= 28.0f && box.getLeft() >= 18.0f && box.getLeft() <= 24.0f);

        // kill(): the swoosh stops sampling, repeats its last sample until the ring has run out (at most one ring length of frames) and then reports itself dead
        CHECK_EQ(swoosh->alter(1.0f / 30.0f), 0.0f);
        swoosh->kill();
        int frames = 0;
        float last = 0.0f;
        while (frames < 40 && last < AlterResult::cms_kill)
        {
            last = swoosh->alter(1.0f / 30.0f);
            ++frames;
        }
        CHECK(last >= AlterResult::cms_kill);
        CHECK(frames >= 2 && frames <= 12);

        // a swoosh whose reference object is gone kills itself the same way
        std::unique_ptr<SwooshAppearance> orphan(new SwooshAppearance(&tmpl, static_cast<Object *>(nullptr)));
        orphan->setOwner(&owner);
        frames = 0;
        last = 0.0f;
        while (frames < 60 && last < AlterResult::cms_kill)
        {
            last = orphan->alter(1.0f / 30.0f);
            ++frames;
        }
        CHECK(last >= AlterResult::cms_kill);

        // the fade alpha of the draw (modes are the values of the FadeAlpha enumeration): exact values of the documented formulas
        typedef SwooshAppearanceTemplate T;
        const T::FadeAlpha none = static_cast<T::FadeAlpha>(0);
        const T::FadeAlpha linear = static_cast<T::FadeAlpha>(4);        // alpha - (1 - percent) * alpha
        const T::FadeAlpha doubled = static_cast<T::FadeAlpha>(3);       // alpha - (1 - 2 * percent) * alpha
        const T::FadeAlpha squared = static_cast<T::FadeAlpha>(5);       // alpha - (1 - percent * percent) * alpha
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(0.8f, 0.3f, none), 0.8f);
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(1.0f, 0.0f, linear), 0.0f);
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(1.0f, 0.5f, linear), 0.5f);
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(1.0f, 1.0f, linear), 1.0f);
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(2.0f, 0.25f, doubled), 1.0f);     // 2 - (1 - 0.5) * 2
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(1.0f, 0.5f, squared), 0.25f);     // 1 - (1 - 0.25)
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(1.0f, -1.0f, linear), 0.0f);      // clamped below
        CHECK_EQ(SwooshAppearance::calculateFadeAlpha(1.0f, 3.0f, linear), 1.0f);       // clamped to the alpha
    }

    // the taper of a swoosh quad edge between a "top" and a "bottom" position (expected values by hand)
    void testSwooshTaper()
    {
        g_section = "SwooshAppearance::getTaperGeometry";
        typedef SwooshAppearanceTemplate T;
        const Vector top(0.0f, 0.0f, 0.0f);
        const Vector bottom(8.0f, 16.0f, 32.0f);
        Vector r(-1.0f, -1.0f, -1.0f);

        // TG_none gives the bottom whatever the percent
        SwooshAppearance::getTaperGeometry(0.25f, T::TG_none, top, bottom, r);
        CHECK(r.x == 8.0f && r.y == 16.0f && r.z == 32.0f);

        // TG_0 / TG_1 / TG_2: the delta scaled by percent * 4 / 3 / 2, clamped to [0, 1]
        SwooshAppearance::getTaperGeometry(0.125f, T::TG_0, top, bottom, r);
        CHECK(r.x == 4.0f && r.y == 8.0f && r.z == 16.0f);
        SwooshAppearance::getTaperGeometry(0.5f, T::TG_0, top, bottom, r);
        CHECK(r.x == 8.0f && r.y == 16.0f && r.z == 32.0f);                  // clamped to the bottom
        SwooshAppearance::getTaperGeometry(0.25f, T::TG_1, top, bottom, r);
        CHECK(r.x == 6.0f && r.y == 12.0f && r.z == 24.0f);
        SwooshAppearance::getTaperGeometry(0.25f, T::TG_2, top, bottom, r);
        CHECK(r.x == 4.0f && r.y == 8.0f && r.z == 16.0f);
        SwooshAppearance::getTaperGeometry(-0.5f, T::TG_2, top, bottom, r);
        CHECK(r.x == 0.0f && r.y == 0.0f && r.z == 0.0f);                    // clamped to the top

        // TG_3 .. TG_9: the delta times percent^1, ^2, ^4, ^6, ^8, ^10, ^12 (percent 0.5: exact powers of two)
        const float expected[7] = { 0.5f, 0.25f, 0.0625f, 0.015625f, 0.00390625f, 0.0009765625f, 0.000244140625f };
        for (int i = 0; i < 7; ++i)
        {
            SwooshAppearance::getTaperGeometry(0.5f, static_cast<T::TaperGeometry>(T::TG_3 + i), top, bottom, r);
            CHECK(r.x == 8.0f * expected[i]);
            CHECK(r.y == 16.0f * expected[i]);
            CHECK(r.z == 32.0f * expected[i]);
        }

        // the result starts at the top: top + delta * scale
        const Vector top2(1.0f, 2.0f, 3.0f);
        SwooshAppearance::getTaperGeometry(0.5f, T::TG_3, top2, bottom, r);
        CHECK(r.x == 1.0f + 3.5f && r.y == 2.0f + 7.0f && r.z == 3.0f + 14.5f);

        // the result may alias the bottom argument (the caller passes b twice)
        Vector b(8.0f, 16.0f, 32.0f);
        SwooshAppearance::getTaperGeometry(0.5f, T::TG_4, top, b, b);
        CHECK(b.x == 2.0f && b.y == 4.0f && b.z == 8.0f);
    }
}

#define RUN(f) do { f(); std::printf("  %s: done\n", g_section); } while (0)

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CrashTrace::install();
    AddVectoredExceptionHandler(1, [](EXCEPTION_POINTERS *ep) -> LONG { if (ep->ExceptionRecord->ExceptionCode == 0xC0000005) std::printf("access violation at rva %08lx (base %p)\n", static_cast<unsigned long>(reinterpret_cast<uintptr_t>(ep->ExceptionRecord->ExceptionAddress) - reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))), static_cast<void *>(GetModuleHandleA(nullptr))); return EXCEPTION_CONTINUE_SEARCH; });
    unsigned int cw = 0;
    _controlfp_s(&cw, _PC_24, _MCW_PC);   // the retail client runs the x87 unit at 24 bits

    PerThreadData::install();
    MemoryBlockManager::install(false);
    PersistentCrcString::install();
    CrcLowerString::install();
    Random::install(1);
    Transform::install();
    FoundationDebug::setThrowOnFatal(true);
    StubGraphicsApi::install();   // the emitters' LocalShaderPrimitive owns a DynamicVertexBuffer
    Object::install(false);
    MemoryBlockManagedObject::install();
    ParticleEffectAppearanceTemplate::install();
    ParticleEmitterGroup::install();
    ParticleEmitter::install();
    ParticleMesh::install();
    ParticleQuad::install();
    ParticleAttachment::install();
    ParticleManager::install();
    ParticleEffectAppearance::install();

    RUN(testEmission);
    RUN(testPlaybackAndPause);
    RUN(testGlobalSwitches);
    RUN(testGravity);
    RUN(testExtent);
    RUN(testFiniteLooping);
    RUN(testPools);
    RUN(testLightning);
    RUN(testSwoosh);
    RUN(testSwooshTaper);

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
