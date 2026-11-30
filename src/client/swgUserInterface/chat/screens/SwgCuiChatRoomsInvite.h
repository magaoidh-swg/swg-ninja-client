// SwgCuiChatRoomsInvite.h -- the "invite an avatar to this chat room" dialog (page "/pda.chatroomInvite", one per workspace, opened from the Who window): a textbox for the
// avatar name, the room's short path, Ok invites, Cancel closes.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSINVITE_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSINVITE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <cstdint>

class CuiWorkspaceHost;
class UIButton;
class UIText;
class UITextbox;

class SwgCuiChatRoomsInvite : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiChatRoomsInvite(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);

    static SwgCuiChatRoomsInvite *createInto(UIPage &parent);
    static SwgCuiChatRoomsInvite *findMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId);
    static SwgCuiChatRoomsInvite *getMediatorForRoom(CuiWorkspaceHost &workspace, uint32_t roomId);
    void setRoomId(uint32_t roomId);
    uint32_t getRoomId() const { return m_roomId; }

    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UITextbox *getTextbox() const { return m_textbox; }
    UIText *getTextRoom() const { return m_textRoom; }

protected:
    virtual ~SwgCuiChatRoomsInvite();
    virtual void performActivate();

private:
    SwgCuiChatRoomsInvite(const SwgCuiChatRoomsInvite &);
    SwgCuiChatRoomsInvite &operator=(const SwgCuiChatRoomsInvite &);

    UIButton *m_buttonOk;                                                             // +88
    UIButton *m_buttonCancel;                                                         // +8c
    UITextbox *m_textbox;                                                             // +90
    UIText *m_textRoom;                                                               // +94
    uint32_t m_roomId;                                                                // +98
};

#endif
