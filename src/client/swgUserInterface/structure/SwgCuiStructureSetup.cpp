// SwgCuiStructureSetup.cpp -- see SwgCuiStructureSetup.h.
#include "SwgCuiStructureSetup.h"

#include "CuiMediatorFactory.h"
#include "CuiWorkspace.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "NetworkId.h"
#include "SurveyConsentMessages.h"
#include "SwgCuiPermissionList.h"
#include "SwgCuiStructureHost.h"
#include "SwgCuiStructurePlacement.h"
#include "SwgCuiToolbarHost.h"
#include "UIPage.h"

#include <functional>
#include <typeinfo>

namespace
{
    bool s_hudHookInstalled = false;

    typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
}

void SwgCuiStructureSetup::installMediators()
{
    if (!CuiMediatorFactory::findConstructor(SwgCuiStructurePlacement::MediatorName))
        CuiMediatorFactory::addConstructor(SwgCuiStructurePlacement::MediatorName,
                                           new CuiMediatorFactory::Constructor<SwgCuiStructurePlacement>(SwgCuiStructurePlacement::PagePath, false));
    installHudMessageHook();
}

bool SwgCuiStructureSetup::handleEnterStructurePlacementMode(const MessageDispatch::MessageBase &message)
{
    if (!message.isType("EnterStructurePlacementModeMessage"))
        return false;

    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
    if (!payload)
        return true;
    Archive::ReadIterator ri = payload->getValue().begin();
    const EnterStructurePlacementModeMessage enter(ri);

    SwgCuiStructurePlacement *const window = dynamic_cast<SwgCuiStructurePlacement *>(CuiMediatorFactory::get(SwgCuiStructurePlacement::MediatorName, false));
    if (window && !window->setData(NetworkId(enter.getDeedNetworkId()), enter.getStructureSharedObjectTemplateName().c_str()))
        CuiMediatorFactory::deactivate(SwgCuiStructurePlacement::MediatorName, true);
    return true;
}

bool SwgCuiStructureSetup::handlePermissionListCreate(const MessageDispatch::MessageBase &message, CuiWorkspace *windowManagerWorkspace)
{
    if (!message.isType("PermissionListCreateMessage"))
        return false;

    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
    if (!payload)
        return true;
    Archive::ReadIterator ri = payload->getValue().begin();
    const PermissionListCreateMessage create(ri);

    // uses the window manager's workspace (+0x28); a caller without one (the handleHudMessage chain) gets the game workspace
    CuiWorkspace *const workspace = windowManagerWorkspace ? windowManagerWorkspace : SwgCuiStructureHost::getGameWorkspace();
    if (!workspace)
        return true;

    SwgCuiPermissionList *window = dynamic_cast<SwgCuiPermissionList *>(workspace->findMediatorByType(typeid(SwgCuiPermissionList)));
    if (!window)
    {
        window = SwgCuiPermissionList::createInto(workspace->getPage());
        if (!window)
            return true;
        window->setSettingsAutoSizeLocation(true, true);
        workspace->addMediator(*window);
        window->activate();
        workspace->focusMediator(*window, true);
        window->setEnabled(true);
    }
    window->activate();
    window->setData(create);
    return true;
}

void SwgCuiStructureSetup::installHudMessageHook()
{
    if (s_hudHookInstalled)
        return;
    s_hudHookInstalled = true;
    std::function<bool(const MessageDispatch::MessageBase &)> &hook = SwgCuiToolbarHost::services().handleHudMessage;
    const std::function<bool(const MessageDispatch::MessageBase &)> previous = hook;
    hook = [previous](const MessageDispatch::MessageBase &message)
    {
        if (handleEnterStructurePlacementMode(message))
            return true;
        if (handlePermissionListCreate(message))
            return true;
        return previous ? previous(message) : false;
    };
    // The window manager offers PermissionListCreateMessage with its own workspace first (reads SwgCuiHudWindowManager +0x28)
    std::function<bool(const MessageDispatch::MessageBase &, CuiWorkspace &)> &workspaceHook = SwgCuiToolbarHost::services().handleWorkspaceMessage;
    const std::function<bool(const MessageDispatch::MessageBase &, CuiWorkspace &)> previousWorkspace = workspaceHook;
    workspaceHook = [previousWorkspace](const MessageDispatch::MessageBase &message, CuiWorkspace &workspace)
    {
        if (handlePermissionListCreate(message, &workspace))
            return true;
        return previousWorkspace ? previousWorkspace(message, workspace) : false;
    };
}

void SwgCuiStructureSetup::resetHudHookForTests() { s_hudHookInstalled = false; }
