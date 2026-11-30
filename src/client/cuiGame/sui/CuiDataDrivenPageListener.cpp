// CuiDataDrivenPageListener.cpp -- see CuiDataDrivenPageListener.h.
#include "CuiDataDrivenPageListener.h"

#include "CuiDataDrivenPage.h"
#include "SuiEventTypes.h"

CuiDataDrivenPageListener::CuiDataDrivenPageListener(CuiDataDrivenPage *owner, UIWidget *okButton, UIWidget *cancelButton, UIWidget *closeButton)
: UIEventCallback(),
  m_owner(owner),
  m_okButton(okButton),
  m_cancelButton(cancelButton),
  m_closeButton(closeButton)
{
}

CuiDataDrivenPageListener::~CuiDataDrivenPageListener()                                   // owner, ok and cancel are cleared; the close button is left
{
    m_owner = nullptr;
    m_okButton = nullptr;
    m_cancelButton = nullptr;
}

void CuiDataDrivenPageListener::OnShow(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onVisibilityChanged, context);
}

void CuiDataDrivenPageListener::OnHide(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onVisibilityChanged, context);
}

void CuiDataDrivenPageListener::OnEnable(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onEnabledChanged, context);
}

void CuiDataDrivenPageListener::OnDisable(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onEnabledChanged, context);
}

void CuiDataDrivenPageListener::OnButtonPressed(UIWidget *context)
{
    if (context == m_okButton)
    {
        if (!m_owner->isClosed())                                                         // owner +0xa4
        {
            m_owner->onEvent(SuiEventTypes::SET_onClosedOk, nullptr);
            m_owner->setClosed(true);
            m_owner->closeThroughWorkspace();
            return;
        }
    }
    else if (context == m_cancelButton || context == m_closeButton)
    {
        if (!m_owner->isClosed())
        {
            m_owner->onEvent(SuiEventTypes::SET_onClosedCancel, nullptr);
            m_owner->setClosed(true);
            m_owner->closeThroughWorkspace();
            return;
        }
    }
    m_owner->onEvent(SuiEventTypes::SET_onButton, context);
}

void CuiDataDrivenPageListener::OnCheckboxSet(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onCheckbox, context);
}

void CuiDataDrivenPageListener::OnCheckboxUnset(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onCheckbox, context);
}

void CuiDataDrivenPageListener::OnSliderbarChanged(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onSliderbar, context);
}

void CuiDataDrivenPageListener::OnTabbedPaneChanged(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onTabbedPane, context);
}

void CuiDataDrivenPageListener::OnVolumePageSelectionChanged(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onGenericSelection, context);
}

void CuiDataDrivenPageListener::OnGenericSelectionChanged(UIWidget *context)
{
    m_owner->onEvent(SuiEventTypes::SET_onGenericSelection, context);
}
