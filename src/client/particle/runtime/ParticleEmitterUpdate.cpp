// ParticleEmitterUpdate.cpp -- the per particle update and the quad orientation vectors.  See ParticleEmitter.h.
// Every floating point expression follows the x87 code of the original (association order and the position of the stores), see ParticleMath.h.
#include "ParticleEmitter.h"

#include "Camera.h"
#include "Clock.h"
#include "Fatal.h"
#include "Ftol.h"
#include "Particle.h"
#include "ParticleAttachment.h"
#include "ParticleAttachmentDescription.h"
#include "ParticleDescriptionMesh.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEmitterDescription.h"
#include "ParticleExternals.h"
#include "ParticleMath.h"
#include "ParticleMesh.h"
#include "ParticleQuad.h"
#include "ParticleTransformMath.h"

#include <cmath>
#include <cstdlib>

namespace
{
    const float kHardEdgeScale = 6.0f;
    const float kHardEdgeInner = 0.75f;
    const float kHardEdgeOuter = 0.25f;
    const float kGravity = -9.8f;
    const float kMeshLookAtDistance = 10.0f;
    const float kMaxFloat = 3.4028235e+38f;

    // the reflection of `in` about the unit normal n: 2 (n. in) n - in (the dot product tree is summed twice)
    Vector reflect(const Vector &n, const Vector &in)
    {
        const float d = (n.y * in.y + in.x * n.x) + n.z * in.z;
        const float d2 = d + d;
        return Vector(d2 * n.x - in.x, d2 * n.y - in.y, d2 * n.z - in.z);
    }

    // the same squared speed sums with the association order of each statement of the x87 code
    inline float sumZXY(const Vector &v) { return (v.z * v.z + v.x * v.x) + v.y * v.y; }   // soft cage
    inline float sumYZX(const Vector &v) { return (v.y * v.y + v.z * v.z) + v.x * v.x; }   // hard cage x / z upper
    inline float sumXYZ(const Vector &v) { return (v.x * v.x + v.y * v.y) + v.z * v.z; }   // hard cage z lower, soft cage height upper
}

