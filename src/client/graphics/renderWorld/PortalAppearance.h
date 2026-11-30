// RenderWorldNamespace::PortalAppearance (vtable, sizeof 0x58)
// PortalAppearance.h
//
//
// A portal that has a door gets one of these as the user pointer of its DPVS portal object (RenderWorld::createDpvsPortal sets DPVS object property 6, which
// makes DPVS report the portal as an instance).  When DPVS reports the portal visible, RenderWorldCommander command 0x32 calls preRender(), which hides the DPVS objects
// of the door (and its children) for this frame -- the door is then drawn by the portal, not through the cell traversal.
#ifndef SWG_CLIENT_GRAPHICS_RENDERWORLD_PORTALAPPEARANCE_H
#define SWG_CLIENT_GRAPHICS_RENDERWORLD_PORTALAPPEARANCE_H

#include "Appearance.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;

namespace RenderWorldNamespace
{
    class PortalAppearance : public Appearance
    {
    public:
        explicit PortalAppearance(Object *door);
        virtual ~PortalAppearance();
        virtual void preRender() const;

        Object *getDoor() const { return m_door; }

    private:
        PortalAppearance(const PortalAppearance &);
        PortalAppearance &operator=(const PortalAppearance &);

        Object *m_door;                                 // +0x54
    };
}

SWG_ORIGINAL_LAYOUT(sizeof(RenderWorldNamespace::PortalAppearance) == 0x58, "PortalAppearance is 0x58 bytes (allocation size)");

#endif
