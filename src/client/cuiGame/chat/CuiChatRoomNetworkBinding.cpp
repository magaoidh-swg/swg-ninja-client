// CuiChatRoomNetworkBinding.cpp -- the server's chat room messages reach CuiChatRoomManager through the ground scene's external receivers (see CuiChatRoomBindings.h).
#include "CuiChatRoomBindings.h"

#include "CuiChatRoomManager.h"
#include "GroundSceneMessages.h"

namespace CuiChatRoomBindings
{
    // The retail client's chat room listener subscribes to these messages; here every one of them is routed to CuiChatRoomManager::handleServerMessage (the
    // dispatch of for the room messages).  GroundSceneMessages keeps its own handler only for a type it decodes itself: its parse-only (regNoop) entries
    // of the chat room messages are replaced by these external handlers.
    void registerNetworkHandlers()
    {
        const std::vector<std::string> &names = CuiChatRoomManager::getServerMessageNames();
        for (size_t i = 0; i < names.size(); ++i)
        {
            const std::string name = names[i];
            GroundSceneMessages::addExternalHandler(name.c_str(), [name](Archive::ReadIterator &source) { CuiChatRoomManager::handleServerMessage(name, source); });
        }
    }
}
