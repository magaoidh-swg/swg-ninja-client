// SwgCuiChatRooms.h -- the chat room browser ("WS_ChatRooms", page "/pda.ChatRooms"): the tree of the galaxy's chat rooms, the selected room's path / title / creator /
// owner / members, and the Join / Leave / Refresh / Create / Delete / Who / Done buttons.  Create opens SwgCuiChatRoomsCreate, Who the "chatRoomWho" action
// (SwgCuiChatRoomsWho), Delete asks to confirm in a yes / no box.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMS_H

#include "CuiMediator.h"
#include "Transceiver.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <cstdint>
#include <string>

class CuiChatRoomDataNode;
class CuiMessageBox;
class UIButton;
class UIDataSourceBase;
class UIDataSourceContainer;
class UISliderbar;
class UIText;
class UIWidget;

class SwgCuiChatRooms : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "WS_ChatRooms"
    static const char *const PagePath;           // "/pda.ChatRooms"

    explicit SwgCuiChatRooms(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // ---- private in the original; public for the tests ------------------------------------------------------------------------------------------
    void updateTree();
    void updateText();
    void updateButtons();
    void onRoomsModified(const uint32_t &roomId);
    void updateRoomNode(const CuiChatRoomDataNode &node);
    const CuiChatRoomDataNode *getSelectedChatRoom() const;
    void join();
    void refresh();
    void leave();
    void create();
    void destroy(uint32_t roomId, bool confirmed);
    void who();
    void onMessageBoxClosedConfirmDestroy(const CuiMessageBox &box);

    // the TU's anonymous namespace; the addresses sit just below the plan range of this package: one tree node of a room and the whole tree below it
    static void setupDataSourceObject(UIDataSourceBase &obj, const CuiChatRoomDataNode &roomNode, const Unicode::String &iconJoinPath);
    static void populateDataSource(UIDataSourceContainer &container, const CuiChatRoomDataNode &room, const Unicode::String &iconJoinPath);

    UIButton *getButtonJoin() const { return m_buttonJoin; }
    UIButton *getButtonLeave() const { return m_buttonLeave; }
    UIButton *getButtonRefresh() const { return m_buttonRefresh; }
    UIButton *getButtonDone() const { return m_buttonDone; }
    UIButton *getButtonCreate() const { return m_buttonCreate; }
    UIButton *getButtonDelete() const { return m_buttonDelete; }
    UIButton *getButtonWho() const { return m_buttonWho; }
    UIText *getTextPath() const { return m_textPath; }
    UIText *getTextTitle() const { return m_textTitle; }
    UIText *getTextCreator() const { return m_textCreator; }
    UIText *getTextOwner() const { return m_textOwner; }
    UIText *getTextMembers() const { return m_textMembers; }
    UIWidget *getTree() const { return m_tree; }
    const Unicode::String &getIconJoinPath() const { return m_iconJoinPath; }
    uint32_t getRoomIdToDestroy() const { return m_roomIdToDestroy; }

protected:
    virtual ~SwgCuiChatRooms();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiChatRooms(const SwgCuiChatRooms &);
    SwgCuiChatRooms &operator=(const SwgCuiChatRooms &);

    UIButton *m_buttonJoin;                                                           // +88
    UIButton *m_buttonLeave;                                                          // +8c
    UIButton *m_buttonRefresh;                                                        // +90
    UIButton *m_buttonDone;                                                           // +94
    UIButton *m_buttonCreate;                                                         // +98
    UIButton *m_buttonDelete;                                                         // +9c
    UIButton *m_buttonWho;                                                            // +a0
    UIText *m_textPath;                                                               // +a4
    UIText *m_textTitle;                                                              // +a8
    UIText *m_textCreator;                                                            // +ac
    UIText *m_textOwner;                                                              // +b0
    UIText *m_textMembers;                                                            // +b4
    UIWidget *m_tree;                                                                 // +b8 (UITreeView)
    UISliderbar *m_slider;                                                            // +bc
    MessageDispatch::Callback *m_callback;                                            // +c0
    bool m_sliderDirection;                                                           // +c4
    Unicode::String m_iconJoinPath;                                                   // +c8
    uint32_t m_roomIdToDestroy;                                                       // +d4
};

#endif
