// HudTargeting.h -- the targeting side of the ground HUD over the reconstructed world: the projection of an object's box and centre to the screen (the hover and target
// boxes and the radial menu anchor), the object an action's parameter names, the examine window, and the binding of all of them (plus the CuiRadialMenuManager host, see
// RadialMenuHost.cpp) to SwgCuiHudServices.
#ifndef SWG_CLIENT_CUIGAME_HOSTS_HUDTARGETING_H
#define SWG_CLIENT_CUIGAME_HOSTS_HUDTARGETING_H

#include "NetworkId.h"
#include "SwgCuiHudServices.h"
#include "UITypes.h"
#include "Unicode.h"
#include "Vector.h"

#include <functional>

class Camera;
class Object;
class Transform;

namespace HudTargeting
{
    typedef SwgCuiHudServices::ScreenRect ScreenRect;

    // The screen padding of the box the corners project to (left / right 12, top / bottom 8)
    static const int kPadX = 12;
    static const int kPadY = 8;

    // The part of after the best-fit box: the eight corners of [boxMin, boxMax] go through the object's transform (o2w), optionally onto the terrain
    // (`terrainHeight`: the height under a world position, as TerrainObject::getHeight; an empty function = no clamp, the original clamps while the object is
    // outside the space scene and in the world cell), and through Camera::projectInWorldSpace.  false: no corner is in front of the camera.
    bool projectBox(const Camera &camera, const Transform &o2w, const Vector &boxMin, const Vector &boxMax, const std::function<bool(const Vector &, float &)> &terrainHeight, ScreenRect &rect);

    // for an object: the best-fit box of its appearance, the clamp to the terrain while it is in the world cell of a ground scene
    bool projectObjectBounds(const Camera &camera, const Object &object, ScreenRect &rect);
    // the same with the game camera (Game::getCamera) and the terrain; the SwgCuiHudServices::projectObjectBounds hook
    bool projectObjectBounds(const NetworkId &id, ScreenRect &rect);
    // the centre of that rectangle, only while the object can be seen (CuiObjectTextManager::canSee); the SwgCuiHudServices::projectObjectCenter hook
    bool projectObjectCenter(const NetworkId &id, UIPoint &position);
    bool getRectCenter(const ScreenRect &rect, UIPoint &position);

    // the object the first token of `params` names (digits: a network id; '@': a client object; otherwise the nearest object
    // whose localized name starts with it), else, with useLookAtTarget, the player's look-at target
    NetworkId findObjectForAction(const Unicode::String &params, bool useLookAtTarget);
    // the first whitespace delimited token of params
    Unicode::String firstToken(const Unicode::String &params);

    // the examine route: opens WS_Examine on the object
    bool examineObject(const NetworkId &id);

    // SwgCuiHudServices bindings (installed by ScreenHostsInternal::installTargetingHost)
    void install();
    void remove();
    bool isInstalled();
}

#endif
