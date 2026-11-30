// PlanetAppearance.cpp -- see PlanetAppearance.h.
#include "PlanetAppearance.h"

#include "AlterResult.h"
#include "Camera.h"
#include "Graphics.h"
#include "MathCommon.h"
#include "Object.h"
#include "PlanetAppearanceTemplate.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ClientObjectServices.h"
#include "SkyMath.h"
#include "StaticVertexBuffer.h"
#include "Vector.h"
#include "VertexBufferFormat.h"

#include <cmath>

// ---------------------------------------------------------------------------------------------------------------------------------
// the latitude band of the surface or the cloud layer
class PlanetAppearance::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    LocalShaderPrimitive(const Appearance &appearance, const Transform &transform, const Shader &shader, const StaticVertexBuffer &vertexBuffer) :
        ShaderPrimitive(),
        m_appearance(appearance),
        m_transform(transform),
        m_shader(shader),
        m_vertexBuffer(vertexBuffer)
    {
    }

    virtual ~LocalShaderPrimitive() {}

    virtual const Vector getPosition_w() const { return Vector::zero; }

    // ((z - cz)^2 + (y - cy)^2) + (x - cx)^2 of the appearance position and the camera position, every operation rounded to a float
    virtual float getDepthSquaredSortKey() const
    {
        const Transform &t = m_appearance.getTransform_w();
        const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
        const float dx = t.matrix[0][3] - camera.x;
        const float dy = t.matrix[1][3] - camera.y;
        const float dz = t.matrix[2][3] - camera.z;
        return (dz * dz + dy * dy) + dx * dx;                                                        // the association order of the x87 code
    }

    virtual int getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }
    virtual const StaticShader &prepareToView() const { return m_shader.prepareToView(); }

    virtual void prepareToDraw() const
    {
        Transform transform(Transform::IF_none);
        transform.multiply(m_appearance.getTransform_w(), m_transform);
        Graphics::setObjectToWorldTransformAndScale(transform, Vector::xyz111);
        Graphics::setVertexBuffer(m_vertexBuffer);
    }

    virtual void draw() const { Graphics::drawTriangleStrip(); }

    const StaticVertexBuffer &getVertexBuffer() const { return m_vertexBuffer; }

private:
    const Appearance         &m_appearance;    // +4
    const Transform          &m_transform;     // +8
    const Shader             &m_shader;        // +0xc
    const StaticVertexBuffer &m_vertexBuffer;  // +0x10

    LocalShaderPrimitive();
    LocalShaderPrimitive(const LocalShaderPrimitive &);
    LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
class PlanetAppearance::LocalShaderPrimitiveHalo : public ShaderPrimitive
{
public:
    LocalShaderPrimitiveHalo(const Appearance &appearance, const Shader &shader, const StaticVertexBuffer &vertexBuffer) :
        ShaderPrimitive(),
        m_appearance(appearance),
        m_shader(shader),
        m_vertexBuffer(vertexBuffer),
        m_haloScale(1.0f),
        m_haloRoll(0.0f)
    {
    }

    virtual ~LocalShaderPrimitiveHalo() {}

    virtual const Vector getPosition_w() const { return Vector::zero; }

    virtual float getDepthSquaredSortKey() const                                                     // the same as the band's
    {
        const Transform &t = m_appearance.getTransform_w();
        const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
        const float dx = t.matrix[0][3] - camera.x;
        const float dy = t.matrix[1][3] - camera.y;
        const float dz = t.matrix[2][3] - camera.z;
        return (dz * dz + dy * dy) + dx * dx;                                                        // the association order of the x87 code
    }

