// DynamicMeshAppearance.cpp -- see DynamicMeshAppearance.h.
#include "DynamicMeshAppearance.h"

#include "AppearanceTemplateList.h"
#include "ClientObjectServices.h"
#include "CollisionInfo.h"
#include "ComponentAppearance.h"
#include "CrcString.h"
#include "DebugFlags.h"
#include "DetailAppearance.h"
#include "Extent.h"
#include "Fatal.h"
#include "Hardpoint.h"
#include "MeshAppearance.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectList.h"
#include "Plane.h"
#include "RenderWorld.h"
#include "Shader.h"
#include "ShaderPrimitiveSet.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "X87Precision.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/VertexBufferDescriptor.h"

#include <cstring>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    bool s_flagsRegistered = false;
    bool s_showSplitEdge = false;
    bool s_showSpheresPrimitives = false;
    bool s_showSpheresAppearances = false;
    bool s_showOriginsAppearances = false;
    int s_detailLevelBias = 2;

    const char *const cs_section = "ClientObject/DynamicMeshAppearance";
    const char *const cs_trailingDamage = "appearance/pt_ship_trailing_damage_5.prt";
    const size_t cs_reservedEdges = 1000;                                               // the 24000 byte reserve

    void registerFlags()
    {
        if (!s_flagsRegistered)
        {
            s_flagsRegistered = true;
            DebugFlags::registerFlag(s_showSplitEdge, cs_section, "showSplitEdge");
            DebugFlags::registerFlag(s_showSpheresPrimitives, cs_section, "showSpheresPrimitives");
            DebugFlags::registerFlag(s_showSpheresAppearances, cs_section, "showSpheresAppearances");
            DebugFlags::registerFlag(s_showOriginsAppearances, cs_section, "showOriginsAppearances");
        }
    }

    const Vector &readPosition(const uint8_t *vertex, const VertexBufferDescriptor &descriptor)
    {
        return *reinterpret_cast<const Vector *>(vertex + descriptor.offsetPosition);
    }

    // (max - min) * (1 / 2), then the length ((y*y + z*z) + x*x)
    float halfDiagonal(const AxialBox &box)
    {
        const X87::Rounder r;
        const float dx = F(r(D(box.getMax().x) - box.getMin().x));
        const float dy = F(r(D(box.getMax().y) - box.getMin().y));
        const float dz = F(r(D(box.getMax().z) - box.getMin().z));
        const float inverse = F(r(1.0 / 2.0));
        const float hx = F(r(D(inverse) * dx));
        const float hy = F(r(D(inverse) * dy));
        const float hz = F(r(D(inverse) * dz));
        return F(r(std::sqrt(r(r(r(D(hy) * hy) + r(D(hz) * hz)) + r(D(hx) * hx)))));
    }
}

// ======================================================================================================================================
// LocalShaderPrimitive
// ======================================================================================================================================

DynamicMeshAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const DynamicMeshAppearance &owner, MeshSplitter::PrimitiveData *data)
    : ShaderPrimitive(), m_owner(&owner), m_center(0.0f, 0.0f, 0.0f), m_radius(0.0f), m_extent(), m_data(data)
{
    m_extent.setBox(MeshSplitter::computeBox(*m_data->getVertexBuffer()));
    m_radius = m_extent.getRadius();                                                      // BoxExtent slot 15
    m_center = m_extent.getCenter();                                                      // BoxExtent slot 14
}

DynamicMeshAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    delete m_data;                                                                        // operator delete
    m_data = 0;
}

// Shader slot 4
float DynamicMeshAppearance::LocalShaderPrimitive::alter(float time)
{
    return m_data->getShader()->alter(time);
}

// Shader slot 5
const StaticShader &DynamicMeshAppearance::LocalShaderPrimitive::prepareToView() const
{
    return m_data->getShader()->prepareToView();
}

// the translation of the owner's appearance-to-world transform
const Vector DynamicMeshAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner->getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

