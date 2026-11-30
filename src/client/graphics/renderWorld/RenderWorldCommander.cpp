// see RenderWorldCommander.h
// RenderWorldCommander.cpp -- RenderWorldCommander, plus RenderWorldNamespace::PortalAppearance ..
// The command switch follows the jump table (byte index table, 0x42 entries).
#include "RenderWorldCommander.h"

#include "Appearance.h"
#include "CellProperty.h"
#include "Object.h"
#include "PortalAppearance.h"
#include "RenderWorld.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/RenderCpuStatistics.h"   // improvement: SWG_W33_01_STATS

namespace
{
    int s_viewportY0 = 0;
    int s_viewportX0 = 0;
    bool s_scissorSupported = false;
    Transform s_cameraTransform;
    const CellProperty *s_cameraCell = nullptr;
    const Object *s_camera = nullptr;
}

// ======================================================================================================================================================================
// PortalAppearance

RenderWorldNamespace::PortalAppearance::PortalAppearance(Object *door)
: Appearance(nullptr),
  m_door(door)
{
}

RenderWorldNamespace::PortalAppearance::~PortalAppearance() {}             // Appearance::~Appearance

// the door's DPVS objects (and its children's) are disabled for this frame
void RenderWorldNamespace::PortalAppearance::preRender() const
{
    RenderWorld::hideObjectAndChildren(m_door);
}

// ======================================================================================================================================================================
// RenderWorldCommander

void RenderWorldCommander::setCurrentCamera(const Object *camera, const CellProperty *cell, const Transform &transform)
{
    s_cameraCell = cell;
    s_camera = camera;
    s_cameraTransform = transform;
}

const CellProperty *RenderWorldCommander::getCurrentCameraCell() { return s_cameraCell; }
bool RenderWorldCommander::getScissorSupported() { return s_scissorSupported; }

RenderWorldCommander::RenderWorldCommander() : DPVS::Commander()
{
    s_scissorSupported = Graphics::supportsScissorRect();
}

// DPVS::Commander::~Commander
RenderWorldCommander::~RenderWorldCommander() {}

void RenderWorldCommander::command(int what)
{
    switch (what)
    {
    case C_beginCameraCell:
        if (s_scissorSupported)
        {
            s_viewportX0 = RenderWorld::getCurrentCameraViewportX0();
            s_viewportY0 = RenderWorld::getCurrentCameraViewportY0();
        }
        ShaderPrimitiveSorter::pushCell(*const_cast<CellProperty *>(s_cameraCell));
        return;

    case C_endCameraCell:
        ShaderPrimitiveSorter::popCell();
        if (s_scissorSupported)
            Graphics::setScissorRect(false, 0, 0, 0, 0);
        return;

    case C_enterPortalCell:
    {
        const Instance *instance = getInstance();
        DPVS::Object *portalObject = instance->getObject();
        DPVS::Cell *targetCell = static_cast<DPVS::PhysicalPortal *>(portalObject)->getTargetCell();
        ShaderPrimitiveSorter::pushCell(*static_cast<CellProperty *>(targetCell->getUserPointer()));
        return;
    }

    case C_leavePortalCell:
        ShaderPrimitiveSorter::popCell();
        return;

    case C_cellVisible:
    {
        DPVS::Cell *cell = getCell();
        const CellProperty *cellProperty = static_cast<const CellProperty *>(cell->getUserPointer());
        RenderWorld::addVisibleCell(cellProperty);
        cellProperty->callPreVisibilityTraversalRenderHookFunctions();
        return;
    }

    case C_scissorChanged:
        if (s_scissorSupported)
        {
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            getViewer()->getScissor(x0, y0, x1, y1);
            Graphics::setScissorRect(true, s_viewportX0 + x0, s_viewportY0 + y0, x1 - x0, y1 - y0);
        }
        return;

    case C_instanceVisible:
    {
        Appearance *appearance = static_cast<Appearance *>(getInstance()->getObject()->getUserPointer());
        Object *owner = appearance->getOwner();                             // +0xc
        if (owner->isActive())
        {
            appearance->setTransform_w(owner->getTransform_o2w());
            const RenderCpuStatistics::Scope statistics(RenderCpuStatistics::S_appearanceRender);   // statistics only
            const RenderCpuStatistics::PartScope part("render", RenderCpuStatistics::classOf(*appearance));   // measurement only
            appearance->render();
            appearance->setRenderedThisFrame();
        }
        return;
    }

    case C_instanceNotVisible:
        RenderWorld::leakedDpvsObject(getInstance()->getObject());
        return;

    case C_portalInstanceVisible:
    {
        Appearance *appearance = static_cast<Appearance *>(getInstance()->getObject()->getUserPointer());
        Object *owner = appearance->getOwner();
        if (owner)
            appearance->setTransform_w(owner->getTransform_o2w());
        appearance->preRender();
        appearance->setRenderedThisFrame();
        return;
    }

    case C_regionOfInfluenceEnter:
    {
        Object *object = static_cast<Object *>(getInstance()->getObject()->getUserPointer());
        object->setRegionOfInfluenceEnabled(true);
        return;
    }

    case C_regionOfInfluenceLeave:
    {
        Object *object = static_cast<Object *>(getInstance()->getObject()->getUserPointer());
        object->setRegionOfInfluenceEnabled(false);
        return;
    }

    default:
        return;
    }
}
