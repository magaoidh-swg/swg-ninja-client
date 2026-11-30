// SwgCuiChatRoomsInvite.cpp -- see SwgCuiChatRoomsInvite.h.
#include "SwgCuiChatRoomsInvite.h"

#include "CuiChatManager.h"
#include "CuiChatRoomDataNode.h"
#include "CuiChatRoomManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "CuiWorkspace.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

SwgCuiChatRoomsInvite::SwgCuiChatRoomsInvite(UIPage &page) :
    CuiMediator("SwgCuiChatRoomsInvite", page),
    UIEventCallback(),
    m_buttonOk(nullptr),
    m_buttonCancel(nullptr),
    m_textbox(nullptr),
    m_textRoom(nullptr),
    m_roomId(0)
{
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUITextbox, m_textbox, "textbox", false);
    getCodeDataObject(TUIText, m_textRoom, "textRoom", false);

    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonCancel, true);
    m_textRoom->SetPreLocalized(true);
    setState(MS_closeable);
}

SwgCuiChatRoomsInvite::~SwgCuiChatRoomsInvite() {}

void SwgCuiChatRoomsInvite::performActivate() { m_textbox->SetFocus(); }

void SwgCuiChatRoomsInvite::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        ChatAvatarId cid = CuiChatRoomAvatar::empty();
        CuiChatRoomManager::getHost().constructChatAvatarId(Unicode::wideToNarrow(m_textbox->GetLocalText()), cid);

        Unicode::String result;
        if (!CuiChatRoomManager::setInvited(m_roomId, CuiChatRoomAvatar::getFullName(cid), true, result))
        {
            CuiMessageBox::createInfoBox(result);
            return;
        }
        deactivate();
    }
    else if (context == m_buttonCancel)
        deactivate();
}

SwgCuiChatRoomsInvite *SwgCuiChatRoomsInvite::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/pda.chatroomInvite");
    return dupe ? new SwgCuiChatRoomsInvite(*dupe) : nullptr;
}

SwgCuiChatRoomsInvite *SwgCuiChatRoomsInvite::findMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId)
{
    SwgCuiChatRoomsInvite *const mediator = dynamic_cast<SwgCuiChatRoomsInvite *>(workspace.findMediatorByType(typeid(SwgCuiChatRoomsInvite)));
    if (!mediator || (mediator->m_roomId != roomId && roomId != 0))
        return nullptr;
    return mediator;
}

// the 2005 window looks for ANY invite window (room 0), whatever room it was last used for
SwgCuiChatRoomsInvite *SwgCuiChatRoomsInvite::getMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId)
{
    SwgCuiChatRoomsInvite *mediator = findMediatorForRoom(workspace, 0);
    if (!mediator)
    {
        mediator = createInto(workspace.getPage());
        if (!mediator)
            return nullptr;
        mediator->setSettingsAutoSizeLocation(true, true);
        workspace.addMediator(*mediator);
        if (CuiWorkspace *const concrete = dynamic_cast<CuiWorkspace *>(&workspace))
            concrete->positionMediator(*mediator);
    }
    mediator->setRoomId(roomId);
    mediator->activate();
    workspace.focusMediator(*mediator, true);
    mediator->setEnabled(true);
    return mediator;
}

void SwgCuiChatRoomsInvite::setRoomId(uint32_t roomId)
{
    m_roomId = roomId;
    m_textbox->SetText(Unicode::String());

    const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(m_roomId);
    if (node)
    {
        std::string shortPath;
        CuiChatRoomManager::getRoomShortPath(*node, shortPath);
        m_textRoom->SetLocalText(Unicode::narrowToWide(shortPath));
    }
    else
        m_textRoom->SetLocalText(UIString());
}