// dx is stored as a float, dy / dz stay in registers; (dz*dz + dy*dy) + dx*dx
float DynamicMeshAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    const Transform &transform = m_owner->getTransform_w();
    const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
    const X87::Rounder r;
    const float dx = F(r(D(transform.matrix[0][3]) - camera.x));
    const double dy = r(D(transform.matrix[1][3]) - camera.y);
    const double dz = r(D(transform.matrix[2][3]) - camera.z);
    return F(r(r(r(dz * dz) + r(dy * dy)) + r(D(dx) * dx)));
}

// the vertex buffer's sort key (slot 3)
int DynamicMeshAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const
{
    return m_data->getVertexBuffer()->getSortKey();
}

// the owner's transform with a unit scale (Vector::xyz111), then the two buffers
void DynamicMeshAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    Graphics::setObjectToWorldTransformAndScale(m_owner->getTransform_w(), Vector::xyz111);
    Graphics::setVertexBuffer(*m_data->getVertexBuffer());
    Graphics::setIndexBuffer(*m_data->getIndexBuffer());
}

// the pieces are open meshes, so both sides are drawn
void DynamicMeshAppearance::LocalShaderPrimitive::draw() const
{
    const GlCullMode cullMode = Graphics::getCullMode();
    Graphics::setCullMode(GCM_none);
    Graphics::drawIndexedTriangleList();
    Graphics::setCullMode(cullMode);
}

