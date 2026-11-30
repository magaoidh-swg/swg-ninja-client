// ParticleEffectAppearanceTemplate.cpp -- see ParticleEffectAppearanceTemplate.h.
#include "ParticleEffectAppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "ParticleEffectDescription.h"

#include <cstdio>

namespace
{
    const Tag TAG_PEFT = TAG_STR("PEFT");
    bool s_installed = false;
    ParticleEffectAppearanceTemplate::CreateAppearanceFunction s_createAppearance = nullptr;
    bool s_loggedUnimplemented = false;
}

// Without an Iff the description keeps its constructor values (the original always loads: its caller passes the opened file).
ParticleEffectAppearanceTemplate::ParticleEffectAppearanceTemplate(const char *name, Iff *iff)
    : AppearanceTemplate(name), m_particleEffectDescription(new ParticleEffectDescription)
{
    if (iff)
        m_particleEffectDescription->load(*iff, name);
}

ParticleEffectAppearanceTemplate::~ParticleEffectAppearanceTemplate()
{
    delete m_particleEffectDescription;
    m_particleEffectDescription = nullptr;
}

AppearanceTemplate *ParticleEffectAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new ParticleEffectAppearanceTemplate(name, iff);
}

void ParticleEffectAppearanceTemplate::install()
{
    AppearanceTemplateList::assignBinding(TAG_PEFT, create);
    ExitChain::add(&ParticleEffectAppearanceTemplate::remove, "ParticleAppearanceTemplate::remove()");
    s_installed = true;
}

// the original removes the binding and clears
void ParticleEffectAppearanceTemplate::remove()
{
    AppearanceTemplateList::removeBinding(TAG_PEFT);
    s_installed = false;
}

bool ParticleEffectAppearanceTemplate::isInstalled() { return s_installed; }

Tag ParticleEffectAppearanceTemplate::getTag() { return TAG_PEFT; }

void ParticleEffectAppearanceTemplate::setCreateAppearanceFunction(CreateAppearanceFunction factory) { s_createAppearance = factory; }

// new ParticleEffectAppearance(this)
Appearance *ParticleEffectAppearanceTemplate::createAppearance() const
{
    if (s_createAppearance)
        return s_createAppearance(this);
    if (!s_loggedUnimplemented)
    {
        s_loggedUnimplemented = true;
        std::fprintf(stderr, "UNIMPLEMENTED ParticleEffectAppearanceTemplate::createAppearance: ParticleEffectAppearance belongs to the particle runtime package\n");
    }
    return nullptr;
}

bool ParticleEffectAppearanceTemplate::isInfiniteLooping() const
{
    return m_particleEffectDescription ? m_particleEffectDescription->isInfiniteLooping() : false;
}
