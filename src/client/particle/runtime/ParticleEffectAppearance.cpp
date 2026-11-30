// ParticleEffectAppearance.cpp -- see ParticleEffectAppearance.h.
#include "ParticleEffectAppearance.h"

#include "AlterResult.h"
#include "AppearanceTemplate.h"
#include "AudioServices.h"
#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ParticleEffectAppearanceTemplate.h"
#include "ParticleEffectDescription.h"
#include "ParticleEmitterGroup.h"
#include "ParticleEmitterGroupDescription.h"
#include "ParticleExternals.h"
#include "ParticleManager.h"
#include "ShaderPrimitiveSorter.h"
#include "Sphere.h"
#include "Transform.h"

#include <algorithm>

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
    float s_globalLodBias = 1.0f;
    bool s_globalWindEnabled = true;
    Vector s_globalWind(0.0f, 0.0f, 0.0f);
    VectorArgb s_globalColorModifier = VectorArgb::solidWhite;
    int s_globalCount = 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// statics

// the manager is created
namespace
{
    // ParticleEffectAppearanceTemplate::createAppearance is "new ParticleEffectAppearance(template)"; the template library reaches it through this factory
    Appearance *createParticleEffectAppearance(const ParticleEffectAppearanceTemplate *appearanceTemplate) { return new ParticleEffectAppearance(appearanceTemplate); }
}

void ParticleEffectAppearance::install()
{
    ParticleEffectAppearanceTemplate::setCreateAppearanceFunction(&createParticleEffectAppearance);
    s_memoryBlockManager = new MemoryBlockManager("ParticleEffectAppearance memoryBlockManager", true, static_cast<int>(std::max<size_t>(sizeof(ParticleEffectAppearance), 0xd8)), 0, 0, 0);
    // the user option "ParticleEffectAppearance" / "globalLodBias", registered with the OptionManager
    AudioOptions::registerFloat(&s_globalLodBias, "ParticleEffectAppearance", "globalLodBias");
    setGlobalLodBias(s_globalLodBias);                                                    // clamps the loaded value
    ExitChain::add(&ParticleEffectAppearance::remove, "ParticleEffectAppearance::remove");
}

void ParticleEffectAppearance::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

int ParticleEffectAppearance::getGlobalCount() { return s_memoryBlockManager ? s_memoryBlockManager->getAllocatedCount() : 0; }

void *ParticleEffectAppearance::operator new(size_t) { return s_memoryBlockManager->allocate(false); }
void *ParticleEffectAppearance::operator new(size_t, void *place) { return place; }
void ParticleEffectAppearance::operator delete(void *pointer) { if (pointer) s_memoryBlockManager->free(pointer); }
void ParticleEffectAppearance::operator delete(void *, void *) {}

void ParticleEffectAppearance::setGlobalWind(const Vector &wind) { s_globalWind = wind; }
const Vector &ParticleEffectAppearance::getGlobalWind() { return s_globalWind; }
void ParticleEffectAppearance::setLodBias(float bias)
{
    if (bias < 0.0f)
        m_lodBias = 0.0f;
    else if (1.0f < bias)
        m_lodBias = 1.0f;
    else
        m_lodBias = bias;
}

void ParticleEffectAppearance::setGlobalLodBias(float bias)
{
    if (bias < 0.0f)
        s_globalLodBias = 0.0f;
    else if (1.0f < bias)
        s_globalLodBias = 1.0f;
    else
        s_globalLodBias = bias;
}
float ParticleEffectAppearance::getGlobalLodBias() { return s_globalLodBias; }
void ParticleEffectAppearance::setGlobalColorModifier(const VectorArgb &color) { s_globalColorModifier = color; }
const VectorArgb &ParticleEffectAppearance::getGlobalColorModifier() { return s_globalColorModifier; }
void ParticleEffectAppearance::setGlobalWindEnabled(bool enabled) { s_globalWindEnabled = enabled; }
bool ParticleEffectAppearance::isGlobalWindEnabled() { return s_globalWindEnabled; }