// the segment against the box, then (for a collidable shader) against every triangle; the nearest hit inside its triangle wins
bool DynamicMeshAppearance::LocalShaderPrimitive::collide(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const
{
    if (!m_extent.intersect(start_o, end_o))
        return false;
    result.m_point = end_o;
    bool hit = false;
    if (!m_data->getShader()->getShaderTemplate().isCollidable())                         // ShaderTemplate slot 5
        return hit;
    if (!m_extent.intersect(start_o, result.m_point))
        return hit;

    const X87::Rounder r;
    const StaticVertexBuffer &vertexBuffer = *m_data->getVertexBuffer();
    const StaticIndexBuffer &indexBuffer = *m_data->getIndexBuffer();
    vertexBuffer.lockReadOnly();
    indexBuffer.lockReadOnly();
    const VertexBufferDescriptor &descriptor = vertexBuffer.getVertexDescriptor();
    const uint8_t *const data = static_cast<const uint8_t *>(vertexBuffer.beginReadOnly().getDataPointer());
    const Index *indices = indexBuffer.beginReadOnly();
    const int triangles = indexBuffer.getNumberOfIndices() / 3;
    for (int t = 0; t < triangles; ++t, indices += 3)
    {
        const Vector &p0 = readPosition(data + static_cast<int>(descriptor.vertexSize) * static_cast<int>(indices[0]), descriptor);
        const Vector &p1 = readPosition(data + static_cast<int>(descriptor.vertexSize) * static_cast<int>(indices[1]), descriptor);
        const Vector &p2 = readPosition(data + static_cast<int>(descriptor.vertexSize) * static_cast<int>(indices[2]), descriptor);
        const Vector a(F(r(D(p1.x) - p0.x)), F(r(D(p1.y) - p0.y)), F(r(D(p1.z) - p0.z)));
        const Vector b(F(r(D(p0.x) - p2.x)), F(r(D(p0.y) - p2.y)), F(r(D(p0.z) - p2.z)));
        const Vector cross(F(r(r(D(a.z) * b.y) - r(D(a.y) * b.z))), F(r(r(D(b.z) * a.x) - r(D(a.z) * b.x))), F(r(r(D(a.y) * b.x) - r(D(b.y) * a.x))));
        const Vector normal(F(r(D(cross.x) * 100.0f)), F(r(D(cross.y) * 100.0f)), F(r(D(cross.z) * 100.0f)));
        // the plane distance: ((p0.z * n.z + p0.y * n.y) + p0.x * n.x), negated
        const float d = F(-r(r(r(D(p0.z) * normal.z) + r(D(p0.y) * normal.y)) + r(D(p0.x) * normal.x)));
        const Plane plane(normal, d);
        Vector intersection;
        if (!plane.findIntersection(start_o, result.m_point, intersection))
            continue;
        // every difference stays in a register except the z of the current one (stored); (z*z + y*y) + x*x for both, fcompp
        const double ex = r(D(start_o.x) - result.m_point.x);
        const double ey = r(D(start_o.y) - result.m_point.y);
        const float ez = F(r(D(start_o.z) - result.m_point.z));
        const double hx = r(D(start_o.x) - intersection.x), hy = r(D(start_o.y) - intersection.y), hz = r(D(start_o.z) - intersection.z);
        const double hitDistance = r(r(r(hz * hz) + r(hy * hy)) + r(hx * hx));
        const double currentDistance = r(r(r(D(ez) * ez) + r(ey * ey)) + r(ex * ex));
        if (hitDistance < currentDistance && intersection.inPolygon(p0, p1, p2))
        {
            hit = true;
            Vector surfaceNormal = normal;
            surfaceNormal.normalize();
            result.m_point = intersection;
            result.m_normal = surfaceNormal;
        }
    }
    vertexBuffer.unlock();
    indexBuffer.unlock();
    return hit;
}

// ======================================================================================================================================
// DynamicMeshAppearance
// ======================================================================================================================================

void DynamicMeshAppearance::setDetailLevelBias(int bias) { s_detailLevelBias = bias; }
int DynamicMeshAppearance::getDetailLevelBias() { return s_detailLevelBias; }
bool DynamicMeshAppearance::getShowSplitEdge() { registerFlags(); return s_showSplitEdge; }

DynamicMeshAppearance::DynamicMeshAppearance(PrimitiveDataList &primitives)
    : Appearance(0),
      m_sphere(),
      m_boxExtent(),
      m_dpvsObject(0),
      m_localShaderPrimitives(),
      m_splitEdges(new MeshSplitter::EdgeList),
      m_alpha(1.0f),
      m_hardpoints(new std::vector<const Hardpoint *>),
      m_splitCenter(0.0f, 0.0f, 0.0f)
{
    registerFlags();
    m_localShaderPrimitives.reserve(primitives.size());
    for (PrimitiveDataList::const_iterator it = primitives.begin(); it != primitives.end(); ++it)
        m_localShaderPrimitives.push_back(new LocalShaderPrimitive(*this, *it));        // 0x50 bytes in the original
    primitives.clear();                                                                   // end = begin (the caller's list no longer owns them)
    computeSphereAndBox();
    createExtentAndDpvsObject();
}

DynamicMeshAppearance::~DynamicMeshAppearance()
{
    for (std::vector<LocalShaderPrimitive *>::iterator it = m_localShaderPrimitives.begin(); it != m_localShaderPrimitives.end(); ++it)
        delete *it;
    m_localShaderPrimitives.clear();
    delete m_splitEdges;
    m_splitEdges = 0;
    delete m_hardpoints;
    m_hardpoints = 0;
    ClientObjectDpvs::release(m_dpvsObject);                                              // DPVS::ReferenceCount::release
    m_dpvsObject = 0;
}

// the union of the primitives' boxes; the sphere around it (center (max + min) / 2, radius |(max - min) / 2|)
void DynamicMeshAppearance::computeSphereAndBox()
{
    AxialBox box;
    for (std::vector<LocalShaderPrimitive *>::const_iterator it = m_localShaderPrimitives.begin(); it != m_localShaderPrimitives.end(); ++it)
        box.add((*it)->getExtent().getBox());                                             // the primitive's BoxExtent + 0x1c

    const X87::Rounder r;
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const float dx = F(r(D(mx.x) - mn.x)), dy = F(r(D(mx.y) - mn.y)), dz = F(r(D(mx.z) - mn.z));
    const float hx = F(r(D(dx) * 0.5f)), hy = F(r(D(dy) * 0.5f)), hz = F(r(D(dz) * 0.5f));
    const double sx = r(D(mx.x) + mn.x);
    const double sy = r(D(mx.y) + mn.y);
    const float sz = F(r(D(mx.z) + mn.z));
    const Vector center(F(r(sx * 0.5f)), F(r(sy * 0.5f)), F(r(D(sz) * 0.5f)));
    const float radius = F(r(std::sqrt(r(r(r(D(hz) * hz) + r(D(hy) * hy)) + r(D(hx) * hx)))));
    m_sphere = Sphere(center, radius);
    m_boxExtent.setBox(box);
}

// an Extent of the sphere (operator new 0x1c), fetched into the appearance; the DPVS object of a sphere model
void DynamicMeshAppearance::createExtentAndDpvsObject()
{
    Extent *const extent = new Extent();
    extent->setSphere(m_sphere);
    setExtent(ObjectExternals::hooks().extentFetch(extent));                              // slot 6 with ExtentList::fetch
    DPVS::Model *const model = ClientObjectDpvs::createSphereModel(*getSphere());
    m_dpvsObject = ClientObjectDpvs::createObject(this, model);
    ClientObjectDpvs::release(model);
}

const Sphere *DynamicMeshAppearance::getSphere() const
{
    return &m_sphere;
}

DPVS::Object *DynamicMeshAppearance::getDpvsObject() const
{
    return m_dpvsObject;
}

bool DynamicMeshAppearance::implementsCollide() const
{
    return true;
}

AxialBox DynamicMeshAppearance::getTangibleExtent() const
{
    return m_boxExtent.getBox();
}

// With an alpha below 1 the primitives are faded (the opaque and the alpha passes with that alpha).
void DynamicMeshAppearance::render() const
{
    for (std::vector<LocalShaderPrimitive *>::const_iterator it = m_localShaderPrimitives.begin(); it != m_localShaderPrimitives.end(); ++it)
    {
        if (1.0f <= m_alpha)
            ShaderPrimitiveSorter::add(**it);
        else
            ShaderPrimitiveSorter::addWithAlphaFadeOpacity(**it, true, m_alpha, true, m_alpha);
    }
}

bool DynamicMeshAppearance::collide(const Vector &start_o, const Vector &end_o, const void *collideParametersPointer, void *collisionInfoPointer) const
{
    const CollideParameters &collideParameters = *static_cast<const CollideParameters *>(collideParametersPointer);
    CollisionInfo &result = *static_cast<CollisionInfo *>(collisionInfoPointer);
    const Extent *const extent = getExtent();
    if (collideParameters.getQuality() == CollideParameters::Q_low)                       // 2: the extent only
    {
        if (!extent)
            return false;
        Vector normal(0.0f, 0.0f, 0.0f);
        float time = 0.0f;
        if (!extent->intersect(start_o, end_o, &normal, &time))
            return false;
        const X87::Rounder r;
        result.m_point = Vector(F(r(r(r(D(end_o.x) - start_o.x) * time) + start_o.x)), F(r(r(r(D(end_o.y) - start_o.y) * time) + start_o.y)),
                                F(r(r(r(D(end_o.z) - start_o.z) * time) + start_o.z)));
        result.m_normal = normal;
        result.m_time = time;
        return true;
    }
    if (!extent || !extent->intersect(start_o, end_o))
        return false;
    for (std::vector<LocalShaderPrimitive *>::const_iterator it = m_localShaderPrimitives.begin(); it != m_localShaderPrimitives.end(); ++it)
        if ((*it)->collide(start_o, end_o, result))                                       // LocalShaderPrimitive slot 14: the first primitive hit
            return true;
    return false;
}

int DynamicMeshAppearance::getHardpointCount() const
{
    return m_hardpoints ? static_cast<int>(m_hardpoints->size()) : 0;
}

int DynamicMeshAppearance::getHardpointIndex(const CrcString &hardpointName, bool optional) const
{
    if (m_hardpoints)
    {
        int index = 0;
        for (std::vector<const Hardpoint *>::const_iterator it = m_hardpoints->begin(); it != m_hardpoints->end(); ++it, ++index)
            if ((*it)->getName() == hardpointName)
                return index;
    }
    if (!optional)
        Fatal("DynamicMeshAppearance::getHardpointIndex failed for hardpoint [%s]", hardpointName.getString());
    return -1;
}

const Hardpoint &DynamicMeshAppearance::getHardpoint(int index) const
{
    return *(*m_hardpoints)[static_cast<size_t>(index)];
}

// the hardpoint's transform scaled by the appearance's scale
bool DynamicMeshAppearance::findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const
{
    const int index = getHardpointIndex(hardpointName, true);
    if (index < 0)
        return false;
    Transform scale;
    const Vector &factors = getScale();
    scale.matrix[0][0] = factors.x;
    scale.matrix[1][1] = factors.y;
    scale.matrix[2][2] = factors.z;
    hardpointTransform.multiply(scale, getHardpoint(index).getTransform());                // Transform::multiply
    return true;
}

// ======================================================================================================================================
// the splits
// ======================================================================================================================================

DynamicMeshAppearance *DynamicMeshAppearance::create(PrimitiveDataList &primitives, const MeshSplitter::EdgeList &edges, const Vector &edgeCenter)
{
    DynamicMeshAppearance *const appearance = new DynamicMeshAppearance(primitives);     // 0xc0 bytes in the original
    if (s_showSplitEdge)                                                                  // the edges are kept for the debug display
        appearance->setSplitEdges(edges);
    appearance->setSplitCenter(edgeCenter);                                               // +0xb4 .. +0xbc
    return appearance;
}

bool DynamicMeshAppearance::splitShaderPrimitiveSet(const ShaderPrimitiveSet &shaderPrimitiveSet, const Plane &plane, const Vector &jitter,
                                                    DynamicMeshAppearance *&front, DynamicMeshAppearance *&back)
{
    PrimitiveDataList frontPrimitives;
    PrimitiveDataList backPrimitives;
    MeshSplitter::EdgeList edges;
    edges.reserve(cs_reservedEdges);
    const int count = shaderPrimitiveSet.getNumberOfLocalShaderPrimitives();
    for (int i = 0; i < count; ++i)
    {
        static_cast<void>(shaderPrimitiveSet.getShaderTemplate(i));                       // the result is not used
        StaticVertexBuffer *const vertexBuffer = const_cast<StaticVertexBuffer *>(shaderPrimitiveSet.getVertexBuffer(i));
        StaticIndexBuffer *const indexBuffer = const_cast<StaticIndexBuffer *>(shaderPrimitiveSet.getIndexBuffer(i));
        const Shader *const shader = shaderPrimitiveSet.getShader(i);
        if (shader && vertexBuffer && indexBuffer)
        {
            MeshSplitter::PrimitiveData *frontData = 0;
            MeshSplitter::PrimitiveData *backData = 0;
            MeshSplitter::split(jitter, plane, *shader, *vertexBuffer, *indexBuffer, frontData, backData, edges);
            if (frontData)
                frontPrimitives.push_back(frontData);
            if (backData)
                backPrimitives.push_back(backData);
        }
    }
    const Vector edgeCenter = MeshSplitter::computeEdgeCenter(edges);
    if (!frontPrimitives.empty())
        front = create(frontPrimitives, edges, edgeCenter);
    if (!backPrimitives.empty())
        back = create(backPrimitives, edges, edgeCenter);
    return front != 0 || back != 0;
}

bool DynamicMeshAppearance::splitMeshAppearance(const MeshAppearance &mesh, const Plane &plane, const Vector &jitter, DynamicMeshAppearance *&front,
                                                DynamicMeshAppearance *&back)
{
    const ShaderPrimitiveSet *const shaderPrimitiveSet = mesh.getShaderPrimitiveSet();   // +0x54
    return shaderPrimitiveSet ? splitShaderPrimitiveSet(*shaderPrimitiveSet, plane, jitter, front, back) : false;
}

// a piece is cut again (the drawables of its primitives)
bool DynamicMeshAppearance::splitDynamicMeshAppearance(const DynamicMeshAppearance &dynamicMesh, const Plane &plane, const Vector &jitter,
                                                       DynamicMeshAppearance *&front, DynamicMeshAppearance *&back)
{
    PrimitiveDataList frontPrimitives;
    PrimitiveDataList backPrimitives;
    MeshSplitter::EdgeList edges;
    edges.reserve(cs_reservedEdges);
    for (std::vector<LocalShaderPrimitive *>::const_iterator it = dynamicMesh.m_localShaderPrimitives.begin(); it != dynamicMesh.m_localShaderPrimitives.end(); ++it)
    {
        const MeshSplitter::PrimitiveData *const data = (*it)->getPrimitiveData();
        if (data->getShader() && data->getVertexBuffer() && data->getIndexBuffer())
        {
            MeshSplitter::PrimitiveData *frontData = 0;
            MeshSplitter::PrimitiveData *backData = 0;
            MeshSplitter::split(jitter, plane, *data->getShader(), *data->getVertexBuffer(), *data->getIndexBuffer(), frontData, backData, edges);
            if (frontData)
                frontPrimitives.push_back(frontData);
            if (backData)
                backPrimitives.push_back(backData);
        }
    }
    const Vector edgeCenter = MeshSplitter::computeEdgeCenter(edges);
    if (!frontPrimitives.empty())
        front = create(frontPrimitives, edges, edgeCenter);
    if (!backPrimitives.empty())
        back = create(backPrimitives, edges, edgeCenter);
    return front != 0 || back != 0;
}

// the detail level the bias picks below the current one (clamped to the levels), else the next loaded one above it
bool DynamicMeshAppearance::splitDetailAppearance(DetailAppearance &detail, const Plane &plane, const Vector &jitter, Object *&frontObject, Object *&backObject,
                                                  DynamicMeshAppearance *&front, DynamicMeshAppearance *&back, float minimumTrailRadius)
{
    const int levels = detail.getNumberOfLevels();
    if (levels <= 0)
        return false;
    const int current = detail.getCurrentLevel();
    if (current < 0 || current >= levels)
        return false;
    int level = current - s_detailLevelBias;
    if (level < 0)
        level = 0;
    else if (level > levels - 1)
        level = levels - 1;
    for (; level < levels; ++level)
    {
        Appearance *const appearance = detail.getLevel(level);
        if (appearance && appearance->isLoaded())                                         // Appearance slot 1
            return splitAppearance(*appearance, plane, jitter, frontObject, backObject, front, back, minimumTrailRadius);
    }
    return false;
}

// every part of the component is cut (with the same plane); the pieces of the parts are children of a front and a back Object, placed like
// the part they came from
bool DynamicMeshAppearance::splitComponentAppearance(ComponentAppearance &component, const Plane &plane, const Vector &jitter, Object *&frontObject,
                                                     Object *&backObject, float minimumTrailRadius)
{
    ObjectList *const objectList = component.getObjectList();
    const int count = objectList->getNumberOfObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const part = const_cast<Object *>(objectList->getObject(i));
        Appearance *const partAppearance = part->getAppearance();                         // +0x28
        if (!partAppearance)
            continue;
        Object *frontPart = 0;
        Object *backPart = 0;
        DynamicMeshAppearance *frontAppearance = 0;
        DynamicMeshAppearance *backAppearance = 0;
        if (!splitAppearance(*partAppearance, plane, jitter, frontPart, backPart, frontAppearance, backAppearance, minimumTrailRadius))
            continue;
        if (frontAppearance)
        {
            frontPart = new Object();                                                     // 0xa0 bytes in the original
            frontPart->setAppearance(frontAppearance);
            attachTrailingDamage(*frontPart, -plane.getNormal(), minimumTrailRadius);
        }
        if (frontPart)
        {
            if (!frontObject)
                frontObject = new Object();
            frontObject->addChildObject_o(frontPart);
            frontPart->setTransform_o2p(part->getTransform_o2p());                        // the 12 floats of +0x50, positionAndRotationChanged (slot 22)
        }
        if (backAppearance)
        {
            backPart = new Object();
            backPart->setAppearance(backAppearance);
            attachTrailingDamage(*backPart, plane.getNormal(), minimumTrailRadius);
        }
        if (backPart)
        {
            if (!backObject)
                backObject = new Object();
            backObject->addChildObject_o(backPart);
            backPart->setTransform_o2p(part->getTransform_o2p());
        }
    }
    return frontObject != 0 || backObject != 0;
}

