// ParticleAttachment.cpp -- see ParticleAttachment.h.
#include "ParticleAttachment.h"

#include "ConfigClientParticle.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "ParticleEffectAppearance.h"

#include <algorithm>

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
    bool s_installed = false;
    const int cms_elementsPerBlock = 512;
}

static void createMemoryBlockManager()
{
    const int elementSize = static_cast<int>(std::max<size_t>(sizeof(ParticleAttachment), 0xa8));
    s_memoryBlockManager = new MemoryBlockManager("ParticleAttachment memoryBlockManager", false, elementSize, cms_elementsPerBlock, 1,
                                                  ConfigClientParticle::getMaxParticleAttachments() / cms_elementsPerBlock);
}

void ParticleAttachment::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
    s_installed = false;
}

void ParticleAttachment::install()
{
    createMemoryBlockManager();
    ExitChain::add(&ParticleAttachment::remove, "ParticleAttachmentNamespace::remove()");
    s_installed = true;
}

bool ParticleAttachment::isPoolFull() { return s_memoryBlockManager->isFull(); }

int ParticleAttachment::getGlobalCount() { return s_memoryBlockManager ? s_memoryBlockManager->getAllocatedCount() : 0; }

void *ParticleAttachment::operator new(size_t) { return s_memoryBlockManager->allocate(false); }
void *ParticleAttachment::operator new(size_t, void *place) { return place; }
void ParticleAttachment::operator delete(void *pointer)
{
    if (pointer)
        s_memoryBlockManager->free(pointer);
}
void ParticleAttachment::operator delete(void *, void *) {}

ParticleAttachment::ParticleAttachment() : Object(), m_killWhenParticleDies(true) {}

ParticleAttachment::~ParticleAttachment() {}

void ParticleAttachment::setKillWhenParticleDies(bool killWhenParticleDies) { m_killWhenParticleDies = killWhenParticleDies; }
bool ParticleAttachment::getKillWhenParticleDies() const { return m_killWhenParticleDies; }

void ParticleAttachment::setPosition(const Vector &position)
{
    if (isChildObject())
        setPosition_p(position);
    else
        setPosition_w(position);
}

// asParticleEffectAppearance(getAppearance) and setEnabled(false)
void ParticleAttachment::kill()
{
    ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(getAppearance());
    if (effect)
        effect->setEnabled(false);
}
