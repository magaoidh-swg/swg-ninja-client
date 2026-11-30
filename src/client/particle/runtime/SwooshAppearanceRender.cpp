// SwooshAppearanceRender.cpp -- the render half of the swoosh appearance: SwooshAppearance::LocalShaderPrimitive, the quad
// spline fill SwooshAppearance::renderGeometry and getTaperGeometry.  See SwooshAppearance.h.
//
// Every floating point expression follows the x87 instruction stream (association order, the position of the stores): plain float arithmetic in the same order is bit
// exact with the retail 24 bit precision control (see ParticleMath.h).
//   * the "middle" control point keeps only two slots (the previous and the current one), the other control points four,
//   * the texture frame is the member at +0x2e0, the within-epsilon test is (a - eps <= b) && (a + eps >= b),
//   * the taper modes use the repeated products of the vector delta (percent applied one multiplication at a time).
#include "SwooshAppearance.h"

#include "AlterResult.h"
#include "CatmullRomSpline.h"
#include "Camera.h"
#include "Colors.h"
#include "Graphics.h"
#include "MathCommon.h"
#include "Object.h"
#include "ParticleManager.h"
#include "ParticleTexture.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "Transform.h"
#include "VertexBufferFormat.h"

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwooshAppearance::LocalShaderPrimitive

// position | color0 | one texture set of two coordinates
VertexBufferFormat SwooshAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setFlags(0x1109);
    return format;
}

SwooshAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const SwooshAppearance &swooshAppearance) :
    ShaderPrimitive(),
    m_swooshAppearance(swooshAppearance),
    m_vertexBuffer(getVertexBufferFormat()),
    m_camera(nullptr),
    m_object(nullptr),
    m_shader(nullptr),
    m_depthSquaredSortKey(0.0f)
{
    const ParticleTexture &texture = m_swooshAppearance.m_swooshAppearanceTemplate->getParticleTexture();
    if (texture.isTextureVisible() && !texture.getShaderPath().isEmpty())
        m_shader = ShaderTemplateList::fetchShader(texture.getShaderPath().getString());
}

SwooshAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    if (m_shader)
        m_shader->release();
    m_camera = nullptr;
    m_object = nullptr;
    m_shader = nullptr;
}

float SwooshAppearance::LocalShaderPrimitive::alter(float time)
{
    if (m_shader)
        return m_shader->alter(time);
    return AlterResult::cms_kill;
}

const StaticShader &SwooshAppearance::LocalShaderPrimitive::prepareToView() const
{
    if (m_shader && ParticleManager::isTexturingEnabled())
        return m_shader->prepareToView();
    return ShaderTemplateList::get3dVertexColorACStaticShader();
}

