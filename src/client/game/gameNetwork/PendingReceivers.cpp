// PendingReceivers.cpp -- the per-type "pending receiver" table of GameMessageRouter.
//
// Every server -> client message type of the two captures of the original client (Naboo 2,296 and Tatooine 10,012
// server messages) is in exactly one of three places:
//   * handled by the object stream store (GroundSceneMessages: the names it registers; the router connects them) or by GameNetwork's own Listener,
//   * received by a Listener that is connected to MessageDispatch (w9_01_router_test keeps that list),
//   * in this table: no receiver is connected; `owner` names the component the receiver belongs to.
// A message of a pending type reaches the router's name list only when its owner connects a Receiver (the original drops a message nobody connected to the same way).
#include "GameMessageRouter.h"

namespace
{
    const GameMessageRouter::PendingReceiver s_pending[] = {
        // The chat room messages (CuiChatRoomManagerListener), the tells (CuiInstantMessageManager), the customer service answers
        // (CuiCSManagerListener) and the bazaar item type list (AuctionManagerClientListener) have receivers (w9_01_router_test lists the source files that connect them).
        // Without a receiver in the 2005 client:
        {"ChatServerStatus", "chat-room-manager"},
        // friends and ignore lists
        {"ChatOnGetFriendsList", "community-friends-ignore"},
        {"ChatOnGetIgnoreList", "community-friends-ignore"},
        // ObjControllerMessage: GameNetwork's Listener delivers every payload this build can unpack to the object's controller (ControllerWireBridge::makeQueueData;
        // the player's PlayerCreatureController::handleMessage dispatches its 40 cases through PlayerMessageExternals, bound by PlayerMessageBindings).
        // Pending are the receivers named by the hooks that stay on their logging default.
        // (CombatAction 0xcc: PlayerMessageBindings / CombatActionBindings; ShowFlyText 0x1bd: FlyTextHost; WeaponRanges 0x140
        // with 0x22b and 0x22c: ControllerMessageBindings -- these are consumed, so they have no row; the message routing audit, GameMessageAudit, reports the types nothing consumes)
        {"ObjControllerMessage (DraftSlots 0x103, IngredientsHopper 0x102, CraftingResult 0x10c, ExperimentResult 0x113, NextCraftingStageResult 0x1be, CraftingSessionEnded 0x1c2 through ClientController::handleMessage)", "cuicraftmanager-resource-types"},
    };
}

namespace GameMessageRouter
{
    const PendingReceiver *pendingReceivers() { return s_pending; }
    size_t pendingReceiverCount() { return sizeof(s_pending) / sizeof(s_pending[0]); }
}
