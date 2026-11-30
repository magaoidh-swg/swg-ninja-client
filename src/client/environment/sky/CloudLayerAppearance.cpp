// CloudLayerAppearance.cpp -- see CloudLayerAppearance.h.
#include "CloudLayerAppearance.h"

#include "AlterResult.h"
#include "Colors.h"
#include "ConfigClientTerrain.h"
#include "FileName.h"
#include "Graphics.h"
#include "GraphicsOptionTags.h"
#include "IndexBuffers.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "ClientObjectServices.h"
#include "StaticShader.h"
#include "StaticShaderTemplate.h"
#include "StaticVertexBuffer.h"
#include "Tag.h"
#include "Transform.h"
#include "Vector.h"
#include "VertexBufferFormat.h"
#include "WeatherManager.h"

namespace
{
    const Tag TAG_MAIN = 0x4d41494e;                  // 'MAIN'
    const Tag TAG_DOT3 = 0x444f5433;                  // 'DOT3'
    bool s_enableCloudLightScaling = false;
    bool s_day = false;
}

// ---------------------------------------------------------------------------------------------------------------------------------
class CloudLayerAppearance::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    static VertexBufferFormat getVertexBufferFormat()
    {
        VertexBufferFormat format;
        format.setPosition();
        format.setNormal();
        format.setColor0();
        if (GraphicsOptionTags::get(TAG_DOT3))
        {
            format.setNumberOfTextureCoordinateSets(2);
            format.setTextureCoordinateSetDimension(0, 2);
            format.setTextureCoordinateSetDimension(1, 4);
        }
        else
        {
            format.setNumberOfTextureCoordinateSets(1);
            format.setTextureCoordinateSetDimension(0, 2);
        }
        return format;
    }

    LocalShaderPrimitive(const char *shaderTemplateName, float shaderSize, float velocity) :
        ShaderPrimitive(),
        m_vertexBuffer(getVertexBufferFormat(), getSubdivisions() * getSubdivisions()),
        m_indexBuffer((getSubdivisions() - 1) * (getSubdivisions() - 1) * 6),
        m_shader(nullptr),
        m_velocity(velocity),
        m_lastWindVelocity_w(0.0f, 0.0f, 0.0f)
    {
        {
            const FileName fileName(FileName::P_shader, shaderTemplateName);
            m_shader = ShaderTemplateList::fetchModifiableShader(fileName.getString());
        }

        const int subdivisions = getSubdivisions();
        const float distanceBetweenPoles = 50.0f;
        const float start = static_cast<float>(-subdivisions) * 25.0f;
        const float ooShaderSize = shaderSize != 0.0f ? 1.0f / shaderSize : 1.0f;
        const bool dot3 = GraphicsOptionTags::get(TAG_DOT3);

        m_vertexBuffer.lock();
        {
            VertexBufferReadWriteIterator v = m_vertexBuffer.begin();
            for (int z = 0; z < subdivisions; ++z)
            {
                const float z0 = static_cast<float>(z) * distanceBetweenPoles + start;
                for (int x = 0; x < subdivisions; ++x)
                {
                    const float x0 = static_cast<float>(x) * distanceBetweenPoles + start;
                    // VectorArgb(a = 1, r = 1, g = 1, b = border ? 0 : 1)
                    const bool border = (x == 0 || x == subdivisions - 1 || z == 0 || z == subdivisions - 1);
                    const VectorArgb color(1.0f, 1.0f, 1.0f, border ? 0.0f : 1.0f);
                    v.setPosition(x0, 10.0f, z0);
                    v.setNormal(Vector::unitY);
                    v.setColor0(PackedArgb(color));
                    v.setTextureCoordinates(0, x0 * ooShaderSize, z0 * ooShaderSize);
                    if (dot3)
                        v.setTextureCoordinates(1, 1.0f, 0.0f, 0.0f, 1.0f);
                    ++v;
                }
            }
        }
        m_vertexBuffer.unlock();

        m_indexBuffer.lock();
        {
            Index *index = m_indexBuffer.begin();
            static const int selection[6] = { 0, 2, 1, 0, 3, 2 };
            for (int z = 0; z < subdivisions - 1; ++z)
                for (int x = 0; x < subdivisions - 1; ++x)
                {
                    const int vertices[4] = { (z + 1) * subdivisions + x, (z + 1) * subdivisions + x + 1, z * subdivisions + x + 1, z * subdivisions + x };
                    for (int j = 0; j < 6; ++j, ++index)
                        *index = static_cast<Index>(vertices[selection[j]]);
                }
        }
        m_indexBuffer.unlock();

        setAlpha(0.0f);
    }

    virtual ~LocalShaderPrimitive()
    {
        m_shader->release();
        m_shader = nullptr;
    }

    virtual float alter(float time)
    {
        StaticShader *const staticShader = m_shader->getStaticShader();
        staticShader->setObeysLightScale(s_enableCloudLightScaling);
        const Vector wind = WeatherManager::getScaledWindVelocity_w();
        if ((wind.x != m_lastWindVelocity_w.x || wind.y != m_lastWindVelocity_w.y || wind.z != m_lastWindVelocity_w.z) && staticShader->hasTextureScroll(TAG_MAIN))
        {
            m_lastWindVelocity_w = WeatherManager::getScaledWindVelocity_w();
            // (z * z + y * y) + x * x: the association order
            const float magnitude = std::sqrt((m_lastWindVelocity_w.z * m_lastWindVelocity_w.z + m_lastWindVelocity_w.y * m_lastWindVelocity_w.y) +
                                              m_lastWindVelocity_w.x * m_lastWindVelocity_w.x);
            if (Vector::NORMALIZE_THRESHOLD < magnitude)
            {
                // the wind is negated: the layer is seen from below
                Vector normalized(-m_lastWindVelocity_w.x, -m_lastWindVelocity_w.y, -m_lastWindVelocity_w.z);
                normalized.normalize();
                StaticShaderTemplate::TextureScroll scroll;
                scroll.u1 = normalized.x * m_velocity;
                scroll.v1 = normalized.z * m_velocity;
                scroll.u2 = 0.0f;
                scroll.v2 = 0.0f;
                staticShader->setTextureScroll(TAG_MAIN, scroll);
            }
        }
        return m_shader->alter(time);
    }

    virtual const StaticShader &prepareToView() const { return m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return 0.0f; }
    virtual int getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

    virtual void prepareToDraw() const
    {
        Transform transform;
        transform.setPosition_p(ShaderPrimitiveSorter::getCurrentCameraPosition());
        Graphics::setObjectToWorldTransformAndScale(transform, Vector::xyz111);
        Graphics::setVertexBuffer(m_vertexBuffer);
        Graphics::setIndexBuffer(m_indexBuffer);
    }

    virtual void draw() const { Graphics::drawIndexedTriangleList(); }

    // texture factor 'MAIN' = (alpha * 255) << 24 | (day ? white : gray)
    void setAlpha(float alpha)
    {
        const PackedArgb &base = s_day ? PackedArgb::solidWhite : PackedArgb::solidGray;
        const uint32_t factor = (static_cast<uint32_t>(static_cast<uint8_t>(static_cast<int>(alpha * 255.0f))) << 24) | (base.getArgb() & 0xffffff);
        StaticShader *const staticShader = m_shader->getStaticShader();
        if (staticShader->hasTextureFactor(TAG_MAIN))
            staticShader->setTextureFactor(TAG_MAIN, factor);
    }