void ParticleEmitter::updateSingleParticle(Particle *particle, float deltaTime)
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;
    const ParticleDescription *const particleDescription = desc.m_particleDescription;

    particle->m_age = deltaTime + particle->m_age;
    if (particle->m_age >= particle->m_lifeTime)
        return;
    const float agePercent = particle->m_age / particle->m_lifeTime;
    particle->m_agePercent = agePercent;

    const float speedScale = particleDescription->getSpeedScale().getValue(particle->m_iterSpeedScale, agePercent);

    particle->m_positionPrevious = particle->m_position;

    const float oneMinusWind = 1.0f - desc.m_windResistenceGlobalPercent;
    float windX = 0.0f, windY = 0.0f, windZ = 0.0f;
    if (!desc.m_localSpaceParticles && ParticleEffectAppearance::isGlobalWindEnabled())
    {
        const Vector &globalWind = ParticleEffectAppearance::getGlobalWind();
        windZ = oneMinusWind * globalWind.z;
        windY = oneMinusWind * globalWind.y;
        windX = oneMinusWind * globalWind.x;
    }

    Vector &velocity = particle->m_velocity;
    Vector &position = particle->m_position;

    {
        const float windDeltaY = windY * deltaTime;
        const float stepZ = (deltaTime * velocity.z) * speedScale + position.z;
        const float stepY = (deltaTime * velocity.y) * speedScale + position.y;
        const float stepX = (deltaTime * velocity.x) * speedScale + position.x;
        const float newZ = windZ * deltaTime + stepZ;
        const float newY = stepY + windDeltaY;
        const float newX = stepX + windX * deltaTime;
        position.x = newX;
        position.y = newY;
        position.z = newZ;
    }

    const float fall = (particle->m_weight * deltaTime) * kGravity;

    if (!desc.m_particleGroundCollision)
    {
        velocity.y = fall + velocity.y;
    }
    else
    {
        float terrainHeight = 0.0f;
        Vector terrainNormal(0.0f, 0.0f, 0.0f);
        const ParticleWorld &world = ParticleExternals::world();
        if (world.hasTerrain() && world.getTerrainHeight(position, terrainHeight, terrainNormal))
        {
            const float heightAboveGround = desc.m_particleCollisionHeightAboveGround;
            const float groundLevel = heightAboveGround + terrainHeight;
            if (groundLevel <= position.y)
                velocity.y = fall + velocity.y;
            if (position.y < groundLevel)
            {
                const Vector start(particle->m_positionPrevious.x, particle->m_positionPrevious.y - heightAboveGround, particle->m_positionPrevious.z);
                const Vector end(position.x, position.y - heightAboveGround, position.z);
                Vector point(0.0f, 0.0f, 0.0f);
                Vector normal(0.0f, 0.0f, 0.0f);
                if (world.collideTerrain(start, end, point, normal))
                {
                    position = point;
                    position.y = heightAboveGround + position.y;
                    const Vector reflected = reflect(normal, Vector(-velocity.x, -velocity.y, -velocity.z));
                    velocity = reflected;
                    velocity.x = m_particleForwardVelocityMaintained * velocity.x;
                    velocity.y = m_particleUpVelocityMaintained * velocity.y;
                    velocity.z = m_particleForwardVelocityMaintained * velocity.z;

                    const ParticleDescription::ParticleAttachmentDescriptions &attachmentDescriptions = particleDescription->getParticleAttachmentDescriptions();
                    if (!particle->m_particleAttachment.getPointer() && !attachmentDescriptions.empty() && !ParticleAttachment::isPoolFull())
                    {
                        for (size_t i = 0; i < attachmentDescriptions.size(); ++i)
                        {
                            const ParticleAttachmentDescription &attachmentDescription = attachmentDescriptions[i];
                            if (attachmentDescription.getSpawn() == ParticleAttachmentDescription::S_onCollision && !attachmentDescription.getAttachmentPath().empty())
                            {
                                createParticleAttachment(*particle, attachmentDescription.getAttachmentPath(), deltaTime);
                                particle->m_particleAttachment->setKillWhenParticleDies(attachmentDescriptions.front().isKillAttachmentWhenParticleDies());
                                m_particleAttachments->push_back(Watcher<ParticleAttachment>(particle->m_particleAttachment.getPointer()));
                            }
                        }
                    }

                    if (desc.m_particleKillParticlesOnCollision)
                        particle->m_age = particle->m_lifeTime;
                }
            }
        }
    }

    // the part that depends on the kind of particle
    ParticleMesh *meshParticle = nullptr;
    ParticleQuad *quadParticle = nullptr;
    const float particleAgePercent = particle->m_agePercent;

    if (particleDescription->getParticleType() == ParticleDescription::PT_quad)
    {
        quadParticle = static_cast<ParticleQuad *>(particle);
        const ParticleDescriptionQuad *const descriptionQuad = static_cast<const ParticleDescriptionQuad *>(particleDescription);

        const float length = descriptionQuad->getLength().getValue(quadParticle->m_iterLength, particleAgePercent);
        float width;
        if (descriptionQuad->isLengthAndWidthLinked())
            width = length;
        else
            width = descriptionQuad->getWidth().getValue(quadParticle->m_iterWidth, particleAgePercent);

        const int orientation = desc.m_particleOrientation;
        if ((orientation == ParticleEmitterDescription::PO_orientWithVelocity || orientation == ParticleEmitterDescription::PO_orientWithVelocityBankToCamera) &&
            (velocity.x != 0.0f || velocity.y != 0.0f || velocity.z != 0.0f))
        {
            quadParticle->m_upVector = velocity;
            quadParticle->m_upVector.normalize();
        }

        const float largest = (width <= length) ? length : width;
        const float radius = getParentParticleEffectAppearance().getScale_w() * largest;
        m_extent_w.updateMinAndMax(Vector(radius + position.x, radius + position.y, radius + position.z));
        m_extent_w.updateMinAndMax(Vector(position.x - radius, position.y - radius, position.z - radius));
    }
    else if (particleDescription->getParticleType() == ParticleDescription::PT_mesh)
    {
        meshParticle = static_cast<ParticleMesh *>(particle);
        const ParticleDescriptionMesh *const descriptionMesh = static_cast<const ParticleDescriptionMesh *>(particleDescription);
        MemoryBlockManagedObject *const meshObject = meshParticle->m_object.getPointer();

        if (meshObject)
            ParticleMath::setPosition_w(*meshObject, position);

        const int orientation = desc.m_particleOrientation;
        if ((orientation == ParticleEmitterDescription::PO_orientWithVelocity || orientation == ParticleEmitterDescription::PO_orientWithVelocityBankToCamera) &&
            desc.m_flockingType != ParticleEmitterDescription::FT_ground && meshObject)
        {
            // up = normalize((velocity x Y) x velocity), looking along the velocity
            const Vector &y = Vector::unitY;
            const float cz = y.y * velocity.x - y.x * velocity.y;
            const float cy = y.x * velocity.z - y.z * velocity.x;
            const float cx = y.z * velocity.y - y.y * velocity.z;
            Vector up((cy * velocity.z) - (cz * velocity.y), (cz * velocity.x) - (cx * velocity.z), ((y.z * velocity.y - y.y * velocity.z) * velocity.y) - (cy * velocity.x));
            up.normalize();
            const float lookZ = velocity.z * kMeshLookAtDistance;
            const Vector target(velocity.x * kMeshLookAtDistance + position.x, velocity.y * kMeshLookAtDistance + position.y, lookZ + position.z);
            meshObject->lookAt_p(target, up);
        }
        else
        {
            Transform transform;
            transform.matrix[0][3] = position.x;
            transform.matrix[1][3] = position.y;
            transform.matrix[2][3] = position.z;

            float rotationX = descriptionMesh->m_rotationX.getValue(meshParticle->m_iterRotationX, particleAgePercent) + meshParticle->m_rotationInitial.x;
            if (meshParticle->m_rotationInitial.x < 0.0f)
                rotationX = rotationX * -1.0f;
            transform.pitch_l(rotationX * ParticleMath::kTwoPi);

            float rotationY = descriptionMesh->m_rotationY.getValue(meshParticle->m_iterRotationY, particleAgePercent) + meshParticle->m_rotationInitial.y;
            if (meshParticle->m_rotationInitial.y < 0.0f)
                rotationY = rotationY * -1.0f;
            transform.yaw_l(rotationY * ParticleMath::kTwoPi);

            float rotationZ = descriptionMesh->m_rotationZ.getValue(meshParticle->m_iterRotationZ, particleAgePercent) + meshParticle->m_rotationInitial.z;
            if (meshParticle->m_rotationInitial.z < 0.0f)
                rotationZ = rotationZ * -1.0f;
            transform.roll_l(rotationZ * ParticleMath::kTwoPi);

            if (meshObject)
                meshObject->setTransform_o2p(transform);
        }

        const float scaleValue = descriptionMesh->m_scale.getValue(meshParticle->m_iterScale, particleAgePercent) * getParentParticleEffectAppearance().getScale_w();
        if (meshObject)
        {
            if (0.01 < static_cast<double>(scaleValue))
                meshObject->setScale(Vector(scaleValue, scaleValue, scaleValue));
            float radius = 0.0f;
            const Appearance *const appearance = meshObject->getAppearance();
            const Extent *const extent = appearance ? appearance->getExtent() : nullptr;
            if (extent)
                radius = extent->getSphere().getRadius();
            m_extent_w.updateMinAndMax(Vector(radius + position.x, radius + position.y, radius + position.z));
            m_extent_w.updateMinAndMax(Vector(position.x - radius, position.y - radius, position.z - radius));
        }
    }

    // the attachment follows the particle
    if (particle->m_particleAttachment.getPointer())
        particle->m_particleAttachment->setPosition(position);

    // attachments that start at a percentage of the particle's life
    {
        const ParticleDescription::ParticleAttachmentDescriptions &attachmentDescriptions = particleDescription->getParticleAttachmentDescriptions();
        if (!particle->m_particleAttachment.getPointer() && !attachmentDescriptions.empty() && !ParticleAttachment::isPoolFull())
        {
            for (size_t i = 0; i < attachmentDescriptions.size(); ++i)
            {
                const ParticleAttachmentDescription &attachmentDescription = attachmentDescriptions[i];
                const float startMin = attachmentDescription.getStartPercentMin();
                const float startMax = attachmentDescription.getStartPercentMax();
                const int r = Random::random();
                const float scaled = static_cast<float>(static_cast<double>(r) * static_cast<double>(startMax - startMin));
                const float threshold = scaled * ParticleMath::kRandomScale + startMin;
                if (threshold <= particle->m_agePercent && !attachmentDescription.getAttachmentPath().empty())
                {
                    createParticleAttachment(*particle, attachmentDescription.getAttachmentPath(), deltaTime);
                    particle->m_particleAttachment->setKillWhenParticleDies(attachmentDescriptions.front().isKillAttachmentWhenParticleDies());
                    m_particleAttachments->push_back(Watcher<ParticleAttachment>(particle->m_particleAttachment.getPointer()));
                }
            }
        }
    }

    // ---- flocking -------------------------------------------------------------------------------------------------------------------------------------------------
    if (desc.m_flockingType != ParticleEmitterDescription::FT_none)
    {
        const float separationDistance = desc.m_flockingSeperationDistance;
        const float separationGain = desc.m_flockingSeperationGain;
        const float alignmentGain = desc.m_flockingAlignmentGain;
        const float cohesionGain = desc.m_flockingCohesionGain;

        if (0.0f < cohesionGain)
        {
            const float dz = m_averageParticlePosition.z - position.z;
            float cx = (m_averageParticlePosition.x - position.x) * cohesionGain;
            cx = cx * deltaTime;
            float cy = ((m_averageParticlePosition.y - position.y) * cohesionGain) * deltaTime;
            velocity.x = cx + velocity.x;
            velocity.y = cy + velocity.y;
            velocity.z = ((cohesionGain * dz) * deltaTime) + velocity.z;
        }
        if (0.0f < alignmentGain)
        {
            const float dz = m_averageParticleVelocity.z - velocity.z;
            float ax = (m_averageParticleVelocity.x - velocity.x) * alignmentGain;
            ax = ax * deltaTime;
            float ay = ((m_averageParticleVelocity.y - velocity.y) * alignmentGain) * deltaTime;
            velocity.x = ax + velocity.x;
            velocity.y = ay + velocity.y;
            velocity.z = ((alignmentGain * dz) * deltaTime) + velocity.z;
        }
        if (0.0f < separationGain)
        {
            const float maximumSquared = separationDistance * separationDistance;
            float best = kMaxFloat;
            float sepX = 0.0f, sepY = 0.0f, sepZ = 0.0f;
            for (Particles::const_iterator it = m_particles->begin(); it != m_particles->end(); ++it)
            {
                const Particle *const other = *it;
                if (other != particle)
                {
                    const float ddx = position.x - other->m_position.x;
                    const float ddz = position.z - other->m_position.z;
                    const float ddy = position.y - other->m_position.y;
                    const float distanceSquared = ((ddx * ddx) + (ddz * ddz)) + (ddy * ddy);
                    if (distanceSquared <= maximumSquared && distanceSquared < best)
                    {
                        sepX = position.x - other->m_position.x;
                        sepY = position.y - other->m_position.y;
                        sepZ = position.z - other->m_position.z;
                        best = distanceSquared;
                    }
                }
            }
            const float scaledZ = separationGain * sepZ;
            const float scaledX = (sepX * separationGain) * deltaTime;
            velocity.x = scaledX + velocity.x;
            velocity.y = ((separationGain * sepY) * deltaTime) + velocity.y;
            velocity.z = (scaledZ * deltaTime) + velocity.z;
        }

        // the cage around the emitter
        const float cageWidth = desc.m_flockingCageWidth;
        const float cageHeight = desc.m_flockingCageHeight;
        const Transform &emitterTransform = m_object->getTransform_o2w();
        const float emitterZ = emitterTransform.matrix[2][3];
        const int edgeType = desc.m_flockingCageEdgeType;
        const float offsetX = position.x - emitterTransform.matrix[0][3];
        const float offsetY = position.y - emitterTransform.matrix[1][3];
        const float offsetZ = position.z - emitterZ;

        if (edgeType == ParticleEmitterDescription::FCET_soft)
        {
            if (offsetX <= cageWidth)
            {
                if (offsetX < -cageWidth)
                    velocity.x = (sumZXY(velocity) * deltaTime) + velocity.x;
            }
            else
                velocity.x = velocity.x - (sumZXY(velocity) * deltaTime);

            if (offsetZ <= cageWidth)
            {
                if (-cageWidth > offsetZ)
                    velocity.z = (sumZXY(velocity) * deltaTime) + velocity.z;
            }
            else
                velocity.z = velocity.z - (sumZXY(velocity) * deltaTime);
        }
        else if (edgeType == ParticleEmitterDescription::FCET_hard)
        {
            if (offsetX <= cageWidth * kHardEdgeInner)
            {
                if (offsetX < cageWidth * -kHardEdgeInner)
                    velocity.x = ((sumYZX(velocity) * deltaTime) * kHardEdgeScale) + velocity.x;
            }
            else
                velocity.x = velocity.x - ((sumYZX(velocity) * deltaTime) * kHardEdgeScale);

            if (offsetZ <= cageWidth * kHardEdgeInner)
            {
                if (offsetZ < cageWidth * -kHardEdgeInner)
                    velocity.z = ((sumXYZ(velocity) * deltaTime) * kHardEdgeScale) + velocity.z;
            }
            else
                velocity.z = velocity.z - ((sumYZX(velocity) * deltaTime) * kHardEdgeScale);

            if ((cageWidth < offsetX && 0.0f < velocity.x) || (offsetX < -cageWidth && velocity.x < 0.0f))
                velocity.x = -velocity.x;
            if (offsetZ <= cageWidth || velocity.z <= 0.0f)
            {
                if (offsetZ < -cageWidth && velocity.z < 0.0f)
                    velocity.z = -velocity.z;
            }
            else
                velocity.z = -velocity.z;
        }

        const int flockingType = desc.m_flockingType;
        if (flockingType == ParticleEmitterDescription::FT_air || flockingType == ParticleEmitterDescription::FT_water)
        {
            if (desc.m_flockingCageShape == ParticleEmitterDescription::FCS_rectangle)
            {
                if (edgeType == ParticleEmitterDescription::FCET_soft)
                {
                    if (offsetY <= cageHeight)
                    {
                        if (offsetY < 0.0f)
                            velocity.y = (sumZXY(velocity) * deltaTime) + velocity.y;
                    }
                    else
                        velocity.y = velocity.y - (sumXYZ(velocity) * deltaTime);
                }
                else if (edgeType == ParticleEmitterDescription::FCET_hard)
                {
                    if (offsetY <= cageHeight * kHardEdgeInner)
                    {
                        if (offsetY < cageHeight * kHardEdgeOuter)
                            velocity.y = ((sumZXY(velocity) * deltaTime) * kHardEdgeScale) + velocity.y;
                    }
                    else
                        velocity.y = velocity.y - ((sumZXY(velocity) * deltaTime) * kHardEdgeScale);
                    if ((cageHeight < offsetY && 0.0f < velocity.y) || (offsetY < 0.0f && velocity.y < 0.0f))
                        velocity.y = -velocity.y;
                }
            }
        }
        else if (flockingType == ParticleEmitterDescription::FT_ground)
        {
            float groundHeight = 0.0f;
            Vector normal(0.0f, 0.0f, 0.0f);
            if (ParticleExternals::world().hasTerrain() && ParticleExternals::world().getTerrainHeight(position, groundHeight, normal))
            {
                velocity.y = 0.0f;
                position.y = groundHeight + cageHeight;
            }
            if (desc.m_particleOrientation == ParticleEmitterDescription::PO_orientWithVelocity)
            {
                if (!meshParticle || !meshParticle->m_object.getPointer())
                {
                    if (quadParticle)
                    {
                        // sideVector = velocity x normal, velocity = normal x sideVector
                        Vector side((normal.z * velocity.y) - (normal.y * velocity.z), (normal.x * velocity.z) - (normal.z * velocity.x), (normal.y * velocity.x) - (normal.x * velocity.y));
                        side.normalize();
                        quadParticle->m_sideVector = side;
                        const float vx = (normal.y * side.z) - (normal.z * side.y);
                        const float vy = (normal.z * side.x) - (normal.x * side.z);
                        const float vz = (normal.x * side.y) - (normal.y * side.x);
                        velocity.x = vx;
                        velocity.y = vy;
                        velocity.z = vz;
                    }
                }
                else
                {
                    const float lookZ = velocity.z * kMeshLookAtDistance;
                    const Vector target(velocity.x * kMeshLookAtDistance + position.x, velocity.y * kMeshLookAtDistance + position.y, lookZ + position.z);
                    meshParticle->m_object->lookAt_p(target, normal);
                }
            }
        }

        // speed limit of a flocking particle: twice the emission speed of the emitter
        {
            const float scale = getParentParticleEffectAppearance().getScale_w();
            const float rate = desc.m_particleEmitSpeed.getValue(m_iterParticleEmitSpeed, getAgePercent());
            const float maxSpeed = (rate * scale) + (rate * scale);
            const float speed = std::sqrt((velocity.z * velocity.z + velocity.y * velocity.y) + velocity.x * velocity.x);
            if (speed < maxSpeed || maxSpeed < speed)
            {
                velocity.normalize();
                velocity.x = maxSpeed * velocity.x;
                velocity.y = maxSpeed * velocity.y;
                velocity.z = maxSpeed * velocity.z;
            }
        }
    }

    // ---- random change of direction ---------------------------------------------------------------------------------------------------------------------------------
    {
        const float changeRadian = desc.m_particleChangeDirectionRadian;
        if (changeRadian <= 0.0f)
            return;
        const int period = SharedMath::ftolLow32(static_cast<double>(Clock::invFrameTime() * desc.m_particleChangeDirectionTime));
        if (period != 0)
        {
            if ((static_cast<uint32_t>(std::rand()) % static_cast<uint32_t>(period)) != 0)
                return;
        }

        const float speed = std::sqrt((velocity.x * velocity.x + velocity.z * velocity.z) + velocity.y * velocity.y);
        float ax = 0.0f, ay = 1.0f, az = 0.0f;
        const float dot = ((velocity.z * 0.0f) + velocity.y) + (velocity.x * 0.0f);
        if (dot < -0.1f && 0.1f < dot)
        {
            ax = 1.0f;
            ay = 0.0f;
        }
        const float cz = (ay * velocity.x) - (ax * velocity.y);
        const float cy = (ax * velocity.z) - (az * velocity.x);
        const float cx = (az * velocity.y) - (ay * velocity.z);
        Transform frame(Transform::IF_none);
        frame.matrix[0][0] = cx;
        frame.matrix[0][1] = (cz * velocity.y) - (cy * velocity.z);
        frame.matrix[0][2] = velocity.x;
        frame.matrix[0][3] = 0.0f;
        frame.matrix[1][0] = cy;
        frame.matrix[1][1] = (cx * velocity.z) - (cz * velocity.x);
        frame.matrix[1][2] = velocity.y;
        frame.matrix[1][3] = 0.0f;
        frame.matrix[2][0] = cz;
        frame.matrix[2][1] = (cy * velocity.x) - (cx * velocity.y);
        frame.matrix[2][2] = velocity.z;
        frame.matrix[2][3] = 0.0f;
        const float low = -changeRadian;
        frame.pitch_l(ParticleMath::randomRange(low, changeRadian));
        velocity.x = (((frame.matrix[0][0] + frame.matrix[0][1]) * 0.0f) + (speed * frame.matrix[0][2]));
        velocity.y = (((frame.matrix[1][0] + frame.matrix[1][1]) * 0.0f) + (speed * frame.matrix[1][2]));
        velocity.z = (((frame.matrix[2][0] + frame.matrix[2][1]) * 0.0f) + (speed * frame.matrix[2][2]));
        velocity.normalize();
        velocity.x = speed * velocity.x;
        velocity.y = speed * velocity.y;
        velocity.z = speed * velocity.z;
    }
}