    virtual int getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }
    virtual const StaticShader &prepareToView() const { return m_shader.prepareToView(); }

    virtual void prepareToDraw() const
    {
        const Object *const owner = m_appearance.getOwner();
        Vector objectPosition_w;
        if (owner)
        {
            const Transform &ownerTransform = owner->getTransform_o2w();
            objectPosition_w = Vector(ownerTransform.matrix[0][3], ownerTransform.matrix[1][3], ownerTransform.matrix[2][3]);
        }
        else
        {
            const Transform &t = m_appearance.getTransform_w();
            objectPosition_w = Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]);
        }

        const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
        Transform transform;
        transform.roll_l(m_haloRoll);

        const Transform &cameraTransform = camera.getTransform_o2w();
        const float dx = objectPosition_w.x - cameraTransform.matrix[0][3];
        const float dy = objectPosition_w.y - cameraTransform.matrix[1][3];
        const float dz = objectPosition_w.z - cameraTransform.matrix[2][3];
        // the direction in the (rolled) local frame: rotate_p2l in the order of the instruction sequence
        const float x = (transform.matrix[2][0] * dz + transform.matrix[1][0] * dy) + dx * transform.matrix[0][0];
        const float y = (transform.matrix[2][1] * dz + transform.matrix[1][1] * dy) + dx * transform.matrix[0][1];
        const float z = (transform.matrix[2][2] * dz + transform.matrix[1][2] * dy) + dx * transform.matrix[0][2];
        transform.yaw_l(SkyMath::fpatan(x, z));                                                      // theta
        transform.pitch_l(SkyMath::fpatan(-y, std::sqrt(z * z + x * x)));                            // phi

        transform.matrix[0][3] = objectPosition_w.x;
        transform.matrix[1][3] = objectPosition_w.y;
        transform.matrix[2][3] = objectPosition_w.z;
        const Vector scale(Vector::xyz111.x * m_haloScale, Vector::xyz111.y * m_haloScale, Vector::xyz111.z * m_haloScale);
        Graphics::setObjectToWorldTransformAndScale(transform, scale);
        Graphics::setVertexBuffer(m_vertexBuffer);
    }

    virtual void draw() const { Graphics::drawTriangleFan(); }

    void setHaloScale(float haloScale) { m_haloScale = haloScale; }
    void setHaloRoll(float haloRoll) { m_haloRoll = haloRoll; }
    float getHaloScale() const { return m_haloScale; }
    float getHaloRoll() const { return m_haloRoll; }

private:
    const Appearance         &m_appearance;    // +4
    const Shader             &m_shader;        // +8
    const StaticVertexBuffer &m_vertexBuffer;  // +0xc
    float                     m_haloScale;     // +0x10
    float                     m_haloRoll;      // +0x14

    LocalShaderPrimitiveHalo();
    LocalShaderPrimitiveHalo(const LocalShaderPrimitiveHalo &);
    LocalShaderPrimitiveHalo &operator=(const LocalShaderPrimitiveHalo &);
};

