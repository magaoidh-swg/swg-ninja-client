// SwgCuiChatRoomsCreate.cpp -- see SwgCuiChatRoomsCreate.h.
#include "SwgCuiChatRoomsCreate.h"

#include "CuiChatRoomManager.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "StringId.h"
#include "TextManager.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <cctype>

namespace
{
    Unicode::String localize(const char *name) { return CuiChatRoomManager::getHost().localize(StringId("ui_chatroom", name)); }
}

SwgCuiChatRoomsCreate::SwgCuiChatRoomsCreate(UIPage &page) :
    CuiMediator("SwgCuiChatRoomsCreate", page),
    UIEventCallback(),
    m_buttonCancel(nullptr),
    m_buttonOk(nullptr),
    m_textPath(nullptr),
    m_textboxName(nullptr),
    m_textboxTitle(nullptr),
    m_checkPrivate(nullptr),
    m_checkModerated(nullptr)
{
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIText, m_textPath, "textPath", false);
    getCodeDataObject(TUITextbox, m_textboxName, "textboxName", false);
    getCodeDataObject(TUITextbox, m_textboxTitle, "textboxTitle", false);
    getCodeDataObject(TUICheckbox, m_checkPrivate, "checkPrivate", false);
    getCodeDataObject(TUICheckbox, m_checkModerated, "checkModerated", false);

    m_textPath->SetPreLocalized(true);
    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiChatRoomsCreate::~SwgCuiChatRoomsCreate()
{
    m_buttonCancel = nullptr;
    m_buttonOk = nullptr;
    m_textPath = nullptr;
    m_textboxName = nullptr;
    m_textboxTitle = nullptr;
    m_checkPrivate = nullptr;
    m_checkModerated = nullptr;
}

void SwgCuiChatRoomsCreate::performActivate()
{
    CuiManager::requestPointer(true);
    m_buttonCancel->AddCallback(static_cast<UIEventCallback *>(this));                      // the UIEventCallback face, this + 0x84
    m_buttonOk->AddCallback(static_cast<UIEventCallback *>(this));
    setRootPath(std::string());
}

void SwgCuiChatRoomsCreate::performDeactivate()
{
    m_buttonCancel->RemoveCallback(static_cast<UIEventCallback *>(this));
    m_buttonOk->RemoveCallback(static_cast<UIEventCallback *>(this));
    setRootPath(std::string());
    CuiManager::requestPointer(false);
}

void SwgCuiChatRoomsCreate::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonCancel)
        deactivate();
    else if (context == m_buttonOk)
        ok();
}

SwgCuiChatRoomsCreate *SwgCuiChatRoomsCreate::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/pda.chatroomCreate");
    if (!dupe)
        return nullptr;
    dupe->Center();
    return new SwgCuiChatRoomsCreate(*dupe);
}

void SwgCuiChatRoomsCreate::ok()
{
    // the room name: trimmed (with " \n\r\t"), not empty, not starting with '.', no "..", only letters, digits and '.'
    const std::string roomName = Unicode::getTrim(Unicode::wideToNarrow(m_textboxName->GetLocalText()));

    if (roomName.empty())
    {
        CuiMessageBox::createInfoBox(localize("create_err_no_name"));
        return;
    }
    if (roomName[0] == '.' || roomName.find("..") != std::string::npos)
    {
        CuiMessageBox::createInfoBox(localize("create_err_invalid_name"));
        return;
    }
    for (std::string::const_iterator it = roomName.begin(); it != roomName.end(); ++it)
    {
        const char c = *it;
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '.')
        {
            CuiMessageBox::createInfoBox(localize("create_err_invalid_name"));
            return;
        }
    }

    const std::string rootPath = Unicode::wideToNarrow(m_textPath->GetLocalText());
    const std::string roomPath = rootPath + "." + roomName;

    if (!TextManager::isAppropriateText(Unicode::narrowToWide(roomPath)))
    {
        CuiChatRoomManager::getHost().sendFakeSystemMessage(localize("create_err_profane_name"));
        return;
    }

    const Unicode::String roomTitle = Unicode::getTrim(m_textboxTitle->GetLocalText());
    if (!TextManager::isAppropriateText(roomTitle))
    {
        CuiChatRoomManager::getHost().sendFakeSystemMessage(localize("create_err_profane_title"));
        return;
    }

    CuiChatRoomManager::createRoom(roomPath, m_checkModerated->IsChecked(), !m_checkPrivate->IsChecked(), roomTitle);
    deactivate();
}

void SwgCuiChatRoomsCreate::setRootPath(const std::string &rootPath)
{
    m_textPath->SetLocalText(Unicode::narrowToWide(rootPath));
    m_textboxName->SetLocalText(Unicode::String());
    m_textboxTitle->SetLocalText(Unicode::String());
    m_checkPrivate->SetChecked(true, true);
    m_checkModerated->SetChecked(false, true);
    m_textboxName->SetFocus();
}
