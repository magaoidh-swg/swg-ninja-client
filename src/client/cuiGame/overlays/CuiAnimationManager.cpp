// CuiAnimationManager.cpp -- see CuiAnimationManager.h.
#include "CuiAnimationManager.h"

#include "Fatal.h"
#include "UnicodeUtils.h"

#include <string.h>

using CuiOverlay::CuiOverlayHost;

bool CuiAnimationManager::attemptPlayEmote(CuiOverlay::ObjectHandle source, CuiOverlay::ObjectHandle target, const std::string &emoteName)
{
    if (emoteName.empty() || emoteName[0] == '~')
        return false;

    CuiOverlayHost &host = CuiOverlayHost::get();
    CuiOverlay::ObjectInfo info;
    host.describe(source, info);

    if (info.isCreature)
    {
        // only an upright creature on dry land plays body emotes (facial emotes always play)
        if ((!info.uprightPosture || info.swimming) && _strnicmp(emoteName.c_str(), "face_", 5) != 0)
            return false;

        if (target && source != target)
        {
            if (!info.hasController)
                Warning("CuiAnimationManager::attemptPlayEmote source object [%s] has no CreatureController", Unicode::wideToNarrow(info.name).c_str());
            else
            {
                // a creature that stands still turns towards its target first
                if (info.currentSpeed <= 0.0f)
                {
                    CuiOverlay::ObjectInfo targetInfo;
                    host.describe(target, targetInfo);
                    host.faceTowards(source, targetInfo.o2w.getPosition_p());
                }
                host.playAnimationWithFaceTracking(source, emoteName, target);
                return true;
            }
        }
    }

    if (info.hasSkeletalAppearance)
    {
        host.playAction(source, emoteName);
        return true;
    }
    return false;
}

bool CuiAnimationManager::isValidEmote(CuiOverlay::ObjectHandle, CuiOverlay::ObjectHandle, const std::string &emoteName)
{
    return !(emoteName.empty() || emoteName[0] == '~');
}
