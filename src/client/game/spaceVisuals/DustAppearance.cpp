// DustAppearance.cpp -- see DustAppearance.h.  The floating point expressions keep the operation order of the original; every operation rounds to a float (the
// retail x87 precision control is 24 bits), which plain float arithmetic does.
#include "DustAppearance.h"

#include "DebugFlags.h"
#include "DynamicVertexBuffer.h"
#include "ExitChain.h"
#include "Graphics.h"
#include "InstallTimer.h"
#include "Object.h"
#include "Random.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "ClientObjectServices.h"
#include "StaticShader.h"
#include "Transform.h"
#include "Colors.h"

#include <cmath>

namespace
{
    bool s_disableRender = false;

    const float cs_oneOverTwoToThe31 = 4.656613e-10f;

    // x*x summed the way does it: (z^2 + y^2) + x^2
    inline float magnitudeSquaredZYX(const Vector &v)
    {
        return (v.z * v.z + v.y * v.y) + v.x * v.x;
    }
}

VertexBufferFormat DustAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setPosition();
    format.setColor0();
    return format;
}

DustAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const Object *referenceObject, int numberOfDust, float dustRadius) :
    ShaderPrimitive(),
    m_referenceObject(referenceObject),
    m_dustRadius(dustRadius),
    m_dustRadiusSquared(dustRadius * dustRadius),
    m_ooDustRadiusSquared(0.0f),
    m_oldOrigin(0.0f, 0.0f, 0.0f),
    m_oldReferenceObjectPosition(0.0f, 0.0f, 0.0f),
    m_pointList()
{
    m_ooDustRadiusSquared = 1.0f / m_dustRadiusSquared;
    if (numberOfDust > 0)
        m_pointList.reserve(static_cast<size_t>(numberOfDust));
    for (int i = 0; i < numberOfDust; ++i)
    {
        // radius * sqrt(random01): fild, fmul 2^-31 (rounded), fsqrt (rounded), fmul radius; the unit vector draws after the magnitude draw
        const float unitDraw = static_cast<float>(static_cast<double>(Random::random()) * static_cast<double>(cs_oneOverTwoToThe31));
        const float magnitude = std::sqrt(unitDraw) * m_dustRadius;
        const Vector unit = Vector::randomUnit();
        m_pointList.push_back(Vector(magnitude * unit.x, magnitude * unit.y, magnitude * unit.z));
    }
}

DustAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
}

const StaticShader &DustAppearance::LocalShaderPrimitive::prepareToView() const
{
    return ShaderTemplateList::get3dVertexColorACStaticShader();
}

const Vector DustAppearance::LocalShaderPrimitive::getPosition_w() const
{
    return Vector::zero;
}

float DustAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    return 0.0f;
}

int DustAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const
{
    return 0;
}

void DustAppearance::LocalShaderPrimitive::draw() const
{
    Graphics::drawLineList();
}

// two vertices per point, the point and the point minus the reference object's movement since the last frame; points that left the sphere around the camera are
// mirrored through the old origin into the new sphere
void DustAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    const int numberOfPoints = static_cast<int>(m_pointList.size());

    DynamicVertexBuffer vertexBuffer(getVertexBufferFormat());
    vertexBuffer.lock(numberOfPoints * 2, false);

    const Vector newOrigin = ShaderPrimitiveSorter::getCurrentCameraPosition();
    Vector newReferenceObjectPosition = m_oldReferenceObjectPosition;
    if (m_referenceObject.getPointer())
        newReferenceObjectPosition = m_referenceObject.getPointer()->getTransform_o2w().getPosition_p();

    Vector delta(newReferenceObjectPosition.x - m_oldReferenceObjectPosition.x, newReferenceObjectPosition.y - m_oldReferenceObjectPosition.y,
                 newReferenceObjectPosition.z - m_oldReferenceObjectPosition.z);
    if (magnitudeSquaredZYX(delta) > 1.0f)
        delta.normalize();

    VertexBufferWriteIterator v = vertexBuffer.begin();
    for (int i = 0; i < numberOfPoints; ++i)
    {
        Vector &position = m_pointList[static_cast<size_t>(i)];

        // dust that left the sphere around the camera reappears mirrored through the old origin on the other side of the new one
        Vector point(position.x - newOrigin.x, position.y - newOrigin.y, position.z - newOrigin.z);
        float magnitudeSquared = magnitudeSquaredZYX(point);
        if (magnitudeSquared > m_dustRadiusSquared)
        {
            const Vector fromOld(position.x - m_oldOrigin.x, position.y - m_oldOrigin.y, position.z - m_oldOrigin.z);
            const Vector negated(-fromOld.x, -fromOld.y, -fromOld.z);
            position = Vector(negated.x + newOrigin.x, negated.y + newOrigin.y, negated.z + newOrigin.z);
            // the squared distance of the NEW POSITION itself (not relative to the camera), summed y, z, x, as the original does
            magnitudeSquared = (position.y * position.y + position.z * position.z) + position.x * position.x;
        }

        float fade = magnitudeSquared * m_ooDustRadiusSquared * 128.0f;
        if (fade < 0.0f)
            fade = 0.0f;
        else if (fade > 128.0f)
            fade = 128.0f;
        const uint8_t alpha = static_cast<uint8_t>(0x80 - static_cast<int>(fade));
        const uint32_t color = (static_cast<uint32_t>(alpha) << 24) | 0xffffffu;

        v.setPosition(position);
        v.setColor0(color);
        ++v;

        v.setPosition(Vector(position.x - delta.x, position.y - delta.y, position.z - delta.z));
        v.setColor0(color);
        ++v;
    }

    m_oldOrigin = newOrigin;
    m_oldReferenceObjectPosition = newReferenceObjectPosition;

    vertexBuffer.unlock();

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    Graphics::setVertexBuffer(vertexBuffer);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void DustAppearance::install()
{
    InstallTimer const installTimer("DustAppearance::install");
    DebugFlags::registerFlag(s_disableRender, "ClientGame/DustAppearance", "disableRender");
    ExitChain::add(&DustAppearance::remove, "DustAppearanceNamespace::remove");
}

void DustAppearance::remove()
{
    DebugFlags::unregisterFlag(s_disableRender);
}

void DustAppearance::setDisableRender(bool value) { s_disableRender = value; }
bool DustAppearance::getDisableRender() { return s_disableRender; }

DustAppearance::DustAppearance(const Object *referenceObject, int numberOfDust, float dustRadius) :
    Appearance(nullptr),
    m_localShaderPrimitive(new LocalShaderPrimitive(referenceObject, numberOfDust, dustRadius)),
    m_dpvsObject(nullptr)
{
    m_dpvsObject = ClientObjectDpvs::createSphereObject(this, m_localShaderPrimitive->getRadius());   // RenderWorld::createObject(this, radius)
    useRenderEffectsFlag(true);
}

DustAppearance::~DustAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

DPVS::Object *DustAppearance::getDpvsObject() const
{
    return m_dpvsObject;
}

void DustAppearance::render() const
{
    if (!s_disableRender)
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
}