// ---------------------------------------------------------------------------------------------------------------------------------
PlanetAppearance::PlanetAppearance(const PlanetAppearanceTemplate *planetAppearanceTemplate) :
    Appearance(planetAppearanceTemplate),
    m_planetAppearanceTemplate(planetAppearanceTemplate),
    m_surfaceShader(planetAppearanceTemplate->fetchSurfaceShader()),
    m_surfaceTransform(),
    m_surfaceVertexBufferList(new VertexBufferList),
    m_surfaceLocalShaderPrimitiveList(new LocalShaderPrimitiveList),
    m_cloudShader(planetAppearanceTemplate->fetchCloudShader()),
    m_cloudTransform(),
    m_cloudVertexBufferList(nullptr),
    m_cloudLocalShaderPrimitiveList(nullptr),
    m_haloShader(planetAppearanceTemplate->fetchHaloShader()),
    m_haloVertexBuffer(nullptr),
    m_localShaderPrimitiveHalo(nullptr),
    m_sphere(planetAppearanceTemplate->getSphere()),
    m_dpvsObject(nullptr)
{
    createVertexBuffers(planetAppearanceTemplate->getSurfaceRadius(), planetAppearanceTemplate->getSurfaceUScaleMAIN(), planetAppearanceTemplate->getSurfaceVScaleMAIN(),
                        planetAppearanceTemplate->getSurfaceUScaleDETA(), planetAppearanceTemplate->getSurfaceVScaleDETA(), m_surfaceVertexBufferList);

    if (m_cloudShader)
    {
        m_cloudVertexBufferList = new VertexBufferList;
        createVertexBuffers(planetAppearanceTemplate->getCloudRadius(), planetAppearanceTemplate->getCloudUScaleMAIN(), planetAppearanceTemplate->getCloudVScaleMAIN(), 0.0f, 0.0f,
                            m_cloudVertexBufferList);
        m_cloudLocalShaderPrimitiveList = new LocalShaderPrimitiveList;
    }

    const unsigned numberOfLatitudeLines = static_cast<unsigned>(planetAppearanceTemplate->getNumberOfLatitudeLines());
    for (unsigned i = 0; i < numberOfLatitudeLines; ++i)
    {
        m_surfaceLocalShaderPrimitiveList->push_back(new LocalShaderPrimitive(*this, m_surfaceTransform, *m_surfaceShader, *(*m_surfaceVertexBufferList)[i]));
        if (m_cloudShader)
            m_cloudLocalShaderPrimitiveList->push_back(new LocalShaderPrimitive(*this, m_cloudTransform, *m_cloudShader, *(*m_cloudVertexBufferList)[i]));
    }

    if (m_haloShader)
    {
        VertexBufferFormat format;
        format.setFlags(0x1105);                                  // position | normal | one 2d texture set
        m_haloVertexBuffer = new StaticVertexBuffer(format, 4);
        m_haloVertexBuffer->lock();
        {
            const float haloRadius = planetAppearanceTemplate->getSurfaceRadius() * planetAppearanceTemplate->getHaloScale();
            const float negativeHaloRadius = -haloRadius;
            VertexBufferReadWriteIterator v = m_haloVertexBuffer->begin();
            v.setPosition(haloRadius, negativeHaloRadius, 0.0f);
            v.setNormal(0.0f, 0.0f, -1.0f);
            v.setTextureCoordinates(0, 0.0f, 1.0f);
            ++v;
            v.setPosition(negativeHaloRadius, negativeHaloRadius, 0.0f);
            v.setNormal(0.0f, 0.0f, -1.0f);
            v.setTextureCoordinates(0, 1.0f, 1.0f);
            ++v;
            v.setPosition(negativeHaloRadius, haloRadius, 0.0f);
            v.setNormal(0.0f, 0.0f, -1.0f);
            v.setTextureCoordinates(0, 1.0f, 0.0f);
            ++v;
            v.setPosition(haloRadius, haloRadius, 0.0f);
            v.setNormal(0.0f, 0.0f, -1.0f);
            v.setTextureCoordinates(0, 0.0f, 0.0f);
        }
        m_haloVertexBuffer->unlock();
        m_localShaderPrimitiveHalo = new LocalShaderPrimitiveHalo(*this, *m_haloShader, *m_haloVertexBuffer);
    }

    m_dpvsObject = ClientObjectDpvs::createSphereObject(this, m_sphere.getRadius());
}

PlanetAppearance::~PlanetAppearance()
{
    m_surfaceShader->release();
    for (VertexBufferList::iterator i = m_surfaceVertexBufferList->begin(); i != m_surfaceVertexBufferList->end(); ++i)
        delete *i;
    m_surfaceVertexBufferList->clear();
    delete m_surfaceVertexBufferList;
    for (LocalShaderPrimitiveList::iterator i = m_surfaceLocalShaderPrimitiveList->begin(); i != m_surfaceLocalShaderPrimitiveList->end(); ++i)
        delete *i;
    m_surfaceLocalShaderPrimitiveList->clear();
    delete m_surfaceLocalShaderPrimitiveList;

    if (m_cloudShader)
    {
        m_cloudShader->release();
        for (VertexBufferList::iterator i = m_cloudVertexBufferList->begin(); i != m_cloudVertexBufferList->end(); ++i)
            delete *i;
        m_cloudVertexBufferList->clear();
        delete m_cloudVertexBufferList;
        m_cloudVertexBufferList = nullptr;
        for (LocalShaderPrimitiveList::iterator i = m_cloudLocalShaderPrimitiveList->begin(); i != m_cloudLocalShaderPrimitiveList->end(); ++i)
            delete *i;
        m_cloudLocalShaderPrimitiveList->clear();
        delete m_cloudLocalShaderPrimitiveList;
        m_cloudLocalShaderPrimitiveList = nullptr;
    }

    if (m_haloShader)
    {
        m_haloShader->release();
        delete m_haloVertexBuffer;
        m_haloVertexBuffer = nullptr;
        delete m_localShaderPrimitiveHalo;
        m_localShaderPrimitiveHalo = nullptr;
    }
    ClientObjectDpvs::release(m_dpvsObject);
}

const Sphere *PlanetAppearance::getSphere() const { return &m_sphere; }

