// ParticleEffectAppearanceTemplate.h -- the AppearanceTemplate registered for FORM PEFT (.prt particle effect files).
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEFFECTAPPEARANCETEMPLATE_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEFFECTAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Tag.h"

class Appearance;
class Iff;
class ParticleEffectDescription;

class ParticleEffectAppearanceTemplate : public AppearanceTemplate
{
public:
    typedef Appearance *(*CreateAppearanceFunction)(const ParticleEffectAppearanceTemplate *appearanceTemplate);

    ParticleEffectAppearanceTemplate(const char *name, Iff *iff);
    virtual ~ParticleEffectAppearanceTemplate();
    virtual Appearance *createAppearance() const;

    static AppearanceTemplate *create(const char *name, Iff *iff);
    static void install();
    static void remove();
    static bool isInstalled();
    static Tag  getTag();
    static void setCreateAppearanceFunction(CreateAppearanceFunction f);   // seam for ParticleEffectAppearance (package A07)

    bool isInfiniteLooping() const;
    const ParticleEffectDescription *getParticleEffectDescription() const { return m_particleEffectDescription; }

private:
    ParticleEffectAppearanceTemplate(const ParticleEffectAppearanceTemplate &);
    ParticleEffectAppearanceTemplate &operator=(const ParticleEffectAppearanceTemplate &);

    ParticleEffectDescription *m_particleEffectDescription;   // +0x20
};

#if defined(_M_IX86)
static_assert(sizeof(ParticleEffectAppearanceTemplate) == 0x24, "ParticleEffectAppearanceTemplate is 0x24 bytes in the original (operator new(0x24))");
#endif

#endif
