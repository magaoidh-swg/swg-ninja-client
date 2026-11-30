// BeamAppearance.cpp -- see BeamAppearance.h.
#include "BeamAppearance.h"

#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "Shader.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cmath>

namespace
{
    SpecialPool s_pool;   // "BeamAppearance::memoryBlockManager" (0x5c)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// BeamAppearance::LocalShaderPrimitive

// flags 0x1109
VertexBufferFormat BeamAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setPosition();
    format.setColor0();
    format.setNumberOfTextureCoordinateSets(1);
    format.setTextureCoordinateSetDimension(0, 2);
    return format;
}

BeamAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const BeamAppearance &owner, float length, float width, Shader *shader, const VectorArgb &color)
: ShaderPrimitive(),
  m_owner(owner),
  m_shader(shader),
  m_vertexBuffer(getVertexBufferFormat()),
  m_length(length),
  m_width(width),
  m_sphere(0.0f, 0.0f, 0.0f, 0.0f),
  m_color(color)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    // centre (0, 0, length * 0.5), radius sqrt(width*width + half*half) with half kept in a register
    const double half = rd(d(m_length) * 0.5);
    m_sphere.setCenter(0.0f, 0.0f, f(half));
    m_sphere.setRadius(f(rd(std::sqrt(rd(rd(d(m_width) * m_width) + rd(half * half))))));
}

BeamAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    if (m_shader)
        m_shader->release();
    m_shader = nullptr;
}

float BeamAppearance::LocalShaderPrimitive::alter(float time)
{
    return m_shader->alter(time);                  // Shader slot 4
}

const StaticShader &BeamAppearance::LocalShaderPrimitive::prepareToView() const
{
    return m_shader->prepareToView();              // Shader slot 5
}

const Vector BeamAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float BeamAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w());
}

int BeamAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const
{
    return m_vertexBuffer.getSortKey();
}

// first part: the owner's transform rolled about its local Z axis so that the strip faces the camera.  The camera position (relative to the centre of the strip) is
// brought into the local frame, its x / y components give the roll angle.  Order of the x87 code.
Transform BeamAppearance::LocalShaderPrimitive::computeRolledTransform() const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    Transform transform = m_owner.getTransform_w();
    const float (*m)[4] = transform.matrix;
    const Vector &center = m_sphere.getCenter();
    const Vector camera = ShaderPrimitiveSorter::getCurrentCameraPosition();

    // objPos = rotateTranslate_l2p(centre): the z / y / x rows in the order the machine code evaluates them
    const float objectZ = f(rd(rd(rd(rd(d(m[2][0]) * center.x) + rd(d(m[2][2]) * center.z)) + rd(d(m[2][1]) * center.y)) + m[2][3]));
    const float objectY = f(rd(rd(rd(rd(d(m[1][0]) * center.x) + rd(d(m[1][2]) * center.z)) + rd(d(m[1][1]) * center.y)) + m[1][3]));
    const float objectX = f(rd(rd(rd(rd(d(m[0][0]) * center.x) + rd(d(m[0][2]) * center.z)) + rd(d(m[0][1]) * center.y)) + m[0][3]));

    // camera - objPos stays in registers; rotate_p2l of it: z' = (m02*dx + m12*dy) + m22*dz, y' = (m01*dx + m11*dy) + m21*dz, x' = (m10*dy + m20*dz) + dx*m00
    const double dx = rd(d(camera.x) - objectX);
    const double dy = rd(d(camera.y) - objectY);
    const double dz = rd(d(camera.z) - objectZ);
    const float localZ = f(rd(rd(rd(d(m[0][2]) * dx) + rd(d(m[1][2]) * dy)) + rd(d(m[2][2]) * dz)));
    const float localY = f(rd(rd(rd(d(m[0][1]) * dx) + rd(d(m[1][1]) * dy)) + rd(d(m[2][1]) * dz)));
    const float localX = f(rd(rd(rd(d(m[1][0]) * dy) + rd(d(m[2][0]) * dz)) + rd(dx * m[0][0])));
    (void)localZ;

    transform.roll_l(SpecialSupport::x87NegatedAtan2(localX, localY));   // rolls by -fpatan(x', y')
    return transform;
}

// the four vertices (triangle fan): (w,0,length) (w,0,0) (-w,0,0) (-w,0,length) with the texture coordinates (0,0) (1,0) (1,1) (0,1)
void BeamAppearance::LocalShaderPrimitive::writeVertices(VertexBufferWriteIterator &v) const
{
    v.setPosition(m_width, 0.0f, m_length);
    v.setTextureCoordinates(0, 0.0f, 0.0f);
    v.setColor0(m_color);
    ++v;

    v.setPosition(m_width, 0.0f, 0.0f);
    v.setTextureCoordinates(0, 1.0f, 0.0f);
    v.setColor0(m_color);
    ++v;

    v.setPosition(-m_width, 0.0f, 0.0f);
    v.setTextureCoordinates(0, 1.0f, 1.0f);
    v.setColor0(m_color);
    ++v;

    v.setPosition(-m_width, 0.0f, m_length);
    v.setTextureCoordinates(0, 0.0f, 1.0f);
    v.setColor0(m_color);
}

void BeamAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    const Transform transform = computeRolledTransform();
    m_vertexBuffer.lock(4);
    VertexBufferWriteIterator v = m_vertexBuffer.begin();
    writeVertices(v);
    m_vertexBuffer.unlock();
    Graphics::setObjectToWorldTransformAndScale(transform, Vector::xyz111);
    Graphics::setVertexBuffer(m_vertexBuffer);
}

// the fan, then the first edge as a one line list (rasterization of slivered quads)
void BeamAppearance::LocalShaderPrimitive::draw() const
{
    Graphics::drawTriangleFan();
    Graphics::drawLineList(0, 1);
}

void BeamAppearance::LocalShaderPrimitive::setCustomizationData(CustomizationData *customizationData)
{
    if (m_shader)
        m_shader->setCustomizationData(customizationData);
}

void BeamAppearance::LocalShaderPrimitive::addCustomizationVariables(CustomizationData &customizationData) const
{
    if (m_shader)
        m_shader->addCustomizationVariables(customizationData);
}

// inline in the appearance: the alpha byte of the packed colour
void BeamAppearance::LocalShaderPrimitive::setAlphaByte(uint8_t alpha)
{
    m_color.setA(alpha);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// BeamAppearance

void BeamAppearance::install()
{
    s_pool.install("BeamAppearance::memoryBlockManager", 0x5c);
    ExitChain::add(&BeamAppearance::remove, "BeamAppearance::remove", 0, false);
}

void BeamAppearance::remove() { s_pool.remove(); }
bool BeamAppearance::isInstalled() { return s_pool.isInstalled(); }

void *BeamAppearance::operator new(size_t) { return s_pool.allocate("BeamAppearance"); }
void *BeamAppearance::operator new(size_t, void *place) { return place; }
void BeamAppearance::operator delete(void *pointer) { s_pool.free(pointer); }
void BeamAppearance::operator delete(void *, void *) {}

BeamAppearance::BeamAppearance(float length, float width, Shader *shader, const VectorArgb &color)
: Appearance(nullptr),
  m_localShaderPrimitive(nullptr),
  m_dpvsObject(nullptr)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, length, width, shader, color);
    updateDpvsTestModel();
}

BeamAppearance::~BeamAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

const Sphere *BeamAppearance::getSphere() const { return &m_localShaderPrimitive->getSphere(); }

float BeamAppearance::alter(float time) { return m_localShaderPrimitive->alter(time); }

// only the alpha byte of the colour changes: (int)(alpha * 255) truncated, low byte
void BeamAppearance::setAlpha(bool, float, bool, float alphaAlpha)
{
    const X87::Rounder rd;
    const double scaled = rd(static_cast<double>(alphaAlpha) * 255.0);
    // __ftol: fistp qword with truncation, the low byte is used; out of the 64 bit range the result is the indefinite value 0x8000000000000000
    long long integer = static_cast<long long>(0x8000000000000000ull);
    if (scaled > -9223372036854775808.0 && scaled < 9223372036854775808.0)
        integer = static_cast<long long>(scaled);
    m_localShaderPrimitive->setAlphaByte(static_cast<uint8_t>(integer & 0xff));
}

void BeamAppearance::setCustomizationData(CustomizationData *customizationData) { m_localShaderPrimitive->setCustomizationData(customizationData); }

void BeamAppearance::addCustomizationVariables(CustomizationData &customizationData) const { m_localShaderPrimitive->addCustomizationVariables(customizationData); }

void BeamAppearance::render() const { ShaderPrimitiveSorter::add(*m_localShaderPrimitive); }

void BeamAppearance::setLength(float length)
{
    m_localShaderPrimitive->setLength(length);
    updateDpvsTestModel();
}

void BeamAppearance::setWidth(float width) { m_localShaderPrimitive->setWidth(width); }

DPVS::Object *BeamAppearance::getDpvsObject() const { return m_dpvsObject; }

void BeamAppearance::updateDpvsTestModel()
{
    const float width = m_localShaderPrimitive->getWidth();
    const float length = m_localShaderPrimitive->getLength();
    AxialBox box;
    box.setMin(Vector(-width, -width, 0.0f));
    box.setMax(Vector(width, width, length));

    if (m_dpvsObject)
    {
        DPVS::Model *const model = ClientObjectDpvs::createBoxModel(box);
        ClientObjectDpvs::setTestModel(m_dpvsObject, model);
        ClientObjectDpvs::release(model);
    }
    else
        m_dpvsObject = ClientObjectDpvs::createObject(this, box);
}