private:
    StaticVertexBuffer m_vertexBuffer;        // +4
    StaticIndexBuffer  m_indexBuffer;         // +0x28
    Shader            *m_shader;              // +0x40
    const float        m_velocity;            // +0x44
    Vector             m_lastWindVelocity_w;  // +0x48

    LocalShaderPrimitive();
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
void CloudLayerAppearance::setDay(bool day) { s_day = day; }
bool CloudLayerAppearance::getDay() { return s_day; }
void CloudLayerAppearance::setEnableCloudLightScaling(bool value) { s_enableCloudLightScaling = value; }
int CloudLayerAppearance::getSubdivisions() { return 10; }

CloudLayerAppearance::CloudLayerAppearance(const char *shaderTemplateName, float shaderSize, float velocity) :
    Appearance(nullptr),
    m_localShaderPrimitive(new LocalShaderPrimitive(shaderTemplateName, shaderSize, velocity)),
    m_dpvsObject(nullptr)
{
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
}

CloudLayerAppearance::~CloudLayerAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

DPVS::Object *CloudLayerAppearance::getDpvsObject() const { return m_dpvsObject; }

void CloudLayerAppearance::render() const
{
    if (!ConfigClientTerrain::getDisableClouds())
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
}

float CloudLayerAppearance::alter(float elapsedTime) { return m_localShaderPrimitive->alter(elapsedTime); }

void CloudLayerAppearance::setAlpha(bool, float, bool, float alphaAlpha) { m_localShaderPrimitive->setAlpha(alphaAlpha); }

const ShaderPrimitive *CloudLayerAppearance::getShaderPrimitive() const { return m_localShaderPrimitive; }
