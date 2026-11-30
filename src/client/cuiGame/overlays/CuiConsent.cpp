// CuiConsent.cpp -- see CuiConsent.h.
#include "CuiConsent.h"

#include "CuiMediatorFactory.h"
#include "CuiOverlayHost.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"

using CuiOverlay::CuiOverlayHost;

CuiConsent::CuiConsent(UIPage &page)
: CuiMediator("CuiConsent", page),
  UIEventCallback(),
  m_questionText(nullptr),
  m_yesButton(nullptr),
  m_noButton(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_question(),
  m_id(0),
  m_responseSent(false),
  m_clientOnly(false)
{
    setState(MS_closeable);                                         // states |= 4
    getCodeDataObject(TUIText, m_questionText, "text", false);
    getCodeDataObject(TUIButton, m_yesButton, "buttonYes", false);
    getCodeDataObject(TUIButton, m_noButton, "buttonNo", false);
    // UIText::Clear: the local text of a pre localized text, the source text otherwise
    if (m_questionText)
    {
        if ((m_questionText->GetFlags() & UIText::F_PreLocalized) != 0)
            m_questionText->SetLocalText(UIString());
        else
            m_questionText->SetText(UIString());
    }
}

CuiConsent::~CuiConsent()
{
    delete m_callback;
    m_callback = nullptr;
}

void CuiConsent::performActivate()
{
    m_yesButton->AddCallback(this);
    m_noButton->AddCallback(this);
}

void CuiConsent::performDeactivate()
{
    m_yesButton->RemoveCallback(this);
    m_noButton->RemoveCallback(this);
}

// the answer: to the server, or to the consent manager for a request the client asked itself
void CuiConsent::respond(bool accepted)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    if (!m_clientOnly)
    {
        CuiOverlay::ObjectInfo info;
        const CuiOverlay::ObjectHandle player = host.getPlayer();
        if (player)
            host.describe(player, info);
        host.sendConsentResponse(info.id, m_id, accepted);          // ConsentResponseMessage, GameNetwork::send
    }
    else
        host.sendConsentResponseLocal(m_id, accepted);              // CuiConsentManager::handleResponse
}

// closing the window without an answer declines
bool CuiConsent::close()
{
    if (!m_responseSent)
        respond(false);
    deactivate();
    return true;
}

// The calls of UIPage::FindDefaultButton / FindCancelButton at the top of the original discard their result.
void CuiConsent::OnButtonPressed(UIWidget *context)
{
    if (context == m_yesButton)
    {
        respond(true);
        deactivate();
        m_responseSent = true;
    }
    else if (context == m_noButton)
    {
        respond(false);
        deactivate();
        m_responseSent = true;
    }
}

CuiConsent *CuiConsent::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/PDA.Consent");
    return dupe ? new CuiConsent(*dupe) : nullptr;
}

void CuiConsent::setQuestion(const Unicode::String &question)
{
    if (&question != &m_question)
        m_question = question;
    m_questionText->SetText(question);
}
