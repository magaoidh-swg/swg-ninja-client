// ShaderAppearance.cpp -- see ShaderAppearance.h.
#include "ShaderAppearance.h"

#include "ClientObjectServices.h"
#include "Extent.h"
#include "ExtentList.h"
#include "Fatal.h"
#include "ObjectExternals.h"
#include "Shader.h"
#include "SpecialSupport.h"
#include "StaticShader.h"
#include "Sphere.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/VertexBufferFormat.h"

namespace
{
    const unsigned long TAG_DOT3 = 0x444f5433;      // the tag DOT3
    const float cms_zero = 0.0f;
}

ShaderAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const ShaderAppearance &owner) : ShaderPrimitive(), m_owner(owner) {}

ShaderAppearance::LocalShaderPrimitive::~LocalShaderPrimitive() {}

const StaticShader &ShaderAppearance::LocalShaderPrimitive::prepareToView() const { return m_owner.m_shader->prepareToView(); }

// the translation of the appearance transform
const Vector ShaderAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float ShaderAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const { return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w()); }

int ShaderAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const { return 0; }

void ShaderAppearance::LocalShaderPrimitive::draw() const { Graphics::drawTriangleFan(); }

void ShaderAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    Graphics::setObjectToWorldTransformAndScale(m_owner.getTransform_w(), m_owner.getScale());      // Appearance slot 19

    // position | normal | color0 | color1 and eight texture coordinate sets: two dimensional, the DOT3 set (when the shader has one) four dimensional
    uint32_t flags = 0x81d;
    unsigned dot3Set = 0xff;
    if (m_owner.m_shader->getStaticShader() != nullptr)
    {
        uint8_t set = 0xff;
        if (m_owner.m_shader->getStaticShader()->getTextureCoordinateSet(TAG_DOT3, set))
            dot3Set = set;
    }
    for (unsigned i = 0; i < 8; ++i)
    {
        const unsigned shift = 12 + 2 * i;
        if (i == dot3Set)
            flags = flags | (3u << shift);
        else
            flags = (flags & ~(3u << shift)) | (1u << shift);
    }
    VertexBufferFormat format;
    format.setFlags(flags);

    const float width = m_owner.m_width;
    const float height = m_owner.m_height;
    const float scale = m_owner.m_textureScale;
    const float scaleTimesZero = f(rd(d(scale) * cms_zero));                    // fmul 0.0
    const PackedArgb color(m_owner.m_color);

    DynamicVertexBuffer vertexBuffer(format);
    vertexBuffer.lock(4);
    VertexBufferWriteIterator v = vertexBuffer.begin();

    const Vector &normal = Vector::negativeUnitZ;
    const float corners[4][2] = { { -width, height }, { width, height }, { width, -height }, { -width, -height } };
    const float baseU[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
    const float baseV[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    for (int vertex = 0; vertex < 4; ++vertex)
    {
        v.setPosition(corners[vertex][0], corners[vertex][1], 0.0f);
        v.setNormal(normal);
        v.setColor0(color);
        v.setColor1(color);
        v.setTextureCoordinates(0, baseU[vertex], baseV[vertex]);
        for (int set = 1; set < 8; ++set)
        {
            if (static_cast<unsigned>(set) == dot3Set)
            {
                v.setTextureCoordinates(set, 1.0f, 0.0f, 0.0f, 1.0f);
            }
            else
            {
                // vertex 0: (s*0, s*0)   vertex 1: (s, s*0)   vertex 2: (s, s)   vertex 3: (s*0, s)
                const float u = (vertex == 1 || vertex == 2) ? scale : scaleTimesZero;
                const float w = (vertex == 2 || vertex == 3) ? scale : scaleTimesZero;
                v.setTextureCoordinates(set, u, w);
            }
        }
        ++v;
    }
    vertexBuffer.unlock();
    Graphics::setVertexBuffer(vertexBuffer);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

ShaderAppearance::ShaderAppearance(float width, float height, Shader *shader, const VectorArgb &color, float textureScale)
: Appearance(nullptr),
  m_unused54(0),
  m_shader(shader),
  m_color(color),
  m_width(width),
  m_height(height),
  m_textureScale(textureScale),
  m_localShaderPrimitive(nullptr),
  m_dpvsObject(nullptr)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this);

    // the extent is the sphere around the centre that contains the quad corner of the larger dimension
    const float radius = (m_width < m_height) ? m_height : m_width;
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius");
    Extent *const extent = new Extent();
    extent->setSphere(Sphere(Vector::zero, radius));
    setExtent(ExtentList::fetch(extent));

    DPVS::Model *const model = ClientObjectDpvs::createSphereModel(Sphere(Vector::zero, radius));      // RenderWorld::createObject(this, radius)
    m_dpvsObject = ClientObjectDpvs::createObject(this, model);
    ClientObjectDpvs::release(model);
}

ShaderAppearance::~ShaderAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
    if (m_shader)
        m_shader->release();
}

// the sphere of the extent (no null test in the original; an appearance always has the extent set by the constructor)
const Sphere *ShaderAppearance::getSphere() const
{
    const Extent *const extent = getExtent();                                   // slot 5
    return extent ? ObjectExternals::hooks().extentGetSphere(extent) : nullptr;
}

// the base alter result is dropped, the shader animates, the appearance never asks for more
float ShaderAppearance::alter(float time)
{
    Appearance::alter(time);
    if (m_shader)
        m_shader->alter(time);                                                  // Shader slot 4
    return 0.0f;                                                                // alter again next frame
}

// only the alpha of the colour (fourth argument)
void ShaderAppearance::setAlpha(bool, float, bool, float alphaAlpha) { m_color.a = alphaAlpha; }

void ShaderAppearance::render() const { ShaderPrimitiveSorter::add(*m_localShaderPrimitive); }

void ShaderAppearance::setColor(const VectorArgb &color) { m_color = color; }

DPVS::Object *ShaderAppearance::getDpvsObject() const { return m_dpvsObject; }
