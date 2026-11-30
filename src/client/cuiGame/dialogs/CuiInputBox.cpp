// CuiInputBox.cpp -- see CuiInputBox.h.
#include "CuiInputBox.h"

#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "Crc.h"
#include "CuiManagersHost.h"
#include "CuiDialogsUtil.h"
#include "CuiMediatorFactory.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"

#include <string>

CuiInputBox::CuiInputBox(UIPage &page)
: CuiMediator("CuiInputBox", page),
  UIEventCallback(),
  m_question(nullptr),
  m_text(nullptr),
  m_buttonYes(nullptr),
  m_buttonNo(nullptr),
  m_callbackCalled(false),
  m_callback(nullptr),
  m_target()
{
    setState(MS_closeable);                                                          // states |= 4
    getCodeDataObject(TUIText, m_question, "question", false);                       // Fatal "Unable to find CodeData object '%s' from '%s'"
    getCodeDataObject(TUITextbox, m_text, "text", false);
    getCodeDataObject(TUIButton, m_buttonYes, "buttonYes", false);
    getCodeDataObject(TUIButton, m_buttonNo, "buttonNo", false);
    CuiDialogsUtil::clearText(*m_question);
    m_text->SetText(UIString());
    registerMediatorObject(*m_buttonYes, true);
    registerMediatorObject(*m_buttonNo, true);
}

CuiInputBox::~CuiInputBox()
{
}

void CuiInputBox::performActivate() {}
void CuiInputBox::performDeactivate() {}

void CuiInputBox::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonYes)
    {
        onResult(true, m_text->GetLocalText());                                      // slot 12
        deactivate();
    }
    else if (context == m_buttonNo)
    {
        onResult(false, m_text->GetLocalText());
        deactivate();
    }
}

bool CuiInputBox::close()
{
    if (!m_callbackCalled)
        onResult(false, m_text->GetLocalText());
    deactivate();
    return true;
}

void CuiInputBox::setQuestion(const Unicode::String &text) { m_question->SetText(text); }
void CuiInputBox::setText(const Unicode::String &text) { m_text->SetText(text); }

void CuiInputBox::onResult(bool yes, const Unicode::String &text)
{
    if (m_callback)
        m_callback(yes, text, m_target);
    m_callbackCalled = true;
}

CuiSetName::CuiSetName(UIPage &page)
: CuiInputBox(page)
{
}

CuiSetName::~CuiSetName()
{
}

void CuiSetName::onResult(bool yes, const Unicode::String &text)
{
    CuiInputBox::onResult(yes, text);
    if (!yes)
        return;
    ClientObject *const object = CuiManagersHost::get().findClientObject(getTarget());   // Object vtable +0x40
    if (!object)
        return;
    if (dynamic_cast<ClientWaypointObject *>(object))
    {
        static const uint32_t s_commandHash = Crc::normalizeAndCalculate("setWaypointName");
        CuiManagersHost::get().enqueueCommand(s_commandHash, getTarget(), text);     // ClientCommandQueue::enqueueCommand
    }
}

void CuiSetName::openFromCommand(const Unicode::String &parameters)
{
    CuiSetName *const box = dynamic_cast<CuiSetName *>(CuiMediatorFactory::activateInWorkspace("SetName", true, true));
    if (!box)
        return;
    if (parameters.empty())
        return;
    const size_t space = parameters.find(u' ');
    if (space == Unicode::String::npos)
        return;

    std::string idText;
    for (size_t i = 0; i < space; ++i)
        idText += static_cast<char>(parameters[i]);
    const NetworkId target(idText);
    box->setTarget(target);
    box->setQuestion(parameters.substr(space + 1));
    ClientObject *const object = CuiManagersHost::get().findClientObject(target);
    if (object)
        box->setText(object->getLocalizedName());
}
