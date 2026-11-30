// SwgCuiDeleteAvatarConfirmation.h -- the "type delete <name>" confirmation page of the avatar selection screen.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Callback * | +0x8c buttonOk | +0x90 buttonCancel | +0x94 textBoxAvatar (UITextbox)
//   | +0x98 textInstructions (UIText) | +0xa0 CuiLoginManagerAvatarInfo (0x30 bytes)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUIDELETEAVATARCONFIRMATION_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUIDELETEAVATARCONFIRMATION_H

#include "CuiLoginManager.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIButton;
class UIPage;
class UIText;
class UITextbox;

class SwgCuiDeleteAvatarConfirmation : public CuiMediator, public UIEventCallback
{
public:
    // the message emitted when the user typed the confirmation: MessageDispatch::Transceiver<const CuiLoginManagerAvatarInfo &, Message::DeleteAvatarConfirmation>
    struct Message
    {
        struct DeleteAvatarConfirmation {};
    };

    explicit SwgCuiDeleteAvatarConfirmation(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    // remembers the avatar and writes the instruction text; deactivates itself when the avatar's cluster is unknown
    void setAvatar(const CuiLoginManagerAvatarInfo &avatar);
    void confirm();
    const CuiLoginManagerAvatarInfo &getAvatar() const { return m_avatar; }
    UITextbox *getTextBoxAvatar() const { return m_textBoxAvatar; }
    UIText *getTextInstructions() const { return m_textInstructions; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }

protected:
    virtual ~SwgCuiDeleteAvatarConfirmation();

private:
    SwgCuiDeleteAvatarConfirmation();
    SwgCuiDeleteAvatarConfirmation(const SwgCuiDeleteAvatarConfirmation &);
    SwgCuiDeleteAvatarConfirmation &operator=(const SwgCuiDeleteAvatarConfirmation &);

    UIButton *m_buttonOk;                                              // +0x8c  "buttonOk"
    UIButton *m_buttonCancel;                                          // +0x90  "buttonCancel"
    UITextbox *m_textBoxAvatar;                                        // +0x94  "textBoxAvatar"
    UIText *m_textInstructions;                                        // +0x98  "textInstructions"
    CuiLoginManagerAvatarInfo m_avatar;                                // +0xa0
};

#endif