void ParticleEmitter::calculateRenderOrientationVectors(const ParticleDescriptionQuad *particleDescriptionQuad, ParticleQuad &particle, Vector &upVector, Vector &sideVector,
                                                        const Transform &transform) const
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;
    const float(&m)[3][4] = transform.matrix;

    float rotation = (particleDescriptionQuad->getRotation().getValue(particle.m_iterRotation, particle.m_agePercent) + particle.m_initialRotation) * ParticleMath::kTwoPi;
    if (particle.m_initialRotation < 0.0f)
        rotation = rotation * -1.0f;

    const Vector &pos = particle.m_position;
    const Vector &prev = particle.m_positionPrevious;
    const Vector zero(0.0f, 0.0f, 0.0f);

    switch (desc.m_particleOrientation)
    {
        case ParticleEmitterDescription::PO_faceCamera:
        {
            Transform cameraTransform = static_cast<const Object *>(m_localShaderPrimitive->m_camera)->getTransform_o2w();
            cameraTransform.roll_l(rotation);
            const float(&c)[3][4] = cameraTransform.matrix;
            const Vector &y = Vector::unitY;
            const Vector &x = Vector::unitX;
            upVector = Vector((c[0][2] * y.z + c[0][1] * y.y) + c[0][0] * y.x, (c[1][2] * y.z + c[1][1] * y.y) + c[1][0] * y.x, (c[2][2] * y.z + c[2][1] * y.y) + c[2][0] * y.x);
            sideVector = Vector((c[0][2] * x.z + c[0][1] * x.y) + c[0][0] * x.x, (c[1][2] * x.z + c[1][1] * x.y) + c[1][0] * x.x, (c[2][2] * x.z + c[2][1] * x.y) + c[2][0] * x.x);
            break;
        }

        case ParticleEmitterDescription::PO_orientWithVelocity:
        {
            if (!desc.m_localSpaceParticles)
            {
                upVector = Vector(pos.x - prev.x, pos.y - prev.y, pos.z - prev.z);
                if (ParticleMath::vectorEquals(upVector, zero))
                {
                    if (ParticleMath::vectorEquals(particle.m_upVector, zero))
                        upVector = Vector::unitX;
                    else
                        upVector = particle.m_upVector;
                }
                sideVector = particle.m_sideVector;
                upVector.normalize();
            }
            else
            {
                // prev and pos taken to the emitter's parent space (rotation only), the difference is the direction
                const Vector previousRotated(((m[0][2] * prev.z) + (m[0][1] * prev.y)) + (prev.x * m[0][0]),
                                             ((prev.x * m[1][0]) + (m[1][2] * prev.z)) + (m[1][1] * prev.y),
                                             ((prev.x * m[2][0]) + (m[2][1] * prev.y)) + (prev.z * m[2][2]));
                const Vector positionRotated(((m[0][0] * pos.x) + (pos.z * m[0][2])) + (pos.y * m[0][1]),
                                             ((m[1][0] * pos.x) + (pos.z * m[1][2])) + (pos.y * m[1][1]),
                                             ((pos.z * m[2][2]) + (m[2][0] * pos.x)) + (pos.y * m[2][1]));
                upVector = Vector(positionRotated.x - previousRotated.x, positionRotated.y - previousRotated.y, positionRotated.z - previousRotated.z);
                if (ParticleMath::vectorEquals(upVector, zero))
                {
                    if (ParticleMath::vectorEquals(particle.m_upVector, zero))
                    {
                        const Vector &u = Vector::unitX;
                        upVector = Vector(((u.z * m[0][2]) + (u.y * m[0][1])) + (u.x * m[0][0]), ((u.x * m[1][0]) + (u.z * m[1][2])) + (u.y * m[1][1]),
                                          ((u.y * m[2][1]) + (u.x * m[2][0])) + (u.z * m[2][2]));
                    }
                    else
                    {
                        const Vector &u = particle.m_upVector;
                        upVector = Vector(((m[0][2] * u.z) + (m[0][1] * u.y)) + (u.x * m[0][0]), ((u.x * m[1][0]) + (u.z * m[1][2])) + (u.y * m[1][1]),
                                          ((u.x * m[2][0]) + (m[2][1] * u.y)) + (u.z * m[2][2]));
                    }
                }
                const Vector &s = particle.m_sideVector;
                sideVector = Vector(((s.x * m[0][0]) + (s.z * m[0][2])) + (s.y * m[0][1]), ((s.z * m[1][2]) + (s.y * m[1][1])) + (m[1][0] * s.x),
                                    ((s.z * m[2][2]) + (s.y * m[2][1])) + (m[2][0] * s.x));
                upVector.normalize();
            }
            break;
        }

        case ParticleEmitterDescription::PO_orientWithVelocityBankToCamera:
        {
            const Transform &cameraTransform = static_cast<const Object *>(m_localShaderPrimitive->m_camera)->getTransform_o2w();
            const Vector cameraPosition(cameraTransform.matrix[0][3], cameraTransform.matrix[1][3], cameraTransform.matrix[2][3]);
            Vector side;
            if (!desc.m_localSpaceParticles)
            {
                upVector = particle.m_upVector;
                const Vector toCamera(cameraPosition.x - pos.x, cameraPosition.y - pos.y, cameraPosition.z - pos.z);
                side = ParticleMath::cross_435d40(upVector, toCamera);
            }
            else
            {
                const Vector previousRotated((prev.x * m[0][0] + (m[0][1] * prev.y)) + (prev.z * m[0][2]),
                                             ((prev.z * m[1][2]) + (m[1][0] * prev.x)) + (prev.y * m[1][1]),
                                             ((prev.z * m[2][2]) + (m[2][1] * prev.y)) + (m[2][0] * prev.x));
                const Vector positionRotated(((m[0][0] * pos.x) + (pos.z * m[0][2])) + (m[0][1] * pos.y),
                                             ((pos.z * m[1][2]) + (pos.y * m[1][1])) + (m[1][0] * pos.x),
                                             ((m[2][0] * pos.x) + (pos.z * m[2][2])) + (m[2][1] * pos.y));
                upVector = Vector(positionRotated.x - previousRotated.x, positionRotated.y - previousRotated.y, positionRotated.z - previousRotated.z);
                if (ParticleMath::vectorEquals(upVector, zero))
                    upVector = ParticleMath::rotateL2P_4361f0(transform, particle.m_upVector);
                upVector.normalize();
                const Vector worldPosition = ParticleMath::rotateTranslateL2P_53dda0(transform, pos);
                const Vector toCamera(cameraPosition.x - worldPosition.x, cameraPosition.y - worldPosition.y, cameraPosition.z - worldPosition.z);
                side = ParticleMath::cross_435d40(upVector, toCamera);
            }
            sideVector = side;
            sideVector.normalize();
            break;
        }

        default:
            break;
    }

    if (particleDescriptionQuad->getUsesParticleRelativeRotation())
    {
        const Vector forward = ParticleMath::cross_435d40(sideVector, upVector);
        Transform frame;
        // the side, forward and up vectors become the columns I, J, K of the identity transform
        frame.matrix[0][0] = sideVector.x; frame.matrix[1][0] = sideVector.y; frame.matrix[2][0] = sideVector.z;
        frame.matrix[0][1] = forward.x;    frame.matrix[1][1] = forward.y;    frame.matrix[2][1] = forward.z;
        frame.matrix[0][2] = upVector.x;   frame.matrix[1][2] = upVector.y;   frame.matrix[2][2] = upVector.z;
        const ParticleDescription *const description = desc.m_particleDescription;
        frame.yaw_l(description->getParticleRelativeRotationY().getValue(particle.m_iterParticleRelativeRotationY, particle.m_agePercent) * ParticleMath::kTwoPi);
        frame.pitch_l(description->getParticleRelativeRotationX().getValue(particle.m_iterParticleRelativeRotationX, particle.m_agePercent) * ParticleMath::kTwoPi);
        frame.roll_l(description->getParticleRelativeRotationZ().getValue(particle.m_iterParticleRelativeRotationZ, particle.m_agePercent) * ParticleMath::kTwoPi);
        upVector = ParticleMath::rotateL2P_4361f0(frame, Vector::unitZ);
        sideVector = ParticleMath::rotateL2P_4361f0(frame, Vector::unitX);
    }
}
