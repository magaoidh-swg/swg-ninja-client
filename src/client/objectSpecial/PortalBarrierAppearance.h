// PortalBarrierAppearance.h -- the picture of the barrier a door puts into its doorway: the doorway's polygon in one solid, alpha blended colour (the colour of
// BarrierObject), drawn only while the barrier is active (its door is open and nobody may pass).  CellProperty::createPortalBarrier makes it through the
// factory that SetupClientGame installs.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_PORTALBARRIERAPPEARANCE_H
#define SWG_CLIENT_OBJECTSPECIAL_PORTALBARRIERAPPEARANCE_H

#include "SimpleAppearance.h"
#include "Colors.h"
#include "Vector.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PortalBarrierAppearance : public SimpleAppearance
{
public:
    typedef std::vector<Vector> VertexList;

    PortalBarrierAppearance(const VertexList &verts, const VectorArgb &color);
    virtual ~PortalBarrierAppearance();

    virtual void render() const;                                                // slot 23: only an active BarrierObject lets the polygon be drawn

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    PortalBarrierAppearance();
    PortalBarrierAppearance(const PortalBarrierAppearance &);
    PortalBarrierAppearance &operator=(const PortalBarrierAppearance &);

    DPVS::Object *m_dpvsObject;                                                 // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(PortalBarrierAppearance) == 0x5c, "PortalBarrierAppearance is 0x5c bytes (operator new)");

#endif
