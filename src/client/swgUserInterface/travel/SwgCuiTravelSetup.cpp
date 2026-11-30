// SwgCuiTravelSetup.cpp -- see SwgCuiTravelSetup.h.
#include "SwgCuiTravelSetup.h"

#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiPopupHelp.h"
#include "CuiPreferences.h"
#include "CuiWorkspace.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "SwgCuiTicketPurchase.h"
#include "SwgCuiToolbarHost.h"

#include <functional>

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }

    bool s_hudHookInstalled = false;
}

void SwgCuiTravelSetup::installMediators()
{
    add<CuiPopupHelp>(CuiPopupHelp::MediatorName, CuiPopupHelp::PagePath, true);
    add<SwgCuiTicketPurchase>(SwgCuiTicketPurchase::MediatorName, SwgCuiTicketPurchase::PagePath, true);

    CuiPopupHelp::installHostSeams();                                                            // CuiMediatorHost popupHelpSetData / AutoPosition / SetForceClose
    if (!CuiMediatorHost::services().getShowPopupHelp)                                           // the "show popup help" option the pages ask before they start their balloons
        CuiMediatorHost::services().getShowPopupHelp = []() { return CuiPreferences::getShowPopupHelp(); };
    CuiWorkspace::hooks().isPopupHelpMediator = [](const CuiMediator &mediator)                  // CuiWorkspace::updateGlow: typeid(*mediator) == typeid(CuiPopupHelp)
    {
        return dynamic_cast<const CuiPopupHelp *>(&mediator) != nullptr;
    };
    installHudMessageHook();
}

bool SwgCuiTravelSetup::handleEnterTicketPurchaseMode(const MessageDispatch::MessageBase &message)
{
    if (!message.isType("EnterTicketPurchaseModeMessage"))
        return false;

    typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
    if (!payload)
        return true;
    Archive::ReadIterator ri = payload->getValue().begin();
    const EnterTicketPurchaseModeMessage enter(ri);
    // The original calls setTravelType / setData on the RESULT of CuiMediatorFactory::activateInWorkspace that the window manager's branch just made.  That window is
    // new the first time a terminal is used in a session and is not in the workspace yet (it joins at the next frame, openNextFrame), so a lookup by type
    // (CuiMediatorFactory::get -> getInWorkspace(create = false)) finds nothing and the follow-up was lost: the first ticket window of a session kept the constructor's departure
    // "tatooine" / "point1", priced the trip from there, and "Purchase" asked the server for a ticket from the wrong travel point.  A second activateInWorkspace in the same
    // frame returns the instance the first one made (the factory's activated-this-frame map), without opening anything again.
    CuiMediator *mediator = CuiMediatorFactory::get(SwgCuiTicketPurchase::MediatorName, false);
    if (!mediator)
        mediator = CuiMediatorFactory::activateInWorkspace(SwgCuiTicketPurchase::MediatorName, false, true);                                                // result
    SwgCuiTicketPurchase *const window = dynamic_cast<SwgCuiTicketPurchase *>(mediator);
    if (window)
    {
        window->setTravelType(SwgCuiTicketPurchase::TT_buyTicket);
        window->setData(enter.getPlanetName(), enter.getTravelPointName());
    }
    return true;
}

void SwgCuiTravelSetup::installHudMessageHook()
{
    if (s_hudHookInstalled)
        return;
    s_hudHookInstalled = true;
    std::function<bool(const MessageDispatch::MessageBase &)> &hook = SwgCuiToolbarHost::services().handleHudMessage;
    const std::function<bool(const MessageDispatch::MessageBase &)> previous = hook;
    hook = [previous](const MessageDispatch::MessageBase &message)
    {
        if (handleEnterTicketPurchaseMode(message))
            return true;
        return previous ? previous(message) : false;
    };
}

void SwgCuiTravelSetup::resetHudHookForTests() { s_hudHookInstalled = false; }
