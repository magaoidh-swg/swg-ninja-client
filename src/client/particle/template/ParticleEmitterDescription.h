// ParticleEmitterDescription.h -- everything one emitter needs: its timing, the emitter shape and the motion curves, the particle generation
// curves and the description of the particle it spawns.
//
//
// Function addresses
//   static init of the default emitter name ctor copy ctor operator dtor setSoundPath
//   initializeDefault the sixteen setDefault* curve functions getSoundPath setEmitterLifeTime
//   getEmitterLifeTimeMin / Max setEmitterLodDistance getEmitterLodDistanceMin / Max
//   isEmitterUsingGlobalLod isEmitterUsingNoLod isInfiniteLooping load write
//     = load_0000 .. load_0014, all served by loadVersion() here
// On disk: FORM EMTR { FORM 0000..0014 { [PTIM from 0002]  16 WVFM forms  chunk 0000 {...}  the particle description FORM (PTQD / PTMH / old PTCL) } }.
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEMITTERDESCRIPTION_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEMITTERDESCRIPTION_H

#include "ParticleDescription.h"
#include "ParticleEmitterShape.h"
#include "ParticleTiming.h"
#include "WaveForm.h"

#include <string>

class Iff;
class SoundTemplate;
namespace ParticleIff { class Writer; }

class ParticleEmitterDescription
{
public:
    enum ParticleOrientation
    {
        PO_faceCamera, PO_orientWithVelocity, PO_orientWithVelocityBankToCamera
    };
    enum EmitDirection
    {
        ED_omni = 0, ED_directional, ED_invalid = -1
    };
    enum GenerationType
    {
        G_rate, G_distance
    };
    enum FlockingType
    {
        FT_none, FT_air, FT_ground, FT_water
    };
    enum FlockCageShape
    {
        FCS_rectangle, FCS_cylinder
    };
    enum FlockCageEdgeType
    {
        FCET_soft, FCET_hard
    };

    ParticleEmitterDescription();
    ParticleEmitterDescription(const ParticleEmitterDescription &other);
    ~ParticleEmitterDescription();
    ParticleEmitterDescription &operator=(const ParticleEmitterDescription &other);

    void load(Iff &iff);
    void write(ParticleIff::Writer &sink) const;
    void initializeDefault();
    bool isInfiniteLooping() const;

    // The default curves, in member order (emitter, then particle).
    static void setDefaultEmitterTranslationX(WaveForm &), setDefaultEmitterTranslationY(WaveForm &), setDefaultEmitterTranslationZ(WaveForm &);
    static void setDefaultEmitterRotationX(WaveForm &), setDefaultEmitterRotationY(WaveForm &), setDefaultEmitterRotationZ(WaveForm &);
    static void setDefaultEmitterDistance(WaveForm &), setDefaultEmitterShapeSize(WaveForm &), setDefaultEmitterSpread(WaveForm &);
    static void setDefaultParticleGenerationRate(WaveForm &), setDefaultParticleEmitSpeed(WaveForm &), setDefaultParticleInheritVelocityPercent(WaveForm &);
    static void setDefaultParticleClusterCount(WaveForm &), setDefaultParticleClusterRadius(WaveForm &);
    static void setDefaultParticleLifeTime(WaveForm &), setDefaultParticleWeight(WaveForm &);

    void setEmitterLifeTime(float lo, float hi);
    float getEmitterLifeTimeMin() const { return m_emitterLifeTimeMin; }
    float getEmitterLifeTimeMax() const { return m_emitterLifeTimeMax; }
    void setEmitterLodDistance(float lo, float hi);
    void setEmitterLodDistanceNone() { m_emitterLodDistanceMin = m_emitterLodDistanceMax = -2.0f; }
    void setEmitterLodDistanceGlobal() { m_emitterLodDistanceMin = m_emitterLodDistanceMax = -1.0f; }
    float getEmitterLodDistanceMin() const;
    float getEmitterLodDistanceMax() const;
    bool isEmitterUsingGlobalLod() const;
    bool isEmitterUsingNoLod() const;
    void setSoundPath(const std::string &path);
    const std::string &getSoundPath() const { return m_soundPath; }

