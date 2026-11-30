// SwgCuiChatRoomsWho.h -- the "who is in this chat room" window (page "/pda.chatroomWho", one per room): the room's path, title, creator, owner and the private / moderated
// answers, and a table of every avatar that is present, invited, moderator or banned with an icon per state; the buttons Op / DeOp, Kick, Invite / Uninvite and Ban / Unban act
// on the selected avatar (visible by what the player may do), "ChatRoom" opens the chat room browser.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSWHO_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSWHO_H

#include "CuiChatRoomDataNode.h"
#include "CuiMediator.h"
#include "GameMessageTypes.h"
#include "Transceiver.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <vector>

class CuiChatRoomDataNode;
class UIButton;
class UIPage;
class UITable;
class UIText;

class SwgCuiChatRoomsWho : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiChatRoomsWho(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    static SwgCuiChatRoomsWho *createInto(UIPage &parent);
    static SwgCuiChatRoomsWho *getMediatorForRoom(uint32_t roomId);
    static size_t getMediatorCount();                                                 // the size of the static list

    void setRoomId(uint32_t roomId);
    uint32_t getRoomId() const { return m_roomId; }

    // ---- private in the original; public for the tests ------------------------------------------------------------------------------------------
    ChatAvatarId getSelectedAvatar() const;
    void resetTable();
    void resetInfo();
    void onRoomModified(const uint32_t &roomId);
    void op(bool b);
    void uninvite();
    void kick();
    void invite();
    void ban();
    void unban();

    typedef std::map<Unicode::String, uint32_t> MemberMap;
    enum MemberFlags { B_present = 1, B_invited = 2, B_moderator = 4, B_banned = 8 };
    // just below the plan range: the short name of every avatar of the list into the map with the flag or-ed in
    static void insertMembers(MemberMap &members, const CuiChatRoomDataNode::AvatarVector &av, uint32_t flag);

    UIButton *getButtonChatRoom() const { return m_buttonChatRoom; }
    UIButton *getButtonDeOp() const { return m_buttonDeOp; }
    UIButton *getButtonInvite() const { return m_buttonInvite; }
    UIButton *getButtonKick() const { return m_buttonKick; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonOp() const { return m_buttonOp; }
    UIButton *getButtonUninvite() const { return m_buttonUninvite; }
    UIButton *getButtonBan() const { return m_buttonBan; }
    UIButton *getButtonUnban() const { return m_buttonUnban; }
    UITable *getTable() const { return m_table; }
    UIText *getTextName() const { return m_textName; }
    UIText *getTextCreator() const { return m_textCreator; }
    UIText *getTextModerated() const { return m_textModerated; }
    UIText *getTextOwner() const { return m_textOwner; }
    UIText *getTextPrivate() const { return m_textPrivate; }
    UIText *getTextTitle() const { return m_textTitle; }
    const Unicode::String &getPathIconPresent() const { return m_pathIconPresent; }
    const Unicode::String &getPathIconInvited() const { return m_pathIconInvited; }
    const Unicode::String &getPathIconModerator() const { return m_pathIconModerator; }
    const Unicode::String &getPathIconBanned() const { return m_pathIconBanned; }
    const Unicode::String &getPathIconInvitedBanned() const { return m_pathIconInvitedBanned; }

protected:
    virtual ~SwgCuiChatRoomsWho();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiChatRoomsWho(const SwgCuiChatRoomsWho &);
    SwgCuiChatRoomsWho &operator=(const SwgCuiChatRoomsWho &);

    UIButton *m_buttonChatRoom;                                                       // +88
    UIButton *m_buttonDeOp;                                                           // +8c
    UIButton *m_buttonInvite;                                                         // +90
    UIButton *m_buttonKick;                                                           // +94
    UIButton *m_buttonOk;                                                             // +98
    UIButton *m_buttonOp;                                                             // +9c
    UIButton *m_buttonUninvite;                                                       // +a0
    UIButton *m_buttonBan;                                                            // +a4
    UIButton *m_buttonUnban;                                                          // +a8
    UITable *m_table;                                                                 // +ac
    UIText *m_textName;                                                               // +b0
    UIText *m_textCreator;                                                            // +b4
    UIText *m_textModerated;                                                          // +b8
    UIText *m_textOwner;                                                              // +bc
    UIText *m_textPrivate;                                                            // +c0
    UIText *m_textTitle;                                                              // +c4
    uint32_t m_roomId;                                                                // +c8
    Unicode::String m_pathIconPresent;                                                // +cc
    Unicode::String m_pathIconInvited;                                                // +d8
    Unicode::String m_pathIconModerator;                                              // +e4
    Unicode::String m_pathIconBanned;                                                 // +f0
    Unicode::String m_pathIconInvitedBanned;                                          // +fc
    MessageDispatch::Callback *m_callback;                                            // +108
};

#endif
