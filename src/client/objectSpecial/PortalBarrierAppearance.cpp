// PortalBarrierAppearance.cpp -- see PortalBarrierAppearance.h.
#include "PortalBarrierAppearance.h"

#include "AxialBox.h"
#include "BarrierObject.h"
#include "ClientObjectServices.h"
#include "SimplePolyPrimitive.h"

// The polygon primitive (0x2c bytes in the original) is attached, then the DPVS object is made over the box of the polygon.
PortalBarrierAppearance::PortalBarrierAppearance(const VertexList &verts, const VectorArgb &color) : SimpleAppearance(), m_dpvsObject(nullptr)
{
    attachPrimitive(new SimplePolyPrimitive(*this, verts, color));
    AxialBox box;
    box.add(verts);
    m_dpvsObject = ClientObjectDpvs::createObject(this, box);                   // RenderWorld::createObject(userPointer, box)
}

// The DPVS object is released (DPVS::ReferenceCount::release), then the SimpleAppearance destructor runs.
PortalBarrierAppearance::~PortalBarrierAppearance()
{
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
}

DPVS::Object *PortalBarrierAppearance::getDpvsObject() const { return m_dpvsObject; }

// the owner is the BarrierObject (the original calls its slot 25, isActive, without a type test)
void PortalBarrierAppearance::render() const
{
    const BarrierObject *const barrier = dynamic_cast<const BarrierObject *>(getOwner());
    if (barrier && barrier->isActive())
        SimpleAppearance::render();
}
