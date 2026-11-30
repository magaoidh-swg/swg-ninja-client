// SwgCuiCommunity_Friend.h -- the "Friend" page of the community window: the friend table (name, online status, group, comment), the add / modify / remove controls
// and the options (notify about the online status, hide offline friends, ask before removing).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_FRIEND_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_FRIEND_H

#include "CommunityManager.h"
#include "SwgCuiCommunity.h"

class CuiMessageBox;
class UIButton;
class UICheckbox;
class UIComboBox;
class UITable;
class UITextbox;
namespace MessageDispatch { class Callback; }

class SwgCuiCommunity::Friend : public CuiMediator, public UIEventCallback
{
public:
    Friend(UIPage &page, const SwgCuiCommunity &communityMediator);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &message);
    virtual void OnTextboxChanged(UIWidget *context);

    void onFriendListChanged(const CommunityManager::Messages::FriendListChanged::Status &status);                 // buildFriendList
    void onFriendOnlineStatusChanged(const CommunityManager::Messages::FriendOnlineStatusChanged::Name &name);
    void onRemoveSelectedFriends(const CuiMessageBox &messageBox);

    enum Column
    {
        C_name = 0,
        C_onlineStatus = 1,
        C_group = 2,
        C_comment = 3,
        C_count = 4
    };

    // ---- private in the original; public for the tests ---------------------------------------------------------------------------------------------------
    void addFriend() const;
    void removeSelectedFriends();
    void removeFriendFromServer(const Unicode::String &name) const;
    void buildFriendList();

    bool isFriendListPopulated() const { return m_friendListPopulated; }
    UIButton *getRemoveButton() const { return m_removeButton; }
    UIButton *getMailButton() const { return m_mailButton; }
    UIButton *getSelectAllButton() const { return m_selectAllButton; }
    UIButton *getAddButton() const { return m_addButton; }
    UIButton *getClearButton() const { return m_clearButton; }
    UITextbox *getNameTextBox() const { return m_nameTextBox; }
    UITextbox *getGroupTextBox() const { return m_groupTextBox; }
    UIComboBox *getGroupComboBox() const { return m_groupComboBox; }
    UITextbox *getCommentTextBox() const { return m_commentTextBox; }
    UICheckbox *getNotifyOnlineStatusCheckBox() const { return m_notifyOnlineStatusCheckBox; }
    UICheckbox *getHideOfflineCheckBox() const { return m_hideOfflineCheckBox; }
    UICheckbox *getRemovalConfirmationCheckBox() const { return m_removalConfirmationCheckBox; }
    UITable *getFriendTable() const { return m_friendTable; }

    // the "FriendRemovalConfirmation" option
    static bool getFriendRemovalConfirmation();
    static void setFriendRemovalConfirmation(bool on);

protected:
    virtual ~Friend();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    Friend(const Friend &);
    Friend &operator=(const Friend &);

    const SwgCuiCommunity &m_communityMediator;                                                // +0x88
    UIButton *m_removeButton;                                                                  // +0x8c "buttonRemove"
    UIButton *m_mailButton;                                                                    // +0x90 "buttonMailGroup"
    UIButton *m_selectAllButton;                                                               // +0x94 "buttonSelectAll"
    UIButton *m_addButton;                                                                     // +0x98 "buttonAdd"
    UIButton *m_clearButton;                                                                   // +0x9c "buttonClear"
    UITextbox *m_nameTextBox;                                                                  // +0xa0 "textboxName"
    UITextbox *m_groupTextBox;                                                                 // +0xa4 "textboxGroup"
    UIComboBox *m_groupComboBox;                                                               // +0xa8 "comboGroup"
    UITextbox *m_commentTextBox;                                                               // +0xac "textboxComment"
    UICheckbox *m_notifyOnlineStatusCheckBox;                                                  // +0xb0 "checkNotify"
    UICheckbox *m_hideOfflineCheckBox;                                                         // +0xb4 "checkHideOffline"
    UICheckbox *m_removalConfirmationCheckBox;                                                 // +0xb8 "checkRemoveConfirmation"
    UITable *m_friendTable;                                                                    // +0xbc "tableFriends"
    MessageDispatch::Callback *m_callBack;                                                     // +0xc0
    bool m_friendListPopulated;                                                                // +0xc4
};

#endif
