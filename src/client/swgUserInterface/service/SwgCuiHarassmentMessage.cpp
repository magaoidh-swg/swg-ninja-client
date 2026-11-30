// SwgCuiHarassmentMessage.cpp -- see SwgCuiHarassmentMessage.h.
#include "SwgCuiHarassmentMessage.h"

#include "CuiMediatorFactory.h"
#include "ServiceHost.h"
#include "ServiceUiUtil.h"
#include "SwgCuiTicketSubmission.h"
#include "UIButton.h"
#include "UIPage.h"

SwgCuiHarassmentMessage::SwgCuiHarassmentMessage(UIPage &page)
: CuiMediator("SwgCuiHarassmentReport", page),                          // sic: the original names the notice like the report
  UIEventCallback(),
  m_buttonCancel(nullptr),
  m_buttonContinue(nullptr),
  m_fromKnowledgeBaseSearch(false)
{
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    registerMediatorObject(*m_buttonCancel, true);
    getCodeDataObject(TUIButton, m_buttonContinue, "buttonContinue", false);
    registerMediatorObject(*m_buttonContinue, true);
    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiHarassmentMessage::~SwgCuiHarassmentMessage()
{
    m_buttonCancel = nullptr;
    m_buttonContinue = nullptr;
}

SwgCuiHarassmentMessage *SwgCuiHarassmentMessage::create(UIPage &root)
{
    UIPage *const page = ServiceUiUtil::createWindowPage(root, "/PDA.Service.harassmentMessage");
    return page ? new SwgCuiHarassmentMessage(*page) : nullptr;
}

void SwgCuiHarassmentMessage::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonContinue)
    {
        if (context == m_buttonCancel)
            close();                                                    // vtable +8
        return;
    }
    if (m_fromKnowledgeBaseSearch)
    {
        SwgCuiTicketSubmission::NewTicket::setHarassmentCategoryRequested(true);
        SwgCuiServiceHost::get().performAction("ticketSubmission", Unicode::String());
        close();
        return;
    }
    CuiMediatorFactory::activateInWorkspace("WS_HarassmentReport", false, true);
    close();
}
