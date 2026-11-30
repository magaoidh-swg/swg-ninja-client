// RenderWorldCommander.h -- RenderWorldCommander (a DPVS::Commander subclass, sizeof 8).
//
// DPVS::Camera::resolveVisibility(commander, 8, 0) walks the cells and portals visible from the camera and calls command(what) for each event.  The commands the exe
// handles (everything else is ignored); names are inferred from what each handler does:
//   0x00  begin the camera's cell        remembers the camera's viewport origin (scissor), ShaderPrimitiveSorter::pushCell(camera cell)
//   0x01  end the camera's cell          ShaderPrimitiveSorter::popCell, scissor off
//   0x10  enter a portal's target cell   pushCell(the CellProperty stored as user pointer of PhysicalPortal::getTargetCell)
//   0x12  cell is visible                RenderWorld::addVisibleCell(cell), then the cell's pre visibility traversal render hooks
//   0x13  leave the portal's cell        popCell
//   0x20  viewer scissor changed         Graphics::setScissorRect(true, viewport origin + scissor rectangle)
//   0x30  instance visible               the instance's Appearance: setTransform_w(owner's world transform), render, setRenderedThisFrame (only when the owner is active)
//   0x31  instance not visible           DPVS object disabled (RenderWorld::leakedDpvsObject)
//   0x32  portal instance visible        setTransform_w, preRender (PortalAppearance: hides the door), setRenderedThisFrame
//   0x40  region of influence enter      Object::setRegionOfInfluenceEnabled(true) of the instance's user pointer (a Light)
//   0x41  region of influence leave      setRegionOfInfluenceEnabled(false)
#ifndef SWG_CLIENT_GRAPHICS_RENDERWORLD_RENDERWORLDCOMMANDER_H
#define SWG_CLIENT_GRAPHICS_RENDERWORLD_RENDERWORLDCOMMANDER_H

#include "DPVS.h"
#include "Transform.h"

class CellProperty;
class Object;

class RenderWorldCommander : public DPVS::Commander
{
public:
    enum Command
    {
        C_beginCameraCell = 0x00,
        C_endCameraCell = 0x01,
        C_enterPortalCell = 0x10,
        C_cellVisible = 0x12,
        C_leavePortalCell = 0x13,
        C_scissorChanged = 0x20,
        C_instanceVisible = 0x30,
        C_instanceNotVisible = 0x31,
        C_portalInstanceVisible = 0x32,
        C_regionOfInfluenceEnter = 0x40,
        C_regionOfInfluenceLeave = 0x41
    };

    // stores the camera, the camera cell and the camera transform
    static void setCurrentCamera(const Object *camera, const CellProperty *cell, const Transform &transform);
    static const CellProperty *getCurrentCameraCell();
    static bool getScissorSupported();                       // Graphics::supportsScissorRect at construction

    RenderWorldCommander();
    virtual ~RenderWorldCommander();
    virtual void command(int what);
};

#endif
