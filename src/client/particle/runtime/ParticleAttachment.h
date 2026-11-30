// ParticleAttachment.h -- an Object that carries another effect (a particle effect or a swoosh) at a particle's position.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEATTACHMENT_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEATTACHMENT_H

#include "Object.h"

#include <cstddef>

class ParticleAttachment : public Object
{
public:
    static void install();
    static void remove();
    static bool isPoolFull();
    static int  getGlobalCount();                // the manager's allocated count
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    ParticleAttachment();
    virtual ~ParticleAttachment();

    void setKillWhenParticleDies(bool killWhenParticleDies);
    bool getKillWhenParticleDies() const;
    void setPosition(const Vector &position);                  // setPosition_p when this is a child object, else setPosition_w
    virtual void kill();                                       // slot 6: the attached effect stops emitting (setEnabled(false))

private:
    ParticleAttachment(const ParticleAttachment &);
    ParticleAttachment &operator=(const ParticleAttachment &);

    bool m_killWhenParticleDies;                 // +0xa0
};

#endif
