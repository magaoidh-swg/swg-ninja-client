// SkyBoxAppearance.cpp -- see SkyBoxAppearance.h.
#include "SkyBoxAppearance.h"

#include "ExitChain.h"
#include "Graphics.h"
#include "IndexBuffers.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "ClientObjectServices.h"
#include "StaticShader.h"
#include "StaticVertexBuffer.h"
#include "Tag.h"
#include "Texture.h"
#include "Transform.h"
#include "Vector.h"
#include "VertexBufferFormat.h"

#include <cstring>

namespace
{
    const Tag TAG_MAIN = 0x4d41494e;                  // 'MAIN'
    bool s_noRenderSkyBox = false;
}

// ---------------------------------------------------------------------------------------------------------------------------------
class SkyBoxAppearance::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    static VertexBufferFormat getVertexBufferFormat()                                 // the inline function builds 0x2101
    {
        VertexBufferFormat format;
        format.setPosition();
        format.setNumberOfTextureCoordinateSets(1);
        format.setTextureCoordinateSetDimension(0, 3);
        return format;
    }

    LocalShaderPrimitive(const SkyBoxAppearance &owner, const char *shaderTemplateName) :
        ShaderPrimitive(),
        m_owner(owner),
        m_shader(ShaderTemplateList::fetchModifiableShader(shaderTemplateName)),
        m_texture(nullptr),
        m_vertexBuffer(getVertexBufferFormat(), 8),
        m_indexBuffer(36)
    {
        init();
    }

    LocalShaderPrimitive(const SkyBoxAppearance &owner, const Texture *texture) :
        ShaderPrimitive(),
        m_owner(owner),
        m_shader(ShaderTemplateList::fetchModifiableShader("shader/skybox.sht")),
        m_texture(texture),
        m_vertexBuffer(getVertexBufferFormat(), 8),
        m_indexBuffer(36)
    {
        init();
        if (m_texture)
        {
            m_texture->fetch();
            m_shader->getStaticShader()->setTexture(TAG_MAIN, *texture);
        }
    }

    virtual ~LocalShaderPrimitive()
    {
        if (m_texture)
            m_texture->release();
        m_shader->release();
    }

    const char *getName() const { return m_texture ? m_texture->getName() : "null"; }

    virtual const StaticShader &prepareToView() const { return m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return 0.0f; }
    virtual int getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

    virtual void prepareToDraw() const
    {
        Transform transform = m_owner.getTransform_w();
        transform.setPosition_p(ShaderPrimitiveSorter::getCurrentCameraPosition());
        Graphics::setObjectToWorldTransformAndScale(transform, m_owner.getScale());
        Graphics::setVertexBuffer(m_vertexBuffer);
        Graphics::setIndexBuffer(m_indexBuffer);
    }

    virtual void draw() const { Graphics::drawIndexedTriangleList(); }

private:
    void init()
    {
        static const float vertices[8][3] = {
            { -1.0f,  1.0f,  1.0f }, {  1.0f,  1.0f,  1.0f }, {  1.0f,  1.0f, -1.0f }, { -1.0f,  1.0f, -1.0f },
            { -1.0f, -1.0f,  1.0f }, {  1.0f, -1.0f,  1.0f }, {  1.0f, -1.0f, -1.0f }, { -1.0f, -1.0f, -1.0f } };
        m_vertexBuffer.lock();
        {
            VertexBufferReadWriteIterator v = m_vertexBuffer.begin();
            for (int i = 0; i < 8; ++i, ++v)
            {
                v.setPosition(vertices[i][0], vertices[i][1], vertices[i][2]);
                v.setTextureCoordinates(0, vertices[i][0], vertices[i][1], vertices[i][2]);
            }
        }
        m_vertexBuffer.unlock();

        static const Index indices[36] = { 0, 2, 1,  0, 3, 2,  2, 5, 1,  2, 6, 5,  3, 6, 2,  3, 7, 6,  0, 7, 3,  0, 4, 7,  1, 4, 0,  1, 5, 4,  7, 5, 6,  7, 4, 5 };
        m_indexBuffer.lock();
        std::memcpy(m_indexBuffer.begin(), indices, sizeof(indices));
        m_indexBuffer.unlock();
    }

    const SkyBoxAppearance &m_owner;     // +4
    Shader                 *m_shader;    // +8
    const Texture          *m_texture;   // +0xc
    StaticVertexBuffer      m_vertexBuffer;   // +0x10
    StaticIndexBuffer       m_indexBuffer;    // +0x34

    LocalShaderPrimitive();
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
void SkyBoxAppearance::install()
{
    ExitChain::add(&SkyBoxAppearance::remove, "SkyBoxAppearanceNamespace::remove");
}

void SkyBoxAppearance::remove() {}

void SkyBoxAppearance::setNoRenderSkyBox(bool value) { s_noRenderSkyBox = value; }
bool SkyBoxAppearance::getNoRenderSkyBox() { return s_noRenderSkyBox; }

SkyBoxAppearance::SkyBoxAppearance(const char *shaderTemplateName, float alpha) :
    Appearance(nullptr),
    m_localShaderPrimitive(nullptr),
    m_dpvsObject(nullptr),
    m_alpha(alpha)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, shaderTemplateName);
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
}

SkyBoxAppearance::SkyBoxAppearance(const Texture *texture, float alpha) :
    Appearance(nullptr),
    m_localShaderPrimitive(nullptr),
    m_dpvsObject(nullptr),
    m_alpha(alpha)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, texture);
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
}

SkyBoxAppearance::~SkyBoxAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

const char *SkyBoxAppearance::getName() const { return m_localShaderPrimitive->getName(); }

const ShaderPrimitive *SkyBoxAppearance::getShaderPrimitive() const { return m_localShaderPrimitive; }

DPVS::Object *SkyBoxAppearance::getDpvsObject() const { return m_dpvsObject; }

void SkyBoxAppearance::setAlpha(bool, float, bool, float alphaAlpha) { m_alpha = alphaAlpha; }

void SkyBoxAppearance::render() const
{
    if (s_noRenderSkyBox)
        return;
    if (m_localShaderPrimitive && m_alpha > 0.0f)
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
}
