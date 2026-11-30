// ParticleEmitterCreate.cpp -- creation of single particles and of particle attachments.
// See ParticleEmitter.h.
#include "ParticleEmitter.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "Particle.h"
#include "ParticleAttachment.h"
#include "ParticleDescriptionMesh.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEmitterDescription.h"
#include "ParticleEmitterShape.h"
#include "ParticleExternals.h"
#include "ParticleMath.h"
#include "ParticleMesh.h"
#include "ParticleQuad.h"
#include "SetupClientParticle.h"
#include "SwooshAppearance.h"

#include <cmath>

void ParticleEmitter::initializeSingleParticle(Particle &particle)
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;
    float agePercent = 0.0f;
    if (!desc.m_emitterOneShot)
        agePercent = getAgePercent();
    const float scale = getParentParticleEffectAppearance().getScale_w();

    const float shapeSize = desc.m_emitterShapeSize.getValue(m_iterEmitterShapeSize, agePercent) * scale;
    const float distance = desc.m_emitterDistance.getValue(m_iterEmitterDistance, agePercent) * scale;

    if (!desc.m_localSpaceParticles)
    {
        // the particle is created somewhere on the path the emitter travelled since the previous frame
        const Transform &o2w = m_object->getTransform_o2w();
        const float previousX = m_previousTransform_o2w.matrix[0][3];
        const float previousY = m_previousTransform_o2w.matrix[1][3];
        const float previousZ = m_previousTransform_o2w.matrix[2][3];
        const float deltaX = o2w.matrix[0][3] - previousX;
        const float deltaY = o2w.matrix[1][3] - previousY;
        const float deltaZ = o2w.matrix[2][3] - previousZ;
        const float fraction = ParticleMath::randomUnit();
        const float y = deltaY * fraction;
        const float z = deltaZ * fraction;
        particle.m_position.x = deltaX * fraction + previousX;
        particle.m_position.y = y + previousY;
        particle.m_position.z = z + previousZ;
    }

    if (desc.m_emitterEmitDirection == ParticleEmitterDescription::ED_omni)
    {
        const Vector p = desc.m_emitterShape->getValue();
        const float ox = p.x * shapeSize + p.x * distance;
        const float oy = p.y * shapeSize + p.y * distance;
        const float oz = p.z * shapeSize + p.z * distance;
        if (desc.m_localSpaceParticles)
        {
            particle.m_position = Vector(ox, oy, oz);
            particle.m_velocity = p;
        }
        else
        {
            // x87 trees of the original (the sums are NOT in row order)
            const Transform &t = m_object->getTransform_o2w();
            const float zRow = ox * t.matrix[2][0] + oz * t.matrix[2][2] + oy * t.matrix[2][1];
            particle.m_position.x = oz * t.matrix[0][2] + oy * t.matrix[0][1] + ox * t.matrix[0][0] + particle.m_position.x;
            particle.m_position.y = ox * t.matrix[1][0] + oz * t.matrix[1][2] + oy * t.matrix[1][1] + particle.m_position.y;
            particle.m_position.z = zRow + particle.m_position.z;
            const Transform &t2 = m_object->getTransform_o2w();
            particle.m_velocity.x = p.z * t2.matrix[0][2] + p.y * t2.matrix[0][1] + p.x * t2.matrix[0][0];
            particle.m_velocity.y = p.x * t2.matrix[1][0] + p.z * t2.matrix[1][2] + p.y * t2.matrix[1][1];
            particle.m_velocity.z = p.x * t2.matrix[2][0] + p.z * t2.matrix[2][2] + p.y * t2.matrix[2][1];
        }
    }
    else if (desc.m_emitterEmitDirection == ParticleEmitterDescription::ED_directional)
    {
        float spread = desc.m_emitterSpread.getValue(m_iterEmitterSpread, agePercent) * ParticleMath::kDegreesToRadians;
        if (ParticleMath::randEven())
            spread = -spread;
        const float angle = ParticleMath::randomRange(-3.1415927f, 3.1415927f);
        float dx, dy, dz;
        ParticleMath::directionFromSpread(spread, angle, dx, dy, dz);
        const float dirX = dx * distance;
        const float dirY = dy * distance;
        const float dirZ = dz * distance;
        const Vector p = desc.m_emitterShape->getValue();
        const float ox = shapeSize * p.x + dirX;
        const float oy = shapeSize * p.y + dirY;
        const float oz = shapeSize * p.z + dirZ;
        if (!desc.m_localSpaceParticles)
        {
            // x87 trees
            const Transform &t = m_object->getTransform_o2w();
            const float zRow = oz * t.matrix[2][2] + oy * t.matrix[2][1] + ox * t.matrix[2][0];
            particle.m_position.x = oz * t.matrix[0][2] + oy * t.matrix[0][1] + ox * t.matrix[0][0] + particle.m_position.x;
            particle.m_position.y = oz * t.matrix[1][2] + oy * t.matrix[1][1] + ox * t.matrix[1][0] + particle.m_position.y;
            particle.m_position.z = zRow + particle.m_position.z;
            const Transform &t2 = m_object->getTransform_o2w();
            particle.m_velocity.x = dz * t2.matrix[0][2] + dy * t2.matrix[0][1] + dx * t2.matrix[0][0];
            particle.m_velocity.y = dx * t2.matrix[1][0] + dz * t2.matrix[1][2] + dy * t2.matrix[1][1];
            particle.m_velocity.z = dx * t2.matrix[2][0] + dz * t2.matrix[2][2] + dy * t2.matrix[2][1];
        }
        else
        {
            particle.m_position = Vector(ox, oy, oz);
            particle.m_velocity = Vector(dx, dy, dz);
        }
    }

    const float speed = desc.m_particleEmitSpeed.getValue(m_iterParticleEmitSpeed, agePercent) * scale;
    particle.m_velocity.x = speed * particle.m_velocity.x;
    particle.m_velocity.y = speed * particle.m_velocity.y;
    particle.m_velocity.z = speed * particle.m_velocity.z;

    particle.m_lifeTime = desc.m_particleLifeTime.getValue(m_iterParticleLifeTime, agePercent);
    particle.m_age = 0.0f;
    particle.m_weight = desc.m_particleWeight.getValue(m_iterParticleWeight, agePercent) * scale;

    const ParticleDescription *const description = desc.m_particleDescription;
    particle.m_iterSpeedScale.reset(description->getSpeedScale().getIteratorBegin());
    particle.m_iterParticleRelativeRotationX.reset(description->getParticleRelativeRotationX().getIteratorBegin());
    particle.m_iterParticleRelativeRotationY.reset(description->getParticleRelativeRotationY().getIteratorBegin());
    particle.m_iterParticleRelativeRotationZ.reset(description->getParticleRelativeRotationZ().getIteratorBegin());

    if (desc.m_particleSnapToTerrainOnCreation && !desc.m_localSpaceParticles)
    {
        float height = 0.0f;
        Vector normal(0.0f, 0.0f, 0.0f);
        if (ParticleExternals::world().getTerrainHeight(particle.m_position, height, normal))
        {
            particle.m_position.y = height + desc.m_particleSnapToTerrainOnCreationHeight;
            if (desc.m_particleAlignToTerrainNormalOnCreation)
                particle.m_velocity = Vector(normal.x * speed, normal.y * speed, normal.z * speed);
        }
    }

    particle.m_positionPrevious = particle.m_position;
}

