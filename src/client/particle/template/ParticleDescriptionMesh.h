// ParticleDescriptionMesh.h -- a mesh particle (an appearance rendered per particle, with scale and rotation curves).
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEDESCRIPTIONMESH_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEDESCRIPTIONMESH_H

#include "CrcStrings.h"
#include "ParticleDescription.h"

class AppearanceTemplate;

class ParticleDescriptionMesh : public ParticleDescription
{
public:
    ParticleDescriptionMesh();
    ParticleDescriptionMesh(const ParticleDescriptionMesh &rhs);
    virtual ~ParticleDescriptionMesh();

    static void setDefaultScale(WaveForm &waveForm);
    static void setDefaultRotationX(WaveForm &waveForm);
    static void setDefaultRotationY(WaveForm &waveForm);
    static void setDefaultRotationZ(WaveForm &waveForm);

    virtual ParticleDescription *clone() const;
    virtual ParticleType getParticleType() const;
    virtual void initializeDefault();
    virtual bool load(Iff &iff);
    virtual void write(ParticleIff::Writer &writer) const;

    void setMeshPath(const char *path);
    const PersistentCrcString &getMeshPath() const { return m_meshPath; }
    const AppearanceTemplate *getCachedMeshAppearanceTemplate() const { return m_cachedMeshAppearanceTemplate; }

    WaveForm m_scale;       // +0xac
    WaveForm m_rotationX;   // +0xc4
    WaveForm m_rotationY;   // +0xdc
    WaveForm m_rotationZ;   // +0xf4

private:
    ParticleDescriptionMesh &operator=(const ParticleDescriptionMesh &);
    void load_0000(Iff &iff);

    const AppearanceTemplate *m_cachedMeshAppearanceTemplate;   // +0x10c
    PersistentCrcString       m_meshPath;                       // +0x110
};

// (no sizeof static_assert: the original members are STLport containers; the offsets above are the original layout, read from the stores of the original ctors / loaders; the diff test does not compare these objects)

#endif
