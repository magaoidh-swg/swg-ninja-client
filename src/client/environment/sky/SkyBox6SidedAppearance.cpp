// SkyBox6SidedAppearance.cpp -- see SkyBox6SidedAppearance.h.
#include "SkyBox6SidedAppearance.h"

#include "Graphics.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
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

#include <cstdio>

namespace
{
    const Tag TAG_MAIN = 0x4d41494e;                  // 'MAIN'

    // the four corners of every face (3 floats each), in the order front, right, back, left, top, bottom (the table built on the stack)
    const float s_corners[6][12] = {
        { -1.0f,  1.0f,  1.0f,   1.0f,  1.0f,  1.0f,   1.0f, -1.0f,  1.0f,  -1.0f, -1.0f,  1.0f },    // front
        {  1.0f,  1.0f,  1.0f,   1.0f,  1.0f, -1.0f,   1.0f, -1.0f, -1.0f,   1.0f, -1.0f,  1.0f },    // right
        {  1.0f,  1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,  -1.0f, -1.0f, -1.0f,   1.0f, -1.0f, -1.0f },    // back
        { -1.0f,  1.0f, -1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,  -1.0f, -1.0f, -1.0f },    // left
        { -1.0f,  1.0f, -1.0f,   1.0f,  1.0f, -1.0f,   1.0f,  1.0f,  1.0f,  -1.0f,  1.0f,  1.0f },    // top
        { -1.0f, -1.0f,  1.0f,   1.0f, -1.0f,  1.0f,   1.0f, -1.0f, -1.0f,  -1.0f, -1.0f, -1.0f } };  // bottom
    const char *const s_faceNames[6] = { "front", "right", "back", "left", "top", "bottom" };
}

// ---------------------------------------------------------------------------------------------------------------------------------
class SkyBox6SidedAppearance::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    static VertexBufferFormat getVertexBufferFormat()
    {
        VertexBufferFormat format;
        format.setFlags(0x1101);
        return format;
    }

    LocalShaderPrimitive(const SkyBox6SidedAppearance &owner, const Texture *texture, const float *corners) :
        ShaderPrimitive(),
        m_owner(owner),
        m_shader(ShaderTemplateList::fetchModifiableShader("shader/skybox_6sided.sht")),
        m_texture(texture),
        m_vertexBuffer(getVertexBufferFormat(), 4)
    {
        init(corners);
        m_texture->fetch();
        m_shader->getStaticShader()->setTexture(TAG_MAIN, *texture);
    }

    virtual ~LocalShaderPrimitive()
    {
        m_texture->release();
        m_shader->release();
    }

    virtual const StaticShader &prepareToView() const { return m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return 0.0f; }
    virtual int getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

    virtual void prepareToDraw() const
    {
        Transform transform = m_owner.getTransform_w();
        transform.setPosition_p(ShaderPrimitiveSorter::getCurrentCameraPosition());
        Graphics::setObjectToWorldTransformAndScale(transform, Vector::xyz111);
        Graphics::setVertexBuffer(m_vertexBuffer);
    }

    virtual void draw() const { Graphics::drawTriangleFan(); }

    const StaticVertexBuffer &getVertexBuffer() const { return m_vertexBuffer; }
    const Texture *getTexture() const { return m_texture; }

private:
    void init(const float *corners)
    {
        static const float uv[4][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
        m_vertexBuffer.lock();
        {
            VertexBufferReadWriteIterator v = m_vertexBuffer.begin();
            for (int i = 0; i < 4; ++i, ++v)
            {
                v.setPosition(corners[i * 3], corners[i * 3 + 1], corners[i * 3 + 2]);
                v.setTextureCoordinates(0, uv[i][0], uv[i][1]);
            }
        }
        m_vertexBuffer.unlock();
    }

    const SkyBox6SidedAppearance &m_owner;     // +4
    Shader                       *m_shader;    // +8
    const Texture                *m_texture;   // +0xc
    StaticVertexBuffer            m_vertexBuffer;   // +0x10

    LocalShaderPrimitive();
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
SkyBox6SidedAppearance::SkyBox6SidedAppearance(const char *skyBoxName) :
    Appearance(nullptr),
    m_localShaderPrimitiveList(new LocalShaderPrimitiveList),
    m_dpvsObject(nullptr)
{
    for (int face = 0; face < cms_numberOfFaces; ++face)
    {
        char buffer[0x103];
        _snprintf_s(buffer, sizeof(buffer), _TRUNCATE, "texture/%s_%s.dds", skyBoxName, s_faceNames[face]);
        const Texture *const texture = TextureList::fetch(buffer);
        m_localShaderPrimitiveList->push_back(new LocalShaderPrimitive(*this, texture, s_corners[face]));
        texture->release();                                                               // the primitive keeps its own reference
    }
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
}

SkyBox6SidedAppearance::~SkyBox6SidedAppearance()
{
    for (LocalShaderPrimitiveList::iterator i = m_localShaderPrimitiveList->begin(); i != m_localShaderPrimitiveList->end(); ++i)
        delete *i;
    delete m_localShaderPrimitiveList;
    ClientObjectDpvs::release(m_dpvsObject);
}

DPVS::Object *SkyBox6SidedAppearance::getDpvsObject() const { return m_dpvsObject; }

void SkyBox6SidedAppearance::render() const
{
    for (LocalShaderPrimitiveList::const_iterator i = m_localShaderPrimitiveList->begin(); i != m_localShaderPrimitiveList->end(); ++i)
        ShaderPrimitiveSorter::add(**i);
}

int SkyBox6SidedAppearance::getNumberOfPrimitives() const { return static_cast<int>(m_localShaderPrimitiveList->size()); }
const ShaderPrimitive *SkyBox6SidedAppearance::getPrimitive(int index) const { return (*m_localShaderPrimitiveList)[static_cast<size_t>(index)]; }
