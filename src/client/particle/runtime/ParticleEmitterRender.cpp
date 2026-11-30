// ParticleEmitterRender.cpp -- the draw half of the emitter: ParticleEmitter::LocalShaderPrimitive, ParticleEmitter::draw
// and drawParticlesQuad.  See ParticleEmitter.h.
//
// Every floating point expression follows the x87 instruction stream of (association order, the position of the stores), see ParticleMath.h: plain float
// arithmetic in the same order is bit exact with the retail 24 bit precision control.
#include "ParticleEmitter.h"

#include "AlterResult.h"
#include "Colors.h"
#include "Graphics.h"
#include "Particle.h"
#include "ParticleDescriptionQuad.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEmitterDescription.h"
#include "ParticleExternals.h"
#include "ParticleManager.h"
#include "ParticleQuad.h"
#include "ParticleTexture.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "Transform.h"
#include "VertexBufferFormat.h"

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ParticleEmitter::LocalShaderPrimitive

// position | color0 | one texture set of two coordinates
VertexBufferFormat ParticleEmitter::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setFlags(0x1109);
    return format;
}

ParticleEmitter::LocalShaderPrimitive::LocalShaderPrimitive(const ParticleEmitter &particleEmitter) :
    ShaderPrimitive(),
    m_particleEmitter(particleEmitter),
    m_vertexBuffer(getVertexBufferFormat()),
    m_camera(nullptr),
    m_object(nullptr),
    m_shader(nullptr),
    m_depthSquaredSortKey(0.0f)
{
    const ParticleDescription *const particleDescription = particleEmitter.m_particleEmitterDescription->m_particleDescription;
    if (particleDescription->getParticleType() == ParticleDescription::PT_quad)
    {
        const ParticleDescriptionQuad *const quad = static_cast<const ParticleDescriptionQuad *>(particleDescription);
        const ParticleTexture &texture = quad->getParticleTexture();
        if (texture.isTextureVisible() && !texture.getShaderPath().isEmpty())
            m_shader = ShaderTemplateList::fetchShader(texture.getShaderPath().getString());
    }
}

ParticleEmitter::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    if (m_shader)
        m_shader->release();
    m_camera = nullptr;
    m_object = nullptr;
    m_shader = nullptr;
}

// the cull value of AlterResult (3.4e38) without a shader
float ParticleEmitter::LocalShaderPrimitive::alter(float time)
{
    if (m_shader)
        return m_shader->alter(time);
    return AlterResult::cms_kill;
}

const StaticShader &ParticleEmitter::LocalShaderPrimitive::prepareToView() const
{
    if (m_shader && ParticleManager::isTexturingEnabled())
        return m_shader->prepareToView();
    return ShaderTemplateList::get3dVertexColorACStaticShader();
}

