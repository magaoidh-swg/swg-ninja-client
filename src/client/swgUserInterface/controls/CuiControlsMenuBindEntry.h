// CuiControlsMenuBindEntry.h -- the key capture dialog of the controls menu: the player presses the new key / mouse button / joystick control for a command; the dialog shows
// what it recorded and asks before it overwrites the binding of another command.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTROLS_CUICONTROLSMENUBINDENTRY_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTROLS_CUICONTROLSMENUBINDENTRY_H

#include "CuiMediator.h"
#include "Emitter.h"
#include "InputMap.h"
#include "IoWin.h"
#include "Receiver.h"
#include "UIEventCallback.h"

#include <string>

class CuiControlsMenuBindEntry;
class CuiMessageBox;
class UIButton;
class UIPage;
class UIText;

// the IoWin on top of the stack while the dialog waits for the new control (vtable, 0x14 bytes: IoWin 0xc | +0xc the dialog | +0x10 kill me | +0x11 | +0x12 paused)
class CuiControlsMenuBindWin : public IoWin
{
public:
    CuiControlsMenuBindWin(const char *debugName, CuiControlsMenuBindEntry *owner);
    virtual ~CuiControlsMenuBindWin();
    virtual IoResult processEvent(IoEvent *event);

    void setKillMe() { m_killMe = true; }                                                  // +0x10
    void setPaused(bool paused) { m_paused = paused; }                                     // +0x12
    bool isPaused() const { return m_paused; }

private:
    CuiControlsMenuBindEntry *m_owner;                                                     // +0x0c
    bool m_killMe;                                                                         // +0x10
    bool m_unused11;                                                                       // +0x11
    bool m_paused;                                                                         // +0x12
};

class CuiControlsMenuBindEntry : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver, public MessageDispatch::Emitter
{
public:
    struct Messages
    {
        static const char *const UPDATE_BINDING;      // "CuiControlsMenuBindEntry::Messages::UPDATE_BINDING"
    };

    explicit CuiControlsMenuBindEntry(UIPage &page);

    // the dialog binds a control of `inputMap` (the controls menu's scratch map) to `command`
    void setup(InputMap *inputMap, const InputMap::Command *command);
    // false = the dialog stays open (invalid control type, or a box asks first); true = the binding was made
    bool tryBind();
    void updateBindText();
    bool isInButtons(const UIPoint &point) const;

    // UIEventCallback
    virtual void OnButtonPressed(UIWidget *context);

    // MessageDispatch::Receiver: the boxes this dialog opened -
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    InputMap *getInputMap() const { return m_inputMap; }
    const InputMap::Command *getCommand() const { return m_command; }
    const InputMap::BindInfo &getBindInfo() const { return m_bindInfo; }
    void setBindInfo(const InputMap::BindInfo &bind) { m_bindInfo = bind; }        // test support / BindWin
    CuiControlsMenuBindWin *getBindWin() const { return m_bindWin; }
    CuiMessageBox *getMessageBox() const { return m_box; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIText *getTextBind() const { return m_textBind; }
    UIText *getTextBindResult() const { return m_textBindResult; }

    static const char *const PointerToggleCommand;                         // "CMD_uiPointerToggle"

protected:
    virtual ~CuiControlsMenuBindEntry();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiControlsMenuBindEntry();
    CuiControlsMenuBindEntry(const CuiControlsMenuBindEntry &);
    CuiControlsMenuBindEntry &operator=(const CuiControlsMenuBindEntry &);

    void showBox(CuiMessageBox *box);                                      // m_box := box, connect the receiver to its messages

    UIButton *m_buttonCancel;                                              // +0x9c
    UIButton *m_buttonOk;                                                  // +0xa0
    UIText *m_textBind;                                                    // +0xa4
    UIText *m_textBindResult;                                              // +0xa8
    const InputMap::Command *m_command;                                    // +0xac
    InputMap *m_inputMap;                                                  // +0xb0
    InputMap::BindInfo m_bindInfo;                                         // +0xb4
    CuiControlsMenuBindWin *m_bindWin;                                     // +0xc0
    CuiMessageBox *m_box;                                                  // +0xc4
    bool m_tryBindStarted;                                                 // +0xc8
    bool m_conflictConfirmed;                                              // +0xc9
    bool m_boxPending;                                                     // +0xca
    bool m_savedDiscardIdenticalJoystick;                                  // +0xcb

    friend class CuiControlsMenuBindWin;
};

#endif
