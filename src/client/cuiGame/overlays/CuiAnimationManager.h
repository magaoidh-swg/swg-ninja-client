// CuiAnimationManager.h -- plays an emote animation on the source of a social.
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUIANIMATIONMANAGER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUIANIMATIONMANAGER_H

#include "CuiOverlayHost.h"

#include <string>

class CuiAnimationManager
{
public:
    // false when the name is empty or "~", when a creature is not upright (or swims) and the emote is not a "face_" emote, or when the object has
    // neither a creature controller (with a target) nor a skeletal appearance
    static bool attemptPlayEmote(CuiOverlay::ObjectHandle source, CuiOverlay::ObjectHandle target, const std::string &emoteName);
    // a non empty name that is not "~" (the original has a TODO, every real name is valid)
    static bool isValidEmote(CuiOverlay::ObjectHandle source, CuiOverlay::ObjectHandle target, const std::string &emoteName);
};

#endif
