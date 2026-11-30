// SwgCuiAvatarCustomize2.h -- the appearance screen of character creation: the avatar's customization groups (SwgCuiAvatarCustomizationBase) plus Next (the profession
// screen), Back (asks for confirmation, then returns to the species screen), Random (the current group) and Random All.
//
// Original layout: SwgCuiAvatarCustomizationBase 0x120 | +0x120 buttonNext | +0x124 buttonPrev | +0x128 buttonRandom | +0x12c buttonRandomAll.
//   (This reconstruction keeps the member ORDER, not the binary layout.)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCUSTOMIZE2_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCUSTOMIZE2_H

#include "SwgCuiAvatarCustomizationBase.h"

class CuiMessageBox;
class UIButton;

class SwgCuiAvatarCustomize2 : public SwgCuiAvatarCustomizationBase
{
public:
    explicit SwgCuiAvatarCustomize2(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);

    // the message box callback of the Back button: a Yes answer purges the creature pool when the screen deactivates and returns to the species screen
    static void onMessageBoxClosedConfirmCancel(const CuiMessageBox &box);
    static void applyConfirmCancelAnswer(bool affirmative);           // the body of the callback (a Yes / Ok answer)

    // the two process-wide flags of the translation unit, read by performDeactivate
    static bool purgePoolOnDeactivate();
    static bool purgeExtraPoolMembersOnDeactivate();

    UIButton *getButtonNext() const { return m_okButton; }
    UIButton *getButtonPrev() const { return m_cancelButton; }
    UIButton *getButtonRandom() const { return m_buttonRandom; }
    UIButton *getButtonRandomAll() const { return m_buttonRandomAll; }

protected:
    virtual ~SwgCuiAvatarCustomize2();                                // deleting destructor, mediator slot 8
    virtual void performActivate();
    virtual void performDeactivate();
    virtual void updateSelectedHairColorState();
    virtual void setGroup(const std::string &groupName);

private:
    SwgCuiAvatarCustomize2();
    SwgCuiAvatarCustomize2(const SwgCuiAvatarCustomize2 &);
    SwgCuiAvatarCustomize2 &operator=(const SwgCuiAvatarCustomize2 &);

    // the colour pickers show the columns of their palette and the palette indexes the character may use at the "not a designer" level
    void setColorPickerColumnAndMaxIndexes() const;

    UIButton *m_okButton;                                             // +0x120  "buttonNext"
    UIButton *m_cancelButton;                                         // +0x124  "buttonPrev"
    UIButton *m_buttonRandom;                                         // +0x128  "buttonRandom"
    UIButton *m_buttonRandomAll;                                      // +0x12c  "buttonRandomAll"
};

#endif
