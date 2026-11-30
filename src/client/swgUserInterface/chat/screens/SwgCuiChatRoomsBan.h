// SwgCuiChatRoomsBan.h -- the "ban an avatar from this chat room" dialog (page "/pda.chatroomBan", one per workspace, opened from the Who window): a textbox for the avatar
// name (prefilled with the selected avatar), the room's short path, Ok bans, Cancel closes.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSBAN_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSBAN_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <cstdint>
#include <string>

class CuiWorkspaceHost;
class UIButton;
class UIText;
class UITextbox;

class SwgCuiChatRoomsBan : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiChatRoomsBan(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);

    static SwgCuiChatRoomsBan *createInto(UIPage &parent);
    // the window of the workspace when it is for this room (roomId 0 matches any); null otherwise
    static SwgCuiChatRoomsBan *findMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId);
    // finds or creates the window, points it at the room (and the avatar name), activates and focuses it
    static SwgCuiChatRoomsBan *getMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId, const std::string &name);
    void setRoomId(uint32_t roomId, const std::string &name);
    uint32_t getRoomId() const { return m_roomId; }

    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UITextbox *getTextbox() const { return m_textbox; }
    UIText *getTextRoom() const { return m_textRoom; }

protected:
    virtual ~SwgCuiChatRoomsBan();
    virtual void performActivate();

private:
    SwgCuiChatRoomsBan(const SwgCuiChatRoomsBan &);
    SwgCuiChatRoomsBan &operator=(const SwgCuiChatRoomsBan &);

    UIButton *m_buttonOk;                                                             // +88
    UIButton *m_buttonCancel;                                                         // +8c
    UITextbox *m_textbox;                                                             // +90
    UIText *m_textRoom;                                                               // +94
    uint32_t m_roomId;                                                                // +98
};

#endif
