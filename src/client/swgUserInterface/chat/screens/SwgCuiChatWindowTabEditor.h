// SwgCuiChatWindowTabEditor.h -- the chat tab editor (RTTI .?AVTabEditor@SwgCuiChatWindow@@, i.e. SwgCuiChatWindow::TabEditor; page "/pda.ChatTabEditor"): two lists, the channels
// the tab shows and the channels it could show (the fixed channels it lacks and the chat rooms the player has entered); Add / Remove move a channel (double click does the
// same), "default" picks the channel text typed into the tab goes to, "join" opens the chat room browser, a textbox renames the tab, Ok publishes the changed tab through
// the ChangeCompleted message (the chat window updates the real tab) and closes.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATWINDOWTABEDITOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATWINDOWTABEDITOR_H

#include "CuiMediator.h"
#include "SwgCuiChatWindowTypes.h"
#include "Transceiver.h"
#include "UIEventCallback.h"

class CuiChatRoomDataNode;
class UIButton;
class UIData;
class UIList;
class UIText;
class UITextbox;

class SwgCuiChatWindowTabEditor : public CuiMediator, public UIEventCallback
{
public:
    typedef SwgCuiChatWindow::Tab Tab;
    typedef SwgCuiChatWindow::ChannelId ChannelId;

    struct Messages
    {
        struct ChangeCompleted
        {
            typedef Tab Payload;
        };
    };
    typedef MessageDispatch::Transceiver<const Tab &, Messages::ChangeCompleted> ChangeCompletedTransceiver;
    static ChangeCompletedTransceiver &getChangeCompletedTransceiver();               // the static transceiver (the chat window connects its receiver to it)

    explicit SwgCuiChatWindowTabEditor(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    static SwgCuiChatWindowTabEditor *createInto(UIPage &parent);
    void setTab(const Tab &tab);
    int getTabId() const;                                                             // (inline: the tab's id)

    bool handleChatRoomJoin(const CuiChatRoomDataNode &roomNode);
    void handleChatRoomLeave(const CuiChatRoomDataNode &roomNode);

    // ---- private in the original; public for the tests ------------------------------------------------------------------------------------------
    void updateFromListState();
    void reset();
    void addChannel();
    void removeChannel();
    void joinChannel();
    void setDefaultChannel();

    // the channel the selected row of a list stands for (false: no selection, a row without data, type or name)
    static bool getChannelIdFromList(UIList &list, ChannelId &id);
    // the list row (Text = display name, ChannelName, ChannelType)
    static UIData *createDataFromChannelId(const ChannelId &id);

    const Tab &getTab() const { return *m_tab; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonAdd() const { return m_buttonAdd; }
    UIButton *getButtonRemove() const { return m_buttonRemove; }
    UIButton *getButtonJoin() const { return m_buttonJoin; }
    UIButton *getButtonDefault() const { return m_buttonDefault; }
    UIList *getListAvailable() const { return m_listAvailable; }
    UIList *getListCurrent() const { return m_listCurrent; }
    UIText *getTextDefault() const { return m_textDefault; }
    UITextbox *getTextboxSetName() const { return m_textboxSetName; }

protected:
    virtual ~SwgCuiChatWindowTabEditor();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiChatWindowTabEditor(const SwgCuiChatWindowTabEditor &);
    SwgCuiChatWindowTabEditor &operator=(const SwgCuiChatWindowTabEditor &);

    Tab *m_tab;                                                                       // +88
    UIButton *m_buttonOk;                                                             // +8c
    UIButton *m_buttonCancel;                                                         // +90
    UIButton *m_buttonAdd;                                                            // +94
    UIButton *m_buttonRemove;                                                         // +98
    UIButton *m_buttonJoin;                                                           // +9c
    UIButton *m_buttonDefault;                                                        // +a0
    UIList *m_listAvailable;                                                          // +a4
    UIList *m_listCurrent;                                                            // +a8
    UIText *m_textDefault;                                                            // +ac
    UITextbox *m_textboxSetName;                                                      // +b0
    bool m_ignoreListChange;                                                          // +b4
};

#endif
