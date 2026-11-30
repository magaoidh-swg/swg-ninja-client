// GradientSkyAppearance.cpp -- see GradientSkyAppearance.h.
#include "GradientSkyAppearance.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "AlterResult.h"
#include "Colors.h"
#include "Graphics.h"
#include "IndexBuffers.h"
#include "MeshAppearance.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSet.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "ClientObjectServices.h"
#include "StaticShader.h"
#include "StaticVertexBuffer.h"
#include "Tag.h"
#include "Texture.h"
#include "TextureList.h"
#include "Transform.h"
#include "Vector.h"
#include "VertexBufferFormat.h"

#include <cstring>

namespace
{
    const Tag TAG_MAIN = 0x4d41494e;                  // 'MAIN'
}

// ---------------------------------------------------------------------------------------------------------------------------------
class GradientSkyAppearance::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    explicit LocalShaderPrimitive(const char *textureName) :
        ShaderPrimitive(),
        m_shader(ShaderTemplateList::fetchModifiableShader("shader/gradient_sky.sht")),
        m_vertexBuffer(nullptr),
        m_indexBuffer(nullptr),
        m_time(0.0f)
    {
        const Texture *const texture = TextureList::fetch(textureName);
        static_cast<StaticShader *>(m_shader)->setTexture(TAG_MAIN, *texture);                      // the shader of a static template is a StaticShader
        texture->release();

        // the asynchronous loader is disabled around the two loads (pairs, no isEnabled test): the mesh must be loaded at once
        ClientObjectHost::get().asynchronousLoaderDisable();
        const AppearanceTemplate *const appearanceTemplate = AppearanceTemplateList::fetch("appearance/gradient_sky.msh");
        ClientObjectHost::get().asynchronousLoaderEnable();
        if (appearanceTemplate)
        {
            ClientObjectHost::get().asynchronousLoaderDisable();
            MeshAppearance *const meshAppearance = static_cast<MeshAppearance *>(appearanceTemplate->createAppearance());   // slot 1
            ClientObjectHost::get().asynchronousLoaderEnable();
            if (meshAppearance)
            {
                const ShaderPrimitiveSet *const shaderPrimitiveSet = meshAppearance->getShaderPrimitiveSet();
                const StaticVertexBuffer *const vertexBuffer = shaderPrimitiveSet->getVertexBuffer(0);
                const StaticIndexBuffer *const indexBuffer = shaderPrimitiveSet->getIndexBuffer(0);

                // copy the vertex buffer (positions only: format 1)
                {
                    VertexBufferFormat format;
                    format.setFlags(1);
                    m_vertexBuffer = new StaticVertexBuffer(format, vertexBuffer->getNumberOfVertices());
                    m_vertexBuffer->lock();
                    vertexBuffer->lockReadOnly();
                    VertexBufferReadIterator source = vertexBuffer->beginReadOnly();
                    VertexBufferReadWriteIterator destination = m_vertexBuffer->begin();
                    for (int i = 0; i < vertexBuffer->getNumberOfVertices(); ++i, ++source, ++destination)
                        destination.setPosition(source.getPosition());
                    vertexBuffer->unlock();
                    m_vertexBuffer->unlock();
                }

                // copy the index buffer
                {
                    m_indexBuffer = new StaticIndexBuffer(indexBuffer->getNumberOfIndices());
                    m_indexBuffer->lock();
                    indexBuffer->lockReadOnly();
                    std::memcpy(m_indexBuffer->begin(), indexBuffer->beginReadOnly(), sizeof(Index) * static_cast<size_t>(indexBuffer->getNumberOfIndices()));
                    indexBuffer->unlock();
                    m_indexBuffer->unlock();
                }
                delete meshAppearance;
            }
            AppearanceTemplateList::release(appearanceTemplate);
        }
        setAlpha(0.0f);
    }

    virtual ~LocalShaderPrimitive()
    {
        if (m_shader)
        {
            m_shader->release();
            m_shader = nullptr;
        }
        delete m_vertexBuffer;
        m_vertexBuffer = nullptr;
        delete m_indexBuffer;
        m_indexBuffer = nullptr;
    }

    virtual float alter(float elapsedTime) { return m_shader->alter(elapsedTime); }
    virtual const StaticShader &prepareToView() const { return m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return 0.0f; }
    virtual int getVertexBufferSortKey() const { return m_vertexBuffer->getSortKey(); }

    virtual void prepareToDraw() const
    {
        Transform transform;
        transform.setPosition_p(ShaderPrimitiveSorter::getCurrentCameraPosition());
        Graphics::setObjectToWorldTransformAndScale(transform, Vector::xyz111);
        Graphics::setVertexBuffer(*m_vertexBuffer);
        Graphics::setIndexBuffer(*m_indexBuffer);
    }

    virtual void draw() const
    {
        if (Graphics::getShaderCapability() > 0x100)
            Graphics::setVertexShaderUserConstants(0, m_time);
        Graphics::drawIndexedTriangleList();
    }

    // the texture factor 'MAIN' = (alpha * 255) << 24 | white
    void setAlpha(float alpha)
    {
        const uint32_t factor = (static_cast<uint32_t>(static_cast<uint8_t>(static_cast<int>(alpha * 255.0f))) << 24) | (PackedArgb::solidWhite.getArgb() & 0xffffff);
        StaticShader *const staticShader = m_shader->getStaticShader();
        if (staticShader->hasTextureFactor(TAG_MAIN))
            staticShader->setTextureFactor(TAG_MAIN, factor);
    }

    void setTime(float time) { m_time = time; }

private:
    Shader             *m_shader;        // +4
    StaticVertexBuffer *m_vertexBuffer;  // +8
    StaticIndexBuffer  *m_indexBuffer;   // +0xc
    float               m_time;          // +0x10

    LocalShaderPrimitive();
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
GradientSkyAppearance::GradientSkyAppearance(const char *textureName) :
    Appearance(nullptr),
    m_localShaderPrimitive(nullptr),
    m_dpvsObject(nullptr)
{
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
    if (Graphics::getShaderCapability() > 0x100)
        m_localShaderPrimitive = new LocalShaderPrimitive(textureName);
}

GradientSkyAppearance::~GradientSkyAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

DPVS::Object *GradientSkyAppearance::getDpvsObject() const { return m_dpvsObject; }

void GradientSkyAppearance::render() const
{
    if (m_localShaderPrimitive)
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
}

float GradientSkyAppearance::alter(float elapsedTime)
{
    if (m_localShaderPrimitive)
        return m_localShaderPrimitive->alter(elapsedTime);
    return AlterResult::cms_keepNoAlter;
}

void GradientSkyAppearance::setAlpha(bool, float, bool, float alphaAlpha)
{
    if (m_localShaderPrimitive)
        m_localShaderPrimitive->setAlpha(alphaAlpha);
}

void GradientSkyAppearance::setTime(float time)
{
    if (m_localShaderPrimitive)
        m_localShaderPrimitive->setTime(time);
}

const ShaderPrimitive *GradientSkyAppearance::getShaderPrimitive() const { return m_localShaderPrimitive; }
