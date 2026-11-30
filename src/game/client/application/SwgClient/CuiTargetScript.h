// no original counterpart
// CuiTargetScript.h -- the scripted targeting session of `SwgClient_r.exe --cui --world-replay <capture> --screenshot <png> --target-script`.
//
// After the replay's shots the script does what a player does with an object in the world and records what happened in <png without extension>.target.txt:
//   find  an object near the player that projects completely onto the screen (HudTargeting::projectObjectBounds) -- the player is turned in steps until one does
//   hover       the mouse over its centre: the HUD picks the object (SwgCuiHud::pickObject -> ClientWorld::collide) and shows the hover box
//   click       "targetAtCursor" pressed: the object becomes the look-at target (CreatureObject::setLookAtTarget -> TargetUpdate 0x126), the target box is placed
//   hold        the button held 0.25 s: the radial menu opens and the ObjectMenuRequest (controller message 0x146) goes out
//   response    a scripted ObjectMenuResponse (0x147) is merged into the open menu, a server notified entry is chosen (ObjectMenuSelectMessage)
//   routes      the "radialMenu" / "defaultAction" / "examine" routes of the HUD action handler
// Messages the client sends are counted through the ControllerWireBridge sink (the replay has no connection).
#ifndef SWG_SWGCLIENT_CUITARGETSCRIPT_H
#define SWG_SWGCLIENT_CUITARGETSCRIPT_H

#include <string>

class GroundScene;

namespace CuiTargetScript
{
    void setReportPath(const std::string &path);
    // WorldReplayOptions::scriptedInput
    bool frame(int frame, GroundScene &scene);
}

#endif
