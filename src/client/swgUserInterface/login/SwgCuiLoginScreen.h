// SwgCuiLoginScreen.h -- the SOE login page: user name / password boxes, "Finish" (log in), "Local" (single player) and "Cancel" (leave the game).  Replaces the Win32
// credential dialog of the reconstruction's --login-test path.
//
// Original layout (x86): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Receiver | +0x94 CancelButton | +0x98 FinishButton | +0x9c LocalButton |
//   +0xa0 UsernameTextbox | +0xa4 PasswordTextbox | +0xa8 connecting message box | +0xac "auto login tried" | +0xb0 MessageDispatch::Callback * | +0xb4 avatar list changed |
//   +0xb8 pageSession | +0xbc pageNormal | +0xc0 connecting.  (This reconstruction keeps the member ORDER; it does not keep the binary layout.)
//
// CREDENTIALS: the user name and password are read from the two text boxes in ok() and handed to GameNetwork through the host hooks.  They are never logged, copied
// into messages or kept in members of this class.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINSCREEN_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINSCREEN_H

#include "CuiMediator.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "UIEventCallback.h"

#include <memory>

class UIButton;
class UIPage;
class UITextbox;

class SwgCuiLoginScreen : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiLoginScreen(UIPage &page);

    virtual void update(float deltaTimeSecs);                          // once the avatar list arrived: LoginScreen -> AvatarSelection
    virtual void OnButtonPressed(UIWidget *context);

    void ok();                                                         // the "Finish" action (also run by the auto login)
    // MessageDispatch::Receiver::receiveMessage of the screen ("LoginConnectionOpened" / "LoginConnectionClosed" from GameNetwork and the connecting
    // box's CuiMessageBox messages)
    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    void onAvatarListChanged(bool);

    // state views for the tests / host
    bool isConnecting() const { return m_connecting; }
    bool hasAvatarListChanged() const { return m_avatarListChanged; }
    void *getConnectBox() const { return m_connectBox; }
    UITextbox *getUsernameTextbox() const { return m_usernameTextbox; }
    UITextbox *getPasswordTextbox() const { return m_passwordTextbox; }
    UIButton *getFinishButton() const { return m_finishButton; }
    UIButton *getLocalButton() const { return m_localButton; }
    UIButton *getCancelButton() const { return m_cancelButton; }
    UIPage *getPageSession() const { return m_pageSession; }
    UIPage *getPageNormal() const { return m_pageNormal; }
    MessageDispatch::Receiver &getReceiver() { return m_receiver; }

protected:
    virtual ~SwgCuiLoginScreen();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiLoginScreen();
    SwgCuiLoginScreen(const SwgCuiLoginScreen &);
    SwgCuiLoginScreen &operator=(const SwgCuiLoginScreen &);

    MessageDispatch::MemberFunctionReceiver<SwgCuiLoginScreen> m_receiver;     // +0x88
    UIButton *m_cancelButton;                                          // +0x94  "CancelButton"
    UIButton *m_finishButton;                                          // +0x98  "FinishButton"
    UIButton *m_localButton;                                           // +0x9c  "LocalButton"
    UITextbox *m_usernameTextbox;                                      // +0xa0  "UsernameTextbox"
    UITextbox *m_passwordTextbox;                                      // +0xa4  "PasswordTextbox"
    void *m_connectBox;                                                // +0xa8
    bool m_autoLoginTried;                                             // +0xac
    std::unique_ptr<MessageDispatch::Callback> m_callback;             // +0xb0
    bool m_avatarListChanged;                                          // +0xb4
    UIPage *m_pageSession;                                             // +0xb8  "pageSession"
    UIPage *m_pageNormal;                                              // +0xbc  "pageNormal"
    bool m_connecting;                                                 // +0xc0
};

#endif
