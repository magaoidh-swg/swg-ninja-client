// SwgCuiPersistentMessageBrowser.h -- the mail window: a table of the player's mail (status, sender, subject, date), the text of the selected mail, its attachments
// and the New / Reply / Forward / Delete / OK buttons.
//
//
// Original layout (sizeof 0xbc): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UITable *table | +0x8c UIButton *buttonOk | +0x90 buttonNew | +0x94 buttonDelete |
//   +0x98 buttonReply | +0x9c buttonForward | +0xa0 UIText *textBody | +0xa4 MessageDispatch::Callback * | +0xa8 UITableModelDefault * (the table's model, held) |
//   0xac UIPage *volumeAttach (a UIVolumePage) | +0xb0 attachment list | +0xb4 int the row selected when the window was deactivated | +0xb8 int the vertical
//   scroll position of the table at that moment.
// The table (UITable, package) has four columns of the model: 0 status ('N' new, 'U' unread, 'R' read), 1 sender (short name), 2 subject, 3 date (sorted by the
// zero padded time stamp).  A row is named by the decimal message id.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIPERSISTENTMESSAGEBROWSER_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIPERSISTENTMESSAGEBROWSER_H

#include "CuiMediator.h"
#include "GameMessageTypes.h"
#include "UIEventCallback.h"

#include <string>
#include <vector>

class MailAttachmentList;
class StringId;
class UIPage;
class UIPopupMenu;
class UIText;
class UITable;
class UITableModelDefault;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiPersistentMessageBrowser : public CuiMediator, public UIEventCallback
{
public:
    typedef PersistentMailData Data;                                  // ChatPersistentMessageToClientData (0x58 bytes in the original)

    explicit SwgCuiPersistentMessageBrowser(UIPage &page);

    // UIEventCallback -
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // ---- the manager's messages (the three OwnedTransceivers performActivate connects) -----------------------------------------------------------------------------
    void onHeaderReceived(const Data &data);                           // addRow
    void onBodyReceived(const Data &data);
    void onEmailListChanged(const bool &changed);                      // refreshList

    // ---- the window ---------------------------------------------------------------------------------------------------------------------------------------------------
    void refreshList();                                                // model emptied and refilled from CuiPersistentMessageManager::getDataVector
    void addRow(const Data &data);
    void updateRow(const Data &data);
    int findRow(const Data &data) const;
    const Data *getRowMessage(int visualRow) const;
    const Data *getCurrentMessage() const;                             // the last selected row
    void getSelectedMessages(std::vector<const Data *> &out) const;
    void updateBody();
    void updateAttachments();
    void deleteSelected();
    void reply(const StringId &prefix, const ChatAvatarId &replyTo);   // a reply (reply_prefix, the sender) or a forward (fwd_prefix, nobody)
    UIPopupMenu *createContextMenu(int attachmentIndex);
    void saveAttachment(int index);
    void openAttachment(int index);                                    // only validates the index, like the original

    UITable *getTable() const { return m_table; }
    UIWidget *getButtonOk() const { return m_buttonOk; }
    UIWidget *getButtonNew() const { return m_buttonNew; }
    UIWidget *getButtonDelete() const { return m_buttonDelete; }
    UIWidget *getButtonReply() const { return m_buttonReply; }
    UIWidget *getButtonForward() const { return m_buttonForward; }
    UIText *getTextBody() const { return m_textBody; }
    UIPage *getVolumeAttach() const { return m_volumeAttach; }
    UITableModelDefault *getTableModel() const { return m_tableModel; }
    MailAttachmentList &getAttachments() const { return *m_attachments; }
    int getSavedRow() const { return m_savedRow; }
    int getSavedScroll() const { return m_savedScroll; }

    static const char *const PopupSave;                                // "popup_save"
    static const char *const PopupSaveAll;                             // "popup_saveAll"

protected:
    virtual ~SwgCuiPersistentMessageBrowser();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiPersistentMessageBrowser();
    SwgCuiPersistentMessageBrowser(const SwgCuiPersistentMessageBrowser &);
    SwgCuiPersistentMessageBrowser &operator=(const SwgCuiPersistentMessageBrowser &);

    UITable *m_table;                                                  // +0x88 "table" (UITable, type 0x55)
    UIWidget *m_buttonOk;                                              // +0x8c "buttonOk"
    UIWidget *m_buttonNew;                                             // +0x90 "buttonNew"
    UIWidget *m_buttonDelete;                                          // +0x94 "buttonDelete"
    UIWidget *m_buttonReply;                                           // +0x98 "buttonReply"
    UIWidget *m_buttonForward;                                         // +0x9c "buttonForward"
    UIText *m_textBody;                                                // +0xa0 "textBody" (UIText, type 0x23)
    MessageDispatch::Callback *m_callback;                             // +0xa4
    UITableModelDefault *m_tableModel;                                 // +0xa8 (*(table + 0x120), held with Attach)
    UIPage *m_volumeAttach;                                            // +0xac "volumeAttach" (UIVolumePage, type 0x27)
    MailAttachmentList *m_attachments;                                 // +0xb0
    int m_savedRow;                                                    // +0xb4
    int m_savedScroll;                                                 // +0xb8
};

#endif
