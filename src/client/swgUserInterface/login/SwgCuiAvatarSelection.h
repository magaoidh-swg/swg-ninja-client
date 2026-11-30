// SwgCuiAvatarSelection.h -- the avatar list: name / galaxy / planet / status columns, the 3D preview of the chosen avatar, and the Next (enter the world), Create,
// Delete and Prev buttons.  Picking an avatar connects to its cluster's connection server and sends SelectCharacter.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 Receiver | +0x94 buttonNext | +0x98 buttonPrev | +0x9c buttonCreate | +0xa0 buttonDelete | +0xa4 textName
//   | +0xa8 table | +0xac viewer widget | +0xb0 / +0xb4 / +0xb8 message boxes | +0xbc delete pending after reconnect | +0xbd login connection wanted | +0xbe next pending
//   after reconnect | +0xbf create pending after reconnect | +0xc0 "auto actions done" | +0xc1 selection request pending | +0xc4 Callback * | +0xc8 selected AvatarInfo *
//   | +0xcc delete in flight | +0xd0 delete target AvatarInfo * | +0xd4 selection-changed countdown | +0xd8 waiting for the cluster connection | +0xd9 drop the cluster
//   connection | +0xdc requested cluster id | +0xe0 seconds since SelectCharacter | +0xe4 waiting for the scene | +0xe5 first refresh | +0xe8 deleteConfirmation page |
//   +0xec SwgCuiDeleteAvatarConfirmation *.
// (This code keeps the member ORDER, not the binary layout.)
//
// The table is the UITable widget: the widget calls go through SwgCuiLoginHost::Services::table*; the model is the real UITableModelDefault.
// The 3D preview is a CuiWidget3dObjectListViewer (another library, cuiWidgets3d): SwgCuiLoginHost::Services::viewer*.  SelectCharacter goes out through Services::send (the
// application binds it to LoginFlow::sendGame, so there is only one connection stack).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUIAVATARSELECTION_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUIAVATARSELECTION_H

#include "CuiLoginManager.h"
#include "CuiMediator.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "UIEventCallback.h"

#include <memory>

class SwgCuiDeleteAvatarConfirmation;
class UIButton;
class UIData;
class UIPage;
class UIText;
class UITableModelDefault;

class SwgCuiAvatarSelection : public CuiMediator, public UIEventCallback
{
public:
    enum Column { COL_NAME = 0, COL_CLUSTER = 1, COL_PLANET = 2, COL_STATUS = 3 };

    explicit SwgCuiAvatarSelection(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    void onClusterConnection(bool canLogin);
    void onClusterStatusChanged(bool);
    void onAvatarListChanged(bool);                                    // calls refresh(false)
    void onDeleteConfirmed(const CuiLoginManagerAvatarInfo &avatar);
    void onSceneChanged();

    void refresh(bool fixSelection);                                   // rebuilds the table from CuiLoginManager's avatar list
    void addRow(const CuiLoginManagerAvatarInfo &avatar);
    bool isAutoSelect() const;
    void onSelectionChanged();                                         // preview + planet cell of the selected row
    bool prepareSelection(bool checkCluster);                          // remembers the selected row's avatar, false (with a box) when it cannot be used
    void requestNext();
    void requestDelete();
    void sendDelete();
    void promptReconnect(bool forDelete);
    void requestCreate();
    void clearTableAndViewer();

    // views for the tests / host
    UITableModelDefault *getModel() const { return m_model; }
    UIWidget *getTable() const { return m_table; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIButton *getButtonPrev() const { return m_buttonPrev; }
    UIButton *getButtonCreate() const { return m_buttonCreate; }
    UIButton *getButtonDelete() const { return m_buttonDelete; }
    UIText *getTextName() const { return m_textName; }
    UIWidget *getViewer() const { return m_viewer; }
    SwgCuiDeleteAvatarConfirmation *getDeleteConfirmation() const { return m_deleteConfirmation; }
    const CuiLoginManagerAvatarInfo &getSelectedAvatar() const { return m_selectedAvatar; }
    bool isSelectionRequestPending() const { return m_selectionRequestPending; }
    bool isWaitingForScene() const { return m_waitingForScene; }
    bool isWaitingForClusterConnection() const { return m_waitingForClusterConnection; }
    bool isDropClusterConnection() const { return m_dropClusterConnection; }
    int getSelectionChangedCountdown() const { return m_selectionChangedCountdown; }
    void *getBox(int index) const { return index == 0 ? m_box0 : index == 1 ? m_box1 : m_box2; }
    MessageDispatch::Receiver &getReceiver() { return m_receiver; }

    // the avatar a confirmed delete refers to
    static CuiLoginManagerAvatarInfo &deleteAvatar();

protected:
    virtual ~SwgCuiAvatarSelection();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAvatarSelection();
    SwgCuiAvatarSelection(const SwgCuiAvatarSelection &);
    SwgCuiAvatarSelection &operator=(const SwgCuiAvatarSelection &);

    MessageDispatch::MemberFunctionReceiver<SwgCuiAvatarSelection> m_receiver;     // +0x88
    UIButton *m_buttonNext;                                            // +0x94  "buttonNext"
    UIButton *m_buttonPrev;                                            // +0x98  "buttonPrev"
    UIButton *m_buttonCreate;                                          // +0x9c  "buttonCreate"
    UIButton *m_buttonDelete;                                          // +0xa0  "buttonDelete"
    UIText *m_textName;                                                // +0xa4  "textName"
    UIWidget *m_table;                                                 // +0xa8  "table" (UITable)
    UITableModelDefault *m_model;                                      // the table's model (*(table + 0x120))
    UIWidget *m_viewer;                                                // +0xac  "ViewerWidget" (CuiWidget3dObjectListViewer)
    void *m_box0;                                                      // +0xb0  connecting to the cluster
    void *m_box1;                                                      // +0xb4  waiting for the delete reply
    void *m_box2;                                                      // +0xb8  reconnecting to the login server
    bool m_deletePendingAfterReconnect;                                // +0xbc
    bool m_loginConnectionWanted;                                      // +0xbd
    bool m_nextPendingAfterReconnect;                                  // +0xbe
    bool m_createPendingAfterReconnect;                                // +0xbf
    bool m_autoActionsDone;                                            // +0xc0
    bool m_selectionRequestPending;                                    // +0xc1
    std::unique_ptr<MessageDispatch::Callback> m_callback;             // +0xc4
    CuiLoginManagerAvatarInfo m_selectedAvatar;                        // +0xc8
    bool m_deleteInFlight;                                             // +0xcc
    CuiLoginManagerAvatarInfo m_deleteTarget;                          // +0xd0
    int m_selectionChangedCountdown;                                   // +0xd4
    bool m_waitingForClusterConnection;                                // +0xd8
    bool m_dropClusterConnection;                                      // +0xd9
    uint32_t m_requestedClusterId;                                     // +0xdc
    float m_secondsSinceSelect;                                        // +0xe0
    bool m_waitingForScene;                                            // +0xe4
    bool m_firstRefresh;                                               // +0xe5
    UIPage *m_deleteConfirmationPage;                                  // +0xe8  "deleteConfirmation"
    SwgCuiDeleteAvatarConfirmation *m_deleteConfirmation;              // +0xec
};

#endif