    // the data members, in the original's order; the initialisers are the values the constructor stores
    ParticleDescription  *m_particleDescription = nullptr;          // owned; the constructor creates a quad description
    ParticleTiming        m_timing;
    EmitDirection         m_emitterEmitDirection = ED_omni;
    GenerationType        m_generationType = G_rate;
    ParticleEmitterShape *m_emitterShape = nullptr;                  // owned; the constructor creates a circle
    bool                  m_emitterLoopImmediately = false;
    float                 m_emitterMaxParticles = 256.0f;
    bool                  m_emitterOneShot = false;
    int                   m_emitterOneShotMin = 8, m_emitterOneShotMax = 8;

    WaveForm m_emitterTranslationX, m_emitterTranslationY, m_emitterTranslationZ;
    WaveForm m_emitterRotationX, m_emitterRotationY, m_emitterRotationZ;
    WaveForm m_emitterDistance, m_emitterShapeSize, m_emitterSpread;

    bool                  m_particleRandomInitialRotation = false;
    ParticleOrientation   m_particleOrientation = PO_faceCamera;
    bool                  m_particleVisible = true;

    WaveForm m_particleGenerationRate, m_particleEmitSpeed, m_particleInheritVelocityPercent, m_particleClusterCount;
    WaveForm m_particleClusterRadius, m_particleLifeTime, m_particleWeight;

    bool                  m_particleGroundCollision = false, m_particleKillParticlesOnCollision = false;
    float                 m_particleCollisionHeightAboveGround = 0.0f;
    float                 m_particleForwardVelocityMaintainedMin = 1.0f, m_particleForwardVelocityMaintainedMax = 1.0f;
    float                 m_particleUpVelocityMaintainedMin = 1.0f, m_particleUpVelocityMaintainedMax = 1.0f;
    float                 m_windResistenceGlobalPercent = 1.0f;
    bool                  m_localSpaceParticles = false;

    FlockingType          m_flockingType = FT_none;
    float                 m_flockingSeperationDistance = 5.0f, m_flockingSeperationGain = 0.4f;
    float                 m_flockingAlignmentGain = 0.3f, m_flockingCohesionGain = 0.5f;
    float                 m_flockingCageWidth = 128.0f, m_flockingCageHeight = 10.0f;
    FlockCageShape        m_flockingCageShape = FCS_rectangle;
    FlockCageEdgeType     m_flockingCageEdgeType = FCET_soft;
    float                 m_flockingHeadingChangeRadian = 0.0f, m_flockingHeadingChangeTime = 0.0f;

    float                 m_particleTimeOfDayColorPercent = 0.0f;
    bool                  m_particleSnapToTerrainOnCreation = false, m_particleAlignToTerrainNormalOnCreation = false;
    float                 m_particleSnapToTerrainOnCreationHeight = 0.0f;
    float                 m_particleChangeDirectionRadian = 0.0f, m_particleChangeDirectionTime = 0.0f;
    bool                  m_firstParticleImmediately = false, m_usePriorityParticles = false;

private:
    // One body serves the fifteen version loaders (ParticleEmitterDescription.cpp has the table of what each version reads).
    void loadVersion(Iff &iff, int version);
    // The plain data members (all but the two owned pointers and the sound path) as a tuple of references: one list that assignment uses.
    template <class Self> static auto fieldRefs(Self &self);

    const SoundTemplate *m_cachedSoundTemplate = nullptr;
    std::string          m_soundPath;
    float                m_emitterLifeTimeMin = 4.0f, m_emitterLifeTimeMax = 4.0f;
    float                m_emitterLodDistanceMin = -1.0f, m_emitterLodDistanceMax = -1.0f;
};

#endif