void ParticleEmitter::createSingleParticleQuad(const ParticleDescriptionQuad *particleDescriptionQuad, float deltaTime)
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;
    if (ParticleQuad::isParticlePoolFull(desc.m_usePriorityParticles))
        return;

    ParticleQuad *const quad = new ParticleQuad;
    m_particles->push_back(quad);

    quad->m_initialRotation = desc.m_particleRandomInitialRotation ? ParticleMath::randomUnit() : 1.0f;
    float direction = 1.0f;
    if (desc.m_particleDescription->isRandomRotationDirection())
        direction = ParticleMath::randomDirection();
    quad->m_initialRotation = direction * quad->m_initialRotation;

    quad->m_iterLength.reset(particleDescriptionQuad->getLength().getIteratorBegin());
    quad->m_iterWidth.reset(particleDescriptionQuad->getWidth().getIteratorBegin());
    quad->m_iterRotation.reset(particleDescriptionQuad->getRotation().getIteratorBegin());
    quad->m_iterColor.reset(desc.m_particleDescription->getColor().getIteratorBegin());
    quad->m_iterAlpha.reset(desc.m_particleDescription->getAlpha().getIteratorBegin());

    initializeSingleParticle(*quad);

    // up vector: the velocity, else the way the emitter moved, else the emitter's own up axis
    if (quad->m_velocity.x == 0.0f && quad->m_velocity.y == 0.0f && quad->m_velocity.z == 0.0f)
    {
        const Transform &o2w = m_object->getTransform_o2w();
        const float deltaX = o2w.matrix[0][3] - m_previousTransform_o2w.matrix[0][3];
        const float deltaY = o2w.matrix[1][3] - m_previousTransform_o2w.matrix[1][3];
        const float deltaZ = o2w.matrix[2][3] - m_previousTransform_o2w.matrix[2][3];
        if (deltaX == 0.0f && deltaY == 0.0f && deltaZ == 0.0f)
        {
            if (desc.m_localSpaceParticles)
                quad->m_upVector = Vector::unitY;
            else
            {
                const Transform &t = m_object->getTransform_o2w();
                quad->m_upVector = Vector(t.matrix[0][1], t.matrix[1][1], t.matrix[2][1]);
            }
        }
        else
            quad->m_upVector = Vector(deltaX, deltaY, deltaZ);
    }
    else
        quad->m_upVector = quad->m_velocity;
    quad->m_upVector.normalize();

    if (desc.m_particleOrientation == ParticleEmitterDescription::PO_orientWithVelocity)
    {
        const Object *const object = m_object.getPointer();
        if (!desc.m_localSpaceParticles)
        {
            const Transform &t = object->getTransform_o2w();
            const Vector j(t.matrix[0][1], t.matrix[1][1], t.matrix[2][1]);
            if (quad->m_upVector.x != j.x || quad->m_upVector.y != j.y || quad->m_upVector.z != j.z)
            {
                quad->m_sideVector = Vector(quad->m_upVector.y * j.z - quad->m_upVector.z * j.y,
                                            quad->m_upVector.z * j.x - quad->m_upVector.x * j.z,
                                            quad->m_upVector.x * j.y - quad->m_upVector.y * j.x);
            }
            else
            {
                const Transform &t2 = object->getTransform_o2w();
                quad->m_sideVector = Vector(t2.matrix[2][2] * quad->m_upVector.y - t2.matrix[1][2] * quad->m_upVector.z,
                                            t2.matrix[0][2] * quad->m_upVector.z - t2.matrix[2][2] * quad->m_upVector.x,
                                            t2.matrix[1][2] * quad->m_upVector.x - t2.matrix[0][2] * quad->m_upVector.y);
            }
        }
        else
        {
            const Transform &p = object->getTransform_o2p();
            float v0 = p.matrix[0][1], v1 = p.matrix[1][1], v2 = p.matrix[2][1];
            if (quad->m_upVector.x == v0 && quad->m_upVector.y == v1 && v2 == quad->m_upVector.z)
            {
                v0 = p.matrix[0][2];
                v1 = p.matrix[1][2];
                v2 = p.matrix[2][2];
            }
            quad->m_sideVector = Vector(v2 * quad->m_upVector.y - v1 * quad->m_upVector.z,
                                        v0 * quad->m_upVector.z - v2 * quad->m_upVector.x,
                                        v1 * quad->m_upVector.x - v0 * quad->m_upVector.y);
        }
        quad->m_sideVector.normalize();
    }

    updateSingleParticle(quad, deltaTime);
}

