// ParticleAttachmentDescription.h -- an appearance (another .prt / .apt ...) that is attached to a particle when it spawns, lives or dies.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEATTACHMENTDESCRIPTION_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEATTACHMENTDESCRIPTION_H

#include <string>

class AppearanceTemplate;
class Iff;
namespace ParticleIff { class Writer; }

class ParticleAttachmentDescription
{
public:
    enum Spawn { S_whenParentIsCreated, S_whenParentDies, S_atPercent, S_onCollision };

    ParticleAttachmentDescription();
    ParticleAttachmentDescription(const ParticleAttachmentDescription &rhs);
    ~ParticleAttachmentDescription();
    ParticleAttachmentDescription &operator=(const ParticleAttachmentDescription &rhs);

    virtual void initializeDefault();
    virtual bool load(Iff &iff);
    virtual void write(ParticleIff::Writer &writer) const;

    void setAttachmentPath(const std::string &path);
    void setStartPercent(float min, float max);
    void setKillAttachmentWhenParticleDies(bool kill) { m_killAttachmentWhenParticleDies = kill; }
    void setSpawn(Spawn spawn) { m_spawn = spawn; }
    const std::string &getAttachmentPath() const { return m_attachmentPath; }
    float getStartPercentMin() const { return m_startPercentMin; }
    float getStartPercentMax() const { return m_startPercentMax; }
    bool  isKillAttachmentWhenParticleDies() const { return m_killAttachmentWhenParticleDies; }
    Spawn getSpawn() const { return m_spawn; }
    // The original asks "dynamic_cast<ParticleEffectAppearance const *>(m_cachedAppearanceTemplate)" -- a cast from an
    // AppearanceTemplate to the (unrelated) runtime appearance class, which never succeeds -- and then ParticleEffectAppearance::isInfiniteLooping
    // Reproduced as the always-false result of that cast.
    bool isInfiniteLooping() const;
    const AppearanceTemplate *getCachedAppearanceTemplate() const { return m_cachedAppearanceTemplate; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    const AppearanceTemplate *m_cachedAppearanceTemplate;   // +4
    std::string               m_attachmentPath;             // +8
    float                     m_startPercentMin;            // +0x14
    float                     m_startPercentMax;            // +0x18
    bool                      m_killAttachmentWhenParticleDies;   // +0x1c
    Spawn                     m_spawn;                      // +0x20
};

#endif
