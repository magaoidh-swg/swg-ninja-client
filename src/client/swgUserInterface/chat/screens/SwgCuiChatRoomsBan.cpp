// SwgCuiChatRoomsBan.cpp -- see SwgCuiChatRoomsBan.h.
#include "SwgCuiChatRoomsBan.h"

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

SwgCuiChatRoomsBan::SwgCuiChatRoomsBan(UIPage &page) :
    CuiMediator("SwgCuiChatRoomsBan", page),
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

SwgCuiChatRoomsBan::~SwgCuiChatRoomsBan() {}

void SwgCuiChatRoomsBan::performActivate() { m_textbox->SetFocus(); }

void SwgCuiChatRoomsBan::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        ChatAvatarId cid = CuiChatRoomAvatar::empty();
        CuiChatRoomManager::getHost().constructChatAvatarId(Unicode::wideToNarrow(m_textbox->GetLocalText()), cid);

        Unicode::String result;
        if (!CuiChatRoomManager::setBanned(m_roomId, CuiChatRoomAvatar::getFullName(cid), true, result))
        {
            CuiMessageBox::createInfoBox(result);
            return;
        }
        deactivate();
    }
    else if (context == m_buttonCancel)
        deactivate();
}

SwgCuiChatRoomsBan *SwgCuiChatRoomsBan::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/pda.chatroomBan");
    return dupe ? new SwgCuiChatRoomsBan(*dupe) : nullptr;
}

SwgCuiChatRoomsBan *SwgCuiChatRoomsBan::findMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId)
{
    SwgCuiChatRoomsBan *const mediator = dynamic_cast<SwgCuiChatRoomsBan *>(workspace.findMediatorByType(typeid(SwgCuiChatRoomsBan)));
    if (!mediator || (mediator->m_roomId != roomId && roomId != 0))
        return nullptr;
    return mediator;
}

SwgCuiChatRoomsBan *SwgCuiChatRoomsBan::getMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId, const std::string &name)
{
    SwgCuiChatRoomsBan *mediator = findMediatorForRoom(workspace, roomId);
    if (!mediator)
    {
        mediator = createInto(workspace.getPage());                                         // vtable of the workspace page: 0x18 member
        if (!mediator)
            return nullptr;
        mediator->setSettingsAutoSizeLocation(true, true);
        workspace.addMediator(*mediator);
        if (CuiWorkspace *const concrete = dynamic_cast<CuiWorkspace *>(&workspace))
            concrete->positionMediator(*mediator);                                          // start near the cursor
    }
    mediator->setRoomId(roomId, name);
    mediator->activate();
    workspace.focusMediator(*mediator, true);
    mediator->setEnabled(true);
    return mediator;
}

void SwgCuiChatRoomsBan::setRoomId(uint32_t roomId, const std::string &name)
{
    m_roomId = roomId;
    m_textbox->SetText(Unicode::narrowToWide(name));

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
