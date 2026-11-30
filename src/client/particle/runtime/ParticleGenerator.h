// ParticleGenerator.h -- abstract base of ParticleEmitter and ParticleEmitterGroup: a world space extent and the parent effect appearance.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEGENERATOR_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEGENERATOR_H

#include "BoxExtent.h"

class Camera;
class Object;
class ParticleEffectAppearance;

class ParticleGenerator
{
public:
    explicit ParticleGenerator(const ParticleEffectAppearance *parentParticleEffectAppearance);
    virtual ~ParticleGenerator();

    virtual void addToCameraScene(const Camera *camera, const Object *object) const = 0;   // slot 1
    virtual void alter(float deltaTime) = 0;                                                // slot 2
    virtual void restart() = 0;                                                             // slot 3
    virtual bool isDeletable() const = 0;                                                   // slot 4
    virtual void setOwner(Object *newOwner) = 0;                                            // slot 5
    virtual void addToWorld() = 0;                                                          // slot 6
    virtual void removeFromWorld() = 0;                                                     // slot 7
    virtual int getParticleCount() const = 0;                                               // slot 8
    virtual const BoxExtent &getExtent() const = 0;                                         // slot 9

    const ParticleEffectAppearance &getParentParticleEffectAppearance() const;

protected:
    mutable BoxExtent m_extent_w;                                                           // +4

private:
    ParticleGenerator(const ParticleGenerator &);
    ParticleGenerator &operator=(const ParticleGenerator &);

    const ParticleEffectAppearance *const m_parentParticleEffectAppearance;                 // +0x38
};

#endif
