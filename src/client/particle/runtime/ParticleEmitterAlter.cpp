// ParticleEmitterAlter.cpp -- ParticleEmitter::alter and updateExistingParticles.  See ParticleEmitter.h.
#include "ParticleEmitter.h"

#include "Particle.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEmitterDescription.h"
#include "ParticleMath.h"

namespace
{
    // the inlined transform of the extent corners: x' = ((y*m01 + z*m02) + x*m00) + m03; y' = ((x*m10 + y*m11) + z*m12) + m13; z' = ((x*m20 + y*m21) + z*m22) + m23
    Vector transformCorner(const Transform &t, float x, float y, float z)
    {
        return Vector(y * t.matrix[0][1] + z * t.matrix[0][2] + x * t.matrix[0][0] + t.matrix[0][3],
                      x * t.matrix[1][0] + y * t.matrix[1][1] + z * t.matrix[1][2] + t.matrix[1][3],
                      x * t.matrix[2][0] + y * t.matrix[2][1] + z * t.matrix[2][2] + t.matrix[2][3]);
    }
}

void ParticleEmitter::updateExistingParticles(float deltaTime)
{
    if (0.0f < deltaTime)
    {
        for (Particles::iterator it = m_particles->begin(); it != m_particles->end(); ++it)
            updateSingleParticle(*it, deltaTime);
    }
}

