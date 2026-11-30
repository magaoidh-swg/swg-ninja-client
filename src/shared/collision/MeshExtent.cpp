// MeshExtent.cpp -- see MeshExtent.h.
#include "MeshExtent.h"

#include "CollisionIff.h"
#include "Containment3d.h"
#include "ExtentList.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_CMSH = TAG(C, M, S, H);
    const Tag TAG_0000 = TAG_STR("0000");
}

SWG_ORIGINAL_LAYOUT(sizeof(MeshExtent) == 0x38, "MeshExtent is 0x38 bytes on the 32-bit client");

void MeshExtent::install()
{
    ExtentList::assignBinding(TAG_CMSH, MeshExtent::create);
}

void MeshExtent::remove() {}

Extent *MeshExtent::create(Iff &iff)
{
    MeshExtent *extent = new MeshExtent();
    extent->load(iff);
    return extent;
}

SimpleCollisionMesh *MeshExtent::createMesh(IndexedTriangleList *list)
{
    if (!list)
        return new SimpleCollisionMesh();
    return new SimpleCollisionMesh(list);
}

MeshExtent::MeshExtent() : Extent(ET_Mesh), m_mesh(nullptr), m_box()
{
    m_mesh = createMesh(nullptr);
}

MeshExtent::MeshExtent(IndexedTriangleList *list) : Extent(ET_Mesh), m_mesh(nullptr), m_box()
{
    m_mesh = createMesh(list);
}

MeshExtent::MeshExtent(SimpleCollisionMesh *mesh) : Extent(ET_Mesh), m_mesh(mesh), m_box() {}

MeshExtent::~MeshExtent()
{
    delete m_mesh;
    m_mesh = nullptr;
}

void MeshExtent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_CMSH);
    if (iff.getCurrentName() == TAG_0000)
        load_0000(iff);
    else
        Fatal("MeshExtent::load - unsupported format");
    CollisionIff::exitForm(iff);
    updateBounds();
}

void MeshExtent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    m_mesh->read(iff);
    CollisionIff::exitForm(iff);
}

// FORM CMSH > 0000 > mesh->write.  UNIMPLEMENTED: the Iff is read-only.
void MeshExtent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: MeshExtent::write: Iff writing is not part of the reconstruction");
}

bool MeshExtent::contains(const Vector &) const
{
    return false;
}

bool MeshExtent::contains(const Vector &, const Vector &) const
{
    return false;
}

bool MeshExtent::realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    return m_mesh->intersect(begin, end, surfaceNormal, time);
}

Range MeshExtent::rangedIntersect(const Line3d &line) const
{
    return m_mesh->intersectRange(line);
}

Range MeshExtent::rangedIntersect(const Ray3d &ray) const
{
    return m_mesh->intersectRange(ray);
}

Range MeshExtent::rangedIntersect(const Segment3d &segment) const
{
    return m_mesh->intersectRange(segment);
}

void MeshExtent::drawDebugShapes(DebugShapeRenderer *) const {}

// a new extent around a clone of the mesh.  Like the original, the bounds of the new extent are NOT recomputed
// does not call updateBounds: they stay empty until copy/transform/setMesh run.
BaseExtent *MeshExtent::clone() const
{
    return new MeshExtent(m_mesh->clone());
}

// the mesh data and the cached bounds of the source
void MeshExtent::copy(const BaseExtent *source)
{
    const MeshExtent *other = static_cast<const MeshExtent *>(source);
    m_mesh->assignMesh(other->m_mesh);
    m_sphere = other->m_sphere;
    m_box = other->m_box;
}

void MeshExtent::transform(const BaseExtent *source, const Transform &tform, float scale)
{
    const MeshExtent *other = static_cast<const MeshExtent *>(source);
    m_mesh->transform(other->m_mesh, tform, scale);
    updateBounds();
}

// bounds of the vertex list
void MeshExtent::updateBounds()
{
    m_mesh->calcBounds();
    const std::vector<Vector> &vertices = m_mesh->getMesh()->getVertices();
    m_sphere = Containment3d::EncloseSphere(vertices);
    m_box = Containment3d::EncloseABox(vertices);
}

AxialBox MeshExtent::getBoundingBox() const
{
    return m_box;
}

Sphere MeshExtent::getBoundingSphere() const
{
    return m_sphere;
}

void MeshExtent::setMesh(IndexedTriangleList *list)
{
    m_mesh->setMesh(list);
    updateBounds();
}
