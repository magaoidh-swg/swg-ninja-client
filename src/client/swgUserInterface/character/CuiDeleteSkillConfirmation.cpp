// CuiDeleteSkillConfirmation.cpp -- see CuiDeleteSkillConfirmation.h.
#include "CuiDeleteSkillConfirmation.h"

#include "CuiMessageBox.h"
#include "CuiSkillManager.h"
#include "SwgCuiCharacterStringIds.h"
#include "SwgCuiCharacterUtil.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"

#include <cwctype>

namespace
{
    // on two strings of the same length: every character compared after towlower
    bool equalsIgnoreCase(const Unicode::String &a, const char *ascii)
    {
        size_t n = 0;
        while (ascii[n])
            ++n;
        if (a.size() != n)
            return false;
        for (size_t i = 0; i < n; ++i)
            if (std::towlower(static_cast<wint_t>(a[i])) != std::towlower(static_cast<wint_t>(static_cast<unsigned char>(ascii[i]))))
                return false;
        return true;
    }

}

CuiDeleteSkillConfirmation::CuiDeleteSkillConfirmation(UIPage &page)
: CuiMediator("CuiDeleteSkillConfirmation", page),
  UIEventCallback(),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_textBox(nullptr),
  m_textInstructions(nullptr),
  m_skill()
{
    setState(MS_closeable);                                                         // states |= 4
    setState(MS_closeDeactivates);                                                  // states |= 0x4000
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    registerMediatorObject(*m_buttonOk, true);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    registerMediatorObject(*m_buttonCancel, true);
    getCodeDataObject(TUITextbox, m_textBox, "textBox", false);                     // the Fatal
    m_textBox->SetLocalText(UIString());
    getCodeDataObject(TUIText, m_textInstructions, "textInstructions", false);
    SwgCuiCharacterUtil::clearText(*m_textInstructions);
}

CuiDeleteSkillConfirmation::~CuiDeleteSkillConfirmation()
{
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_textBox = nullptr;
    m_textInstructions = nullptr;
}

void CuiDeleteSkillConfirmation::performActivate()
{
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
}

void CuiDeleteSkillConfirmation::performDeactivate()
{
    setPointerInputActive(false);
    setKeyboardInputActive(false);
    setInputToggleActive(true);
}

void CuiDeleteSkillConfirmation::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        confirm();
    else if (context == m_buttonCancel)
        deactivate();
}

void CuiDeleteSkillConfirmation::setSkill(const std::string &skillName)
{
    if (&skillName != &m_skill)
        m_skill = skillName;

    Unicode::String localizedSkill;
    CuiSkillManager::localizeSkillName(m_skill, localizedSkill);

    Unicode::String text;
    text += SwgCuiCharacterStringIds::skill_delete_you_requested().localize();
    text += SwgCuiCharacterStringIds::skill_delete_skill().localize() + localizedSkill + SwgCuiCharacterUtil::widen("\n\n");   // x2, the literal
    text += SwgCuiCharacterStringIds::skill_delete_confirm().localize();            // ECX
    m_textInstructions->SetLocalText(text);
    m_textBox->SetLocalText(UIString());                                            // the empty string
}

void CuiDeleteSkillConfirmation::confirm()
{
    const Unicode::String &typed = m_textBox->GetLocalText();                      // textbox +0x114
    if (typed.empty())                                                              // nothing typed -- no message, no box, the page stays up
        return;
    // "y", "ye", "yes"
    const bool confirmed = equalsIgnoreCase(typed, "y") || equalsIgnoreCase(typed, "ye") || equalsIgnoreCase(typed, "yes");
    if (confirmed)
    {
        MessageDispatch::Transceiver<const std::string &, Message::DeleteSkillConfirmation> transceiver;   // global transceiver
        transceiver.emitMessage(m_skill);
        deactivate();
        return;
    }

    Unicode::String text;
    text += SwgCuiCharacterStringIds::skill_delete_incorrect_text().localize();     // ECX
    text += SwgCuiCharacterStringIds::skill_delete_you_entered().localize();        // ECX
    text += typed;                                                                  // textbox +0x114
    text += SwgCuiCharacterUtil::widen("\n");
    text += SwgCuiCharacterStringIds::skill_delete_required_yes().localize();       // ECX
    CuiMessageBox::createInfoBox(text, nullptr, false);
}
