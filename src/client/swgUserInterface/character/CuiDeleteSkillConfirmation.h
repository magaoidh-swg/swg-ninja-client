// CuiDeleteSkillConfirmation.h -- the "type yes to surrender this skill" confirmation page of the skills screen.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonOk | +0x8c buttonCancel | +0x90 textBox (UITextbox) | +0x94 textInstructions (UIText)
//   | +0x98 std::string skill (begin / end / end-of-storage, 12 bytes)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_CUIDELETESKILLCONFIRMATION_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_CUIDELETESKILLCONFIRMATION_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <string>

class UIButton;
class UIPage;
class UIText;
class UITextbox;

class CuiDeleteSkillConfirmation : public CuiMediator, public UIEventCallback
{
public:
    // the message emitted when the user confirmed: MessageDispatch::Transceiver<const std::string &, Message::DeleteSkillConfirmation> (global transceiver
    // emit); CuiSkillManager::onDeleteSkillConfirmation listens to it
    struct Message
    {
        struct DeleteSkillConfirmation {};
    };

    explicit CuiDeleteSkillConfirmation(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    // remembers the skill and writes the instruction text -- "ui:skill_delete_you_requested" + "ui:skill_delete_skill" + the localized skill name + "\n\n"
    // + "ui:skill_delete_confirm" -- into textInstructions; the text box is cleared
    void setSkill(const std::string &skillName);
    // nothing at all happens while the text box is empty; when the typed text is "y", "ye" or "yes" (case blind) the DeleteSkillConfirmation message goes out and the page closes; any other text opens an info box: "ui:skill_delete_incorrect_text" + "ui:skill_delete_you_entered" + typed text + "\n" + "ui:skill_delete_required_yes"
    void confirm();
    const std::string &getSkill() const { return m_skill; }
    UITextbox *getTextBox() const { return m_textBox; }
    UIText *getTextInstructions() const { return m_textInstructions; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }


protected:
    virtual ~CuiDeleteSkillConfirmation();
    // vtable slots 9 / 10: pointer + keyboard input claimed and the toggle claim released while the page is up, the opposite on deactivation
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiDeleteSkillConfirmation();
    CuiDeleteSkillConfirmation(const CuiDeleteSkillConfirmation &);
    CuiDeleteSkillConfirmation &operator=(const CuiDeleteSkillConfirmation &);

    UIButton *m_buttonOk;                                              // +0x88  "buttonOk"
    UIButton *m_buttonCancel;                                          // +0x8c  "buttonCancel"
    UITextbox *m_textBox;                                              // +0x90  "textBox"
    UIText *m_textInstructions;                                        // +0x94  "textInstructions"
    std::string m_skill;                                               // +0x98
};

#endif
