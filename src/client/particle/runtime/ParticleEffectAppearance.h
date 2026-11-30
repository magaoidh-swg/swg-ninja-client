// ParticleEffectAppearance.h -- the Appearance created for a .prt particle effect: owns the emitter groups, the world extent and the playback state.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEFFECTAPPEARANCE_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEFFECTAPPEARANCE_H

#include "Appearance.h"
#include "BoxExtent.h"
#include "Colors.h"
#include "Vector.h"

#include <cstddef>
#include <vector>

class ParticleEffectAppearanceTemplate;
class ParticleEmitterGroup;
namespace DPVS { class Object; }

class ParticleEffectAppearance : public Appearance
{
public:
    friend struct ParticleTestAccess;
    static void install();
    static void remove();
    static int  getGlobalCount();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    // GLOBAL wind / lod bias / colour modifier affecting every effect
    static void setGlobalWind(const Vector &wind);
    static const Vector &getGlobalWind();
    static void setGlobalLodBias(float bias);
    static float getGlobalLodBias();
    static void setGlobalColorModifier(const VectorArgb &color);
    static const VectorArgb &getGlobalColorModifier();
    static void setGlobalWindEnabled(bool enabled);
    static bool isGlobalWindEnabled();

    explicit ParticleEffectAppearance(const ParticleEffectAppearanceTemplate *particleEffectAppearanceTemplate);
    virtual ~ParticleEffectAppearance();                           // slot 0

    virtual void *asParticleEffectAppearance();
    virtual const void *asParticleEffectAppearance() const;
    static ParticleEffectAppearance *asParticleEffectAppearance(Appearance *appearance);
    static const ParticleEffectAppearance *asParticleEffectAppearance(const Appearance *appearance);

    virtual const Sphere *getSphere() const;
    virtual const Extent *getExtent() const;
    virtual float alter(float deltaTime);
    virtual void setOwner(Object *newOwner);
    virtual void setKeepAlive(bool keepAlive);
    virtual void setScale(const Vector &scale);
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void render() const;

    void restart();
    bool isDeletable() const;
    bool isEnabled() const;
    bool isPaused() const { return m_paused; }
    bool isInfiniteLooping() const;
    void setEnabled(bool enabled);
    void setLodBias(float bias);
    void setPaused(bool paused);
    void setPlayBackRate(float playBackRate);
    void setAutoDelete(bool autoDelete);
    void setUnBounded(bool unBounded);
    void setParentParticleEffectAppearance(const ParticleEffectAppearance &parent);
    void setColorModifier(const VectorArgb &color);
    void setRestartOnRemoveFromWorld(bool restart);

    const ParticleEmitterGroup *getEmitterGroup(int index) const;
    int  getEmitterGroupCount() const;
    int  getParticleCount() const;
    bool hasAliveParticles() const;
    float getPlayBackRate() const { return m_playBackRate; }
    float getPlayBackRate_w() const;
    float getLodBias() const;
    const VectorArgb &getColorModifier() const;
    float getScale_w() const;
    float getAge() const { return m_age; }
    const BoxExtent &getBoxExtent() const { return m_extent; }
    const ParticleEffectAppearance *getParentParticleEffectAppearance() const { return m_parentParticleEffectAppearance; }
    const ParticleEffectAppearanceTemplate *getParticleEffectAppearanceTemplate() const { return m_particleEffectAppearanceTemplate; }
    DPVS::Object *getDpvsObjectForTesting() const { return m_dpvsObject; }
    int  getAccumulatedSmallerRadiusChanges() const { return m_accumulatedSmallerRadiusChanges; }

protected:
    virtual bool realIsAlive() const;
    virtual DPVS::Object *getDpvsObject() const;

private:
    typedef std::vector<ParticleEmitterGroup *> ParticleEmitterGroups;

    ParticleEffectAppearance(const ParticleEffectAppearance &);
    ParticleEffectAppearance &operator=(const ParticleEffectAppearance &);

    const ParticleEffectAppearanceTemplate *m_particleEffectAppearanceTemplate;   // +0x54
    ParticleEmitterGroups                  *m_particleEmitterGroups;              // +0x58
    const ParticleEffectAppearance         *m_parentParticleEffectAppearance;     // +0x5c
    float                                   m_age;                                // +0x60
    float                                   m_playBackRate;                       // +0x64
    bool                                    m_paused;                             // +0x68
    bool                                    m_enabled;                            // +0x69
    BoxExtent                               m_extent;                             // +0x6c
    int                                     m_accumulatedSmallerRadiusChanges;    // +0xa0
    bool                                    m_autoDelete;                         // +0xa4
    bool                                    m_unBounded;                          // +0xa5
    DPVS::Object                           *m_dpvsObject;                         // +0xa8
    mutable Vector                          m_currentCameraPosition_w;            // +0xac
    bool                                    m_infiniteLooping;                    // +0xb8
    VectorArgb                              m_colorModifier;                      // +0xbc
    float                                   m_lodBias;                            // +0xcc
    bool                                    m_restartOnRemoveFromWorld;           // +0xd0
    float                                   m_scale_w;                            // +0xd4
};

#endif
