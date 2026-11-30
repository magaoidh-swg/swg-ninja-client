// ParticleEmitterGroup.h -- one group of emitters of an effect (a FORM EMGP of the .prt file) with its own start delay and loop count.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEMITTERGROUP_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEMITTERGROUP_H

#include "MemoryBlockManagedObject.h"
#include "ParticleGenerator.h"
#include "Watcher.h"

#include <cstddef>
#include <vector>

class ParticleEmitter;
class ParticleEmitterGroupDescription;

class ParticleEmitterGroup : public ParticleGenerator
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

    ParticleEmitterGroup(const ParticleEmitterGroupDescription &particleEmitterGroupDescription, const ParticleEffectAppearance *particleEffectAppearance);
    virtual ~ParticleEmitterGroup();                         // slot 0

    virtual void addToCameraScene(const Camera *camera, const Object *object) const;   // slot 1
    virtual void alter(float deltaTime);                     // slot 2
    virtual void restart();                                  // slot 3
    virtual bool isDeletable() const;                        // slot 4
    virtual void setOwner(Object *newOwner);                 // slot 5
    virtual void addToWorld();                               // slot 6
    virtual void removeFromWorld();                          // slot 7
    virtual int getParticleCount() const;                    // slot 8
    virtual const BoxExtent &getExtent() const;              // slot 9

    bool hasAliveParticles() const;
    const ParticleEmitter *getEmitter(int index) const;
    int  getEmitterCount() const;
    bool hasChildrenLoopedOnce() const;

    // reconstruction support (the members the original exposes only through the layout)
    float getCurrentTime() const { return m_currentTime; }
    float getStartDelay() const { return m_startDelay; }
    int   getLoopCount() const { return m_loopCount; }
    int   getCurrentLoop() const { return m_currentLoop; }
    MemoryBlockManagedObject *getObject() const { return m_object.getPointer(); }

private:
    ParticleEmitterGroup(const ParticleEmitterGroup &);
    ParticleEmitterGroup &operator=(const ParticleEmitterGroup &);

    void loop();
    bool isInfiniteLooping() const;

    typedef std::vector<ParticleEmitter *> ParticleEmitterList;

    ParticleEmitterList                    *m_particleEmitterList;               // +0x3c
    const ParticleEmitterGroupDescription  *m_particleEmitterGroupDescription;   // +0x40
    float                                   m_currentTime;                       // +0x44
    float                                   m_startDelay;                        // +0x48
    int                                     m_loopCount;                         // +0x4c
    int                                     m_currentLoop;                       // +0x50
    Watcher<MemoryBlockManagedObject>       m_object;                            // +0x54
};

#endif