// every ring is a triangle strip  (top vertex, bottom vertex) per longitude step; the lower hemisphere is the mirrored upper one.
void PlanetAppearance::createVertexBuffers(float radius, float uScaleMAIN, float vScaleMAIN, float uScaleDETA, float vScaleDETA, VertexBufferList *vertexBufferList) const
{
    const int numberOfLatitudeLines = m_planetAppearanceTemplate->getNumberOfLatitudeLines();
    const int numberOfLongitudeLines = m_planetAppearanceTemplate->getNumberOfLatitudeLines();     // the original asks the latitude count twice
    for (int i = 0; i < numberOfLatitudeLines; ++i)
        vertexBufferList->push_back(nullptr);

    const float vertDeltaRad = SharedMath::PI / static_cast<float>(numberOfLatitudeLines);          // lines
    const float horzDeltaRad = SharedMath::PI_TIMES_2 / static_cast<float>(numberOfLongitudeLines);  // lines
    const bool hasSecondUvSet = uScaleDETA > 0.0f && vScaleDETA > 0.0f;
    const float oneOverPi = 1.0f / SharedMath::PI;

    for (int r = 0; r < numberOfLatitudeLines / 2; ++r)
    {
        const float vertAngleTopRad = static_cast<float>(r) * vertDeltaRad;
        const float vertAngleBottomRad = static_cast<float>(r + 1) * vertDeltaRad;
        const float yTopU = SkyMath::cosF(vertAngleTopRad);
        const float yBottomU = SkyMath::cosF(vertAngleBottomRad);
        const float vTop = oneOverPi * vertAngleTopRad;
        const float vBottom = oneOverPi * vertAngleBottomRad;

        const int topIndex = r;
        const int bottomIndex = (numberOfLatitudeLines - 1) - r;
        VertexBufferFormat format;
        format.setPosition();
        format.setNormal();
        format.setNumberOfTextureCoordinateSets(hasSecondUvSet ? 2 : 1);
        format.setTextureCoordinateSetDimension(0, 2);
        if (hasSecondUvSet)
            format.setTextureCoordinateSetDimension(1, 2);
        StaticVertexBuffer *const top = new StaticVertexBuffer(format, numberOfLatitudeLines * 2 + 2);
        (*vertexBufferList)[static_cast<size_t>(topIndex)] = top;
        StaticVertexBuffer *const bottom = new StaticVertexBuffer(format, numberOfLatitudeLines * 2 + 2);
        (*vertexBufferList)[static_cast<size_t>(bottomIndex)] = bottom;
        top->lock();
        bottom->lock();
        {
            VertexBufferReadWriteIterator rv0 = top->begin();
            VertexBufferReadWriteIterator rv1 = bottom->begin();

            // the products that do not depend on the longitude (the instruction sequence keeps them rounded to a float where they are stored)
            const float posYTop = yTopU * radius;
            const float posYBottom = yBottomU * radius;
            const float v1Top = 1.0f - vTop;
            const float v1Bottom = 1.0f - vBottom;

            for (int j = 0; j <= numberOfLongitudeLines; ++j)
            {
                const float horzAngleRad = static_cast<float>(j) * horzDeltaRad;
                const float xTopU = SkyMath::sinTimesSin(vertAngleTopRad, horzAngleRad);
                const float zTopU = SkyMath::sinTimesCos(vertAngleTopRad, horzAngleRad);
                const float xBottomU = SkyMath::sinTimesSin(vertAngleBottomRad, horzAngleRad);
                const float zBottomU = SkyMath::sinTimesCos(vertAngleBottomRad, horzAngleRad);
                float u = 1.0f - horzAngleRad / SharedMath::PI_TIMES_2;

                // top ring, upper vertex
                rv0.setPosition(xTopU * radius, posYTop, zTopU * radius);
                rv0.setNormal(xTopU, yTopU, zTopU);
                rv0.setTextureCoordinates(0, uScaleMAIN * u, vTop * vScaleMAIN);
                if (hasSecondUvSet)
                    rv0.setTextureCoordinates(1, u * uScaleDETA, vTop * vScaleDETA);
                ++rv0;
                // top ring, lower vertex
                rv0.setPosition(xBottomU * radius, posYBottom, zBottomU * radius);
                rv0.setNormal(xBottomU, yBottomU, zBottomU);
                rv0.setTextureCoordinates(0, uScaleMAIN * u, vBottom * vScaleMAIN);
                if (hasSecondUvSet)
                    rv0.setTextureCoordinates(1, uScaleDETA * u, vBottom * vScaleDETA);
                ++rv0;

                // mirrored ring: the point reflections of the lower and the upper vertex, u shifted by half a turn
                u = u - 0.5f;
                rv1.setPosition(-(xBottomU * radius), -posYBottom, -(zBottomU * radius));
                rv1.setNormal(-xBottomU, -yBottomU, -zBottomU);
                rv1.setTextureCoordinates(0, uScaleMAIN * u, v1Bottom * vScaleMAIN);
                if (hasSecondUvSet)
                    rv1.setTextureCoordinates(1, u * uScaleDETA, v1Bottom * vScaleDETA);
                ++rv1;
                rv1.setPosition(-(xTopU * radius), -posYTop, -(zTopU * radius));
                rv1.setNormal(-xTopU, -yTopU, -zTopU);
                rv1.setTextureCoordinates(0, uScaleMAIN * u, v1Top * vScaleMAIN);
                if (hasSecondUvSet)
                    rv1.setTextureCoordinates(1, u * uScaleDETA, v1Top * vScaleDETA);
                ++rv1;
            }
        }
        top->unlock();
        bottom->unlock();
    }
}

