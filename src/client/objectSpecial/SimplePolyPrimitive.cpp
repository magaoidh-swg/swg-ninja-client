// SimplePolyPrimitive.cpp -- see SimplePolyPrimitive.h.
#include "SimplePolyPrimitive.h"

#include "Appearance.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SpecialSupport.h"
#include "StaticShader.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/HardwareVertexBuffer.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/VertexBufferFormat.h"

// ShaderPrimitive::ShaderPrimitive, owner, shader / vertex buffer empty, the vertex vector assigned (STLport vector::operator=), the colour
SimplePolyPrimitive::SimplePolyPrimitive(const Appearance &owner, const VertexList &verts, const VectorArgb &color)
: ShaderPrimitive(),
  m_owner(owner),
  m_shader(nullptr),
  m_vertexBuffer(nullptr),
  m_verts(verts),
  m_color(color)
{
}

// The vertex buffer is deleted through its virtual destructor, the shader released, the vertex vector freed.
SimplePolyPrimitive::~SimplePolyPrimitive()
{
    delete m_vertexBuffer;
    m_vertexBuffer = nullptr;
    if (m_shader)
        m_shader->release();
    m_shader = nullptr;
}

uint32_t SimplePolyPrimitive::getVertexFormatFlags() { return VertexBufferFormat::F_position | VertexBufferFormat::F_color0; }     // the format 9

// the polygon forwards (vertex 0 .. n - 1), then backwards (n - 2 .. 1), so that a triangle fan around vertex 0 covers both faces; every vertex gets the colour
HardwareVertexBuffer *SimplePolyPrimitive::createVertexBuffer() const
{
    VertexBufferFormat format;
    format.setFlags(getVertexFormatFlags());
    const int count = static_cast<int>(m_verts.size());
    StaticVertexBuffer *const buffer = new StaticVertexBuffer(format, getFanVertexCount(count));
    buffer->lock();                                                             // m_lockedReadOnly = false, the graphics data's lock(false)
    VertexBufferReadWriteIterator v = buffer->begin();
    const PackedArgb color(m_color);
    for (int i = 0; i < count; ++i)
    {
        v.setPosition(m_verts[static_cast<size_t>(i)]);
        v.setColor0(color);
        ++v;
    }
    for (int i = count - 2; i != 0; --i)
    {
        v.setPosition(m_verts[static_cast<size_t>(i)]);
        v.setColor0(color);
        ++v;
    }
    buffer->unlock();
    return buffer;
}

void SimplePolyPrimitive::setVertexBuffer(HardwareVertexBuffer *vertexBuffer)
{
    if (m_vertexBuffer != vertexBuffer)
    {
        delete m_vertexBuffer;
        m_vertexBuffer = vertexBuffer;
    }
}

// ShaderTemplateList::get3dVertexColorACStaticShader with one more user
const Shader *SimplePolyPrimitive::createShader() const
{
    const Shader *const shader = &ShaderTemplateList::get3dVertexColorACStaticShader();
    shader->fetch();
    return shader;
}

void SimplePolyPrimitive::setShader(const Shader *shader)
{
    if (m_shader != shader)
    {
        if (m_shader)
            m_shader->release();
        m_shader = shader;
    }
}

// the buffer and the shader are made when the primitive is first altered; the shader's own alter result is the answer
float SimplePolyPrimitive::alter(float time)
{
    if (!m_vertexBuffer)
        setVertexBuffer(createVertexBuffer());
    if (!m_shader)
        setShader(createShader());
    return m_shader->alter(time);                                               // Shader slot 4
}

const StaticShader &SimplePolyPrimitive::prepareToView() const { return m_shader->prepareToView(); }

// the translation of the owner's world transform
const Vector SimplePolyPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

// dx stored as a float, (dz * dz + dy * dy) + dx * dx in the registers
float SimplePolyPrimitive::getDepthSquaredSortKey() const { return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w()); }

// the vertex buffer's sort key (no test for a missing buffer: alter has made it before anything is sorted)
int SimplePolyPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer->getSortKey(); }

void SimplePolyPrimitive::prepareToDraw() const
{
    if (m_vertexBuffer)
    {
        Graphics::setObjectToWorldTransformAndScale(m_owner.getTransform_w(), Vector::xyz111);
        Graphics::setVertexBuffer(*m_vertexBuffer);
    }
}

void SimplePolyPrimitive::draw() const { Graphics::drawTriangleFan(); }
