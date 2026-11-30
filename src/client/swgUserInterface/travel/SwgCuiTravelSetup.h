// SwgCuiTravelSetup.h -- the CuiMediatorFactory registrations of this library (SwgCuiTicketPurchase and CuiPopupHelp), the binding of the popup help seams, and the follow-up
// of the server's EnterTicketPurchaseModeMessage.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRAVEL_SWGCUITRAVELSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRAVEL_SWGCUITRAVELSETUP_H

namespace MessageDispatch { class MessageBase; }

namespace SwgCuiTravelSetup
{
    // Idempotent (a name that is already registered keeps its constructor).  Also binds CuiPopupHelp::installHostSeams, the workspace's CuiPopupHelp type test and the
    // EnterTicketPurchaseModeMessage follow-up (installHudMessageHook).
    void installMediators();

    // The follow-up of EnterTicketPurchaseModeMessage: true when `message` was that message (handled, whether or not the window exists).
    bool handleEnterTicketPurchaseMode(const MessageDispatch::MessageBase &message);

    // Chains handleEnterTicketPurchaseMode in front of SwgCuiToolbarHost::services().handleHudMessage (the previous hook still gets every other message).  Idempotent.
    void installHudMessageHook();
    void resetHudHookForTests();      // forgets that the hook was chained (the caller reset SwgCuiToolbarHost::services())
}

#endif
