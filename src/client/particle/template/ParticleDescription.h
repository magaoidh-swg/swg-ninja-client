// ParticleDescription.h -- the shared part of a quad / mesh particle description (color ramp, alpha, speed scale, relative rotation, attachments).
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEDESCRIPTION_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEDESCRIPTION_H

#include "ColorRamp.h"
#include "ParticleAttachmentDescription.h"
#include "Tag.h"
#include "WaveForm.h"

#include <string>
#include <vector>

class Iff;
namespace ParticleIff { class Writer; }

class ParticleDescription
{
public:
    enum ParticleType { PT_quad, PT_mesh };
    typedef std::vector<ParticleAttachmentDescription> ParticleAttachmentDescriptions;

    ParticleDescription();
    ParticleDescription(const ParticleDescription &rhs);
    virtual ~ParticleDescription();

    static ParticleDescription *createDescription(int particleType);   // 0 quad, 1 mesh, else NULL
    static Tag getTag();
    static void setDefaultColor(ColorRamp &colorRamp);
    static void setDefaultAlpha(WaveForm &waveForm);
    static void setDefaultSpeedScale(WaveForm &waveForm);
    static void setDefaultParticleRelativeRotationX(WaveForm &waveForm);
    static void setDefaultParticleRelativeRotationY(WaveForm &waveForm);
    static void setDefaultParticleRelativeRotationZ(WaveForm &waveForm);

    virtual ParticleDescription *clone() const = 0;                 // slot 1
    virtual ParticleType getParticleType() const = 0;               // slot 2
    virtual void initializeDefault();
    virtual bool load(Iff &iff);
    virtual void write(ParticleIff::Writer &writer) const;

    void setName(const char *name);
    void setRandomRotationDirection(bool randomRotationDirection) { m_randomRotationDirection = randomRotationDirection; }
    void setColor(const ColorRamp &color) { m_color = color; }
    void setAlpha(const WaveForm &alpha) { m_alpha = alpha; }
    void setSpeedScale(const WaveForm &speedScale) { m_speedScale = speedScale; }
    void setParticleRelativeRotationX(const WaveForm &w) { m_particleRelativeRotationX = w; }
    void setParticleRelativeRotationY(const WaveForm &w) { m_particleRelativeRotationY = w; }
    void setParticleRelativeRotationZ(const WaveForm &w) { m_particleRelativeRotationZ = w; }
    void setParticleAttachmentDescriptions(ParticleAttachmentDescriptions &descriptions);

    const std::string &getName() const { return m_name; }
    bool isRandomRotationDirection() const { return m_randomRotationDirection; }
    const ColorRamp &getColor() const { return m_color; }
    const WaveForm &getAlpha() const { return m_alpha; }
    const WaveForm &getSpeedScale() const { return m_speedScale; }
    const WaveForm &getParticleRelativeRotationX() const { return m_particleRelativeRotationX; }
    const WaveForm &getParticleRelativeRotationY() const { return m_particleRelativeRotationY; }
    const WaveForm &getParticleRelativeRotationZ() const { return m_particleRelativeRotationZ; }
    bool getUsesParticleRelativeRotation() const { return m_particleUsesRelativeRotation; }
    const ParticleAttachmentDescriptions &getParticleAttachmentDescriptions() const { return *m_particleAttachmentDescriptions; }
    void clearParticleAttachmentDescriptions();
    bool isInfiniteLooping() const;

protected:
    ColorRamp m_color;                       // +4
    WaveForm  m_alpha;                       // +0x1c
    WaveForm  m_speedScale;                  // +0x34
    WaveForm  m_particleRelativeRotationX;   // +0x4c
    WaveForm  m_particleRelativeRotationY;   // +0x64
    WaveForm  m_particleRelativeRotationZ;   // +0x7c
    bool      m_particleUsesRelativeRotation;   // +0x94

private:
    ParticleDescription &operator=(const ParticleDescription &);
    void loadVersion(Iff &iff, int version);   // serves load_0000 .. load_0003
    void resetAttachments();

    std::string m_name;                        // +0x98
    bool        m_randomRotationDirection;     // +0xa4
    ParticleAttachmentDescriptions *m_particleAttachmentDescriptions;   // +0xa8
};

#endif