const Vector SwooshAppearance::LocalShaderPrimitive::getPosition_w() const
{
    if (!m_object)
        return Vector::zero;
    const Transform &transform = m_object->getTransform_o2w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float SwooshAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const { return m_depthSquaredSortKey; }

int SwooshAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

// the vertex buffer is filled by the appearance right before it is drawn
void SwooshAppearance::LocalShaderPrimitive::prepareToDraw() const { m_swooshAppearance.renderGeometry(); }

// no culling for the quads, the previous mode afterwards
void SwooshAppearance::LocalShaderPrimitive::draw() const
{
    const GlCullMode cullMode = Graphics::getCullMode();
    Graphics::setCullMode(GCM_none);
    Graphics::drawQuadList();
    Graphics::setCullMode(cullMode);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwooshAppearance

// Mode 0 (and any value above 9 + 1) gives `bottom`; modes 1..3 scale the delta by a clamped multiple of the percent; modes 4..10 by the percent applied one
// multiplication at a time (1, 2, 4, 6, 8, 10 and 12 times).
void SwooshAppearance::getTaperGeometry(float percent, SwooshAppearanceTemplate::TaperGeometry taperGeometry, const Vector &top, const Vector &bottom, Vector &result)
{
    int multiplications = 0;
    switch (static_cast<unsigned>(taperGeometry))
    {
        case 1:
        case 2:
        case 3:
        {
            const float factor = (taperGeometry == SwooshAppearanceTemplate::TG_0) ? 4.0f : (taperGeometry == SwooshAppearanceTemplate::TG_1) ? 3.0f : 2.0f;
            const float scaled = (factor == 2.0f) ? percent + percent : percent * factor;
            percent = SharedMath::clamp(0.0f, scaled, 1.0f);
            multiplications = 1;
            break;
        }
        case 4:  multiplications = 1; break;
        case 5:  multiplications = 2; break;
        case 6:  multiplications = 4; break;
        case 7:  multiplications = 6; break;
        case 8:  multiplications = 8; break;
        case 9:  multiplications = 10; break;
        case 10: multiplications = 12; break;
        default:
            result = bottom;
            return;
    }

    float x = bottom.x - top.x;
    float y = bottom.y - top.y;
    float z = bottom.z - top.z;
    for (int i = 0; i < multiplications; ++i)
    {
        z = z * percent;
        y = y * percent;
        x = x * percent;
    }
    result = Vector(x + top.x, y + top.y, z + top.z);
}

void SwooshAppearance::renderGeometry() const
{
    const int splineSubQuads = m_swooshAppearanceTemplate->getSplineSubQuads();
    const unsigned validCount = m_validSampleCount;
    const int lockedVertexCount = static_cast<int>((validCount - 1) * static_cast<unsigned>(splineSubQuads)) * 4;
    if (validCount <= 1 || lockedVertexCount <= 0)
        return;

    LocalShaderPrimitive *const primitive = m_localShaderPrimitive;
    primitive->m_vertexBuffer.lock(lockedVertexCount);
    {
        VertexBufferWriteIterator v = primitive->m_vertexBuffer.begin();

        // the colour: template alpha and colour, the appearance's and the global modifier, clamped
        const VectorArgb &globalModifier = getGlobalColorModifier();
        const float initialAlpha = SharedMath::clamp(0.0f, (m_swooshAppearanceTemplate->getAlpha() * m_colorModifier.a) * globalModifier.a, 1.0f) * m_alpha;
        const VectorArgb &shaderColor = m_swooshAppearanceTemplate->getColor();
        const float red = SharedMath::clamp(0.0f, (m_colorModifier.r * shaderColor.r) * globalModifier.r, 1.0f);
        const float green = SharedMath::clamp(0.0f, (m_colorModifier.g * shaderColor.g) * globalModifier.g, 1.0f);
        const float blue = SharedMath::clamp(0.0f, (m_colorModifier.b * shaderColor.b) * globalModifier.b, 1.0f);

        int currentTextureFrame = m_textureFrame;
        float au = 0.0f, av = 0.0f, bu = 0.0f, bv = 0.0f, cu = 0.0f, cv = 0.0f, du = 0.0f, dv = 0.0f;
        float floatingAv = 0.0f;
        float floatingBv = 0.0f;
        float drawDistanceTotalSquared = 0.0f;

        Vector topA(0.0f, 0.0f, 0.0f), topB(0.0f, 0.0f, 0.0f), topC(0.0f, 0.0f, 0.0f), topD(0.0f, 0.0f, 0.0f);
        Vector bottomA(0.0f, 0.0f, 0.0f), bottomB(0.0f, 0.0f, 0.0f), bottomC(0.0f, 0.0f, 0.0f), bottomD(0.0f, 0.0f, 0.0f);
        Vector middleA(0.0f, 0.0f, 0.0f), middleD(0.0f, 0.0f, 0.0f);

        const float stretchDistance = m_swooshAppearanceTemplate->getShaderStretchDistance() * m_swooshAppearanceTemplate->getShaderStretchDistance();
        const SwooshAppearanceTemplate::FadeAlpha fadeAlpha = m_swooshAppearanceTemplate->getFadeAlpha();
        const SwooshAppearanceTemplate::TaperGeometry taperGeometry = m_swooshAppearanceTemplate->getTaperGeometry();
        const bool multiplyColorByAlpha = m_swooshAppearanceTemplate->isMultiplyColorByAlpha();
        const bool cameraFacing = isSinglePointMode();
        const float halfWidth = m_width * 0.5f;
        const float scroll = m_scroll;

        Vector cameraPosition = Vector::zero;
        if (primitive->m_camera)
        {
            const Transform &cameraTransform = static_cast<const Object *>(primitive->m_camera)->getTransform_o2w();
            cameraPosition = Vector(cameraTransform.matrix[0][3], cameraTransform.matrix[1][3], cameraTransform.matrix[2][3]);
        }

        const ParticleTexture &texture = m_swooshAppearanceTemplate->getParticleTexture();

        // newest to oldest sample
        int visualIndexCount = -1;
        for (unsigned logicalIndex = 0; logicalIndex <= m_sampleCount; ++logicalIndex)
        {
            const unsigned visualIndex = getSampleIndex(logicalIndex);
            Position &position = m_positions[visualIndex];
            if (!position.m_valid)
                continue;

            ++visualIndexCount;

            topA = topB;
            topB = topC;
            topC = topD;
            bottomA = bottomB;
            bottomB = bottomC;
            bottomC = bottomD;

            if (cameraFacing)
            {
                middleA = middleD;
                const unsigned nextIndex = position.m_next;
                middleD = position.m_middle;

                const Vector directionToCamera(cameraPosition.x - middleD.x, cameraPosition.y - middleD.y, cameraPosition.z - middleD.z);
                const Vector toNext(middleD.x - m_positions[nextIndex].m_middle.x, middleD.y - m_positions[nextIndex].m_middle.y, middleD.z - m_positions[nextIndex].m_middle.z);
                Vector bankVector = toNext.cross(directionToCamera);
                bankVector.approximateNormalize();

                const Vector &middle = position.m_middle;
                topD = Vector(bankVector.x * halfWidth + middle.x, bankVector.y * halfWidth + middle.y, bankVector.z * halfWidth + middle.z);
                const float negativeHalfWidth = -halfWidth;
                bottomD = Vector(bankVector.x * negativeHalfWidth + middle.x, bankVector.y * negativeHalfWidth + middle.y, bankVector.z * negativeHalfWidth + middle.z);

                position.m_top = topD;
                position.m_bottom = bottomD;
            }
            else
            {
                topD = position.m_top;
                bottomD = position.m_bottom;
            }

            if (visualIndexCount < 2)
                continue;
            else if (visualIndexCount == 2)
            {
                topA = topB;
                bottomA = bottomB;
            }
            else if (static_cast<unsigned>(visualIndexCount) >= validCount)
            {
                middleD = middleA;
                topD = topC;
                bottomD = bottomC;
            }

            const float vertexPercent = 1.0f - (static_cast<float>(visualIndexCount - 1) / static_cast<float>(validCount - 1));

            PackedArgb colorAB;
            {
                const float alpha = calculateFadeAlpha(initialAlpha, vertexPercent, fadeAlpha);
                if (multiplyColorByAlpha)
                    colorAB.setArgb(VectorArgb(alpha, alpha * red, alpha * green, alpha * blue));
                else
                    colorAB.setArgb(VectorArgb(alpha, red, green, blue));
            }

            Vector a;
            Vector b;
            getTaperGeometry(vertexPercent, taperGeometry, bottomB, topB, b);
            a = bottomB;

            Vector c(0.0f, 0.0f, 0.0f);
            Vector d(0.0f, 0.0f, 0.0f);
            for (int j = 1; j <= splineSubQuads; ++j)
            {
                c = b;
                d = a;
                const PackedArgb colorCD = colorAB;

                const float t = static_cast<float>(j) / static_cast<float>(splineSubQuads);
                const float vertexPercentDelta = 1.0f / static_cast<float>(validCount - 1);
                const float subPercent = vertexPercent - vertexPercentDelta * t;

                {
                    const float alpha = calculateFadeAlpha(initialAlpha, subPercent, fadeAlpha);
                    if (multiplyColorByAlpha)
                        colorAB.setArgb(VectorArgb(alpha, alpha * red, alpha * green, alpha * blue));
                    else
                        colorAB.setArgb(VectorArgb(alpha, red, green, blue));
                }

                CatmullRomSpline::getCatmullRomSplinePoint3d(topA, topB, topC, topD, t, b);
                CatmullRomSpline::getCatmullRomSplinePoint3d(bottomA, bottomB, bottomC, bottomD, t, a);
                getTaperGeometry(subPercent, taperGeometry, a, b, b);

                // new texture coordinates only when the current frame is used up
                if ((floatingAv - 0.0001f) <= av && (floatingAv + 0.0001f) >= av)
                {
                    texture.getFrameUVs(currentTextureFrame, au, av, bu, bv, cu, cv, du, dv);
                    floatingAv = bv;
                }

                const float currentDistanceSquared = Vector(b.x - c.x, b.y - c.y, b.z - c.z).approximateMagnitude();
                drawDistanceTotalSquared = drawDistanceTotalSquared + currentDistanceSquared;

                if (drawDistanceTotalSquared > stretchDistance || (stretchDistance - drawDistanceTotalSquared) < currentDistanceSquared * 0.5f)
                {
                    floatingBv = av;
                    drawDistanceTotalSquared = 0.0f;
                    ++currentTextureFrame;
                    if (currentTextureFrame > texture.getFrameEnd())
                        currentTextureFrame = texture.getFrameStart();
                }
                else
                    floatingBv = SharedMath::clamp(0.0f, (drawDistanceTotalSquared / stretchDistance) * (av - bv), 1.0f);

                // b - c / | | / a - d
                v.setPosition(a);
                v.setColor0(colorAB);
                v.setTextureCoordinates(0, cu, floatingBv + scroll);
                ++v;

                v.setPosition(b);
                v.setColor0(colorAB);
                v.setTextureCoordinates(0, bu, floatingBv + scroll);
                ++v;

                v.setPosition(c);
                v.setColor0(colorCD);
                v.setTextureCoordinates(0, au, floatingAv + scroll);
                ++v;

                v.setPosition(d);
                v.setColor0(colorCD);
                v.setTextureCoordinates(0, du, floatingAv + scroll);
                ++v;

                floatingAv = floatingBv;
            }
        }
    }
    primitive->m_vertexBuffer.unlock();

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    Graphics::setVertexBuffer(primitive->m_vertexBuffer);
}
