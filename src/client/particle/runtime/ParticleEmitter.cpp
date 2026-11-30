// ParticleEmitter.cpp -- lifecycle, looping, alter and particle creation of the emitter (see ParticleEmitter.h); the
// per particle update and the quad orientation are in ParticleEmitterUpdate.cpp.
#include "ParticleEmitter.h"

#include "AppearanceTemplateList.h"
#include "Camera.h"
#include "ConfigClientParticle.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Particle.h"
#include "ParticleAttachment.h"
#include "ParticleDescriptionMesh.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEmitterDescription.h"
#include "ParticleExternals.h"
#include "ParticleManager.h"
#include "ParticleMath.h"
#include "ParticleMesh.h"
#include "ParticleQuad.h"
#include "SetupClientParticle.h"
#include "ShaderPrimitiveSorter.h"
#include "Appearance.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;

    void createMemoryBlockManager()
    {
        // the original element size 0x364; never smaller than the reconstructed class (a Debug build's std members are larger)
        s_memoryBlockManager = new MemoryBlockManager("ParticleEmitter memoryBlockManager", true, static_cast<int>(std::max<size_t>(sizeof(ParticleEmitter), 0x364)), 0, 0, 0);
    }

    // the three "lod" distances of an emitter use the camera position of the frame; sorted absolute differences (smallest, middle, largest) weighted 0.25 / 0.34375 / 1
    // exactly like Vector::approximateMagnitude, written in the association order of the inlined code
    float approximateDistance(float dx, float dy, float dz)
    {
        float a = std::fabs(dx), b = std::fabs(dy), c = std::fabs(dz);
        float low = a, mid = b;
        if (b < a)
        {
            low = b;
            mid = a;
        }
        float high = c;
        if (c < low)
        {
            high = low;
            low = c;
        }
        float top = high;
        if (high < mid)
        {
            top = mid;
            mid = high;
        }
        return low * 0.25f + mid * 0.34375f + top;
    }

    // Distance3d::ClosestPointABox: per axis the value clamped to [min, max]
    Vector closestPointOnBox(const Vector &point, const AxialBox &box)
    {
        const Vector &mn = box.getMin();
        const Vector &mx = box.getMax();
        float x = mn.x, y = mn.y, z = mn.z;
        if (mn.x <= point.x)
        {
            x = mx.x;
            if (point.x <= mx.x) x = point.x;
        }
        if (mn.y <= point.y)
        {
            y = mx.y;
            if (point.y <= mx.y) y = point.y;
        }
        if (mn.z <= point.z)
        {
            z = mx.z;
            if (point.z <= mx.z) z = point.z;
        }
        return Vector(x, y, z);
    }

    // the transform of a transform: out = T * v + translation, summed like the inlined code (z first for the rows of the world transform)
    Vector rotateTranslateInline(const Transform &t, float x, float y, float z)
    {
        // x' = x*m00 + z*m02 + y*m01 + m03 ; y' = z*m12 + y*m11 + x*m10 + m13 ; z' = z*m22 + y*m21 + x*m20 + m23
        return Vector(x * t.matrix[0][0] + z * t.matrix[0][2] + y * t.matrix[0][1] + t.matrix[0][3],
                      z * t.matrix[1][2] + y * t.matrix[1][1] + x * t.matrix[1][0] + t.matrix[1][3],
                      z * t.matrix[2][2] + y * t.matrix[2][1] + x * t.matrix[2][0] + t.matrix[2][3]);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// memory block manager

void ParticleEmitter::install()
{
    createMemoryBlockManager();
    LocalShaderPrimitive::install();                              // second: its exit chain entry follows the emitter pool's
    ExitChain::add(&ParticleEmitter::remove, "ParticleEmitter::remove");
}

void ParticleEmitter::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

int ParticleEmitter::getGlobalCount() { return s_memoryBlockManager ? s_memoryBlockManager->getAllocatedCount() : 0; }

void *ParticleEmitter::operator new(size_t) { return s_memoryBlockManager->allocate(false); }
void *ParticleEmitter::operator new(size_t, void *place) { return place; }
void ParticleEmitter::operator delete(void *pointer) { if (pointer) s_memoryBlockManager->free(pointer); }
void ParticleEmitter::operator delete(void *, void *) {}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ParticleEmitter::LocalShaderPrimitive pool

namespace
{
    MemoryBlockManager *s_localShaderPrimitiveManager = nullptr;
    const void *s_debugTextHooks[3] = { nullptr, nullptr, nullptr };

    void removeLocalShaderPrimitiveManager()
    {
        delete s_localShaderPrimitiveManager;
        s_localShaderPrimitiveManager = nullptr;
    }
}

// MemoryBlockManager("ParticleEmitter::LocalShaderPrimitive memoryBlockManager", shared, element size 0x38, 0, 0, 0), then the exit chain entry
// "ParticleEmitter::LocalShaderPrimitive::remove" (priority 0, not always).  The reconstructed class is never smaller than the pool element.
void ParticleEmitter::LocalShaderPrimitive::install()
{
    s_localShaderPrimitiveManager = new MemoryBlockManager("ParticleEmitter::LocalShaderPrimitive memoryBlockManager", true, static_cast<int>(std::max<size_t>(sizeof(LocalShaderPrimitive), 0x38)), 0, 0, 0);
    ExitChain::add(&removeLocalShaderPrimitiveManager, "ParticleEmitter::LocalShaderPrimitive::remove");
}

void ParticleEmitter::LocalShaderPrimitive::remove() { removeLocalShaderPrimitiveManager(); }

void *ParticleEmitter::LocalShaderPrimitive::operator new(size_t) { return s_localShaderPrimitiveManager->allocate(false); }
void *ParticleEmitter::LocalShaderPrimitive::operator new(size_t, void *place) { return place; }
void ParticleEmitter::LocalShaderPrimitive::operator delete(void *pointer) { if (pointer) s_localShaderPrimitiveManager->free(pointer); }
void ParticleEmitter::LocalShaderPrimitive::operator delete(void *, void *) {}

void ParticleEmitter::setDebugTextHook0(const void *hook) { s_debugTextHooks[0] = hook; }
void ParticleEmitter::setDebugTextHook1(const void *hook) { s_debugTextHooks[1] = hook; }
void ParticleEmitter::setDebugTextHook2(const void *hook) { s_debugTextHooks[2] = hook; }
const void *ParticleEmitter::getDebugTextHook(int index) { return index >= 0 && index < 3 ? s_debugTextHooks[index] : nullptr; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// construction / destruction

ParticleEmitter::ParticleEmitter(const ParticleEmitterDescription &particleEmitterDescription, const ParticleEffectAppearance *particleEffectAppearance)
: ParticleGenerator(particleEffectAppearance)
, m_particleEmitterDescription(&particleEmitterDescription)
, m_particles(new Particles)
, m_particleAttachments(nullptr)
, m_lifeTime(0.0f)
, m_age(0.0f)
, m_timeElapsed(0.0f)
, m_enabled(true)
, m_frameFirst(true)
, m_frameLast(false)
, m_newParticles(0.0f)
, m_localShaderPrimitive(nullptr)
, m_object()
, m_previousTransform_o2w(Transform::identity)
, m_startDelay(0.0f)
, m_loopCount(0)
, m_currentLoop(0)
, m_soundId()
, m_iterEmitterTranslationX()
, m_iterEmitterTranslationY()
, m_iterEmitterTranslationZ()
, m_iterEmitterRotationX()
, m_iterEmitterRotationY()
, m_iterEmitterRotationZ()
, m_iterEmitterDistance()
, m_iterEmitterShapeSize()
, m_iterEmitterSpread()
, m_iterParticleGenerationRate()
, m_iterParticleEmitSpeed()
, m_iterParticleInheritVelocityPercent()
, m_iterParticleClusterCount()
, m_iterParticleClusterRadius()
, m_iterParticleLifeTime()
, m_iterParticleWeight()
, m_particleForwardVelocityMaintained(1.0f)
, m_particleUpVelocityMaintained(1.0f)
, m_lodPercent(0.0f)
, m_accumulatedDistance(0.0f)
, m_currentCameraPosition_w(Vector::zero)
, m_averageParticlePosition(Vector::zero)
, m_averageParticleVelocity(Vector::zero)
{
    // m_particleAttachments only exists when the particle carries attachment descriptions (the size test is a (end - begin) / 0x24 != 0)
    if (!m_particleEmitterDescription->m_particleDescription->getParticleAttachmentDescriptions().empty())
        m_particleAttachments = new ParticleAttachments;

    m_lifeTime = ParticleMath::randomRange(particleEmitterDescription.getEmitterLifeTimeMin(), particleEmitterDescription.getEmitterLifeTimeMax());

    m_object = new MemoryBlockManagedObject;

    // vector::reserve((unsigned)m_emitterMaxParticles): the capacity has no observable effect on the behaviour
    m_particles->reserve(static_cast<size_t>(static_cast<unsigned>(particleEmitterDescription.m_emitterMaxParticles)));
    m_localShaderPrimitive = new LocalShaderPrimitive(*this);       // a MemoryBlockManager pool in the original
}

ParticleEmitter::~ParticleEmitter()
{
    removeAllParticles();
    delete m_particles;
    m_particles = nullptr;

    removeAllAttachments();
    delete m_particleAttachments;
    m_particleAttachments = nullptr;

    delete m_localShaderPrimitive;
    m_localShaderPrimitive = nullptr;

    delete m_object.getPointer();

    ParticleExternals::audio().stopSound(m_soundId, 1.0f);
    m_soundId.invalidate();
}

void ParticleEmitter::removeAllParticles()
{
    for (Particles::iterator it = m_particles->begin(); it != m_particles->end(); ++it)
    {
        if (*it)
            delete *it;
    }
    m_particles->clear();
}

// the attached effects themselves are deleted, then the watchers are dropped
void ParticleEmitter::removeAllAttachments()
{
    if (m_particleAttachments)
    {
        for (ParticleAttachments::iterator it = m_particleAttachments->begin(); it != m_particleAttachments->end(); ++it)
        {
            if (it->getPointer())
                delete it->getPointer();
        }
        m_particleAttachments->clear();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// looping

void ParticleEmitter::loop()
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;

    m_lifeTime = ParticleMath::randomRange(desc.getEmitterLifeTimeMin(), desc.getEmitterLifeTimeMax());

    m_iterEmitterTranslationX.reset(desc.m_emitterTranslationX.getIteratorBegin());
    m_iterEmitterTranslationY.reset(desc.m_emitterTranslationY.getIteratorBegin());
    m_iterEmitterTranslationZ.reset(desc.m_emitterTranslationZ.getIteratorBegin());
    m_iterEmitterRotationX.reset(desc.m_emitterRotationX.getIteratorBegin());
    m_iterEmitterRotationY.reset(desc.m_emitterRotationY.getIteratorBegin());
    m_iterEmitterRotationZ.reset(desc.m_emitterRotationZ.getIteratorBegin());
    m_iterEmitterDistance.reset(desc.m_emitterDistance.getIteratorBegin());
    m_iterEmitterShapeSize.reset(desc.m_emitterShapeSize.getIteratorBegin());
    m_iterEmitterSpread.reset(desc.m_emitterSpread.getIteratorBegin());
    m_iterParticleGenerationRate.reset(desc.m_particleGenerationRate.getIteratorBegin());
    m_iterParticleEmitSpeed.reset(desc.m_particleEmitSpeed.getIteratorBegin());
    m_iterParticleInheritVelocityPercent.reset(desc.m_particleInheritVelocityPercent.getIteratorBegin());
    m_iterParticleClusterCount.reset(desc.m_particleClusterCount.getIteratorBegin());
    m_iterParticleClusterRadius.reset(desc.m_particleClusterRadius.getIteratorBegin());
    m_iterParticleLifeTime.reset(desc.m_particleLifeTime.getIteratorBegin());
    m_iterParticleWeight.reset(desc.m_particleWeight.getIteratorBegin());

    m_particleForwardVelocityMaintained = ParticleMath::randomRange(desc.m_particleForwardVelocityMaintainedMin, desc.m_particleForwardVelocityMaintainedMax);
    m_particleUpVelocityMaintained = ParticleMath::randomRange(desc.m_particleUpVelocityMaintainedMin, desc.m_particleUpVelocityMaintainedMax);

    m_age = 0.0f;
    m_timeElapsed = 0.0f;
    m_newParticles = 0.0f;

    const Transform &o2w = m_object->getTransform_o2w();
    m_averageParticlePosition = Vector(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
    m_averageParticleVelocity = Vector::zero;

    if (m_currentLoop < 1)
        m_startDelay = desc.m_timing.getRandomStartDelay();
    else
        m_startDelay = desc.m_timing.getRandomLoopDelay();

    if (m_currentLoop < 1)
    {
        m_frameLast = false;
        m_frameFirst = true;
        return;
    }
    if (desc.m_emitterOneShot || 0.5f < m_startDelay)
    {
        m_frameFirst = true;
        frameLast();
        m_frameLast = false;
    }
}

void ParticleEmitter::restart()
{
    removeAllParticles();
    removeAllAttachments();
    m_currentLoop = 0;
    m_loopCount = m_particleEmitterDescription->m_timing.getRandomLoopCount();
    m_frameFirst = true;
    m_frameLast = false;
    loop();
}

float ParticleEmitter::getAgePercent() const
{
    if (m_lifeTime <= m_age)
        return 1.0f;
    return m_age / m_lifeTime;
}

bool ParticleEmitter::isInfiniteLooping() const { return m_loopCount == -1; }

int ParticleEmitter::getCurrentLoopCount() const { return m_loopCount; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// queries

int ParticleEmitter::getParticleCount() const { return static_cast<int>(m_particles->size()); }

const BoxExtent &ParticleEmitter::getExtent() const { return m_extent_w; }

const Particle &ParticleEmitter::getParticle(int particleIndex) const { return *(*m_particles)[static_cast<size_t>(particleIndex)]; }

bool ParticleEmitter::hasAliveParticles() const
{
    if (getParticleCount() > 0)
        return true;
    if (!m_particleAttachments || m_particleAttachments->empty())
        return false;
    for (ParticleAttachments::const_iterator it = m_particleAttachments->begin(); it != m_particleAttachments->end(); ++it)
    {
        if (it->getPointer())
        {
            const ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(static_cast<const Appearance *>(it->getPointer()->getAppearance()));
            if (effect && effect->hasAliveParticles())
                return true;
        }
    }
    return false;
}

int ParticleEmitter::getParticleCountIncludingAttachments() const
{
    int count = getParticleCount();
    if (m_particleAttachments && !m_particleAttachments->empty())
    {
        for (ParticleAttachments::const_iterator it = m_particleAttachments->begin(); it != m_particleAttachments->end(); ++it)
        {
            if (it->getPointer())
            {
                const ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(static_cast<const Appearance *>(it->getPointer()->getAppearance()));
                if (effect)
                    count += effect->getParticleCount();
            }
        }
    }
    return count;
}

bool ParticleEmitter::isDeletable() const
{
    if ((!isInfiniteLooping() && m_loopCount < m_currentLoop) || !m_enabled)
    {
        if (!hasAliveParticles() && (!m_particleAttachments || m_particleAttachments->empty()))
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// world / owner

void ParticleEmitter::setOwner(Object *newOwner)
{
    Object *const object = m_object.getPointer();
    if (object && newOwner)
    {
        if (object->isChildObject() && object->getAttachedTo())
            object->detachFromObjectKeepCell();
        newOwner->addChildObject_o(object);
    }
}

// slot 6.  The sound is attached when Audio::isSoundValid answers true for the (still invalid) sound id -- the original tests the validity the wrong way round
// and the frameFirst path is the one that really starts the sound.
void ParticleEmitter::addToWorld()
{
    if (ParticleExternals::audio().isSoundValid(m_soundId))
    {
        const std::string &soundPath = m_particleEmitterDescription->getSoundPath();
        if (!soundPath.empty() && m_object->isInWorld())
            m_soundId = ParticleExternals::audio().attachSound(soundPath.c_str(), m_object.getPointer());
    }
}

void ParticleEmitter::removeFromWorld()
{
    ParticleExternals::audio().stopSound(m_soundId, 1.0f);
    m_soundId.invalidate();
}

void ParticleEmitter::frameFirst()
{
    if (!ParticleExternals::audio().isSoundValid(m_soundId))
    {
        const std::string &soundPath = m_particleEmitterDescription->getSoundPath();
        if (!soundPath.empty() && m_object->isInWorld())
            m_soundId = ParticleExternals::audio().attachSound(soundPath.c_str(), m_object.getPointer());
    }
}

void ParticleEmitter::frameLast()
{
    if (!isInfiniteLooping())
    {
        ParticleExternals::audio().stopSound(m_soundId, 1.0f);
        m_soundId.invalidate();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// camera scene

void ParticleEmitter::addToCameraScene(const Camera *camera, const Object *object) const
{
    if (camera)
    {
        const Transform &cameraTransform = static_cast<const Object *>(camera)->getTransform_o2w();
        m_currentCameraPosition_w = Vector(cameraTransform.matrix[0][3], cameraTransform.matrix[1][3], cameraTransform.matrix[2][3]);
    }
    else
        m_currentCameraPosition_w = Vector::zero;

    if (!m_particles->empty() && camera)   // (the original reads the camera unconditionally: it is always valid while rendering)
    {
        if (m_particleEmitterDescription->m_particleDescription->getParticleType() == ParticleDescription::PT_quad)
        {
            const Transform &cameraTransform = static_cast<const Object *>(camera)->getTransform_o2w();
            const Vector &center = m_extent_w.getSphere().getCenter();
            const float dx = center.x - cameraTransform.matrix[0][3];
            const float dy = center.y - cameraTransform.matrix[1][3];
            const float dz = center.z - cameraTransform.matrix[2][3];
            m_localShaderPrimitive->m_depthSquaredSortKey = (dz * dz + dy * dy) + dx * dx;        // the association order of the x87 code
            m_localShaderPrimitive->m_camera = camera;
            m_localShaderPrimitive->m_object = object;
            ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
            ParticleManager::noteEmitterPrimitiveSubmitted();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// lod

void ParticleEmitter::calculateLod()
{
    float percent = 1.0f;

    if (m_object.getPointer())
    {
        if (!m_particleEmitterDescription->isEmitterUsingNoLod())
        {
            const Transform &o2w = m_object->getTransform_o2w();
            const Vector &camera = m_currentCameraPosition_w;
            const float emitterDistance = approximateDistance(o2w.matrix[0][3] - camera.x, o2w.matrix[1][3] - camera.y, o2w.matrix[2][3] - camera.z);
            float distance = emitterDistance;

            if (!m_particles->empty() && 0.0f < m_extent_w.getSphere().getRadius())
            {
                if (m_extent_w.getLeft() <= m_extent_w.getRight() && m_extent_w.getBottom() <= m_extent_w.getTop() && m_extent_w.getBack() <= m_extent_w.getFront())
                {
                    const Vector closest = closestPointOnBox(camera, m_extent_w.getBox());
                    const float extentDistance = approximateDistance(closest.x - camera.x, closest.y - camera.y, closest.z - camera.z);
                    distance = emitterDistance;
                    if (extentDistance < emitterDistance)
                        distance = extentDistance;
                }
            }

            float minLodDistance;
            float maxLodDistance;
            if (m_particleEmitterDescription->isEmitterUsingGlobalLod())
            {
                minLodDistance = ConfigClientParticle::getMinGlobalLodDistance();
                maxLodDistance = ConfigClientParticle::getMaxGlobalLodDistance();
            }
            else
            {
                minLodDistance = m_particleEmitterDescription->getEmitterLodDistanceMin();
                maxLodDistance = m_particleEmitterDescription->getEmitterLodDistanceMax();
            }

            const float scale = getParentParticleEffectAppearance().getScale_w();
            minLodDistance = scale * minLodDistance;
            const float lodDifference = scale * maxLodDistance - minLodDistance;
            if (0.0f < lodDifference)
                percent = 1.0f - (distance - minLodDistance) / lodDifference;

            const float biased = getParentParticleEffectAppearance().getLodBias() * percent;
            if (biased < 0.0f)
                percent = 0.0f;
            else if (1.0f < biased)
                percent = 1.0f;
            else
                percent = biased;
        }
    }

    m_lodPercent = percent;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// sorting (the order the vertex fill uses)

void ParticleEmitter::sortParticles() const
{
    const Transform &cameraTransform = static_cast<const Object *>(m_localShaderPrimitive->m_camera)->getTransform_o2w();
    Particles &particles = *m_particles;

    if (!m_particleEmitterDescription->m_localSpaceParticles)
    {
        for (Particles::iterator it = particles.begin(); it != particles.end(); ++it)
        {
            Particle *const particle = *it;
            // rotateTranslate_p2l: only the z row is needed
            const float dx = particle->m_position.x - cameraTransform.matrix[0][3];
            const float dy = particle->m_position.y - cameraTransform.matrix[1][3];
            const float dz = particle->m_position.z - cameraTransform.matrix[2][3];
            particle->m_distanceZ = dz * cameraTransform.matrix[2][2] + dy * cameraTransform.matrix[1][2] + dx * cameraTransform.matrix[0][2];
        }
    }
    else
    {
        const Transform &o2w = m_object->getTransform_o2w();
        for (Particles::iterator it = particles.begin(); it != particles.end(); ++it)
        {
            Particle *const particle = *it;
            // the emitter object's transform applied to the particle position, in the association order of the instruction stream
            const Vector &position = particle->m_position;
            const float worldZ = ((o2w.matrix[2][2] * position.z + o2w.matrix[2][0] * position.x) + o2w.matrix[2][1] * position.y) + o2w.matrix[2][3];
            const float worldY = ((o2w.matrix[1][2] * position.z + o2w.matrix[1][0] * position.x) + o2w.matrix[1][1] * position.y) + o2w.matrix[1][3];
            const float worldX = ((o2w.matrix[0][2] * position.z + o2w.matrix[0][1] * position.y) + position.x * o2w.matrix[0][0]) + o2w.matrix[0][3];
            const float dx = worldX - cameraTransform.matrix[0][3];
            const float dy = worldY - cameraTransform.matrix[1][3];
            const float dz = worldZ - cameraTransform.matrix[2][3];
            particle->m_distanceZ = dz * cameraTransform.matrix[2][2] + dy * cameraTransform.matrix[1][2] + dx * cameraTransform.matrix[0][2];
        }
    }

    // selection style exchange sort, farthest (largest distanceZ) first
    const size_t count = particles.size();
    for (size_t i = 0; i < count; ++i)
    {
        for (size_t j = i + 1; j < count; ++j)
        {
            if (particles[i]->m_distanceZ < particles[j]->m_distanceZ)
                std::swap(particles[i], particles[j]);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// removal

// every particle whose age reached its lifetime is deleted, null entries are dropped, the order of the survivors is kept
void ParticleEmitter::removeOldParticles()
{
    Particles &particles = *m_particles;
    size_t keep = 0;
    for (size_t i = 0; i < particles.size(); ++i)
    {
        Particle *const particle = particles[i];
        if (!particle)
            continue;
        if (particle->m_age < particle->m_lifeTime)
            particles[keep++] = particle;
        else
            delete particle;
    }
    particles.resize(keep);
}

// attachments whose object does not exist any more are dropped
void ParticleEmitter::removeOldAttachments()
{
    if (!m_particleAttachments)
        return;
    ParticleAttachments &attachments = *m_particleAttachments;
    ParticleAttachments kept;
    for (size_t i = 0; i < attachments.size(); ++i)
    {
        if (attachments[i].getPointer())
            kept.push_back(attachments[i]);
    }
    attachments.swap(kept);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// creation

void ParticleEmitter::createNewParticles(float deltaTime)
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;
    const float agePercent = getAgePercent();
    bool store = true;
    float newParticles = 0.0f;

    if (!desc.m_emitterOneShot)
    {
        const float rate = desc.m_particleGenerationRate.getValue(m_iterParticleGenerationRate, agePercent);
        if (desc.m_generationType == ParticleEmitterDescription::G_rate)
        {
            newParticles = rate * m_lodPercent * deltaTime;
        }
        else if (desc.m_generationType == ParticleEmitterDescription::G_distance)
        {
            const float scale = getParentParticleEffectAppearance().getScale_w();
            const float accumulated = m_accumulatedDistance;
            m_accumulatedDistance = 0.0f;
            newParticles = static_cast<float>(std::sqrt(static_cast<double>(accumulated / (scale * rate * rate)))) * m_lodPercent;
        }
        else
            store = false;
        if (store)
            newParticles = newParticles + m_newParticles;
    }
    else
    {
        if (!m_particles->empty() && !desc.m_emitterLoopImmediately)
            store = false;
        else
        {
            const int low = desc.m_emitterOneShotMin;
            const int r = Random::random();
            const int count = r % ((desc.m_emitterOneShotMax - low) + 1) + low;
            const float total = static_cast<float>(static_cast<unsigned>(m_particles->size()) + static_cast<unsigned>(count));
            if (desc.m_emitterMaxParticles < total)
                store = false;
            else
                newParticles = static_cast<float>(count);
        }
    }
    if (store)
        m_newParticles = newParticles;

    if (desc.m_firstParticleImmediately && m_frameFirst && m_newParticles < 1.0f)
        m_newParticles = m_newParticles + 1.0f;

    float remaining = m_newParticles;
    while (1.0f <= remaining)
    {
        if (static_cast<float>(static_cast<unsigned>(m_particles->size())) < desc.m_emitterMaxParticles)
        {
            float creationDelta = deltaTime;
            if (!desc.m_emitterOneShot && (!desc.m_firstParticleImmediately || !m_frameFirst))
            {
                const int r = Random::random();
                creationDelta = static_cast<float>(static_cast<double>(r) * static_cast<double>(deltaTime)) * ParticleMath::kRandomScale;
            }
            createSingleParticle(creationDelta);
        }
        m_newParticles = m_newParticles - 1.0f;
        remaining = m_newParticles;
    }
}

void ParticleEmitter::createSingleParticle(float deltaTime)
{
    const ParticleDescription *const description = m_particleEmitterDescription->m_particleDescription;
    if (description->getParticleType() == ParticleDescription::PT_quad)
        createSingleParticleQuad(static_cast<const ParticleDescriptionQuad *>(description), deltaTime);
    else if (description->getParticleType() == ParticleDescription::PT_mesh)
        createSingleParticleMesh(static_cast<const ParticleDescriptionMesh *>(description), deltaTime);
}

