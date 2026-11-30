// ParticleDescriptionQuad.h -- a camera facing quad particle (rotation, length, width, texture).
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEDESCRIPTIONQUAD_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEDESCRIPTIONQUAD_H

#include "ParticleDescription.h"
#include "ParticleTexture.h"

class ParticleDescriptionQuad : public ParticleDescription
{
public:
    ParticleDescriptionQuad();
    ParticleDescriptionQuad(const ParticleDescriptionQuad &rhs);
    virtual ~ParticleDescriptionQuad();

    static void setDefaultRotation(WaveForm &waveForm);
    static void setDefaultLength(WaveForm &waveForm);
    static void setDefaultWidth(WaveForm &waveForm);

    virtual ParticleDescription *clone() const;
    virtual ParticleType getParticleType() const;
    virtual void initializeDefault();
    virtual bool load(Iff &iff);
    virtual void write(ParticleIff::Writer &writer) const;

    void setRotation(const WaveForm &rotation) { m_rotation = rotation; }
    void setLength(const WaveForm &length) { m_length = length; }
    void setWidth(const WaveForm &width) { m_width = width; }
    void setLengthAndWidthLinked(bool linked) { m_lengthAndWidthLinked = linked; }
    void setParticleTexture(const ParticleTexture &texture) { m_particleTexture = texture; }
    const WaveForm &getRotation() const { return m_rotation; }
    const WaveForm &getLength() const { return m_length; }
    const WaveForm &getWidth() const { return m_width; }
    bool isLengthAndWidthLinked() const { return m_lengthAndWidthLinked; }
    const ParticleTexture &getParticleTexture() const { return m_particleTexture; }

private:
    ParticleDescriptionQuad &operator=(const ParticleDescriptionQuad &);
    void load_old_0000(Iff &iff);
    void load_old_0001(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    WaveForm        m_rotation;               // +0xac
    WaveForm        m_length;                 // +0xc4
    WaveForm        m_width;                  // +0xdc
    bool            m_lengthAndWidthLinked;   // +0xf4
    ParticleTexture m_particleTexture;        // +0xf8
};

// (no sizeof static_assert: the original members are STLport containers; the offsets above are the original layout, read from the stores of the original ctors / loaders; the diff test does not compare these objects)

#endif
