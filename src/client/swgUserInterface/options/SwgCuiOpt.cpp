// SwgCuiOpt.cpp -- see SwgCuiOpt.h.
#include "SwgCuiOpt.h"

#include "CuiManager.h"
#include "LocalMachineOptionManager.h"
#include "SwgCuiOptBase.h"
#include "SwgCuiOptExternals.h"
#include "SwgCuiOptPanes.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UITabbedPane.h"

namespace
{
    SwgCuiOptBase *s_activePane = nullptr;
}

SwgCuiOpt::SwgCuiOpt(UIPage &page)
    : CuiMediator("SwgCuiOpt", page), UIEventCallback(), m_panes(new std::map<int, SwgCuiOptBase *>), m_tabs(nullptr), m_buttonOk(nullptr), m_buttonCancel(nullptr), m_keepChanges(false)
{
    SwgCuiOptExternals::hooks().setOptionsChangedCallback(&SwgCuiOpt::queryActivePaneWidgetValues);

    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);

    UIPage *paneRoot = nullptr;
    getCodeDataObject(TUIPage, paneRoot, "pageAfk", false);
    (*m_panes)[PK_afk] = new SwgCuiOptAfk(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageAlarm", false);
    (*m_panes)[PK_alarm] = new SwgCuiOptAlarm(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageChat", false);
    (*m_panes)[PK_chat] = new SwgCuiOptChat(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageChatColors", false);
    (*m_panes)[PK_chatColors] = new SwgCuiOptChatColors(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageCombat", false);
    (*m_panes)[PK_combat] = new SwgCuiOptCombat(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageControls", false);
    (*m_panes)[PK_controls] = new SwgCuiOptControls(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageGraphics", false);
    (*m_panes)[PK_graphics] = new SwgCuiOptGraphics(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageMisc", false);
    (*m_panes)[PK_misc] = new SwgCuiOptMisc(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageSound", false);
    (*m_panes)[PK_sound] = new SwgCuiOptSound(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageTerrain", false);
    (*m_panes)[PK_terrain] = new SwgCuiOptTerrain(*paneRoot);
    getCodeDataObject(TUIPage, paneRoot, "pageUi", false);
    (*m_panes)[PK_ui] = new SwgCuiOptUi(*paneRoot);

    UIButton *buttonDefaultPage = nullptr;
    getCodeDataObject(TUIButton, buttonDefaultPage, "buttonDefaultPage", false);
    buttonDefaultPage->Press();                                             // selects the tab of the default page

    for (std::map<int, SwgCuiOptBase *>::iterator it = m_panes->begin(); it != m_panes->end(); ++it)
    {
        SwgCuiOptBase *const pane = it->second;
        pane->fetch();
        pane->getPage().SetEnabled(true);
        pane->getPage().SetVisible(false);                                  // vtable +0xb4
    }

    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_tabs, true);
    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiOpt::~SwgCuiOpt()
{
    s_activePane = nullptr;
    for (std::map<int, SwgCuiOptBase *>::iterator it = m_panes->begin(); it != m_panes->end(); ++it)
        it->second->release();
    delete m_panes;
    m_panes = nullptr;
}

SwgCuiOptBase *SwgCuiOpt::getPane(PaneKey key) const
{
    const std::map<int, SwgCuiOptBase *>::const_iterator it = m_panes->find(key);
    return it == m_panes->end() ? nullptr : it->second;
}

SwgCuiOptBase *SwgCuiOpt::getActivePane() { return s_activePane; }

void SwgCuiOpt::queryActivePaneWidgetValues()
{
    if (s_activePane)
        s_activePane->queryWidgetValues();
}

void SwgCuiOpt::performActivate()
{
    for (std::map<int, SwgCuiOptBase *>::iterator it = m_panes->begin(); it != m_panes->end(); ++it)
        it->second->storeRevertData();
    m_keepChanges = true;
    CuiManager::requestPointer(true);
    OnTabbedPaneChanged(m_tabs);
}

void SwgCuiOpt::performDeactivate()
{
    CuiManager::requestPointer(false);
    for (std::map<int, SwgCuiOptBase *>::iterator it = m_panes->begin(); it != m_panes->end(); ++it)
        it->second->deactivate();
    CurrentUserOptionManager::save();
    LocalMachineOptionManager::save();
}

bool SwgCuiOpt::close()
{
    deactivate();
    if (!m_keepChanges)
    {
        for (std::map<int, SwgCuiOptBase *>::iterator it = m_panes->begin(); it != m_panes->end(); ++it)
            it->second->revert();
    }
    return CuiMediator::close();
}

void SwgCuiOpt::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonOk)
    {
        if (context != m_buttonCancel)
            return;
        m_keepChanges = false;
    }
    closeThroughWorkspace();
}

void SwgCuiOpt::OnTabbedPaneChanged(UIWidget *context)
{
    if (context == m_tabs)
    {
        UIWidget *const active = m_tabs->GetActiveWidget();
        for (std::map<int, SwgCuiOptBase *>::iterator it = m_panes->begin(); it != m_panes->end(); ++it)
        {
            SwgCuiOptBase *const pane = it->second;
            if (&pane->getPage() == active)
            {
                pane->activate(nullptr);
                s_activePane = pane;
            }
            else
                pane->deactivate();
        }
        CurrentUserOptionManager::save();
        LocalMachineOptionManager::save();
    }
}