ParticleEffectAppearance *ParticleEffectAppearance::asParticleEffectAppearance(Appearance *appearance)
{
    return appearance ? static_cast<ParticleEffectAppearance *>(appearance->asParticleEffectAppearance()) : nullptr;
}
const ParticleEffectAppearance *ParticleEffectAppearance::asParticleEffectAppearance(const Appearance *appearance)
{
    return appearance ? static_cast<const ParticleEffectAppearance *>(appearance->asParticleEffectAppearance()) : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// construction / destruction

ParticleEffectAppearance::ParticleEffectAppearance(const ParticleEffectAppearanceTemplate *particleEffectAppearanceTemplate)
: Appearance(particleEffectAppearanceTemplate)
, m_particleEffectAppearanceTemplate(particleEffectAppearanceTemplate)
, m_particleEmitterGroups(nullptr)
, m_parentParticleEffectAppearance(nullptr)
, m_age(0.0f)
, m_playBackRate(1.0f)
, m_paused(false)
, m_enabled(true)
, m_extent()
, m_accumulatedSmallerRadiusChanges(0)
, m_autoDelete(true)
, m_unBounded(false)
, m_dpvsObject(nullptr)
, m_currentCameraPosition_w(Vector::zero)
, m_infiniteLooping(particleEffectAppearanceTemplate->isInfiniteLooping())
, m_colorModifier(VectorArgb::solidWhite)
, m_lodBias(1.0f)
, m_restartOnRemoveFromWorld(true)
, m_scale_w(1.0f)
{
    ++s_globalCount;
    setScale(Vector::xyz111);

    // the extent starts as an empty box at the origin (stores the zero vector over both corners of the extent's box)
    m_extent.setBox(AxialBox(Vector::zero, Vector::zero));

    m_particleEmitterGroups = new ParticleEmitterGroups;
    const ParticleEffectDescription::ParticleEmitterGroupDescriptions &groupDescriptions = particleEffectAppearanceTemplate->getParticleEffectDescription()->getParticleEmitterGroupDescriptions();
    m_particleEmitterGroups->reserve(groupDescriptions.size());
    for (size_t i = 0; i < groupDescriptions.size(); ++i)
    {
        ParticleEmitterGroup *const group = new ParticleEmitterGroup(groupDescriptions[i], this);
        group->restart();
        m_particleEmitterGroups->push_back(group);
    }

    m_dpvsObject = ClientObjectDpvs::createObject(this, m_extent.getBox());                    // RenderWorld::createObject
    useRenderEffectsFlag(true);
}

ParticleEffectAppearance::~ParticleEffectAppearance()
{
    for (ParticleEmitterGroups::iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        delete *it;
    m_particleEmitterGroups->clear();
    delete m_particleEmitterGroups;
    m_particleEmitterGroups = nullptr;
    m_parentParticleEffectAppearance = nullptr;
    m_particleEffectAppearanceTemplate = nullptr;
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
    --s_globalCount;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Appearance virtuals

void *ParticleEffectAppearance::asParticleEffectAppearance() { return this; }
const void *ParticleEffectAppearance::asParticleEffectAppearance() const { return this; }
const Sphere *ParticleEffectAppearance::getSphere() const { return &m_extent.getSphere(); }
const Extent *ParticleEffectAppearance::getExtent() const { return &m_extent; }
DPVS::Object *ParticleEffectAppearance::getDpvsObject() const { return m_dpvsObject; }

bool ParticleEffectAppearance::realIsAlive() const
{
    if (!m_autoDelete)
        return true;
    return !isDeletable();
}

void ParticleEffectAppearance::setKeepAlive(bool keepAlive) { Appearance::setKeepAlive(keepAlive); }

void ParticleEffectAppearance::setScale(const Vector &scale)
{
    Appearance::setScale(Vector(scale.x, scale.x, scale.x));
    m_scale_w = m_particleEffectAppearanceTemplate->getParticleEffectDescription()->getScale() * scale.x;
    if (m_parentParticleEffectAppearance)
        m_scale_w = m_parentParticleEffectAppearance->getScale_w() * m_scale_w;
}

void ParticleEffectAppearance::setOwner(Object *newOwner)
{
    Appearance::setOwner(newOwner);
    for (ParticleEmitterGroups::iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        (*it)->setOwner(newOwner);
}

void ParticleEffectAppearance::addToWorld()
{
    Appearance::addToWorld();
    for (ParticleEmitterGroups::iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        (*it)->addToWorld();
}

void ParticleEffectAppearance::removeFromWorld()
{
    Appearance::removeFromWorld();
    if (m_restartOnRemoveFromWorld)
        restart();
    for (ParticleEmitterGroups::iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        (*it)->removeFromWorld();
}

void ParticleEffectAppearance::render() const
{
    if (ParticleManager::isParticlesEnabled())
    {
        ParticleManager::noteEffectRendered();
        if (getOwner())
        {
            const Transform &o2w = getOwner()->getTransform_o2w();
            ParticleManager::noteEffect(getAppearanceTemplate() ? getAppearanceTemplate()->getName() : "", o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3], getParticleCount());
        }
        m_currentCameraPosition_w = ShaderPrimitiveSorter::getCurrentCameraPosition();
        const Camera *const camera = ShaderPrimitiveSorter::hasCurrentCamera() ? &ShaderPrimitiveSorter::getCurrentCamera() : nullptr;
        for (ParticleEmitterGroups::const_iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
            (*it)->addToCameraScene(camera, getOwner());
    }
}

float ParticleEffectAppearance::alter(float deltaTime)
{
    if (!ParticleManager::isParticlesEnabled())
        return AlterResult::cms_kill;

    if (!m_parentParticleEffectAppearance && 2.0f < deltaTime)
        deltaTime = 2.0f;

    // an endless effect that was not rendered this frame only has to be simulated until every group has looped once (and at most 20 seconds)
    if (isInfiniteLooping() && !getRenderedThisFrame())
    {
        if (20.0f < m_age)
            return 0.0f;
        bool allLoopedOnce = true;
        for (ParticleEmitterGroups::const_iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        {
            if (!(*it)->hasChildrenLoopedOnce())
            {
                allLoopedOnce = false;
                break;
            }
        }
        if (allLoopedOnce)
            return 0.0f;
    }

    const float playBackRate = getPlayBackRate_w();
    if (!m_paused && !(playBackRate * deltaTime <= 0.0f))
    {
        float remaining = deltaTime;
        while (0.0f < remaining)
        {
            const float step = (0.25f <= remaining) ? 0.25f : remaining;
            const float groupTime = step * playBackRate;
            for (ParticleEmitterGroups::iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
                (*it)->alter(groupTime);
            remaining = remaining - step;
        }

        // the union of the extents of the groups that have particles
        AxialBox box;
        bool any = false;
        const Transform &o2w = getOwner() ? getOwner()->getTransform_o2w() : getTransform_w();
        for (ParticleEmitterGroups::iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        {
            if ((*it)->hasAliveParticles())
            {
                box.add((*it)->getExtent().getBox());
                any = true;
            }
        }
        if (!any)
        {
            const Vector position(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
            box = AxialBox(position, position);
        }

        if (!m_extent.getBox().contains(box) || ++m_accumulatedSmallerRadiusChanges > 16)
        {
            m_accumulatedSmallerRadiusChanges = 0;
            m_extent.setBox(box);

            const Vector center = m_extent.getCenter();
            const float dx = center.x - o2w.matrix[0][3];
            const float dy = center.y - o2w.matrix[1][3];
            const float dz = center.z - o2w.matrix[2][3];
            const Vector centerObject((dz * o2w.matrix[2][0] + dy * o2w.matrix[1][0]) + dx * o2w.matrix[0][0],
                                      (dz * o2w.matrix[2][1] + dy * o2w.matrix[1][1]) + dx * o2w.matrix[0][1],
                                      (dz * o2w.matrix[2][2] + dy * o2w.matrix[1][2]) + dx * o2w.matrix[0][2]);
            const float radius = m_extent.getRadius();
            const Sphere sphere(centerObject, radius);
            if (radius < 0.0f)
                WarningStrictFatal("Sphere has negative radius");

            DPVS::Model *model;
            if (radius <= 500.0f)
                model = ClientObjectDpvs::createSphereModel(sphere);
            else
            {
                ClientObjectDpvs::setProperty(m_dpvsObject, 7, true);
                model = ClientObjectDpvs::getEmptyModel();
            }
            ClientObjectDpvs::setTestModel(m_dpvsObject, model);
            ClientObjectDpvs::release(model);
        }

        m_age = deltaTime + m_age;
    }

    if (!isAlive())
        return AlterResult::cms_kill;
    return 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// state

void ParticleEffectAppearance::restart()
{
    m_age = 0.0f;
    for (ParticleEmitterGroups::iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        (*it)->restart();
}

// the walk of the original stops at the end of the list
const ParticleEmitterGroup *ParticleEffectAppearance::getEmitterGroup(int index) const
{
    ParticleEmitterGroups::const_iterator it = m_particleEmitterGroups->begin();
    for (int i = 0; it != m_particleEmitterGroups->end() && i != index; ++i)
        ++it;
    return it != m_particleEmitterGroups->end() ? *it : nullptr;
}

int ParticleEffectAppearance::getEmitterGroupCount() const { return static_cast<int>(m_particleEmitterGroups->size()); }

bool ParticleEffectAppearance::isDeletable() const
{
    if (isInfiniteLooping() && isEnabled())
        return false;
    for (ParticleEmitterGroups::const_iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
    {
        if (!(*it)->isDeletable())
            return false;
    }
    return true;
}

void ParticleEffectAppearance::setEnabled(bool enabled) { m_enabled = enabled; }
bool ParticleEffectAppearance::isEnabled() const { return m_enabled; }

int ParticleEffectAppearance::getParticleCount() const
{
    int count = 0;
    for (ParticleEmitterGroups::const_iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
        count += (*it)->getParticleCount();
    return count;
}

bool ParticleEffectAppearance::hasAliveParticles() const
{
    for (ParticleEmitterGroups::const_iterator it = m_particleEmitterGroups->begin(); it != m_particleEmitterGroups->end(); ++it)
    {
        if ((*it)->hasAliveParticles())
            return true;
    }
    return false;
}

void ParticleEffectAppearance::setPaused(bool paused) { m_paused = paused; }
void ParticleEffectAppearance::setAutoDelete(bool autoDelete) { m_autoDelete = autoDelete; }

void ParticleEffectAppearance::setUnBounded(bool unBounded)
{
    m_unBounded = unBounded;
    ClientObjectDpvs::setProperty(m_dpvsObject, 7, unBounded);
}

float ParticleEffectAppearance::getScale_w() const { return m_scale_w; }
void ParticleEffectAppearance::setPlayBackRate(float playBackRate) { m_playBackRate = playBackRate; }

float ParticleEffectAppearance::getPlayBackRate_w() const
{
    const ParticleEffectDescription *const description = m_particleEffectAppearanceTemplate->getParticleEffectDescription();
    float rate = description->getPlayBackRate();
    if (m_age < description->getInitialPlayBackRateTime())
        rate = description->getInitialPlayBackRate();
    const float playBackRate = rate * m_playBackRate;
    if (m_parentParticleEffectAppearance)
        return m_parentParticleEffectAppearance->getPlayBackRate_w() * playBackRate;
    return playBackRate;
}

void ParticleEffectAppearance::setParentParticleEffectAppearance(const ParticleEffectAppearance &parent)
{
    m_parentParticleEffectAppearance = &parent;
    setScale(getScale());
}

bool ParticleEffectAppearance::isInfiniteLooping() const { return m_infiniteLooping; }

float ParticleEffectAppearance::getLodBias() const { return s_globalLodBias * m_lodBias; }

const VectorArgb &ParticleEffectAppearance::getColorModifier() const { return m_colorModifier; }
void ParticleEffectAppearance::setColorModifier(const VectorArgb &color) { m_colorModifier = color; }

void ParticleEffectAppearance::setRestartOnRemoveFromWorld(bool restart) { m_restartOnRemoveFromWorld = restart; }