void ParticleEmitter::createSingleParticleMesh(const ParticleDescriptionMesh *particleDescriptionMesh, float deltaTime)
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;
    if (ParticleMesh::isParticlePoolFull())
        return;

    ParticleMesh *const mesh = new ParticleMesh;
    m_particles->push_back(mesh);

    mesh->m_object = new MemoryBlockManagedObject;
    MemoryBlockManagedObject *const object = mesh->m_object.getPointer();
    object->setAppearance(AppearanceTemplateList::createAppearance(particleDescriptionMesh->getMeshPath().getString()));
    ParticleExternals::addRenderNotifications(*object);

    if (!desc.m_localSpaceParticles)
    {
        SetupClientParticle::addNotifications(*object);
        if (ParticleExternals::world().hasTerrain())
        {
            object->setParentCell(m_object->getParentCell());
            object->addToWorld();
        }
    }
    else
        m_object->addChildObject_o(object);

    mesh->m_iterScale.reset(particleDescriptionMesh->m_scale.getIteratorBegin());
    mesh->m_iterRotationX.reset(particleDescriptionMesh->m_rotationX.getIteratorBegin());
    mesh->m_iterRotationY.reset(particleDescriptionMesh->m_rotationY.getIteratorBegin());
    mesh->m_iterRotationZ.reset(particleDescriptionMesh->m_rotationZ.getIteratorBegin());

    mesh->m_rotationInitial.x = desc.m_particleRandomInitialRotation ? ParticleMath::randomUnit() : 1.0f;
    mesh->m_rotationInitial.x = (desc.m_particleDescription->isRandomRotationDirection() ? ParticleMath::randomDirection() : 1.0f) * mesh->m_rotationInitial.x;
    mesh->m_rotationInitial.y = desc.m_particleRandomInitialRotation ? ParticleMath::randomUnit() : 1.0f;
    mesh->m_rotationInitial.y = (desc.m_particleDescription->isRandomRotationDirection() ? ParticleMath::randomDirection() : 1.0f) * mesh->m_rotationInitial.y;
    mesh->m_rotationInitial.z = desc.m_particleRandomInitialRotation ? ParticleMath::randomUnit() : 1.0f;
    mesh->m_rotationInitial.z = (desc.m_particleDescription->isRandomRotationDirection() ? ParticleMath::randomDirection() : 1.0f) * mesh->m_rotationInitial.z;

    initializeSingleParticle(*mesh);
    updateSingleParticle(mesh, deltaTime);
}

