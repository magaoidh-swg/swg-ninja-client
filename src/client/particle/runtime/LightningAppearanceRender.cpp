// LightningAppearanceRender.cpp -- the render half of the lightning appearance: LightningAppearance::LocalShaderPrimitive
// and the vertex fill LightningAppearance::renderGeometry.  See LightningAppearance.h.
//
// Every floating point expression follows the x87 instruction stream of (association order, the position of the stores): plain float arithmetic in the
// same order is bit exact with the retail 24 bit precision control (see ParticleMath.h).
//   * the squared length is (x * x + z * z) + y * y,
//   * LocalShaderPrimitive::draw draws the quad list unconditionally (the active bolt test is only in prepareToDraw / renderGeometry).
#include "LightningAppearance.h"

#include "AlterResult.h"
#include "Camera.h"
#include "Colors.h"
#include "Graphics.h"
#include "LightningAppearanceTemplate.h"
#include "LightningBolt.h"
#include "Object.h"
#include "ParticleManager.h"
#include "ParticleTexture.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "Transform.h"
#include "VertexBufferFormat.h"

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// LightningAppearance::LocalShaderPrimitive

// position | color0 | one texture set of two coordinates
VertexBufferFormat LightningAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setFlags(0x1109);
    return format;
}

LightningAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const LightningAppearance &lightningAppearance) :
    ShaderPrimitive(),
    m_lightningAppearance(lightningAppearance),
    m_vertexBuffer(getVertexBufferFormat()),
    m_camera(nullptr),
    m_object(nullptr),
    m_shader(nullptr),
    m_depthSquaredSortKey(0.0f)
{
    const ParticleTexture &texture = m_lightningAppearance.m_lightningAppearanceTemplate->getParticleTexture();
    if (texture.isTextureVisible() && !texture.getShaderPath().isEmpty())
        m_shader = ShaderTemplateList::fetchShader(texture.getShaderPath().getString());
}

LightningAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    if (m_shader)
        m_shader->release();
    m_camera = nullptr;
    m_object = nullptr;
    m_shader = nullptr;
}

float LightningAppearance::LocalShaderPrimitive::alter(float time)
{
    if (m_shader)
        return m_shader->alter(time);
    return AlterResult::cms_kill;
}

const StaticShader &LightningAppearance::LocalShaderPrimitive::prepareToView() const
{
    if (m_shader && ParticleManager::isTexturingEnabled())
        return m_shader->prepareToView();
    return ShaderTemplateList::get3dVertexColorACStaticShader();
}