void ParticleEmitter::alter(float deltaTime)
{
    Object *const object = m_object.getPointer();
    if (!object)
        return;

    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;

    m_extent_w.setNegative();     // the box min := +REAL_MAX, max := -REAL_MAX (direct stores in the original, the sphere is recalculated below)

    bool createNew = false;       // local_6
    bool endOfLoop = false;       // local_5

    m_enabled = getParentParticleEffectAppearance().isEnabled();
    m_timeElapsed = deltaTime + m_timeElapsed;

    if (m_startDelay <= m_timeElapsed)
    {
        m_age = deltaTime + m_age;

        float agePercent;
        if (!m_frameFirst || !desc.m_emitterOneShot)
            agePercent = getAgePercent();
        else
            agePercent = 0.0f;

        const float scale = getParentParticleEffectAppearance().getScale_w();

        Transform rotation;
        float value = desc.m_emitterRotationY.getValue(m_iterEmitterRotationY, agePercent);
        rotation.yaw_l(ParticleMath::kTwoPi * value);
        value = desc.m_emitterRotationX.getValue(m_iterEmitterRotationX, agePercent);
        rotation.pitch_l(ParticleMath::kTwoPi * value);
        value = desc.m_emitterRotationZ.getValue(m_iterEmitterRotationZ, agePercent);
        rotation.roll_l(ParticleMath::kTwoPi * value);

        const float translateX = desc.m_emitterTranslationX.getValue(m_iterEmitterTranslationX, agePercent) * scale;
        const float translateY = desc.m_emitterTranslationY.getValue(m_iterEmitterTranslationY, agePercent) * scale;
        const float translateZ = desc.m_emitterTranslationZ.getValue(m_iterEmitterTranslationZ, agePercent);
        rotation.matrix[0][3] = rotation.matrix[0][3] + translateX;
        rotation.matrix[1][3] = rotation.matrix[1][3] + translateY;
        rotation.matrix[2][3] = rotation.matrix[2][3] + translateZ * scale;

        object->setTransform_o2p(rotation);                         // copy + positionAndRotationChanged(false, oldPosition)

        if (m_frameFirst)
            m_previousTransform_o2w = object->getTransform_o2w();

        if (m_enabled)
        {
            if (1.0f <= agePercent || (desc.m_emitterOneShot && !m_frameFirst))
            {
                if (1.0f <= agePercent)
                {
                    if (m_loopCount < m_currentLoop && !m_frameLast)
                    {
                        m_frameLast = true;
                        frameLast();
                    }
                    if (desc.m_emitterLoopImmediately || m_particles->empty())
                        endOfLoop = true;
                }
            }
            else
            {
                if (m_frameFirst)
                    frameFirst();

                if (desc.m_generationType == ParticleEmitterDescription::G_distance)
                {
                    const Transform &o2w = object->getTransform_o2w();
                    const float dx = o2w.matrix[0][3] - m_previousTransform_o2w.matrix[0][3];
                    const float dy = o2w.matrix[1][3] - m_previousTransform_o2w.matrix[1][3];
                    const float dz = o2w.matrix[2][3] - m_previousTransform_o2w.matrix[2][3];
                    m_accumulatedDistance = dz * dz + dy * dy + dx * dx + m_accumulatedDistance;   // x87 order: (dz^2 + dy^2) + dx^2
                }
                createNew = true;
                m_frameFirst = false;
            }
        }

        if (desc.m_flockingType != ParticleEmitterDescription::FT_none)
        {
            m_averageParticlePosition = Vector::zero;
            if (0.0f < desc.m_flockingCohesionGain)
            {
                for (Particles::iterator it = m_particles->begin(); it != m_particles->end(); ++it)
                {
                    const Particle *const particle = *it;
                    m_averageParticlePosition.x = particle->m_position.x + m_averageParticlePosition.x;
                    m_averageParticlePosition.y = particle->m_position.y + m_averageParticlePosition.y;
                    m_averageParticlePosition.z = particle->m_position.z + m_averageParticlePosition.z;
                }
                if (1 < m_particles->size())
                {
                    const float inverse = 1.0f / static_cast<float>(static_cast<unsigned>(m_particles->size()));
                    m_averageParticlePosition.x = inverse * m_averageParticlePosition.x;
                    m_averageParticlePosition.y = inverse * m_averageParticlePosition.y;
                    m_averageParticlePosition.z = inverse * m_averageParticlePosition.z;
                }
            }
            m_averageParticleVelocity = Vector::zero;
            if (0.0f < desc.m_flockingAlignmentGain)
            {
                for (Particles::iterator it = m_particles->begin(); it != m_particles->end(); ++it)
                {
                    const Particle *const particle = *it;
                    m_averageParticleVelocity.x = particle->m_velocity.x + m_averageParticleVelocity.x;
                    m_averageParticleVelocity.y = particle->m_velocity.y + m_averageParticleVelocity.y;
                    m_averageParticleVelocity.z = particle->m_velocity.z + m_averageParticleVelocity.z;
                }
                if (!m_particles->empty())
                {
                    const float inverse = 1.0f / static_cast<float>(static_cast<unsigned>(m_particles->size()));
                    m_averageParticleVelocity.x = inverse * m_averageParticleVelocity.x;
                    m_averageParticleVelocity.y = inverse * m_averageParticleVelocity.y;
                    m_averageParticleVelocity.z = inverse * m_averageParticleVelocity.z;
                }
            }
        }

        m_previousTransform_o2w = object->getTransform_o2w();
    }

    updateExistingParticles(deltaTime);
    if (createNew)
        createNewParticles(deltaTime);

    removeOldParticles();
    removeOldAttachments();

    if (m_particles->empty() || !m_object.getPointer())
    {
        // the extent collapses to the emitter position
        const Transform &o2w = object->getTransform_o2w();
        const Vector position(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
        m_extent_w.setBox(AxialBox(position, position));
    }
    else if (desc.m_localSpaceParticles)
    {
        // the particles are accumulated in the local frame (updateSingleParticle): the eight corners of that box are taken to world space
        const float left = m_extent_w.getLeft();
        const float right = m_extent_w.getRight();
        const float bottom = m_extent_w.getBottom();
        const float top = m_extent_w.getTop();
        const float back = m_extent_w.getBack();
        const float front = m_extent_w.getFront();

        m_extent_w.setNegative();
        const Transform &o2w = object->getTransform_o2w();
        m_extent_w.updateMinAndMax(transformCorner(o2w, left, top, back));
        m_extent_w.updateMinAndMax(transformCorner(o2w, left, top, front));
        m_extent_w.updateMinAndMax(transformCorner(o2w, right, top, front));
        m_extent_w.updateMinAndMax(transformCorner(o2w, right, top, back));
        m_extent_w.updateMinAndMax(transformCorner(o2w, left, bottom, back));
        m_extent_w.updateMinAndMax(transformCorner(o2w, left, bottom, front));
        m_extent_w.updateMinAndMax(transformCorner(o2w, right, bottom, front));
        m_extent_w.updateMinAndMax(transformCorner(o2w, right, bottom, back));
    }
    m_extent_w.calculateCenterAndRadius();

    calculateLod();

    if (endOfLoop)
    {
        ++m_currentLoop;
        if (isInfiniteLooping() || m_currentLoop <= m_loopCount)
            loop();
    }
}
