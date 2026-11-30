// WorldDropHost.h -- the drag and drop onto the world.  SwgCuiHud (swgUserInterface/hud) does not link the drag info / drag manager library, so the two
// routines of the original HUD that read the CuiDragInfo it keeps at +0x1a8 are bound here into SwgCuiHudServices:
//   the DragOver test              a game object may be dropped on the hovered object when CuiDragManager::isDropOk (empty slot name) agrees; a command or
//                                  macro drag info with a command value whose command string starts with "/ui action chatTab "
//                                  may be dropped anywhere
//   the drop                       the game object onto the hovered object (CuiDragManager::handleDrop, empty slot name); with a window manager, the chat tab into a
//                                  new chat window at the drop point (SwgCuiChatWindow: not implemented, reported UNIMPLEMENTED); then the drag
//                                  info is cleared
#ifndef SWG_CLIENT_CUIGAME_HOSTS_WORLDDROPHOST_H
#define SWG_CLIENT_CUIGAME_HOSTS_WORLDDROPHOST_H

#include "UITypes.h"

#include <string>

class CuiDragInfo;
class NetworkId;
class UIWidget;

namespace WorldDropHost
{
    // the drag info test of for the chat tab branch: type command (2) or macro (4), the command value set (+0x40), and the command string (+0xc)
    // beginning with "/ui action chatTab " (std::string::compare(0, length, prefix) == 0 with the string at least that long)
    bool isChatTabDrag(const CuiDragInfo &info);
    const std::string &getChatTabPrefix();

    bool isWorldDropOk(const UIWidget &dragObject, const NetworkId &hovered);
    void dropOnWorld(const UIWidget &dragObject, const NetworkId &hovered, const UIPoint &dropPoint, bool haveWindowManager);

    void install();
    void remove();
    bool isInstalled();
}

#endif