bool DynamicMeshAppearance::splitAppearance(Appearance &appearance, const Plane &plane, const Vector &jitter, Object *&frontObject, Object *&backObject,
                                            DynamicMeshAppearance *&front, DynamicMeshAppearance *&back, float minimumTrailRadius)
{
    if (const MeshAppearance *const mesh = dynamic_cast<const MeshAppearance *>(&appearance))
        return splitMeshAppearance(*mesh, plane, jitter, front, back);
    if (DetailAppearance *const detail = dynamic_cast<DetailAppearance *>(&appearance))
        return splitDetailAppearance(*detail, plane, jitter, frontObject, backObject, front, back, minimumTrailRadius);
    if (const DynamicMeshAppearance *const dynamicMesh = dynamic_cast<const DynamicMeshAppearance *>(&appearance))
        return splitDynamicMeshAppearance(*dynamicMesh, plane, jitter, front, back);
    if (ComponentAppearance *const component = static_cast<ComponentAppearance *>(appearance.asComponentAppearance()))   // Appearance slot 31
        return splitComponentAppearance(*component, plane, jitter, frontObject, backObject, minimumTrailRadius);
    return false;
}

bool DynamicMeshAppearance::splitAppearance(Appearance &appearance, const Plane &plane, const Vector &jitter, DynamicMeshAppearance *&front,
                                            DynamicMeshAppearance *&back, float minimumTrailRadius)
{
    Object *frontObject = 0;
    Object *backObject = 0;
    return splitAppearance(appearance, plane, jitter, frontObject, backObject, front, back, minimumTrailRadius);
}