DPVS::Object *PlanetAppearance::getDpvsObject() const { return m_dpvsObject; }

void PlanetAppearance::render() const
{
    for (LocalShaderPrimitiveList::const_iterator i = m_surfaceLocalShaderPrimitiveList->begin(); i != m_surfaceLocalShaderPrimitiveList->end(); ++i)
        ShaderPrimitiveSorter::add(**i, 0);
    if (m_cloudShader)
    {
        for (LocalShaderPrimitiveList::const_iterator i = m_cloudLocalShaderPrimitiveList->begin(); i != m_cloudLocalShaderPrimitiveList->end(); ++i)
            ShaderPrimitiveSorter::add(**i, 0);
    }
    if (m_haloShader)
        ShaderPrimitiveSorter::add(*m_localShaderPrimitiveHalo, 0);
}

float PlanetAppearance::alter(float elapsedTime)
{
    m_surfaceTransform.yaw_l(m_planetAppearanceTemplate->getSurfaceRotationRate() * elapsedTime);
    m_cloudTransform.yaw_l(m_planetAppearanceTemplate->getCloudRotationRate() * elapsedTime);
    return 0.0f;                                                                                     // AlterResult::cms_alterNextFrame
}

void PlanetAppearance::setHaloScale(float haloScale)
{
    if (m_localShaderPrimitiveHalo)
        m_localShaderPrimitiveHalo->setHaloScale(haloScale);
}

void PlanetAppearance::setHaloRoll(float haloRoll)
{
    if (m_localShaderPrimitiveHalo)
        m_localShaderPrimitiveHalo->setHaloRoll(haloRoll);
}

int PlanetAppearance::getNumberOfSurfacePrimitives() const { return static_cast<int>(m_surfaceLocalShaderPrimitiveList->size()); }
const ShaderPrimitive *PlanetAppearance::getSurfacePrimitive(int index) const { return (*m_surfaceLocalShaderPrimitiveList)[static_cast<size_t>(index)]; }
int PlanetAppearance::getNumberOfCloudPrimitives() const { return m_cloudLocalShaderPrimitiveList ? static_cast<int>(m_cloudLocalShaderPrimitiveList->size()) : 0; }
const ShaderPrimitive *PlanetAppearance::getCloudPrimitive(int index) const { return (*m_cloudLocalShaderPrimitiveList)[static_cast<size_t>(index)]; }
const ShaderPrimitive *PlanetAppearance::getHaloPrimitive() const { return m_localShaderPrimitiveHalo; }
const StaticVertexBuffer *PlanetAppearance::getSurfaceVertexBuffer(int index) const { return (*m_surfaceVertexBufferList)[static_cast<size_t>(index)]; }
const StaticVertexBuffer *PlanetAppearance::getCloudVertexBuffer(int index) const { return m_cloudVertexBufferList ? (*m_cloudVertexBufferList)[static_cast<size_t>(index)] : nullptr; }
const StaticVertexBuffer *PlanetAppearance::getHaloVertexBuffer() const { return m_haloVertexBuffer; }
