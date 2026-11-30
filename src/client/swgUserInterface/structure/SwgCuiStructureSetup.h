// SwgCuiStructureSetup.h -- the CuiMediatorFactory registration of the structure placement window, and the follow-ups of the two server messages that open the structure
// windows (package).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTURESETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUISTRUCTURESETUP_H

class CuiWorkspace;
namespace MessageDispatch { class MessageBase; }

namespace SwgCuiStructureSetup
{
    // Idempotent (a name that is already registered keeps its constructor).  Also chains the two message follow-ups (installHudMessageHook).
    void installMediators();

    // The follow-up of EnterStructurePlacementModeMessage: true when `message` was that message (handled, whether or not the window answered true).
    bool handleEnterStructurePlacementMode(const MessageDispatch::MessageBase &message);

    // The follow-up of PermissionListCreateMessage: true when `message` was that message.  The window goes into `windowManagerWorkspace` (the original uses
    // the window manager's workspace, SwgCuiHudWindowManager +0x28), or into SwgCuiStructureHost::getGameWorkspace() when the caller has none.
    bool handlePermissionListCreate(const MessageDispatch::MessageBase &message, CuiWorkspace *windowManagerWorkspace = nullptr);

    // Chains both follow-ups in front of SwgCuiToolbarHost::services().handleHudMessage (the previous hook still gets every other message), and the permission list in
    // front of handleWorkspaceMessage (the window manager's own workspace).  Idempotent.
    void installHudMessageHook();
    void resetHudHookForTests();
}

#endif
