// ParticleEmitterGroup.cpp -- see ParticleEmitterGroup.h.
#include "ParticleEmitterGroup.h"

#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterDescription.h"
#include "ParticleEmitterGroupDescription.h"
#include "ParticleEffectAppearance.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
}

void ParticleEmitterGroup::install()
{
    s_memoryBlockManager = new MemoryBlockManager("ParticleEmitterGroup memoryBlockManager", true, memoryBlockElementSize<ParticleEmitterGroup>(0x5c), 0, 0, 0);
#if !defined(_DEBUG)
    SWG_ORIGINAL_LAYOUT(sizeof(ParticleEmitterGroup) <= 0x5c, "pool element 0x5c holds a ParticleEmitterGroup");
#endif
    ExitChain::add(&ParticleEmitterGroup::remove, "ParticleEmitterGroup::remove");
}

void ParticleEmitterGroup::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

int ParticleEmitterGroup::getGlobalCount() { return s_memoryBlockManager ? s_memoryBlockManager->getAllocatedCount() : 0; }

void *ParticleEmitterGroup::operator new(size_t) { return s_memoryBlockManager->allocate(false); }
void *ParticleEmitterGroup::operator new(size_t, void *place) { return place; }
void ParticleEmitterGroup::operator delete(void *pointer) { if (pointer) s_memoryBlockManager->free(pointer); }
void ParticleEmitterGroup::operator delete(void *, void *) {}

ParticleEmitterGroup::ParticleEmitterGroup(const ParticleEmitterGroupDescription &particleEmitterGroupDescription, const ParticleEffectAppearance *particleEffectAppearance)
: ParticleGenerator(particleEffectAppearance)
, m_particleEmitterList(nullptr)
, m_particleEmitterGroupDescription(&particleEmitterGroupDescription)
, m_currentTime(0.0f)
, m_startDelay(0.0f)
, m_loopCount(particleEmitterGroupDescription.getTiming().getRandomLoopCount())
, m_currentLoop(0)
, m_object()
{
    m_object = new MemoryBlockManagedObject;

    m_particleEmitterList = new ParticleEmitterList;
    const ParticleEmitterGroupDescription::ParticleEmitterDescriptions &descriptions = particleEmitterGroupDescription.getParticleEmitterDescriptions();
    m_particleEmitterList->reserve(descriptions.size());
    for (size_t i = 0; i < descriptions.size(); ++i)
    {
        ParticleEmitter *const emitter = new ParticleEmitter(descriptions[i], particleEffectAppearance);
        emitter->restart();
        emitter->setOwner(m_object.getPointer());
        m_particleEmitterList->push_back(emitter);
    }
}

ParticleEmitterGroup::~ParticleEmitterGroup()
{
    for (ParticleEmitterList::iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
        delete *it;
    m_particleEmitterList->clear();
    delete m_particleEmitterList;
    m_particleEmitterList = nullptr;

    delete m_object.getPointer();
}

void ParticleEmitterGroup::addToCameraScene(const Camera *camera, const Object *object) const
{
    for (ParticleEmitterList::const_iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
        (*it)->addToCameraScene(camera, object);
}

void ParticleEmitterGroup::alter(float deltaTime)
{
    m_currentTime = deltaTime + m_currentTime;
    BoxExtent newBoxExtent;
    bool addedSomeParticles = false;

    if (m_startDelay < m_currentTime)
    {
        bool readyToLoop = true;
        for (ParticleEmitterList::iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
        {
            ParticleEmitter *const emitter = *it;
            emitter->alter(deltaTime);
            if (emitter->hasAliveParticles())
            {
                newBoxExtent.grow(emitter->getExtent());
                addedSomeParticles = true;
            }
            if (!emitter->isDeletable())
                readyToLoop = false;
        }

        if (readyToLoop)
        {
            ++m_currentLoop;
            if (isInfiniteLooping() || m_currentLoop < m_loopCount)
                loop();
        }
    }

    if (!addedSomeParticles)
    {
        // no particles: the extent collapses to the position of the group's object
        const Vector position = m_object->getPosition_p();
        newBoxExtent.setNegative();
        newBoxExtent.updateMinAndMax(position);
    }
    m_extent_w.setBoxKeepSphere(newBoxExtent.getBox());   // the six box floats are stored raw, the sphere is left alone
}

void ParticleEmitterGroup::restart()
{
    m_currentLoop = 0;
    m_loopCount = m_particleEmitterGroupDescription->getTiming().getRandomLoopCount();
    loop();
}

void ParticleEmitterGroup::loop()
{
    m_currentTime = 0.0f;
    if (m_currentLoop < 1)
        m_startDelay = m_particleEmitterGroupDescription->getTiming().getRandomStartDelay();
    else
        m_startDelay = m_particleEmitterGroupDescription->getTiming().getRandomLoopDelay();

    for (ParticleEmitterList::iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
        (*it)->restart();
}

bool ParticleEmitterGroup::isDeletable() const
{
    if (isInfiniteLooping() && getParentParticleEffectAppearance().isEnabled())
        return false;
    for (ParticleEmitterList::const_iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
    {
        if (!(*it)->isDeletable())
            return false;
    }
    return true;
}

void ParticleEmitterGroup::setOwner(Object *newOwner)
{
    if (newOwner)
    {
        Object *const object = m_object.getPointer();
        if (object->isChildObject() && object->getAttachedTo())
            object->detachFromObjectKeepCell();
        newOwner->addChildObject_o(object);
    }
}

void ParticleEmitterGroup::addToWorld()
{
    for (ParticleEmitterList::iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
        (*it)->addToWorld();
}

void ParticleEmitterGroup::removeFromWorld()
{
    for (ParticleEmitterList::iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
        (*it)->removeFromWorld();
}

int ParticleEmitterGroup::getParticleCount() const
{
    int count = 0;
    for (ParticleEmitterList::const_iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
        count += (*it)->getParticleCountIncludingAttachments();
    return count;
}

const BoxExtent &ParticleEmitterGroup::getExtent() const { return m_extent_w; }

bool ParticleEmitterGroup::hasAliveParticles() const
{
    for (ParticleEmitterList::const_iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
    {
        if ((*it)->hasAliveParticles())
            return true;
    }
    return false;
}

const ParticleEmitter *ParticleEmitterGroup::getEmitter(int index) const { return (*m_particleEmitterList)[static_cast<size_t>(index)]; }

int ParticleEmitterGroup::getEmitterCount() const { return static_cast<int>(m_particleEmitterList->size()); }

// getCurrentLoopCount returns the emitter's m_loopCount (the original does not return the current loop)
bool ParticleEmitterGroup::hasChildrenLoopedOnce() const
{
    for (ParticleEmitterList::const_iterator it = m_particleEmitterList->begin(); it != m_particleEmitterList->end(); ++it)
    {
        if (!(0 < (*it)->getCurrentLoopCount()))
            return false;
    }
    return true;
}

bool ParticleEmitterGroup::isInfiniteLooping() const { return m_loopCount == -1; }
