// WorldDropHost.cpp -- see WorldDropHost.h.
#include "WorldDropHost.h"

#include "ClientObject.h"
#include "CuiDragInfo.h"
#include "CuiDragManager.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "SwgCuiHudServices.h"
#include "UIWidget.h"

#include <cstdio>

namespace
{
    bool s_installed = false;

    // the hovered Object * of the HUD (+0x194) as a ClientObject (__RTDynamicCast), only when its network id is valid (against
    // NetworkId::cms_invalid)
    ClientObject *hoveredClientObject(const NetworkId &hovered)
    {
        if (hovered == NetworkId::cms_invalid)
            return nullptr;
        Object *const object = NetworkIdManager::getObjectById(hovered);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject || clientObject->getNetworkId() == NetworkId::cms_invalid)
            return nullptr;
        return clientObject;
    }
}

const std::string &WorldDropHost::getChatTabPrefix()
{
    static const std::string prefix("/ui action chatTab ");
    return prefix;
}

// the second branch: str.compare(0, length, prefix) -- the shorter of the two lengths is compared bytewise, then a shorter command string loses
bool WorldDropHost::isChatTabDrag(const CuiDragInfo &info)
{
    if (info.type != CuiDragInfoTypes::CDIT_command && info.type != CuiDragInfoTypes::CDIT_macro)
        return false;
    if (!info.commandValueValid)                                                  // +0x40
        return false;
    const std::string &prefix = getChatTabPrefix();
    return info.str.compare(0, prefix.size(), prefix) == 0;
}

bool WorldDropHost::isWorldDropOk(const UIWidget &dragObject, const NetworkId &hovered)
{
    const CuiDragInfo info(dragObject);                                           // into +0x1a8
    if (info.type == CuiDragInfoTypes::CDIT_object)
    {
        ClientObject *const target = hoveredClientObject(hovered);
        return target && CuiDragManager::isDropOk(info, *target, std::string());
    }
    return isChatTabDrag(info);
}

void WorldDropHost::dropOnWorld(const UIWidget &dragObject, const NetworkId &hovered, const UIPoint &dropPoint, bool haveWindowManager)
{
    CuiDragInfo info(dragObject);                                                 // into +0x1a8
    if (info.type == CuiDragInfoTypes::CDIT_object)
    {
        if (ClientObject *const target = hoveredClientObject(hovered))
            CuiDragManager::handleDrop(info, *target, std::string());
    }
    else if (haveWindowManager && isChatTabDrag(info))
    {
        // the chat window holding the tab of that id moves it into a new window at the point
        std::fprintf(stderr, "chat tab %d dropped onto the world at %ld,%ld\n", static_cast<int>(info.commandValue), static_cast<long>(dropPoint.x),
                     static_cast<long>(dropPoint.y));
        SwgCuiHudServices::unimplemented("WorldDropHost::dropOnWorld: a chat tab dropped onto the world opens a new chat window (SwgCuiChatWindow"
                                         "; the chat window tab drag is not reconstructed)");
    }
    info.clear();
}

void WorldDropHost::install()
{
    SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
    s.isWorldDropOk = &WorldDropHost::isWorldDropOk;
    s.dropOnWorld = &WorldDropHost::dropOnWorld;
    s_installed = true;
}

void WorldDropHost::remove()
{
    SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
    s.isWorldDropOk = nullptr;
    s.dropOnWorld = nullptr;
    s_installed = false;
}

bool WorldDropHost::isInstalled() { return s_installed; }
