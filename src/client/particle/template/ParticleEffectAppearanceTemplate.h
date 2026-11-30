// ParticleEffectAppearanceTemplate.h -- the AppearanceTemplate registered for FORM PEFT (.prt particle effect files).
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEFFECTAPPEARANCETEMPLATE_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEEFFECTAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Tag.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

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
    static void setCreateAppearanceFunction(CreateAppearanceFunction factory);   // seam for ParticleEffectAppearance (particle runtime)

    bool isInfiniteLooping() const;
    const ParticleEffectDescription *getParticleEffectDescription() const { return m_particleEffectDescription; }

private:
    ParticleEffectAppearanceTemplate(const ParticleEffectAppearanceTemplate &);
    ParticleEffectAppearanceTemplate &operator=(const ParticleEffectAppearanceTemplate &);

    ParticleEffectDescription *m_particleEffectDescription;   // +0x20
};

SWG_ORIGINAL_LAYOUT(sizeof(ParticleEffectAppearanceTemplate) == 0x24, "ParticleEffectAppearanceTemplate is 0x24 bytes in the original (operator new(0x24))");

#endif