void DynamicMeshAppearance::attachTrailingDamage(Object &piece, const Vector &normal, float minimumRadius)
{
    if (minimumRadius < 0.0f)                                                             // fcomp 0; test ah, 5; jnp: below 0 (an unordered value goes on)
        return;
    Appearance *const pieceAppearance = piece.getAppearance();                            // +0x28
    if (!pieceAppearance)
        return;
    const float radius = halfDiagonal(piece.getTangibleExtent());
    if (radius < minimumRadius)
        return;
    Appearance *const particle = AppearanceTemplateList::createAppearance(cs_trailingDamage);
    if (!particle)
        return;
    Object *const trail = new Object();
    trail->setAppearance(particle);

    // radius * 0.2 clamped to [1, 50] (fcom 1: below -> 1; fcom 50: above -> 50)
    const X87::Rounder r;
    float scale = F(r(D(radius) * 0.2f));
    if (scale < 1.0f)
        scale = 1.0f;
    else if (scale > 50.0f)
        scale = 50.0f;
    particle->setScale(Vector(scale, scale, scale));                                      // Appearance slot 18
    RenderWorld::addObjectNotifications(*trail);
    piece.addChildObject_o(trail);

    // the frame: J the normal, K a perpendicular of it, I = normal x perpendicular
    const Vector perpendicular = Vector::perpendicular(normal);
    const Vector i(F(r(r(D(normal.y) * perpendicular.z) - r(D(perpendicular.y) * normal.z))), F(r(r(D(perpendicular.x) * normal.z) - r(D(normal.x) * perpendicular.z))),
                   F(r(r(D(perpendicular.y) * normal.x) - r(D(perpendicular.x) * normal.y))));
    Transform frame;                                                                      // the identity written out
    frame.setLocalFrameIJK_p(i, normal, perpendicular);
    trail->setTransform_o2p(frame);
    if (const DynamicMeshAppearance *const dynamicMesh = dynamic_cast<const DynamicMeshAppearance *>(pieceAppearance))
        trail->move_p(dynamicMesh->getSplitCenter());
}
