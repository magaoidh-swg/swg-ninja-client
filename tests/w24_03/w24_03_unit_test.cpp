// w24_03_unit_test -- behaviour of the particle description classes
// (ParticleEmitterDescription, ParticleDescription / ParticleDescriptionMesh, LightningAppearanceTemplate).
//
// The expected values below are those of the original client: the constructor, the copy
// constructor, the assignment operator, initializeDefault, ParticleDescription, the mesh description
// and the lightning template.  No asset is needed.
#include "ColorRamp.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "LightningAppearanceTemplate.h"
#include "MemoryBlockManager.h"
#include "ParticleAttachmentDescription.h"
#include "ParticleDescriptionMesh.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleEmitterDescription.h"
#include "ParticleEmitterShape.h"
#include "ParticleIff.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SoundTemplateList.h"

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
    int g_checks = 0;
    int g_failures = 0;
    const char *g_section = "";

    void check(bool ok, const char *what, int line)
    {
        ++g_checks;
        if (ok)
            return;
        ++g_failures;
        if (g_failures < 100)
            std::printf("FAIL [%s] line %d: %s\n", g_section, line, what);
    }
#define CHECK(expr) check((expr), #expr, __LINE__)

    std::vector<uint8_t> serialize(const ParticleEmitterDescription &description)
    {
        ParticleIff::Writer writer;
        description.write(writer);
        return writer.bytes();
    }

    // the control points of a curve as a flat list (percent, value, random max, random min per point)
    std::vector<float> flatten(const WaveForm &curve)
    {
        std::vector<float> out;
        for (WaveForm::ControlPointList::const_iterator i = curve.getIteratorBegin(); i != curve.getIteratorEnd(); ++i)
        {
            out.push_back(i->getPercent());
            out.push_back(i->getValue());
            out.push_back(i->getRandomMax());
            out.push_back(i->getRandomMin());
        }
        return out;
    }

    bool sameCurve(const WaveForm &a, const WaveForm &b)
    {
        return flatten(a) == flatten(b) && a.getValueMin() == b.getValueMin() && a.getValueMax() == b.getValueMax() &&
               a.getInterpolationType() == b.getInterpolationType() && a.getSampleType() == b.getSampleType();
    }

    // ---- the constructor -----------------------------------------------------------------------------------------------------------
    void testEmitterDefaults()
    {
        g_section = "emitter defaults";
        ParticleEmitterDescription d;
        CHECK(d.m_particleDescription != nullptr && d.m_particleDescription->getParticleType() == ParticleDescription::PT_quad);
        CHECK(d.m_emitterShape != nullptr && d.m_emitterShape->getEnum() == ParticleEmitterShape::Shape_circle);
        CHECK(d.m_emitterEmitDirection == ParticleEmitterDescription::ED_omni && d.m_generationType == ParticleEmitterDescription::G_rate);
        CHECK(!d.m_emitterLoopImmediately && !d.m_emitterOneShot && d.m_emitterMaxParticles == 256.0f);
        CHECK(d.m_emitterOneShotMin == 8 && d.m_emitterOneShotMax == 8);
        CHECK(!d.m_particleRandomInitialRotation && d.m_particleOrientation == ParticleEmitterDescription::PO_faceCamera && d.m_particleVisible);
        CHECK(!d.m_particleGroundCollision && !d.m_particleKillParticlesOnCollision && d.m_particleCollisionHeightAboveGround == 0.0f);
        CHECK(d.m_particleForwardVelocityMaintainedMin == 1.0f && d.m_particleForwardVelocityMaintainedMax == 1.0f);
        CHECK(d.m_particleUpVelocityMaintainedMin == 1.0f && d.m_particleUpVelocityMaintainedMax == 1.0f && d.m_windResistenceGlobalPercent == 1.0f);
        CHECK(!d.m_localSpaceParticles && d.m_flockingType == ParticleEmitterDescription::FT_none);
        CHECK(d.m_flockingSeperationDistance == 5.0f && d.m_flockingSeperationGain == 0.4f && d.m_flockingAlignmentGain == 0.3f);
        CHECK(d.m_flockingCohesionGain == 0.5f && d.m_flockingCageWidth == 128.0f && d.m_flockingCageHeight == 10.0f);
        CHECK(d.m_flockingCageShape == ParticleEmitterDescription::FCS_rectangle && d.m_flockingCageEdgeType == ParticleEmitterDescription::FCET_soft);
        CHECK(d.m_flockingHeadingChangeRadian == 0.0f && d.m_flockingHeadingChangeTime == 0.0f && d.m_particleTimeOfDayColorPercent == 0.0f);
        CHECK(!d.m_particleSnapToTerrainOnCreation && !d.m_particleAlignToTerrainNormalOnCreation && d.m_particleSnapToTerrainOnCreationHeight == 0.0f);
        CHECK(d.m_particleChangeDirectionRadian == 0.0f && d.m_particleChangeDirectionTime == 0.0f);
        CHECK(!d.m_firstParticleImmediately && !d.m_usePriorityParticles);
        CHECK(d.getEmitterLifeTimeMin() == 4.0f && d.getEmitterLifeTimeMax() == 4.0f);
        CHECK(d.isEmitterUsingGlobalLod() && !d.isEmitterUsingNoLod());
        CHECK(d.getSoundPath().empty());
        CHECK(d.m_emitterTranslationX.getControlPointCount() == 0 && d.m_particleWeight.getControlPointCount() == 0);   // the curves start empty
    }

    // ---- initializeDefault ---------------------------------------------------------------------------------------------------------
    void testEmitterInitializeDefault()
    {
        g_section = "emitter initializeDefault";
        Random::install(5);
        ParticleEmitterDescription d;
        // tamper with what the function resets and with what it leaves alone
        delete d.m_emitterShape;
        d.m_emitterShape = ParticleEmitterShape::createEmitterShape(ParticleEmitterShape::Shape_sphere);
        delete d.m_particleDescription;
        d.m_particleDescription = new ParticleDescriptionMesh;
        d.m_emitterMaxParticles = 5.0f;
        d.m_emitterOneShot = true;
        d.m_localSpaceParticles = true;
        d.m_particleVisible = false;
        d.m_particleKillParticlesOnCollision = true;
        d.m_usePriorityParticles = true;
        d.setEmitterLodDistance(10.0f, 20.0f);
        d.m_flockingType = ParticleEmitterDescription::FT_water;                 // not reset by the original
        d.m_flockingCageWidth = 77.0f;                                           // not reset
        d.m_particleSnapToTerrainOnCreation = true;                              // not reset
        d.m_particleChangeDirectionTime = 3.0f;                                  // not reset
        d.m_particleTimeOfDayColorPercent = 0.5f;                                // not reset
        d.initializeDefault();

        CHECK(d.m_emitterShape != nullptr && d.m_emitterShape->getEnum() == ParticleEmitterShape::Shape_circle);   // the shape is a circle again
        CHECK(d.m_particleDescription != nullptr && d.m_particleDescription->getParticleType() == ParticleDescription::PT_quad);
        CHECK(d.m_emitterMaxParticles == 256.0f && !d.m_emitterOneShot && !d.m_localSpaceParticles && d.m_particleVisible);
        CHECK(!d.m_particleKillParticlesOnCollision && !d.m_usePriorityParticles && d.isEmitterUsingGlobalLod());
        CHECK(d.m_flockingType == ParticleEmitterDescription::FT_water && d.m_flockingCageWidth == 77.0f);
        CHECK(d.m_particleSnapToTerrainOnCreation && d.m_particleChangeDirectionTime == 3.0f && d.m_particleTimeOfDayColorPercent == 0.5f);

        // the sixteen default curves: flat lines, with the limits of the setDefault* functions
        CHECK(flatten(d.m_emitterTranslationX) == (std::vector<float>{ 0, 0, 0, 0, 1, 0, 0, 0 }));
        CHECK(d.m_emitterShapeSize.getValueMin() == 0.0f);
        CHECK(d.m_emitterSpread.getValueMin() == 0.0f && d.m_emitterSpread.getValueMax() == 180.0f);
        CHECK(flatten(d.m_particleGenerationRate) == (std::vector<float>{ 0, 8, 0, 0, 1, 8, 0, 0 }) && d.m_particleGenerationRate.getValueMin() == 0.0f);
        CHECK(flatten(d.m_particleEmitSpeed) == (std::vector<float>{ 0, 1, 0, 0, 1, 1, 0, 0 }));
        CHECK(flatten(d.m_particleLifeTime) == (std::vector<float>{ 0, 2, 0, 0, 1, 2, 0, 0 }) && d.m_particleLifeTime.getValueMin() == 0.01f);
        CHECK(d.m_particleWeight.getControlPointCount() == 2 && d.m_particleClusterCount.getValueMin() == 0.0f && d.m_particleClusterRadius.getValueMin() == 0.0f);
        // the random curves collapse to zero whatever the draws are
        for (const WaveForm *curve : { &d.m_particleInheritVelocityPercent, &d.m_particleClusterCount, &d.m_particleClusterRadius })
            for (WaveForm::ControlPointList::const_iterator i = curve->getIteratorBegin(); i != curve->getIteratorEnd(); ++i)
                CHECK(i->getValue() == 0.0f);
    }

    // ---- copy constructor and assignment -------------------------------------------------------------------------------------------
    void fillWithValues(ParticleEmitterDescription &d)
    {
        d.initializeDefault();
        delete d.m_emitterShape;
        d.m_emitterShape = ParticleEmitterShape::createEmitterShape(ParticleEmitterShape::Shape_cube);
        delete d.m_particleDescription;
        ParticleDescriptionMesh *mesh = new ParticleDescriptionMesh;
        mesh->initializeDefault();
        mesh->setName("copy test");
        d.m_particleDescription = mesh;
        d.m_emitterEmitDirection = ParticleEmitterDescription::ED_directional;
        d.m_generationType = ParticleEmitterDescription::G_distance;
        d.m_emitterLoopImmediately = true;
        d.setEmitterLifeTime(9.0f, 3.0f);
        d.setEmitterLodDistance(250.0f, 40.0f);
        d.m_emitterMaxParticles = 77.0f;
        d.m_emitterOneShotMin = 3;
        d.m_emitterOneShotMax = 4;
        d.m_particleRandomInitialRotation = true;
        d.m_particleOrientation = ParticleEmitterDescription::PO_orientWithVelocityBankToCamera;
        d.m_particleGroundCollision = true;
        d.m_particleCollisionHeightAboveGround = 1.5f;
        d.m_particleForwardVelocityMaintainedMin = 0.25f;
        d.m_particleUpVelocityMaintainedMax = 0.75f;
        d.m_windResistenceGlobalPercent = 0.5f;
        d.m_localSpaceParticles = true;
        d.m_flockingType = ParticleEmitterDescription::FT_ground;
        d.m_flockingSeperationGain = 0.125f;
        d.m_flockingCageHeight = 33.0f;
        d.m_flockingCageShape = ParticleEmitterDescription::FCS_cylinder;
        d.m_flockingCageEdgeType = ParticleEmitterDescription::FCET_hard;
        d.m_particleTimeOfDayColorPercent = 0.625f;
        d.m_particleAlignToTerrainNormalOnCreation = true;
        d.m_particleChangeDirectionRadian = 2.0f;
        d.m_firstParticleImmediately = true;
        d.m_timing.setLoopCount(3, 5);
        d.m_timing.setStartDelay(1.0f, 2.0f);
        d.m_emitterRotationZ.insert(WaveFormControlPoint(0.5f, 42.0f, 3.0f, 1.0f));
        d.m_particleClusterCount.setValueMax(12.0f);
        d.setSoundPath("sound/w24_03_copy.snd");
    }

    void expectSameContent(const ParticleEmitterDescription &a, const ParticleEmitterDescription &b)
    {
        CHECK(a.m_emitterEmitDirection == b.m_emitterEmitDirection && a.m_generationType == b.m_generationType);
        CHECK(a.m_emitterShape != b.m_emitterShape && a.m_emitterShape->getEnum() == b.m_emitterShape->getEnum());            // own shape, same kind
        CHECK(a.m_particleDescription != b.m_particleDescription && a.m_particleDescription->getParticleType() == b.m_particleDescription->getParticleType());
        CHECK(a.m_particleDescription->getName() == b.m_particleDescription->getName());
        CHECK(a.getEmitterLifeTimeMin() == b.getEmitterLifeTimeMin() && a.getEmitterLifeTimeMax() == b.getEmitterLifeTimeMax());
        CHECK(a.getEmitterLodDistanceMin() == b.getEmitterLodDistanceMin() && a.getEmitterLodDistanceMax() == b.getEmitterLodDistanceMax());
        CHECK(a.m_emitterMaxParticles == b.m_emitterMaxParticles && a.m_emitterOneShotMin == b.m_emitterOneShotMin && a.m_emitterOneShotMax == b.m_emitterOneShotMax);
        CHECK(a.m_particleOrientation == b.m_particleOrientation && a.m_particleGroundCollision == b.m_particleGroundCollision);
        CHECK(a.m_particleForwardVelocityMaintainedMin == b.m_particleForwardVelocityMaintainedMin && a.m_particleUpVelocityMaintainedMax == b.m_particleUpVelocityMaintainedMax);
        CHECK(a.m_flockingType == b.m_flockingType && a.m_flockingCageShape == b.m_flockingCageShape && a.m_flockingCageEdgeType == b.m_flockingCageEdgeType);
        CHECK(a.m_flockingCageHeight == b.m_flockingCageHeight && a.m_particleChangeDirectionRadian == b.m_particleChangeDirectionRadian);
        CHECK(a.m_firstParticleImmediately == b.m_firstParticleImmediately && a.m_usePriorityParticles == b.m_usePriorityParticles);
        CHECK(a.m_timing.getLoopCountMin() == b.m_timing.getLoopCountMin() && a.m_timing.getLoopCountMax() == b.m_timing.getLoopCountMax());
        CHECK(a.m_timing.getStartDelayMin() == b.m_timing.getStartDelayMin() && a.m_timing.getStartDelayMax() == b.m_timing.getStartDelayMax());
        CHECK(sameCurve(a.m_emitterRotationZ, b.m_emitterRotationZ) && sameCurve(a.m_particleClusterCount, b.m_particleClusterCount));
        CHECK(sameCurve(a.m_particleLifeTime, b.m_particleLifeTime) && sameCurve(a.m_emitterSpread, b.m_emitterSpread));
        CHECK(a.getSoundPath() == b.getSoundPath());
        CHECK(serialize(a) == serialize(b));
    }

    void testEmitterCopy()
    {
        g_section = "emitter copy and assignment";
        Random::install(6);
        ParticleEmitterDescription source;
        fillWithValues(source);
        CHECK(source.getSoundPath() == "sound/w24_03_copy.snd" && source.getEmitterLifeTimeMin() == 3.0f && source.getEmitterLifeTimeMax() == 9.0f);
        CHECK(source.getEmitterLodDistanceMin() == 40.0f && source.getEmitterLodDistanceMax() == 250.0f);
        CHECK(source.m_emitterRotationZ.getControlPointCount() == 3);

        ParticleEmitterDescription copy(source);
        expectSameContent(source, copy);

        ParticleEmitterDescription assigned;
        assigned = source;
        expectSameContent(source, assigned);

        // assigning over something with other content replaces all of it
        ParticleEmitterDescription other;
        other.initializeDefault();
        other.setSoundPath("sound/other.snd");
        other.m_flockingCageWidth = 1.0f;
        other = source;
        expectSameContent(source, other);
        CHECK(other.m_flockingCageWidth == source.m_flockingCageWidth);

        // self assignment leaves everything as it is
        const std::vector<uint8_t> before = serialize(source);
        const ParticleEmitterShape *shapeBefore = source.m_emitterShape;
        const ParticleDescription *descriptionBefore = source.m_particleDescription;
        ParticleEmitterDescription &alias = source;
        source = alias;
        CHECK(serialize(source) == before && source.m_emitterShape == shapeBefore && source.m_particleDescription == descriptionBefore);

        // the copies are independent of the source
        copy.m_emitterRotationZ.clear();
        copy.m_particleDescription->setName("changed");
        CHECK(source.m_emitterRotationZ.getControlPointCount() == 3 && source.m_particleDescription->getName() == "copy test");

        // the setSoundPath changes of a copy do not touch the source
        copy.setSoundPath("sound/another.snd");
        CHECK(source.getSoundPath() == "sound/w24_03_copy.snd" && copy.getSoundPath() == "sound/another.snd");
    }

    // ---- ParticleDescription and the mesh description ------------------------------------------------------------------------------
    void testDescriptions()
    {
        g_section = "particle descriptions";
        ParticleDescriptionQuad quad;
        CHECK(quad.getName() == "Default" && !quad.isRandomRotationDirection() && !quad.getUsesParticleRelativeRotation());
        CHECK(quad.getParticleAttachmentDescriptions().empty());

        quad.initializeDefault();
        CHECK(flatten(quad.getAlpha()) == (std::vector<float>{ 0, 0, 0, 0, 0.2f, 1, 0, 0, 0.8f, 1, 0, 0, 1, 0, 0, 0 }));
        CHECK(quad.getAlpha().getValueMin() == 0.0f && quad.getAlpha().getValueMax() == 1.0f);
        CHECK(quad.getSpeedScale().getValueMin() == -4096.0f && quad.getSpeedScale().getValueMax() == 4096.0f);
        CHECK(flatten(quad.getSpeedScale()) == (std::vector<float>{ 0, 1, 0, 0, 1, 1, 0, 0 }));
        CHECK(flatten(quad.getParticleRelativeRotationX()) == (std::vector<float>{ 0, 0, 0, 0, 1, 0, 0, 0 }));
        CHECK(quad.getColor().getControlPointCount() == 2);
        float r = -1, g = -1, b = -1;
        quad.getColor().getColorAtPercent(0.0f, r, g, b);
        CHECK(r == 1.0f && g == 0.0f && b == 0.0f);                                                   // red at the start

        // a description with attachments is copied with its own attachment list
        ParticleAttachmentDescription attachment;
        attachment.initializeDefault();
        attachment.setStartPercent(0.25f, 0.5f);       // (a path would be fetched through AppearanceTemplateList, which this test does not install)
        ParticleDescription::ParticleAttachmentDescriptions list(2, attachment);
        quad.setParticleAttachmentDescriptions(list);
        CHECK(quad.getParticleAttachmentDescriptions().size() == 2 && list.empty());
        std::unique_ptr<ParticleDescription> twin(quad.clone());
        CHECK(twin->getParticleAttachmentDescriptions().size() == 2 && twin->getParticleType() == ParticleDescription::PT_quad);
        CHECK(&twin->getParticleAttachmentDescriptions() != &quad.getParticleAttachmentDescriptions());
        twin->clearParticleAttachmentDescriptions();
        CHECK(quad.getParticleAttachmentDescriptions().size() == 2 && twin->getParticleAttachmentDescriptions().empty());
        CHECK(twin->getName() == quad.getName());
        quad.setName(nullptr);
        CHECK(quad.getName().empty());                                                                // a null name empties the string

        // mesh description: curves are the +-4096 flat lines, the relative rotations start flat
        ParticleDescriptionMesh mesh;
        CHECK(mesh.getParticleType() == ParticleDescription::PT_mesh && mesh.getMeshPath().isEmpty());
        CHECK(flatten(mesh.getParticleRelativeRotationY()) == (std::vector<float>{ 0, 0, 0, 0, 1, 0, 0, 0 }));
        CHECK(mesh.getParticleRelativeRotationY().getValueMax() == 4096.0f && mesh.getParticleRelativeRotationY().getValueMin() == -4096.0f);
        mesh.initializeDefault();
        CHECK(flatten(mesh.m_scale) == (std::vector<float>{ 0, 1, 0, 0, 1, 1, 0, 0 }) && flatten(mesh.m_rotationZ) == (std::vector<float>{ 0, 0, 0, 0, 1, 0, 0, 0 }));
        std::unique_ptr<ParticleDescription> meshTwin(mesh.clone());
        CHECK(meshTwin->getParticleType() == ParticleDescription::PT_mesh);
        CHECK(sameCurve(static_cast<ParticleDescriptionMesh *>(meshTwin.get())->m_scale, mesh.m_scale));
    }

    // ---- the lightning template ----------------------------------------------------------------------------------------------------
    void testLightningDefaults()
    {
        g_section = "lightning template defaults";
        LightningAppearanceTemplate t;
        CHECK(t.getLargeBoltPercent() == 0.5f && t.getLargeBoltThickness() == 0.25f && t.getLargeBoltAlpha() == 1.0f && t.getLargeBoltChaos() == 1.0f);
        CHECK(t.getLargeBoltArc() == 0.0f && t.getLargeBoltShaderStretchDistance() == 0.5f && t.getLargeBoltShaderScrollSpeed() == 0.0f);
        CHECK(t.getSmallBoltThickness() == 0.1f && t.getSmallBoltAlpha() == 0.5f && t.getSmallBoltChaos() == 1.0f);
        CHECK(t.getSmallBoltArc() == 0.0f && t.getSmallBoltShaderStretchDistance() == 0.5f && t.getSmallBoltShaderScrollSpeed() == 0.0f);
        CHECK(t.getLargeBoltColor().a == 1.0f && t.getLargeBoltColor().r == 1.0f && t.getSmallBoltColor().b == 1.0f);
        CHECK(t.getStartAppearanceCount() == LightningAppearanceTemplate::AC_single && t.getEndAppearanceCount() == LightningAppearanceTemplate::AC_single);
        CHECK(t.getStartAppearancePath().empty() && t.getEndAppearancePath().empty() && t.getSoundPath().empty());
        CHECK(t.getLargeBoltAmplitude().getControlPointCount() == 0);
        t.setLargeBoltColor(0.1f, 0.2f, 0.3f);
        CHECK(t.getLargeBoltColor().a == 1.0f && t.getLargeBoltColor().g == 0.2f);                    // the alpha channel is left alone
        t.setLargeBoltPercent(7.0f);
        CHECK(t.getLargeBoltPercent() == 1.0f);

        // the same defaults through the constructor that takes a name
        LightningAppearanceTemplate named("appearance/w24_03.ltn", nullptr);
        CHECK(named.getLargeBoltPercent() == 0.5f && named.getSmallBoltThickness() == 0.1f);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    PersistentCrcString::install();
    CrcLowerString::install();
    Random::install(1);
    SoundTemplateList::install();      // emitter sound paths are fetched through it; with no audio file system the fetch yields null
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        testEmitterDefaults();
        testEmitterInitializeDefault();
        testEmitterCopy();
        testDescriptions();
        testLightningDefaults();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION in [%s]: %s\n", g_section, e.what());
        ++g_failures;
    }
    std::printf("w24_03_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