const Vector LightningAppearance::LocalShaderPrimitive::getPosition_w() const
{
    if (!m_object)
        return Vector::zero;
    const Transform &transform = m_object->getTransform_o2w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float LightningAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const { return m_depthSquaredSortKey; }

int LightningAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

// the vertex buffer is filled by the appearance right before it is drawn
void LightningAppearance::LocalShaderPrimitive::prepareToDraw() const { m_lightningAppearance.renderGeometry(); }

// a jump to Graphics::drawQuadList
void LightningAppearance::LocalShaderPrimitive::draw() const { Graphics::drawQuadList(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// LightningAppearance

void LightningAppearance::renderGeometry() const
{
    int boltCount = 0;
    for (int index = 0; index < 5; ++index)
        if (m_bolts[index].m_active)
            ++boltCount;
    if (boltCount == 0)
        return;

    const Vector &scale = getScale();                                                               // slot 19
    const float largeStretch = m_lightningAppearanceTemplate->getLargeBoltShaderStretchDistance() * scale.x;
    const float largeStretchDistanceSquared = largeStretch * largeStretch;
    const float smallStretch = m_lightningAppearanceTemplate->getSmallBoltShaderStretchDistance() * scale.x;
    const float smallStretchDistanceSquared = smallStretch * smallStretch;

    LocalShaderPrimitive *const primitive = m_localShaderPrimitive;
    const int pointCount = LightningBolt::getNumberOfPoints();
    primitive->m_vertexBuffer.lock((pointCount - 1) * boltCount * 4);
    {
        VertexBufferWriteIterator v = primitive->m_vertexBuffer.begin();

        const Camera *const camera = primitive->m_camera;
        Vector cameraPosition = Vector::zero;
        if (camera)
        {
            const Transform &cameraTransform = static_cast<const Object *>(camera)->getTransform_o2w();
            cameraPosition = Vector(cameraTransform.matrix[0][3], cameraTransform.matrix[1][3], cameraTransform.matrix[2][3]);
        }

        for (int boltIndex = 0; boltIndex < 5; ++boltIndex)
        {
            const Bolt &bolt = m_bolts[boltIndex];
            if (!bolt.m_active)
                continue;

            float thickness;
            float scrollPosition;
            float stretchDistance;
            if (bolt.m_large)
            {
                thickness = (m_lightningAppearanceTemplate->getLargeBoltThickness() * scale.x) * 0.5f;
                scrollPosition = m_scrollU;
                stretchDistance = largeStretchDistanceSquared;
            }
            else
            {
                thickness = (m_lightningAppearanceTemplate->getSmallBoltThickness() * scale.x) * 0.5f;
                scrollPosition = m_scrollV;
                stretchDistance = smallStretchDistanceSquared;
            }
            if (thickness <= 0.01f)
                thickness = 0.01f;

            // the colour: template colour and alpha, then the appearance's and the global modifier
            const VectorArgb &boltColor = bolt.m_large ? m_lightningAppearanceTemplate->getLargeBoltColor() : m_lightningAppearanceTemplate->getSmallBoltColor();
            float alpha = bolt.m_large ? m_lightningAppearanceTemplate->getLargeBoltAlpha() : m_lightningAppearanceTemplate->getSmallBoltAlpha();
            float red = alpha * boltColor.r;
            float green = alpha * boltColor.g;
            float blue = alpha * boltColor.b;
            const VectorArgb &globalModifier = getGlobalColorModifier();
            alpha = (globalModifier.a * m_colorModifier.a) * alpha;
            red = (globalModifier.r * m_colorModifier.r) * red;
            green = (globalModifier.g * m_colorModifier.g) * green;
            blue = (globalModifier.b * m_colorModifier.b) * blue;
            const PackedArgb color(VectorArgb(alpha, red, green, blue));

            Vector a(0.0f, 0.0f, 0.0f);
            Vector d(0.0f, 0.0f, 0.0f);
            Vector currentBankVector(0.0f, 0.0f, 0.0f);
            Vector vPrevious(0.0f, 0.0f, 0.0f);
            Vector vCurrent(bolt.m_offsets[0].x + bolt.m_curve[0].x, bolt.m_offsets[0].y + bolt.m_curve[0].y, bolt.m_offsets[0].z + bolt.m_curve[0].z);
            Vector vNext(bolt.m_offsets[1].x + bolt.m_curve[1].x, bolt.m_offsets[1].y + bolt.m_curve[1].y, bolt.m_offsets[1].z + bolt.m_curve[1].z);
            float drawDistanceTotalSquared = 0.0f;
            int currentTextureFrame = bolt.m_frame;
            float au = 0.0f, av = 0.0f, bu = 0.0f, bv = 0.0f, cu = 0.0f, cv = 0.0f, du = 0.0f, dv = 0.0f;
            float floatingAv = 0.0f;
            float floatingBv = 0.0f;

            for (int positionIndex = 1; positionIndex < pointCount; ++positionIndex)
            {
                vPrevious = vCurrent;
                vCurrent = vNext;

                if (positionIndex < pointCount - 1)
                    vNext = Vector(bolt.m_offsets[positionIndex + 1].x + bolt.m_curve[positionIndex + 1].x,
                                   bolt.m_offsets[positionIndex + 1].y + bolt.m_curve[positionIndex + 1].y,
                                   bolt.m_offsets[positionIndex + 1].z + bolt.m_curve[positionIndex + 1].z);
                else
                    vNext = vCurrent;

                Vector nextBankVector(0.0f, 0.0f, 0.0f);
                if (positionIndex < pointCount - 1)
                {
                    const Vector nextDirectionToCamera(cameraPosition.x - vNext.x, cameraPosition.y - vNext.y, cameraPosition.z - vNext.z);
                    const Vector nextMinusCurrent(vNext.x - vCurrent.x, vNext.y - vCurrent.y, vNext.z - vCurrent.z);
                    nextBankVector = nextMinusCurrent.cross(nextDirectionToCamera);
                    nextBankVector.approximateNormalize();
                }
                else
                    nextBankVector = currentBankVector;

                const Vector e(vCurrent.x + nextBankVector.x * thickness, vCurrent.y + nextBankVector.y * thickness, vCurrent.z + nextBankVector.z * thickness);
                const Vector f(vCurrent.x - nextBankVector.x * thickness, vCurrent.y - nextBankVector.y * thickness, vCurrent.z - nextBankVector.z * thickness);

                if (positionIndex == 1)
                {
                    const Vector currentDirectionToCamera(cameraPosition.x - vCurrent.x, cameraPosition.y - vCurrent.y, cameraPosition.z - vCurrent.z);
                    const Vector currentMinusPrevious(vCurrent.x - vPrevious.x, vCurrent.y - vPrevious.y, vCurrent.z - vPrevious.z);
                    currentBankVector = currentMinusPrevious.cross(currentDirectionToCamera);
                    currentBankVector.approximateNormalize();

                    a = Vector(vPrevious.x + currentBankVector.x * thickness, vPrevious.y + currentBankVector.y * thickness, vPrevious.z + currentBankVector.z * thickness);
                    d = Vector(vPrevious.x - currentBankVector.x * thickness, vPrevious.y - currentBankVector.y * thickness, vPrevious.z - currentBankVector.z * thickness);
                }

                Vector b(vCurrent.x + currentBankVector.x * thickness, vCurrent.y + currentBankVector.y * thickness, vCurrent.z + currentBankVector.z * thickness);
                Vector c(vCurrent.x - currentBankVector.x * thickness, vCurrent.y - currentBankVector.y * thickness, vCurrent.z - currentBankVector.z * thickness);

                const Vector halfB((e.x - b.x) * 0.5f, (e.y - b.y) * 0.5f, (e.z - b.z) * 0.5f);
                b = Vector(halfB.x + b.x, halfB.y + b.y, halfB.z + b.z);
                const Vector halfC((f.x - c.x) * 0.5f, (f.y - c.y) * 0.5f, (f.z - c.z) * 0.5f);
                c = Vector(halfC.x + c.x, halfC.y + c.y, halfC.z + c.z);

                // new texture coordinates only when the current frame is used up
                if (floatingAv == bv)
                {
                    m_lightningAppearanceTemplate->getParticleTexture().getFrameUVs(currentTextureFrame, au, av, bu, bv, cu, cv, du, dv);
                    floatingAv = av;
                }

                const float dx = vPrevious.x - vCurrent.x;
                const float dy = vPrevious.y - vCurrent.y;
                const float dz = vPrevious.z - vCurrent.z;
                const float currentDistanceSquared = (dx * dx + dz * dz) + dy * dy;
                drawDistanceTotalSquared = drawDistanceTotalSquared + currentDistanceSquared;

                if (drawDistanceTotalSquared > stretchDistance || (stretchDistance - drawDistanceTotalSquared) < currentDistanceSquared * 0.5f)
                {
                    floatingBv = bv;
                    drawDistanceTotalSquared = 0.0f;
                    ++currentTextureFrame;
                    if (currentTextureFrame > m_lightningAppearanceTemplate->getParticleTexture().getFrameEnd())
                        currentTextureFrame = m_lightningAppearanceTemplate->getParticleTexture().getFrameStart();
                }
                else
                {
                    const float value = av - (av - bv) * (drawDistanceTotalSquared / stretchDistance);
                    if (value < 0.0f)
                        floatingBv = 0.0f;
                    else if (value > 1.0f)
                        floatingBv = 1.0f;
                    else
                        floatingBv = value;
                }

                // clockwise: b - c / | | / a - d
                const float vA = floatingAv + scrollPosition;
                const float vB = floatingBv + scrollPosition;

                v.setPosition(a);
                v.setColor0(color);
                v.setTextureCoordinates(0, du, vA);
                ++v;

                v.setPosition(b);
                v.setColor0(color);
                v.setTextureCoordinates(0, cu, vB);
                ++v;

                v.setPosition(c);
                v.setColor0(color);
                v.setTextureCoordinates(0, bu, vB);
                ++v;

                v.setPosition(d);
                v.setColor0(color);
                v.setTextureCoordinates(0, au, vA);
                ++v;

                a = b;
                d = c;
                currentBankVector = nextBankVector;
                floatingAv = floatingBv;
            }
        }
    }
    primitive->m_vertexBuffer.unlock();

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    Graphics::setVertexBuffer(primitive->m_vertexBuffer);
}
