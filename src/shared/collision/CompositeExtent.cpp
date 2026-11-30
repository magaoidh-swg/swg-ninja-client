// CompositeExtent.cpp -- see CompositeExtent.h.
#include "CompositeExtent.h"

#include "CollisionIff.h"
#include "Containment3d.h"
#include "ExtentList.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_CPST = TAG(C, P, S, T);
    const Tag TAG_0000 = TAG_STR("0000");
}

SWG_ORIGINAL_LAYOUT(sizeof(CompositeExtent) == 0x38, "CompositeExtent is 0x38 bytes (operator new(0x38))");

CompositeExtent::CompositeExtent(const ExtentType &type) : Extent(type), m_extents(new std::vector<BaseExtent *>()), m_box() {}

// every child is destroyed through its virtual destructor
CompositeExtent::~CompositeExtent()
{
    for (size_t i = 0; i < m_extents->size(); ++i)
    {
        delete (*m_extents)[i];
        (*m_extents)[i] = nullptr;
    }
    delete m_extents;
    m_extents = nullptr;
}

void CompositeExtent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_CPST);
    if (iff.getCurrentName() != TAG_0000)
        Fatal("CompositeExtent::load - unsupported format");
    else
        load_0000(iff);
    CollisionIff::exitForm(iff);
}

// write FORM CPST > 0000 > children.  UNIMPLEMENTED: the Iff is read-only.
void CompositeExtent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: CompositeExtent::write: Iff writing is not part of the reconstruction");
}

int CompositeExtent::getExtentCount() const
{
    return static_cast<int>(m_extents->size());
}

// std::vector::at (fatal "vector" on a bad index in the original)
BaseExtent *CompositeExtent::getExtent(int whichExtent)
{
    return m_extents->at(static_cast<size_t>(whichExtent));
}

const BaseExtent *CompositeExtent::getExtent(int whichExtent) const
{
    return m_extents->at(static_cast<size_t>(whichExtent));
}

void CompositeExtent::attachExtent(BaseExtent *newExtent)
{
    // The original pushes whatever ExtentList::create returned and then dereferences it in updateBounds; a FORM NULL
    // child (create returns 0) therefore crashes there.  A diagnosable Fatal replaces that crash.
    if (!newExtent)
        Fatal("CompositeExtent::attachExtent - null extent");
    m_extents->push_back(newExtent);
    updateBounds();
}

// release build: empty
void CompositeExtent::drawDebugShapes(DebugShapeRenderer *) const {}

void CompositeExtent::cloneChildren(CompositeExtent *destination) const
{
    for (int i = 0; i < getExtentCount(); ++i)
        destination->attachExtent(getExtent(i)->clone());
}

void CompositeExtent::copy(const BaseExtent *source)
{
    const CompositeExtent *composite = static_cast<const CompositeExtent *>(source);
    for (int i = 0; i < composite->getExtentCount(); ++i)
        getExtent(i)->copy(composite->getExtent(i));
    updateBounds();
}

void CompositeExtent::transform(const BaseExtent *source, const Transform &tform, float scale)
{
    const CompositeExtent *composite = static_cast<const CompositeExtent *>(source);
    for (int i = 0; i < composite->getExtentCount(); ++i)
        getExtent(i)->transform(composite->getExtent(i), tform, scale);
    updateBounds();
}

AxialBox CompositeExtent::getBoundingBox() const
{
    return m_box;
}

Sphere CompositeExtent::getBoundingSphere() const
{
    return m_sphere;
}

void CompositeExtent::updateBounds()
{
    if (getExtentCount() == 0)
    {
        m_sphere = Sphere(Vector(0.0f, 0.0f, 0.0f), 0.0f);   // Sphere::zero
        m_box = AxialBox();
        return;
    }
    Sphere sphere = getExtent(0)->getBoundingSphere();
    AxialBox box = getExtent(0)->getBoundingBox();
    for (int i = 1; i < getExtentCount(); ++i)
    {
        sphere = Containment3d::EncloseSphere(sphere, getExtent(i)->getBoundingSphere());
        box = Containment3d::EncloseABox(box, getExtent(i)->getBoundingBox());
    }
    m_sphere = sphere;
    m_box = box;
}

void CompositeExtent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    while (!iff.atEndOfForm())
        attachExtent(ExtentList::create(iff));
    CollisionIff::exitForm(iff);
    updateBounds();
}
