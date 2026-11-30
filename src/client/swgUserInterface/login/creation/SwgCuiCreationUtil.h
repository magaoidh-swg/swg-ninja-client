// SwgCuiCreationUtil.h -- calls through the SwgCuiCreationHost hooks that report UNIMPLEMENTED (once) instead of crashing when a hook is not installed, plus the
// small string conversions the creation screens share.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREATIONUTIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREATIONUTIL_H

#include "SwgCuiCreationHost.h"

#include <string>

class UIText;
class UIWidget;

namespace SwgCuiCreationUtil
{
    // ---- the 3D viewer ---------------------------------------------------------------------------------------------------------------------------------
    void viewerAddObject(UIWidget *viewer, void *object);
    void viewerRemoveObject(UIWidget *viewer, void *object);
    void viewerClearObjects(UIWidget *viewer);
    void viewerSetPaused(UIWidget *viewer, bool paused);
    void viewerSetViewDirty(UIWidget *viewer, bool b);
    void viewerSetCameraForceTarget(UIWidget *viewer, bool b);
    void viewerRecomputeZoom(UIWidget *viewer);
    void viewerSetCameraLookAt(UIWidget *viewer, float x, float y, float z);
    void *viewerGetObjectAt(UIWidget *viewer, int x, int y);
    // the sequence setViewDirty(true), setCameraForceTarget(true), recomputeZoom, setCameraForceTarget(false) every screen runs after it changed what the viewer shows
    void viewerRefreshZoom(UIWidget *viewer);

    // ---- the turntable ---------------------------------------------------------------------------------------------------------------------------------
    void *turntableCreate(UIWidget *viewer);
    void turntableDestroy(void *turntable);
    void turntableArrange(void *turntable);
    void turntableTurnTo(void *turntable, int index, bool playSound);
    void *turntableGetCurrentObject(void *turntable);

    // StringId(table, text).localize; without an installed LocalizationManager (tests, early start-up) the text itself comes back
    Unicode::String stringIdText(const char *table, const char *text);

    // UIText::Clear: the (pre-localized) text becomes empty
    void clearText(UIText &text);

    // ---- objects -----------------------------------------------------------------------------------------------------------------------------------------
    std::string objectTemplateName(const void *object);
    Unicode::String objectName(const void *object);
}

#endif
