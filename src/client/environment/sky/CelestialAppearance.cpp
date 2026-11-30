// CelestialAppearance.cpp -- see CelestialAppearance.h.
#include "CelestialAppearance.h"

#include "DynamicVertexBuffer.h"
#include "Graphics.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "ClientObjectServices.h"
#include "SkyMath.h"
#include "Transform.h"
#include "Vector.h"
#include "VertexBufferFormat.h"

class CelestialAppearance::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    static VertexBufferFormat getVertexBufferFormat()
    {
        VertexBufferFormat format;
        format.setFlags(0x1109);                                                                      // position | color0 | 1 texture set of 2d
        return format;
    }

    LocalShaderPrimitive(const CelestialAppearance &owner, float width, float height, float roll, const char *shaderTemplateName, const VectorArgb &color) :
        ShaderPrimitive(),
        m_owner(owner),
        m_shader(ShaderTemplateList::fetchShader(shaderTemplateName)),
        m_vertexBuffer(getVertexBufferFormat()),
        m_width(width),
        m_height(height),
        m_roll(roll),
        m_color(color)
    {
    }

    virtual ~LocalShaderPrimitive()
    {
        m_shader->release();
        m_shader = nullptr;
    }

    virtual float alter(float time) { return m_shader->alter(time); }
    virtual const StaticShader &prepareToView() const { return m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return 0.0f; }
    virtual int getVertexBufferSortKey() const { return 0; }

    virtual void prepareToDraw() const
    {
        Transform transform = m_owner.getTransform_w();
        transform.setPosition_p(ShaderPrimitiveSorter::getCurrentCameraPosition());
        // move_l(negativeUnitZ * 3) (rotate_l2p) then (move_p)
        const Vector offset_l(Vector::negativeUnitZ.x * 3.0f, Vector::negativeUnitZ.y * 3.0f, Vector::negativeUnitZ.z * 3.0f);
        const Vector offset_p = SkyMath::rotateL2P(transform, offset_l);
        transform.move_p(offset_p);
        transform.yaw_l(3.1415927f);
        Graphics::setObjectToWorldTransformAndScale(transform, Vector::xyz111);

        m_vertexBuffer.lock(4);
        {
            VertexBufferWriteIterator v = m_vertexBuffer.begin();
            v.setPosition(-m_width, m_height, 0.0f);
            v.setTextureCoordinates(0, 0.0f, 0.0f);
            v.setColor0(PackedArgb(m_color));                                                         // per vertex
            ++v;
            v.setPosition(m_width, m_height, 0.0f);
            v.setTextureCoordinates(0, 1.0f, 0.0f);
            v.setColor0(PackedArgb(m_color));
            ++v;
            v.setPosition(m_width, -m_height, 0.0f);
            v.setTextureCoordinates(0, 1.0f, 1.0f);
            v.setColor0(PackedArgb(m_color));
            ++v;
            v.setPosition(-m_width, -m_height, 0.0f);
            v.setTextureCoordinates(0, 0.0f, 1.0f);
            v.setColor0(PackedArgb(m_color));
        }
        m_vertexBuffer.unlock();
        Graphics::setVertexBuffer(m_vertexBuffer);
    }

    virtual void draw() const { Graphics::drawTriangleFan(); }

    void setColor(const VectorArgb &color) { m_color = color; }
    void setAlpha(float alpha) { m_color.a = alpha; }
    const VectorArgb &getColor() const { return m_color; }

private:
    const CelestialAppearance &m_owner;       // +4
    const Shader              *m_shader;      // +8
    mutable DynamicVertexBuffer m_vertexBuffer;   // +0xc
    float                      m_width;       // +0x2c
    float                      m_height;      // +0x30
    float                      m_roll;        // +0x34
    VectorArgb                 m_color;       // +0x38

    LocalShaderPrimitive();
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
CelestialAppearance::CelestialAppearance(float width, float height, float roll, const char *shaderTemplateName, const VectorArgb &color) :
    Appearance(nullptr),
    m_localShaderPrimitive(nullptr),
    m_dpvsObject(nullptr)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, width, height, roll, shaderTemplateName, color);
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
}

CelestialAppearance::~CelestialAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

DPVS::Object *CelestialAppearance::getDpvsObject() const { return m_dpvsObject; }
void CelestialAppearance::render() const { ShaderPrimitiveSorter::add(*m_localShaderPrimitive); }
float CelestialAppearance::alter(float elapsedTime) { return m_localShaderPrimitive->alter(elapsedTime); }
void CelestialAppearance::setAlpha(bool, float, bool, float alphaAlpha) { m_localShaderPrimitive->setAlpha(alphaAlpha); }
void CelestialAppearance::setColor(const VectorArgb &color) { m_localShaderPrimitive->setColor(color); }
const ShaderPrimitive *CelestialAppearance::getShaderPrimitive() const { return m_localShaderPrimitive; }
const VectorArgb &CelestialAppearance::getColor() const { return m_localShaderPrimitive->getColor(); }
