// SwgCuiCreationUtil.cpp -- see SwgCuiCreationUtil.h.
#include "SwgCuiCreationUtil.h"

#include "LocalizationManager.h"
#include "StringId.h"
#include "UIText.h"
#include "UnicodeUtils.h"

namespace
{
    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }
}

void SwgCuiCreationUtil::viewerAddObject(UIWidget *viewer, void *object)             // CuiWidget3dObjectListViewer::addObject
{
    if (host().viewerAddObject)
        host().viewerAddObject(viewer, object);
    else
        SwgCuiCreationHost::unimplemented("CuiWidget3dObjectListViewer::addObject (SwgCuiCreationHost::Services::viewerAddObject)");
}

void SwgCuiCreationUtil::viewerRemoveObject(UIWidget *viewer, void *object)
{
    if (host().viewerRemoveObject)
        host().viewerRemoveObject(viewer, object);
    else
        SwgCuiCreationHost::unimplemented("CuiWidget3dObjectListViewer::removeObject (SwgCuiCreationHost::Services::viewerRemoveObject)");
}

void SwgCuiCreationUtil::viewerClearObjects(UIWidget *viewer)
{
    if (host().viewerClearObjects)
        host().viewerClearObjects(viewer);
    else
        SwgCuiCreationHost::unimplemented("CuiWidget3dObjectListViewer::clearObjects (SwgCuiCreationHost::Services::viewerClearObjects)");
}

void SwgCuiCreationUtil::viewerSetPaused(UIWidget *viewer, bool paused)
{
    if (host().viewerSetPaused)
        host().viewerSetPaused(viewer, paused);
    else
        SwgCuiCreationHost::unimplemented("CuiWidget3dObjectListViewer::setPaused (SwgCuiCreationHost::Services::viewerSetPaused)");
}

void SwgCuiCreationUtil::viewerSetViewDirty(UIWidget *viewer, bool b)
{
    if (host().viewerSetViewDirty)
        host().viewerSetViewDirty(viewer, b);
}

void SwgCuiCreationUtil::viewerSetCameraForceTarget(UIWidget *viewer, bool b)
{
    if (host().viewerSetCameraForceTarget)
        host().viewerSetCameraForceTarget(viewer, b);
}

void SwgCuiCreationUtil::viewerRecomputeZoom(UIWidget *viewer)
{
    if (host().viewerRecomputeZoom)
        host().viewerRecomputeZoom(viewer);
}

void SwgCuiCreationUtil::viewerSetCameraLookAt(UIWidget *viewer, float x, float y, float z)
{
    if (host().viewerSetCameraLookAt)
        host().viewerSetCameraLookAt(viewer, x, y, z);
}

void *SwgCuiCreationUtil::viewerGetObjectAt(UIWidget *viewer, int x, int y)
{
    SwgCuiCreationHost::Point p;
    p.x = x;
    p.y = y;
    return host().viewerGetObjectAt ? host().viewerGetObjectAt(viewer, p) : nullptr;
}

void SwgCuiCreationUtil::viewerRefreshZoom(UIWidget *viewer)
{
    viewerSetViewDirty(viewer, true);
    viewerSetCameraForceTarget(viewer, true);
    viewerRecomputeZoom(viewer);
    viewerSetCameraForceTarget(viewer, false);
}

void *SwgCuiCreationUtil::turntableCreate(UIWidget *viewer)                          // CuiTurntableAdapter::CuiTurntableAdapter
{
    if (host().turntableCreate)
        return host().turntableCreate(viewer);
    SwgCuiCreationHost::unimplemented("CuiTurntableAdapter (SwgCuiCreationHost::Services::turntableCreate)");
    return nullptr;
}

void SwgCuiCreationUtil::turntableDestroy(void *turntable)
{
    if (turntable && host().turntableDestroy)
        host().turntableDestroy(turntable);
}

void SwgCuiCreationUtil::turntableArrange(void *turntable)
{
    if (turntable && host().turntableArrange)
        host().turntableArrange(turntable);
}

void SwgCuiCreationUtil::turntableTurnTo(void *turntable, int index, bool playSound)
{
    if (turntable && host().turntableTurnTo)
        host().turntableTurnTo(turntable, index, playSound);
}

void *SwgCuiCreationUtil::turntableGetCurrentObject(void *turntable)
{
    return turntable && host().turntableGetCurrentObject ? host().turntableGetCurrentObject(turntable) : nullptr;
}

std::string SwgCuiCreationUtil::objectTemplateName(const void *object)
{
    return host().getObjectTemplateName ? host().getObjectTemplateName(object) : std::string();
}

Unicode::String SwgCuiCreationUtil::objectName(const void *object)
{
    return host().getObjectName ? host().getObjectName(object) : Unicode::String();
}

Unicode::String SwgCuiCreationUtil::stringIdText(const char *table, const char *text)    // StringId::localize
{
    if (!LocalizationManager::isInstalled())
        return Unicode::narrowToWide(std::string(text));
    return StringId(table, text).localize();
}

void SwgCuiCreationUtil::clearText(UIText &text)
{
    if (text.GetFlags() & UIText::F_PreLocalized)
        text.SetLocalText(UIString());
    else
        text.SetText(UIString());
}
