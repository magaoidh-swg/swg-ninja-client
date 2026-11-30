// ConfigClientParticle.h -- the [ClientParticle] section of the client config: particle limits, the global emitter LOD distances and the swoosh cull distance.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_CONFIGCLIENTPARTICLE_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_CONFIGCLIENTPARTICLE_H

class ConfigFile;

class ConfigClientParticle
{
public:
    typedef void (*SetParticlesEnabledFunction)(bool enabled);

    // The original reads the global ConfigFile; the reconstructed ConfigFile is an object, so it is passed in (NULL keeps every default).
    static void install(const ConfigFile *config);
    static void setParticlesEnabledHook(SetParticlesEnabledFunction hook);   // reconstruction seam for ParticleManager::setParticlesEnabled

    static int   getMaxQuadParticles();
    static int   getMaxMeshParticles();
    static int   getMaxParticleAttachments();
    static void  setMinGlobalLodDistance(float distance);
    static float getMinGlobalLodDistance();
    static void  setMaxGlobalLodDistance(float distance);
    static float getMaxGlobalLodDistance();
    static float getSwooshCullDistance();

    // test support: put every value back to its initial state
    static void  resetForTest();
};

#endif
