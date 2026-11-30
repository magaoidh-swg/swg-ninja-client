// ResourceViewer.h -- the face of the 3D object list viewer widget ("iconresource" of the harvester page, "viewer" of the survey window) the resource screens use.
// The widget class (CuiWidget3dObjectListViewer, package) is reached the way every screen reaches it: through the interface its bound widget class implements
// (CuiWidgets3dBindings: CraftResultHost::ObjectListViewer, which carries the camera and flag setters, setObject / recomputeZoom, clearObjects / setViewDirty and widget()), found
// with dynamic_cast on the widget (the original: __RTDynamicCast to CuiWidget3dObjectListViewer).  A widget without the face makes the call a no-op and logs
// UNIMPLEMENTED once (SwgCuiResourceHost::unimplemented).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_RESOURCEVIEWER_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_RESOURCEVIEWER_H

#include "CraftResultHost.h"
#include "SwgCuiResourceHost.h"
#include "UIWidget.h"

class Object;

namespace ResourceViewer
{
    typedef CraftResultHost::ObjectListViewer Face;

    inline Face *face(UIWidget *widget) { return dynamic_cast<Face *>(widget); }

    inline void clearObjects(UIWidget *widget)
    {
        if (Face *const f = face(widget))
            f->clearObjects();
        else
            SwgCuiResourceHost::unimplemented("ResourceViewer::clearObjects (CuiWidget3dObjectListViewer: the widget has no CraftResultHost::ObjectListViewer face)");
    }

    inline void setViewDirty(UIWidget *widget, bool dirty)
    {
        if (Face *const f = face(widget))
            f->setViewDirty(dirty);
        else
            SwgCuiResourceHost::unimplemented("ResourceViewer::setViewDirty (CuiWidget3dObjectListViewer: the widget has no CraftResultHost::ObjectListViewer face)");
    }

    inline void setObject(UIWidget *widget, Object *object)                      // clearObjects, then addObject when the object is not null
    {
        if (Face *const f = face(widget))
            f->setObject(object);
        else
            SwgCuiResourceHost::unimplemented("ResourceViewer::setObject (CuiWidget3dObjectListViewer: the widget has no CraftResultHost::ObjectListViewer face)");
    }

    inline void recomputeZoom(UIWidget *widget)
    {
        if (Face *const f = face(widget))
            f->recomputeZoom();
        else
            SwgCuiResourceHost::unimplemented("ResourceViewer::recomputeZoom (CuiWidget3dObjectListViewer: the widget has no CraftResultHost::ObjectListViewer face)");
    }
}

#endif
