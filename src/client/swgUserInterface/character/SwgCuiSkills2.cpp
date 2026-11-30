// SwgCuiSkills2.cpp -- see SwgCuiSkills2.h.
#include "SwgCuiSkills2.h"

#include "CuiManager.h"
#include "SwgCuiSkills2MyStats.h"
#include "SwgCuiSkills2Profession.h"
#include "SwgCuiSkills2ProfessionList.h"
#include "UIPage.h"
#include "UITabbedPane.h"

SwgCuiSkills2::SwgCuiSkills2(UIPage &page)
: CuiMediator("SwgCuiSkills2", page),
  UIEventCallback(),
  m_professionList(nullptr),
  m_myStats(nullptr),
  m_profession(nullptr),
  m_tabs(nullptr)
{
    setState(MS_closeable);                                                         // states |= 4
    setState(MS_closeDeactivates);                                                  // states |= 0x4000

    UIPage *pageProfessionList = nullptr;
    getCodeDataObject(TUIPage, pageProfessionList, "pageProfessionList", false);    // the Fatal
    m_professionList = new SwgCuiSkills2ProfessionList(*pageProfessionList);
    m_professionList->fetch();

    UIPage *pageMyStats = nullptr;
    getCodeDataObject(TUIPage, pageMyStats, "pageMyStats", false);
    m_myStats = new SwgCuiSkills2MyStats(*pageMyStats);
    m_myStats->fetch();

    UIPage *pageProfession = nullptr;
    getCodeDataObject(TUIPage, pageProfession, "pageProfession", false);
    m_profession = new SwgCuiSkills2Profession(*pageProfession);
    m_profession->fetch();

    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);                        // type 0x22
    m_tabs->SetActiveTab(-1);                                                       // force a change notification
    m_tabs->SetActiveTab(0);
    registerMediatorObject(*m_tabs, true);
}

SwgCuiSkills2::~SwgCuiSkills2()
{
    if (m_professionList)
        m_professionList->release();
    m_professionList = nullptr;
    if (m_myStats)
        m_myStats->release();
    m_myStats = nullptr;
    if (m_profession)
        m_profession->release();
    m_profession = nullptr;
}

void SwgCuiSkills2::performActivate()
{
    CuiManager::requestPointer(true);
    m_professionList->activate(nullptr);
    m_profession->activate(nullptr);
    OnTabbedPaneChanged(m_tabs);                                                    // UIEventCallback slot 22
}

void SwgCuiSkills2::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_professionList->deactivate();
    m_myStats->deactivate();
    m_profession->deactivate();
}

void SwgCuiSkills2::OnTabbedPaneChanged(UIWidget *context)
{
    // ECX is the UIEventCallback subobject (+0x84): [ecx+4] = +0x88 the profession list, [ecx+8] = +0x8c the MY STATS page, [ecx+0x10] = +0x94 the tabs.
    // The tab switches the stats page; the profession page (+0x90) stays up (performActivate / performDeactivate handle it).
    if (context != m_tabs)
        return;
    if (m_tabs->GetActiveTab() == 0)                                                // tabs +0x134
    {
        m_professionList->setOwnedOnly(true);
        m_myStats->activate(nullptr);
    }
    else
    {
        m_professionList->setOwnedOnly(false);
        m_myStats->deactivate();
    }
}