const Vector ParticleEmitter::LocalShaderPrimitive::getPosition_w() const
{
    if (!m_object)
        return Vector::zero;
    const Transform &transform = m_object->getTransform_o2w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float ParticleEmitter::LocalShaderPrimitive::getDepthSquaredSortKey() const { return m_depthSquaredSortKey; }

int ParticleEmitter::LocalShaderPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

// the vertex buffer is filled by the emitter right before it is drawn
void ParticleEmitter::LocalShaderPrimitive::prepareToDraw() const { m_particleEmitter.draw(); }

void ParticleEmitter::LocalShaderPrimitive::draw() const
{
    if (m_particleEmitter.hasAliveParticles())
    {
        ParticleManager::noteEmitterPrimitiveDrawn();
        ParticleManager::noteParticlesDrawn(m_particleEmitter.getParticleCount());
        if (ParticleManager::isSkipDrawForTesting())
            return;
        Graphics::setCullMode(GCM_none);
        Graphics::drawTriangleList();
        Graphics::setCullMode(GCM_counterClockwise);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ParticleEmitter

void ParticleEmitter::draw() const
{
    if (m_particleEmitterDescription->m_particleDescription->getParticleType() == ParticleDescription::PT_quad)
        drawParticlesQuad(static_cast<const ParticleDescriptionQuad *>(m_particleEmitterDescription->m_particleDescription));
}

void ParticleEmitter::drawParticlesQuad(const ParticleDescriptionQuad *particleDescriptionQuad) const
{
    if (!m_object.getPointer())
        return;

    sortParticles();

    // the terrain fog colour (1, 1, 1 without a terrain)
    float fogColorRed = 1.0f;
    float fogColorGreen = 1.0f;
    float fogColorBlue = 1.0f;
    {
        const ParticleWorld &world = ParticleExternals::world();
        PackedRgb fogColor;
        if (world.getFogColor(fogColor))                                                            // TerrainObject::getInstance / getFogColor
        {
            const float oneOver255 = 0.003921569f;
            fogColorRed = static_cast<float>(fogColor.r) * oneOver255;
            fogColorGreen = static_cast<float>(fogColor.g) * oneOver255;
            fogColorBlue = static_cast<float>(fogColor.b) * oneOver255;
        }
    }

    const float effectScale = getParentParticleEffectAppearance().getScale_w();

    LocalShaderPrimitive *const primitive = m_localShaderPrimitive;
    primitive->m_vertexBuffer.lock(getParticleCount() * 6);
    {
        VertexBufferWriteIterator v = primitive->m_vertexBuffer.begin();
        const VectorArgb &colorModifier = getParentParticleEffectAppearance().getColorModifier();
        const VectorArgb &globalColorModifier = ParticleEffectAppearance::getGlobalColorModifier();
        const ParticleDescription *const particleDescription = particleDescriptionQuad;

        for (Particles::const_iterator it = m_particles->begin(); it != m_particles->end(); ++it)
        {
            ParticleQuad *const particle = static_cast<ParticleQuad *>(*it);
            const float particleAgePercent = particle->m_agePercent;

            float alpha = particleDescription->getAlpha().getValue(particle->m_iterAlpha, particleAgePercent);

            float red = 1.0f;
            float green = 1.0f;
            float blue = 1.0f;
            const ColorRamp::SampleType sampleType = particleDescription->getColor().getSampleType();
            if (sampleType == ColorRamp::ST_all)
                particleDescription->getColor().getColorAtPercent(particleAgePercent, red, green, blue);
            else if (sampleType == ColorRamp::ST_single)
                particleDescription->getColor().getColorAtPercent(particle->m_iterColor.m_randomSamplePercent, red, green, blue);

            // the code driven colour modifiers
            red = (colorModifier.r * globalColorModifier.r) * red;
            green = (colorModifier.g * globalColorModifier.g) * green;
            blue = (colorModifier.b * globalColorModifier.b) * blue;
            alpha = (globalColorModifier.a * colorModifier.a) * alpha;

            const float timeOfDayColorPercent = m_particleEmitterDescription->m_particleTimeOfDayColorPercent;   // +0x214
            if (0.0f < timeOfDayColorPercent)
            {
                red = (fogColorRed - red) * timeOfDayColorPercent + red;
                green = (fogColorGreen - green) * timeOfDayColorPercent + green;
                blue = (fogColorBlue - blue) * timeOfDayColorPercent + blue;
            }

            const PackedArgb color(VectorArgb(alpha, red, green, blue));

            const float particleLength = particleDescriptionQuad->getLength().getValue(particle->m_iterLength, particleAgePercent) * effectScale;
            float particleWidth;
            if (particleDescriptionQuad->isLengthAndWidthLinked())
                particleWidth = particleLength;
            else
                particleWidth = particleDescriptionQuad->getWidth().getValue(particle->m_iterWidth, particleAgePercent) * effectScale;

            Vector upVector(0.0f, 0.0f, 0.0f);
            Vector sideVector(0.0f, 0.0f, 0.0f);
            calculateRenderOrientationVectors(particleDescriptionQuad, *particle, upVector, sideVector, m_object->getTransform_o2w());

            float au = 0.0f, av = 0.0f, bu = 0.0f, bv = 0.0f, cu = 0.0f, cv = 0.0f, du = 0.0f, dv = 0.0f;
            particleDescriptionQuad->getParticleTexture().getUVs(particleAgePercent, particle->m_age, au, av, bu, bv, cu, cv, du, dv);

            float px;
            float py;
            float pz;
            if (m_particleEmitterDescription->m_localSpaceParticles)                                 // +0x1e4
            {
                const Transform &o2w = m_object->getTransform_o2w();
                const Vector &position = particle->m_position;
                pz = ((o2w.matrix[2][1] * position.y + o2w.matrix[2][0] * position.x) + o2w.matrix[2][2] * position.z) + o2w.matrix[2][3];
                py = ((o2w.matrix[1][1] * position.y + o2w.matrix[1][0] * position.x) + o2w.matrix[1][2] * position.z) + o2w.matrix[1][3];
                px = ((o2w.matrix[0][1] * position.y + o2w.matrix[0][2] * position.z) + position.x * o2w.matrix[0][0]) + o2w.matrix[0][3];
            }
            else
            {
                px = particle->m_position.x;
                py = particle->m_position.y;
                pz = particle->m_position.z;
            }

            upVector.x = upVector.x * particleLength;
            upVector.y = upVector.y * particleLength;
            upVector.z = upVector.z * particleLength;
            sideVector.x = sideVector.x * particleWidth;
            sideVector.y = sideVector.y * particleWidth;
            sideVector.z = sideVector.z * particleWidth;

            // a = p - up + side, b = p + up + side, c = p + up - side, d = p - up - side
            const float pmx = px - upVector.x;
            const float pmy = py - upVector.y;
            const float pmz = pz - upVector.z;
            const float ppx = px + upVector.x;
            const float ppy = py + upVector.y;
            const float ppz = pz + upVector.z;
            const float ax = pmx + sideVector.x, ay = sideVector.y + pmy, az = sideVector.z + pmz;
            const float bx = ppx + sideVector.x, by = sideVector.y + ppy, bz = sideVector.z + ppz;
            const float cx = ppx - sideVector.x, cy = ppy - sideVector.y, cz = ppz - sideVector.z;
            const float dx = pmx - sideVector.x, dy = pmy - sideVector.y, dz = pmz - sideVector.z;

            v.setPosition(ax, ay, az);
            v.setColor0(color);
            v.setTextureCoordinates(0, au, av);
            ++v;
            v.setPosition(cx, cy, cz);
            v.setColor0(color);
            v.setTextureCoordinates(0, cu, cv);
            ++v;
            v.setPosition(bx, by, bz);
            v.setColor0(color);
            v.setTextureCoordinates(0, bu, bv);
            ++v;
            v.setPosition(ax, ay, az);
            v.setColor0(color);
            v.setTextureCoordinates(0, au, av);
            ++v;
            v.setPosition(dx, dy, dz);
            v.setColor0(color);
            v.setTextureCoordinates(0, du, dv);
            ++v;
            v.setPosition(cx, cy, cz);
            v.setColor0(color);
            v.setTextureCoordinates(0, cu, cv);
            ++v;
        }
    }
    primitive->m_vertexBuffer.unlock();

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    Graphics::setVertexBuffer(primitive->m_vertexBuffer);
}
