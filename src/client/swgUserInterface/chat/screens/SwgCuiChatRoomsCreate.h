// SwgCuiChatRoomsCreate.h -- the "create chat room" dialog (page "/pda.chatroomCreate", opened by SwgCuiChatRooms::create into the workspace): a room name, a title and the
// private / moderated check boxes; Ok validates the name (letters, digits and '.'; no leading or doubled '.') and both texts (profanity filter) and asks the chat room manager
// to create the room below the path the dialog was opened with.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSCREATE_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSCREATE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <string>

class UIButton;
class UICheckbox;
class UIText;
class UITextbox;

class SwgCuiChatRoomsCreate : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiChatRoomsCreate(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);

    static SwgCuiChatRoomsCreate *createInto(UIPage &parent);                         // "/pda.chatroomCreate", UIPage::DuplicateInto
    void ok();
    void setRootPath(const std::string &rootPath);

    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIText *getTextPath() const { return m_textPath; }
    UITextbox *getTextboxName() const { return m_textboxName; }
    UITextbox *getTextboxTitle() const { return m_textboxTitle; }
    UICheckbox *getCheckPrivate() const { return m_checkPrivate; }
    UICheckbox *getCheckModerated() const { return m_checkModerated; }

protected:
    virtual ~SwgCuiChatRoomsCreate();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiChatRoomsCreate(const SwgCuiChatRoomsCreate &);
    SwgCuiChatRoomsCreate &operator=(const SwgCuiChatRoomsCreate &);

    UIButton *m_buttonCancel;                                                         // +88
    UIButton *m_buttonOk;                                                             // +8c
    UIText *m_textPath;                                                               // +90
    UITextbox *m_textboxName;                                                         // +94
    UITextbox *m_textboxTitle;                                                        // +98
    UICheckbox *m_checkPrivate;                                                       // +9c
    UICheckbox *m_checkModerated;                                                     // +a0
};

#endif