void ParticleEmitter::createParticleAttachment(Particle &particle, const std::string &attachmentPath, float deltaTime)
{
    const ParticleEmitterDescription &desc = *m_particleEmitterDescription;
    Object *const parentObject = desc.m_localSpaceParticles ? m_object.getPointer() : nullptr;

    ParticleAttachment *const attachment = new ParticleAttachment;
    particle.m_particleAttachment = attachment;

    ParticleExternals::addRenderNotifications(*attachment);

    if (!parentObject)
    {
        SetupClientParticle::addNotifications(*attachment);
        if (ParticleExternals::world().hasTerrain())
        {
            attachment->setParentCell(getParentParticleEffectAppearance().getOwner()->getParentCell());
            attachment->addToWorld();
            attachment->setPosition_w(particle.m_position);
        }
    }
    else
    {
        parentObject->addChildObject_o(attachment);
        attachment->setPosition_p(particle.m_position);
    }

    Appearance *const appearance = AppearanceTemplateList::createAppearance(attachmentPath.c_str());
    attachment->setAppearance(appearance);

    ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(appearance);
    if (effect)
    {
        effect->setParentParticleEffectAppearance(getParentParticleEffectAppearance());
        effect->alter(deltaTime);
    }
    else
    {
        // asSwooshAppearance + setReferenceObject: the swoosh follows the attachment
        if (SwooshAppearance *const swoosh = SwooshAppearance::asSwooshAppearance(appearance))
            swoosh->setReferenceObject(attachment);
    }
}
